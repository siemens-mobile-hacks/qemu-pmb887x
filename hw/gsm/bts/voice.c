/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <math.h>
#include "hw/gsm/bts/bts.h"

#define SAMPLE_RATE_HZ 8000
/* Within the ranges of ES 201 235-2: the low frequencies 2 dB below the high ones. */
#define TONE_HIGH_AMPLITUDE 8100
#define TONE_LOW_AMPLITUDE 6430
#define TONE_KEYS "123A456B789C*0#D"

static const uint16_t tone_low_hz[] = { 697, 770, 852, 941 };
static const uint16_t tone_high_hz[] = { 1209, 1336, 1477, 1633 };

/*
 * 23.014 6.3: tones and gaps of 65 ms need no timer. The mobile sends STOP DTMF after the acknowledgement of START and
 * the next START after that of STOP, and an acknowledgement and an answer take 80 ms on FACCH.
 */
bool gsm_bts_tone_start(GSMBtsTone *tone, char key) {
    const char *position = key ? strchr(TONE_KEYS, key) : NULL;

    if (!position)
        return false;
    size_t index = position - TONE_KEYS;
    tone->is_on = true;
    tone->low_hz = tone_low_hz[index / ARRAY_SIZE(tone_high_hz)];
    tone->high_hz = tone_high_hz[index % ARRAY_SIZE(tone_high_hz)];
    tone->time = 0;
    gsm_fr_encoder_init(&tone->encoder);
    return true;
}

void gsm_bts_tone_get_speech(GSMBtsTone *tone, GSMFrFrame *speech) {
    int16_t samples[GSM_FR_FRAME_SAMPLES];

    for (size_t i = 0; i < GSM_FR_FRAME_SAMPLES; i++) {
        double angle = 2 * M_PI * tone->time++ / SAMPLE_RATE_HZ;
        samples[i] = TONE_LOW_AMPLITUDE * sin(angle * tone->low_hz) + TONE_HIGH_AMPLITUDE * sin(angle * tone->high_hz);
    }
    gsm_fr_encode(&tone->encoder, samples, speech);
}
