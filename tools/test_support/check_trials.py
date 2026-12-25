"""Check the labeled-recording evaluator with synthetic positive and missed trials."""
import csv
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from analyze_captures import demo_inputs, read_input
from evaluate_trials import evaluate

with TemporaryDirectory() as tmp:
    root = Path(tmp)
    paths = demo_inputs(root)
    manifest = root / "trials.csv"
    with manifest.open("w", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(["csv", "expected", "onset_ms"])
        for i, label in enumerate(["negative","flaming","negative","smoldering","flaming"]):
            writer.writerow([paths[i].name, label, 5000])
    results = evaluate(manifest, root/"results.csv")
    assert [r["correct_delay_ms"] for r in results] == ["","","",6110,2750]
    assert not any(r["false_alarm"] for r in results)
    with paths[0].open(newline="") as file:
        lines = list(csv.reader(file))
    lines[5][0] = str(int(lines[5][0])+1)
    with paths[0].open("w", newline="") as file:
        csv.writer(file).writerows(lines)
    assert len(read_input(paths[0], device_clock=True)) == 3000
    del lines[6]
    with paths[0].open("w", newline="") as file:
        csv.writer(file).writerows(lines)
    try:
        read_input(paths[0], device_clock=True)
    except ValueError as error:
        assert "Δt" in str(error)
    else:
        raise AssertionError("missing sample accepted")
print("PASS: quantized millisecond timestamps accepted, missing samples rejected")
print("PASS: independent trial scoring, missed classification and detection delay")
