/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "hw/gsm/bts/bts.h"

/* 24.008 table 11.4 gives T301 and T305 and leaves the others to the network. */
#define T301_NS (180 * NANOSECONDS_PER_SECOND)
#define T303_NS (30 * NANOSECONDS_PER_SECOND)
#define T305_NS (30 * NANOSECONDS_PER_SECOND)
#define T308_NS (10 * NANOSECONDS_PER_SECOND)
#define T310_NS (30 * NANOSECONDS_PER_SECOND)
#define T313_NS (30 * NANOSECONDS_PER_SECOND)
/* The other cell sends its SETUP right after the session opens. */
#define PEER_SETUP_TIMEOUT_NS (5 * NANOSECONDS_PER_SECOND)

#define CC_NETWORK_TRANSACTION 0
#define CC_MESSAGE_MAX 64
/* 24.008 9.3.2: Keypad Facility with the key in IA5. */
#define KEYPAD_FACILITY_BYTES 2

#define ECHO_NUMBER "600"
/* 22.082 1.3: a network allows one to five forwardings of a call. */
#define FORWARDINGS_MAX 5

typedef enum PeerCallMessage PeerCallMessage;
typedef struct PeerCallSetup PeerCallSetup;
typedef struct PeerCallForward PeerCallForward;

/*
 * The messages of a call between cells: SETUP carries PeerCallSetup, FORWARD, which ends the session, PeerCallForward,
 * RELEASE a cause of 24.008 and SPEECH a full rate frame, or nothing for a lost one. BARRED is the release of a call
 * that the called subscriber has barred.
 */
enum PeerCallMessage {
    PEER_CALL_SETUP = 1,
    PEER_CALL_ALERTING,
    PEER_CALL_CONNECT,
    PEER_CALL_RELEASE,
    PEER_CALL_SPEECH,
    PEER_CALL_FORWARD,
    PEER_CALL_BARRED,
};

/* PeerCallSetup: the texts end with a zero; @redirecting is empty and @forwarding_code zero for a direct call. */
struct PeerCallSetup {
    uint8_t is_withheld;
    uint8_t forwarding_code;
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    char redirecting[GSM_PEER_NUMBER_DIGITS_MAX + 1];
};

struct PeerCallForward {
    uint8_t code;
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];
};

static void gsm_bts_cc_handle_peer_message(void *opaque, uint8_t type, const uint8_t *data, size_t length);
static void gsm_bts_cc_handle_peer_closed(void *opaque);

static const GSMPeerSessionOps gsm_bts_cc_peer_ops = {
    .received = gsm_bts_cc_handle_peer_message,
    .closed = gsm_bts_cc_handle_peer_closed,
};

static void gsm_bts_cc_set_state(GSMBtsCall *call, GSMBtsCallState state, int64_t timeout_ns) {
    call->state = state;
    timer_mod(call->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + timeout_ns);
}

static void gsm_bts_cc_stop_timer(GSMBtsCall *call, GSMBtsCallState state) {
    call->state = state;
    timer_del(call->timer);
}

static void gsm_bts_cc_send_to(
    GSMBtsConnection *connection,
    uint8_t transaction_octet,
    GSMCcMessage type,
    const uint8_t *ies,
    size_t length
) {
    uint8_t message[CC_MESSAGE_MAX] = { transaction_octet | GSM48_PD_CC, type };

    if (length > 0)
        memcpy(&message[GSM48_L3_HEADER_BYTES], ies, length);
    gsm_bts_rr_send(connection, message, GSM48_L3_HEADER_BYTES + length);
}

/* The side that allocated the transaction sends flag 0 (24.007 11.2.3.1.3). */
static void gsm_bts_cc_send(GSMBtsCall *call, GSMCcMessage type, const uint8_t *ies, size_t length) {
    uint8_t flag = call->is_mobile_originated ? GSM48_TI_FLAG : 0;

    gsm_bts_cc_send_to(call->connection, flag | (call->transaction << GSM48_TI_SHIFT), type, ies, length);
}

static void gsm_bts_cc_send_release(
    GSMBtsConnection *connection,
    uint8_t transaction_octet,
    GSMCcMessage type,
    uint8_t cause
) {
    uint8_t ie[1 + GSM_CC_CAUSE_BYTES] = { GSM_CC_IEI_CAUSE };

    gsm_cc_encode_cause(&ie[1], GSM_CC_LOCATION_LOCAL_NETWORK, cause);
    gsm_bts_cc_send_to(connection, transaction_octet, type, ie, sizeof(ie));
}

