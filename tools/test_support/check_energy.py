import csv
from pathlib import Path
import sys
import subprocess
from tempfile import TemporaryDirectory
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from energy import measure, runtime_hours

with TemporaryDirectory() as tmp:
    path = Path(tmp) / "constant-power.csv"
    with path.open("w") as stream:
        writer = csv.writer(stream)
        writer.writerow(["timestamp_ms", "bus_mv", "current_ma"])
        for i in range(61):
            writer.writerow([(2**32 - 2500 + 500*i) % 2**32, 5000, 100])
    assert measure(path) == (30, 100, 500)
    assert runtime_hours([500]*4, [.25]*4, 2000, 3.7, .9) == 13.32
    for mode in ("sleep", "local", "modem", "continuous"):
        (Path(tmp) / f"{mode}.csv").write_bytes(path.read_bytes())
    plot = Path(tmp) / "power.png"
    subprocess.run([sys.executable, str(Path(__file__).resolve().parents[1]/"energy.py"), tmp,
                    "--duty", ".25", ".25", ".25", ".25", "--capacity-mah", "2000",
                    "--cell-v", "3.7", "--efficiency", ".9", "--plot", str(plot)],
                   check=True, capture_output=True)
    assert plot.read_bytes().startswith(bytes.fromhex("89504e470d0a1a0a"))
    with path.open("a") as stream:
        stream.write("50000,5000,100\n")
    try:
        measure(path)
    except ValueError as error:
        assert "gap" in str(error)
    else:
        raise AssertionError("gap accepted")
print("PASS: time-weighted power, timestamp wrap, battery estimate and gap rejection")
