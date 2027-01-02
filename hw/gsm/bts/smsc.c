/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "hw/gsm/bts/bts.h"

/* The messages of a session between cells: the RP address and the TPDU, then the result. */
#define PEER_SMS_DELIVER 1
#define PEER_SMS_RESULT 2

/* 23.040 9.2.3.1: TP-MTI, whose meaning depends on the direction. */
#define TP_MTI_MASK 0x03
#define TP_MTI_SUBMIT 0x01
#define TP_MTI_SUBMIT_REPORT 0x01
#define TP_MTI_STATUS_REPORT 0x02
/* 23.040 9.2.2: the flags of SMS-SUBMIT; SMS-DELIVER has TP-UDHI and TP-RP in the same places, TP-SRI at TP-SRR. */
#define TP_REJECT_DUPLICATES 0x04
#define TP_NO_MORE_MESSAGES 0x04
#define TP_VALIDITY_FORMAT_SHIFT 3
#define TP_VALIDITY_FORMAT_MASK 0x03
#define TP_STATUS_REPORT_REQUEST 0x20
#define TP_DELIVER_FLAGS 0xE0

/* 23.040 9.1.2.5: Type-of-Address and the limit of the digits. */
#define TP_ADDRESS_ISDN_UNKNOWN 0x81
#define TP_ADDRESS_TYPE_MASK 0x70
#define TP_ADDRESS_ALPHANUMERIC 0x50
#define TP_ADDRESS_DIGITS_MAX 20
#define TP_ADDRESS_HEADER_BYTES 2

#define TP_USER_DATA_MAX 140
#define TP_USER_DATA_SEPTETS_MAX 160

/* 23.040 9.2.2.1 and 23.038 section 4: a message of 8 bit data that starts with a header. */
#define TP_USER_DATA_HEADER 0x40
#define TP_DCS_8BIT 0x04

/* 23.040 9.2.3.24.1 and 9.2.3.24.4: the information elements for 8 bit concatenation and 16 bit ports. */
#define UDH_CONCATENATION 0x00
#define UDH_CONCATENATION_BYTES 5
#define UDH_PORTS 0x05
#define UDH_PORTS_BYTES 6
#define DATAGRAM_PART_MAX (TP_USER_DATA_MAX - 1 - UDH_PORTS_BYTES - UDH_CONCATENATION_BYTES)
#define DATAGRAM_PARTS_MAX 255
#define DATAGRAM_ORIGINATOR "1234"

/* 23.040 9.2.3.12.3. */
#define TP_VP_EXTENSION 0x80
#define TP_VP_SINGLE_SHOT 0x40
#define TP_VP_FORMAT_MASK 0x07

/* 23.040 9.2.3.11: the sign of the time zone in its swapped tens digit. */
#define TIME_ZONE_NEGATIVE 0x08
#define TIME_ZONE_QUARTER_S (15 * 60)
#define TIME_ZONE_QUARTERS_MAX 79

#define MINUTE_MS (60 * 1000LL)
#define HOUR_MS (60 * MINUTE_MS)
#define DAY_MS (24 * HOUR_MS)
/* 23.040 leaves the validity period without TP-VP and the retry schedule to the service centre. */
#define DEFAULT_VALIDITY_MS (3 * DAY_MS)
#define RETRY_INTERVAL_MS (30 * 1000LL)
#define MESSAGES_MAX 64

typedef enum TpValidityFormat TpValidityFormat;
typedef enum TpEnhancedValidity TpEnhancedValidity;
typedef enum TpStatus TpStatus;
typedef enum TpFailureCause TpFailureCause;
typedef struct SmsSubmit SmsSubmit;
typedef struct SmsRelay SmsRelay;

/* 23.040 9.2.3.3. */
enum TpValidityFormat {
    TP_VPF_NONE = 0,
    TP_VPF_ENHANCED = 1,
    TP_VPF_RELATIVE = 2,
    TP_VPF_ABSOLUTE = 3,
};

