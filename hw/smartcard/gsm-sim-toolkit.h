/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SMARTCARD_GSM_SIM_TOOLKIT_H
#define HW_SMARTCARD_GSM_SIM_TOOLKIT_H

#include "hw/smartcard/iso7816.h"

#define GSM_SIM_TOOLKIT_COMMAND_MAX_SIZE 255
enum GSMSimToolkitMenuItem {
    GSM_SIM_TOOLKIT_INFO_ITEM = 1,
    GSM_SIM_TOOLKIT_REFRESH_ITEM = 2,
    GSM_SIM_TOOLKIT_INIT_FILES_ITEM = 3,
    GSM_SIM_TOOLKIT_INIT_ITEM = 4,
    GSM_SIM_TOOLKIT_FULL_ITEM = 5,
    GSM_SIM_TOOLKIT_RESET_ITEM = 6,
};

enum GSMSimToolkitRefreshMode {
    GSM_SIM_TOOLKIT_REFRESH_INIT_FULL = 0,
    GSM_SIM_TOOLKIT_REFRESH_FILE_CHANGE = 1,
    GSM_SIM_TOOLKIT_REFRESH_INIT_FILES = 2,
    GSM_SIM_TOOLKIT_REFRESH_INIT = 3,
    GSM_SIM_TOOLKIT_REFRESH_RESET = 4,
};

typedef struct GSMSimToolkit {
    uint8_t command[GSM_SIM_TOOLKIT_COMMAND_MAX_SIZE];
    uint8_t command_size;
    bool command_pending;
    bool refresh_enabled;
    uint8_t command_number;
} GSMSimToolkit;

void gsm_sim_toolkit_reset(GSMSimToolkit *toolkit);
void gsm_sim_toolkit_refresh(GSMSimToolkit *toolkit, enum GSMSimToolkitRefreshMode mode,
                             uint16_t df, const uint16_t *ids, size_t count);
void gsm_sim_toolkit_terminal_profile(GSMSimToolkit *toolkit, bool refresh,
                                      ISO7816Response *response);
void gsm_sim_toolkit_fetch(GSMSimToolkit *toolkit, uint8_t length,
                           ISO7816Response *response);
uint8_t gsm_sim_toolkit_envelope(const uint8_t *data, uint16_t length,
                                 ISO7816Response *response);
void gsm_sim_toolkit_display_text(GSMSimToolkit *toolkit, const char *text);
void gsm_sim_toolkit_announce(const GSMSimToolkit *toolkit,
                              ISO7816Response *response);

#endif
