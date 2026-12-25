#pragma once
#include <mqtt_client.h>
#include "network.h"

// Called before configuring normal digital outputs, including after deep sleep.
void restoreSleepPins();
void sleepControlBegin(esp_mqtt_client_handle_t client);
void sleepControlEvent(int32_t event, esp_mqtt_event_handle_t data);
void sleepControlTick(const Reading *reading, bool online);
