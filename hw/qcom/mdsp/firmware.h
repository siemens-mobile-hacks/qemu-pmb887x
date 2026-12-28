/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "mdsp.h"

/*
 * Answers for the program of the modem DSP. A part of the program is in the mask ROM of the DSP, which has not been
 * dumped, so the loaded code cannot run. Only known programs get answers.
 */
MdspFirmware *mdsp_firmware_new(QcomMdsp *dsp);
void mdsp_firmware_free(MdspFirmware *fw);

/* The reset of the DSP: stop while it is active, start when it ends. */
void mdsp_firmware_stop(MdspFirmware *fw);
void mdsp_firmware_start(MdspFirmware *fw);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void mdsp_firmware_pause(MdspFirmware *fw);
void mdsp_firmware_resume(MdspFirmware *fw);

/* A command of the WCDMA module. */
void mdsp_firmware_handle_command_interrupt(MdspFirmware *fw);

/* @sources are the bits of DSP_INT. */
void mdsp_firmware_handle_interrupts(MdspFirmware *fw, uint32_t sources);

/* The start of a frame in the GSM core. */
void mdsp_firmware_handle_gsm_frame(MdspFirmware *fw);
