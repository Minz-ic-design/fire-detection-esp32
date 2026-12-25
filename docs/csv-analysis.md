# CSV Format Inspection and Classifier Replay

For captured hardware datasets and layout details, see [data/README.md](../data/README.md).

From the repository root (requires Python 3.9+, NumPy, Matplotlib, and a C11 compiler; on Ubuntu install `build-essential python3-numpy python3-matplotlib`):

```bash
sh tools/test-host.sh
python3 tools/analyze_captures.py --demo
```

The second command generates five 30-second synthetic CSV files in `build/demo/synthetic/`, replays each through the shared C firmware library (`lib/dsp_logic`), and verifies the expected state trajectories: steady background, steady bright illumination, isolated MQ-2 gas rise, MQ-2 rise paired with thermal/humidity drift, and 5 Hz flickering IR paired with rising temperature.

In the baseline 30 s demo fixtures, stimuli begin at `5.00 s`. With the calibrated kit thresholds (`bright_mv=1400`, `flicker_mv2=1500`, `gas_rise_mv_s=10`, `warming_c_s=0.05`, `drying_rh_s=-0.05`, 3 s smoldering confirmation), `STATE_FLAMING` triggers within the 3 s flaming target and `STATE_SMOLDERING` triggers after gas/environmental persistence. When auditing real trials, compare the exact moment both thermal and optical features cross thresholds, the 80 ms hop cadence, the 2 s confirmation hold, and the physical buzzer actuation timestamp.

## Capturing Serial Streams from ESP32

`tools/capture_serial.py` uses `pySerial` at 115200 baud and detects stream alignment from the CSV header (`sudo apt install python3-serial` on Ubuntu, or pass `COM3` etc. on Windows). Close any open Serial Monitor before capturing. The script retries the `C` (sensor stream) or `P` (INA219 power stream) command for up to 15 s to tolerate USB DTR auto-reset. By default it captures 3000 rows (~30 s at 100 Hz); pass `--samples 6000` for longer captures.

```bash
python3 tools/capture_serial.py /dev/ttyUSB0 data/usb-captures/run_01.csv
```

## Analyzing Hardware CSV Captures

Pass one or more capture CSV files to check sample spacing, compute features, and generate time-series and power-spectral plots:

```bash
python3 tools/analyze_captures.py data/usb-captures/*.csv --out build/captures
```

Required column schema:

```csv
timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv
```

Each row carries one 100 Hz IR ADC reading alongside the latest 2 Hz environmental measurements. The analyzer checks column names, numeric bounds, and **every pairwise sample interval**: for integer millisecond timestamps without `--device-clock`, intervals must be exact `10 ms` steps (missing or duplicate rows are flagged with line numbers). Files with fewer than 128 samples cannot fill one FFT window. Passing CSV timestamp validation confirms timestamp integrity only; sub-millisecond hardware timer jitter must be verified via Serial `D` diagnostics.

## Output Artifacts

- `*_features.csv`: end-of-window timestamp, filtered rates of change, IR intensity metric, 1–15 Hz band energy, and classifier state `0–3`. Host replay invokes `dsp_logic.c` directly and steps environmental updates every 500 ms aligned to the initial row.
- `<capture-name>.png`: synchronized 6-panel plot of raw inputs, 1–15 Hz band energy, and discrete state transitions.
- `spectra.png`: window-averaged periodograms across captures on a uniform $\text{mV}^2/\text{bin}$ scale (1.28 s window, 0.08 s hop, periodic Hann window with energy normalization).

## Calibration and Error Auditing

Align operator-annotated stimulus onsets with classifier transitions and inspect all baseline/noise features before tuning thresholds in `lib/dsp_logic/dsp_logic.c`. Keep threshold-tuning runs strictly separated from validation runs used to compute detection metrics. Record filenames, time ranges, and feature values for every false positive or missed event. Note that sensor CSVs capture input signals only; buzzer or wireless latency requires separate output timestamps.

Environmental channels use an EMA filter ($\tau = 2.5\ \text{s}$) and finite differences over up to 5 s of history; gaps exceeding 1.5 s reset the filter state. The flaming branch uses a fast thermal slope EMA ($\tau = 1\ \text{s}$). Firmware suppresses MQ-2 slope assertions during the first 180 s after boot to allow heater stabilization; host replay tools assume sensors have already stabilized prior to capture. INA219 voltage/current verification relies on separate `P` logs (`timestamp_ms,bus_mv,current_ma`) and I²C diagnostics rather than the 5-column classifier CSV.

## Scoring Independent Labeled Trials

When timestamps originate from ESP32 `millis()`, pass `--device-clock` to accept 9–11 ms steps provided cumulative drift relative to the 100 Hz grid stays within $\pm 1\ \text{ms}$ without missing samples. Prepare a manifest (`trials.csv`) with columns `csv,expected,onset_ms` (paths relative to the manifest directory; expected labels `negative`, `smoldering`, or `flaming`), using unseen validation captures:

```bash
python tools/evaluate_trials.py data/trials.csv build/results-v1.csv --device-clock
```

The report records the first fire state after onset, early-trigger flags, false alarms, and classification latency (blank when expected state is unreached or for negative trials). Inspect `first_alarm` to detect smoldering cases that escalate into flaming, and cross-reference GPIO/buzzer logs for physical actuation latency.
