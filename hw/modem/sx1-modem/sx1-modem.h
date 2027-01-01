/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/modem/gsm-modem.h"
#include "hw/power/power-pin.h"

#include "sx1-at.h"
#include "sx1-pcm.h"
#include "sx1-sound.h"

#define TYPE_SX1_MODEM "sx1-modem"
OBJECT_DECLARE_SIMPLE_TYPE(Sx1Modem, SX1_MODEM)

struct Sx1Modem {
    GsmModem parent_obj;
    Sx1At at;
    Sx1Sound sound;
    Sx1Pcm pcm;
    PowerInput vdd_charge;
    bool is_observer_ready;
    /* The modem keeps its settings across a reset of the application processor. */
    uint16_t sw_startup_reason;
    uint8_t domestic_language;
    uint8_t offline_mode_state;
};
