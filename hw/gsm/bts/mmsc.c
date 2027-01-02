/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/cutils.h"
#include "qemu/queue.h"
#include "hw/gsm/bts/bts.h"

/*
 * The MMS center of the cell (OMA MMS Encapsulation 1.2, ENC below). The cell of the sender keeps a message until the
 * cell of the recipient takes it; that one notifies its mobile, which fetches the message from its own cell.
 */

/* ENC 7.3: a field name is a short integer, or text for the fields of an application. */
#define MMS_SHORT_INTEGER 0x80
#define MMS_FIELDS_MAX 128
#define MMS_VERSION_1_2 0x92
#define MMS_VERSION_MAJOR_MASK 0x70
#define MMS_VERSION_MAJOR_1 0x10

/* WAP-230 8.4.2.1 and 8.4.2.2. */
#define WSP_LENGTH_QUOTE 31
#define WSP_TEXT_QUOTE 0x7F

/* ENC 7.2.13, 7.2.14, 7.2.7 and 7.2.41. */
#define MMS_TIME_ABSOLUTE 0x80
#define MMS_TIME_RELATIVE 0x81
#define MMS_ADDRESS_PRESENT 0x80
#define MMS_YES 0x80
#define MMS_NO 0x81
#define MMS_SENDER_HIDDEN 0x80
#define MMS_CLASS_PERSONAL 0x80
#define MMS_PLMN_SUFFIX "/TYPE=PLMN"

/* WAP-230 table 40: application/vnd.wap.multipart.mixed, here without parts. */
#define CONTENT_TYPE_MULTIPART_MIXED 0xA3

#define MMSC_URL "http://172.16.32.1/"
#define ID_BYTES 17
#define EXPIRY_DEFAULT_S (7 * 24 * 60 * 60)
#define EXPIRY_MAX_S (365 * 24 * 60 * 60)
#define RETRY_INTERVAL_MS (30 * 1000LL)
#define MESSAGES_MAX 32

/* The messages of a session between cells: a transfer, its data, then the answer of the cell of the recipient. */
#define PEER_MMS_TRANSFER 1
#define PEER_MMS_DATA 2
#define PEER_MMS_RESULT 3
#define PEER_MMS_ACCEPTED 0
#define PEER_MMS_REFUSED 1
#define PEER_BURST_BYTES (32 * 1024)

typedef enum MmsFieldName MmsFieldName;
typedef enum MmsMessageType MmsMessageType;
typedef enum MmsResponseStatus MmsResponseStatus;
typedef enum MmsStatus MmsStatus;
typedef enum MmsKind MmsKind;
typedef struct MmsField MmsField;
typedef struct MmsPdu MmsPdu;
typedef struct MmsOutgoing MmsOutgoing;
typedef struct MmsIncoming MmsIncoming;
typedef struct MmsRelay MmsRelay;
typedef struct PeerMmsTransfer PeerMmsTransfer;

enum MmsFieldName {
    MMS_BCC = 0x81,
    MMS_CC = 0x82,
    MMS_CONTENT_LOCATION = 0x83,
    MMS_CONTENT_TYPE = 0x84,
    MMS_DATE = 0x85,
    MMS_DELIVERY_REPORT = 0x86,
    MMS_DELIVERY_TIME = 0x87,
    MMS_EXPIRY = 0x88,
    MMS_FROM = 0x89,
    MMS_MESSAGE_CLASS = 0x8A,
    MMS_MESSAGE_ID = 0x8B,
    MMS_MESSAGE_TYPE = 0x8C,
    MMS_VERSION = 0x8D,
    MMS_MESSAGE_SIZE = 0x8E,
    MMS_PRIORITY = 0x8F,
    MMS_REPORT_ALLOWED = 0x91,
    MMS_RESPONSE_STATUS = 0x92,
    MMS_SENDER_VISIBILITY = 0x94,
    MMS_STATUS = 0x95,
    MMS_SUBJECT = 0x96,
    MMS_TO = 0x97,
    MMS_TRANSACTION_ID = 0x98,
    MMS_RETRIEVE_STATUS = 0x99,
    MMS_READ_STATUS = 0x9B,
    MMS_REPLY_CHARGING = 0x9C,
    MMS_STORE = 0xA2,
    MMS_MM_STATE = 0xA3,
    MMS_MM_FLAGS = 0xA4,
};

/* ENC 7.2.23. */
enum MmsMessageType {
    MMS_SEND_REQ = 0x80,
    MMS_SEND_CONF = 0x81,
    MMS_NOTIFICATION_IND = 0x82,
    MMS_NOTIFYRESP_IND = 0x83,
    MMS_RETRIEVE_CONF = 0x84,
    MMS_ACKNOWLEDGE_IND = 0x85,
    MMS_DELIVERY_IND = 0x86,
    MMS_READ_REC_IND = 0x87,
    MMS_READ_ORIG_IND = 0x88,
};

