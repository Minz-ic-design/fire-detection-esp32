#pragma once
#include <stdint.h>

typedef uint8_t FireState_t;
enum {
    STATE_NORMAL = 0,
    STATE_PRE_ALERT,
    STATE_SMOLDERING,
    STATE_FLAMING
};

// In-memory FreeRTOS queue item. Serialize named fields for transport.
typedef struct {
    uint32_t timestamp_ms;
    int16_t temp_x100;        // 0.01 C
    uint16_t humid_x100;      // 0.01 %RH
    int16_t temp_rate_x100;   // 0.01 C/s
    uint16_t mq2_mv;
    int32_t mq2_rate;         // mV/s
    uint16_t flame_dc_mv;     // 3300 minus average raw mV
    uint32_t flame_flicker;   // mean-square band energy, mV^2
    uint16_t bus_mv;
    int16_t current_ma;
    FireState_t state;
} TelemetryPacket_t;
