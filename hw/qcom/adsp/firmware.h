/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

/* What the program writes into its state cell. */
enum AdspState {
    ADSP_STATE_IDLE = 0,
    ADSP_STATE_STANDBY = 1,
    ADSP_STATE_VOCODER = 3,
    ADSP_STATE_INIT = 0xFFFF,
};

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

/* The frame reference of the modem at @vfr_ns of the virtual clock, every 20 ms. */
void adsp_firmware_handle_vfr(AdspFirmware *fw, int64_t vfr_ns);
void adsp_firmware_handle_command_interrupt(AdspFirmware *fw);
