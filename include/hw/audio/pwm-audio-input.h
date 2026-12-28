/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_AUDIO_PWM_AUDIO_INPUT_H
#define HW_AUDIO_PWM_AUDIO_INPUT_H

#include "hw/audio/audio-router.h"
#include "hw/timer/pwm-bus.h"
#include "qemu/timer.h"

typedef struct PWMAudioInput PWMAudioInput;

/* A digital input pin whose waveform a chip plays, for example the RING_IN pin of an audio amplifier. */
struct PWMAudioInput {
    PWMSinkPort port;
    QEMUTimer timer;
    AudioRouter *router;
    unsigned input;
    PWMSignal signal;
    bool is_audible;
    int64_t frame_start_ns;
    int64_t last_ns;
    uint32_t remainder;
    uint32_t high_ns;
    bool is_dc_primed;
    int32_t dc_last_level;
    double dc_output;
};

void pwm_audio_input_init(PWMAudioInput *s, DeviceState *dev, const char *line, AudioRouter *router, unsigned input);
void pwm_audio_input_finalize(PWMAudioInput *s);
void pwm_audio_input_reset(PWMAudioInput *s);
/*
 * Play the pin while @is_enabled and replace it with silence while not @is_audible. The sound up to now goes out
 * first, so call this before the route or the gain of the input changes.
 */
void pwm_audio_input_update(PWMAudioInput *s, bool is_enabled, bool is_audible);

#endif
