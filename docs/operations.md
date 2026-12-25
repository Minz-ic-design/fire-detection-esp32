# Ubuntu Host Simulation and ESP32 Operation Guide

For trial logging and dataset conventions, see [data/README.md](../data/README.md).

## Desktop Simulation Demo

From the repository root on a configured host:

```bash
source .venv/bin/activate
python tools/lab.py demo --speed 4
```

Open **http://127.0.0.1:8080**. The status bar identifies the active scenario and source timestamp as five synthetic trials replay in a loop. **Enable alarm sound** allows browser audio playback when a fire alert is raised; current/voltage plots remain blank when simulated inputs omit power measurements. `--speed 4` replays at 4× rate while preserving original sample timestamps. Stop with `Ctrl+C`. To run a second instance, pass `--port 1884 --http-port 8081`.

On a fresh Ubuntu system, install `build-essential` and the Python `venv` package matching Python 3.11 or 3.12, then set up the workspace once:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r tools/requirements-lab.txt platformio==6.2.0
PYTHON=python sh tools/verify-local.sh
pio test -e native
pio run -e esp32dev -e esp32-local -e esp32-continuous -e esp32-sleep -e esp32-bringup -e esp32-mqtt-check
```

On Windows, the full host test and simulation suite runs under Ubuntu WSL. For flashing via a COM port, open the repository in VS Code with PlatformIO and run **Project Tasks → Build** or **Upload** for the target environment. Python environments, build artifacts, and Wi-Fi credentials remain local to each workstation.

## Hardware Bring-Up

Verify breakout pin markings against [hardware/kicad/README.md](../hardware/kicad/README.md). Connect the ESP32 over USB, flash the bring-up firmware, and open a 115200 baud serial monitor. Enter `I` to check I²C ACKs at `0x44` (SHT30) and `0x40` (INA219), `L` to pulse the alarm LED for 300 ms, and `B` to pulse the buzzer for 300 ms. Record exact module revisions and active polarity. If your buzzer module is active-low, add `#define BUZZER_ACTIVE_HIGH 0` to `include/node_local.h` prior to building operational targets.

```bash
pio run -e esp32-bringup -t upload
pio device monitor -b 115200
```

Close the serial monitor before flashing an operational firmware profile:

| PlatformIO Environment | Operating Behavior |
| --- | --- |
| `esp32-local` | Local sampling, DSP classification, buzzer/LED actuation, and USB Serial logging; Wi-Fi disabled (`NODE_POWER_MODE=0`). |
| `esp32dev` | Wi-Fi modem sleep (`NODE_POWER_MODE=1`). Publishes telemetry every 10 s in `STATE_NORMAL` and every 1 s otherwise, plus event packets on state transitions. |
| `esp32-continuous` | Continuous Wi-Fi (`NODE_POWER_MODE=2`), 1 s telemetry interval for baseline energy comparisons under identical sensor loads. |
| `esp32-oversample` | Anti-aliasing test build (`NODE_FLAME_OVERSAMPLE=1`): samples IR at 400 Hz and averages 4-sample blocks down to 100 Hz; Wi-Fi and telemetry match `esp32-continuous`. |
| `esp32-sleep` | Deep-sleep bench profile (`NODE_POWER_MODE=3`): sleeps up to 60 s after boot or wakes early on active-low `GPIO33`, then runs local processing. Multi-sensor DSP stops during sleep. |
| `esp32-scheduled` | Scheduled deep sleep (`NODE_POWER_MODE=4`): receives sleep windows over MQTT and wakes on flame `DO` (`GPIO33` EXT0) or reset. |
| `esp32-scheduled-gas` | Extends `esp32-scheduled` with `GPIO32` EXT1 wakeup driven by a level-shifted MQ-2 `DO` signal. |

For example, flash local mode with `pio run -e esp32-local -t upload` and capture CSVs as described in [csv-analysis.md](csv-analysis.md). Over USB Serial, `C` selects sensor rows, `P` selects power rows, and `D` prints 1 Hz diagnostics: `missed` (estimated missed timer ticks), `jitter_violations` (sample intervals deviating by $\ge 200\ \mu\text{s}$), `max_jitter_us` (peak deviation from the nominal 10,000 µs or 2,500 µs ADC period), `dropped_csv` (serial queue drops), minimum free heap, minimum free task stack watermarks, and state code 0–3 (`stack_mqtt=-1` when radio is disabled).

### Infrared Oversampling Comparison

Compare `esp32-continuous` and `esp32-oversample` on the same board, network, sensor placement, and illumination source. The 400 Hz build keeps the 128-sample FFT window, 1–15 Hz band, and decision thresholds unchanged. If an ADC tick is missed, the decimator discards the partial 4-sample group and resets the FFT window. USB `C` output remains 100 Hz with `flame_raw_mv` reporting the block-averaged value. Always record the build environment alongside captured data.

