#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <cJSON.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_wifi.h>
#include <sys/time.h>
#include <ctype.h>
#include "config.h"
#include "pinout.h"
#include "sleep_control.h"
#include "sleep_policy.h"

#ifndef NODE_MQ2_WAKE_PIN
#define NODE_MQ2_WAKE_PIN -1
#endif
// Enable only after wiring a 3.3 V safe, active-low MQ-2 DO signal to GPIO32.
static_assert(NODE_MQ2_WAKE_PIN == -1 || NODE_MQ2_WAKE_PIN == 32, "MQ-2 wake pin must be GPIO32 or disabled");
namespace {
constexpr char config_topic[] = "htn/fire_node/sleep/config";
constexpr char clock_topic[] = "htn/fire_node/sleep/clock";
constexpr char status_topic[] = "htn/fire_node/sleep/status";
constexpr bool supported = NODE_POWER_MODE == 4;
struct Command { bool clock; char json[512]; };
QueueHandle_t commands;
esp_mqtt_client_handle_t mqtt;
Preferences preferences;
SleepSchedule schedule;
char config_id[41] = "";
RTC_DATA_ATTR bool clock_synced = false;
uint32_t quiet_since, last_status;
bool report_due = true, was_online = false;
volatile int acknowledged = -1;
int sleep_publication = -1;
uint32_t preparing_since;

bool integer(cJSON *root, const char *key, int minimum, int maximum, int &out) {
    const auto *item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsNumber(item) || item->valuedouble < minimum ||
        item->valuedouble > maximum || item->valuedouble != (int)item->valuedouble) return false;
    out = (int)item->valuedouble;
    return true;
}

bool applyConfig(const char *json, bool persist) {
    auto *root = cJSON_Parse(json);
    SleepSchedule next;
    int quiet = 0;
    auto *enabled = cJSON_GetObjectItemCaseSensitive(root, "enabled");
    auto *id = cJSON_GetObjectItemCaseSensitive(root, "id");
    bool valid = cJSON_IsObject(root) && cJSON_IsBool(enabled) && cJSON_IsString(id) &&
        strlen(id->valuestring) > 0 && strlen(id->valuestring) <= 40 &&
        integer(root, "start_min", 0, 1439, next.start_min) &&
        integer(root, "end_min", 0, 1439, next.end_min) &&
        integer(root, "utc_offset_min", -720, 840, next.utc_offset_min) &&
        integer(root, "quiet_s", 30, 86400, quiet);
    next.enabled = cJSON_IsTrue(enabled);
    next.quiet_s = quiet;
    valid = valid && validSchedule(next);
    if (valid) {
        for (const char *p = id->valuestring; *p; ++p)
            if (!isxdigit((unsigned char)*p) && *p != '-') valid = false;
    }
    if (valid) {
        // A replay of a retained configuration must not restart the quiet timer.
        if (strcmp(config_id, id->valuestring) != 0) {
            if (persist && preferences.putString("config", json) == 0) {
                cJSON_Delete(root);
                return false;
            }
            schedule = next;
            strlcpy(config_id, id->valuestring, sizeof(config_id));
            quiet_since = millis();
        }
        report_due = true;
    }
    cJSON_Delete(root);
    return valid;
}

bool inputsClear() {
    return digitalRead(PIN_FLAME_DO) == HIGH &&
           (NODE_MQ2_WAKE_PIN < 0 || digitalRead(NODE_MQ2_WAKE_PIN) == HIGH);
}

int report(const char *state) {
    char json[512];
    snprintf(json, sizeof(json),
        "{\"supported\":%s,\"state\":\"%s\",\"config_id\":\"%s\",\"enabled\":%s,"
        "\"start_min\":%d,\"end_min\":%d,\"quiet_s\":%lu,\"utc_offset_min\":%d,"
        "\"clock_synced\":%s,\"epoch_s\":%lld,\"wake_cause\":%d,\"gas_wake\":%s,\"source\":\"esp32\"}",
        supported ? "true" : "false", state, config_id, schedule.enabled ? "true" : "false",
        schedule.start_min, schedule.end_min, (unsigned long)schedule.quiet_s, schedule.utc_offset_min,
        clock_synced ? "true" : "false", (long long)time(nullptr),
        (int)esp_sleep_get_wakeup_cause(), NODE_MQ2_WAKE_PIN >= 0 ? "true" : "false");
    return esp_mqtt_client_publish(mqtt, status_topic, json, 0, 1, 1);
}