/* 23.040 9.2.3.12.3. */
enum TpEnhancedValidity {
    TP_VP_NONE = 0,
    TP_VP_RELATIVE = 1,
    TP_VP_SECONDS = 2,
    TP_VP_TIME = 3,
};

/* 23.040 9.2.3.15. */
enum TpStatus {
    TP_STATUS_RECEIVED = 0x00,
    TP_STATUS_REJECTED = 0x42,
    TP_STATUS_VALIDITY_EXPIRED = 0x46,
    TP_STATUS_NO_RESPONSE = 0x62,
};

/* 23.040 9.2.3.22. */
enum TpFailureCause {
    TP_FCS_TPDU_NOT_SUPPORTED = 0xB0,
    TP_FCS_SC_BUSY = 0xC0,
    TP_FCS_INVALID_ADDRESS = 0xC3,
    TP_FCS_DUPLICATE = 0xC5,
    TP_FCS_VALIDITY_NOT_SUPPORTED = 0xC7,
    TP_FCS_UNSPECIFIED = 0xFF,
};

/* SmsSubmit: the fields of an SMS-SUBMIT; @address is TP-DA, and @content starts with TP-PID and TP-DCS. */
struct SmsSubmit {
    uint8_t first_octet;
    uint8_t reference;
    const uint8_t *address;
    size_t address_length;
    const uint8_t *content;
    const uint8_t *validity;
    const uint8_t *user_data;
    size_t user_data_length;
};

/*
 * GSMBtsStoredMessage: a message in the service centre.
 * @is_local: a message of the centre itself for the subscriber of this cell, whose number may still change.
 * @destination: the number of the recipient, empty with @is_local.
 * @address, @reference, @timestamp: TP-DA, TP-MR and TP-SCTS for the status report.
 * @expiry_ms: the end of the validity period on QEMU_CLOCK_HOST.
 * @is_due: an attempt to deliver it is to be made; @is_sending while one is under way, over @session to another cell.
 */
