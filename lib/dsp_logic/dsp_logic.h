#pragma once
#include <stdbool.h>
#include "system_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { FLAME_WINDOW = 128, FLAME_SAMPLE_HZ = 100, FLAME_HOP = 8, ENV_HISTORY = 11 };
typedef struct {
    float dc_mv;
    float band_mv2;
} FlameFeatures;

typedef struct {
    uint32_t timestamp_ms;
    float temp_c, humid_rh, mq2_mv;
} EnvPoint;

typedef struct {
    bool initialized;
    uint32_t timestamp_ms;
    float temp_c, humid_rh, mq2_mv;
    EnvPoint history[ENV_HISTORY];  // 5 s of EMA values at 2 Hz
    unsigned oldest, count;
    float previous_temp_c, fast_temp_rate;  // 1 s smoothed slope for flame confirmation
    float temp_rate, humid_rate, mq2_rate;  // per second
} EnvFilter;

typedef struct {
    bool tracking, tracking_smoke;
    uint32_t since_ms, smoke_since_ms, last_ms;
} FireDetector;

// Supply 128 consecutive raw samples at 10 ms intervals, in millivolts.
FlameFeatures dsp_flame_features(const uint16_t raw_mv[FLAME_WINDOW]);
// Supply new environment readings at 500 ms intervals.
// Zero-initialize EnvFilter and FireDetector before first use.
void dsp_update_env(EnvFilter *env, uint32_t now_ms, float temp_c,
                    float humid_rh, float mq2_mv);
// Evaluate each fresh window, at intervals up to 1280 ms.
FireState_t dsp_classify(FireDetector *detector, uint32_t now_ms,
                         const EnvFilter *env, FlameFeatures flame);
#ifdef __cplusplus
}
#endif