/* ENC 7.2.37. */
enum MmsResponseStatus {
    MMS_RESPONSE_OK = 0x80,
    MMS_RESPONSE_UNSUPPORTED_MESSAGE = 0x88,
    MMS_RESPONSE_TRANSIENT_FAILURE = 0xC0,
    MMS_RESPONSE_PARTIAL_SUCCESS = 0xC4,
    MMS_RESPONSE_FORMAT_CORRUPT = 0xE2,
    MMS_RESPONSE_ADDRESS_UNRESOLVED = 0xE3,
    MMS_RESPONSE_REPLY_CHARGING_NOT_SUPPORTED = 0xE9,
};

/* ENC 7.2.43. */
enum MmsStatus {
    MMS_STATUS_EXPIRED = 0x80,
    MMS_STATUS_RETRIEVED = 0x81,
    MMS_STATUS_REJECTED = 0x82,
    MMS_STATUS_UNRECOGNISED = 0x84,
};

/* ENC 7.2.39. */
#define MMS_RETRIEVE_MESSAGE_NOT_FOUND 0xE2

/* A message waits for the mobile to fetch it; a report is a whole PDU to push. */
enum MmsKind {
    MMS_KIND_MESSAGE,
    MMS_KIND_REPORT,
};

/* MmsField: a header field as it came, @data, and its value alone. */
struct MmsField {
    uint8_t name;
    const uint8_t *data;
    size_t length;
    const uint8_t *value;
    size_t value_length;
};

/* MmsPdu: the header fields up to Content-Type; @content starts with that field and goes on to the end. */
struct MmsPdu {
    MmsField fields[MMS_FIELDS_MAX];
    size_t count;
    const uint8_t *content;
    size_t content_length;
};

struct QEMU_PACKED PeerMmsTransfer {
    uint8_t kind;
    uint32_t validity_s;
    uint32_t length;
    char sender[GSM_PEER_NUMBER_DIGITS_MAX + 1];
};

/*
 * MmsOutgoing: @data on its way to @destination.
 * @data: for a message, the fields of M-Retrieve.conf after the version, and the content.
 * @due_ms, @expiry_ms: the earliest delivery and the end of the validity, on QEMU_CLOCK_HOST.
 * @is_due: an attempt to deliver it is to be made.
 */
