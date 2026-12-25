#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "sample_window.h"

enum {
    ONSET_MS = 5000,
    SUMMARY_START_MS = 8000,
    END_MS = 15000,
    ENV_PERIOD_MS = 500,
    DSP_PERIOD_MS = 1000 / FLAME_SAMPLE_HZ,
    MAX_SUMMARY_FRAMES = (END_MS - SUMMARY_START_MS) / (DSP_PERIOD_MS * FLAME_HOP) + 1
};

static int compare_energy(const void *left, const void *right) {
    const float a = *(const float *)left;
    const float b = *(const float *)right;
    return (a > b) - (a < b);
}

static uint16_t simulated_adc_mv(double timestamp_ms, unsigned frequency_hz) {
    const double elapsed_s = (timestamp_ms - ONSET_MS) / 1000;
    if (elapsed_s < 0) return 3000;

    // Response of the 1 kΩ / 4.7 µF RC to a step from 3000 to 1000 mV
    // plus a 300 mV peak sine wave, introduced at the same instant.
    const double tau = 0.0047;
    const double omega = 6.283185307179586 * frequency_hz;
    const double scaled_frequency = omega * tau;
    const double amplitude = 300 / sqrt(1 + scaled_frequency * scaled_frequency);
    const double phase = atan(scaled_frequency);
    const double transient = 2000 + amplitude * sin(phase);
    return (uint16_t)lround(1000 + amplitude * sin(omega * elapsed_s - phase)
                           + transient * exp(-elapsed_s / tau));
}

static void run_trial(unsigned frequency_hz, bool oversample) {
    FlameDecimator decimator = {0};
    AlarmController controller = {0};
    EnvFilter environment = {0};
    float energies[MAX_SUMMARY_FRAMES];
    unsigned count = 0;
    int delay_ms = -1;

    for (unsigned ms = 0; ms < END_MS; ms += DSP_PERIOD_MS) {
        if (ms % ENV_PERIOD_MS == 0) {
            const float elapsed_s = ms >= ONSET_MS ? (ms - ONSET_MS) / 1000.0f : 0;
            dsp_update_env(&environment, ms, 26 + 0.5f * elapsed_s, 60, 600);
        }

        uint16_t mv = simulated_adc_mv(ms, frequency_hz);
        if (oversample) {
            // The two configurations use the same timestamp at the end of each group.
            const double period_ms = (double)DSP_PERIOD_MS / FLAME_OVERSAMPLE_FACTOR;
            for (unsigned i = FLAME_OVERSAMPLE_FACTOR; i > 0; --i) {
                const uint16_t raw = simulated_adc_mv(ms - (i - 1) * period_ms,
                                                      frequency_hz);
                bool gap;
                if (flame_decimate(&decimator, raw, false, &mv, &gap) != (i == 1))
                    abort();
            }
        }

        AlarmOutput output;
        if (!alarm_sample(&controller, &environment, ms, mv, true, false, &output))
            continue;

        if (ms >= SUMMARY_START_MS) {
            if (count == MAX_SUMMARY_FRAMES) abort();
            energies[count++] = output.flame.band_mv2;
        }
        if (delay_ms < 0 && output.state == STATE_FLAMING) delay_ms = (int)ms - ONSET_MS;
    }

    if (count == 0) abort();
    qsort(energies, count, sizeof(energies[0]), compare_energy);
    const float median = (energies[(count - 1) / 2] + energies[count / 2]) / 2;
    const unsigned sampling_hz = FLAME_SAMPLE_HZ * (oversample ? FLAME_OVERSAMPLE_FACTOR : 1);
    printf("%u,%u,%.5f,%d\n", frequency_hz, sampling_hz, median, delay_ms);
}

int main(void) {
    puts("input_hz,sampling_hz,median_band_mv2,first_flaming_delay_ms");
    for (unsigned frequency_hz = 1; frequency_hz <= 125; ++frequency_hz) {
        run_trial(frequency_hz, false);
        run_trial(frequency_hz, true);
    }
    return 0;
}
