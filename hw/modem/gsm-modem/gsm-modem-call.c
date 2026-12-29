/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "gsm-modem-internal.h"

/* 3GPP TS 27.007 section 7.11: <reason> 0 to 5 and <mode> 0 to 4 of +CCFC. */
#define GSM_CCFC_REASON_MAX 5
#define GSM_CCFC_MODE_MAX 4
/* 3GPP TS 27.007 section 7.15: <n> 2 cancels the USSD session. */
#define GSM_CUSD_CANCEL 2
/* R75 AT+CUSD: <dcs> 15, the GSM 7 bit default alphabet with the language unspecified, when it is left out. */
#define GSM_CUSD_DCS_DEFAULT 15
#define GSM_CUSD_DCS_MAX 255
/* 3GPP TS 23.038 section 5: the coding group in bits 7..4, the character set of groups 01xx and 1001 in bits 3..2. */
#define GSM_DCS_GROUP_SHIFT 4
#define GSM_DCS_GENERAL_GROUP_MASK 0x0C
#define GSM_DCS_CHARSET_SHIFT 2
#define GSM_DCS_CHARSET_MASK 0x03
#define GSM_DCS_DATA_8BIT 0x04
#define GSM_DCS_UCS2_WITH_LANGUAGE 0x11
/* 3GPP TS 23.038 section 6.1.2.3.1: CR pads seven spare bits and doubles a CR that ends on an octet boundary. */
#define GSM7_CR 0x0D
#define GSM7_SEPTETS_PER_8_OCTETS 8
#define GSM_USSD_SEPTETS_MAX (GSM_MS_USSD_STRING_MAX * 8 / 7)
/* 3GPP TS 23.038 section 6.2.1.1: a character of the extension table takes two septets. */
#define GSM7_SEPTETS_PER_CHAR_MAX 2
/* R75 AT+FCLASS: data, fax class 1 and fax class 2. */
#define GSM_FCLASS_MAX 2

typedef enum GsmDcsGroup GsmDcsGroup;
typedef enum GsmDcsCharset GsmDcsCharset;
typedef enum GsmCusdStatus GsmCusdStatus;

/* 3GPP TS 23.038 section 5: the CBS coding groups that name a character set other than the GSM default alphabet. */
enum GsmDcsGroup {
    GSM_DCS_GROUP_GENERAL = 0x4,
    GSM_DCS_GROUP_UDH = 0x9,
    GSM_DCS_GROUP_DATA = 0xF,
};

/* 3GPP TS 23.038 section 5: the character sets of a USSD string; a reserved coding means the GSM default alphabet. */
enum GsmDcsCharset {
    GSM_DCS_GSM7 = 0,
    GSM_DCS_8BIT = 1,
    GSM_DCS_UCS2 = 2,
};

/* 3GPP TS 27.007 section 7.15: the <m> of +CUSD this model reports. */
enum GsmCusdStatus {
    GSM_CUSD_DONE = 0,
    GSM_CUSD_ACTION_REQUIRED = 1,
    GSM_CUSD_TERMINATED = 2,
    GSM_CUSD_NOT_SUPPORTED = 4,
};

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

static GsmDcsCharset gsm_dcs_get_charset(uint8_t dcs) {
    GsmDcsCharset charset = (dcs >> GSM_DCS_CHARSET_SHIFT) & GSM_DCS_CHARSET_MASK;
    uint8_t group = dcs >> GSM_DCS_GROUP_SHIFT;

    if ((group & GSM_DCS_GENERAL_GROUP_MASK) == GSM_DCS_GROUP_GENERAL || group == GSM_DCS_GROUP_UDH) {
        return charset == GSM_DCS_8BIT || charset == GSM_DCS_UCS2 ? charset : GSM_DCS_GSM7;
    } else if (group == GSM_DCS_GROUP_DATA) {
        return (dcs & GSM_DCS_DATA_8BIT) ? GSM_DCS_8BIT : GSM_DCS_GSM7;
    } else if (dcs == GSM_DCS_UCS2_WITH_LANGUAGE) {
        return GSM_DCS_UCS2;
    }
    return GSM_DCS_GSM7;
}

/*
 * 3GPP TS 27.007 section 7.15: <str> in the TE character set for the GSM 7 bit default alphabet, packed by 3GPP TS
 * 23.038 section 6.1.2.3.1, otherwise hexadecimal octets. On failure @error is the +CME ERROR of the text.
 */
