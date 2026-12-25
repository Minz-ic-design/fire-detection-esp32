# Hardware Design and Wiring Documentation

This directory holds the electrical schematic, analog front-end SPICE model, and breadboard assembly guide for the ESP32 fire-detection node (Rev A).

| Artifact | Path | Description |
| --- | --- | --- |
| KiCad 7 Schematic | [kicad/fire-node.kicad_sch](kicad/fire-node.kicad_sch) · [PDF](kicad/fire-node.pdf) · [Design notes](kicad/README.md) | 15-net, 50-pin schematic including the MQ-2 resistive voltage divider (R1/R2 = 10 kΩ) and the infrared low-pass RC filter (R3 = 1 kΩ, C1 = 4.7 µF). |
| Analog SPICE Netlist | [analog.cir](analog.cir) | ngspice model verifying the 5 V to 2.5 V resistive divider ratio and the 33.863 Hz cutoff frequency of the IR anti-aliasing filter. |
| Breadboard Wiring Guide | [wiring/so-do-mach-chi-tiet.png](wiring/so-do-mach-chi-tiet.png) · [Assembly instructions](wiring/breadboard-wiring.md) | Visual wiring diagram and step-by-step breadboard assembly checklist matching [`include/pinout.h`](../include/pinout.h). |
