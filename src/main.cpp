#include <Arduino.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include "config.h"
#include "pinout.h"
#include "sample_window.h"
#include "sensors.h"
#include "network.h"
#include "sleep_control.h"

struct CsvRow {
    uint32_t ts;
    Environment env;
    uint16_t ir;
};
static QueueHandle_t environment, serial_rows;
static NetworkQueues network;
static TaskHandle_t sampling, environment_task, network_task;
static hw_timer_t *timer;
static const char header[] = "timestamp_ms,temp_c,humid_rh,mq2_mv,flame_raw_mv";
static constexpr uint32_t flame_adc_hz =
    FLAME_SAMPLE_HZ * (NODE_FLAME_OVERSAMPLE ? FLAME_OVERSAMPLE_FACTOR : 1);
static_assert(1000000u % flame_adc_hz == 0, "IR ADC rate must divide the timer clock");
static constexpr uint32_t flame_adc_period_us = 1000000u / flame_adc_hz;

static void IRAM_ATTR tick() {
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(sampling, &wake);
    if (wake) portYIELD_FROM_ISR();
}

static void envTask(void *) {
    TickType_t next = xTaskGetTickCount();
    for (;;) {
        Environment e = readEnvironment();
        xQueueOverwrite(environment, &e);
        vTaskDelayUntil(&next, pdMS_TO_TICKS(500));
    }
}

static void serialTask(void *) {
    bool started = false;
    int mode = 'C';
    uint32_t last_power_ts = UINT32_MAX;
    for (;;) {
        while (Serial.available()) {
            int cmd = Serial.read();
            if (cmd == 'C' || cmd == 'P' || cmd == 'D') {
                mode = cmd;
                started = false;
                last_power_ts = UINT32_MAX;
            }
            if (cmd == 'W' && network_task) {
                xTaskNotifyGive(network_task);
                Serial.println("# Wi-Fi bench: disconnect for 20 seconds, then reconnect automatically");
            }
        }
        CsvRow row;
        if (!xQueueReceive(serial_rows, &row, pdMS_TO_TICKS(25))) continue;
        if (!started) {
            if (mode == 'D')
                Serial.println("ts_ms,missed,jitter_violations,max_jitter_us,dropped_csv,min_heap,stack_adc,stack_env,stack_serial,stack_mqtt,state");
            else
                Serial.println(mode == 'P' ? "timestamp_ms,bus_mv,current_ma" : header);
            started = true;
        }
        if (mode == 'D') {
            if (last_power_ts == UINT32_MAX || row.ts - last_power_ts >= 1000) {
                Reading r{};
                if (xQueuePeek(network.latest, &r, 0)) {
                    Serial.printf("%lu,%lu,%lu,%lu,%lu,%lu,%u,%u,%u,%d,%u\n",
                        (unsigned long)r.packet.timestamp_ms, (unsigned long)r.missed_samples,
                        (unsigned long)r.jitter_violations, (unsigned long)r.max_jitter_us,
                        (unsigned long)r.dropped_csv, (unsigned long)ESP.getMinFreeHeap(),
                        (unsigned)uxTaskGetStackHighWaterMark(sampling),
                        (unsigned)uxTaskGetStackHighWaterMark(environment_task),
                        (unsigned)uxTaskGetStackHighWaterMark(nullptr),
                        network_task ? (int)uxTaskGetStackHighWaterMark(network_task) : -1, (unsigned)r.packet.state);
                    last_power_ts = row.ts;
                }
            }
            continue;
        }
        if (mode == 'P') {
            if (row.env.meter_ok && row.env.timestamp != last_power_ts) {
                Serial.printf("%lu,%u,%d\n", (unsigned long)row.env.timestamp,
                              row.env.bus_mv, row.env.current_ma);
                last_power_ts = row.env.timestamp;
            }
            continue;
        }
        if (!row.env.climate_ok) continue;
        Serial.printf("%lu,%.2f,%.2f,%u,%u\n", (unsigned long)row.ts, row.env.temp,
                      row.env.rh, row.env.gas, row.ir);
    }
}

