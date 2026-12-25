# Breadboard Assembly Guide

- **Reference Diagrams:** [Visual Wiring Diagram](so-do-mach-chi-tiet.png) · [KiCad Schematic Rev A (PDF)](../kicad/fire-node.pdf)
- **GPIO Assignment:** [include/pinout.h](../../include/pinout.h)

---

## 1. Breadboard Layout and Power Rail Convention

Use **two 830-point MB-102 breadboards** placed side by side:

- **Breadboard 1 (MCU):** Seat the ESP32 DevKit straddling the center channel (left header pins in row `B` or `C`, right pins in row `H` or `I`), with the **Micro-USB port facing outward** for cable access.
  - **Top power rail (`+` / `-`):** Designated **`+5V`** and **`GND`**.
  - **Bottom power rail (`+` / `-`):** Designated **`+3.3V`** *(label the bottom `+` rail clearly to prevent accidental 5 V connection)* and **`GND`**.
- **Breadboard 2 (Sensors and Analog Front-End):** Mount `SHT30`, `INA219`, the `MQ-2` voltage divider (`2 x 10 kΩ`), the `Flame` RC filter (`1 kΩ + 4.7 µF`), active buzzer, and status LED.

> **Common breadboard assembly issues to verify beforehand:**
> 1. **Split power rails:** Many 830-point breadboards split the horizontal `+`/`-` rails at the midpoint (between columns 30 and 31). If the printed red/blue lines are discontinuous, bridge the gaps with short jumper wires.
> 2. **Common ground reference:** Run black jumper wires linking the `-` (`GND`) rails across Breadboard 1 (top and bottom) and Breadboard 2.
> 3. **Unsoldered breakout headers:** Solder 2.54 mm male pin headers onto `SHT30` and `INA219` before inserting them into the breadboard.

---

## 2. Passive Component Identification

Verify resistor values with a multimeter ($\Omega$ range) prior to insertion rather than relying solely on color bands.

| Component | Identification | Polarity |
| :--- | :--- | :--- |
| **10 kΩ resistor** *(5-band, 1%)* | Brown – Black – Black – Red – Brown ($\approx 10.0\ \mathrm{k}\Omega$) | Non-polarized |
| **1 kΩ resistor** *(4-band, 5%)* | Brown – Black – Red – Gold ($\approx 1.0\ \mathrm{k}\Omega$) | Non-polarized |
| **4.7 kΩ resistor** *(5-band, 1%)* | Yellow – Violet – Black – Brown – Brown ($\approx 4.7\ \mathrm{k}\Omega$) | Non-polarized |
| **470 µF & 4.7 µF electrolytic capacitors** | Cylindrical package with value markings | **Polarized:** Longer lead is **`(+)`**; shorter lead (marked with the `-` stripe) connects to **`GND`**. |
| **100 nF ceramic capacitor** | Small orange/yellow disc marked **`104`** | Non-polarized |
| **5 mm Red LED** | Two-lead LED package | **Polarized:** Longer lead is **`Anode (+)`**; shorter lead (flat rim side) is **`Cathode (-)`** to **`GND`**. |

---

## 3. Step-by-Step Wiring Procedure

### Step 1: Power Rails and Decoupling Capacitors
| Point A | Point B | Wire Color | Notes |
| :--- | :--- | :---: | :--- |
| ESP32 `VIN` | **`+5V`** rail (Breadboard 1 top) | Red | Powered via USB during bring-up/DSP stages; fed from `INA219 VIN-` during current measurements. |
| ESP32 `3V3` | **`+3.3V`** rail (Breadboard 1 bottom) | Orange | Regulated 3.3 V supply for sensors. |
| ESP32 `GND` (both sides) | **`GND`** rails (top & bottom, both boards) | Black | Common ground plane across all modules. |
| **`470 µF`** capacitor `(+)` | **`+5V`** rail | *(direct)* | Place close to ESP32 `VIN`–`GND`. |
| **`470 µF`** capacitor `(-)` | **`GND`** rail | *(direct)* | Verify `-` stripe orientation to `GND`. |
| **`100 nF (104)`** capacitor | **`+3.3V`** to **`GND`** | *(direct)* | Place close to ESP32 `3V3`–`GND`. |

---

### Step 2: Shared I²C Bus (`SHT30` + `INA219`)
Both `SHT30` (`0x44`) and `INA219` (`0x40`) share the `SDA` and `SCL` lines:

| Module | Module Pin | Connection | Wire Color | Notes |
| :--- | :--- | :--- | :---: | :--- |
| **SHT30 Mini** | `VIN` | **`+3.3V`** rail | Orange | Supports 2.4–5.5 V; powered at 3.3 V for logic consistency. |
| **SHT30 Mini** | `GND` | **`GND`** rail | Black | — |
| **SHT30 Mini** | `SCL` | ESP32 **`D22`** (`GPIO22`) | Cyan | Shared row with `INA219 SCL`. |
| **SHT30 Mini** | `SDA` | ESP32 **`D21`** (`GPIO21`) | Blue | Shared row with `INA219 SDA`. |
| **INA219** | `VCC` | **`+3.3V`** rail | Orange | — |
| **INA219** | `GND` | **`GND`** rail | Black | — |
| **INA219** | `SCL` | ESP32 **`D22`** (`GPIO22`) | Cyan | Shared `SCL` bus with `SHT30`. |
| **INA219** | `SDA` | ESP32 **`D21`** (`GPIO21`) | Blue | Shared `SDA` bus with `SHT30`. |