struct MmsOutgoing {
    GSMBts *bts;
    MmsKind kind;
    char destination[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    GByteArray *data;
    int64_t due_ms;
    int64_t expiry_ms;
    bool is_due;
    GSMPeerSession *session;
    size_t sent;
    bool has_sent_transfer;
    QTAILQ_ENTRY(MmsOutgoing) next;
};

/* MmsIncoming: a message for the mobile of this cell; @id is its transaction and its name in the URL. */
struct MmsIncoming {
    char id[ID_BYTES];
    char sender[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    GByteArray *data;
    int64_t expiry_ms;
    QTAILQ_ENTRY(MmsIncoming) next;
};

/* MmsRelay: a message that another cell sends; @data is NULL before the transfer starts. */
struct MmsRelay {
    GSMBts *bts;
    GSMPeerSession *session;
    PeerMmsTransfer transfer;
    GByteArray *data;
};

struct GSMBtsMmsc {
    QEMUTimer *timer;
    QTAILQ_HEAD(, MmsOutgoing) outgoing;
    QTAILQ_HEAD(, MmsIncoming) incoming;
    size_t outgoing_count;
    size_t incoming_count;
};

static int64_t mmsc_get_time_ms(void) {
    return qemu_clock_get_ms(QEMU_CLOCK_HOST);
}

static bool mms_decode(const uint8_t *data, size_t length, MmsPdu *pdu) {
    size_t offset = 0;

    pdu->count = 0;
    pdu->content = NULL;
    pdu->content_length = 0;
    while (offset < length) {
        if (data[offset] == MMS_CONTENT_TYPE) {
            pdu->content = &data[offset];
            pdu->content_length = length - offset;
            return true;
        }
        size_t name_length = gsm_bts_wsp_get_value_length(&data[offset], length - offset);
        if (name_length == 0 || pdu->count == MMS_FIELDS_MAX)
            return false;
        size_t value_offset = offset + name_length;
        size_t value_length = gsm_bts_wsp_get_value_length(&data[value_offset], length - value_offset);
        if (value_length == 0)
            return false;
        pdu->fields[pdu->count++] = (MmsField) {
            .name = data[offset] & MMS_SHORT_INTEGER ? data[offset] : 0,
            .data = &data[offset],
            .length = name_length + value_length,
            .value = &data[value_offset],
            .value_length = value_length,
        };
        offset = value_offset + value_length;
    }
    return true;
}

static const MmsField *mms_find(const MmsPdu *pdu, MmsFieldName name) {
    for (size_t i = 0; i < pdu->count; i++) {
        if (pdu->fields[i].name == name)
            return &pdu->fields[i];
    }
    return NULL;
}

/* The value of a field that is one octet, or @missing. */
static uint8_t mms_get_octet(const MmsPdu *pdu, MmsFieldName name, uint8_t missing) {
    const MmsField *field = mms_find(pdu, name);

    return field && field->value_length == 1 ? field->value[0] : missing;
}

/* ENC 7.2.12: Text-string, or a length and a character set in front of it; the values are ASCII where it matters. */
static char *mms_decode_string(const uint8_t *value, size_t length) {
    if (length > 0 && value[0] <= WSP_LENGTH_QUOTE) {
        value = gsm_bts_wsp_get_contents(value, &length);
        size_t charset_length = gsm_bts_wsp_get_value_length(value, length);
        value += charset_length;
        length -= charset_length;
    }
    if (length > 0 && value[0] == WSP_TEXT_QUOTE) {
        value++;
        length--;
    }
    return g_strndup((const char *) value, length);
}

static bool mms_decode_long_integer(const uint8_t *data, size_t length, uint64_t *value) {
    *value = 0;
    if (length < 2 || data[0] == 0 || data[0] > sizeof(*value) || data[0] > length - 1)
        return false;
    for (size_t i = 1; i <= data[0]; i++)
        *value = (*value << 8) | data[i];
    return true;
}

/* ENC 7.2.8 and 7.2.13: the seconds until the time in the field, or @missing. */
static int64_t mms_get_delay(const MmsPdu *pdu, MmsFieldName name, int64_t missing) {
    const MmsField *field = mms_find(pdu, name);
    uint64_t seconds;

    if (!field || field->value_length < 2)
        return missing;
    size_t length = field->value_length;
    const uint8_t *contents = gsm_bts_wsp_get_contents(field->value, &length);
    if (length < 1 || !mms_decode_long_integer(&contents[1], length - 1, &seconds) || seconds > INT64_MAX)
        return missing;
    int64_t delay = contents[0] == MMS_TIME_RELATIVE ? seconds : (int64_t) seconds - mmsc_get_time_ms() / 1000;
    return MIN(MAX(delay, 0), EXPIRY_MAX_S);
}

/* ENC chapter 8: the digits of a phone number; the cell has no other addresses. */
static bool mms_decode_number(const char *address, char number[GSM_PEER_NUMBER_DIGITS_MAX + 1]) {
    const char *suffix = strchr(address, '/');
    size_t length = suffix ? suffix - address : strlen(address);
    size_t digits = 0;

    if (suffix && g_ascii_strcasecmp(suffix, MMS_PLMN_SUFFIX) != 0)
        return false;
    for (size_t i = address[0] == '+'; i < length; i++) {
        if (address[i] == '-' || address[i] == '.')
            continue;
        if (!g_ascii_isdigit(address[i]) || digits == GSM_PEER_NUMBER_DIGITS_MAX)
            return false;
        number[digits++] = address[i];
    }
    number[digits] = '\0';
    return digits > 0;
}

static bool mms_decode_address(const MmsField *field, char number[GSM_PEER_NUMBER_DIGITS_MAX + 1]) {
    g_autofree char *address = mms_decode_string(field->value, field->value_length);

    return mms_decode_number(address, number);
}

static void mms_put(GByteArray *pdu, const void *data, size_t length) {
    g_byte_array_append(pdu, data, length);
}

static void mms_put_octet_field(GByteArray *pdu, MmsFieldName name, uint8_t value) {
    uint8_t field[] = { name, value };

    mms_put(pdu, field, sizeof(field));
}

static void mms_put_text_field(GByteArray *pdu, MmsFieldName name, const char *text) {
    uint8_t octet = name;

    mms_put(pdu, &octet, sizeof(octet));
    mms_put(pdu, text, strlen(text) + 1);
}

/* WAP-230 8.4.2.1: Long-integer. */
static size_t mms_encode_long_integer(uint64_t value, uint8_t data[1 + sizeof(uint64_t)]) {
    size_t length = 1;

    while (length < sizeof(value) && value >> (8 * length))
        length++;
    data[0] = length;
    for (size_t i = 0; i < length; i++)
        data[1 + i] = value >> (8 * (length - 1 - i));
    return 1 + length;
}

static void mms_put_integer_field(GByteArray *pdu, MmsFieldName name, uint64_t value) {
    uint8_t octet = name;
    uint8_t integer[1 + sizeof(value)];

    mms_put(pdu, &octet, sizeof(octet));
    mms_put(pdu, integer, mms_encode_long_integer(value, integer));
}

static void mms_put_date(GByteArray *pdu) {
    mms_put_integer_field(pdu, MMS_DATE, mmsc_get_time_ms() / 1000);
}

static void mms_put_relative_expiry(GByteArray *pdu, uint32_t seconds) {
    uint8_t integer[1 + sizeof(uint64_t)];
    size_t length = mms_encode_long_integer(seconds, integer);
    uint8_t start[] = { MMS_EXPIRY, 1 + length, MMS_TIME_RELATIVE };

    mms_put(pdu, start, sizeof(start));
    mms_put(pdu, integer, length);
}

static void mms_put_from(GByteArray *pdu, const char *number) {
    g_autofree char *address = g_strconcat(number, MMS_PLMN_SUFFIX, NULL);
    uint8_t start[] = { MMS_FROM, 1 + strlen(address) + 1, MMS_ADDRESS_PRESENT };

    mms_put(pdu, start, sizeof(start));
    mms_put(pdu, address, strlen(address) + 1);
}

static void mms_put_to(GByteArray *pdu, const char *number) {
    g_autofree char *address = g_strconcat(number, MMS_PLMN_SUFFIX, NULL);

    mms_put_text_field(pdu, MMS_TO, address);
}

static void mms_put_field(GByteArray *pdu, const MmsPdu *source, MmsFieldName name) {
    const MmsField *field = mms_find(source, name);

    if (field)
        mms_put(pdu, field->data, field->length);
}

static void mmsc_create_id(char id[ID_BYTES]) {
    snprintf(id, ID_BYTES, "%08x%08x", g_random_int(), g_random_int());
}

static void mmsc_remove_outgoing(MmsOutgoing *message) {
    GSMBtsMmsc *mmsc = message->bts->mmsc;

    QTAILQ_REMOVE(&mmsc->outgoing, message, next);
    mmsc->outgoing_count--;
    g_byte_array_unref(message->data);
    g_free(message);
}

static void mmsc_remove_incoming(GSMBts *bts, MmsIncoming *message) {
    QTAILQ_REMOVE(&bts->mmsc->incoming, message, next);
    bts->mmsc->incoming_count--;
    g_byte_array_unref(message->data);
    g_free(message);
}

/* The first attempt waits for the timer, outside of the request that caused it. */
static void mmsc_send(
    GSMBts *bts,
    MmsKind kind,
    const char *destination,
    const GByteArray *data,
    int64_t delay_s,
    int64_t validity_s
) {
    MmsOutgoing *message = g_new0(MmsOutgoing, 1);
    int64_t now_ms = mmsc_get_time_ms();

    message->bts = bts;
    message->kind = kind;
    pstrcpy(message->destination, sizeof(message->destination), destination);
    message->data = g_byte_array_sized_new(data->len);
    mms_put(message->data, data->data, data->len);
    message->due_ms = now_ms + delay_s * 1000;
    message->expiry_ms = now_ms + validity_s * 1000;
    message->is_due = true;
    QTAILQ_INSERT_TAIL(&bts->mmsc->outgoing, message, next);
    bts->mmsc->outgoing_count++;
    timer_mod(bts->mmsc->timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL));
}

/* ENC 6.6: M-Delivery.ind about the message with the fields of @message, when its sender asked for it. */
static void mmsc_report_delivery(
    GSMBts *bts,
    const GByteArray *message,
    const char *sender,
    const char *recipient,
    MmsStatus status
) {
    g_autoptr(GByteArray) report = g_byte_array_new();
    MmsPdu pdu;

    if (!mms_decode(message->data, message->len, &pdu) || mms_get_octet(&pdu, MMS_DELIVERY_REPORT, MMS_NO) != MMS_YES)
        return;
    mms_put_octet_field(report, MMS_MESSAGE_TYPE, MMS_DELIVERY_IND);
    mms_put_octet_field(report, MMS_VERSION, MMS_VERSION_1_2);
    mms_put_field(report, &pdu, MMS_MESSAGE_ID);
    mms_put_to(report, recipient);
    mms_put_date(report);
    mms_put_octet_field(report, MMS_STATUS, status);
    mmsc_send(bts, MMS_KIND_REPORT, sender, report, 0, EXPIRY_DEFAULT_S);
}

/* ENC 6.2. */
static bool mmsc_notify(GSMBts *bts, const MmsIncoming *message, uint32_t validity_s) {
    g_autoptr(GByteArray) notification = g_byte_array_new();
    g_autofree char *url = g_strconcat(MMSC_URL, message->id, NULL);
    MmsPdu pdu;

    if (!mms_decode(message->data->data, message->data->len, &pdu))
        return false;
    mms_put_octet_field(notification, MMS_MESSAGE_TYPE, MMS_NOTIFICATION_IND);
    mms_put_text_field(notification, MMS_TRANSACTION_ID, message->id);
    mms_put_octet_field(notification, MMS_VERSION, MMS_VERSION_1_2);
    mms_put_field(notification, &pdu, MMS_FROM);
    mms_put_field(notification, &pdu, MMS_SUBJECT);
    mms_put_field(notification, &pdu, MMS_DELIVERY_REPORT);
    if (mms_find(&pdu, MMS_MESSAGE_CLASS)) {
        mms_put_field(notification, &pdu, MMS_MESSAGE_CLASS);
    } else {
        mms_put_octet_field(notification, MMS_MESSAGE_CLASS, MMS_CLASS_PERSONAL);
    }
    mms_put_field(notification, &pdu, MMS_PRIORITY);
    mms_put_integer_field(notification, MMS_MESSAGE_SIZE, message->data->len);
    mms_put_relative_expiry(notification, validity_s);
    mms_put_text_field(notification, MMS_CONTENT_LOCATION, url);
    return gsm_bts_push_send_mms(bts, notification->data, notification->len);
}

/* Takes a message or a report for the mobile of this cell. */
static bool mmsc_receive(GSMBts *bts, MmsKind kind, const char *sender, const GByteArray *data, uint32_t validity_s) {
    if (kind == MMS_KIND_REPORT)
        return gsm_bts_push_send_mms(bts, data->data, data->len);
    if (bts->mmsc->incoming_count >= MESSAGES_MAX)
        return false;

    MmsIncoming *message = g_new0(MmsIncoming, 1);
    mmsc_create_id(message->id);
    pstrcpy(message->sender, sizeof(message->sender), sender);
    message->data = g_byte_array_sized_new(data->len);
    mms_put(message->data, data->data, data->len);
    message->expiry_ms = mmsc_get_time_ms() + validity_s * 1000LL;
    QTAILQ_INSERT_TAIL(&bts->mmsc->incoming, message, next);
    bts->mmsc->incoming_count++;
    if (!mmsc_notify(bts, message, validity_s)) {
        mmsc_remove_incoming(bts, message);
        return false;
    }
    timer_mod(bts->mmsc->timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL));
    return true;
}

