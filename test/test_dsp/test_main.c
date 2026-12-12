#include <math.h>
#include <stdio.h>
#include "dsp_logic.h"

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
    CHECK(dsp_classify(&detector, 1000, &env, wave(3000, 0, 0)) == STATE_SMOLDERING);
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

int main(void) {
#ifdef PIO_UNIT_TESTING
    UNITY_BEGIN();
#endif
    RUN_TEST(normal_background);
    RUN_TEST(steady_bright_light);
    RUN_TEST(band_selectivity);
    RUN_TEST(smoldering_ramp);
    RUN_TEST(flaming_requires_persistence);
    RUN_TEST(missing_window_restarts_timer);
#ifdef PIO_UNIT_TESTING
    return UNITY_END();
#else
    puts("6/6 tests passed");
    return 0;
#endif
}