/* 24.008 9.3.27: Cause and Call State, both mandatory. */
static void gsm_bts_cc_send_status(GSMBtsCall *call, uint8_t cause) {
    uint8_t ie[GSM_CC_CAUSE_BYTES + 1];

    gsm_cc_encode_cause(ie, GSM_CC_LOCATION_LOCAL_NETWORK, cause);
    ie[GSM_CC_CAUSE_BYTES] = GSM_CC_CALL_STATE_CODING_GSM | call->state;
    gsm_bts_cc_send(call, GSM_CC_STATUS, ie, sizeof(ie));
}

static void gsm_bts_cc_release_peer(GSMBtsCall *call, uint8_t cause) {
    if (!call->session)
        return;
    gsm_peer_send(call->session, PEER_CALL_RELEASE, &cause, sizeof(cause));
    gsm_peer_close(call->session);
    call->session = NULL;
}

/* Sends the caller of @session to the number of a forwarding that is active for @condition. */
static bool gsm_bts_cc_forward(const GSMBts *bts, GSMPeerSession *session, GSMBtsForwardingCondition condition) {
    const GSMCallNumber *number = gsm_bts_services_find_forwarding(bts, condition);
    PeerCallForward forward = { .code = gsm_bts_services_get_forwarding_code(condition) };

    if (!number)
        return false;
    pstrcpy(forward.number, sizeof(forward.number), number->digits);
    gsm_peer_send(session, PEER_CALL_FORWARD, (const uint8_t *) &forward, sizeof(forward));
    gsm_peer_close(session);
    return true;
}

/* 23.082: a call that the mobile has not answered goes on under @condition; any other one ends with @cause. */
static void gsm_bts_cc_redirect_peer(GSMBtsCall *call, GSMBtsForwardingCondition condition, uint8_t cause) {
    bool is_offered = call->state == GSM_BTS_CALL_OFFERED || call->state == GSM_BTS_CALL_PAGING ||
        call->state == GSM_BTS_CALL_PRESENT || call->state == GSM_BTS_CALL_CONFIRMED ||
        call->state == GSM_BTS_CALL_RECEIVED;

    if (!call->session)
        return;
    if (is_offered && gsm_bts_cc_forward(container_of(call, GSMBts, call), call->session, condition)) {
        call->session = NULL;
    } else {
        gsm_bts_cc_release_peer(call, cause);
    }
}

/*
 * 24.082 2.1.1: a mobile that answers the offered call with cause 17 before CONNECT is busy. 23.018: so is one that the
 * cell still pages while it starts a call.
 */
static void gsm_bts_cc_leave_peer(GSMBtsCall *call, uint8_t cause) {
    if (cause == GSM_CC_CAUSE_USER_BUSY) {
        gsm_bts_cc_redirect_peer(call, GSM_BTS_FORWARD_BUSY, cause);
    } else {
        gsm_bts_cc_release_peer(call, cause);
    }
}

static void gsm_bts_cc_clear(GSMBtsCall *call) {
    gsm_bts_cc_stop_timer(call, GSM_BTS_CALL_NULL);
    call->connection = NULL;
    call->tone.is_on = false;
    call->redirecting = (GSMCallNumber) { 0 };
    call->forwarding_code = 0;
    call->forwarding_count = 0;
    call->is_withheld = false;
    call->is_reached = false;
}

/* 24.008 5.4.4.1.2: the network ends the call; the mobile answers DISCONNECT with RELEASE. */
static void gsm_bts_cc_disconnect_with(GSMBtsCall *call, uint8_t cause, const uint8_t *facility, size_t length) {
    uint8_t ies[CC_MESSAGE_MAX];

    switch (call->state) {
        case GSM_BTS_CALL_NULL:
        case GSM_BTS_CALL_DISCONNECT_INDICATION:
        case GSM_BTS_CALL_RELEASE_REQUEST:
            break;
        case GSM_BTS_CALL_OFFERED:
        case GSM_BTS_CALL_PAGING:
            gsm_bts_cc_clear(call);
            break;
        default:
            gsm_cc_encode_cause(ies, GSM_CC_LOCATION_LOCAL_NETWORK, cause);
            memcpy(&ies[GSM_CC_CAUSE_BYTES], facility, length);
            gsm_bts_cc_send(call, GSM_CC_DISCONNECT, ies, GSM_CC_CAUSE_BYTES + length);
            call->cause = cause;
            call->tone.is_on = false;
            gsm_bts_cc_set_state(call, GSM_BTS_CALL_DISCONNECT_INDICATION, T305_NS);
            break;
    }
}

static void gsm_bts_cc_disconnect(GSMBtsCall *call, uint8_t cause) {
    gsm_bts_cc_disconnect_with(call, cause, (const uint8_t[]) { 0 }, 0);
}

