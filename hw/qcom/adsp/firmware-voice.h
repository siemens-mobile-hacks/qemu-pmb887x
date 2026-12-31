/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

typedef struct AdspVoice AdspVoice;

/* The programs with vocoders. While one runs, it gives the codec 160 samples every 20 ms. */
AdspVoice *adsp_voice_new(QcomAdsp *dsp);
void adsp_voice_free(AdspVoice *voice);

void adsp_voice_start(AdspVoice *voice);
void adsp_voice_stop(AdspVoice *voice);
bool adsp_voice_is_running(AdspVoice *voice);

/* @params are the parameters of the tone command. */
void adsp_voice_play_tone(AdspVoice *voice, const uint16_t *params);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void adsp_voice_pause(AdspVoice *voice);
void adsp_voice_resume(AdspVoice *voice);