struct GSMBtsStoredMessage {
    GSMBts *bts;
    GSMBtsSmsAddress smsc;
    bool is_local;
    char destination[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    uint8_t address[TP_ADDRESS_HEADER_BYTES + TP_ADDRESS_DIGITS_MAX / 2];
    size_t address_length;
    uint8_t reference;
    uint8_t timestamp[GSM_SMS_TIMESTAMP_BYTES];
    uint8_t tpdu[GSM_SMS_TPDU_MAX];
    size_t tpdu_length;
    bool is_report_requested;
    bool is_single_shot;
    int64_t expiry_ms;
    bool is_due;
    bool is_sending;
    GSMPeerSession *session;
    QTAILQ_ENTRY(GSMBtsStoredMessage) next;
};

/* SmsRelay: a message of another cell on its way to the subscriber. */
struct SmsRelay {
    GSMBts *bts;
    GSMPeerSession *session;
    bool is_delivering;
};

static void gsm_bts_smsc_run(GSMBts *bts);

static uint8_t smsc_encode_semi_octets(unsigned value) {
    return ((value % 10) << 4) | (value / 10);
}

static int smsc_decode_semi_octets(uint8_t octet) {
    unsigned tens = octet & 0x0F;
    unsigned units = octet >> 4;

    return tens > 9 || units > 9 ? -1 : (int) (tens * 10 + units);
}

void gsm_bts_encode_timestamp(bool is_universal, uint8_t timestamp[GSM_SMS_TIMESTAMP_BYTES]) {
    g_autoptr(GDateTime) local = g_date_time_new_now_local();
    g_autoptr(GDateTime) time = is_universal ? g_date_time_to_utc(local) : g_date_time_ref(local);
    int quarters = g_date_time_get_utc_offset(local) / G_TIME_SPAN_SECOND / TIME_ZONE_QUARTER_S;

    timestamp[0] = smsc_encode_semi_octets(g_date_time_get_year(time) % 100);
    timestamp[1] = smsc_encode_semi_octets(g_date_time_get_month(time));
    timestamp[2] = smsc_encode_semi_octets(g_date_time_get_day_of_month(time));
    timestamp[3] = smsc_encode_semi_octets(g_date_time_get_hour(time));
    timestamp[4] = smsc_encode_semi_octets(g_date_time_get_minute(time));
    timestamp[5] = smsc_encode_semi_octets(g_date_time_get_second(time));
    timestamp[6] = smsc_encode_semi_octets(ABS(quarters)) | (quarters < 0 ? TIME_ZONE_NEGATIVE : 0);
}

/* The time until the moment @timestamp names, negative in the past; false when it is not a time. */
static bool smsc_decode_time_left(const uint8_t timestamp[GSM_SMS_TIMESTAMP_BYTES], int64_t *time_left_ms) {
    int fields[GSM_SMS_TIMESTAMP_BYTES];

    for (size_t i = 0; i < GSM_SMS_TIMESTAMP_BYTES; i++) {
        bool is_time_zone = i == GSM_SMS_TIMESTAMP_BYTES - 1;
        fields[i] = smsc_decode_semi_octets(is_time_zone ? timestamp[i] & ~TIME_ZONE_NEGATIVE : timestamp[i]);
        if (fields[i] < 0)
            return false;
    }
    int quarters = timestamp[6] & TIME_ZONE_NEGATIVE ? -fields[6] : fields[6];
    if (fields[6] > TIME_ZONE_QUARTERS_MAX)
        return false;

    g_autoptr(GDateTime) local = g_date_time_new_utc(2000 + fields[0], fields[1], fields[2], fields[3], fields[4],
        fields[5]);
    if (!local)
        return false;
    int64_t end_s = g_date_time_to_unix(local) - quarters * TIME_ZONE_QUARTER_S;
    *time_left_ms = end_s * 1000 - g_get_real_time() / 1000;
    return true;
}

/* 23.040 9.2.3.12.1. */
static int64_t smsc_decode_relative_validity(uint8_t value) {
    if (value <= 143)
        return (value + 1) * 5 * MINUTE_MS;
    if (value <= 167)
        return 12 * HOUR_MS + (value - 143) * 30 * MINUTE_MS;
    if (value <= 196)
        return (value - 166) * DAY_MS;
    return (value - 192) * 7 * DAY_MS;
}

/* 23.040 9.2.3.12.3. */
static bool smsc_decode_enhanced_validity(const uint8_t *validity, int64_t *validity_ms) {
    int hours, minutes, seconds;

    if (validity[0] & TP_VP_EXTENSION)
        return false;
    switch (validity[0] & TP_VP_FORMAT_MASK) {
        case TP_VP_NONE:
            return true;
        case TP_VP_RELATIVE:
            *validity_ms = smsc_decode_relative_validity(validity[1]);
            return true;
        case TP_VP_SECONDS:
            *validity_ms = validity[1] * 1000;
            return validity[1] != 0;
        case TP_VP_TIME:
            hours = smsc_decode_semi_octets(validity[1]);
            minutes = smsc_decode_semi_octets(validity[2]);
            seconds = smsc_decode_semi_octets(validity[3]);
            *validity_ms = hours * HOUR_MS + minutes * MINUTE_MS + seconds * 1000;
            return hours >= 0 && minutes >= 0 && seconds >= 0;
        default:
            return false;
    }
}

static bool smsc_decode_validity(const SmsSubmit *submit, GSMBtsStoredMessage *message) {
    int64_t validity_ms = DEFAULT_VALIDITY_MS;
    bool is_valid = true;

    switch ((submit->first_octet >> TP_VALIDITY_FORMAT_SHIFT) & TP_VALIDITY_FORMAT_MASK) {
        case TP_VPF_ENHANCED:
            is_valid = smsc_decode_enhanced_validity(submit->validity, &validity_ms);
            message->is_single_shot = submit->validity[0] & TP_VP_SINGLE_SHOT;
            break;
        case TP_VPF_RELATIVE:
            validity_ms = smsc_decode_relative_validity(submit->validity[0]);
            break;
        case TP_VPF_ABSOLUTE:
            is_valid = smsc_decode_time_left(submit->validity, &validity_ms);
            break;
    }
    message->expiry_ms = qemu_clock_get_ms(QEMU_CLOCK_HOST) + validity_ms;
    return is_valid;
}

/* 23.040 9.2.2.2: every field has to lie inside the TPDU; TP-UDL and TP-UD go to the recipient as they are. */
static bool smsc_decode_submit(const uint8_t *tpdu, size_t length, SmsSubmit *submit) {
    size_t offset = 2;

    if (length <= offset)
        return false;
    submit->first_octet = tpdu[0];
    submit->reference = tpdu[1];
    submit->address = &tpdu[offset];
    submit->address_length = TP_ADDRESS_HEADER_BYTES + DIV_ROUND_UP(tpdu[offset], 2);
    if (tpdu[offset] > TP_ADDRESS_DIGITS_MAX)
        return false;
    offset += submit->address_length;
    submit->content = &tpdu[offset];
    offset += 2;
    submit->validity = &tpdu[offset];
    switch ((tpdu[0] >> TP_VALIDITY_FORMAT_SHIFT) & TP_VALIDITY_FORMAT_MASK) {
        case TP_VPF_NONE:
            break;
        case TP_VPF_RELATIVE:
            offset++;
            break;
        case TP_VPF_ENHANCED:
        case TP_VPF_ABSOLUTE:
            offset += GSM_SMS_TIMESTAMP_BYTES;
            break;
    }
    submit->user_data = &tpdu[offset];
    if (offset >= length || tpdu[offset] > TP_USER_DATA_SEPTETS_MAX)
        return false;
    submit->user_data_length = length - offset;
    return submit->user_data_length <= 1 + TP_USER_DATA_MAX;
}

/* 23.040 9.1.2.5: the digits of an address; false for an alphanumeric one, too many digits and other characters. */
static bool smsc_decode_number(const uint8_t *address, char number[GSM_PEER_NUMBER_DIGITS_MAX + 1]) {
    size_t digits = address[0];

    if (digits == 0 || digits > GSM_PEER_NUMBER_DIGITS_MAX ||
        (address[1] & TP_ADDRESS_TYPE_MASK) == TP_ADDRESS_ALPHANUMERIC)
        return false;
    for (size_t i = 0; i < digits; i++) {
        uint8_t octet = address[TP_ADDRESS_HEADER_BYTES + i / 2];
        uint8_t digit = i % 2 == 0 ? octet & 0x0F : octet >> 4;
        if (digit > 9)
            return false;
        number[i] = '0' + digit;
    }
    number[digits] = '\0';
    return true;
}

static size_t smsc_encode_number(uint8_t *address, const char *number) {
    size_t digits = strlen(number);

    address[0] = digits;
    address[1] = TP_ADDRESS_ISDN_UNKNOWN;
    for (size_t i = 0; i < digits; i += 2) {
        uint8_t high = i + 1 < digits ? number[i + 1] - '0' : 0x0F;
        address[TP_ADDRESS_HEADER_BYTES + i / 2] = (high << 4) | (number[i] - '0');
    }
    return TP_ADDRESS_HEADER_BYTES + DIV_ROUND_UP(digits, 2);
}

static void smsc_put(GSMBtsStoredMessage *message, const void *data, size_t length) {
    memcpy(&message->tpdu[message->tpdu_length], data, length);
    message->tpdu_length += length;
}

static void smsc_put_octet(GSMBtsStoredMessage *message, uint8_t octet) {
    message->tpdu[message->tpdu_length++] = octet;
}

/* 23.040 9.2.2.1: SMS-DELIVER from the subscriber of this cell. */
static void smsc_encode_deliver(GSMBtsStoredMessage *message, const SmsSubmit *submit) {
    uint8_t originator[TP_ADDRESS_HEADER_BYTES + TP_ADDRESS_DIGITS_MAX / 2];
    size_t originator_length = smsc_encode_number(originator, gsm_peer_get_number(message->bts->peer));

    smsc_put_octet(message, (submit->first_octet & TP_DELIVER_FLAGS) | TP_NO_MORE_MESSAGES);
    smsc_put(message, originator, originator_length);
    smsc_put(message, submit->content, 2);
    smsc_put(message, message->timestamp, sizeof(message->timestamp));
    smsc_put(message, submit->user_data, submit->user_data_length);
}

/* 23.040 9.2.2.3: SMS-STATUS-REPORT about @message for its sender. */
static GSMBtsStoredMessage *smsc_create_status_report(const GSMBtsStoredMessage *message, TpStatus status) {
    GSMBtsStoredMessage *report = g_new0(GSMBtsStoredMessage, 1);

    report->bts = message->bts;
    report->smsc = message->smsc;
    report->is_local = true;
    report->is_due = true;
    report->expiry_ms = qemu_clock_get_ms(QEMU_CLOCK_HOST) + DEFAULT_VALIDITY_MS;
    gsm_bts_encode_timestamp(false, report->timestamp);
    smsc_put_octet(report, TP_MTI_STATUS_REPORT | TP_NO_MORE_MESSAGES);
    smsc_put_octet(report, message->reference);
    smsc_put(report, message->address, message->address_length);
    smsc_put(report, message->timestamp, sizeof(message->timestamp));
    smsc_put(report, report->timestamp, sizeof(report->timestamp));
    smsc_put_octet(report, status);
    return report;
}

static void smsc_remove(GSMBtsStoredMessage *message) {
    QTAILQ_REMOVE(&message->bts->sms_messages, message, next);
    message->bts->sms_message_count--;
    g_free(message);
}

static void smsc_store(GSMBtsStoredMessage *message) {
    QTAILQ_INSERT_TAIL(&message->bts->sms_messages, message, next);
    message->bts->sms_message_count++;
}

static void smsc_finish(GSMBtsStoredMessage *message, TpStatus status) {
    if (message->is_report_requested)
        smsc_store(smsc_create_status_report(message, status));
    smsc_remove(message);
}

static void smsc_handle_result(GSMBtsStoredMessage *message, GSMBtsSmsResult result) {
    GSMBts *bts = message->bts;

    message->is_sending = false;
    if (result == GSM_BTS_SMS_DELIVERED) {
        smsc_finish(message, TP_STATUS_RECEIVED);
    } else if (result == GSM_BTS_SMS_REJECTED) {
        smsc_finish(message, TP_STATUS_REJECTED);
    } else if (message->is_single_shot) {
        smsc_finish(message, TP_STATUS_NO_RESPONSE);
    }
    gsm_bts_smsc_run(bts);
}

static void smsc_handle_local_result(void *opaque, GSMBtsSmsResult result) {
    smsc_handle_result(opaque, result);
}

static void smsc_handle_peer_result(void *opaque, uint8_t type, const uint8_t *data, size_t length) {
    GSMBtsStoredMessage *message = opaque;

    if (type != PEER_SMS_RESULT || length != 1)
        return;
    gsm_peer_close(message->session);
    message->session = NULL;
    smsc_handle_result(message, data[0]);
}

static void smsc_handle_peer_closed(void *opaque) {
    GSMBtsStoredMessage *message = opaque;

    message->session = NULL;
    smsc_handle_result(message, GSM_BTS_SMS_ABSENT);
}

static const GSMPeerSessionOps smsc_session_ops = {
    .received = smsc_handle_peer_result,
    .closed = smsc_handle_peer_closed,
};

/* The attempt may end at once and remove @message. */
static void smsc_attempt(GSMBtsStoredMessage *message) {
    GSMBts *bts = message->bts;
    uint8_t request[1 + GSM_SMS_RP_ADDRESS_MAX + GSM_SMS_TPDU_MAX];

    message->is_due = false;
    message->is_sending = true;
    bool is_local = message->is_local ||
        strcmp(message->destination, gsm_peer_get_number(bts->peer)) == 0;
    if (is_local && gsm_bts_services_is_incoming_barred(bts, GSM_BTS_SERVICE_SMS)) {
        smsc_handle_result(message, GSM_BTS_SMS_BARRED);
        return;
    }
    if (is_local) {
        gsm_bts_sms_deliver(bts, &message->smsc, message->tpdu, message->tpdu_length, smsc_handle_local_result,
            message);
        return;
    }
    request[0] = message->smsc.length;
    memcpy(&request[1], message->smsc.value, message->smsc.length);
    memcpy(&request[1 + message->smsc.length], message->tpdu, message->tpdu_length);
    message->session = gsm_peer_open(bts->peer, message->destination, GSM_PEER_SMS, &smsc_session_ops, message);
    gsm_peer_send(message->session, PEER_SMS_DELIVER, request, 1 + message->smsc.length + message->tpdu_length);
}

/* Expires a message, or makes the attempt that is due; returns false when there is nothing to do. */
static bool smsc_step(GSMBts *bts) {
    int64_t now_ms = qemu_clock_get_ms(QEMU_CLOCK_HOST);
    GSMBtsStoredMessage *message;

    QTAILQ_FOREACH(message, &bts->sms_messages, next) {
        if (message->is_sending)
            continue;
        if (now_ms >= message->expiry_ms) {
            smsc_finish(message, TP_STATUS_VALIDITY_EXPIRED);
            return true;
        }
        if (message->is_due) {
            smsc_attempt(message);
            return true;
        }
    }
    return false;
}

static void gsm_bts_smsc_run(GSMBts *bts) {
    int64_t delay_ms = RETRY_INTERVAL_MS;
    GSMBtsStoredMessage *message;

    while (smsc_step(bts));
    if (QTAILQ_EMPTY(&bts->sms_messages))
        return;
    QTAILQ_FOREACH(message, &bts->sms_messages, next) {
        if (!message->is_sending)
            delay_ms = MIN(delay_ms, MAX(message->expiry_ms - qemu_clock_get_ms(QEMU_CLOCK_HOST), 1));
    }
    timer_mod(bts->smsc_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + delay_ms);
}

/* 23.040 3.2.7: a recipient may have become reachable; so may one whose state no cell can report. */
void gsm_bts_smsc_retry(GSMBts *bts) {
    GSMBtsStoredMessage *message;

    QTAILQ_FOREACH(message, &bts->sms_messages, next)
        message->is_due = !message->is_sending;
    gsm_bts_smsc_run(bts);
}

static void gsm_bts_smsc_handle_timer(void *opaque) {
    gsm_bts_smsc_retry(opaque);
}

/* The subscriber of this cell can take messages again, from here and from other cells. */
void gsm_bts_smsc_alert(GSMBts *bts) {
    gsm_peer_announce(bts->peer);
    gsm_bts_smsc_retry(bts);
}

static bool smsc_is_duplicate(const GSMBtsStoredMessage *message) {
    const GSMBtsStoredMessage *other;

    QTAILQ_FOREACH(other, &message->bts->sms_messages, next) {
        if (!other->is_local && other->reference == message->reference &&
            strcmp(other->destination, message->destination) == 0)
            return true;
    }
    return false;
}

/* Fills @message from the TPDU; returns the reason to refuse it, or 0. */
static uint8_t smsc_accept(GSMBtsStoredMessage *message, const uint8_t *tpdu, size_t length) {
    SmsSubmit submit;

    if ((tpdu[0] & TP_MTI_MASK) != TP_MTI_SUBMIT)
        return TP_FCS_TPDU_NOT_SUPPORTED;
    if (!smsc_decode_submit(tpdu, length, &submit))
        return TP_FCS_UNSPECIFIED;
    if (!smsc_decode_number(submit.address, message->destination))
        return TP_FCS_INVALID_ADDRESS;
    if (!smsc_decode_validity(&submit, message))
        return TP_FCS_VALIDITY_NOT_SUPPORTED;
    message->reference = submit.reference;
    if ((submit.first_octet & TP_REJECT_DUPLICATES) && smsc_is_duplicate(message))
        return TP_FCS_DUPLICATE;
    if (message->bts->sms_message_count >= MESSAGES_MAX)
        return TP_FCS_SC_BUSY;

    memcpy(message->address, submit.address, submit.address_length);
    message->address_length = submit.address_length;
    message->is_report_requested = submit.first_octet & TP_STATUS_REPORT_REQUEST;
    message->is_due = true;
    smsc_encode_deliver(message, &submit);
    return 0;
}

/* The first attempt waits for the timer, so that the mobile gets the answer to its message before a delivery. */
GSMRpCause gsm_bts_smsc_submit(
    GSMBts *bts,
    const GSMBtsSmsAddress *smsc,
    const uint8_t *tpdu,
    size_t length,
    uint8_t report[GSM_BTS_SUBMIT_REPORT_BYTES],
    size_t *report_length
) {
    g_autofree GSMBtsStoredMessage *message = g_new0(GSMBtsStoredMessage, 1);

    message->bts = bts;
    message->smsc = *smsc;
    gsm_bts_encode_timestamp(false, message->timestamp);
    uint8_t failure_cause = smsc_accept(message, tpdu, length);
    if (failure_cause) {
        report[0] = TP_MTI_SUBMIT_REPORT;
        report[1] = failure_cause;
        report[2] = 0;
        memcpy(&report[3], message->timestamp, sizeof(message->timestamp));
        *report_length = GSM_BTS_SUBMIT_REPORT_BYTES;
        return failure_cause == TP_FCS_SC_BUSY ? GSM_RP_CAUSE_CONGESTION : GSM_RP_CAUSE_TRANSFER_REJECTED;
    }
    smsc_store(g_steal_pointer(&message));
    timer_mod(bts->smsc_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL));
    return GSM_RP_CAUSE_NONE;
}

