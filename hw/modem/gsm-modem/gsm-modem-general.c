/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"

#include "gsm-modem.h"

#define GSM_EF_AD 0x6FAD
#define GSM_EF_SPN 0x6F46
#define GSM_AD_MNC_LENGTH_OFFSET 3
#define GSM_SPN_SIZE 17
#define GSM_IMSI_DIGITS 16
#define GSM_DEFAULT_MNC_LENGTH 2
#define GSM_LONG_MNC_LENGTH 3
#define GSM_MCC_LENGTH 3
#define GSM_PLMN_TEXT_SIZE (GSM_MCC_LENGTH + GSM_LONG_MNC_LENGTH + 1)
/* 3GPP TS 27.007 section 8.5: the signal and bit error rate the modem reports without a radio. */
#define GSM_CSQ_RSSI 20
#define GSM_CSQ_UNKNOWN 99

/* 3GPP TS 27.007 section 7.2: <stat> of +CREG. */
enum GsmRegistration {
    GSM_REGISTRATION_NOT_SEARCHING = 0,
    GSM_REGISTRATION_HOME = 1,
};

static const char *gsm_modem_get_manufacturer(GsmModem *s) {
    return s->manufacturer ?: GSM_MODEM_GET_CLASS(s)->manufacturer;
}

static const char *gsm_modem_get_model(GsmModem *s) {
    return s->model ?: GSM_MODEM_GET_CLASS(s)->model;
}

static const char *gsm_modem_get_revision(GsmModem *s) {
    return s->revision ?: GSM_MODEM_GET_CLASS(s)->revision;
}

static const char *gsm_modem_get_imei(GsmModem *s) {
    return s->imei ?: GSM_MODEM_DEFAULT_IMEI;
}

static bool gsm_modem_is_registered(GsmModem *s) {
    return s->sim.state == SIM_STATE_READY && s->functionality == 1;
}

static AtResult coroutine_fn gsm_modem_reply_text(const AtCommand *command, GString *response, const char *text) {
    if (command->form != AT_FORM_TEST)
        g_string_append_printf(response, "%s\r\n", text);
    return at_ok();
}

/* 3GPP TS 27.007 sections 5.1 to 5.4 and ITU-T V.250 section 6.1: the identity of the ME. */
static AtResult coroutine_fn gsm_handle_manufacturer(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_reply_text(command, response, gsm_modem_get_manufacturer(channel->modem));
}

static AtResult coroutine_fn gsm_handle_model(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_modem_reply_text(command, response, gsm_modem_get_model(channel->modem));
}

static AtResult coroutine_fn gsm_handle_revision(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_reply_text(command, response, gsm_modem_get_revision(channel->modem));
}

static AtResult coroutine_fn gsm_handle_imei(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_modem_reply_text(command, response, gsm_modem_get_imei(channel->modem));
}

/* ITU-T V.250 section 6.1.3: ATI lists manufacturer, model and revision. */
static AtResult coroutine_fn gsm_handle_i(GsmModemChannel *channel, const AtCommand *_command, GString *response) {
    GsmModem *s = channel->modem;

    g_string_append_printf(response, "%s\r\n%s\r\n%s\r\n", gsm_modem_get_manufacturer(s), gsm_modem_get_model(s),
        gsm_modem_get_revision(s));
    return at_ok();
}

/* The V.250 parameters the modem accepts without a function behind them. */
static AtResult coroutine_fn gsm_handle_accepted(
    GsmModemChannel *_channel,
    const AtCommand *_command,
    GString *_response
) {
    return at_ok();
}

/* ITU-T V.250 sections 6.3.1 and 6.3.5: without the network there is no call to set up or answer. */
static AtResult coroutine_fn gsm_handle_no_call(
    GsmModemChannel *_channel,
    const AtCommand *_command,
    GString *_response
) {
    return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
}

static AtResult coroutine_fn gsm_handle_cscs(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    enum Charset charset;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append_printf(response, "+CSCS: (%s)\r\n", charset_get_names());
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CSCS: \"%s\"\r\n", charset_get_name(channel->charset));
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
                !charset_from_name(at_args_get_string(&args, 0), &charset))
                return at_error();
            channel->charset = charset;
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 9.1: 0 reports ERROR, 1 the numeric and 2 the verbose +CME ERROR. */
static AtResult coroutine_fn gsm_handle_cmee(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMEE: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CMEE: %d\r\n", channel->at.cmee);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 2, &mode))
                return at_error();
            channel->at.cmee = mode;
            return at_ok();
    }
}