void enterSleep() {
    ESP_ERROR_CHECK(esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL));
    ESP_ERROR_CHECK(rtc_gpio_pullup_en(GPIO_NUM_33));
    ESP_ERROR_CHECK(rtc_gpio_pulldown_dis(GPIO_NUM_33));
    ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(GPIO_NUM_33, 0));
    if (NODE_MQ2_WAKE_PIN == 32) {
        // MQ-2 DO uses an external divider. Internal pulls would distort its
        // HIGH/LOW levels, particularly with high-value resistors.
        ESP_ERROR_CHECK(rtc_gpio_pullup_dis(GPIO_NUM_32));
        ESP_ERROR_CHECK(rtc_gpio_pulldown_dis(GPIO_NUM_32));
        ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup(1ULL << 32, ESP_EXT1_WAKEUP_ALL_LOW));
    }
    // Local alarm sampling remains live while the Wi-Fi driver shuts down.
    esp_wifi_stop();
    // Hold the actual module's inactive levels through deep sleep.
    for (int pin : {PIN_BUZZER, PIN_ALARM_LED}) {
        auto gpio = (gpio_num_t)pin;
        ESP_ERROR_CHECK(rtc_gpio_init(gpio));
        ESP_ERROR_CHECK(rtc_gpio_set_direction(gpio, RTC_GPIO_MODE_OUTPUT_ONLY));
        ESP_ERROR_CHECK(rtc_gpio_set_level(gpio, pin == PIN_BUZZER ? !BUZZER_ACTIVE_HIGH : 0));
        ESP_ERROR_CHECK(rtc_gpio_hold_en(gpio));
    }
    Serial.println("# Scheduled deep sleep: sensor wake only; no Wi-Fi; no timer wake");
    Serial.flush();
    // An asserted wake input at this boundary immediately wakes the MCU.
    esp_deep_sleep_start();
}
} // namespace

void restoreSleepPins() {
    for (auto pin : {GPIO_NUM_25, GPIO_NUM_26, GPIO_NUM_33, GPIO_NUM_32}) {
        if (pin == GPIO_NUM_32 && NODE_MQ2_WAKE_PIN < 0) continue;
        ESP_ERROR_CHECK(rtc_gpio_hold_dis(pin));
        ESP_ERROR_CHECK(rtc_gpio_deinit(pin));
    }
    if (supported) {
        pinMode(PIN_FLAME_DO, INPUT_PULLUP);
        if (NODE_MQ2_WAKE_PIN >= 0) pinMode(NODE_MQ2_WAKE_PIN, INPUT);
    }
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED) clock_synced = false;
}

void sleepControlBegin(esp_mqtt_client_handle_t client) {
    mqtt = client;
    commands = xQueueCreate(8, sizeof(Command));
    if (!commands) abort();
    quiet_since = millis();
    if (supported) {
        if (!preferences.begin("sleep", false)) abort();
        const String saved = preferences.getString("config", "");
        if (saved.length()) applyConfig(saved.c_str(), false);
    }
}

void sleepControlEvent(int32_t event, esp_mqtt_event_handle_t data) {
    if (event == MQTT_EVENT_CONNECTED) {
        esp_mqtt_client_subscribe(mqtt, config_topic, 1);
        esp_mqtt_client_subscribe(mqtt, clock_topic, 0);
    } else if (event == MQTT_EVENT_PUBLISHED) {
        acknowledged = data->msg_id;
    } else if (event == MQTT_EVENT_DATA && supported && data->current_data_offset == 0 &&
               data->data_len == data->total_data_len && data->data_len > 0 && data->data_len < 512) {
        Command cmd{};
        bool config = data->topic_len == (int)strlen(config_topic) &&
                      memcmp(data->topic, config_topic, data->topic_len) == 0;
        cmd.clock = data->topic_len == (int)strlen(clock_topic) &&
                    memcmp(data->topic, clock_topic, data->topic_len) == 0;
        if ((!config && !cmd.clock) || (cmd.clock && data->retain)) return;
        memcpy(cmd.json, data->data, data->data_len);
        xQueueSend(commands, &cmd, 0);
    }
}

void sleepControlTick(const Reading *r, bool online) {
    Command cmd{};
    while (xQueueReceive(commands, &cmd, 0)) {
        if (cmd.clock) {
            auto *root = cJSON_Parse(cmd.json);
            auto *epoch = cJSON_GetObjectItemCaseSensitive(root, "epoch_s");
            if (cJSON_IsNumber(epoch) && epoch->valuedouble >= 1704067200.0 &&
                epoch->valuedouble < 2145916800.0) {
                timeval tv{(time_t)epoch->valuedouble, 0};
                if (settimeofday(&tv, nullptr) == 0) clock_synced = true;
                report_due = true;
            }
            cJSON_Delete(root);
        } else if (!applyConfig(cmd.json, true)) {
            Serial.println("# Sleep config rejected");
        }
    }
    const uint32_t now = millis();
    // Missing/old data, sensor faults, warmup, pre-alert and active DO all veto
    // sleep. A wake starts a new stabilization and quiet interval.
    const bool safe = supported && r && now - r->packet.timestamp_ms < 1500 &&
        r->climate_ok && r->gas_ready && r->packet.state == STATE_NORMAL && inputsClear();
    if (!safe) quiet_since = now;
    const bool eligible = maySleep(schedule, time(nullptr), clock_synced, safe, now, quiet_since);
    if (!eligible && sleep_publication >= 0) {
        sleep_publication = -1;
        report_due = true;
    }
    if (online && (!was_online || report_due || now - last_status >= 10000)) {
        report(sleep_publication >= 0 ? "sleeping" : "awake");
        last_status = now;
        report_due = false;
    }
    was_online = online;
    if (!eligible) return;
    if (!online) { enterSleep(); return; }
    if (sleep_publication < 0) {
        acknowledged = -1;
        sleep_publication = report("sleeping");
        preparing_since = now;
    } else if (acknowledged == sleep_publication || now - preparing_since >= 3000) {
        enterSleep();
    }
}