static void smsc_store_datagram_part(
    GSMBts *bts,
    const uint8_t *header,
    size_t header_length,
    const uint8_t *data,
    size_t length,
    bool is_last
) {
    static const GSMBtsSmsAddress smsc = { .value = { 0x91, 0x21, 0x43 }, .length = 3 };
    GSMBtsStoredMessage *message = g_new0(GSMBtsStoredMessage, 1);
    uint8_t originator[TP_ADDRESS_HEADER_BYTES + TP_ADDRESS_DIGITS_MAX / 2];
    size_t originator_length = smsc_encode_number(originator, DATAGRAM_ORIGINATOR);

    message->bts = bts;
    message->smsc = smsc;
    message->is_local = true;
    message->is_due = true;
    message->expiry_ms = qemu_clock_get_ms(QEMU_CLOCK_HOST) + DEFAULT_VALIDITY_MS;
    gsm_bts_encode_timestamp(false, message->timestamp);
    smsc_put_octet(message, TP_USER_DATA_HEADER | (is_last ? TP_NO_MORE_MESSAGES : 0));
    smsc_put(message, originator, originator_length);
    smsc_put_octet(message, 0);
    smsc_put_octet(message, TP_DCS_8BIT);
    smsc_put(message, message->timestamp, sizeof(message->timestamp));
    smsc_put_octet(message, 1 + header_length + length);
    smsc_put_octet(message, header_length);
    smsc_put(message, header, header_length);
    smsc_put(message, data, length);
    smsc_store(message);
}

