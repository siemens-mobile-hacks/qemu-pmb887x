/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#define ADSP_UNITY_VOLUME 0x4000

typedef struct AdspTone AdspTone;

/* The tone generator of the programs: two sine waves for a limited time. */
struct AdspTone {
    float phases[2];
    float steps[2];
    uint32_t remaining_samples;
};

/* A frequency is the Q14 cosine of the phase that the wave advances in a sample; zero turns the wave off. */
void adsp_tone_start(AdspTone *tone, const uint16_t frequencies[2], uint32_t duration_samples);
void adsp_tone_stop(AdspTone *tone);

/* Writes silence when no tone plays. */
void adsp_tone_generate(AdspTone *tone, int16_t *samples, size_t count);

/* Adds @added to @samples with @volume. */
void adsp_mix(int16_t *samples, const int16_t *added, size_t count, uint16_t volume);
void adsp_scale(int16_t *samples, size_t count, uint16_t volume);
