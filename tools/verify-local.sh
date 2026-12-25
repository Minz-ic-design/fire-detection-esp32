#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python_cmd=${PYTHON:-python3}
sh tools/test-host.sh
c++ -std=c++17 -Wall -Wextra -Werror -Itools/test_support -Iinclude -Isrc \
    src/sensors.cpp tools/test_support/check_sensors.cpp -o build/check_sensors
./build/check_sensors
"$python_cmd" tools/test_support/check_serial.py
"$python_cmd" tools/test_support/check_energy.py
"$python_cmd" tools/test_support/check_trials.py
"$python_cmd" tools/check_detection.py
"$python_cmd" tools/analyze_captures.py --demo
"$python_cmd" tools/check_mqtt.py
"$python_cmd" tools/check_sleep.py
