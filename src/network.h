#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "system_types.h"
struct Reading {
    TelemetryPacket_t packet;
    bool climate_ok, meter_ok, gas_ready;
    uint32_t missed_samples, dropped_csv, jitter_violations, max_jitter_us;
};
struct NetworkQueues {
    QueueHandle_t latest, events;
};
void networkTask(void *queues);
