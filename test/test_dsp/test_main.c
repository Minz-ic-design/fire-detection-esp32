#include <math.h>
#include <stdio.h>
#include "sample_window.h"

#ifdef PIO_UNIT_TESTING
#include <unity.h>
#define CHECK(expr) TEST_ASSERT_TRUE(expr)
void setUp(void) {}
void tearDown(void) {}
#else
#include <stdlib.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d FAIL %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)
#define RUN_TEST(fn) do { fn(); puts("PASS " #fn); } while (0)
#endif

static FlameFeatures wave(float mean, unsigned bin, float amplitude) {
    uint16_t samples[FLAME_WINDOW];
    for (unsigned i = 0; i < FLAME_WINDOW; ++i) {
        float phase = 6.28318530718f * bin * i / FLAME_WINDOW;
        samples[i] = (uint16_t)lroundf(mean + amplitude * sinf(phase));
    }
    return dsp_flame_features(samples);
}

static void normal_background(void) {
    EnvFilter env = {0};
    FireDetector detector = {0};
    dsp_update_env(&env, 0, 26, 60, 700);
    CHECK(dsp_classify(&detector, 0, &env, wave(3000, 0, 0)) == STATE_NORMAL);
    CHECK(wave(3350, 0, 0).dc_mv == 0);
}

static void steady_bright_light(void) {
    FlameFeatures f = wave(1000, 0, 0);
    FireDetector detector = {0};
    EnvFilter env = {0};
    CHECK(fabsf(f.dc_mv - 2300) < 1 && f.band_mv2 < 1);
    CHECK(dsp_classify(&detector, 0, &env, f) == STATE_PRE_ALERT);
}

static void band_selectivity(void) {
    // FFT bins 10 and 32 correspond to 7.8125 Hz and 25 Hz.
    CHECK(fabsf(wave(1000, 10, 200).band_mv2 - 20000) < 100);
    CHECK(wave(1000, 32, 200).band_mv2 < 1);
}

static void smoldering_ramp(void) {
    EnvFilter env = {0};
    FireDetector detector = {0};
    dsp_update_env(&env, 0, 25, 60, 600);
    dsp_update_env(&env, 1000, 26, 59, 800);
    CHECK(env.temp_c > 25 && env.temp_c < 26);
    for (unsigned sec = 1; sec <= 6; ++sec) {
        dsp_update_env(&env, sec * 1000, 25 + sec, 60 - sec, 600 + 200 * sec);
        FireState_t state = dsp_classify(&detector, sec * 1000, &env, wave(3000, 0, 0));
        CHECK(state == (sec == 6 ? STATE_SMOLDERING : STATE_PRE_ALERT));
    }
}

static void flaming_requires_persistence(void) {
    EnvFilter env = {0};
    FireDetector detector = {0};
    FlameFeatures f = wave(1000, 10, 200);
    dsp_update_env(&env, 0, 24, 60, 700);
    for (unsigned sec = 1; sec <= 3; ++sec) {
        dsp_update_env(&env, sec * 1000, 24 + sec, 60, 700);
        FireState_t state = dsp_classify(&detector, sec * 1000, &env, f);
        CHECK(state == (sec == 3 ? STATE_FLAMING : STATE_PRE_ALERT));
    }
    CHECK(dsp_classify(&detector, 3100, &env, wave(1000, 0, 0)) == STATE_PRE_ALERT);
    CHECK(dsp_classify(&detector, 3200, &env, f) == STATE_PRE_ALERT);
}

static void missing_window_restarts_timer(void) {
    EnvFilter env = {0};
    FireDetector detector = {0};
    FlameFeatures f = wave(1000, 10, 200);
    dsp_update_env(&env, 0, 24, 60, 700);
    dsp_update_env(&env, 1000, 25, 60, 700);
    CHECK(dsp_classify(&detector, 1000, &env, f) == STATE_PRE_ALERT);
    dsp_update_env(&env, 4000, 28, 60, 700);
    CHECK(dsp_classify(&detector, 4000, &env, f) == STATE_PRE_ALERT);
}

static void smoke_interruption_resets_confirmation(void) {
    FireDetector detector = {0};
    EnvFilter env = {.initialized = true, .temp_rate = 1, .mq2_rate = 100};
    FlameFeatures dark = {0};
    for (unsigned sec = 0; sec <= 10; ++sec) {
        env.timestamp_ms = sec * 1000;
        env.mq2_rate = sec == 4 ? 0 : 100;
        FireState_t state = dsp_classify(&detector, env.timestamp_ms, &env, dark);
        CHECK(state == (sec == 10 ? STATE_SMOLDERING : STATE_PRE_ALERT));
    }
}

static void environment_window_and_clock_wrap(void) {
    EnvFilter env = {0};
    const uint32_t start = UINT32_MAX - 3200u;
    float baseline_at_one_second = 0;
    for (unsigned i = 0; i <= 12; ++i) {
        dsp_update_env(&env, start + 500u * i, 25 + i, 60, 600);
        if (i == 2) baseline_at_one_second = env.temp_c;
    }
    CHECK(env.count == ENV_HISTORY);
    CHECK(fabsf(env.temp_rate - (env.temp_c - baseline_at_one_second) / 5.0f) < 1e-4f);
    dsp_update_env(&env, start + 8500u, 40, 50, 800);
    CHECK(env.count == 1 && env.temp_rate == 0 && env.mq2_rate == 0);
}

static void local_alarm_on_sensor_failure_and_gap(void) {
    AlarmController controller = {0};
    EnvFilter env = {.initialized = true, .fast_temp_rate = 1};
    AlarmOutput out = {0};
    for (unsigned i = 0; i <= 600; ++i) {
        uint32_t ts = i * 10;
        env.timestamp_ms = ts;
        uint16_t ir = (uint16_t)(1000 + 200 * sinf(i * 0.31415927f));
        bool valid = i < 400;
        bool emitted = alarm_sample(&controller, &env, ts, ir, valid, i == 430, &out);
        if (i >= 430 && i < 557) CHECK(!emitted);
        if (emitted && i >= 350) CHECK(out.buzzer && out.led && out.state == STATE_FLAMING);
    }
    for (unsigned i = 601; i < 801; ++i) {
        env.timestamp_ms = i * 10;
        alarm_sample(&controller, &env, i * 10, 3000, true, false, &out);
    }
    CHECK(out.state == STATE_NORMAL && !out.buzzer);
}

#ifdef ARDUINO
int run_dsp_tests(void) {
#else
int main(void) {
#endif
#ifdef PIO_UNIT_TESTING
    UNITY_BEGIN();
#endif
    RUN_TEST(normal_background);
    RUN_TEST(steady_bright_light);
    RUN_TEST(band_selectivity);
    RUN_TEST(smoldering_ramp);
    RUN_TEST(flaming_requires_persistence);
    RUN_TEST(missing_window_restarts_timer);
    RUN_TEST(smoke_interruption_resets_confirmation);
    RUN_TEST(environment_window_and_clock_wrap);
    RUN_TEST(local_alarm_on_sensor_failure_and_gap);
#ifdef PIO_UNIT_TESTING
    return UNITY_END();
#else
    puts("9/9 tests passed");
    return 0;
#endif
}
