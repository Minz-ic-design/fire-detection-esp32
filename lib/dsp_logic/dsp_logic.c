#include "dsp_logic.h"
#include <math.h>

#define TWO_PI 6.2831853071795864769f
// Starting values for synthetic tests. Calibrate from labeled Stage 3 captures.
static const float env_time_constant_s = 2.0f;
static const float bright_mv = 1600.0f;
static const float flicker_mv2 = 2500.0f;
static const float gas_rise_mv_s = 20.0f;
static const float warming_c_s = 0.08f;
static const float drying_rh_s = -0.10f;

// In-place radix-2 FFT, with bit reversal followed by butterfly stages.
static void fft(float re[FLAME_WINDOW], float im[FLAME_WINDOW]) {
    unsigned j = 0;
    for (unsigned i = 1; i < FLAME_WINDOW; ++i) {
        unsigned bit = FLAME_WINDOW >> 1;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
        if (i < j) {
            float tmp = re[i];
            re[i] = re[j];
            re[j] = tmp;
        }
    } // im is all zero on entry.
    for (unsigned size = 2; size <= FLAME_WINDOW; size *= 2) {
        for (unsigned k = 0; k < size / 2; ++k) {
            float phase = -TWO_PI * k / size;
            float wr = cosf(phase), wi = sinf(phase);
            for (unsigned a = k; a < FLAME_WINDOW; a += size) {
                unsigned b = a + size / 2;
                float tr = wr * re[b] - wi * im[b];
                float ti = wi * re[b] + wr * im[b];
                re[b] = re[a] - tr;
                im[b] = im[a] - ti;
                re[a] += tr;
                im[a] += ti;
            }
        }
    }
}

FlameFeatures dsp_flame_features(const uint16_t raw_mv[FLAME_WINDOW]) {
    float re[FLAME_WINDOW], im[FLAME_WINDOW] = {0};
    float mean = 0.0f;
    for (unsigned i = 0; i < FLAME_WINDOW; ++i) mean += raw_mv[i];
    mean /= FLAME_WINDOW;
    for (unsigned i = 0; i < FLAME_WINDOW; ++i) re[i] = raw_mv[i] - mean;
    fft(re, im);
    float power = 0.0f;
    for (unsigned k = 1; k < FLAME_WINDOW / 2; ++k) {
        float hz = (float)(k * FLAME_SAMPLE_HZ) / FLAME_WINDOW;
        if (hz >= 1.0f && hz <= 15.0f)
            power += re[k] * re[k] + im[k] * im[k];
    }
    FlameFeatures result = {3300.0f - mean,
                            2.0f * power / (FLAME_WINDOW * FLAME_WINDOW)};
    return result;
}

void dsp_update_env(EnvFilter *env, uint32_t now_ms, float temp_c,
                    float humid_rh, float mq2_mv) {
    if (!env->initialized) {
        *env = (EnvFilter){.initialized = true, .timestamp_ms = now_ms,
                           .temp_c = temp_c, .humid_rh = humid_rh, .mq2_mv = mq2_mv};
        return;
    }
    uint32_t elapsed_ms = now_ms - env->timestamp_ms;
    if (elapsed_ms == 0) return;
    float dt = elapsed_ms / 1000.0f;
    float alpha = 1.0f - expf(-dt / env_time_constant_s);
    env->temp_rate = alpha * (temp_c - env->temp_c) / dt;
    env->humid_rate = alpha * (humid_rh - env->humid_rh) / dt;
    env->mq2_rate = alpha * (mq2_mv - env->mq2_mv) / dt;
    env->temp_c += env->temp_rate * dt;
    env->humid_rh += env->humid_rate * dt;
    env->mq2_mv += env->mq2_rate * dt;
    env->timestamp_ms = now_ms;
}

FireState_t dsp_classify(FireDetector *detector, uint32_t now_ms,
                         const EnvFilter *env, FlameFeatures flame) {
    bool fresh = env->initialized && now_ms - env->timestamp_ms <= 1500u;
    bool warm = fresh && env->temp_rate >= warming_c_s;
    bool gas = fresh && env->mq2_rate >= gas_rise_mv_s;
    bool drying = fresh && env->humid_rate <= drying_rh_s;
    bool bright = flame.dc_mv >= bright_mv;
    bool candidate = bright && flame.band_mv2 >= flicker_mv2 && warm;
    if (candidate && (!detector->tracking || now_ms - detector->last_ms > 1280u))
        detector->since_ms = now_ms;
    detector->tracking = candidate;
    detector->last_ms = now_ms;
    if (candidate && now_ms - detector->since_ms >= 2000u) return STATE_FLAMING;
    if (gas && (warm || drying)) return STATE_SMOLDERING;
    if (bright || warm || gas || drying) return STATE_PRE_ALERT;
    return STATE_NORMAL;
}
