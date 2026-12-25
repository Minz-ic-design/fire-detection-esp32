# ESP32 Hardware Experimental Dataset

This directory contains the normalized hardware records used to verify and reproduce the experimental results reported in [Report_HTN_final.pdf](../docs/Report_HTN_final.pdf) (in Vietnamese). Local area network IP addresses in MQTT and metadata logs have been replaced with RFC 5737 documentation addresses (`192.0.2.10`).

| Directory | Contents |
| --- | --- |
| [`guided-wifi-trials/`](guided-wifi-trials) | Four Wi-Fi/MQTT trial captures: ambient background (`01-background`), steady illumination (`02-steady-light`), thermal stimulus (`03-gas-only`, retaining original trial identifier), and MQTT broker disconnect/recovery (`04-mqtt-reconnect`). |
| [`usb-captures/`](usb-captures) | Four 100 Hz USB Serial sensor streams (`01-normal.csv` through `04-smoke-and-heat.csv`, 19,504 samples total) and the diagnostic preflight log (`preflight-diagnostics-30min.csv`). |
| [`scheduled-sleep/`](scheduled-sleep) | Deep-sleep schedule observation (`mq2-wake-observation.json`) and EXT1 wake confirmation triggered via `GPIO32` (`mq2-wake-confirmed.json`). |
