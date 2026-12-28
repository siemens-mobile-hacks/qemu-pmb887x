/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "mdsp.h"

typedef struct MdspWcdma MdspWcdma;

/* Answers of the WCDMA module of the DSP program. There is no radio signal: searches find no cells. */
MdspWcdma *mdsp_wcdma_new(QcomMdsp *dsp);
void mdsp_wcdma_free(MdspWcdma *wcdma);

/* The master controller switches the module on and off. */
void mdsp_wcdma_start(MdspWcdma *wcdma);
void mdsp_wcdma_stop(MdspWcdma *wcdma);

/* The clock of the DSP. */
void mdsp_wcdma_pause(MdspWcdma *wcdma);
void mdsp_wcdma_resume(MdspWcdma *wcdma);

void mdsp_wcdma_handle_command_interrupt(MdspWcdma *wcdma);