static void gsm_bts_cc_repeat_release(GSMBtsCall *call) {
    uint8_t flag = call->is_mobile_originated ? GSM48_TI_FLAG : 0;

    gsm_bts_cc_send_release(call->connection, flag | (call->transaction << GSM48_TI_SHIFT), GSM_CC_RELEASE,
        call->cause);
    gsm_bts_cc_set_state(call, GSM_BTS_CALL_RELEASE_REQUEST, T308_NS);
}

static void gsm_bts_cc_release(GSMBtsCall *call, uint8_t cause) {
    call->cause = cause;
    call->tone.is_on = false;
    call->is_release_repeated = false;
    gsm_bts_cc_repeat_release(call);
}

/* 24.081 3.1: the number of the party that answers. The reminder goes out here when there was no ALERTING. */
static void gsm_bts_cc_connect_mobile(GSMBtsCall *call) {
    uint8_t ies[GSM_BTS_NOTIFICATION_IE_BYTES + GSM_CC_NUMBER_IE_BYTES_MAX];
    size_t length = 0;

    if (call->state == GSM_BTS_CALL_PROCEEDING)
        length = gsm_bts_services_put_reminder(call->connection->bts, ies);
    length += gsm_cc_put_number(&ies[length], GSM_CC_IEI_CONNECTED_NUMBER, &call->number);
    gsm_bts_cc_send(call, GSM_CC_CONNECT, ies, length);
    gsm_bts_cc_set_state(call, GSM_BTS_CALL_CONNECT_INDICATION, T313_NS);
}

/* The call goes to its destination once the mobile has a traffic channel. */
static void gsm_bts_cc_start_outgoing(GSMBtsCall *call) {
    GSMPeer *peer = call->connection->bts->peer;
    const char *digits = call->number.digits;
    const char *own_number = gsm_peer_get_number(peer);
    PeerCallSetup setup = { .is_withheld = call->is_withheld, .forwarding_code = call->forwarding_code };

    if (strcmp(digits, ECHO_NUMBER) == 0) {
        gsm_bts_cc_connect_mobile(call);
        return;
    }
    if (strcmp(digits, own_number) == 0) {
        gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_USER_BUSY);
        return;
    }
    if (strlen(digits) > GSM_PEER_NUMBER_DIGITS_MAX) {
        gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_UNASSIGNED_NUMBER);
        return;
    }
    if (!call->is_withheld)
        pstrcpy(setup.number, sizeof(setup.number), own_number);
    pstrcpy(setup.redirecting, sizeof(setup.redirecting), call->redirecting.digits);
    call->is_reached = false;
    call->session = gsm_peer_open(peer, digits, GSM_PEER_CALL, &gsm_bts_cc_peer_ops, call);
    gsm_peer_send(call->session, PEER_CALL_SETUP, (const uint8_t *) &setup, sizeof(setup));
}

/* A number from another cell, empty when it is not one. */
static GSMCallNumber gsm_bts_cc_read_peer_number(const char text[GSM_PEER_NUMBER_DIGITS_MAX + 1]) {
    GSMCallNumber number = { .type = GSM_CC_NUMBER_UNKNOWN };
    size_t length = strnlen(text, GSM_PEER_NUMBER_DIGITS_MAX);

    memcpy(number.digits, text, length);
    if (strspn(number.digits, "0123456789") != length)
        number.digits[0] = '\0';
    return number;
}

/* 24.082 1.1.3: the cell of the caller tries the next number and tells its mobile about it. */
static void gsm_bts_cc_follow_forwarding(GSMBtsCall *call, const uint8_t *data, size_t length) {
    uint8_t facility[GSM_BTS_NOTIFICATION_IE_BYTES];
    PeerCallForward forward;

    gsm_peer_close(call->session);
    call->session = NULL;
    if (call->state != GSM_BTS_CALL_PROCEEDING && call->state != GSM_BTS_CALL_DELIVERED) {
        gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_TEMPORARY_FAILURE);
        return;
    }
    if (length != sizeof(forward) || call->forwarding_count == FORWARDINGS_MAX) {
        gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_CALL_REJECTED);
        return;
    }
    memcpy(&forward, data, sizeof(forward));
    call->forwarding_count++;
    call->forwarding_code = forward.code;
    call->redirecting = call->number;
    call->number = gsm_bts_cc_read_peer_number(forward.number);
    length = gsm_bts_services_put_forwarded(facility, forward.code, GSM_BTS_FORWARDED_CALLER);
    gsm_bts_cc_send(call, GSM_CC_FACILITY, &facility[1], length - 1);
    gsm_bts_cc_start_outgoing(call);
}

