/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "gsm-modem.h"

/* 3GPP TS 27.007 section 7.11: <reason> 0 to 5 and <mode> 0 to 4 of +CCFC. */
#define GSM_CCFC_REASON_MAX 5
#define GSM_CCFC_MODE_MAX 4
/* 3GPP TS 27.007 section 7.15: <n> 2 cancels the USSD session. */
#define GSM_CUSD_CANCEL 2
/* R75 AT+FCLASS: data, fax class 1 and fax class 2. */
#define GSM_FCLASS_MAX 2

/* R75 AT+CBST: the data rates of the asynchronous modem bearer, non-transparent. */
static const uint8_t gsm_cbst_speeds[] = { 0, 4, 6, 7, 14, 68, 70, 71, 75 };

/*
 * 3GPP TS 27.007 sections 7.13, 7.14 and C.2.11 (+VTS), R75 AT+CMUT: holding, transfer, DTMF and muting act on a
 * call, and there is none without the network.
 */
static AtResult coroutine_fn gsm_handle_chld(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    g_string_append(response, "+CHLD: (0,1,1x,2,2x,3,4)\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_ctfr(GsmModemChannel *_channel, const AtCommand *command, GString *_response) {
    return command->form == AT_FORM_TEST ? at_ok() : at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
}

static AtResult coroutine_fn gsm_handle_vts(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    g_string_append(response, "+VTS: (0-9,#,*,A-D),(1-255)\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_cmut(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMUT: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append(response, "+CMUT: 0\r\n");
            return at_ok();
        default:
            return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    }
}

static bool gsm_modem_is_cbst_speed(long speed) {
    for (size_t i = 0; i < ARRAY_SIZE(gsm_cbst_speeds); i++) {
        if (gsm_cbst_speeds[i] == speed)
            return true;
    }
    return false;
}

/* R75 AT+CBST: <name> 0 is the asynchronous modem and <ce> 1 non-transparent; only <speed> varies. */
static AtResult coroutine_fn gsm_handle_cbst(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long speed, name, connection_element;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CBST: (0,4,6,7,14,68,70,71,75),(0),(1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CBST: %u,%u,%u\r\n", channel->cbst[0], channel->cbst[1],
                channel->cbst[2]);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, UINT8_MAX, &speed) ||
                !gsm_modem_is_cbst_speed(speed) || !at_args_get_optional_number(&args, 1, 0, 0, 0, &name) ||
                !at_args_get_optional_number(&args, 2, 1, 1, 1, &connection_element))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->cbst[0] = speed;
            return at_ok();
    }
}

static AtResult coroutine_fn gsm_handle_fclass(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long service_class;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+FCLASS: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+FCLASS: %u\r\n", channel->fclass);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) ||
                !at_args_get_number(&args, 0, 0, GSM_FCLASS_MAX, &service_class))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->fclass = service_class;
            return at_ok();
    }
}

/* 3GPP TS 27.007 sections 6.12 to 6.15: the modem offers no HSCSD; no document says whether the SX1 one does. */
static AtResult coroutine_fn gsm_handle_hscsd(
    GsmModemChannel *_channel,
    const AtCommand *_command,
    GString *_response
) {
    return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
}

/* 3GPP TS 27.007 section 7.11: forwarding is a network service. */
static AtResult coroutine_fn gsm_handle_ccfc(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long reason, mode;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CCFC: (0-5)\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 0, GSM_CCFC_REASON_MAX, &reason) ||
        !at_args_get_number(&args, 1, 0, GSM_CCFC_MODE_MAX, &mode))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
}

/* 3GPP TS 27.007 section 7.15: the TA keeps <n>; a USSD string needs the network, and there is no session to cancel. */
static AtResult coroutine_fn gsm_handle_cusd(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CUSD: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CUSD: %d\r\n", channel->is_ussd_reporting);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) ||
                !at_args_get_optional_number(&args, 0, 0, 0, GSM_CUSD_CANCEL, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (at_args_has(&args, 1))
                return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
            if (mode != GSM_CUSD_CANCEL)
                channel->is_ussd_reporting = mode;
            return at_ok();
    }
}

const GsmModemCommand gsm_modem_call_commands[] = {
    { "+CHLD", gsm_handle_chld },
    { "+CTFR", gsm_handle_ctfr },
    { "+VTS", gsm_handle_vts },
    { "+CMUT", gsm_handle_cmut },
    { "+CBST", gsm_handle_cbst, true },
    { "+FCLASS", gsm_handle_fclass, true },
    { "+CHSD", gsm_handle_hscsd, true },
    { "+CHSN", gsm_handle_hscsd, true },
    { "+CHSC", gsm_handle_hscsd, true },
    { "+CCFC", gsm_handle_ccfc },
    { "+CUSD", gsm_handle_cusd },
};

const size_t gsm_modem_call_commands_count = ARRAY_SIZE(gsm_modem_call_commands);
