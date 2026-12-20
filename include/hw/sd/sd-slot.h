/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SD_SD_SLOT_H
#define HW_SD_SD_SLOT_H

#include "hw/core/pin-group.h"

enum SDSignal {
    SD_SIGNAL_CLK,
    SD_SIGNAL_CMD,
    SD_SIGNAL_DAT0,
    SD_SIGNALS = SD_SIGNAL_DAT0 + 4,
};

/*
 * Roles of sd_pin_protocol: the host side of each signal, then the card side
 * at SD_PIN_CARD + signal. An SD host declares a bus group with its lines in
 * the host roles; an sd-slot reaches the first host its pins lead to.
 */
enum SDPin {
    SD_PIN_CARD = SD_SIGNALS,
    SD_PINS = 2 * SD_SIGNALS,
};

extern const PinProtocol sd_pin_protocol;

#endif