/* 24.088 1.1: the network refuses a barred call and tells why. */
static void gsm_bts_cc_refuse_barred(GSMBtsConnection *connection, uint8_t transaction_octet) {
    uint8_t ies[1 + GSM_CC_CAUSE_BYTES + GSM_BTS_NOTIFICATION_IE_BYTES] = { GSM_CC_IEI_CAUSE };
    size_t length = 1 + GSM_CC_CAUSE_BYTES;

    gsm_cc_encode_cause(&ies[1], GSM_CC_LOCATION_LOCAL_NETWORK, GSM_CC_CAUSE_CALL_REJECTED);
    length += gsm_bts_services_put_barring(&ies[length], GSM_SS_CODE_OUTGOING_BARRING);
    gsm_bts_cc_send_to(connection, transaction_octet, GSM_CC_RELEASE_COMPLETE, ies, length);
}

/* 24.008 9.3.23.2: the bearer capability and the called number are mandatory for the network. */
static bool gsm_bts_cc_decode_setup(GSMBtsCall *call, const uint8_t *ies, size_t length, uint8_t *cause) {
    size_t bearer_length, number_length, clir_length;
    const uint8_t *bearer = gsm_cc_find(ies, length, GSM_CC_IEI_BEARER_CAPABILITY, &bearer_length);
    const uint8_t *number = gsm_cc_find(ies, length, GSM_CC_IEI_CALLED_NUMBER, &number_length);

    if (!bearer || !bearer_length || !number) {
        *cause = GSM_CC_CAUSE_INVALID_MANDATORY_INFORMATION;
        return false;
    }
    if ((bearer[0] & GSM_CC_BEARER_TRANSFER_MASK) != GSM_CC_BEARER_TRANSFER_SPEECH) {
        *cause = GSM_CC_CAUSE_BEARER_NOT_IMPLEMENTED;
        return false;
    }
    gsm_cc_read_number(number, number_length, &call->number);
    call->is_withheld = gsm_cc_find(ies, length, GSM_CC_IEI_CLIR_INVOCATION, &clir_length) != NULL;
    return true;
}

/*
 * 24.008 5.2.1.1.2. A call of the mobile goes before one that is still paging it, and it replaces a call whose radio
 * connection the mobile lost and the cell has not given up yet.
 */
static void gsm_bts_cc_handle_setup(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    GSMBtsCall *call = &connection->bts->call;
    uint8_t transaction = (message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK;
    uint8_t transaction_octet = GSM48_TI_FLAG | (transaction << GSM48_TI_SHIFT);
    uint8_t cause;

    if (transaction == GSM48_TI_RESERVED) {
        gsm_bts_cc_send_release(connection, transaction_octet, GSM_CC_RELEASE_COMPLETE,
            GSM_CC_CAUSE_INVALID_TRANSACTION);
        return;
    }
    if (call->connection == connection) {
        gsm_bts_cc_send_release(connection, transaction_octet, GSM_CC_RELEASE_COMPLETE, GSM_CC_CAUSE_NO_CHANNEL);
        return;
    }
    if (call->state != GSM_BTS_CALL_NULL) {
        gsm_bts_cc_leave_peer(call, GSM_CC_CAUSE_USER_BUSY);
        gsm_bts_cc_clear(call);
    }
    if (!gsm_bts_cc_decode_setup(call, &message[GSM48_L3_HEADER_BYTES], length - GSM48_L3_HEADER_BYTES, &cause)) {
        gsm_bts_cc_send_release(connection, transaction_octet, GSM_CC_RELEASE_COMPLETE, cause);
        return;
    }
    if (gsm_bts_services_is_call_barred(connection->bts, &call->number)) {
        gsm_bts_cc_refuse_barred(connection, transaction_octet);
        return;
    }
    call->connection = connection;
    call->is_mobile_originated = true;
    call->transaction = transaction;
    gsm_bts_cc_stop_timer(call, GSM_BTS_CALL_PROCEEDING);
    gsm_bts_cc_send(call, GSM_CC_CALL_PROCEEDING, NULL, 0);
    gsm_bts_rr_assign_traffic(connection);
}

/* 24.008 5.2.2.1 and 9.3.23.1, 24.081 1.1, and 24.082 1.1.2 for a forwarded call. */
void gsm_bts_cc_start_pending(GSMBtsConnection *connection) {
    static const uint8_t bearer[] = { GSM_CC_IEI_BEARER_CAPABILITY, 1, GSM_CC_BEARER_NETWORK_SPEECH };
    GSMBtsCall *call = &connection->bts->call;
    uint8_t ies[CC_MESSAGE_MAX];
    size_t length = sizeof(bearer);

    if (call->state != GSM_BTS_CALL_PAGING)
        return;
    memcpy(ies, bearer, sizeof(bearer));
    if (call->forwarding_code)
        length += gsm_bts_services_put_forwarded(&ies[length], call->forwarding_code, GSM_BTS_FORWARDED_TO);
    length += gsm_cc_put_number(&ies[length], GSM_CC_IEI_CALLING_NUMBER, &call->number);
    if (call->forwarding_code)
        length += gsm_cc_put_number(&ies[length], GSM_CC_IEI_REDIRECTING_NUMBER, &call->redirecting);
    call->connection = connection;
    call->is_mobile_originated = false;
    call->transaction = CC_NETWORK_TRANSACTION;
    gsm_bts_cc_send(call, GSM_CC_SETUP, ies, length);
    gsm_bts_cc_set_state(call, GSM_BTS_CALL_PRESENT, T303_NS);
}

bool gsm_bts_cc_is_paging(const GSMBts *bts) {
    return bts->call.state == GSM_BTS_CALL_PAGING;
}

bool gsm_bts_cc_is_active(const GSMBtsConnection *connection) {
    return connection->bts->call.connection == connection;
}

void gsm_bts_cc_fail_paging(GSMBts *bts) {
    if (!gsm_bts_cc_is_paging(bts))
        return;
    gsm_bts_cc_redirect_peer(&bts->call, GSM_BTS_FORWARD_NOT_REACHABLE, GSM_CC_CAUSE_DESTINATION_OUT_OF_ORDER);
    gsm_bts_cc_clear(&bts->call);
}

void gsm_bts_cc_reset(GSMBtsConnection *connection) {
    GSMBtsCall *call = &connection->bts->call;

    if (call->connection != connection)
        return;
    gsm_bts_cc_release_peer(call, GSM_CC_CAUSE_TEMPORARY_FAILURE);
    gsm_bts_cc_clear(call);
}

/* 23.082 4.2.1: without a traffic channel the mobile is not reachable. */
void gsm_bts_cc_handle_assigned(GSMBtsConnection *connection, bool is_assigned) {
    GSMBtsCall *call = &connection->bts->call;

    if (call->connection != connection)
        return;
    if (!is_assigned) {
        gsm_bts_cc_redirect_peer(call, GSM_BTS_FORWARD_NOT_REACHABLE, GSM_CC_CAUSE_NO_CHANNEL);
        gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_NO_CHANNEL);
    } else if (call->state == GSM_BTS_CALL_PROCEEDING) {
        gsm_bts_cc_start_outgoing(call);
    }
}