static uint32_t mmsc_get_validity(const MmsOutgoing *message) {
    return MAX(message->expiry_ms - mmsc_get_time_ms(), 0) / 1000;
}

/* A part of the message follows whenever the session has sent the one before. */
static void mmsc_handle_writable(void *opaque) {
    MmsOutgoing *message = opaque;
    size_t end = MIN(message->sent + PEER_BURST_BYTES, message->data->len);

    if (!message->has_sent_transfer) {
        PeerMmsTransfer transfer = {
            .kind = message->kind,
            .validity_s = cpu_to_be32(mmsc_get_validity(message)),
            .length = cpu_to_be32(message->data->len),
        };
        pstrcpy(transfer.sender, sizeof(transfer.sender), gsm_peer_get_number(message->bts->peer));
        gsm_peer_send(message->session, PEER_MMS_TRANSFER, (const uint8_t *) &transfer, sizeof(transfer));
        message->has_sent_transfer = true;
    }
    while (message->sent < end) {
        size_t length = MIN(end - message->sent, GSM_PEER_MESSAGE_MAX);
        gsm_peer_send(message->session, PEER_MMS_DATA, &message->data->data[message->sent], length);
        message->sent += length;
    }
}

static void mmsc_handle_result(void *opaque, uint8_t type, const uint8_t *data, size_t length) {
    MmsOutgoing *message = opaque;

    if (type != PEER_MMS_RESULT || length != 1)
        return;
    gsm_peer_close(message->session);
    message->session = NULL;
    if (data[0] == PEER_MMS_ACCEPTED)
        mmsc_remove_outgoing(message);
}

