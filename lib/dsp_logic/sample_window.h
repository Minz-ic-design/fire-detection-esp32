#pragma once
#include "dsp_logic.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint16_t samples[FLAME_WINDOW];
    unsigned next, count, since_fft;
} FlameWindow;
typedef struct {
    FlameWindow window;
    FireDetector detector;
    FireState_t state;
} AlarmController;

typedef struct {
    FlameFeatures flame;
    FireState_t state;
    bool buzzer, led;
} AlarmOutput;

enum { FLAME_OVERSAMPLE_FACTOR = 4 };

typedef struct {
    uint32_t sum_mv;
    unsigned count;
    bool gap_pending;
} FlameDecimator;

// Average four ADC conversions. A gap discards the partial group and is
// forwarded on the first complete sample after the gap.
bool flame_decimate(FlameDecimator *decimator, uint16_t raw_mv, bool gap,
                    uint16_t *filtered_mv, bool *discontinuity);

// Called for each sample at FLAME_SAMPLE_HZ. A true result is a new output frame.
bool alarm_sample(AlarmController *controller, const EnvFilter *env,
                  uint32_t ts, uint16_t ir, bool climate_ok, bool discontinuity,
                  AlarmOutput *out);
bool dsp_push_sample(FlameWindow *w, uint16_t raw_mv, FlameFeatures *out);
#ifdef __cplusplus
}
#endif
