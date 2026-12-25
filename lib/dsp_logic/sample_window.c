#include "sample_window.h"

bool flame_decimate(FlameDecimator *decimator, uint16_t raw_mv, bool gap,
                    uint16_t *filtered_mv, bool *discontinuity) {
    if (gap) {
        *decimator = (FlameDecimator){.gap_pending = true};
    }
    decimator->sum_mv += raw_mv;
    if (++decimator->count < FLAME_OVERSAMPLE_FACTOR) return false;

    *filtered_mv = (uint16_t)((decimator->sum_mv + FLAME_OVERSAMPLE_FACTOR / 2)
                             / FLAME_OVERSAMPLE_FACTOR);
    *discontinuity = decimator->gap_pending;
    *decimator = (FlameDecimator){0};
    return true;
}

bool dsp_push_sample(FlameWindow *w, uint16_t raw_mv, FlameFeatures *out) {
    w->samples[w->next] = raw_mv;
    w->next = (w->next + 1) % FLAME_WINDOW;
    if (w->count < FLAME_WINDOW) ++w->count;
    ++w->since_fft;
    if (w->count < FLAME_WINDOW || w->since_fft < FLAME_HOP) return false;
    uint16_t ordered[FLAME_WINDOW];
    for (unsigned i = 0; i < FLAME_WINDOW; ++i)
        ordered[i] = w->samples[(w->next + i) % FLAME_WINDOW];
    *out = dsp_flame_features(ordered);
    w->since_fft = 0;
    return true;
}

bool alarm_sample(AlarmController *controller, const EnvFilter *env,
                  uint32_t ts, uint16_t ir, bool climate_ok, bool discontinuity,
                  AlarmOutput *out) {
    if (discontinuity) controller->window = (FlameWindow){0};
    bool fresh = climate_ok && env->initialized && ts - env->timestamp_ms <= 1500u;
    if (discontinuity || !fresh) controller->detector = (FireDetector){0};
    if (!dsp_push_sample(&controller->window, ir, &out->flame)) return false;
    if (fresh)
        controller->state = dsp_classify(&controller->detector, ts, env, out->flame);
    out->state = controller->state;
    out->buzzer = out->state >= STATE_SMOLDERING;
    out->led = out->buzzer;
    return true;
}
