#include "dsp_logic.h"
#include <math.h>

#define TWO_PI 6.2831853071795864769f
// Starting values for synthetic tests. Calibrate from labeled sensor captures.
static const float env_time_constant_s = 2.5f;
static const float bright_mv = 1400.0f;
static const float flicker_mv2 = 1500.0f;
static const float gas_rise_mv_s = 10.0f;
static const float warming_c_s = 0.05f;
static const float drying_rh_s = -0.05f;
static const float hot_c = 55.0f;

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
    float window_power = 0.0f;
    for (unsigned i = 0; i < FLAME_WINDOW; ++i) {
        float hann = 0.5f - 0.5f * cosf(TWO_PI * i / FLAME_WINDOW);
        re[i] = hann * (raw_mv[i] - mean);
        window_power += hann * hann;
    }
    fft(re, im);
    float power = 0.0f;
    for (unsigned k = 1; k < FLAME_WINDOW / 2; ++k) {
        float hz = (float)(k * FLAME_SAMPLE_HZ) / FLAME_WINDOW;
        if (hz >= 1.0f && hz <= 15.0f)
            power += re[k] * re[k] + im[k] * im[k];
    }
    FlameFeatures result = {fmaxf(0.0f, 3300.0f - mean),
                            2.0f * power / (FLAME_WINDOW * window_power)};
    return result;
}

void dsp_update_env(EnvFilter *env, uint32_t now_ms, float temp_c,
                    float humid_rh, float mq2_mv) {
    uint32_t elapsed_ms = now_ms - env->timestamp_ms;
    if (!env->initialized || elapsed_ms > 1500u) {
        *env = (EnvFilter){.initialized = true, .temp_c = temp_c,
                           .previous_temp_c = temp_c, .humid_rh = humid_rh, .mq2_mv = mq2_mv};
    } else {
        if (elapsed_ms == 0) return;
        float alpha = -expm1f(-(elapsed_ms / 1000.0f) / env_time_constant_s);
        float step_c = alpha * (temp_c - env->temp_c);
        float dt_s = elapsed_ms / 1000.0f;
        float slope = (temp_c - env->previous_temp_c) / dt_s;
        env->fast_temp_rate += -expm1f(-dt_s) * (slope - env->fast_temp_rate);
        env->previous_temp_c = temp_c;
        env->temp_c += step_c;
        env->humid_rh += alpha * (humid_rh - env->humid_rh);
        env->mq2_mv += alpha * (mq2_mv - env->mq2_mv);
    }
    env->timestamp_ms = now_ms;
    while (env->count && (env->count == ENV_HISTORY ||
           now_ms - env->history[env->oldest].timestamp_ms > 5000u)) {
        env->oldest = (env->oldest + 1) % ENV_HISTORY;
        --env->count;
    }
    unsigned next = (env->oldest + env->count) % ENV_HISTORY;
    env->history[next] = (EnvPoint){now_ms, env->temp_c, env->humid_rh, env->mq2_mv};
    ++env->count;
    if (env->count > 1) {
        const EnvPoint *base = &env->history[env->oldest];
        float dt = (now_ms - base->timestamp_ms) / 1000.0f;
        env->temp_rate = (env->temp_c - base->temp_c) / dt;
        env->humid_rate = (env->humid_rh - base->humid_rh) / dt;
        env->mq2_rate = (env->mq2_mv - base->mq2_mv) / dt;
    }
}

static bool confirmed(bool candidate, bool *tracking, uint32_t *since_ms,
                      uint32_t now_ms, uint32_t duration_ms) {
    if (candidate && !*tracking) *since_ms = now_ms;
    *tracking = candidate;
    return candidate && now_ms - *since_ms >= duration_ms;
}

typedef struct {
    bool warm, flame_warm, gas, drying, bright, flicker, hot;
} Evidence;

typedef bool (*StateGuard)(FireDetector *, uint32_t, const Evidence *);

static bool pre_alert(FireDetector *detector, uint32_t now, const Evidence *e) {
    (void)detector;
    (void)now;
    return e->bright || e->warm || e->gas || e->drying || e->hot;
}

static bool smoldering(FireDetector *detector, uint32_t now, const Evidence *e) {
    return confirmed(e->hot || (e->gas && (e->warm || e->drying)), &detector->tracking_smoke,
                     &detector->smoke_since_ms, now, 3000u);
}

static bool flaming(FireDetector *detector, uint32_t now, const Evidence *e) {
    return confirmed(e->bright && e->flicker && e->flame_warm, &detector->tracking,
                     &detector->since_ms, now, 2000u);
}

FireState_t dsp_classify(FireDetector *detector, uint32_t now_ms,
                         const EnvFilter *env, FlameFeatures flame) {
    bool fresh = env->initialized && now_ms - env->timestamp_ms <= 1500u;
    Evidence evidence = {
        .warm = fresh && env->temp_rate >= warming_c_s,
        .flame_warm = fresh && env->fast_temp_rate >= warming_c_s,
        .gas = fresh && env->mq2_rate >= gas_rise_mv_s,
        .drying = fresh && env->humid_rate <= drying_rh_s,
        .bright = flame.dc_mv >= bright_mv,
        .flicker = flame.band_mv2 >= flicker_mv2,
        .hot = fresh && env->temp_c >= hot_c
    };
    if (now_ms - detector->last_ms > 1280u) {
        detector->tracking = false;
        detector->tracking_smoke = false;
    }
    detector->last_ms = now_ms;
    // Evaluate every guard each frame so both timers progress independently.
    static const StateGuard guards[] = {
        [STATE_PRE_ALERT] = pre_alert,
        [STATE_SMOLDERING] = smoldering,
        [STATE_FLAMING] = flaming
    };
    FireState_t result = STATE_NORMAL;
    for (FireState_t state = STATE_PRE_ALERT; state <= STATE_FLAMING; ++state) {
        if (guards[state](detector, now_ms, &evidence)) result = state;
    }
    return result;
}
