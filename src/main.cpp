#include <Arduino.h>
#include "pinout.h"
#include "dsp_logic.h"

void setup() {
    Serial.begin(115200);
    // Same DSP library as the PC tests. One constant, synthetic window.
    static uint16_t samples[FLAME_WINDOW];
    for (auto &sample : samples) sample = 3000;
    FlameFeatures features = dsp_flame_features(samples);
    Serial.printf("Stage 0 synthetic: IR=%.0f mV, band=%.0f mV^2\n",
                  features.dc_mv, features.band_mv2);
}

void loop() {
    delay(1000);
}
