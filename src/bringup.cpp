#include <Arduino.h>
#include <Wire.h>
#include "pinout.h"
#include "config.h"

static void probe(uint8_t address, const char *label) {
    Wire.beginTransmission(address);
    uint8_t result = Wire.endTransmission();
    Serial.printf("%s 0x%02X I2C result=%u (0=ACK)\n", label, address, result);
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_ALARM_LED, OUTPUT);
    digitalWrite(PIN_ALARM_LED, LOW);
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, !BUZZER_ACTIVE_HIGH);
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setTimeOut(30);
    Serial.println("Bench commands: I = probe SHT30/INA219, L = LED pulse, B = buzzer pulse");
}

void loop() {
    int command = Serial.read();
    if (command == 'I') {
        probe(ADDRESS_SHT30, "SHT30");
        probe(ADDRESS_INA219, "INA219");
    } else if (command == 'L' || command == 'B') {
        bool buzzer = command == 'B';
        int pin = buzzer ? PIN_BUZZER : PIN_ALARM_LED;
        bool level = buzzer ? BUZZER_ACTIVE_HIGH : HIGH;
        digitalWrite(pin, level);
        delay(300);
        digitalWrite(pin, !level);
        Serial.println("Pulse complete");
    }
    delay(10);
}
