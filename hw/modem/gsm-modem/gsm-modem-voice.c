/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "gsm-modem-internal.h"

/* 3GPP TS 24.008 section 10.5.4.7: ISDN numbering plan, type of number unknown or international. */
#define GSM_NUMBER_UNKNOWN 0x81
#define GSM_NUMBER_INTERNATIONAL 0x91
/* 3GPP TS 27.007 sections 7.6 and 7.18: <type> of a number that is not known. */
#define GSM_NUMBER_TYPE_DEFAULT 128
/* 3GPP TS 27.007 section 8.10: <mode> and <ind> of +CMER. */
#define GSM_CMER_MODE 0
#define GSM_CMER_IND 3
/* The ringing cadence of ETS 300 001 in most networks: a second of tone and four of pause. */
#define GSM_RING_PERIOD_NS (5 * NANOSECONDS_PER_SECOND)
/* R75 AT+VTS: the longest string of digits and the longest tone, in tenths of a second. */
#define GSM_VTS_DIGITS_MAX 29
#define GSM_VTD_MAX 255
#define GSM_VTD_UNIT_MS 100

typedef enum GsmClccStatus GsmClccStatus;
typedef enum GsmClipValidity GsmClipValidity;
typedef enum GsmCpasStatus GsmCpasStatus;
typedef enum GsmCmerIndicators GsmCmerIndicators;

/* 3GPP TS 27.007 section 7.18: <stat> of +CLCC. */
enum GsmClccStatus {
    GSM_CLCC_ACTIVE = 0,
    GSM_CLCC_DIALING = 2,
    GSM_CLCC_ALERTING = 3,
    GSM_CLCC_INCOMING = 4,
};

/* 3GPP TS 27.007 section 7.6: <CLI validity> of +CLIP. */
enum GsmClipValidity {
    GSM_CLIP_VALID = 0,
    GSM_CLIP_WITHHELD = 1,
    GSM_CLIP_UNAVAILABLE = 2,
};

/* 3GPP TS 27.007 section 8.1: <pas> of +CPAS. */
enum GsmCpasStatus {
    GSM_CPAS_READY = 0,
    GSM_CPAS_RINGING = 3,
    GSM_CPAS_CALL = 4,
};

/* R75 AT+CMER: <ind>, which indicators +CIEV reports. */
enum GsmCmerIndicators {
    GSM_CMER_IND_NONE = 0,
    GSM_CMER_IND_SELECTED = 1,
    GSM_CMER_IND_ALL = 2,
};

static GSMMsCallState gsm_modem_get_call_state(GsmModem *s) {
    return s->ms ? gsm_ms_get_call(s->ms)->state : GSM_MS_CALL_NONE;
}

/*
 * The voice path of the phone is open while the network has a speech channel for an outgoing call, whose tones the
 * user hears before the answer, or for an answered one.
 */
static void gsm_modem_update_voice(GsmModem *s) {
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);
    GSMMsCallState state = gsm_modem_get_call_state(s);
    bool is_on = s->has_speech_channel && state != GSM_MS_CALL_NONE && state != GSM_MS_CALL_INCOMING;

    if (s->is_voice_on == is_on)
        return;
    s->is_voice_on = is_on;
    if (klass->set_voice)
        klass->set_voice(s, is_on);
}

void gsm_modem_voice_handle_channel(void *opaque, bool is_on) {
    GsmModem *s = opaque;

    s->has_speech_channel = is_on;
    if (is_on) {
        gsm_fr_encoder_init(&s->speech_encoder);
        gsm_fr_decoder_init(&s->speech_decoder);
    }
    gsm_modem_update_voice(s);
}

void gsm_modem_voice_handle_requested(void *opaque, GSMFrFrame *frame) {
    GsmModem *s = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);
    int16_t samples[GSM_FR_FRAME_SAMPLES] = { 0 };

    if (s->is_voice_on && klass->read_voice)
        klass->read_voice(s, samples);
    if (s->is_call_muted || gsm_modem_get_call_state(s) != GSM_MS_CALL_ACTIVE)
        memset(samples, 0, sizeof(samples));
    gsm_fr_encode(&s->speech_encoder, samples, frame);
}

