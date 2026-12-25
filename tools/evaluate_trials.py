"""Score independent, labeled sensor recordings with the firmware C classifier."""
import argparse
import csv
from pathlib import Path
from tempfile import TemporaryDirectory
from analyze_captures import build_replay, read_input, replay_csv

LABELS = {0: "negative", 2: "smoldering", 3: "flaming"}


def evaluate(manifest, output, device_clock=False):
    with manifest.open(encoding="utf-8-sig", newline="") as file:
        reader = csv.DictReader(file)
        if reader.fieldnames != ["csv", "expected", "onset_ms"]:
            raise ValueError("Expected csv,expected,onset_ms")
        trials = list(reader)
    if not trials:
        raise ValueError("Empty manifest")
    results = []
    seen = set()
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / "replay"
        build_replay(exe)
        for trial in trials:
            path = (manifest.parent / trial["csv"]).resolve()
            if path in seen or trial["expected"] not in LABELS.values():
                raise ValueError(f"Duplicate recording or unknown label: {trial}")
            seen.add(path)
            rows = read_input(path, device_clock)
            onset = rows[0][0] + int(trial["onset_ms"])
            if onset < rows[0][0] or onset > rows[-1][0]:
                raise ValueError(f"{path}: onset outside recording")
            events = [(int(f["timestamp_ms"]), int(f["state"])) for f in
                      csv.DictReader(replay_csv(exe, rows).splitlines()) if int(f["state"]) >= 2]
            early = any(t < onset for t, _ in events)
            after = [(t,s) for t,s in events if t >= onset]
            first_alarm = LABELS[after[0][1]] if after else "negative"
            correct = [t for t,s in after if LABELS[s] == trial["expected"]]
            false_alarm = early or (trial["expected"] == "negative" and bool(after))
            results.append(dict(**trial, first_alarm=first_alarm, early=int(early),
                                false_alarm=int(false_alarm), correct_delay_ms=correct[0]-onset if correct else ""))
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("x", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=list(results[0]))
        writer.writeheader()
        writer.writerows(results)
    for label in LABELS.values():
        subset = [r for r in results if r["expected"] == label]
        if subset:
            if label == "negative":
                print(f"Negative: {sum(r['false_alarm'] for r in subset)}/{len(subset)} false alarms")
            else:
                detected = [r for r in subset if r["correct_delay_ms"] != "" and not r["early"]]
                print(f"{label}: {len(detected)}/{len(subset)} reached expected state after onset without early alarm")
                if detected:
                    print(f"Maximum classification delay: {max(r['correct_delay_ms'] for r in detected)} ms")
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path, help="New output CSV")
    parser.add_argument("--device-clock", action="store_true")
    args = parser.parse_args()
    try:
        evaluate(args.manifest, args.output, args.device_clock)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"{exc}\n")