static void mmsc_handle_closed(void *opaque) {
    MmsOutgoing *message = opaque;

    message->session = NULL;
}

static const GSMPeerSessionOps mmsc_session_ops = {
    .received = mmsc_handle_result,
    .writable = mmsc_handle_writable,
    .closed = mmsc_handle_closed,
};

static void mmsc_attempt(MmsOutgoing *message) {
    GSMBts *bts = message->bts;
    const char *own_number = gsm_peer_get_number(bts->peer);

    message->is_due = false;
    if (strcmp(message->destination, own_number) == 0) {
        if (mmsc_receive(bts, message->kind, own_number, message->data, mmsc_get_validity(message)))
            mmsc_remove_outgoing(message);
        return;
    }
    message->sent = 0;
    message->has_sent_transfer = false;
    message->session = gsm_peer_open(bts->peer, message->destination, GSM_PEER_MMS, &mmsc_session_ops, message);
}

static void mmsc_expire_outgoing(MmsOutgoing *message) {
    if (message->kind == MMS_KIND_MESSAGE) {
        mmsc_report_delivery(message->bts, message->data, gsm_peer_get_number(message->bts->peer),
            message->destination, MMS_STATUS_EXPIRED);
    }
    mmsc_remove_outgoing(message);
}

static void mmsc_finish_incoming(GSMBts *bts, MmsIncoming *message, MmsStatus status, bool is_report_allowed) {
    if (is_report_allowed)
        mmsc_report_delivery(bts, message->data, message->sender, gsm_peer_get_number(bts->peer), status);
    mmsc_remove_incoming(bts, message);
}

