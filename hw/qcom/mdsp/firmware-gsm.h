/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "mdsp.h"

typedef struct MdspGsm MdspGsm;

/*
 * Answers of the GSM module of the DSP program. It measures the energy of the received signal, finds cells by their
 * FCCH, decodes the SCH, the control channels and the packet channels, and sends access bursts and the blocks of the
 * control and packet channels.
 */
MdspGsm *mdsp_gsm_new(QcomMdsp *dsp);
void mdsp_gsm_free(MdspGsm *gsm);

/* The master controller switches the module on and off. */
void mdsp_gsm_start(MdspGsm *gsm);
void mdsp_gsm_stop(MdspGsm *gsm);

/* The clock of the DSP. */
void mdsp_gsm_pause(MdspGsm *gsm);
void mdsp_gsm_resume(MdspGsm *gsm);

/* The start of a GSM frame. */
void mdsp_gsm_handle_frame(MdspGsm *gsm);
void mdsp_gsm_handle_sleep_interrupt(MdspGsm *gsm);