void gsm_modem_voice_handle_received(void *opaque, const GSMFrFrame *frame) {
    GsmModem *s = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);
    int16_t samples[GSM_FR_FRAME_SAMPLES];

    if (frame) {
        gsm_fr_decode(&s->speech_decoder, frame, samples);
    } else {
        gsm_fr_decode_lost(&s->speech_decoder, samples);
    }
    if (s->is_voice_on && klass->write_voice)
        klass->write_voice(s, samples);
}

static const char *gsm_modem_get_number_prefix(const GSMMsCallNumber *number) {
    return number->type == GSM_NUMBER_INTERNATIONAL ? "+" : "";
}

static void gsm_modem_send_call_urc(GsmModem *s, const char *urc) {
    for (size_t i = 0; i < ARRAY_SIZE(s->channels); i++) {
        if (gsm_modem_is_at_channel(s, i))
            at_server_send_urc(&s->channels[i].at, urc);
    }
}

/* 3GPP TS 27.007 sections 6.11 and 7.6: RING, or +CRING with the bearer after AT+CRC=1, then +CLIP. */
static void gsm_modem_ring(GsmModem *s) {
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);
    const GSMMsCallNumber *number = &gsm_ms_get_call(s->ms)->number;
    g_autofree char *clip = NULL;

    if (number->digits[0] && !number->is_withheld) {
        clip = g_strdup_printf("+CLIP: \"%s%s\",%u,,,,%u", gsm_modem_get_number_prefix(number), number->digits,
            number->type, GSM_CLIP_VALID);
    } else {
        clip = g_strdup_printf("+CLIP: \"\",%u,,,,%u", GSM_NUMBER_TYPE_DEFAULT,
            number->is_withheld ? GSM_CLIP_WITHHELD : GSM_CLIP_UNAVAILABLE);
    }
    for (size_t i = 0; i < ARRAY_SIZE(s->channels); i++) {
        GsmModemChannel *channel = &s->channels[i];
        if (!gsm_modem_is_at_channel(s, i))
            continue;
        at_server_send_urc(&channel->at, channel->is_cring ? klass->voice_cring : "RING");
        if (channel->presentation[GSM_MODEM_CLIP])
            at_server_send_urc(&channel->at, clip);
    }
    timer_mod(&s->ring_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GSM_RING_PERIOD_NS);
}

static void gsm_modem_handle_ring_timer(void *opaque) {
    gsm_modem_ring(opaque);
}

static bool gsm_modem_reports_indicator(const GsmModemChannel *channel, unsigned indicator) {
    if (!channel->cmer[GSM_CMER_MODE])
        return false;
    switch (channel->cmer[GSM_CMER_IND]) {
        case GSM_CMER_IND_SELECTED:
            return !(channel->hidden_indicators & BIT(indicator));
        case GSM_CMER_IND_ALL:
            return true;
        default:
            return false;
    }
}

void gsm_modem_send_indicator(GsmModem *s, unsigned indicator, unsigned value) {
    g_autofree char *urc = g_strdup_printf("+CIEV: %u,%u", indicator, value);

    for (size_t i = 0; i < ARRAY_SIZE(s->channels); i++) {
        GsmModemChannel *channel = &s->channels[i];
        if (gsm_modem_reports_indicator(channel, indicator) && gsm_modem_is_at_channel(s, i))
            at_server_send_urc(&channel->at, urc);
    }
}

/* 3GPP TS 27.007 section 8.9: "call" is 1 while a call is in progress. */
static void gsm_modem_report_call_indicator(GsmModem *s, bool is_in_call) {
    if (s->is_in_call == is_in_call)
        return;
    s->is_in_call = is_in_call;
    gsm_modem_send_indicator(s, GSM_MODEM_GET_CLASS(s)->call_indicator, is_in_call);
}

static const char *gsm_modem_get_end_code(uint8_t cause) {
    switch (cause) {
        case GSM_MS_CC_CAUSE_USER_BUSY:
            return "BUSY";
        case GSM_MS_CC_CAUSE_NO_USER_RESPONDING:
        case GSM_MS_CC_CAUSE_NO_ANSWER:
            return "NO ANSWER";
        default:
            return "NO CARRIER";
    }
}

/*
 * The result code of a call that ended by itself goes to the channel that dialed or answered it, and to all that rang
 * when nobody answered. ITU-T V.250 section 6.3.6: the user who hung up gets only the OK of H.
 */
