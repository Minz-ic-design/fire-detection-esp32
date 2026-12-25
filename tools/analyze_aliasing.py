"""Sweep synthetic optical interference through the nominal RC and the C classifier."""
import argparse
import csv
import math
import statistics
from pathlib import Path
from tempfile import TemporaryDirectory

from analyze_captures import build_replay, plt, replay_csv

ONSET_MS = 5000
TAU = 1000 * 4.7e-6  # R3 and C1 of the optical input


def run_trial(binary, hz, amplitude, warming):
    q = 2 * math.pi * hz * TAU
    phase = math.atan(q)
    filtered_amplitude = amplitude / math.sqrt(1 + q*q)
    # Exact first-order step + sine response with capacitor initially at 3000 mV.
    transient = 2000 + filtered_amplitude * math.sin(phase)
    rows = []
    for ms in range(0, 15000, 10):
        t = (ms - ONSET_MS) / 1000
        mv = 3000
        if t >= 0:
            mv = (1000 + filtered_amplitude * math.sin(2*math.pi*hz*t - phase)
                  + transient * math.exp(-t/TAU))
        env_seconds = max(0, (ms//500*500 - ONSET_MS)/1000)
        rows.append((ms, round(26 + warming*env_seconds, 2), 60, 600, round(mv)))
    frames = list(csv.DictReader(replay_csv(binary, rows).splitlines()))
    energy = statistics.median(float(f["band_mv2"]) for f in frames
                               if int(f["timestamp_ms"]) >= 8000)
    delay = next((int(f["timestamp_ms"]) - ONSET_MS for f in frames if f["state"] == "3"), None)
    return dict(hz=hz, amplitude_mv=amplitude, warming_c_s=warming,
                median_band_mv2=energy, flaming_delay_ms=delay)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=Path("build/aliasing"))
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    with TemporaryDirectory() as tmp:
        binary = Path(tmp)/"replay"
        build_replay(binary)
        sweep = [run_trial(binary, hz, 300, 0.5) for hz in range(1, 126)]
        controls = [run_trial(binary, 95, 300, 0), run_trial(binary, 5, 300, 0.04),
                    run_trial(binary, 95, 150, 0.5)]
    with (args.out/"sweep.csv").open("w", newline="") as file:
        writer = csv.DictWriter(file, fieldnames=list(sweep[0]))
        writer.writeheader()
        writer.writerows(sweep + controls)
    fig, ax = plt.subplots(figsize=(9, 4), layout="constrained")
    ax.plot([r["hz"] for r in sweep], [r["median_band_mv2"] for r in sweep], color="#246d71")
    ax.axhline(2500, linestyle="--", color="#ae512a", label="2,500 mV² band threshold")
    ax.axvspan(1, 15, color="#4387ae", alpha=.13, label="In-band 1–15 Hz region")
    ax.set(xlabel="Pre-RC optical modulation frequency (Hz)", ylabel="Measured 1–15 Hz band energy (mV²)",
           title="100 Hz sampling aliasing response · RC filter model, 300 mV peak amplitude",
           yscale="symlog", ylim=(0, 70000), xlim=(0, 125))
    ax.set_yticks([0, 10, 100, 1000, 10000, 50000], ["0","10","100","1 000","10 000","50 000"])
    ax.legend()
    fig.savefig(args.out/"aliasing.png", dpi=160)
    plt.close(fig)


if __name__ == "__main__":
    main()