/*
 * 3GPP TS 27.007 section 5.7: basic option, UIH frames, the default rate, N1 31, T1 100 ms, N2 3, T2 300 ms, T3 1 s
 * and a window of 2.
 */
static AtResult coroutine_fn gsm_handle_cmux(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMUX: (0),(0),(1-7),(31),(10),(3),(30),(10),(1-7)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append(response, "+CMUX: 0,0,5,31,10,3,30,10,2\r\n");
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 0, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (channel->modem->is_mux)
                return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
            gsm_modem_schedule_mux_start(channel->modem);
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 8.2: 0 powers the SIM down, 1 is full functionality, 4 leaves the SIM with the radio off. */
static AtResult coroutine_fn gsm_handle_cfun(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long fun;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CFUN: (0,1,4),(0)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CFUN: %d\r\n", s->functionality);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 4, &fun) ||
                (fun != 0 && fun != 1 && fun != 4))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            bool was_off = s->functionality == 0;
            s->functionality = fun;
            if (fun == 0) {
                sim_access_stop(&s->sim);
            } else if (was_off) {
                sim_access_start(&s->sim);
            }
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 8.1: 0 ready; no call can be in progress without the network. */
static AtResult coroutine_fn gsm_handle_cpas(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    g_string_append(response, command->form == AT_FORM_TEST ? "+CPAS: (0-5)\r\n" : "+CPAS: 0\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_gcap(GsmModemChannel *_channel, const AtCommand *_command, GString *response) {
    g_string_append(response, "+GCAP: +CGSM\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_csq(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CSQ: (0-31,99),(0-7,99)\r\n");
        return at_ok();
    }
    unsigned rssi = gsm_modem_is_registered(channel->modem) ? GSM_CSQ_RSSI : GSM_CSQ_UNKNOWN;
    g_string_append_printf(response, "+CSQ: %u,%u\r\n", rssi, GSM_CSQ_UNKNOWN);
    return at_ok();
}

/* 3GPP TS 27.007 section 8.4: the ME runs from the battery; the board does not tell the modem its level. */
static AtResult coroutine_fn gsm_handle_cbc(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    g_string_append(response, command->form == AT_FORM_TEST ? "+CBC: (0-3),(0-100)\r\n" : "+CBC: 0,80\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_creg(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode;
    enum GsmRegistration registration = gsm_modem_is_registered(channel->modem) ? GSM_REGISTRATION_HOME :
        GSM_REGISTRATION_NOT_SEARCHING;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CREG: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CREG: %u,%u\r\n", channel->creg, registration);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 2, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->creg = mode;
            return at_ok();
    }
}

/* 3GPP TS 31.102 section 4.2.18 and GSM 11.11 section 10.3.18: byte 4 of EF AD holds the length of the MNC. */
void coroutine_fn gsm_modem_get_home_plmn(GsmModem *s, char *plmn) {
    char imsi[GSM_IMSI_DIGITS];
    uint8_t ad[GSM_AD_MNC_LENGTH_OFFSET + 1];
    size_t mnc_length = GSM_DEFAULT_MNC_LENGTH;

    sim_access_get_imsi_digits(&s->sim, imsi, sizeof(imsi));
    if (sim_access_read_binary(&s->sim, GSM_EF_AD, 0, ad, sizeof(ad)) == GSM11_STATUS_SUCCESS &&
        (ad[GSM_AD_MNC_LENGTH_OFFSET] & 0x0F) == GSM_LONG_MNC_LENGTH)
        mnc_length = GSM_LONG_MNC_LENGTH;
    pstrcpy(plmn, GSM_MCC_LENGTH + mnc_length + 1, imsi);
}

static void coroutine_fn gsm_modem_append_operator_name(GsmModemChannel *channel, GString *response, const char *plmn) {
    uint8_t spn[GSM_SPN_SIZE];
    gunichar name[GSM_SPN_SIZE];
    size_t size = 0;

    if (sim_access_read_binary(&channel->modem->sim, GSM_EF_SPN, 0, spn, sizeof(spn)) == GSM11_STATUS_SUCCESS)
        size = charset_decode_sim_alpha(&spn[1], sizeof(spn) - 1, name, ARRAY_SIZE(name));
    if (!size) {
        g_string_append_printf(response, "\"%s\"", plmn);
        return;
    }
    gsm_modem_append_quoted_text(channel, response, name, size);
}

/* 3GPP TS 27.007 section 7.21: the operator names the ME knows; this one knows the home operator of the SIM. */
void coroutine_fn gsm_modem_append_operator_list(GsmModemChannel *channel, GString *response, const char *prefix) {
    char plmn[GSM_PLMN_TEXT_SIZE];

    if (channel->modem->sim.state != SIM_STATE_READY)
        return;
    gsm_modem_get_home_plmn(channel->modem, plmn);
    g_string_append_printf(response, "%s: \"%s\",", prefix, plmn);
    gsm_modem_append_operator_name(channel, response, plmn);
    g_string_append(response, "\r\n");
}

static AtResult coroutine_fn gsm_handle_copn(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        gsm_modem_append_operator_list(channel, response, "+COPN");
    return at_ok();
}

/* 3GPP TS 27.007 section 7.3: the only operator is the home operator of the SIM. */
static AtResult coroutine_fn gsm_handle_cops(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    char plmn[GSM_PLMN_TEXT_SIZE];
    AtArgs args;
    long mode, format;

    if (command->form == AT_FORM_SET) {
        if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 4, &mode) ||
            !at_args_get_optional_number(&args, 1, channel->cops_format, 0, 2, &format))
            return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
        if (mode == 3 || at_args_has(&args, 1))
            channel->cops_format = format;
        return at_ok();
    }
    if (!gsm_modem_is_registered(s)) {
        g_string_append(response, command->form == AT_FORM_TEST ? "+COPS: ,,(0-4),(0-2)\r\n" : "+COPS: 0\r\n");
        return at_ok();
    }

    gsm_modem_get_home_plmn(s, plmn);
    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+COPS: (2,");
        gsm_modem_append_operator_name(channel, response, plmn);
        g_string_append_c(response, ',');
        gsm_modem_append_operator_name(channel, response, plmn);
        g_string_append_printf(response, ",\"%s\"),,(0-4),(0-2)\r\n", plmn);
        return at_ok();
    }
    g_string_append_printf(response, "+COPS: 0,%u,", channel->cops_format);
    if (channel->cops_format == 2) {
        g_string_append_printf(response, "\"%s\"", plmn);
    } else {
        gsm_modem_append_operator_name(channel, response, plmn);
    }
    g_string_append(response, "\r\n");
    return at_ok();
}

