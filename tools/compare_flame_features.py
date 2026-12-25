"""Compare FLAMING rules on identical C replay frames, one recording per trial."""
import argparse
import csv
from pathlib import Path
from tempfile import TemporaryDirectory

from analyze_captures import build_replay, read_input, replay_csv
from check_detection import scenario


def synthetic_trials():
    for offset in range(0, 500, 50):
        onset = 5000 + offset
        for kind in ("fire", "steady", "heat", "cold_ir", "brief", "out_of_band", "gas"):
            hz = 25 if kind == "out_of_band" else 5
            rows = scenario(onset, kind, hz=hz, phase=offset / 100)
            yield f"{kind}_{offset}", kind == "fire", onset, rows


def recorded_trials(path, device_clock):
    seen = set()
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != ["csv", "expected", "onset_ms"]:
            raise ValueError("Expected csv,expected,onset_ms")
        for trial in reader:
            source = (path.parent / trial["csv"]).resolve()
            if source in seen or trial["expected"] not in ("flaming", "negative", "smoldering"):
                raise ValueError(f"Duplicate recording or invalid label: {trial}")
            seen.add(source)
            rows = read_input(source, device_clock)
            onset = rows[0][0] + int(trial["onset_ms"])
            if not rows[0][0] <= onset <= rows[-1][0]:
                raise ValueError(f"Onset outside {source}")
            yield trial["csv"], trial["expected"] == "flaming", onset, rows


def first_confirmed(frames, require_band):
    # Reference thresholds of the two experimental baselines at revision 94ad104.
    since = None
    for frame in frames:
        ts = int(frame["timestamp_ms"])
        bright = float(frame["flame_dc_mv"]) >= 1600
        flicker = float(frame["band_mv2"]) >= 2500
        if bright and (not require_band or flicker):
            if since is None:
                since = ts
            if ts - since >= 2000:
                return ts
        else:
            since = None
    return None


def compare(exe, trials):
    records = []
    for name, positive, onset, rows in trials:
        frames = list(csv.DictReader(replay_csv(exe, rows).splitlines()))
        full = next((int(f["timestamp_ms"]) for f in frames if int(f["state"]) == 3), None)
        for rule, hit in (("brightness", first_confirmed(frames, False)),
                          ("brightness_fft", first_confirmed(frames, True)),
                          ("firmware", full)):
            if hit is None:
                outcome = "FN" if positive else "TN"
            elif not positive:
                outcome = "FP"
            else:
                outcome = "early" if hit < onset else "TP"
            records.append(dict(trial=name, expected_flame=int(positive), rule=rule,
                                onset_ms=onset, first_flame_ms=hit, outcome=outcome,
                                delay_ms=hit-onset if outcome == "TP" else None))
    if not records:
        raise ValueError("No trials to compare")
    return records


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--demo", action="store_true")
    source.add_argument("--manifest", type=Path)
    parser.add_argument("--device-clock", action="store_true")
    parser.add_argument("--out", type=Path, required=True, help="New per-trial CSV")
    args = parser.parse_args()
    trials = synthetic_trials() if args.demo else recorded_trials(args.manifest, args.device_clock)
    with TemporaryDirectory() as folder:
        exe = Path(folder)/"replay"
        build_replay(exe)
        records = compare(exe, trials)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("x", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(records[0]))
        writer.writeheader()
        writer.writerows(records)
    for rule in ("brightness", "brightness_fft", "firmware"):
        outcomes = [r["outcome"] for r in records if r["rule"] == rule]
        print(rule, *(f"{key}={outcomes.count(key)}" for key in ("TP","FP","TN","FN","early")))
