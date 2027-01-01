/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "tone.h"

#define TONE_LEVEL 8000.0f
#define TONE_FULL_TURN (2 * (float) M_PI)
#define TONE_FREQUENCY_ONE 16384.0f

#define PAN_LIMIT 64
#define PAN_STEPS 126

void adsp_tone_start(AdspTone *tone, const uint16_t frequencies[2], uint32_t duration_samples) {
    for (int i = 0; i < 2; i++) {
        float cosine = CLAMP((int16_t) frequencies[i] / TONE_FREQUENCY_ONE, -1.0f, 1.0f);

        tone->phases[i] = 0;
        tone->steps[i] = frequencies[i] ? acosf(cosine) : 0;
    }
    tone->remaining_samples = duration_samples;
}

void adsp_tone_stop(AdspTone *tone) {
    tone->remaining_samples = 0;
}

void adsp_tone_generate(AdspTone *tone, int16_t *samples, size_t count) {
    size_t active_count = MIN(count, tone->remaining_samples);

    for (size_t i = 0; i < active_count; i++) {
        float value = 0;

        for (int wave = 0; wave < 2; wave++) {
            value += sinf(tone->phases[wave]);
            tone->phases[wave] = fmodf(tone->phases[wave] + tone->steps[wave], TONE_FULL_TURN);
        }
        samples[i] = value * TONE_LEVEL;
    }
    memset(&samples[active_count], 0, (count - active_count) * sizeof(samples[0]));
    tone->remaining_samples -= active_count;
}

void adsp_mix(int16_t *samples, const int16_t *added, size_t count, uint16_t volume) {
    for (size_t i = 0; i < count; i++)
        samples[i] = CLAMP(samples[i] + added[i] * volume / ADSP_UNITY_VOLUME, INT16_MIN, INT16_MAX);
}

void adsp_scale(int16_t *samples, size_t count, uint16_t volume) {
    for (size_t i = 0; i < count; i++)
        samples[i] = CLAMP(samples[i] * volume / ADSP_UNITY_VOLUME, INT16_MIN, INT16_MAX);
}

/* The table of the DSP: silence, then a quarter of a sine. */
static float pan_get_side_gain(int position) {
    int step = position + PAN_LIMIT - 1;

    return step > 0 ? sinf(step * (float) M_PI_2 / PAN_STEPS) : 0;
}

void adsp_get_pan_gains(int position, float center_gain, uint32_t channels, float gains[ADSP_MAX_CHANNELS]) {
    float scale;

    if (channels == 1) {
        gains[0] = 1.0f;
        return;
    }
    scale = center_gain / pan_get_side_gain(0);
    position = CLAMP(position, -PAN_LIMIT, PAN_LIMIT);
    gains[0] = pan_get_side_gain(-position) * scale;
    gains[1] = pan_get_side_gain(position) * scale;
}
