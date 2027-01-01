/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "mdsp.h"

typedef struct MdspBluetooth MdspBluetooth;

/* Answers of the Bluetooth module of the DSP program. No device is in range: an inquiry and a page find nobody. */
MdspBluetooth *mdsp_bluetooth_new(QcomMdsp *dsp);
void mdsp_bluetooth_free(MdspBluetooth *bt);

/* The master controller switches the module on and off. */
void mdsp_bluetooth_start(MdspBluetooth *bt);
void mdsp_bluetooth_stop(MdspBluetooth *bt);

/* The clock of the DSP. */
void mdsp_bluetooth_pause(MdspBluetooth *bt);
void mdsp_bluetooth_resume(MdspBluetooth *bt);

void mdsp_bluetooth_handle_command_interrupt(MdspBluetooth *bt);
