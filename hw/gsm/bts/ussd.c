/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/bts/bts.h"

/* The codes and texts of the emulator's bts stack: osmo-hlr answers the first three, bts/services/euse.py the rest. */
#define USSD_CODE_OWN_NUMBER "*#100#"
#define USSD_CODE_OWN_IMSI "*#101#"
#define USSD_CODE_IDLE_SESSION "*#102#"
#define USSD_CODE_MENU "*#200#"
#define USSD_CODE_NETWORK_DIALOGUE "*#201#"
#define USSD_NETWORK_DIALOGUE_DELAY_NS (2 * NANOSECONDS_PER_SECOND)

/* A phone number is the last nine digits of the IMSI without leading zeros, as in bts/services/stack.py. */
#define NUMBER_IMSI_DIGITS 9

void gsm_bts_ussd_handle_request(GSMBtsConnection *connection, const char *text) {
    GSMBts *bts = connection->bts;
    const char *imsi = bts->subscriber.imsi;
    g_autofree char *answer = NULL;

    if (strcmp(text, USSD_CODE_OWN_NUMBER) == 0) {
        size_t digits = strlen(imsi);
        const char *number = &imsi[digits - MIN(digits, NUMBER_IMSI_DIGITS)];
        answer = g_strdup_printf("Your extension is %" PRIu64, g_ascii_strtoull(number, NULL, 10));
        gsm_bts_ss_finish(connection, answer);
    } else if (strcmp(text, USSD_CODE_OWN_IMSI) == 0) {
        answer = g_strdup_printf("Your IMSI is %s", imsi);
        gsm_bts_ss_finish(connection, answer);
    } else if (strcmp(text, USSD_CODE_IDLE_SESSION) == 0) {
        connection->ss.service = GSM_BTS_USSD_IDLE_SESSION;
        gsm_bts_ss_invoke(connection, GSM_SS_OP_USS_NOTIFY, "Keeping your session idle");
    } else if (strcmp(text, USSD_CODE_MENU) == 0) {
        connection->ss.service = GSM_BTS_USSD_MENU;
        gsm_bts_ss_invoke(connection, GSM_SS_OP_USS_REQUEST, "Pick 1 or 2");
    } else if (strcmp(text, USSD_CODE_NETWORK_DIALOGUE) == 0) {
        gsm_bts_ss_finish(connection, "Network dialogue follows");
        timer_mod(bts->ussd_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + USSD_NETWORK_DIALOGUE_DELAY_NS);
    } else {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_UNEXPECTED_DATA_VALUE);
    }
}

void gsm_bts_ussd_handle_reply(GSMBtsConnection *connection, const char *text) {
    g_autofree char *answer = NULL;

    switch (connection->ss.service) {
        case GSM_BTS_USSD_MENU:
            if (strcmp(text, "1") == 0 || strcmp(text, "2") == 0) {
                answer = g_strdup_printf("You picked %s", text);
                gsm_bts_ss_finish(connection, answer);
            } else {
                gsm_bts_ss_invoke(connection, GSM_SS_OP_USS_REQUEST, "Pick 1 or 2");
            }
            break;
        case GSM_BTS_USSD_NETWORK_QUESTION:
            connection->ss.service = GSM_BTS_USSD_NETWORK_NOTIFICATION;
            gsm_bts_ss_invoke(connection, GSM_SS_OP_USS_NOTIFY, "Thank you");
            break;
        case GSM_BTS_USSD_NETWORK_NOTIFICATION:
            gsm_bts_ss_finish(connection, NULL);
            break;
        case GSM_BTS_USSD_NONE:
        case GSM_BTS_USSD_IDLE_SESSION:
            break;
    }
}

bool gsm_bts_ussd_start_pending(GSMBtsConnection *connection) {
    GSMBts *bts = connection->bts;

    if (!bts->is_ussd_pending)
        return false;
    bts->is_ussd_pending = false;
    connection->ss.service = GSM_BTS_USSD_NETWORK_QUESTION;
    gsm_bts_ss_invoke(connection, GSM_SS_OP_USS_REQUEST, "Reply please");
    return true;
}

static void gsm_bts_ussd_handle_timer(void *opaque) {
    GSMBts *bts = opaque;

    bts->is_ussd_pending = true;
    gsm_bts_mm_request_service(bts);
}

void gsm_bts_ussd_init(GSMBts *bts) {
    bts->ussd_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_ussd_handle_timer, bts);
}

void gsm_bts_ussd_cleanup(GSMBts *bts) {
    timer_free(bts->ussd_timer);
}