/* 24.008 5.2.2.6. */
static void gsm_bts_cc_handle_connect(GSMBtsCall *call) {
    if (call->state != GSM_BTS_CALL_CONFIRMED && call->state != GSM_BTS_CALL_RECEIVED)
        return;
    gsm_bts_cc_send(call, GSM_CC_CONNECT_ACKNOWLEDGE, NULL, 0);
    gsm_peer_send(call->session, PEER_CALL_CONNECT, NULL, 0);
    gsm_bts_cc_stop_timer(call, GSM_BTS_CALL_ACTIVE);
}

/* 24.008 5.4.3 and 8.5.3: the cause of the mobile goes to the other side. */
static void gsm_bts_cc_handle_disconnect(GSMBtsCall *call, const uint8_t *ies, size_t length) {
    bool has_cause = length > 0 && ies[0] < length;
    uint8_t cause = has_cause ? gsm_cc_decode_cause(&ies[1], ies[0]) : GSM_CC_CAUSE_INVALID_MANDATORY_INFORMATION;

    if (call->state == GSM_BTS_CALL_RELEASE_REQUEST)
        return;
    gsm_bts_cc_leave_peer(call, cause);
    gsm_bts_cc_release(call, cause);
}

static void gsm_bts_cc_handle_end(GSMBtsCall *call, bool is_release, const uint8_t *ies, size_t length) {
    size_t cause_length;
    const uint8_t *cause = gsm_cc_find(ies, length, GSM_CC_IEI_CAUSE, &cause_length);

    if (is_release && call->state != GSM_BTS_CALL_RELEASE_REQUEST)
        gsm_bts_cc_send(call, GSM_CC_RELEASE_COMPLETE, NULL, 0);
    gsm_bts_cc_leave_peer(call, cause ? gsm_cc_decode_cause(cause, cause_length) : GSM_CC_CAUSE_NORMAL);
    gsm_bts_cc_clear(call);
}

/* 24.008 5.5.3.2.1: a mobile in the null state has no call any more. */
static void gsm_bts_cc_handle_status(GSMBtsCall *call, const uint8_t *ies, size_t length) {
    size_t cause_length = length > 0 ? ies[0] : 0;
    uint8_t flag = call->is_mobile_originated ? GSM48_TI_FLAG : 0;

    if (length < 2 + cause_length || (ies[1 + cause_length] & GSM_CC_CALL_STATE_MASK) != GSM_BTS_CALL_NULL)
        return;
    gsm_bts_cc_send_release(call->connection, flag | (call->transaction << GSM48_TI_SHIFT), GSM_CC_RELEASE_COMPLETE,
        GSM_CC_CAUSE_NOT_COMPATIBLE_WITH_STATE);
    gsm_bts_cc_release_peer(call, GSM_CC_CAUSE_TEMPORARY_FAILURE);
    gsm_bts_cc_clear(call);
}