Host tests reproduce spectral folding of 95 Hz and 105 Hz interference when sampled directly at 100 Hz; 4× block averaging suppresses those components in simulation while preserving 5 Hz energy. Inspect `D` diagnostics on hardware before deploying `esp32-oversample` to verify missed-sample counts and MQTT responsiveness.

## Wi-Fi, MQTT Dashboard, and Scheduled Sleep

When running a Wi-Fi-enabled build, sending Serial command `W` disconnects Wi-Fi for 20 seconds and reconnects automatically while acquisition and local alarm tasks continue running. Use `D` logs and MQTT captures to inspect offline resilience.

### Web-Configured Sleep Schedule and MQ-2 Wake (`esp32-scheduled` / `esp32-scheduled-gas`)

The dashboard configures an allowed deep-sleep window. Entry into sleep requires a synced clock, valid SHT30 readings, completion of the 180 s MQ-2 warmup gate, continuous `STATE_NORMAL` over the configured quiet period, and inactive (`HIGH`) wakeup pins. `esp32-scheduled-gas` adds `GPIO32` for MQ-2 `DO` through a bidirectional BSS138 level shifter (`HV=5V`, `LV=3V3`) or a verified resistive divider; firmware disables internal pull resistors on `GPIO32` so high-value dividers are not skewed. Both the MQ-2 heater and flame module must remain powered to assert wakeup signals while the MCU sleeps.

Run an MQTT broker accessible on the lab LAN (the built-in demo broker binds only to loopback). Copy `examples/node_lan.example.h` to `include/node_local.h` and set your local credentials (`esp32-mqtt-check` compiles against the example header in CI):

```cpp
#define NODE_SSID "your-wifi-ssid"
#define NODE_PASSWORD "your-wifi-password"
#define NODE_BROKER_URI "mqtt://192.168.1.20:1883"
```

Flash `esp32dev` (or another Wi-Fi environment) and start the dashboard pointing to the broker (`python tools/lab.py dashboard --host 192.168.1.20`, served locally at `http://127.0.0.1:8080`). Without `include/node_local.h`, firmware falls back to local-only operation. Unencrypted LAN MQTT is used; `source: "esp32"` distinguishes hardware telemetry from host replay tools.

ESP32 publishes JSON to `htn/fire_node/telemetry` and `htn/fire_node/alert` (depth-1 latest queue and depth-16 event queue, decoupled from core-1 sampling). QoS 0 alerts are not guaranteed across network drops; the node publishes its current state upon reconnect. The dashboard polls every 500 ms. Synchronize clocks between ESP32 and subscriber logs when quantifying end-to-end wireless latency.

## Supply-Side Power Measurements (5 V Rail)

Record load configuration, shunt placement, supply voltage, and measurement duration for every capture. Hold sensor loads constant when comparing `esp32dev` against `esp32-continuous`. For deep sleep, explicitly document whether the MQ-2 heater jumper `J2` is open or closed and note `GPIO33`/`GPIO32` levels; measure both `J2` states to isolate MQ-2 heater draw. Disconnect USB board power when feeding an external supply via INA219 (an external 3.3 V UART adapter sharing `GND` on `TX`/`RX` may still be used for logs).

During active modes, 80 INA219 samples at 2 Hz can be logged over Serial (`tools/capture_serial.py`). Cross-check voltage and average current against a calibrated multimeter; firmware rounds current to integer milliamperes, and brief Wi-Fi TX bursts require higher-bandwidth instrumentation. Use an external microammeter for `sleep.csv`.

```bash
python tools/capture_serial.py /dev/ttyUSB0 data/power/local.csv --power --samples 80
```

Prepare `sleep.csv`, `local.csv`, `modem.csv`, and `continuous.csv` (header `timestamp_ms,bus_mv,current_ma`, $\ge 30\ \text{s}$ each), then compute duty-cycled power and battery life estimates (example weights shown):

```bash
python tools/energy.py data/power --duty 0.80 0.10 0.08 0.02 \
  --capacity-mah 2000 --cell-v 3.7 --efficiency 0.85 --plot build/power.png
```

`tools/energy.py` integrates instantaneous power via the trapezoidal rule and divides usable battery energy (Wh) by duty-weighted average power (W).

## Running Firmware on Espressif QEMU Xtensa

With [Espressif QEMU](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/tools/qemu.html) (`qemu-system-xtensa`) installed (or passed via `--qemu`), run the three virtual hardware images from the repository root:

```bash
pio test -e esp32-unit --without-uploading --without-testing
pio run -e esp32-bringup -e esp32-sim
python tools/test_support/check_qemu.py
```

`esp32-unit` runs the Xtensa Unity suite; `esp32-bringup` tests UART `L`/`B` commands; `esp32-sim` executes the FreeRTOS acquisition/DSP/classification pipeline wired to the synthetic signal adapter. The QEMU harness disables the virtual timer watchdog because execution speed depends on host CPU load; watchdog stability must still be validated with production builds on physical silicon.
