// Sensor adapter for the esp32-sim environment only. Executes the production
// timer, queues, DSP and output tasks against a deterministic stimulus.
#include <Arduino.h>
#include "../sensors.h"

static uint32_t start_ms;

void initSensors() {
    start_ms = millis();
}

uint16_t readFlame() {
    uint32_t ms = millis() - start_ms;
    if (ms < 5000) return 3000;
    float cycles = ((ms - 5000) % 200) / 200.0f;
    return lroundf(1000 + 200 * sinf(cycles * 6.2831853f));
}

Environment readEnvironment() {
    Environment env{};
    env.timestamp = millis();
    uint32_t ms = env.timestamp - start_ms;
    env.temp = 26.0f + (ms > 5000 ? (ms - 5000) / 2000.0f : 0.0f);
    env.rh = 60;
    env.gas = 600;
    env.climate_ok = true;
    return env;
}