/* Returns false when nothing is due. */
static bool mmsc_step(GSMBts *bts) {
    int64_t now_ms = mmsc_get_time_ms();
    MmsIncoming *incoming;
    MmsOutgoing *outgoing;

    QTAILQ_FOREACH(incoming, &bts->mmsc->incoming, next) {
        if (now_ms >= incoming->expiry_ms) {
            mmsc_finish_incoming(bts, incoming, MMS_STATUS_EXPIRED, true);
            return true;
        }
    }
    QTAILQ_FOREACH(outgoing, &bts->mmsc->outgoing, next) {
        if (outgoing->session)
            continue;
        if (now_ms >= outgoing->expiry_ms) {
            mmsc_expire_outgoing(outgoing);
            return true;
        }
        if (outgoing->is_due && now_ms >= outgoing->due_ms) {
            mmsc_attempt(outgoing);
            return true;
        }
    }
    return false;
}

static void mmsc_run(GSMBts *bts) {
    while (mmsc_step(bts));
    if (!QTAILQ_EMPTY(&bts->mmsc->incoming) || !QTAILQ_EMPTY(&bts->mmsc->outgoing))
        timer_mod(bts->mmsc->timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + RETRY_INTERVAL_MS);
}

/* As the service centre for short messages: another subscriber may have become reachable. */
void gsm_bts_mmsc_retry(GSMBts *bts) {
    MmsOutgoing *message;

    QTAILQ_FOREACH(message, &bts->mmsc->outgoing, next)
        message->is_due = !message->session;
    mmsc_run(bts);
}

static void mmsc_handle_timer(void *opaque) {
    gsm_bts_mmsc_retry(opaque);
}

/* ENC 6.1.2. */
static void mmsc_put_send_conf(
    GByteArray *answer,
    const MmsPdu *request,
    MmsResponseStatus status,
    const char *message_id
) {
    mms_put_octet_field(answer, MMS_MESSAGE_TYPE, MMS_SEND_CONF);
    if (mms_find(request, MMS_TRANSACTION_ID)) {
        mms_put_field(answer, request, MMS_TRANSACTION_ID);
    } else {
        mms_put_text_field(answer, MMS_TRANSACTION_ID, "0");
    }
    mms_put_octet_field(answer, MMS_VERSION, MMS_VERSION_1_2);
    mms_put_octet_field(answer, MMS_RESPONSE_STATUS, status);
    if (message_id)
        mms_put_text_field(answer, MMS_MESSAGE_ID, message_id);
}

/* ENC table 5: what the sender wrote for the MMS center, and what the cell writes itself. */
static bool mms_is_passed_to_recipient(uint8_t name) {
    switch (name) {
        case MMS_BCC:
        case MMS_DATE:
        case MMS_DELIVERY_TIME:
        case MMS_EXPIRY:
        case MMS_FROM:
        case MMS_MESSAGE_ID:
        case MMS_MESSAGE_TYPE:
        case MMS_VERSION:
        case MMS_SENDER_VISIBILITY:
        case MMS_TRANSACTION_ID:
        case MMS_STORE:
        case MMS_MM_STATE:
        case MMS_MM_FLAGS:
            return false;
    }
    return true;
}

static GByteArray *mmsc_create_message(GSMBts *bts, const MmsPdu *request, const char *message_id) {
    GByteArray *message = g_byte_array_new();

    mms_put_text_field(message, MMS_MESSAGE_ID, message_id);
    if (mms_find(request, MMS_DATE)) {
        mms_put_field(message, request, MMS_DATE);
    } else {
        mms_put_date(message);
    }
    if (mms_get_octet(request, MMS_SENDER_VISIBILITY, 0) != MMS_SENDER_HIDDEN)
        mms_put_from(message, gsm_peer_get_number(bts->peer));
    for (size_t i = 0; i < request->count; i++) {
        if (mms_is_passed_to_recipient(request->fields[i].name))
            mms_put(message, request->fields[i].data, request->fields[i].length);
    }
    mms_put(message, request->content, request->content_length);
    return message;
}

/* ENC 6.1.1. */
static MmsResponseStatus mmsc_handle_send_request(GSMBts *bts, const MmsPdu *request, const char *message_id) {
    char numbers[MESSAGES_MAX][GSM_PEER_NUMBER_DIGITS_MAX + 1];
    size_t recipients = 0;
    size_t unresolved = 0;

    if (!request->content || !mms_find(request, MMS_TRANSACTION_ID) || !mms_find(request, MMS_FROM))
        return MMS_RESPONSE_FORMAT_CORRUPT;
    if (mms_find(request, MMS_REPLY_CHARGING))
        return MMS_RESPONSE_REPLY_CHARGING_NOT_SUPPORTED;
    for (size_t i = 0; i < request->count; i++) {
        const MmsField *field = &request->fields[i];
        if (field->name != MMS_TO && field->name != MMS_CC && field->name != MMS_BCC)
            continue;
        if (bts->mmsc->outgoing_count + recipients >= MESSAGES_MAX)
            return MMS_RESPONSE_TRANSIENT_FAILURE;
        if (mms_decode_address(field, numbers[recipients])) {
            recipients++;
        } else {
            unresolved++;
        }
    }
    if (recipients == 0)
        return unresolved ? MMS_RESPONSE_ADDRESS_UNRESOLVED : MMS_RESPONSE_FORMAT_CORRUPT;

    g_autoptr(GByteArray) message = mmsc_create_message(bts, request, message_id);
    int64_t delay_s = mms_get_delay(request, MMS_DELIVERY_TIME, 0);
    int64_t validity_s = mms_get_delay(request, MMS_EXPIRY, EXPIRY_DEFAULT_S);
    for (size_t i = 0; i < recipients; i++)
        mmsc_send(bts, MMS_KIND_MESSAGE, numbers[i], message, delay_s, validity_s);
    return unresolved ? MMS_RESPONSE_PARTIAL_SUCCESS : MMS_RESPONSE_OK;
}