bool gsm_bts_smsc_send_datagram(
    GSMBts *bts,
    uint16_t destination_port,
    uint16_t source_port,
    const uint8_t *data,
    size_t length
) {
    bool is_concatenated = length > DATAGRAM_PART_MAX + UDH_CONCATENATION_BYTES;
    size_t parts = is_concatenated ? DIV_ROUND_UP(length, DATAGRAM_PART_MAX) : 1;
    size_t part_length = is_concatenated ? DATAGRAM_PART_MAX : length;
    uint8_t header[UDH_PORTS_BYTES + UDH_CONCATENATION_BYTES] = {
        UDH_PORTS, UDH_PORTS_BYTES - 2,
        destination_port >> 8, destination_port & 0xFF, source_port >> 8, source_port & 0xFF,
        UDH_CONCATENATION, UDH_CONCATENATION_BYTES - 2, ++bts->datagram_reference, parts,
    };

    if (parts > DATAGRAM_PARTS_MAX || bts->sms_message_count + parts > MESSAGES_MAX)
        return false;
    for (size_t i = 0; i < parts; i++) {
        size_t offset = i * part_length;
        header[sizeof(header) - 1] = i + 1;
        smsc_store_datagram_part(bts, header, is_concatenated ? sizeof(header) : UDH_PORTS_BYTES, &data[offset],
            MIN(part_length, length - offset), i + 1 == parts);
    }
    timer_mod(bts->smsc_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL));
    return true;
}

