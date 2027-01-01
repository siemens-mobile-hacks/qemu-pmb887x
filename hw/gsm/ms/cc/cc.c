/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

#define CC_MO_TRANSACTION 0

/* 24.008 11.3: the timers of the mobile. */
#define T303_NS (30 * NANOSECONDS_PER_SECOND)
#define T305_NS (30 * NANOSECONDS_PER_SECOND)
#define T308_NS (30 * NANOSECONDS_PER_SECOND)
#define T310_NS (30 * NANOSECONDS_PER_SECOND)
#define T313_NS (30 * NANOSECONDS_PER_SECOND)
#define T336_NS (10 * NANOSECONDS_PER_SECOND)
#define T337_NS (10 * NANOSECONDS_PER_SECOND)

#define CC_MESSAGE_MAX 64

static void gsm_ms_cc_set_timer(GSMMs *ms, int64_t delay_ns) {
    timer_mod(ms->cc.timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
}

static void gsm_ms_cc_send_to(GSMMs *ms, uint8_t header, GSMCcMessage type, const uint8_t *ies, size_t length) {
    uint8_t message[CC_MESSAGE_MAX];

    message[0] = header;
    message[1] = type;
    if (length)
        memcpy(&message[GSM48_L3_HEADER_BYTES], ies, length);
    DEBUG_LOG(&ms->dbg, "CC: message %02x sent\n", type);
    gsm_ms_rr_send(ms, message, GSM48_L3_HEADER_BYTES + length);
}

static uint8_t gsm_ms_cc_get_header(const GSMMsCc *cc) {
    return (cc->call.is_incoming ? GSM48_TI_FLAG : 0) | (cc->transaction << GSM48_TI_SHIFT) | GSM48_PD_CC;
}

static void gsm_ms_cc_send(GSMMs *ms, GSMCcMessage type, const uint8_t *ies, size_t length) {
    gsm_ms_cc_send_to(ms, gsm_ms_cc_get_header(&ms->cc), type, ies, length);
}

static void gsm_ms_cc_send_disconnect(GSMMs *ms, uint8_t cause) {
    uint8_t ie[GSM_CC_CAUSE_BYTES];

    gsm_cc_encode_cause(ie, GSM_CC_LOCATION_USER, cause);
    gsm_ms_cc_send(ms, GSM_CC_DISCONNECT, ie, sizeof(ie));
}

static void gsm_ms_cc_send_release_to(GSMMs *ms, uint8_t header, GSMCcMessage type, uint8_t cause) {
    uint8_t ie[1 + GSM_CC_CAUSE_BYTES] = { GSM_CC_IEI_CAUSE };

    gsm_cc_encode_cause(&ie[1], GSM_CC_LOCATION_USER, cause);
    gsm_ms_cc_send_to(ms, header, type, ie, sizeof(ie));
}

static void gsm_ms_cc_send_release(GSMMs *ms, GSMCcMessage type, uint8_t cause) {
    gsm_ms_cc_send_release_to(ms, gsm_ms_cc_get_header(&ms->cc), type, cause);
}

/* 24.008 9.3.27: Cause and Call State, both mandatory. */
static void gsm_ms_cc_send_status(GSMMs *ms, uint8_t cause) {
    uint8_t ie[GSM_CC_CAUSE_BYTES + 1];

    gsm_cc_encode_cause(ie, GSM_CC_LOCATION_USER, cause);
    ie[GSM_CC_CAUSE_BYTES] = GSM_CC_CALL_STATE_CODING_GSM | ms->cc.state;
    gsm_ms_cc_send(ms, GSM_CC_STATUS, ie, sizeof(ie));
}

static void gsm_ms_cc_reset(GSMMsCc *cc) {
    timer_del(cc->timer);
    timer_del(cc->dtmf_timer);
    *cc = (GSMMsCc) { .timer = cc->timer, .dtmf_timer = cc->dtmf_timer };
}

static void gsm_ms_cc_abort_dtmf(GSMMsCc *cc) {
    timer_del(cc->dtmf_timer);
    cc->dtmf_state = GSM_MS_DTMF_IDLE;
    cc->dtmf_count = 0;
}

static void gsm_ms_cc_set_call_state(GSMMs *ms, GSMMsCallState state) {
    ms->cc.call.state = state;
    ms->ops->call(ms->opaque, &ms->cc.call);
}

/* The transaction is over: MM lets the connection go and the owner learns the cause. */
static void gsm_ms_cc_end(GSMMs *ms) {
    GSMMsCall call = ms->cc.call;

    call.state = GSM_MS_CALL_NONE;
    call.cause = ms->cc.cause;
    DEBUG_LOG(&ms->dbg, "CC: call ended, cause %u\n", call.cause);
    gsm_ms_cc_reset(&ms->cc);
    gsm_ms_mm_release_connection(ms, GSM_MS_CM_CC);
    ms->ops->call(ms->opaque, &call);
}

/* 24.008 5.4.3: the mobile ends the call and waits for the network to release it. */
static void gsm_ms_cc_disconnect(GSMMs *ms, uint8_t cause) {
    GSMMsCc *cc = &ms->cc;

    cc->cause = cause;
    gsm_ms_cc_abort_dtmf(cc);
    gsm_ms_cc_send_disconnect(ms, cause);
    cc->state = GSM_MS_CC_DISCONNECT_REQUEST;
    gsm_ms_cc_set_timer(ms, T305_NS);
}

static void gsm_ms_cc_release(GSMMs *ms) {
    GSMMsCc *cc = &ms->cc;

    gsm_ms_cc_abort_dtmf(cc);
    gsm_ms_cc_send_release(ms, GSM_CC_RELEASE, cc->cause);
    cc->state = GSM_MS_CC_RELEASE_REQUEST;
    gsm_ms_cc_set_timer(ms, T308_NS);
}

/* 24.008 5.2.1.1: T303 covers the wait for the MM connection and then for the answer to SETUP. */
bool gsm_ms_call_dial(GSMMs *ms, const GSMCallNumber *number, GSMMsClir clir) {
    GSMMsCc *cc = &ms->cc;

    if (!ms->is_started || cc->state != GSM_MS_CC_NULL || !number->digits[0] ||
        strspn(number->digits, GSM_CC_BCD_DIGITS) != strlen(number->digits)) {
        return false;
    }
    cc->call = (GSMMsCall) { .number = *number };
    cc->transaction = CC_MO_TRANSACTION;
    cc->clir = clir;
    cc->state = GSM_MS_CC_MM_CONNECTION_PENDING;
    gsm_ms_cc_set_timer(ms, T303_NS);
    gsm_ms_cc_set_call_state(ms, GSM_MS_CALL_DIALING);
    gsm_ms_mm_request_connection(ms, GSM_MS_CM_CC);
    return true;
}

/* 24.008 5.2.1.1: SETUP goes out on the MM connection, which is aborted when the user gave up waiting for it. */
void gsm_ms_cc_handle_connection(GSMMs *ms, bool is_accepted) {
    GSMMsCc *cc = &ms->cc;
    uint8_t ies[CC_MESSAGE_MAX];

    if (cc->state != GSM_MS_CC_MM_CONNECTION_PENDING) {
        if (cc->state == GSM_MS_CC_NULL && is_accepted)
            gsm_ms_mm_abort_connection(ms, GSM_MS_CM_CC);
        return;
    }
    if (!is_accepted) {
        cc->cause = GSM_CC_CAUSE_TEMPORARY_FAILURE;
        gsm_ms_cc_end(ms);
        return;
    }
    size_t length = gsm_cc_put_bearer(ies);
    length += gsm_cc_put_number(&ies[length], GSM_CC_IEI_CALLED_NUMBER, &cc->call.number);
    if (cc->clir != GSM_MS_CLIR_SUBSCRIPTION)
        ies[length++] = cc->clir == GSM_MS_CLIR_INVOCATION ? GSM_CC_IEI_CLIR_INVOCATION : GSM_CC_IEI_CLIR_SUPPRESSION;
    gsm_ms_cc_send(ms, GSM_CC_SETUP, ies, length);
    cc->state = GSM_MS_CC_INITIATED;
}

/* 24.008 5.2.2.3.2: the user is alerted when the speech channel is there, or at once when SETUP asked for that. */
void gsm_ms_cc_handle_speech_channel(GSMMs *ms) {
    GSMMsCc *cc = &ms->cc;

    if (cc->state != GSM_MS_CC_CONFIRMED)
        return;
    gsm_ms_cc_send(ms, GSM_CC_ALERTING, NULL, 0);
    cc->state = GSM_MS_CC_RECEIVED;
    gsm_ms_cc_set_call_state(ms, GSM_MS_CALL_INCOMING);
}

/* 24.008 5.2.2: a call of the network is confirmed when it is a speech call, and refused beside another call. */
static void gsm_ms_cc_handle_setup(GSMMs *ms, uint8_t transaction, const uint8_t *ies, size_t length) {
    GSMMsCc *cc = &ms->cc;
    size_t value_length;

    if (cc->state != GSM_MS_CC_NULL) {
        if (cc->call.is_incoming && transaction == cc->transaction)
            return;
        DEBUG_LOG(&ms->dbg, "CC: second call refused\n");
        gsm_ms_cc_send_release_to(ms, GSM48_TI_FLAG | (transaction << GSM48_TI_SHIFT) | GSM48_PD_CC,
            GSM_CC_RELEASE_COMPLETE, GSM_CC_CAUSE_USER_BUSY);
        return;
    }
    cc->transaction = transaction;
    cc->call = (GSMMsCall) { .is_incoming = true };
    const uint8_t *bearer = gsm_cc_find(ies, length, GSM_CC_IEI_BEARER_CAPABILITY, &value_length);
    if (bearer && value_length && (bearer[0] & GSM_CC_BEARER_TRANSFER_MASK) != GSM_CC_BEARER_TRANSFER_SPEECH) {
        DEBUG_LOG(&ms->dbg, "CC: data call refused\n");
        gsm_ms_cc_send_release(ms, GSM_CC_RELEASE_COMPLETE, GSM_CC_CAUSE_INCOMPATIBLE_DESTINATION);
        gsm_ms_cc_reset(cc);
        return;
    }
    const uint8_t *number = gsm_cc_find(ies, length, GSM_CC_IEI_CALLING_NUMBER, &value_length);
    if (number)
        gsm_cc_read_number(number, value_length, &cc->call.number);

    uint8_t answer[GSM_CC_BEARER_IE_BYTES];
    gsm_ms_mm_accept_connection(ms, GSM_MS_CM_CC);
    gsm_ms_cc_send(ms, GSM_CC_CALL_CONFIRMED, answer, gsm_cc_put_bearer(answer));
    cc->state = GSM_MS_CC_CONFIRMED;
    if (ms->rr.is_speech || gsm_cc_find(ies, length, GSM_CC_IEI_SIGNAL, &value_length))
        gsm_ms_cc_handle_speech_channel(ms);
}

bool gsm_ms_call_answer(GSMMs *ms) {
    if (ms->cc.state != GSM_MS_CC_RECEIVED)
        return false;
    gsm_ms_cc_send(ms, GSM_CC_CONNECT, NULL, 0);
    ms->cc.state = GSM_MS_CC_CONNECT_REQUEST;
    gsm_ms_cc_set_timer(ms, T313_NS);
    return true;
}

bool gsm_ms_call_hang_up(GSMMs *ms, GSMCcCause cause) {
    GSMMsCc *cc = &ms->cc;

    switch (cc->state) {
        case GSM_MS_CC_NULL:
            return false;
        case GSM_MS_CC_MM_CONNECTION_PENDING:
            cc->cause = cause;
            gsm_ms_cc_end(ms);
            break;
        case GSM_MS_CC_DISCONNECT_REQUEST:
        case GSM_MS_CC_RELEASE_REQUEST:
            break;
        default:
            gsm_ms_cc_disconnect(ms, cause);
            break;
    }
    return true;
}

static void gsm_ms_cc_set_dtmf_state(GSMMs *ms, GSMMsDtmfState state, int64_t delay_ns) {
    ms->cc.dtmf_state = state;
    timer_mod(ms->cc.dtmf_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
}

static void gsm_ms_cc_start_dtmf(GSMMs *ms) {
    uint8_t ie[] = { GSM_CC_IEI_KEYPAD_FACILITY, ms->cc.dtmf_tones[0].digit };

    gsm_ms_cc_send(ms, GSM_CC_START_DTMF, ie, sizeof(ie));
    gsm_ms_cc_set_dtmf_state(ms, GSM_MS_DTMF_STARTING, T336_NS);
}

static void gsm_ms_cc_stop_dtmf(GSMMs *ms) {
    gsm_ms_cc_send(ms, GSM_CC_STOP_DTMF, NULL, 0);
    gsm_ms_cc_set_dtmf_state(ms, GSM_MS_DTMF_STOPPING, T337_NS);
}

/* The first tone is over, played, refused or given up; the next one follows. */
static void gsm_ms_cc_finish_dtmf(GSMMs *ms) {
    GSMMsCc *cc = &ms->cc;

    timer_del(cc->dtmf_timer);
    cc->dtmf_state = GSM_MS_DTMF_IDLE;
    cc->dtmf_count--;
    memmove(cc->dtmf_tones, &cc->dtmf_tones[1], cc->dtmf_count * sizeof(cc->dtmf_tones[0]));
    if (cc->dtmf_count)
        gsm_ms_cc_start_dtmf(ms);
}

/* 24.008 5.5.7.2 to 5.5.7.4; an answer that comes after its timer ran out is ignored. */
static void gsm_ms_cc_handle_dtmf_answer(GSMMs *ms, GSMCcMessage type) {
    GSMMsCc *cc = &ms->cc;
    GSMMsDtmfState expected = type == GSM_CC_STOP_DTMF_ACKNOWLEDGE ? GSM_MS_DTMF_STOPPING : GSM_MS_DTMF_STARTING;

    if (cc->dtmf_state != expected)
        return;
    if (type != GSM_CC_START_DTMF_ACKNOWLEDGE) {
        gsm_ms_cc_finish_dtmf(ms);
        return;
    }
    if (cc->dtmf_tones[0].is_held) {
        timer_del(cc->dtmf_timer);
        cc->dtmf_state = GSM_MS_DTMF_SOUNDING;
    } else {
        gsm_ms_cc_set_dtmf_state(ms, GSM_MS_DTMF_SOUNDING, (int64_t) cc->dtmf_tones[0].duration_ms * SCALE_MS);
    }
}

static void gsm_ms_cc_handle_dtmf_timer(void *opaque) {
    GSMMs *ms = opaque;

    if (ms->cc.dtmf_state == GSM_MS_DTMF_SOUNDING) {
        gsm_ms_cc_stop_dtmf(ms);
    } else {
        DEBUG_LOG(&ms->dbg, "CC: no answer to a DTMF message\n");
        gsm_ms_cc_finish_dtmf(ms);
    }
}

static void gsm_ms_cc_add_dtmf_tone(GSMMs *ms, const GSMMsDtmfTone *tone) {
    GSMMsCc *cc = &ms->cc;

    cc->dtmf_tones[cc->dtmf_count++] = *tone;
    if (cc->dtmf_state == GSM_MS_DTMF_IDLE)
        gsm_ms_cc_start_dtmf(ms);
}

bool gsm_ms_call_send_dtmf(GSMMs *ms, const char *digits, uint32_t duration_ms) {
    if (ms->cc.state != GSM_MS_CC_ACTIVE || strlen(digits) > GSM_MS_DTMF_TONES_MAX - ms->cc.dtmf_count)
        return false;
    for (const char *digit = digits; *digit; digit++)
        gsm_ms_cc_add_dtmf_tone(ms, &(GSMMsDtmfTone) { .digit = *digit, .duration_ms = duration_ms });
    return true;
}

bool gsm_ms_call_hold_dtmf(GSMMs *ms, char digit) {
    if (ms->cc.state != GSM_MS_CC_ACTIVE || ms->cc.dtmf_count == GSM_MS_DTMF_TONES_MAX)
        return false;
    gsm_ms_cc_add_dtmf_tone(ms, &(GSMMsDtmfTone) { .digit = digit, .is_held = true });
    return true;
}

/* 24.008 5.5.7.3: STOP DTMF follows START DTMF ACKNOWLEDGE only, so a tone that has not started yet ends then. */
void gsm_ms_call_release_dtmf(GSMMs *ms) {
    GSMMsCc *cc = &ms->cc;
    bool is_held_tone_sounding = cc->dtmf_state == GSM_MS_DTMF_SOUNDING && cc->dtmf_tones[0].is_held;

    for (size_t i = 0; i < cc->dtmf_count; i++)
        cc->dtmf_tones[i].is_held = false;
    if (is_held_tone_sounding)
        gsm_ms_cc_stop_dtmf(ms);
}

const GSMMsCall *gsm_ms_get_call(GSMMs *ms) {
    return &ms->cc.call;
}

static void gsm_ms_cc_activate(GSMMs *ms) {
    timer_del(ms->cc.timer);
    ms->cc.state = GSM_MS_CC_ACTIVE;
    gsm_ms_cc_set_call_state(ms, GSM_MS_CALL_ACTIVE);
}

/* 24.008 5.2.1.6: the called user has answered. */
static void gsm_ms_cc_handle_connect(GSMMs *ms, const uint8_t *ies, size_t length) {
    GSMMsCc *cc = &ms->cc;
    size_t value_length;

    gsm_ms_cc_send(ms, GSM_CC_CONNECT_ACKNOWLEDGE, NULL, 0);
    const uint8_t *number = gsm_cc_find(ies, length, GSM_CC_IEI_CONNECTED_NUMBER, &value_length);
    if (number)
        gsm_cc_read_number(number, value_length, &cc->call.connected_number);
    gsm_ms_cc_activate(ms);
}

/* The call ends with the cause of the side that cleared it first. */
static void gsm_ms_cc_set_cause(GSMMsCc *cc, uint8_t cause) {
    if (cc->state != GSM_MS_CC_DISCONNECT_REQUEST && cc->state != GSM_MS_CC_RELEASE_REQUEST)
        cc->cause = cause;
}

/* 24.008 9.3.7: the Cause of DISCONNECT is a mandatory element without an IEI. */
static void gsm_ms_cc_handle_disconnect(GSMMs *ms, const uint8_t *ies, size_t length) {
    size_t cause_length = length && ies[0] < length ? ies[0] : 0;

    gsm_ms_cc_set_cause(&ms->cc, gsm_cc_decode_cause(&ies[1], cause_length));
    gsm_ms_cc_release(ms);
}

static void gsm_ms_cc_handle_release(GSMMs *ms, GSMCcMessage type, const uint8_t *ies, size_t length) {
    size_t cause_length = 0;
    const uint8_t *cause = gsm_cc_find(ies, length, GSM_CC_IEI_CAUSE, &cause_length);

    gsm_ms_cc_set_cause(&ms->cc, gsm_cc_decode_cause(cause, cause_length));
    if (type == GSM_CC_RELEASE && ms->cc.state != GSM_MS_CC_RELEASE_REQUEST)
        gsm_ms_cc_send(ms, GSM_CC_RELEASE_COMPLETE, NULL, 0);
    gsm_ms_cc_end(ms);
}

/* 24.008 5.5.3.2.1: a network without the call has an incompatible state, which clears the call. */
static void gsm_ms_cc_handle_status(GSMMs *ms, const uint8_t *ies, size_t length) {
    size_t cause_length = length ? ies[0] : 0;

    if (length < 2 + cause_length || (ies[1 + cause_length] & GSM_CC_CALL_STATE_MASK) != GSM_MS_CC_NULL)
        return;
    gsm_ms_cc_set_cause(&ms->cc, GSM_CC_CAUSE_TEMPORARY_FAILURE);
    gsm_ms_cc_send_release(ms, GSM_CC_RELEASE_COMPLETE, GSM_CC_CAUSE_NOT_COMPATIBLE_WITH_STATE);
    gsm_ms_cc_end(ms);
}

/* 24.008 5.2.1.3 and 5.5.6: no T310 after a PROGRESS, which stopped T303, or with a progress of interworking. */
static void gsm_ms_cc_handle_proceeding(GSMMs *ms, const uint8_t *ies, size_t length) {
    GSMMsCc *cc = &ms->cc;
    size_t value_length = 0;
    const uint8_t *progress = gsm_cc_find(ies, length, GSM_CC_IEI_PROGRESS_INDICATOR, &value_length);
    GSMCcProgress description = value_length > 1 ? progress[1] & GSM_CC_VALUE_MASK : 0;
    bool is_supervised = timer_pending(cc->timer) && description != GSM_CC_PROGRESS_NOT_END_TO_END &&
        description != GSM_CC_PROGRESS_DESTINATION_NON_PLMN && description != GSM_CC_PROGRESS_QUEUEING;

    cc->state = GSM_MS_CC_PROCEEDING;
    if (is_supervised) {
        gsm_ms_cc_set_timer(ms, T310_NS);
    } else {
        timer_del(cc->timer);
    }
}

static void gsm_ms_cc_handle_alerting(GSMMs *ms) {
    timer_del(ms->cc.timer);
    ms->cc.state = GSM_MS_CC_DELIVERED;
    gsm_ms_cc_set_call_state(ms, GSM_MS_CALL_ALERTING);
}

/* Whether the mobile expects a message of @type from the network in its call state; unknown types pass. */
static bool gsm_ms_cc_is_compatible(const GSMMsCc *cc, GSMCcMessage type) {
    switch (type) {
        case GSM_CC_CALL_PROCEEDING:
            return cc->state == GSM_MS_CC_INITIATED;
        case GSM_CC_ALERTING:
            return cc->state == GSM_MS_CC_INITIATED || cc->state == GSM_MS_CC_PROCEEDING;
        case GSM_CC_CONNECT:
            return cc->state == GSM_MS_CC_INITIATED || cc->state == GSM_MS_CC_PROCEEDING ||
                cc->state == GSM_MS_CC_DELIVERED;
        case GSM_CC_CONNECT_ACKNOWLEDGE:
            return cc->state == GSM_MS_CC_CONNECT_REQUEST;
        case GSM_CC_DISCONNECT:
            return cc->state != GSM_MS_CC_RELEASE_REQUEST;
        default:
            return true;
    }
}

/* 24.008 8.4: STATUS answers a message that the mobile does not know or that its call state does not allow. */
static void gsm_ms_cc_handle_message(GSMMs *ms, GSMCcMessage type, const uint8_t *ies, size_t length) {
    if (!gsm_ms_cc_is_compatible(&ms->cc, type)) {
        gsm_ms_cc_send_status(ms, GSM_CC_CAUSE_TYPE_NOT_COMPATIBLE_WITH_STATE);
        return;
    }
    switch (type) {
        case GSM_CC_CALL_PROCEEDING:
            gsm_ms_cc_handle_proceeding(ms, ies, length);
            break;
        case GSM_CC_PROGRESS:
            timer_del(ms->cc.timer);
            break;
        case GSM_CC_ALERTING:
            gsm_ms_cc_handle_alerting(ms);
            break;
        case GSM_CC_CONNECT:
            gsm_ms_cc_handle_connect(ms, ies, length);
            break;
        case GSM_CC_CONNECT_ACKNOWLEDGE:
            gsm_ms_cc_activate(ms);
            break;
        case GSM_CC_DISCONNECT:
            gsm_ms_cc_handle_disconnect(ms, ies, length);
            break;
        case GSM_CC_RELEASE:
        case GSM_CC_RELEASE_COMPLETE:
            gsm_ms_cc_handle_release(ms, type, ies, length);
            break;
        case GSM_CC_STATUS_ENQUIRY:
            gsm_ms_cc_send_status(ms, GSM_CC_CAUSE_STATUS_RESPONSE);
            break;
        case GSM_CC_STATUS:
            gsm_ms_cc_handle_status(ms, ies, length);
            break;
        case GSM_CC_START_DTMF_ACKNOWLEDGE:
        case GSM_CC_START_DTMF_REJECT:
        case GSM_CC_STOP_DTMF_ACKNOWLEDGE:
            gsm_ms_cc_handle_dtmf_answer(ms, type);
            break;
        case GSM_CC_FACILITY:
        case GSM_CC_NOTIFY:
            break;
        default:
            gsm_ms_cc_send_status(ms, GSM_CC_CAUSE_MESSAGE_NOT_IMPLEMENTED);
            break;
    }
}

/*
 * 24.008 8.3.1: a message of a transaction the mobile does not have gets RELEASE COMPLETE with cause 81; SETUP with the
 * identifier of a call of the mobile, and extended identifiers, which the mobile never needs, are ignored.
 */
void gsm_ms_cc_handle_data(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsCc *cc = &ms->cc;
    uint8_t transaction = (message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK;
    bool is_mobile_allocated = message[0] & GSM48_TI_FLAG;
    GSMCcMessage type = message[1] & GSM48_MT_MASK;
    const uint8_t *ies = &message[GSM48_L3_HEADER_BYTES];
    size_t ies_length = length - GSM48_L3_HEADER_BYTES;
    bool is_current = cc->state != GSM_MS_CC_NULL && cc->state != GSM_MS_CC_MM_CONNECTION_PENDING &&
        transaction == cc->transaction && is_mobile_allocated == !cc->call.is_incoming;

    DEBUG_LOG(&ms->dbg, "CC: message %02x received, TI %02x\n", type, message[0] >> GSM48_TI_SHIFT);
    if (transaction == GSM48_TI_RESERVED)
        return;
    if (type == GSM_CC_SETUP) {
        if (!is_mobile_allocated)
            gsm_ms_cc_handle_setup(ms, transaction, ies, ies_length);
    } else if (is_current) {
        gsm_ms_cc_handle_message(ms, type, ies, ies_length);
    } else if (type != GSM_CC_RELEASE_COMPLETE) {
        gsm_ms_cc_send_release_to(ms, message[0] ^ GSM48_TI_FLAG, GSM_CC_RELEASE_COMPLETE,
            GSM_CC_CAUSE_INVALID_TRANSACTION);
    }
}

/* 24.008 5.2.1.1, 5.2.1.3, 5.2.2.6, 5.4.3.5 and 5.4.4.1.3. */
static void gsm_ms_cc_handle_timer(void *opaque) {
    GSMMs *ms = opaque;
    GSMMsCc *cc = &ms->cc;

    DEBUG_LOG(&ms->dbg, "CC: timer expired in state U%u\n", cc->state);
    switch (cc->state) {
        case GSM_MS_CC_MM_CONNECTION_PENDING:
            cc->cause = GSM_CC_CAUSE_TIMER_RECOVERY;
            gsm_ms_cc_end(ms);
            break;
        case GSM_MS_CC_INITIATED:
        case GSM_MS_CC_PROCEEDING:
        case GSM_MS_CC_CONNECT_REQUEST:
            gsm_ms_cc_disconnect(ms, GSM_CC_CAUSE_TIMER_RECOVERY);
            break;
        case GSM_MS_CC_DISCONNECT_REQUEST:
            gsm_ms_cc_release(ms);
            break;
        case GSM_MS_CC_RELEASE_REQUEST:
            if (cc->is_release_repeated) {
                gsm_ms_cc_end(ms);
            } else {
                cc->is_release_repeated = true;
                gsm_ms_cc_release(ms);
            }
            break;
        default:
            break;
    }
}

/* The RR connection is gone and the call with it. */
void gsm_ms_cc_handle_released(GSMMs *ms) {
    GSMMsCc *cc = &ms->cc;

    if (cc->state == GSM_MS_CC_NULL || cc->state == GSM_MS_CC_MM_CONNECTION_PENDING)
        return;
    gsm_ms_cc_set_cause(cc, GSM_CC_CAUSE_TEMPORARY_FAILURE);
    gsm_ms_cc_end(ms);
}

void gsm_ms_cc_init(GSMMs *ms) {
    ms->cc.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_cc_handle_timer, ms);
    ms->cc.dtmf_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_cc_handle_dtmf_timer, ms);
}

void gsm_ms_cc_finalize(GSMMs *ms) {
    timer_free(ms->cc.timer);
    timer_free(ms->cc.dtmf_timer);
}

void gsm_ms_cc_stop(GSMMs *ms) {
    if (ms->cc.state == GSM_MS_CC_NULL)
        return;
    ms->cc.cause = GSM_CC_CAUSE_TEMPORARY_FAILURE;
    gsm_ms_cc_end(ms);
}
