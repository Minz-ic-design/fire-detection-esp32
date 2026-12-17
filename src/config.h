#pragma once
#if __has_include("node_local.h")
#include "node_local.h"
#endif
#ifndef NODE_SSID
#define NODE_SSID ""
#define NODE_PASSWORD ""
#define NODE_BROKER_URI ""
#endif
#ifndef NODE_POWER_MODE
#define NODE_POWER_MODE 1  // 0 local, 1 modem sleep, 2 continuous Wi-Fi, 3 deep-sleep bench
#endif
#ifndef BUZZER_ACTIVE_HIGH
#define BUZZER_ACTIVE_HIGH 1
#endif

static_assert(NODE_POWER_MODE >= 0 && NODE_POWER_MODE <= 3, "Invalid NODE_POWER_MODE");