/* 3GPP TS 27.007 section 8.9: the indicators the SX1 software asks for, with their current values. */
static AtResult coroutine_fn gsm_handle_cind(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    bool is_registered = gsm_modem_is_registered(channel->modem);

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CIND: (\"battchg\",(0-5)),(\"signal\",(0-5)),(\"service\",(0,1)),"
            "(\"sounder\",(0,1)),(\"message\",(0,1)),(\"call\",(0,1)),(\"vox\",(0,1)),(\"roam\",(0,1)),"
            "(\"smsfull\",(0,1))\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "+CIND: 4,%d,%d,0,0,0,0,0,0\r\n", is_registered ? 4 : 0, is_registered);
        return at_ok();
    }
    return at_ok();
}

/* 3GPP TS 27.007 section 8.10: the TA keeps <mode>, <keyp>, <disp>, <ind> and <bfr>; there are no events to report. */
static AtResult coroutine_fn gsm_handle_cmer(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    static const long maximums[ARRAY_SIZE(channel->cmer)] = { 3, 0, 0, 2, 1 };
    long values[ARRAY_SIZE(channel->cmer)];
    AtArgs args;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMER: (0-3),(0),(0),(0-2),(0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CMER: %u,%u,%u,%u,%u\r\n", channel->cmer[0], channel->cmer[1],
                channel->cmer[2], channel->cmer[3], channel->cmer[4]);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            for (size_t i = 0; i < ARRAY_SIZE(values); i++) {
                if (!at_args_get_optional_number(&args, i, channel->cmer[i], 0, maximums[i], &values[i]))
                    return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            }
            for (size_t i = 0; i < ARRAY_SIZE(values); i++)
                channel->cmer[i] = values[i];
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 7.18: there are no calls without the network. */
static AtResult coroutine_fn gsm_handle_clcc(GsmModemChannel *_channel, const AtCommand *_command, GString *_response) {
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_ceer(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        g_string_append(response, "+CEER: \"No cause\"\r\n");
    return at_ok();
}

/*
 * 3GPP TS 27.007 sections 7.6 to 7.12: the TA keeps the setting <n>; +CLIP, +CLIR, +COLP and +CSSN also report what
 * the network provisions, which is unknown (2) without the network.
 */
static AtResult coroutine_fn gsm_handle_presentation(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    enum GsmModemPresentation setting
) {
    AtArgs args;
    long value;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append_printf(response, "%s: (0,1)\r\n", command->name);
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, setting == GSM_MODEM_CCWA ? "%s: %u\r\n" : "%s: %u,2\r\n", command->name,
                channel->presentation[setting]);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &value))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->presentation[setting] = value;
            return at_ok();
    }
}