static void gsm_modem_report_call_end(GsmModem *s, uint8_t cause) {
    const char *code = gsm_modem_get_end_code(cause);

    s->call_cause = cause;
    s->is_call_muted = false;
    if (!s->is_hanging_up) {
        if (s->call_channel && gsm_modem_is_at_channel(s, s->call_channel->dlci)) {
            at_server_send_urc(&s->call_channel->at, code);
        } else if (timer_pending(&s->ring_timer)) {
            gsm_modem_send_call_urc(s, code);
        }
    }
    timer_del(&s->ring_timer);
    s->is_hanging_up = false;
    s->call_channel = NULL;
}

/* 3GPP TS 27.007 section 7.8: +COLP tells who answered, when the network does. */
static void gsm_modem_report_connected(GsmModem *s, const GSMMsCall *call) {
    const GSMMsCallNumber *number = &call->connected_number;

    if (!number->digits[0] || number->is_withheld)
        return;
    if (!s->call_channel || !s->call_channel->presentation[GSM_MODEM_COLP] ||
        !gsm_modem_is_at_channel(s, s->call_channel->dlci)) {
        return;
    }
    g_autofree char *urc = g_strdup_printf("+COLP: \"%s%s\",%u", gsm_modem_get_number_prefix(number), number->digits,
        number->type);
    at_server_send_urc(&s->call_channel->at, urc);
}

void gsm_modem_voice_handle_call(void *opaque, const GSMMsCall *call) {
    GsmModem *s = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);

    switch (call->state) {
        case GSM_MS_CALL_NONE:
            gsm_modem_report_call_end(s, call->cause);
            break;
        case GSM_MS_CALL_INCOMING:
            gsm_modem_ring(s);
            break;
        case GSM_MS_CALL_ACTIVE:
            timer_del(&s->ring_timer);
            gsm_modem_report_connected(s, call);
            break;
        case GSM_MS_CALL_DIALING:
        case GSM_MS_CALL_ALERTING:
            break;
    }
    gsm_modem_report_call_indicator(s, call->state != GSM_MS_CALL_NONE);
    if (klass->handle_call)
        klass->handle_call(s, call);
    gsm_modem_update_voice(s);
    gsm_modem_waiters_wake(&s->call_waiters);
}

/*
 * R75 "The ATD command": <dial> up to its semicolon with the modifiers T and P, which do nothing, and I and i, which
 * restrict or allow the presentation of the own number for this call. ITU-T V.250 section 6.3.1: spaces, hyphens and
 * parentheses are for the reader.
 */
static bool gsm_modem_parse_dial(const char *dial, size_t length, GSMMsCallNumber *number, GSMMsClir *clir) {
    size_t count = 0;

    *number = (GSMMsCallNumber) { .type = GSM_NUMBER_UNKNOWN };
    for (size_t i = 0; i < length; i++) {
        char c = g_ascii_tolower(dial[i]);
        if (strchr("tp -()", c))
            continue;
        if (c == 'i') {
            *clir = dial[i] == 'I' ? GSM_MS_CLIR_INVOCATION : GSM_MS_CLIR_SUPPRESSION;
        } else if (c == '+' && count == 0) {
            number->type = GSM_NUMBER_INTERNATIONAL;
        } else if (strchr("0123456789*#abc", c) && count < GSM_MS_CALL_DIGITS_MAX) {
            number->digits[count++] = c;
        } else {
            return false;
        }
    }
    return count > 0;
}

/* R75 "The ATD command": the semicolon makes a voice call, and OK comes as soon as it is started. */
static AtResult coroutine_fn gsm_handle_dial(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    size_t length = strlen(command->args);
    GSMMsClir clir = channel->presentation[GSM_MODEM_CLIR];
    GSMMsCallNumber number;

    if (!length || command->args[length - 1] != ';')
        return gsm_modem_gprs_handle_dial(channel, command, response);
    if (!gsm_modem_parse_dial(command->args, length - 1, &number, &clir))
        return at_cme_error(AT_CME_INVALID_CHARACTERS_IN_DIAL_STRING);
    if (!s->ms || !gsm_modem_is_registered(s))
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    if (!gsm_ms_call_dial(s->ms, &number, clir))
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    if (gsm_modem_get_call_state(s) == GSM_MS_CALL_NONE)
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    s->call_channel = channel;
    return at_ok();
}