static void smsc_handle_relay_result(void *opaque, GSMBtsSmsResult result) {
    g_autofree SmsRelay *relay = opaque;
    uint8_t answer = result;

    gsm_peer_send(relay->session, PEER_SMS_RESULT, &answer, sizeof(answer));
    gsm_peer_close(relay->session);
}

static void smsc_handle_relay_message(void *opaque, uint8_t type, const uint8_t *data, size_t length) {
    SmsRelay *relay = opaque;
    GSMBtsSmsAddress smsc;

    if (type != PEER_SMS_DELIVER || relay->is_delivering)
        return;
    if (length < 1 || data[0] < GSM_SMS_RP_ADDRESS_MIN || data[0] > GSM_SMS_RP_ADDRESS_MAX ||
        length <= 1 + data[0] || length - 1 - data[0] > GSM_SMS_TPDU_MAX) {
        smsc_handle_relay_result(relay, GSM_BTS_SMS_REJECTED);
        return;
    }
    relay->is_delivering = true;
    if (gsm_bts_services_is_incoming_barred(relay->bts, GSM_BTS_SERVICE_SMS)) {
        smsc_handle_relay_result(relay, GSM_BTS_SMS_BARRED);
        return;
    }
    smsc.length = data[0];
    memcpy(smsc.value, &data[1], smsc.length);
    gsm_bts_sms_deliver(relay->bts, &smsc, &data[1 + smsc.length], length - 1 - smsc.length, smsc_handle_relay_result,
        relay);
}