static AtResult coroutine_fn gsm_handle_clip(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_presentation(channel, command, response, GSM_MODEM_CLIP);
}

static AtResult coroutine_fn gsm_handle_clir(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_presentation(channel, command, response, GSM_MODEM_CLIR);
}

static AtResult coroutine_fn gsm_handle_colp(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_presentation(channel, command, response, GSM_MODEM_COLP);
}

static AtResult coroutine_fn gsm_handle_ccwa(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_presentation(channel, command, response, GSM_MODEM_CCWA);
}

static AtResult coroutine_fn gsm_handle_cssn(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_presentation(channel, command, response, GSM_MODEM_CSSN);
}

const GsmModemCommand gsm_modem_general_commands[] = {
    { "", gsm_handle_accepted, true },
    { "A", gsm_handle_no_call, true },
    { "D", gsm_handle_no_call, true },
    { "O", gsm_handle_no_call, true },
    { "H", gsm_handle_accepted, true },
    { "I", gsm_handle_i, true },
    { "X", gsm_handle_accepted, true },
    { "L", gsm_handle_accepted, true },
    { "M", gsm_handle_accepted, true },
    { "P", gsm_handle_accepted, true },
    { "T", gsm_handle_accepted, true },
    { "&C", gsm_handle_accepted, true },
    { "&D", gsm_handle_accepted, true },
    { "&S", gsm_handle_accepted, true },
    { "&W", gsm_handle_accepted, true },
    { "+CGMI", gsm_handle_manufacturer, true },
    { "+GMI", gsm_handle_manufacturer, true },
    { "+CGMM", gsm_handle_model, true },
    { "+GMM", gsm_handle_model, true },
    { "+CGMR", gsm_handle_revision, true },
    { "+GMR", gsm_handle_revision, true },
    { "+CGSN", gsm_handle_imei, true },
    { "+GSN", gsm_handle_imei, true },
    { "+GCAP", gsm_handle_gcap, true },
    { "+CSCS", gsm_handle_cscs, true },
    { "+CMEE", gsm_handle_cmee, true },
    { "+CMUX", gsm_handle_cmux, true },
    { "+CFUN", gsm_handle_cfun, true },
    { "+CPAS", gsm_handle_cpas, true },
    { "+IPR", gsm_handle_accepted, true },
    { "+ICF", gsm_handle_accepted, true },
    { "+IFC", gsm_handle_accepted, true },
    { "+CR", gsm_handle_accepted, true },
    { "+CRC", gsm_handle_accepted, true },
    { "+CSQ", gsm_handle_csq, true },
    { "+CBC", gsm_handle_cbc, true },
    { "+CREG", gsm_handle_creg, true },
    { "+COPS", gsm_handle_cops },
    { "+COPN", gsm_handle_copn },
    { "+CIND", gsm_handle_cind, true },
    { "+CMER", gsm_handle_cmer, true },
    { "+CLCC", gsm_handle_clcc },
    { "+CHUP", gsm_handle_accepted },
    { "+CEER", gsm_handle_ceer, true },
    { "+CLIP", gsm_handle_clip },
    { "+CLIR", gsm_handle_clir },
    { "+COLP", gsm_handle_colp },
    { "+CCWA", gsm_handle_ccwa },
    { "+CSSN", gsm_handle_cssn },
};

const size_t gsm_modem_general_commands_count = ARRAY_SIZE(gsm_modem_general_commands);