static void sampleTask(void *) {
    AlarmController controller{};
    FlameDecimator decimator{};
    EnvFilter filter{};
    FireState_t state = STATE_NORMAL;
    uint32_t missed = 0, dropped = 0, last_us = 0, jitter_violations = 0, max_jitter = 0;
    bool previous_ok = false, gas_ready = false;
    for (;;) {
        uint32_t ticks = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        uint32_t us = micros(), ts = millis();
        uint16_t ir = readFlame();
        bool gap = ticks > 1 ||
                   (last_us && us - last_us > flame_adc_period_us * 3 / 2);
        if (gap) {
            missed += ticks > 1 ? ticks - 1 : 1;
        }
        if (last_us) {
            uint32_t elapsed = us - last_us;
            uint32_t jitter = elapsed > flame_adc_period_us
                ? elapsed - flame_adc_period_us : flame_adc_period_us - elapsed;
            if (jitter >= 200) ++jitter_violations;
            if (jitter > max_jitter) max_jitter = jitter;
        }
        last_us = us;
        if (NODE_FLAME_OVERSAMPLE && !flame_decimate(&decimator, ir, gap, &ir, &gap))
            continue;

        Environment e{};
        bool valid = xQueuePeek(environment, &e, 0) && e.climate_ok && ts - e.timestamp <= 1500;
        if (valid) {
            if (!filter.initialized || filter.timestamp_ms != e.timestamp)
                dsp_update_env(&filter, e.timestamp, e.temp, e.rh, e.gas);
        } else {
            filter = {};
        }
        // Initial heater stabilization period, independent of IR detection.
        if (ts >= 180000u) gas_ready = true;
        if (!gas_ready) filter.mq2_rate = 0;
        e.climate_ok = valid;
        CsvRow row{ts, e, ir};
        if (!xQueueSend(serial_rows, &row, 0)) ++dropped;
        AlarmOutput out{};
        if (!alarm_sample(&controller, &filter, ts, ir, valid, gap, &out)) continue;
        FireState_t next = out.state;
        const auto &f = out.flame;
        digitalWrite(PIN_BUZZER, BUZZER_ACTIVE_HIGH ? out.buzzer : !out.buzzer);
        digitalWrite(PIN_ALARM_LED, out.led);
        Reading r{};
        auto &p = r.packet;
        p.timestamp_ms = ts;
        p.temp_x100 = lroundf(e.temp * 100);
        p.humid_x100 = lroundf(e.rh * 100);
        p.temp_rate_x100 = lroundf(filter.temp_rate * 100);
        p.mq2_mv = e.gas;
        p.mq2_rate = lroundf(filter.mq2_rate);
        p.flame_dc_mv = lroundf(f.dc_mv);
        p.flame_flicker = lroundf(f.band_mv2);
        p.current_ma = e.current_ma;
        p.bus_mv = e.bus_mv;
        p.state = next;
        r.gas_ready = gas_ready;
        r.jitter_violations = jitter_violations;
        r.max_jitter_us = max_jitter;
        r.climate_ok = valid;
        r.meter_ok = e.meter_ok && ts - e.timestamp <= 1500;
        r.missed_samples = missed;
        r.dropped_csv = dropped;
        xQueueOverwrite(network.latest, &r);
        if (next != state || previous_ok != valid) xQueueSend(network.events, &r, 0);
        state = next;
        previous_ok = valid;
    }
}

void setup() {
    Serial.begin(115200);
    restoreSleepPins();
    digitalWrite(PIN_BUZZER, !BUZZER_ACTIVE_HIGH);
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_ALARM_LED, LOW);
    pinMode(PIN_ALARM_LED, OUTPUT);
    if (NODE_POWER_MODE == 3) {
        const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
        // EXT0 leaves the wake pin in the RTC mux after waking.
        ESP_ERROR_CHECK(rtc_gpio_deinit(GPIO_NUM_33));
        pinMode(PIN_FLAME_DO, INPUT_PULLUP);
        if (cause == ESP_SLEEP_WAKEUP_UNDEFINED && digitalRead(PIN_FLAME_DO) == HIGH) {
            ESP_ERROR_CHECK(rtc_gpio_pullup_en(GPIO_NUM_33));
            ESP_ERROR_CHECK(rtc_gpio_pulldown_dis(GPIO_NUM_33));
            ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(GPIO_NUM_33, 0));
            ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(60000000ULL));
            Serial.println("Deep sleep bench: Wi-Fi off; wake on 60 s timer or GPIO33 LOW");
            Serial.flush();
            esp_deep_sleep_start();
        }
        Serial.printf("Sleep bench active: wake cause=%d (2=GPIO33, 4=timer, 0=DO already LOW); starting sensors and Wi-Fi\n", (int)cause);
    }
    initSensors();
    environment = xQueueCreate(1, sizeof(Environment));
    serial_rows = xQueueCreate(64, sizeof(CsvRow));
    network = {xQueueCreate(1, sizeof(Reading)), xQueueCreate(16, sizeof(Reading))};
    if (!environment || !serial_rows || !network.latest || !network.events) abort();
    if (xTaskCreatePinnedToCore(envTask, "environment", 4096, nullptr, 2, &environment_task, 1) != pdPASS ||
        xTaskCreatePinnedToCore(serialTask, "csv", 4096, nullptr, 1, nullptr, 0) != pdPASS ||
        xTaskCreatePinnedToCore(sampleTask, "flame", 8192, nullptr, 4, &sampling, 1) != pdPASS)
        abort();
    if (NODE_POWER_MODE != 0 && NODE_SSID[0] && NODE_BROKER_URI[0])
        if (xTaskCreatePinnedToCore(networkTask, "mqtt", 6144, &network, 2, &network_task, 0) != pdPASS) abort();
    timer = timerBegin(0, 80, true);
    if (!timer) abort();
    timerAttachInterrupt(timer, tick, true);
    timerAlarmWrite(timer, flame_adc_period_us, true);
    timerAlarmEnable(timer);
}

void loop() {
    delay(1000);
}
