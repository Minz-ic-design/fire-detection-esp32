#pragma once
#include <stdint.h>
struct Environment {
    uint32_t timestamp;
    float temp, rh;
    uint16_t gas, bus_mv;
    int16_t current_ma;
    bool climate_ok, meter_ok;
};
void initSensors();
Environment readEnvironment();
uint16_t readFlame();
