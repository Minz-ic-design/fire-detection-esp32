#pragma once
#include <cmath>
#include <cstdint>
#include <cstddef>
using std::size_t;
constexpr int ADC_11db = 3;
inline void analogSetPinAttenuation(int, int) {}
inline uint32_t analogReadMilliVolts(int) { return 2400; }
inline uint32_t millis() { return 1000; }
inline int pdMS_TO_TICKS(int ms) { return ms; }
inline void vTaskDelay(int) {}
