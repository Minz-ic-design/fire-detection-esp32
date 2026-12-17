"""Acceptance on synthetic sensor timestamps; requires the host C compiler."""
import csv
import math
import statistics
from pathlib import Path
from tempfile import TemporaryDirectory
from analyze_captures import build_replay, replay_csv


def scenario(onset, kind="fire", hz=5, phase=0, duration=12000):
    rows = []
    for ts in range(0, duration, 10):
        t = max(0, (ts - onset) / 1000)
        slow = max(0, (ts // 500 * 500 - onset) / 1000)
        temp, rh, gas, ir = 26., 60., 600, 3000
        if kind in ("fire", "heat", "brief", "out_of_band"):
            temp += slow * 0.5
        if kind in ("fire", "cold_ir", "brief", "out_of_band") and ts >= onset:
            if kind != "brief" or t < 0.8:
                ir = 1000 + 200 * math.sin(2 * math.pi * hz * t + phase)
        if kind == "steady" and ts >= onset:
            ir = 1000
        if kind == "gas":
            gas += min(slow * 80, 1000)
        rows.append((ts, round(temp, 2), rh, round(gas), round(ir)))
    return rows


def main():
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / "replay"
        build_replay(binary)
        def states(rows):
            frames = csv.DictReader(replay_csv(binary, rows).splitlines())
            return [(int(f["timestamp_ms"]), int(f["state"])) for f in frames]
        delays = []
        for offset in range(0, 1000, 10):
            onset = 5000 + offset
            records = states(scenario(onset, hz=(4, 5, 8, 12)[offset // 10 % 4],
                                      phase=offset * 0.01))
            alarms = [ts for ts, state in records if state == 3]
            if not alarms or alarms[0] < onset:
                raise ValueError(f"Missing or premature detection at {onset}")
            delays.append(alarms[0] - onset)
        for hz in (1, 1.5, 2, 3, 5, 10, 14, 15):
            for i in range(10):
                onset = 5000 + 30*i
                frames = states(scenario(onset, hz=hz, phase=0.6*i))
                hits = [ts for ts, state in frames if state == 3]
                if not hits or hits[0] < onset:
                    raise ValueError(f"Missing or premature detection at {hz} Hz")
                delays.append(hits[0] - onset)
        print(f"{len(delays)} flame trials: min/median/max = {min(delays)}/{statistics.median(delays)}/{max(delays)} ms")
        if max(delays) > 3000:
            raise ValueError("Exceeded 3000 ms on synthetic flame signal")
        for kind in ("steady", "heat", "cold_ir", "brief", "out_of_band", "gas"):
            for offset in range(0, 500, 50):
                rows = scenario(5000 + offset, kind, hz=25 if kind == "out_of_band" else 5)
                if any(s >= 2 for _, s in states(rows)):
                    raise ValueError(f"False alarm: {kind}, offset {offset}")
        print("60 negative trials: no fire classifications")
        endurance = states(scenario(5000, "steady", duration=1800000))
        assert endurance[-1][0] >= 1799900 and max(s for _, s in endurance) == 1
        print("30 simulated minutes of input: no false fire alarm")


if __name__ == "__main__":
    main()