static void smsc_handle_relay_closed(void *opaque) {
    SmsRelay *relay = opaque;

    gsm_bts_sms_cancel(relay->bts, relay);
    g_free(relay);
}

static const GSMPeerSessionOps smsc_relay_ops = {
    .received = smsc_handle_relay_message,
    .closed = smsc_handle_relay_closed,
};

void gsm_bts_smsc_handle_session(GSMBts *bts, GSMPeerSession *session) {
    SmsRelay *relay = g_new0(SmsRelay, 1);

    relay->bts = bts;
    relay->session = session;
    gsm_peer_accept(session, &smsc_relay_ops, relay);
}

void gsm_bts_smsc_init(GSMBts *bts) {
    QTAILQ_INIT(&bts->sms_messages);
    QTAILQ_INIT(&bts->sms_deliveries);
    bts->smsc_timer = timer_new_ms(QEMU_CLOCK_VIRTUAL, gsm_bts_smsc_handle_timer, bts);
}

void gsm_bts_smsc_cleanup(GSMBts *bts) {
    while (!QTAILQ_EMPTY(&bts->sms_deliveries)) {
        GSMBtsSmsDelivery *delivery = QTAILQ_FIRST(&bts->sms_deliveries);
        QTAILQ_REMOVE(&bts->sms_deliveries, delivery, next);
        g_free(delivery);
    }
    while (!QTAILQ_EMPTY(&bts->sms_messages))
        smsc_remove(QTAILQ_FIRST(&bts->sms_messages));
    timer_free(bts->smsc_timer);
}
