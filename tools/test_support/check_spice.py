"""Run the ideal input-network SPICE deck and check nominal transfer values."""
import math
import os
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[2]
proc = subprocess.run([os.environ.get("NGSPICE", "ngspice"), "-b", str(root / "hardware/analog.cir")],
                      capture_output=True, text=True, check=True)
expected = {"v(gpio34)": 2.50, "corner": 1 / (2*math.pi*1000*4.7e-6)}
for key, hz in (("pass5", 5), ("gain15", 15), ("gain100", 100)):
    expected[key] = -10 * math.log10(1 + (hz / expected["corner"])**2)
for key, value in expected.items():
    match = re.search(rf"^{re.escape(key)}\s*=\s*([-+0-9.eE]+)", proc.stdout, re.MULTILINE)
    if not match or not math.isclose(float(match[1]), value, rel_tol=0.001, abs_tol=0.0001):
        raise ValueError(f"{key}: expected {value}, SPICE output: {proc.stdout}")
    print(f"PASS {key} = {match[1]}")
