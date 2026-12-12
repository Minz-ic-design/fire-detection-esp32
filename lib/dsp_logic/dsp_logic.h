#pragma once
#include <stdbool.h>
#include "system_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { FLAME_WINDOW = 128, FLAME_SAMPLE_HZ = 100 };
typedef struct {
    float dc_mv;
    float band_mv2;
} FlameFeatures;

typedef struct {
    bool initialized;
    uint32_t timestamp_ms;
    float temp_c, humid_rh, mq2_mv;
    float temp_rate, humid_rate, mq2_rate;  // per second
} EnvFilter;

typedef struct {
    bool tracking;
    uint32_t since_ms, last_ms;
} FireDetector;

// Supply 128 consecutive raw samples at 10 ms intervals, in millivolts.
FlameFeatures dsp_flame_features(const uint16_t raw_mv[FLAME_WINDOW]);
// Zero-initialize EnvFilter and FireDetector before first use.
void dsp_update_env(EnvFilter *env, uint32_t now_ms, float temp_c,
                    float humid_rh, float mq2_mv);
// Evaluate each fresh window, at intervals up to 1280 ms.
FireState_t dsp_classify(FireDetector *detector, uint32_t now_ms,
                         const EnvFilter *env, FlameFeatures flame);
#ifdef __cplusplus
}
#endif