static bool gsm_ussd_encode(
    GsmModemChannel *channel,
    const char *text,
    uint8_t dcs,
    uint8_t string[GSM_MS_USSD_STRING_MAX],
    size_t *length,
    enum AtCmeError *error
) {
    gunichar chars[AT_LINE_MAX];
    uint8_t septets[AT_LINE_MAX * GSM7_SEPTETS_PER_CHAR_MAX + 1];

    *error = AT_CME_INVALID_CHARACTERS_IN_TEXT;
    if (gsm_dcs_get_charset(dcs) != GSM_DCS_GSM7) {
        if (strlen(text) > 2 * GSM_MS_USSD_STRING_MAX) {
            *error = AT_CME_TEXT_STRING_TOO_LONG;
            return false;
        }
        int size = charset_parse_hex(text, string, GSM_MS_USSD_STRING_MAX);
        if (size <= 0)
            return false;
        *length = size;
        return true;
    }
    int char_count = charset_te_to_unicode(channel->charset, text, chars, ARRAY_SIZE(chars));
    if (char_count <= 0)
        return false;
    int count = charset_unicode_to_gsm7(chars, char_count, septets, ARRAY_SIZE(septets) - 1);
    if (count < 0)
        return false;
    bool ends_with_cr = count % GSM7_SEPTETS_PER_8_OCTETS == 0 && septets[count - 1] == GSM7_CR;
    if (count % GSM7_SEPTETS_PER_8_OCTETS == GSM7_SEPTETS_PER_8_OCTETS - 1 || ends_with_cr)
        septets[count++] = GSM7_CR;
    if (DIV_ROUND_UP(count * 7, 8) > GSM_MS_USSD_STRING_MAX) {
        *error = AT_CME_TEXT_STRING_TOO_LONG;
        return false;
    }
    *length = charset_pack_gsm7(septets, count, 0, string);
    return true;
}

/*
 * 3GPP TS 23.038 section 6.1.2.3.1: the receiver drops a final CR that ends on an octet boundary. A channel with
 * is_ussd_hex gets the octets as they are.
 */
static void gsm_ussd_append_text(
    GsmModemChannel *channel,
    GString *text,
    uint8_t dcs,
    const uint8_t *string,
    size_t length
) {
    uint8_t septets[GSM_USSD_SEPTETS_MAX];
    gunichar chars[GSM_USSD_SEPTETS_MAX];

    if (channel->is_ussd_hex || gsm_dcs_get_charset(dcs) != GSM_DCS_GSM7) {
        g_string_append_c(text, '"');
        charset_append_hex(text, string, length);
        g_string_append_c(text, '"');
        return;
    }
    size_t count = length * 8 / 7;
    charset_unpack_gsm7(string, count, 0, septets);
    if (count && count % GSM7_SEPTETS_PER_8_OCTETS == 0 && septets[count - 1] == GSM7_CR)
        count--;
    size_t char_count = charset_gsm7_to_unicode(septets, count, chars, ARRAY_SIZE(chars));
    gsm_modem_append_quoted_text(channel, text, chars, char_count);
}

/* 3GPP TS 27.007 section 7.15: +CUSD: <m>[,<str>,<dcs>] on the channels with <n> 1. */
void gsm_modem_handle_ussd(void *opaque, GSMMsUssdResult result, uint8_t dcs, const uint8_t *string, size_t length) {
    static const GsmCusdStatus statuses[] = {
        [GSM_MS_USSD_RESULT] = GSM_CUSD_DONE,
        [GSM_MS_USSD_REQUEST] = GSM_CUSD_ACTION_REQUIRED,
        [GSM_MS_USSD_RELEASED] = GSM_CUSD_TERMINATED,
        [GSM_MS_USSD_FAILED] = GSM_CUSD_NOT_SUPPORTED,
    };
    GsmModem *s = opaque;

    for (size_t i = 0; i < ARRAY_SIZE(s->channels); i++) {
        GsmModemChannel *channel = &s->channels[i];
        if (!channel->is_ussd_reporting || !gsm_modem_is_at_channel(s, i))
            continue;
        g_autoptr(GString) urc = g_string_new(NULL);
        g_string_append_printf(urc, "+CUSD: %u", statuses[result]);
        if (string) {
            g_string_append_c(urc, ',');
            gsm_ussd_append_text(channel, urc, dcs, string, length);
            g_string_append_printf(urc, ",%u", dcs);
        }
        at_server_send_urc(&channel->at, urc->str);
    }
}

/*
 * 3GPP TS 27.007 section 7.15: the TA keeps <n>; <str> goes to the network, whose answer comes later as +CUSD, and
 * <n> 2 ends the dialogue. Without a network a USSD string fails.
 */
static AtResult coroutine_fn gsm_handle_cusd(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    uint8_t string[GSM_MS_USSD_STRING_MAX];
    AtArgs args;
    long mode, dcs;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CUSD: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CUSD: %d\r\n", channel->is_ussd_reporting);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) ||
                !at_args_get_optional_number(&args, 0, 0, 0, GSM_CUSD_CANCEL, &mode) ||
                !at_args_get_optional_number(&args, 2, GSM_CUSD_DCS_DEFAULT, 0, GSM_CUSD_DCS_MAX, &dcs)) {
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            }
            if (mode == GSM_CUSD_CANCEL) {
                if (s->ms)
                    gsm_ms_ussd_cancel(s->ms);
                return at_ok();
            }
            channel->is_ussd_reporting = mode;
            if (!at_args_has(&args, 1))
                return at_ok();
            if (!s->ms || !gsm_modem_is_registered(s))
                return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
            const char *text = at_args_get_string(&args, 1);
            enum AtCmeError error = AT_CME_INVALID_CHARACTERS_IN_TEXT;
            size_t length;
            if (!text || !gsm_ussd_encode(channel, text, dcs, string, &length, &error))
                return at_cme_error(error);
            if (!gsm_ms_ussd_send(s->ms, dcs, string, length))
                return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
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
