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

// Called for each IR conversion. A true result is a new output frame.
bool alarm_sample(AlarmController *controller, const EnvFilter *env,
                  uint32_t ts, uint16_t ir, bool climate_ok, bool discontinuity,
                  AlarmOutput *out);
bool dsp_push_sample(FlameWindow *w, uint16_t raw_mv, FlameFeatures *out);
#ifdef __cplusplus
}
#endif
