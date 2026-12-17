"""Compute time-weighted rail power from four measurement runs."""
import argparse
import csv
import math
from pathlib import Path

MODES = ("sleep", "local", "modem", "continuous")


def measure(path):
    previous = None
    duration = charge = energy = 0.0
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != ["timestamp_ms", "bus_mv", "current_ma"]:
            raise ValueError(f"{path}: incorrect power CSV header")
        for row in reader:
            ts = int(row["timestamp_ms"])
            volts, ma = float(row["bus_mv"]) / 1000, float(row["current_ma"])
            if not (0 <= ts < 2**32 and math.isfinite(volts) and volts > 0
                    and math.isfinite(ma) and ma >= 0):
                raise ValueError(f"{path}:{reader.line_num}: invalid reading or reversed shunt")
            mw = volts * ma
            if previous is not None:
                dt = (ts - previous[0]) % 2**32 / 1000
                if not 0 < dt <= 2:
                    raise ValueError(f"{path}:{reader.line_num}: sampling gap")
                duration += dt
                charge += (ma + previous[1]) / 2 * dt
                energy += (mw + previous[2]) / 2 * dt
            previous = ts, ma, mw
    if duration < 30:
        raise ValueError(f"{path}: expected at least 30 seconds")
    return duration, charge / duration, energy / duration


def runtime_hours(powers, duty, capacity_mah, cell_v, efficiency):
    if (len(duty) != len(powers) or not all(0 <= v <= 1 for v in duty)
            or not math.isclose(sum(duty), 1) or not 0 < efficiency <= 1
            or not (math.isfinite(capacity_mah) and capacity_mah > 0 and math.isfinite(cell_v) and cell_v > 0)):
        raise ValueError("Invalid duty fractions, battery capacity, voltage or efficiency")
    mean_mw = sum(p * d for p, d in zip(powers, duty))
    if mean_mw <= 0:
        raise ValueError("Average power must be positive")
    return capacity_mah * cell_v * efficiency / mean_mw


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="sleep.csv, local.csv, modem.csv, continuous.csv")
    parser.add_argument("--duty", nargs=4, type=float, required=True, metavar=MODES)
    parser.add_argument("--plot", type=Path, help="Ghi đồ thị công suất trung bình theo chế độ (PNG)")
    parser.add_argument("--capacity-mah", type=float, required=True)
    parser.add_argument("--cell-v", type=float, required=True)
    parser.add_argument("--efficiency", type=float, required=True)
    args = parser.parse_args()
    powers = []
    try:
        for mode in MODES:
            sec, ma, mw = measure(args.folder / (mode + ".csv"))
            powers.append(mw)
            print(f"{mode}: {sec:.1f} s, {ma:.3f} mA, {mw:.3f} mW")
        hours = runtime_hours(powers, args.duty, args.capacity_mah, args.cell_v, args.efficiency)
        print(f"Estimated runtime: {hours:.1f} h")
        if args.plot:
            import matplotlib.pyplot as plt
            fig, ax = plt.subplots(figsize=(7, 4), layout="constrained")
            bars = ax.bar(["Deep sleep", "Wi-Fi tắt", "Modem sleep", "Wi-Fi liên tục"], powers, color="#207b69")
            ax.bar_label(bars, fmt="%.2f", padding=3)
            ax.set_ylim(0, max(powers) * 1.16)
            ax.set_ylabel("Công suất trung bình tại tải (mW)")
            args.plot.parent.mkdir(parents=True, exist_ok=True)
            fig.savefig(args.plot, dpi=150)
            plt.close(fig)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