/* ITU-T V.250 section 6.3.5: A answers the incoming call; the result comes when the call is connected or lost. */
static AtResult coroutine_fn gsm_modem_answer_call(GsmModemChannel *channel) {
    GsmModem *s = channel->modem;

    if (!s->ms || !gsm_ms_call_answer(s->ms))
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    timer_del(&s->ring_timer);
    while (gsm_modem_get_call_state(s) == GSM_MS_CALL_INCOMING)
        gsm_modem_waiters_wait(&s->call_waiters);
    if (gsm_modem_get_call_state(s) != GSM_MS_CALL_ACTIVE)
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    s->call_channel = channel;
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_answer(
    GsmModemChannel *channel,
    const AtCommand *_command,
    GString *_response
) {
    return gsm_modem_answer_call(channel);
}

/* 3GPP TS 22.030 section 6.5.5.1: a user who hangs up on a ringing call is busy. OK comes when the call is gone. */
static void coroutine_fn gsm_modem_hang_up_call(GsmModem *s) {
    bool is_ringing = gsm_modem_get_call_state(s) == GSM_MS_CALL_INCOMING;

    s->is_hanging_up = true;
    timer_del(&s->ring_timer);
    gsm_ms_call_hang_up(s->ms, is_ringing ? GSM_MS_CC_CAUSE_USER_BUSY : GSM_MS_CC_CAUSE_NORMAL);
    while (s->is_hanging_up)
        gsm_modem_waiters_wait(&s->call_waiters);
}

/* ITU-T V.250 section 6.3.6: H clears the data call of its channel, or else the voice call. */
static AtResult coroutine_fn gsm_handle_hook(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;

    if (s->ppp_channel == channel)
        return gsm_modem_gprs_handle_hook(channel, command, response);
    if (gsm_modem_get_call_state(s) != GSM_MS_CALL_NONE)
        gsm_modem_hang_up_call(s);
    return at_ok();
}

/* 3GPP TS 27.007 section 6.5. */
static AtResult coroutine_fn gsm_handle_chup(GsmModemChannel *channel, const AtCommand *command, GString *_response) {
    if (command->form == AT_FORM_ACTION && gsm_modem_get_call_state(channel->modem) != GSM_MS_CALL_NONE)
        gsm_modem_hang_up_call(channel->modem);
    return at_ok();
}

/*
 * 3GPP TS 27.007 section 7.13 and 3GPP TS 22.030 section 6.5.5.1. The stack has one call: 0 refuses it while it
 * rings, 1 and 2 answer it, 1 and 1<x> end it otherwise; there is nothing to hold, join or transfer.
 */
static AtResult coroutine_fn gsm_handle_chld(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    GSMMsCallState state = gsm_modem_get_call_state(s);
    bool is_ringing = state == GSM_MS_CALL_INCOMING;
    AtArgs args;
    long operation;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CHLD: (0,1,1x,2)\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 0, INT_MAX, &operation)) {
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    }
    if (is_ringing && (operation == 1 || operation == 2))
        return gsm_modem_answer_call(channel);
    bool ends_call = operation == 10 + GSM_MODEM_CALL_ID || (operation == 0 && is_ringing) || operation == 1;
    if (state == GSM_MS_CALL_NONE || !ends_call)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    gsm_modem_hang_up_call(s);
    return at_ok();
}

/*
 * R75 AT+VTS: one digit, with a duration of its own if given, or a string of digits. OK comes when the network has
 * been asked for the tones, not when they are over.
 */
static AtResult coroutine_fn gsm_handle_vts(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long duration;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "(0-9,#,*,A-D),(1-255)\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !at_args_get_optional_number(&args, 1, channel->dtmf_duration, 1, GSM_VTD_MAX, &duration)) {
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    }
    g_autofree char *digits = g_ascii_strup(at_args_get_string(&args, 0), -1);
    size_t length = strlen(digits);
    if (length > GSM_VTS_DIGITS_MAX)
        return at_cme_error(AT_CME_TEXT_STRING_TOO_LONG);
    if (length > 1 && at_args_has(&args, 1))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    if (!length || strspn(digits, GSM_MS_DTMF_DIGITS) != length)
        return at_cme_error(AT_CME_INVALID_CHARACTERS_IN_TEXT);
    if (!s->ms || !gsm_ms_call_send_dtmf(s->ms, digits, duration * GSM_VTD_UNIT_MS))
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    return at_ok();
}

