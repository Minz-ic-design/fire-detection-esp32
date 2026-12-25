# Multi-Sensor Fire Detection System on ESP32

[![Verify firmware and simulation](https://github.com/Minz-ic-design/fire-detection-esp32/actions/workflows/verify.yml/badge.svg)](https://github.com/Minz-ic-design/fire-detection-esp32/actions/workflows/verify.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

An embedded fire-detection node built on the ESP32 that acquires and fuses three independent physical signal modalities: ambient temperature and relative humidity (SHT30 via I²C), gas/smoke voltage response (MQ-2 via a protective resistive divider on ADC), and infrared radiation (YG1006/LM393 photodiode module via an RC-filtered ADC channel and digital wakeup pin). Firmware executes exponential moving average (EMA) filtering, frequency-domain flicker estimation via FFT, and rule-based finite-state classification under FreeRTOS while reporting telemetry and sleep-schedule updates over Wi-Fi/MQTT.

The complete final academic project report is archived at [docs/Report_HTN_final.pdf](docs/Report_HTN_final.pdf) (in Vietnamese).

## Sensor Inputs and Feature Extraction

| Sensor | Interface / Sample Rate | Extracted Features |
| --- | --- | --- |
| SHT30 | I²C (`0x44`), 2 Hz, CRC-8 and physical range check (`-40..125 °C`) | EMA-filtered temperature and humidity ($\tau = 2.5\ \text{s}$), finite-difference slopes over up to 5 s, and fast thermal slope ($\tau = 1\ \text{s}$) |
| MQ-2 | ADC `GPIO34` via `10 kΩ / 10 kΩ` divider, 2 Hz (16-sample average); EXT1 wake via `GPIO32` | Divided sensor voltage ($\text{mV}$) and voltage rise rate ($\text{mV/s}$) after a 180 s heater stabilization period |
| YG1006 / LM393 | ADC `GPIO35` via $R_3 C_1$ low-pass filter ($f_c \approx 33.86\ \text{Hz}$), 100 Hz (or 400 Hz with 4× block decimation in `esp32-oversample`); EXT0 wake via `GPIO33` | Relative brightness metric ($\max(0, 3300 - \bar{x})$) and 1–15 Hz flicker band energy ($\text{mV}^2$) computed over a 128-sample Hann-windowed FFT (8-sample hop) |

## Classification State Machine (`FireState_t`)

| State | Classification Criteria | Local Actuation |
| --- | --- | --- |
| `STATE_NORMAL` | All extracted features remain within baseline bounds | Buzzer off, LED off |
| `STATE_PRE_ALERT` | At least one monitored feature crosses its tracking threshold (e.g., steady bright light or isolated gas/thermal drift) | Telemetry/serial status only; buzzer and LED remain off |
| `STATE_SMOLDERING` | Filtered temperature $\ge 55\ ^\circ\text{C}$ OR MQ-2 slope $\ge 10\ \text{mV/s}$ paired with warming ($\ge 0.05\ ^\circ\text{C/s}$) or drying ($\le -0.05\ \text{\%RH/s}$), sustained for 3 s | Buzzer on, LED on |
| `STATE_FLAMING` | Brightness $\ge 1,400\ \text{mV}$, 1–15 Hz band energy $\ge 1,500\ \text{mV}^2$, and fast thermal slope $\ge 0.05\ ^\circ\text{C/s}$, sustained for 2 s | Buzzer on, LED on |

## System Architecture and Firmware Profiles

Firmware partitions acquisition/DSP (`core 1`) from USB serial logging and Wi-Fi/MQTT networking (`core 0`) using bounded FreeRTOS queues, keeping local alarm actuation functional when network connectivity drops.

| PlatformIO Environment | Description |
| --- | --- |
| `esp32-local` | Local sampling, DSP classification, buzzer/LED control, and USB Serial logging with radio disabled (`NODE_POWER_MODE=0`) |
| `esp32dev` | Wi-Fi modem sleep; publishes telemetry every 10 s in `STATE_NORMAL` and every 1 s otherwise (`NODE_POWER_MODE=1`) |
| `esp32-continuous` | Continuous Wi-Fi mode with 1 s telemetry intervals (`NODE_POWER_MODE=2`) |
| `esp32-oversample` | Anti-aliasing experimental profile sampling IR at 400 Hz with 4× decimation down to 100 Hz (`NODE_FLAME_OVERSAMPLE=1`) |
| `esp32-sleep` | Deep-sleep bench configuration (up to 60 s timer or active-low `GPIO33` wake) (`NODE_POWER_MODE=3`) |
| `esp32-scheduled` | Web-scheduled deep sleep over MQTT with `GPIO33` EXT0 wakeup (`NODE_POWER_MODE=4`) |
| `esp32-scheduled-gas` | Extends `esp32-scheduled` with `GPIO32` EXT1 wakeup from a level-shifted MQ-2 `DO` signal |
| `esp32-bringup` | Hardware bring-up utility verifying I²C ACKs (`0x44`, `0x40`), LED, and buzzer polarity over UART |

## Repository Structure

```text
.
├── .github/workflows/verify.yml   # Automated CI (host/native DSP tests, 10 ESP32 builds, QEMU Xtensa, SPICE, KiCad netlist)
├── include/                       # Pinout contract (pinout.h) and telemetry types (system_types.h)
├── lib/dsp_logic/                 # Hardware-independent C library shared by firmware and host verification (EMA, FFT, FSM, decimator)
├── src/                           # ESP32 FreeRTOS tasks, SHT30/INA219/ADC drivers, MQTT client, and scheduled deep-sleep controller
├── test/test_dsp/                 # C unit test suite (13 cases verified on GCC and Xtensa Unity)
├── dashboard/                     # Local web dashboard for real-time telemetry and scheduled sleep control
├── hardware/                      # KiCad 7 schematic, ngspice analog model, and step-by-step breadboard wiring guide
├── tools/                         # Loopback MQTT/dashboard server, CSV trial evaluator, energy integration, and aliasing tools
├── data/                          # Hardware test captures (Wi-Fi/MQTT trials, 100 Hz USB captures, GPIO32 wake logs)
└── docs/                          # Operation, CSV analysis, verification docs, and archived Vietnamese academic PDFs
```

## Quick Start

### 1. Host Verification (Ubuntu)

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r tools/requirements-lab.txt platformio==6.2.0
PYTHON=python sh tools/verify-local.sh
pio test -e native
```

### 2. Interactive Loopback Demo

```bash
python tools/lab.py demo --speed 4
```

Open `http://127.0.0.1:8080` in a browser to inspect the synthetic trials replayed through the compiled C classifier over a local MQTT broker.

### 3. Building and Flashing to ESP32

Copy [examples/node_lan.example.h](examples/node_lan.example.h) to `include/node_local.h`, fill in local Wi-Fi credentials, broker URI, and buzzer polarity (`BUZZER_ACTIVE_HIGH`), then build and flash the desired profile:

```bash
pio run -e esp32-scheduled-gas -t upload
pio device monitor -b 115200
```

## Documentation and References

- **Academic Report & Slides (in Vietnamese):** [docs/Report_HTN_final.pdf](docs/Report_HTN_final.pdf) · [docs/trinh-bay.pdf](docs/trinh-bay.pdf)
- **Hardware & Wiring:** [hardware/README.md](hardware/README.md) · [hardware/kicad/fire-node.pdf](hardware/kicad/fire-node.pdf) · [hardware/wiring/breadboard-wiring.md](hardware/wiring/breadboard-wiring.md)
- **Operation & Verification:** [docs/operations.md](docs/operations.md) · [docs/csv-analysis.md](docs/csv-analysis.md) · [docs/verification.md](docs/verification.md)
- **Experimental Dataset:** [data/README.md](data/README.md)
- **License:** Distributed under the [MIT License](LICENSE).
