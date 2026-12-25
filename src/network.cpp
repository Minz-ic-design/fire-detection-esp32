#include <Arduino.h>
#include <WiFi.h>
#include <mqtt_client.h>
#include "network.h"
#include "config.h"
#include "sleep_control.h"

static EventGroupHandle_t connection;
static void onMqtt(void *, esp_event_base_t, int32_t event, void *data) {
    if (event == MQTT_EVENT_CONNECTED) xEventGroupSetBits(connection, 1);
    if (event == MQTT_EVENT_DISCONNECTED) xEventGroupClearBits(connection, 1);
    sleepControlEvent(event, static_cast<esp_mqtt_event_handle_t>(data));
}

static bool publish(esp_mqtt_client_handle_t client, const char *topic, const Reading &r) {
    const auto &p = r.packet;
    char current[16] = "null", voltage[16] = "null";
    char temp[16] = "null", rh[16] = "null", dt[16] = "null";
    if (r.climate_ok) {
        snprintf(temp, sizeof(temp), "%.2f", p.temp_x100 / 100.0);
        snprintf(rh, sizeof(rh), "%.2f", p.humid_x100 / 100.0);
        snprintf(dt, sizeof(dt), "%.2f", p.temp_rate_x100 / 100.0);
    }
    if (r.meter_ok) {
        snprintf(current, sizeof(current), "%d", p.current_ma);
        snprintf(voltage, sizeof(voltage), "%u", p.bus_mv);
    }
    const String ip = WiFi.localIP().toString();
    char json[768];
    int len = snprintf(json, sizeof(json),
        "{\"ts\":%lu,\"temp\":%s,\"rh\":%s,\"dT\":%s,\"mq2_mv\":%u,\"flame_dc\":%u,"
        "\"flicker\":%lu,\"curr_ma\":%s,\"bus_mv\":%s,\"state\":%u,\"climate_ok\":%s,"
        "\"missed_samples\":%lu,\"dropped_csv\":%lu,\"jitter_violations\":%lu,\"max_jitter_us\":%lu,\"gas_ready\":%s,"
        "\"meter_ok\":%s,\"wifi_ip\":\"%s\",\"wifi_rssi\":%d,\"source\":\"esp32\"}",
        (unsigned long)p.timestamp_ms, temp, rh, dt, p.mq2_mv, p.flame_dc_mv,
        (unsigned long)p.flame_flicker, current, voltage, p.state, r.climate_ok ? "true" : "false",
        (unsigned long)r.missed_samples, (unsigned long)r.dropped_csv,
        (unsigned long)r.jitter_violations, (unsigned long)r.max_jitter_us, r.gas_ready ? "true" : "false",
        r.meter_ok ? "true" : "false", ip.c_str(), WiFi.RSSI());
    return len > 0 && len < (int)sizeof(json) &&
           esp_mqtt_client_publish(client, topic, json, len, 0, 0) >= 0;
}

void networkTask(void *arg) {
    auto &q = *static_cast<NetworkQueues *>(arg);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(NODE_SSID, NODE_PASSWORD);
    WiFi.setSleep(NODE_POWER_MODE == 1);
    connection = xEventGroupCreate();
    esp_mqtt_client_config_t config{};
    config.uri = NODE_BROKER_URI;
    auto client = esp_mqtt_client_init(&config);
    if (!connection || !client) abort();
    sleepControlBegin(client);
    esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, onMqtt, nullptr);
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));
    bool was_online = false;
    uint32_t last = 0, wifi_attempt = millis();
    bool paused = false;
    uint32_t paused_since = 0;
    for (;;) {
        // UART bench command leaves acquisition and local alarm tasks running.
        if (ulTaskNotifyTake(pdTRUE, 0)) {
            esp_mqtt_client_stop(client);
            WiFi.setAutoReconnect(false);
            WiFi.disconnect(true);
            paused = true;
            paused_since = millis();
        }
        if (paused) {
            if (millis() - paused_since < 20000u) {
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            WiFi.mode(WIFI_STA);
            WiFi.setAutoReconnect(true);
            WiFi.begin(NODE_SSID, NODE_PASSWORD);
            WiFi.setSleep(NODE_POWER_MODE == 1);
            ESP_ERROR_CHECK(esp_mqtt_client_start(client));
            wifi_attempt = millis();
            paused = false;
        }
        if (!WiFi.isConnected() && millis() - wifi_attempt >= 10000) {
            WiFi.reconnect();
            wifi_attempt = millis();
        }
        bool online = xEventGroupGetBits(connection) & 1;
        Reading r{};
        if (online) {
            while (xQueueReceive(q.events, &r, 0) == pdTRUE)
                publish(client, "htn/fire_node/alert", r);
            if (xQueuePeek(q.latest, &r, 0) == pdTRUE) {
                uint32_t interval = NODE_POWER_MODE >= 2 || r.packet.state != STATE_NORMAL ? 1000 : 10000;
                if ((!was_online || millis() - last >= interval) &&
                    publish(client, "htn/fire_node/telemetry", r)) last = millis();
            }
        } else {
            // Send current state on reconnect. Offline events have no delivery guarantee.
            while (xQueueReceive(q.events, &r, 0) == pdTRUE) {}
        }
        was_online = online;
        Reading current{};
        bool have_current = xQueuePeek(q.latest, &current, 0) == pdTRUE;
        sleepControlTick(have_current ? &current : nullptr, online);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
