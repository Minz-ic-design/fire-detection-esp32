#include <Arduino.h>
#include <Wire.h>
#include "pinout.h"
#include "sensors.h"

static bool command(uint8_t addr, const uint8_t *data, size_t count) {
    Wire.beginTransmission(addr);
    Wire.write(data, count);
    return Wire.endTransmission() == 0;
}

static uint8_t crc8(const uint8_t *data) {
    uint8_t crc = 0xff;
    for (int i = 0; i < 2; ++i) {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j)
            crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
    }
    return crc;
}

static bool readClimate(Environment &e) {
    const uint8_t start[] = {0x24, 0x00};
    if (!command(ADDRESS_SHT30, start, sizeof(start))) return false;
    vTaskDelay(pdMS_TO_TICKS(20));
    if (Wire.requestFrom((uint8_t)ADDRESS_SHT30, (uint8_t)6) != 6) return false;
    uint8_t buf[6];
    for (auto &v : buf) v = Wire.read();
    if (crc8(buf) != buf[2] || crc8(buf + 3) != buf[5]) return false;
    e.temp = -45.0f + 175.0f * ((buf[0] << 8) | buf[1]) / 65535.0f;
    e.rh = 100.0f * ((buf[3] << 8) | buf[4]) / 65535.0f;
    return e.temp >= -40.0f && e.temp <= 125.0f;
}

static bool readRegister(uint8_t reg, uint16_t &value) {
    Wire.beginTransmission(ADDRESS_INA219);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom((uint8_t)ADDRESS_INA219, (uint8_t)2) != 2) return false;
    uint16_t high = Wire.read();
    value = (high << 8) | Wire.read();
    return true;
}

void initSensors() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setTimeOut(30);
    analogSetPinAttenuation(PIN_MQ2_AO, ADC_11db);
    analogSetPinAttenuation(PIN_FLAME_AO, ADC_11db);
    // Initialize ADC1 calibration before the two sampling tasks start.
    (void)analogReadMilliVolts(PIN_FLAME_AO);
}

uint16_t readFlame() {
    return analogReadMilliVolts(PIN_FLAME_AO);
}

Environment readEnvironment() {
    Environment e{};
    e.climate_ok = readClimate(e);
    uint32_t sum = 0;
    for (unsigned i = 0; i < 16; ++i) sum += analogReadMilliVolts(PIN_MQ2_AO);
    e.gas = (sum + 8) / 16;
    // 0.10 ohm shunt, current LSB 100 uA -> calibration 4096.
    const uint8_t calibration[] = {0x05, 0x10, 0x00};
    uint16_t cal, bus, current;
    bool configured = readRegister(0x05, cal) && cal == 4096;
    if (!configured) {
        const uint8_t config[] = {0x00, 0x39, 0x9f};
        if (command(ADDRESS_INA219, config, sizeof(config)))
            command(ADDRESS_INA219, calibration, sizeof(calibration));
    }
    e.meter_ok = configured &&
                 readRegister(0x02, bus) && (bus & 2) && !(bus & 1) &&
                 readRegister(0x04, current);
    if (e.meter_ok) {
        e.bus_mv = (bus >> 3) * 4;
        e.current_ma = lroundf((int16_t)current / 10.0f);
    }
    e.timestamp = millis();
    return e;
}