/* 24.008 5.5.7. */
static void gsm_bts_cc_handle_start_dtmf(GSMBtsCall *call, const uint8_t *ies, size_t length) {
    uint8_t reject[GSM_CC_CAUSE_BYTES];
    bool has_key = length >= KEYPAD_FACILITY_BYTES && ies[0] == GSM_CC_IEI_KEYPAD_FACILITY;

    if (call->state == GSM_BTS_CALL_ACTIVE && has_key && gsm_bts_tone_start(&call->tone, ies[1])) {
        gsm_bts_cc_send(call, GSM_CC_START_DTMF_ACKNOWLEDGE, ies, KEYPAD_FACILITY_BYTES);
        return;
    }
    gsm_cc_encode_cause(reject, GSM_CC_LOCATION_LOCAL_NETWORK, has_key ? GSM_CC_CAUSE_NOT_COMPATIBLE_WITH_STATE :
        GSM_CC_CAUSE_INVALID_MANDATORY_INFORMATION);
    gsm_bts_cc_send(call, GSM_CC_START_DTMF_REJECT, reject, sizeof(reject));
}

/* 23.082 3.1: with CFNRy active the mobile rings for the no reply condition time only. */
static void gsm_bts_cc_handle_alerting(GSMBtsCall *call) {
    const GSMBts *bts = call->connection->bts;
    bool is_forwarded = gsm_bts_services_find_forwarding(bts, GSM_BTS_FORWARD_NO_REPLY);

    if (call->state != GSM_BTS_CALL_CONFIRMED)
        return;
    gsm_peer_send(call->session, PEER_CALL_ALERTING, NULL, 0);
    gsm_bts_cc_set_state(call, GSM_BTS_CALL_RECEIVED,
        is_forwarded ? gsm_bts_services_get_no_reply_time(bts) : T301_NS);
}

static void gsm_bts_cc_handle_call_message(GSMBtsCall *call, uint8_t type, const uint8_t *ies, size_t length) {
    switch (type) {
        case GSM_CC_CALL_CONFIRMED:
            if (call->state == GSM_BTS_CALL_PRESENT) {
                gsm_bts_cc_set_state(call, GSM_BTS_CALL_CONFIRMED, T310_NS);
                gsm_bts_rr_assign_traffic(call->connection);
            }
            break;
        case GSM_CC_ALERTING:
            gsm_bts_cc_handle_alerting(call);
            break;
        case GSM_CC_CONNECT:
            gsm_bts_cc_handle_connect(call);
            break;
        case GSM_CC_CONNECT_ACKNOWLEDGE:
            if (call->state == GSM_BTS_CALL_CONNECT_INDICATION)
                gsm_bts_cc_stop_timer(call, GSM_BTS_CALL_ACTIVE);
            break;
        case GSM_CC_DISCONNECT:
            gsm_bts_cc_handle_disconnect(call, ies, length);
            break;
        case GSM_CC_RELEASE:
            gsm_bts_cc_handle_end(call, true, ies, length);
            break;
        case GSM_CC_RELEASE_COMPLETE:
            gsm_bts_cc_handle_end(call, false, ies, length);
            break;
        case GSM_CC_START_DTMF:
            gsm_bts_cc_handle_start_dtmf(call, ies, length);
            break;
        case GSM_CC_STOP_DTMF:
            call->tone.is_on = false;
            gsm_bts_cc_send(call, GSM_CC_STOP_DTMF_ACKNOWLEDGE, NULL, 0);
            break;
        case GSM_CC_STATUS_ENQUIRY:
            gsm_bts_cc_send_status(call, GSM_CC_CAUSE_STATUS_RESPONSE);
            break;
        case GSM_CC_STATUS:
            gsm_bts_cc_handle_status(call, ies, length);
            break;
        case GSM_CC_SETUP:
        case GSM_CC_NOTIFY:
            break;
        default:
            gsm_bts_cc_send_status(call, GSM_CC_CAUSE_MESSAGE_NOT_IMPLEMENTED);
            break;
    }
}