/* R75 AT+VTD: the answers have no command name in front. */
static AtResult coroutine_fn gsm_handle_vtd(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long duration;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "(1-255)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "%u\r\n", channel->dtmf_duration);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 1, GSM_VTD_MAX, &duration))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->dtmf_duration = duration;
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 8.24: the uplink is muted for the rest of the call. */
static AtResult coroutine_fn gsm_handle_cmut(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long is_muted;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMUT: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CMUT: %d\r\n", s->is_call_muted);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 1, &is_muted))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (gsm_modem_get_call_state(s) == GSM_MS_CALL_NONE)
                return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
            s->is_call_muted = is_muted;
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 7.18: +CLCC: <id>,<dir>,<stat>,<mode>,<mpty>[,<number>,<type>] with <mode> 0, voice. */
static AtResult coroutine_fn gsm_handle_clcc(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    static const GsmClccStatus statuses[] = {
        [GSM_MS_CALL_DIALING] = GSM_CLCC_DIALING,
        [GSM_MS_CALL_ALERTING] = GSM_CLCC_ALERTING,
        [GSM_MS_CALL_INCOMING] = GSM_CLCC_INCOMING,
        [GSM_MS_CALL_ACTIVE] = GSM_CLCC_ACTIVE,
    };
    GsmModem *s = channel->modem;
    GSMMsCallState state = gsm_modem_get_call_state(s);

    if (command->form == AT_FORM_TEST || state == GSM_MS_CALL_NONE)
        return at_ok();
    const GSMMsCall *call = gsm_ms_get_call(s->ms);
    g_string_append_printf(response, "+CLCC: %u,%u,%u,0,0", GSM_MODEM_CALL_ID, call->is_incoming, statuses[state]);
    if (call->number.digits[0] && !call->number.is_withheld) {
        g_string_append_printf(response, ",\"%s%s\",%u", gsm_modem_get_number_prefix(&call->number),
            call->number.digits, call->number.type);
    }
    g_string_append(response, "\r\n");
    return at_ok();
}

/* R75 AT+CEER: the cause of the last call, a number of 3GPP TS 24.008 section 10.5.4.11. */
static AtResult coroutine_fn gsm_handle_ceer(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        g_string_append_printf(response, "+CEER: %u\r\n", channel->modem->call_cause);
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_cpas(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GSMMsCallState state = gsm_modem_get_call_state(channel->modem);
    GsmCpasStatus status = state == GSM_MS_CALL_NONE ? GSM_CPAS_READY : GSM_CPAS_CALL;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CPAS: (0,3,4)\r\n");
        return at_ok();
    }
    if (state == GSM_MS_CALL_INCOMING)
        status = GSM_CPAS_RINGING;
    g_string_append_printf(response, "+CPAS: %u\r\n", status);
    return at_ok();
}

/* 3GPP TS 27.007 section 6.11. */
static AtResult coroutine_fn gsm_handle_crc(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CRC: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CRC: %d\r\n", channel->is_cring);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->is_cring = mode;
            return at_ok();
    }
}

void gsm_modem_voice_init(GsmModem *s) {
    timer_init_ns(&s->ring_timer, QEMU_CLOCK_VIRTUAL, gsm_modem_handle_ring_timer, s);
}

void gsm_modem_voice_finalize(GsmModem *s) {
    timer_deinit(&s->ring_timer);
}

/* Comes before the stack stops and ends the call, of which nobody is told then. */
void gsm_modem_voice_reset(GsmModem *s) {
    timer_del(&s->ring_timer);
    s->call_channel = NULL;
}

const GsmModemCommand gsm_modem_voice_commands[] = {
    { "A", gsm_handle_answer, true },
    { "D", gsm_handle_dial, true },
    { "H", gsm_handle_hook, true },
    { "+CHUP", gsm_handle_chup, true },
    { "+CHLD", gsm_handle_chld },
    { "+VTS", gsm_handle_vts },
    { "+VTD", gsm_handle_vtd },
    { "+CMUT", gsm_handle_cmut },
    { "+CLCC", gsm_handle_clcc },
    { "+CEER", gsm_handle_ceer, true },
    { "+CPAS", gsm_handle_cpas, true },
    { "+CRC", gsm_handle_crc, true },
};

const size_t gsm_modem_voice_commands_count = ARRAY_SIZE(gsm_modem_voice_commands);
