/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

typedef struct AdspVoice AdspVoice;

/*
 * The programs with vocoders. While one runs, it exchanges 160 samples with the codec every 20 ms. The ARM takes and
 * gives the speech frames and the samples of the PCM ports on INT0.
 */
AdspVoice *adsp_voice_new(QcomAdsp *dsp);
void adsp_voice_free(AdspVoice *voice);

void adsp_voice_start(AdspVoice *voice);
/* Stops at once and leaves the memory as it is, like a reset. */
void adsp_voice_stop(AdspVoice *voice);
bool adsp_voice_is_running(AdspVoice *voice);

/* @params are the parameters of the commands. */
void adsp_voice_set_timing(AdspVoice *voice, const uint16_t *params);
void adsp_voice_start_vocoder(AdspVoice *voice, const uint16_t *params);
void adsp_voice_stop_vocoder(AdspVoice *voice);
void adsp_voice_play_tone(AdspVoice *voice, const uint16_t *params);

/* The frame reference of the modem at @vfr_ns of the virtual clock, every 20 ms. */
void adsp_voice_handle_vfr(AdspVoice *voice, int64_t vfr_ns);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void adsp_voice_pause(AdspVoice *voice);
void adsp_voice_resume(AdspVoice *voice);