/* 24.008 8.3.1. */
void gsm_bts_cc_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    GSMBtsCall *call = &connection->bts->call;
    uint8_t type = message[GSM48_MESSAGE_TYPE_OFFSET] & GSM48_MT_MASK;
    uint8_t transaction = (message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK;
    bool is_mobile_allocated = !(message[0] & GSM48_TI_FLAG);
    bool is_current = call->connection == connection && call->transaction == transaction &&
        call->is_mobile_originated == is_mobile_allocated;

    if (is_current) {
        gsm_bts_cc_handle_call_message(call, type, &message[GSM48_L3_HEADER_BYTES], length - GSM48_L3_HEADER_BYTES);
    } else if (type == GSM_CC_SETUP) {
        if (is_mobile_allocated)
            gsm_bts_cc_handle_setup(connection, message, length);
    } else if (type != GSM_CC_RELEASE_COMPLETE && transaction != GSM48_TI_RESERVED) {
        uint8_t transaction_octet = (message[0] ^ GSM48_TI_FLAG) & ~GSM48_PD_MASK;
        gsm_bts_cc_send_release(connection, transaction_octet, GSM_CC_RELEASE_COMPLETE,
            GSM_CC_CAUSE_INVALID_TRANSACTION);
    }
    gsm_bts_mm_run_services(connection);
}

/* The speech of the mobile, NULL for a lost frame; the tone of a pressed key takes its place. */
void gsm_bts_cc_handle_speech(GSMBtsConnection *connection, const GSMFrFrame *speech) {
    GSMBtsCall *call = &connection->bts->call;
    GSMFrFrame tone;

    if (call->connection != connection || call->state != GSM_BTS_CALL_ACTIVE)
        return;
    if (call->tone.is_on) {
        gsm_bts_tone_get_speech(&call->tone, &tone);
        speech = &tone;
    }
    if (call->session) {
        gsm_peer_send(call->session, PEER_CALL_SPEECH, speech ? speech->data : NULL, speech ? sizeof(speech->data) : 0);
    } else {
        gsm_bts_tch_put_speech(&connection->bts->tch, speech);
    }
}

static void gsm_bts_cc_handle_peer_speech(GSMBtsCall *call, const uint8_t *data, size_t length) {
    GSMFrFrame speech;

    if (call->state != GSM_BTS_CALL_ACTIVE && call->state != GSM_BTS_CALL_CONNECT_INDICATION)
        return;
    if (length == sizeof(speech.data)) {
        memcpy(speech.data, data, sizeof(speech.data));
        gsm_bts_tch_put_speech(&call->connection->bts->tch, &speech);
    } else {
        gsm_bts_tch_put_speech(&call->connection->bts->tch, NULL);
    }
}

static void gsm_bts_cc_handle_peer_setup(GSMBtsCall *call, const uint8_t *data, size_t length) {
    PeerCallSetup setup;

    if (call->state != GSM_BTS_CALL_OFFERED || length != sizeof(setup))
        return;
    memcpy(&setup, data, sizeof(setup));
    call->number = gsm_bts_cc_read_peer_number(setup.number);
    call->number.is_withheld = setup.is_withheld;
    call->redirecting = gsm_bts_cc_read_peer_number(setup.redirecting);
    call->forwarding_code = setup.forwarding_code;
    gsm_bts_cc_stop_timer(call, GSM_BTS_CALL_PAGING);
    gsm_bts_mm_request_service(container_of(call, GSMBts, call));
}

static void gsm_bts_cc_handle_peer_alerting(GSMBtsCall *call) {
    uint8_t reminder[GSM_BTS_NOTIFICATION_IE_BYTES];

    if (call->state != GSM_BTS_CALL_PROCEEDING)
        return;
    gsm_bts_cc_send(call, GSM_CC_ALERTING, reminder,
        gsm_bts_services_put_reminder(call->connection->bts, reminder));
    gsm_bts_cc_stop_timer(call, GSM_BTS_CALL_DELIVERED);
}

static void gsm_bts_cc_handle_peer_barred(GSMBtsCall *call) {
    uint8_t facility[GSM_BTS_NOTIFICATION_IE_BYTES];

    gsm_peer_close(call->session);
    call->session = NULL;
    gsm_bts_cc_disconnect_with(call, GSM_CC_CAUSE_CALL_REJECTED, facility,
        gsm_bts_services_put_barring(facility, GSM_SS_CODE_INCOMING_BARRING));
}