/* ENC 6.2 and 6.4: the mobile names the message by the transaction of its notification. */
static void mmsc_handle_acknowledgement(GSMBts *bts, const MmsPdu *pdu, MmsStatus status) {
    const MmsField *transaction = mms_find(pdu, MMS_TRANSACTION_ID);
    MmsIncoming *message;

    if (!transaction)
        return;
    if (status != MMS_STATUS_RETRIEVED && status != MMS_STATUS_REJECTED && status != MMS_STATUS_UNRECOGNISED)
        return;
    g_autofree char *id = mms_decode_string(transaction->value, transaction->value_length);
    QTAILQ_FOREACH(message, &bts->mmsc->incoming, next) {
        if (strcmp(message->id, id) == 0) {
            mmsc_finish_incoming(bts, message, status, mms_get_octet(pdu, MMS_REPORT_ALLOWED, MMS_YES) == MMS_YES);
            return;
        }
    }
}

/* ENC 6.7.2: M-Read-Rec.ind becomes M-Read-Orig.ind for the sender of the message. */
static void mmsc_handle_read_report(GSMBts *bts, const MmsPdu *pdu) {
    const MmsField *to = mms_find(pdu, MMS_TO);
    g_autoptr(GByteArray) report = g_byte_array_new();
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];

    if (!to || !mms_find(pdu, MMS_MESSAGE_ID) || !mms_find(pdu, MMS_READ_STATUS) || !mms_decode_address(to, number) ||
        bts->mmsc->outgoing_count >= MESSAGES_MAX)
        return;
    mms_put_octet_field(report, MMS_MESSAGE_TYPE, MMS_READ_ORIG_IND);
    mms_put_octet_field(report, MMS_VERSION, MMS_VERSION_1_2);
    mms_put_field(report, pdu, MMS_MESSAGE_ID);
    mms_put_field(report, pdu, MMS_TO);
    mms_put_from(report, gsm_peer_get_number(bts->peer));
    if (mms_find(pdu, MMS_DATE)) {
        mms_put_field(report, pdu, MMS_DATE);
    } else {
        mms_put_date(report);
    }
    mms_put_field(report, pdu, MMS_READ_STATUS);
    mmsc_send(bts, MMS_KIND_REPORT, number, report, 0, EXPIRY_DEFAULT_S);
}

/* ENC 6.12: an unknown PDU or major version gets M-Send.conf; the indications of the mobile have no answer. */
void gsm_bts_mmsc_handle_pdu(GSMBts *bts, const uint8_t *data, size_t length, GByteArray *answer) {
    char id[ID_BYTES];
    MmsPdu pdu;

    if (!mms_decode(data, length, &pdu)) {
        mmsc_put_send_conf(answer, &pdu, MMS_RESPONSE_FORMAT_CORRUPT, NULL);
        return;
    }
    if ((mms_get_octet(&pdu, MMS_VERSION, MMS_VERSION_1_2) & MMS_VERSION_MAJOR_MASK) != MMS_VERSION_MAJOR_1) {
        mmsc_put_send_conf(answer, &pdu, MMS_RESPONSE_UNSUPPORTED_MESSAGE, NULL);
        return;
    }
    switch (mms_get_octet(&pdu, MMS_MESSAGE_TYPE, 0)) {
        case MMS_SEND_REQ: {
            mmsc_create_id(id);
            MmsResponseStatus status = mmsc_handle_send_request(bts, &pdu, id);
            bool is_accepted = status == MMS_RESPONSE_OK || status == MMS_RESPONSE_PARTIAL_SUCCESS;
            mmsc_put_send_conf(answer, &pdu, status, is_accepted ? id : NULL);
            break;
        }
        case MMS_NOTIFYRESP_IND:
            mmsc_handle_acknowledgement(bts, &pdu, mms_get_octet(&pdu, MMS_STATUS, 0));
            break;
        case MMS_ACKNOWLEDGE_IND:
            mmsc_handle_acknowledgement(bts, &pdu, MMS_STATUS_RETRIEVED);
            break;
        case MMS_READ_REC_IND:
            mmsc_handle_read_report(bts, &pdu);
            break;
        default:
            mmsc_put_send_conf(answer, &pdu, MMS_RESPONSE_UNSUPPORTED_MESSAGE, NULL);
            break;
    }
}