*(Note: Most `SHT30` and `INA219` breakout boards include onboard pull-up resistors. Add external $4.7\ \mathrm{k}\Omega$ pull-ups from `GPIO21` and `GPIO22` to `3.3V` only if the I²C scan fails to detect either address.)*

---

### Step 3: `MQ-2` Sensor and `2 x 10 kΩ` Protective Voltage Divider

> **Caution:** `MQ-2` operates at 5 V and its `AO` output can approach 5 V. **Never connect `MQ-2 AO` directly to an ESP32 3.3 V ADC pin.**

1. Connect `MQ-2 AO` to resistor `R1` (10 kΩ). Label the opposite terminal node `H2` (connect to `GPIO34` only after verification).
2. Connect resistor `R2` (10 kΩ) from node `H2` to `GND`. Equal resistor values divide the input voltage by two.
3. Before attaching `AO` or `GPIO34`, apply a known 5.00 V test input to the top of `R1` and measure `H2` against `GND` (expected $\approx 2.50\ \mathrm{V}$). Remove power before completing the connection to `GPIO34`.
4. Connect `MQ-2 VCC` to `+5V` through removable jumper `J2` and `GND` to the common ground rail. Leave `MQ-2 DO` unconnected unless configuring `esp32-scheduled-gas` (which requires a 5 V-to-3.3 V level shifter or verified divider into `GPIO32`).

---

### Step 4: `LM393 / YG1006` Flame Sensor and RC Low-Pass Filter

Use 20 cm male-to-female jumpers so the photodiode can be aimed toward test light sources:
1. **`VCC`** $\to$ **`+3.3V`** rail *(do not apply 5 V)*.
2. **`GND`** $\to$ **`GND`** rail.
3. **`DO`** $\to$ ESP32 **`D33`** (`GPIO33`, used for EXT0 deep-sleep wakeup).
4. **RC filter on `AO` (attenuates 100 Hz mains lighting ripple):**
   - Route Flame `AO` to tie-point row `F1`.
   - Connect **`R3` (1 kΩ)** between row `F1` and row `F2`.
   - Insert **`4.7 µF` capacitor**: longer lead `(+)` into row `F2`, shorter lead `(-)` to `GND`.
   - Wire row `F2` to ESP32 **`D35`** (`GPIO35`).

---

### Step 5: Active Buzzer and Alarm Status LED
| Component | Pin | Connection | Wire Color | Notes |
| :--- | :--- | :--- | :---: | :--- |
| **Active Buzzer** | `VCC` | **`+3.3V`** rail | Orange | Rated for 3.3–5 V operation. |
| **Active Buzzer** | `GND` | **`GND`** rail | Black | — |
| **Active Buzzer** | `I/O` (`SIG`) | ESP32 **`D25`** (`GPIO25`) | Blue | Verify active-high vs. active-low trigger polarity (`BUZZER_ACTIVE_HIGH`) during bring-up. |
| **5 mm Red LED** | Anode `(+)` | Via **`1 kΩ`** current-limiting resistor $\to$ ESP32 **`D26`** (`GPIO26`) | Green | Protects GPIO output current. |
| **5 mm Red LED** | Cathode `(-)` | **`GND`** rail | Black | — |

*(Leave `GPIO27` unconnected by default unless an optional 5 V heater-control relay is fitted.)*

---

### Step 6: I²C Verification and Supply Current Measurement

- For I²C address verification, power INA219 logic `VCC` from `3.3V` with `GND`/`SDA`/`SCL` connected; `VIN+` and `VIN-` may remain unconnected when checking ACK at `0x40`.
- For full-node current measurement, disconnect USB power from the ESP32 board and route the external `+5V` supply in series: `+5V supply` $\to$ `INA219 VIN+` $\to$ `INA219 VIN-` $\to$ `+5V` rail feeding ESP32 `VIN` and `MQ-2` jumper `J2`, sharing a common `GND`.
- When measuring deep-sleep current with `MQ-2` disconnected (`J2` open), record the load state explicitly and capture sleep-state microamp/milliamp readings with an external ammeter.

---

## 4. Pre-Power-Up Inspection Checklist

1. Double-check silkscreen pin labels on the ESP32 board: `D34`, `D35`, `D33`, `D25`, `D26`, `D21`, `D22`, `3V3`, `VIN`, `GND`.
2. With all power disconnected, check resistance between each power rail (`+5V`, `+3.3V`) and `GND`. Capacitors may cause a brief meter beep; a persistent near-0 Ω reading indicates a short circuit that must be resolved before powering on.
3. Verify polarity on both electrolytic capacitors (`470 µF`, `4.7 µF`) and the red LED.
4. Confirm the 2.50 V midpoint voltage at `H2` under a 5.00 V test input before connecting `GPIO34`.
