# Module Wiring Schematic · Rev A

[Schematic PDF](fire-node.pdf) · [KiCad 7 Source](fire-node.kicad_sch) · [GPIO Pin Mapping](../../include/pinout.h)

Labels sharing the same name belong to the same electrical net. Module pin labels match the silkscreen markings on the breakout headers. The schematic represents breadboard-level connections using embedded module symbols in KiCad.

- R1 and R2 are 10 kΩ each. MQ-2 AO connects through R1 to GPIO34, with R2 pulling GPIO34 to GND. Under a nominal 5 V output, GPIO34 receives 2.50 V. Logged CSV values for `mq2_mv` reflect the divided voltage at the ADC input.
- R3 (1 kΩ) and C1 (4.7 µF) form an RC low-pass filter on Flame AO prior to GPIO35. The nominal cutoff frequency is 33.86 Hz, providing approximately 9.88 dB attenuation at 100 Hz. Signal drive impedance, ADC loading, component tolerances, and ambient noise should be verified on the assembled hardware.
- Jumper J2 can be opened to measure deep-sleep current with the MQ-2 heater load disconnected. Supply J1 feeds `LOAD_5V` through the INA219 shunt. Disconnect J1 when powering or flashing over USB, and disconnect the USB power line when measuring current from an external supply. Power INA219 logic VCC from 3V3 during I²C bring-up.
- The buzzer module requires a 3.3 V-compatible control signal. Configure polarity via `BUZZER_ACTIVE_HIGH` after verifying the module's trigger level.
- Before connecting MQ-2 AO to GPIO34, test the voltage divider independently using a 5.00 V reference input, confirm approximately 2.50 V at the midpoint relative to GND, and disconnect power before reconnecting the ADC pin. Verify the VIN and 3V3 pin labels on the specific ESP32 board in use.

From the repository root, run the analog and netlist checks:

```sh
python3 tools/test_support/check_spice.py
mkdir -p build
kicad-cli sch export netlist --format kicadxml -o build/fire-node.xml hardware/kicad/fire-node.kicad_sch
python3 tools/test_support/check_netlist.py build/fire-node.xml
```
