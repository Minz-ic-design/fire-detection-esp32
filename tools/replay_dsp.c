// Host adapter. Input is validated and unwrapped by analyze_captures.py.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "dsp_logic.h"

int main(void) {
    uint16_t window[FLAME_WINDOW];
    unsigned count = 0;
    uint64_t timestamp, env_timestamp = 0;
    unsigned raw;
    float temp, humidity, mq2;
    EnvFilter env = {0};
    FireDetector detector = {0};
    puts("timestamp_ms,temp_rate_c_s,humid_rate_rh_s,mq2_rate_mv_s,flame_dc_mv,band_mv2,state");
    while (scanf("%" SCNu64 " %f %f %f %u", &timestamp, &temp, &humidity, &mq2, &raw) == 5) {
        if (!env.initialized || timestamp - env_timestamp >= 500) {
            dsp_update_env(&env, (uint32_t)timestamp, temp, humidity, mq2);
            env_timestamp = timestamp;
        }
        window[count++] = (uint16_t)raw;
        if (count == FLAME_WINDOW) {
            FlameFeatures f = dsp_flame_features(window);
            FireState_t state = dsp_classify(&detector, (uint32_t)timestamp, &env, f);
            printf("%" PRIu64 ",%.6f,%.6f,%.4f,%.3f,%.4f,%u\n", timestamp,
                   env.temp_rate, env.humid_rate, env.mq2_rate, f.dc_mv, f.band_mv2, (unsigned)state);
            for (unsigned i = FLAME_HOP; i < FLAME_WINDOW; ++i)
                window[i - FLAME_HOP] = window[i];
            count = FLAME_WINDOW - FLAME_HOP;
        }
    }
    return feof(stdin) ? EXIT_SUCCESS : EXIT_FAILURE;
}
