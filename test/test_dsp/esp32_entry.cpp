#ifdef ARDUINO
#include <Arduino.h>
extern "C" int run_dsp_tests(void);

void setup() {
    Serial.begin(115200);
    run_dsp_tests();
    Serial.flush();
}

void loop() {
    delay(1000);
}
#endif
