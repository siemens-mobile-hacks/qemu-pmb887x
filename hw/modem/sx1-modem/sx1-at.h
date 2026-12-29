/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/modem/gsm-modem.h"

/* The commands that no document describes keep their parameters as the TE sent them. */
#define SX1_AT_SETTINGS 12
#define SX1_AT_SETTING_MAX 64
/* TC35i AT^SALS: AT&F and ATZ select line 1. */
#define SX1_AT_ALS_LINE_DEFAULT 1

/* The accessory codes of "^SACD: 3,<accessory>,<state>", doc/sx1.ipc.ods of linux-on-sx1. */
enum Sx1Accessory {
    SX1_ACCESSORY_COM_CABLE = 1,
    SX1_ACCESSORY_USB_CABLE = 15,
    SX1_ACCESSORY_HEADSET = 31,
    SX1_ACCESSORIES,
};

typedef struct Sx1AtChannel Sx1AtChannel;
typedef struct Sx1At Sx1At;

struct Sx1AtChannel {
    bool is_card_status_reporting;
    bool is_acm_reporting;
    bool is_sms_overflow_reporting;
    bool is_als_reporting;
    uint8_t accessory_mode;
};

/* The Siemens AT commands and their state. */
struct Sx1At {
    GsmModem *modem;
    Sx1AtChannel channels[CMUX_DLCIS];
    bool is_card_reported_present;
    uint32_t connected_accessories;
    uint8_t als_line;
    uint8_t audio_device;
    uint8_t audio_volume;
    char settings[SX1_AT_SETTINGS][SX1_AT_SETTING_MAX + 1];
};

extern const GsmModemCommand sx1_at_commands[];
extern const size_t sx1_at_commands_count;
extern const char *const sx1_at_phonebooks[];
extern const size_t sx1_at_phonebooks_count;

void sx1_at_init(Sx1At *s, GsmModem *modem);
void sx1_at_reset(Sx1At *s);
void sx1_at_reset_channel(Sx1At *s, uint8_t dlci);
void sx1_at_report_card(Sx1At *s, enum SimAccessState state);
void sx1_at_report_accessory(Sx1At *s, enum Sx1Accessory accessory, bool is_connected);
