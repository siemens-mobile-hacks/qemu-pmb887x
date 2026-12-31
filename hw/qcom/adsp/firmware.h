/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

/*
 * Answers for the programs of the application DSP. The ISA of the DSP is not documented, so the loaded code cannot run.
 * Only known programs get answers.
 */
AdspFirmware *adsp_firmware_new(QcomAdsp *dsp);
void adsp_firmware_free(AdspFirmware *fw);

/* The reset of the DSP: stop while it is active, start when it ends. */
void adsp_firmware_stop(AdspFirmware *fw);
void adsp_firmware_start(AdspFirmware *fw);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void adsp_firmware_pause(AdspFirmware *fw);
void adsp_firmware_resume(AdspFirmware *fw);

void adsp_firmware_handle_command_interrupt(AdspFirmware *fw);