/* ENC 6.3: M-Retrieve.conf with the message, or with the reason why there is none. */
void gsm_bts_mmsc_retrieve(GSMBts *bts, const char *path, GByteArray *answer) {
    static const uint8_t no_content[] = { MMS_CONTENT_TYPE, CONTENT_TYPE_MULTIPART_MIXED, 0 };
    const char *id = strrchr(path, '/');
    MmsIncoming *message;

    mms_put_octet_field(answer, MMS_MESSAGE_TYPE, MMS_RETRIEVE_CONF);
    QTAILQ_FOREACH(message, &bts->mmsc->incoming, next) {
        if (id && strcmp(message->id, id + 1) == 0) {
            mms_put_text_field(answer, MMS_TRANSACTION_ID, message->id);
            mms_put_octet_field(answer, MMS_VERSION, MMS_VERSION_1_2);
            mms_put(answer, message->data->data, message->data->len);
            return;
        }
    }
    mms_put_octet_field(answer, MMS_VERSION, MMS_VERSION_1_2);
    mms_put_date(answer);
    mms_put_octet_field(answer, MMS_RETRIEVE_STATUS, MMS_RETRIEVE_MESSAGE_NOT_FOUND);
    mms_put(answer, no_content, sizeof(no_content));
}

static void mmsc_free_relay(MmsRelay *relay) {
    if (relay->data)
        g_byte_array_unref(relay->data);
    g_free(relay);
}

static void mmsc_answer_relay(MmsRelay *relay, uint8_t result) {
    gsm_peer_send(relay->session, PEER_MMS_RESULT, &result, sizeof(result));
    gsm_peer_close(relay->session);
    mmsc_free_relay(relay);
}

static void mmsc_handle_relay_message(void *opaque, uint8_t type, const uint8_t *data, size_t length) {
    MmsRelay *relay = opaque;
    PeerMmsTransfer *transfer = &relay->transfer;

    if (type == PEER_MMS_TRANSFER && !relay->data && length == sizeof(*transfer)) {
        memcpy(transfer, data, sizeof(*transfer));
        relay->data = g_byte_array_new();
    } else if (type == PEER_MMS_DATA && relay->data) {
        mms_put(relay->data, data, length);
    } else {
        mmsc_answer_relay(relay, PEER_MMS_REFUSED);
        return;
    }
    uint32_t total = be32_to_cpu(transfer->length);
    bool is_valid = total > 0 && total <= 2 * GSM_BTS_MMS_MAX && relay->data->len <= total &&
        transfer->kind <= MMS_KIND_REPORT && memchr(transfer->sender, 0, sizeof(transfer->sender));
    if (!is_valid) {
        mmsc_answer_relay(relay, PEER_MMS_REFUSED);
        return;
    }
    if (relay->data->len < total)
        return;
    bool is_accepted = mmsc_receive(relay->bts, transfer->kind, transfer->sender, relay->data,
        MIN(be32_to_cpu(transfer->validity_s), EXPIRY_MAX_S));
    mmsc_answer_relay(relay, is_accepted ? PEER_MMS_ACCEPTED : PEER_MMS_REFUSED);
}

static void mmsc_handle_relay_closed(void *opaque) {
    mmsc_free_relay(opaque);
}

static const GSMPeerSessionOps mmsc_relay_ops = {
    .received = mmsc_handle_relay_message,
    .closed = mmsc_handle_relay_closed,
};

void gsm_bts_mmsc_handle_session(GSMBts *bts, GSMPeerSession *session) {
    MmsRelay *relay = g_new0(MmsRelay, 1);

    relay->bts = bts;
    relay->session = session;
    gsm_peer_accept(session, &mmsc_relay_ops, relay);
}

void gsm_bts_mmsc_init(GSMBts *bts) {
    bts->mmsc = g_new0(GSMBtsMmsc, 1);
    QTAILQ_INIT(&bts->mmsc->outgoing);
    QTAILQ_INIT(&bts->mmsc->incoming);
    bts->mmsc->timer = timer_new_ms(QEMU_CLOCK_VIRTUAL, mmsc_handle_timer, bts);
}

void gsm_bts_mmsc_cleanup(GSMBts *bts) {
    if (!bts->mmsc)
        return;
    while (!QTAILQ_EMPTY(&bts->mmsc->outgoing))
        mmsc_remove_outgoing(QTAILQ_FIRST(&bts->mmsc->outgoing));
    while (!QTAILQ_EMPTY(&bts->mmsc->incoming))
        mmsc_remove_incoming(bts, QTAILQ_FIRST(&bts->mmsc->incoming));
    timer_free(bts->mmsc->timer);
    g_free(bts->mmsc);
}
