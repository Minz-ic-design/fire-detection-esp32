"""Validate and replay 100 Hz fire-node CSV logs on Ubuntu."""
import argparse
import csv
import math
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
HEADER = ["timestamp_ms", "temp_c", "humid_rh", "mq2_mv", "flame_raw_mv"]
STATES = ["NORMAL", "PRE_ALERT", "SMOLDERING", "FLAMING"]
CASES = ["01_normal", "02_flashlight_noise", "03_alcohol_noise",
         "04_incense_smoldering", "05_lighter_flaming"]
N, HOP, FS = 128, 8, 100


def demo_inputs(folder):
    folder.mkdir(parents=True, exist_ok=True)
    paths = []
    for case in CASES:
        path = folder / f"sim_{case}.csv"
        paths.append(path)
        with path.open("w", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(HEADER)
            for i in range(3000):
                t = i / FS
                # Environment samples at 2 Hz, IR samples at 100 Hz.
                elapsed = max(0, (i // 50) * 0.5 - 5)
                temp, rh, mq2, raw = 26.0, 60.0, 600, 3000
                if case == CASES[1] and t >= 5:
                    raw = 1000
                elif case == CASES[2]:
                    mq2 += round(60 * min(elapsed, 15))
                elif case == CASES[3]:
                    mq2 += round(80 * elapsed)
                    temp += 0.2 * elapsed
                    rh -= 0.2 * elapsed
                elif case == CASES[4] and t >= 5:
                    temp += 0.5 * elapsed
                    raw = round(1000 + 200 * math.sin(2 * math.pi * 5 * t))
                writer.writerow([10 * i, round(temp, 2), round(rh, 2), mq2, raw])
    return paths


def read_input(path, device_clock=False):
    rows = []
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.reader(stream)
        if next(reader, None) != HEADER:
            raise ValueError(f"{path}: header must be {','.join(HEADER)}")
        for line, fields in enumerate(reader, start=2):
            try:
                stamp, temp, rh, mq2, raw = fields
                ts = int(stamp)
                temp, rh, mq2, raw = map(float, (temp, rh, mq2, raw))
                if not (0 <= ts < 2**32 and -327.68 <= temp <= 327.67 and 0 <= rh <= 100
                        and 0 <= mq2 <= 3300 and 0 <= raw <= 3300):
                    raise ValueError("value out of expected range")
                if rows:
                    delta = (ts - rows[-1][0]) % 2**32
                    phase_error = rows[-1][0] + delta - rows[0][0] - 10*len(rows)
                    valid = delta == 10
                    if device_clock:
                        valid = 9 <= delta <= 11 and abs(phase_error) <= 1
                    if not valid:
                        raise ValueError(f"Δt={delta} ms, expected 10 ms; check for dropped, duplicate, or out-of-order samples")
                    ts = rows[-1][0] + delta
                rows.append((ts, temp, rh, mq2, round(raw)))
            except ValueError as error:
                raise ValueError(f"{path}, line {line}: {error}") from error
    if len(rows) < N:
        raise ValueError(f"{path}: requires at least {N} samples, got {len(rows)}")
    return rows


def plot_capture(rows, features, title, output):
    samples = np.asarray(rows)
    seconds = (samples[:, 0] - samples[0, 0]) / 1000
    times = (features["timestamp_ms"] - samples[0, 0]) / 1000
    fig, axes = plt.subplots(6, 1, figsize=(10, 10), sharex=True, layout="constrained")
    for axis, series, label in zip(axes, samples.T[1:], ["°C", "%RH", "MQ-2 (mV)", "IR AO (mV)"]):
        axis.plot(seconds, series, linewidth=0.9)
        axis.set_ylabel(label)
    axes[4].plot(times, features["band_mv2"])
    axes[4].set_ylabel("1–15 Hz (mV²)")
    axes[5].step(times, features["state"], where="post")
    axes[5].set_yticks(range(4), STATES)
    axes[5].set_xlabel("Elapsed capture time (s)")
    fig.suptitle(title)
    fig.savefig(output, dpi=150)
    plt.close(fig)

    windows = np.lib.stride_tricks.sliding_window_view(samples[:, 4], N)[::HOP]
    hann = np.hanning(N + 1)[:-1]
    spectrum = np.fft.rfft((windows - windows.mean(axis=1, keepdims=True)) * hann, axis=1)
    power = np.abs(spectrum) ** 2 / (N * sum(hann ** 2))
    power[:, 1:-1] *= 2
    return power.mean(axis=0)


def build_replay(binary):
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Iinclude",
                    "-Ilib/dsp_logic", "tools/replay_dsp.c", "lib/dsp_logic/sample_window.c",
                    "lib/dsp_logic/dsp_logic.c", "-lm", "-o", str(binary)], cwd=ROOT, check=True)


def replay_csv(binary, rows):
    payload = "".join(" ".join(map(str, row)) + "\n" for row in rows)
    return subprocess.run([binary], input=payload, capture_output=True,
                          text=True, check=True).stdout


def analyze(paths, out, simulation, device_clock=False):
    captures = [(p, read_input(p, device_clock)) for p in paths]
    if len({p.stem for p in paths}) != len(paths):
        raise ValueError("Input filenames must have distinct stems to avoid output collisions.")
    out.mkdir(parents=True, exist_ok=True)
    prefix = "Simulation" if simulation else "Captured CSV"
    spectra = []
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / "replay_dsp"
        build_replay(binary)
        for path, rows in captures:
            dest = out / f"{path.stem}_features.csv"
            dest.write_text(replay_csv(binary, rows), encoding="utf-8")
            features = np.genfromtxt(dest, delimiter=",", names=True, ndmin=1)
            state_ids = features["state"].astype(int)
            states = [STATES[i] for i in state_ids[np.r_[True, np.diff(state_ids) != 0]]]
            intervals = np.diff([row[0] for row in rows])
            print(f"{path.name}: {len(rows)} samples, Δt={intervals.min()}…{intervals.max()} ms | {' → '.join(states)}")
            spectra.append(plot_capture(rows, features, f"{prefix} · {path.stem}", out / f"{path.stem}.png"))
            if simulation:
                expected = [["NORMAL"], ["NORMAL", "PRE_ALERT"], ["NORMAL", "PRE_ALERT", "NORMAL"],
                            ["NORMAL", "PRE_ALERT", "SMOLDERING"], ["NORMAL", "PRE_ALERT", "FLAMING"]]
                scenario = CASES.index(path.stem.removeprefix("sim_"))
                if states != expected[scenario]:
                    raise ValueError(f"{path}: classifier output diverged from expected synthetic trajectory")
    fig, axis = plt.subplots(figsize=(10, 5), layout="constrained")
    for path, power in zip(paths, spectra):
        axis.plot(np.fft.rfftfreq(N, 1 / FS), power, label=path.stem)
    axis.axvspan(1, 15, alpha=0.1, color="green")
    axis.set(xlabel="Frequency (Hz)", ylabel="Mean energy per bin (mV²)",
             title=f"{prefix} · Infrared Signal Spectrum")
    axis.legend()
    fig.savefig(out / "spectra.png", dpi=150)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="*", type=Path)
    parser.add_argument("--demo", action="store_true", help="Generate and replay 5 synthetic test scenarios")
    parser.add_argument("--out", type=Path, help="Output directory for plots and extracted features")
    parser.add_argument("--device-clock", action="store_true", help="Allow 1 ms quantization on device timestamps")
    args = parser.parse_args()
    if args.demo == bool(args.csv):
        parser.error("Specify either --demo or one or more CSV paths.")
    out = args.out or ROOT / "build" / ("demo" if args.demo else "captures")
    try:
        paths = demo_inputs(out / "synthetic") if args.demo else args.csv
        analyze(paths, out, args.demo, args.device_clock)
    except (OSError, csv.Error, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
    print(f"Output written to: {out}")


if __name__ == "__main__":
    main()