static void gsm_bts_cc_handle_peer_message(void *opaque, uint8_t type, const uint8_t *data, size_t length) {
    GSMBtsCall *call = opaque;

    call->is_reached = true;
    switch (type) {
        case PEER_CALL_SETUP:
            gsm_bts_cc_handle_peer_setup(call, data, length);
            break;
        case PEER_CALL_ALERTING:
            gsm_bts_cc_handle_peer_alerting(call);
            break;
        case PEER_CALL_CONNECT:
            if (call->state == GSM_BTS_CALL_PROCEEDING || call->state == GSM_BTS_CALL_DELIVERED)
                gsm_bts_cc_connect_mobile(call);
            break;
        case PEER_CALL_RELEASE:
            gsm_peer_close(call->session);
            call->session = NULL;
            gsm_bts_cc_disconnect(call, length > 0 ? data[0] & GSM_CC_VALUE_MASK : GSM_CC_CAUSE_NORMAL);
            break;
        case PEER_CALL_SPEECH:
            gsm_bts_cc_handle_peer_speech(call, data, length);
            break;
        case PEER_CALL_FORWARD:
            gsm_bts_cc_follow_forwarding(call, data, length);
            break;
        case PEER_CALL_BARRED:
            gsm_bts_cc_handle_peer_barred(call);
            break;
    }
}

/* Before any answer the session is lost when no cell has the number. */
static void gsm_bts_cc_handle_peer_closed(void *opaque) {
    GSMBtsCall *call = opaque;

    call->session = NULL;
    gsm_bts_cc_disconnect(call, call->is_reached ? GSM_CC_CAUSE_TEMPORARY_FAILURE : GSM_CC_CAUSE_UNASSIGNED_NUMBER);
}

/* 23.018 7.2.3.1 and 23.082: barring comes first, then the forwardings in the order of their conditions. */
void gsm_bts_cc_handle_session(GSMBts *bts, GSMPeerSession *session) {
    GSMBtsCall *call = &bts->call;
    bool is_busy = call->state != GSM_BTS_CALL_NULL;
    uint8_t cause = is_busy ? GSM_CC_CAUSE_USER_BUSY : GSM_CC_CAUSE_DESTINATION_OUT_OF_ORDER;

    if (gsm_bts_services_is_incoming_barred(bts, GSM_BTS_SERVICE_SPEECH)) {
        gsm_peer_send(session, PEER_CALL_BARRED, NULL, 0);
        gsm_peer_close(session);
        return;
    }
    if (gsm_bts_cc_forward(bts, session, GSM_BTS_FORWARD_UNCONDITIONAL))
        return;
    if (!bts->subscriber.is_attached && gsm_bts_cc_forward(bts, session, GSM_BTS_FORWARD_NOT_REACHABLE))
        return;
    if (is_busy && gsm_bts_cc_forward(bts, session, GSM_BTS_FORWARD_BUSY))
        return;
    if (is_busy || !bts->subscriber.is_attached) {
        gsm_peer_send(session, PEER_CALL_RELEASE, &cause, sizeof(cause));
        gsm_peer_close(session);
        return;
    }
    call->session = session;
    gsm_bts_cc_set_state(call, GSM_BTS_CALL_OFFERED, PEER_SETUP_TIMEOUT_NS);
    gsm_peer_accept(session, &gsm_bts_cc_peer_ops, call);
}

/* 24.008 5.2.2.3.3, 5.2.1.1.6, 5.4.4.1.2.3 and 5.4.4.1.3. */
static void gsm_bts_cc_handle_timer(void *opaque) {
    GSMBtsCall *call = opaque;
    GSMBtsConnection *connection = call->connection;

    switch (call->state) {
        case GSM_BTS_CALL_OFFERED:
            gsm_bts_cc_release_peer(call, GSM_CC_CAUSE_TEMPORARY_FAILURE);
            gsm_bts_cc_clear(call);
            break;
        case GSM_BTS_CALL_PRESENT:
        case GSM_BTS_CALL_CONFIRMED:
        case GSM_BTS_CALL_CONNECT_INDICATION:
            gsm_bts_cc_release_peer(call, GSM_CC_CAUSE_NO_USER_RESPONDING);
            gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_TIMER_RECOVERY);
            break;
        case GSM_BTS_CALL_RECEIVED:
            gsm_bts_cc_redirect_peer(call, GSM_BTS_FORWARD_NO_REPLY, GSM_CC_CAUSE_NO_ANSWER);
            gsm_bts_cc_disconnect(call, GSM_CC_CAUSE_TIMER_RECOVERY);
            break;
        case GSM_BTS_CALL_DISCONNECT_INDICATION:
            gsm_bts_cc_release(call, call->cause);
            break;
        case GSM_BTS_CALL_RELEASE_REQUEST:
            if (call->is_release_repeated) {
                gsm_bts_cc_clear(call);
                gsm_bts_mm_run_services(connection);
            } else {
                call->is_release_repeated = true;
                gsm_bts_cc_repeat_release(call);
            }
            break;
        default:
            break;
    }
}

void gsm_bts_cc_init(GSMBts *bts) {
    bts->call.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_cc_handle_timer, &bts->call);
}

void gsm_bts_cc_cleanup(GSMBts *bts) {
    timer_free(bts->call.timer);
}
