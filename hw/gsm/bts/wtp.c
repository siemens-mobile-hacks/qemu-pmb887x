/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/queue.h"
#include "hw/gsm/bts/bts.h"

/* The responder of the Wireless Transaction Protocol with segmentation (WAP-224). */

/* WAP-224 8.2 and 8.3: the flags of the first octet and the PDU type between them. */
#define WTP_CONTINUE 0x80
#define WTP_TYPE_SHIFT 3
#define WTP_TYPE_MASK 0x0F
#define WTP_GROUP_TRAILER 0x04
#define WTP_TRANSMISSION_TRAILER 0x02
#define WTP_NO_SEGMENTATION (WTP_GROUP_TRAILER | WTP_TRANSMISSION_TRAILER)
#define WTP_RETRANSMITTED 0x01
#define WTP_TID_VERIFY 0x04
#define WTP_ABORT_TYPE_MASK 0x07
#define WTP_ABORT_USER 1
#define WTP_RESPONDER 0x8000
#define WTP_HEADER_BYTES 3
#define WTP_VERSION_MASK 0xC0
#define WTP_TID_NEW 0x20
#define WTP_CLASS_MASK 0x03

/* 8.4.1 and 8.4.5. */
#define TPI_LONG 0x04
#define TPI_SHORT_LENGTH_MASK 0x03
#define TPI_TYPE_SHIFT 3
#define TPI_TYPE_MASK 0x0F
#define TPI_PSN 3
#define TPI_PSN_BYTES 2

/* 8.5: concatenated PDUs follow a zero octet, each with a length of 7 or 15 bits. */
#define WTP_CONCATENATED 0
#define WTP_LENGTH_LONG 0x80

/* Appendix A, bearers with IP; B.1 adds the time that the segments take. */
#define HOLD_ON_MS 2000
#define RETRY_MS 7000
#define RETRY_SEGMENT_MS 1000
#define WAIT_MS 40000
#define RETRIES_MAX 8

#define SEGMENTS_MAX 256
#define SEGMENT_BYTES 1400
#define GROUP_SEGMENTS 3
#define TRANSACTIONS_MAX 32

typedef enum WtpPdu WtpPdu;
typedef enum WtpAbortReason WtpAbortReason;
typedef enum WtpState WtpState;

enum WtpPdu {
    WTP_INVOKE = 1,
    WTP_RESULT = 2,
    WTP_ACK = 3,
    WTP_ABORT = 4,
    WTP_SEGMENTED_INVOKE = 5,
    WTP_SEGMENTED_RESULT = 6,
    WTP_NEGATIVE_ACK = 7,
};

/* 8.3.4.1. */
enum WtpAbortReason {
    WTP_PROTOCOL_ERROR = 0x01,
    WTP_NOT_IMPLEMENTED_SEGMENTATION = 0x04,
    WTP_VERSION_ONE = 0x06,
    WTP_NO_RESPONSE = 0x08,
    WTP_MESSAGE_TOO_LARGE = 0x09,
};

/* The states of 9.6 and the reassembly of 7.14 before them; a finished transaction catches late copies of its PDUs. */
enum WtpState {
    WTP_RECEIVING,
    WTP_VERIFYING,
    WTP_RESULT_WAIT,
    WTP_RESULT_RESPONSE_WAIT,
    WTP_FINISHED,
};

/*
 * GSMBtsWtpTransaction: a transaction that the mobile started.
 * @segments: the parts of the invoke message by sequence number.
 * @group_end: the trailer of the group being received, -1 between the groups.
 * @is_last_group: this group ends the message.
 * @sent_group: the first segment of the result that is not acknowledged.
 */
struct GSMBtsWtpTransaction {
    GSMBts *bts;
    GSMBtsUdpFlow flow;
    uint16_t tid;
    GSMBtsWtpClass class;
    WtpState state;
    bool can_segment;
    GByteArray *segments[SEGMENTS_MAX];
    int group_end;
    bool is_last_group;
    bool has_acknowledged;
    GByteArray *result;
    size_t sent_group;
    unsigned retries;
    QEMUTimer *timer;
    QTAILQ_ENTRY(GSMBtsWtpTransaction) next;
};

struct GSMBtsWtp {
    QTAILQ_HEAD(, GSMBtsWtpTransaction) transactions;
    size_t count;
};

static void wtp_put_header(GSMBtsWtpTransaction *transaction, WtpPdu type, uint8_t flags, uint8_t *pdu) {
    pdu[0] = (type << WTP_TYPE_SHIFT) | flags;
    stw_be_p(&pdu[1], transaction->tid | WTP_RESPONDER);
}

static void wtp_start_timer(GSMBtsWtpTransaction *transaction, int64_t time_ms) {
    timer_mod(transaction->timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + time_ms);
}

static void wtp_clear_segments(GSMBtsWtpTransaction *transaction) {
    for (size_t i = 0; i < SEGMENTS_MAX; i++)
        g_clear_pointer(&transaction->segments[i], g_byte_array_unref);
}

static void wtp_free(GSMBtsWtpTransaction *transaction) {
    GSMBtsWtp *wtp = transaction->bts->wtp;

    QTAILQ_REMOVE(&wtp->transactions, transaction, next);
    wtp->count--;
    wtp_clear_segments(transaction);
    if (transaction->result)
        g_byte_array_unref(transaction->result);
    timer_free(transaction->timer);
    g_free(transaction);
}

static void wtp_finish(GSMBtsWtpTransaction *transaction) {
    transaction->state = WTP_FINISHED;
    wtp_clear_segments(transaction);
    wtp_start_timer(transaction, WAIT_MS);
}

static void wtp_send_abort(GSMBtsWtpTransaction *transaction, uint8_t type, uint8_t reason) {
    uint8_t pdu[WTP_HEADER_BYTES + 1];

    wtp_put_header(transaction, WTP_ABORT, type, pdu);
    pdu[WTP_HEADER_BYTES] = reason;
    gsm_bts_nat_send_udp(transaction->bts, &transaction->flow, pdu, sizeof(pdu));
}

/* The user hears about the end of a transaction that it still works on. */
static void wtp_lose(GSMBtsWtpTransaction *transaction) {
    bool is_user_waiting = transaction->state == WTP_RESULT_WAIT;

    wtp_finish(transaction);
    if (is_user_waiting)
        gsm_bts_wsp_handle_abort(transaction);
}

static void wtp_abort(GSMBtsWtpTransaction *transaction, WtpAbortReason reason) {
    wtp_send_abort(transaction, 0, reason);
    wtp_lose(transaction);
}

static void wtp_send_ack(GSMBtsWtpTransaction *transaction, uint8_t flags) {
    uint8_t pdu[WTP_HEADER_BYTES];

    wtp_put_header(transaction, WTP_ACK, flags, pdu);
    gsm_bts_nat_send_udp(transaction->bts, &transaction->flow, pdu, sizeof(pdu));
}

static void wtp_send_group_ack(GSMBtsWtpTransaction *transaction, uint8_t number) {
    uint8_t pdu[WTP_HEADER_BYTES + TPI_PSN_BYTES];

    wtp_put_header(transaction, WTP_ACK, WTP_CONTINUE, pdu);
    pdu[WTP_HEADER_BYTES] = (TPI_PSN << TPI_TYPE_SHIFT) | 1;
    pdu[WTP_HEADER_BYTES + 1] = number;
    gsm_bts_nat_send_udp(transaction->bts, &transaction->flow, pdu, sizeof(pdu));
}

static size_t wtp_get_segment_count(const GSMBtsWtpTransaction *transaction) {
    return MAX(DIV_ROUND_UP(transaction->result->len, SEGMENT_BYTES), 1);
}

static size_t wtp_get_group_end(const GSMBtsWtpTransaction *transaction) {
    return MIN(transaction->sent_group + GROUP_SEGMENTS, wtp_get_segment_count(transaction)) - 1;
}

/* 7.14.2: the first segment is a Result, whose sequence number is implied. */
static void wtp_send_segment(GSMBtsWtpTransaction *transaction, size_t number, uint8_t flags) {
    uint8_t pdu[WTP_HEADER_BYTES + 1 + SEGMENT_BYTES];
    size_t offset = number * SEGMENT_BYTES;
    size_t length = MIN(transaction->result->len - offset, SEGMENT_BYTES);
    size_t header = WTP_HEADER_BYTES;

    if (!transaction->can_segment) {
        flags |= WTP_NO_SEGMENTATION;
    } else if (number == wtp_get_segment_count(transaction) - 1) {
        flags |= WTP_TRANSMISSION_TRAILER;
    } else if (number == wtp_get_group_end(transaction)) {
        flags |= WTP_GROUP_TRAILER;
    }
    wtp_put_header(transaction, number == 0 ? WTP_RESULT : WTP_SEGMENTED_RESULT, flags, pdu);
    if (number > 0)
        pdu[header++] = number;
    memcpy(&pdu[header], &transaction->result->data[offset], length);
    gsm_bts_nat_send_udp(transaction->bts, &transaction->flow, pdu, header + length);
}

static void wtp_start_retry_timer(GSMBtsWtpTransaction *transaction) {
    size_t segments = wtp_get_group_end(transaction) - transaction->sent_group + 1;

    wtp_start_timer(transaction, RETRY_MS + segments * RETRY_SEGMENT_MS);
}

static void wtp_send_group(GSMBtsWtpTransaction *transaction, uint8_t flags) {
    size_t end = wtp_get_group_end(transaction);

    for (size_t i = transaction->sent_group; i <= end; i++)
        wtp_send_segment(transaction, i, flags);
    wtp_start_retry_timer(transaction);
}

static void wtp_handle_timer(void *opaque) {
    GSMBtsWtpTransaction *transaction = opaque;

    switch (transaction->state) {
        case WTP_RECEIVING:
        case WTP_VERIFYING:
            wtp_abort(transaction, WTP_NO_RESPONSE);
            break;
        case WTP_RESULT_WAIT:
            transaction->has_acknowledged = true;
            wtp_send_ack(transaction, 0);
            break;
        case WTP_RESULT_RESPONSE_WAIT:
            if (transaction->retries++ == RETRIES_MAX) {
                wtp_finish(transaction);
                break;
            }
            wtp_send_segment(transaction, wtp_get_group_end(transaction), WTP_RETRANSMITTED);
            wtp_start_retry_timer(transaction);
            break;
        case WTP_FINISHED:
            wtp_free(transaction);
            break;
    }
}

/* The whole invoke message is there; the user answers a class 2 transaction now or later. */
static void wtp_deliver(GSMBtsWtpTransaction *transaction) {
    g_autoptr(GByteArray) message = g_byte_array_new();

    for (size_t i = 0; i < SEGMENTS_MAX && transaction->segments[i]; i++)
        g_byte_array_append(message, transaction->segments[i]->data, transaction->segments[i]->len);
    wtp_clear_segments(transaction);
    if (transaction->class == GSM_BTS_WTP_CLASS_2) {
        transaction->state = WTP_RESULT_WAIT;
        wtp_start_timer(transaction, HOLD_ON_MS);
    } else {
        wtp_finish(transaction);
        if (transaction->class == GSM_BTS_WTP_CLASS_1) {
            transaction->has_acknowledged = true;
            wtp_send_ack(transaction, 0);
        }
    }
    gsm_bts_wsp_handle_invoke(transaction, &transaction->flow, transaction->class, message->data, message->len);
}

/* 7.14.3 and 7.14.4: a group is acknowledged once it is whole, and its missing segments are asked for. */
static void wtp_check_group(GSMBtsWtpTransaction *transaction, bool is_trailer) {
    uint8_t pdu[WTP_HEADER_BYTES + 1 + SEGMENTS_MAX];
    size_t missing = 0;

    if (transaction->group_end < 0)
        return;
    for (int i = 0; i <= transaction->group_end; i++) {
        if (!transaction->segments[i])
            pdu[WTP_HEADER_BYTES + 1 + missing++] = i;
    }
    if (missing > 0) {
        if (!is_trailer)
            return;
        wtp_put_header(transaction, WTP_NEGATIVE_ACK, 0, pdu);
        pdu[WTP_HEADER_BYTES] = missing;
        gsm_bts_nat_send_udp(transaction->bts, &transaction->flow, pdu, WTP_HEADER_BYTES + 1 + missing);
        return;
    }
    if (transaction->group_end > 0 || !transaction->is_last_group)
        wtp_send_group_ack(transaction, transaction->group_end);
    transaction->group_end = -1;
    if (transaction->is_last_group)
        wtp_deliver(transaction);
}

static void wtp_keep_segment(GSMBtsWtpTransaction *transaction, uint8_t number, const uint8_t *data, size_t length) {
    if (transaction->segments[number])
        return;
    transaction->segments[number] = g_byte_array_new();
    g_byte_array_append(transaction->segments[number], data, length);
}

static void wtp_store_segment(
    GSMBtsWtpTransaction *transaction,
    uint8_t number,
    uint8_t flags,
    const uint8_t *data,
    size_t length
) {
    bool is_trailer = flags & (WTP_GROUP_TRAILER | WTP_TRANSMISSION_TRAILER);

    wtp_start_timer(transaction, WAIT_MS);
    wtp_keep_segment(transaction, number, data, length);
    if (is_trailer) {
        transaction->group_end = number;
        transaction->is_last_group = flags & WTP_TRANSMISSION_TRAILER;
    }
    wtp_check_group(transaction, is_trailer);
}

static GSMBtsWtpTransaction *wtp_find(GSMBts *bts, const GSMBtsUdpFlow *flow, uint16_t tid) {
    GSMBtsWtpTransaction *transaction;

    QTAILQ_FOREACH(transaction, &bts->wtp->transactions, next) {
        if (transaction->tid == tid && gsm_bts_udp_flow_is_equal(&transaction->flow, flow))
            return transaction;
    }
    return NULL;
}

/* 9.6: a copy of the invoke message gets again what the mobile may have missed. */
static void wtp_handle_repeated_invoke(GSMBtsWtpTransaction *transaction, bool is_retransmitted) {
    if (!is_retransmitted)
        return;
    if (transaction->state == WTP_VERIFYING) {
        wtp_send_ack(transaction, WTP_TID_VERIFY);
    } else if (transaction->has_acknowledged) {
        wtp_send_ack(transaction, 0);
    }
}

/* 7.8.2.2 and 7.8.2.4: the past transactions tell a new invoke from a copy, unless the mobile starts its count anew. */
static void wtp_handle_invoke(
    GSMBts *bts,
    const GSMBtsUdpFlow *flow,
    uint16_t tid,
    uint8_t flags,
    uint8_t class_octet,
    const uint8_t *data,
    size_t length
) {
    GSMBtsWtpTransaction *transaction = wtp_find(bts, flow, tid);

    bool is_first_segment_again = transaction && transaction->state == WTP_RECEIVING;
    if (transaction && !is_first_segment_again) {
        wtp_handle_repeated_invoke(transaction, flags & WTP_RETRANSMITTED);
        return;
    }
    if (!transaction) {
        if (bts->wtp->count == TRANSACTIONS_MAX) {
            GSMBtsWtpTransaction *oldest = QTAILQ_FIRST(&bts->wtp->transactions);
            wtp_lose(oldest);
            wtp_free(oldest);
        }
        transaction = g_new0(GSMBtsWtpTransaction, 1);
        transaction->bts = bts;
        transaction->flow = *flow;
        transaction->tid = tid;
        transaction->class = class_octet & WTP_CLASS_MASK;
        transaction->can_segment = (flags & WTP_NO_SEGMENTATION) != WTP_NO_SEGMENTATION;
        transaction->group_end = -1;
        transaction->timer = timer_new_ms(QEMU_CLOCK_VIRTUAL, wtp_handle_timer, transaction);
        QTAILQ_INSERT_TAIL(&bts->wtp->transactions, transaction, next);
        bts->wtp->count++;
    }
    if (class_octet & WTP_VERSION_MASK) {
        wtp_abort(transaction, WTP_VERSION_ONE);
        return;
    }
    bool is_verified = (class_octet & WTP_TID_NEW) && transaction->class != GSM_BTS_WTP_CLASS_0 &&
        (flags & WTP_TRANSMISSION_TRAILER);
    if (is_verified) {
        wtp_keep_segment(transaction, 0, data, length);
        transaction->state = WTP_VERIFYING;
        wtp_start_timer(transaction, WAIT_MS);
        wtp_send_ack(transaction, WTP_TID_VERIFY);
        return;
    }
    wtp_store_segment(transaction, 0, flags, data, length);
}

static void wtp_handle_ack(GSMBtsWtpTransaction *transaction, uint8_t flags, int number) {
    if (flags & WTP_TID_VERIFY) {
        if (transaction->state == WTP_VERIFYING)
            wtp_deliver(transaction);
        return;
    }
    if (transaction->state != WTP_RESULT_RESPONSE_WAIT)
        return;
    size_t end = wtp_get_group_end(transaction);
    bool is_last_group = end == wtp_get_segment_count(transaction) - 1;
    if (number != end && !(number < 0 && is_last_group))
        return;
    if (is_last_group) {
        wtp_finish(transaction);
        return;
    }
    transaction->sent_group = end + 1;
    transaction->retries = 0;
    wtp_send_group(transaction, 0);
}

static void wtp_handle_negative_ack(GSMBtsWtpTransaction *transaction, const uint8_t *data, size_t length) {
    if (transaction->state != WTP_RESULT_RESPONSE_WAIT || length < 1 || data[0] > length - 1)
        return;
    if (data[0] == 0) {
        wtp_send_group(transaction, WTP_RETRANSMITTED);
        return;
    }
    for (size_t i = 1; i <= data[0]; i++) {
        if (data[i] >= transaction->sent_group && data[i] <= wtp_get_group_end(transaction))
            wtp_send_segment(transaction, data[i], WTP_RETRANSMITTED);
    }
    wtp_start_retry_timer(transaction);
}

/* 8.4.1: takes the items after the fixed header off; the only one of interest is the sequence number. */
static bool wtp_skip_items(const uint8_t **data, size_t *length, int *number) {
    bool has_more = true;

    while (has_more) {
        if (*length < 2)
            return false;
        uint8_t first = (*data)[0];
        size_t header = first & TPI_LONG ? 2 : 1;
        size_t item_length = first & TPI_LONG ? (*data)[1] : first & TPI_SHORT_LENGTH_MASK;
        if (header + item_length > *length)
            return false;
        if (((first >> TPI_TYPE_SHIFT) & TPI_TYPE_MASK) == TPI_PSN && item_length == 1)
            *number = (*data)[header];
        has_more = first & WTP_CONTINUE;
        *data += header + item_length;
        *length -= header + item_length;
    }
    return true;
}

static size_t wtp_get_fixed_length(WtpPdu type) {
    return type == WTP_INVOKE || type == WTP_ABORT || type == WTP_SEGMENTED_INVOKE ? 1 : 0;
}

static void wtp_handle_pdu(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *pdu, size_t length) {
    int number = -1;

    if (length < WTP_HEADER_BYTES)
        return;
    WtpPdu type = (pdu[0] >> WTP_TYPE_SHIFT) & WTP_TYPE_MASK;
    uint8_t flags = pdu[0] & (WTP_NO_SEGMENTATION | WTP_RETRANSMITTED);
    uint16_t tid = lduw_be_p(&pdu[1]);
    size_t fixed_length = wtp_get_fixed_length(type);
    if ((tid & WTP_RESPONDER) || length < WTP_HEADER_BYTES + fixed_length)
        return;
    const uint8_t *fixed = &pdu[WTP_HEADER_BYTES];
    const uint8_t *data = &fixed[fixed_length];
    size_t data_length = length - WTP_HEADER_BYTES - fixed_length;
    if ((pdu[0] & WTP_CONTINUE) && !wtp_skip_items(&data, &data_length, &number))
        return;

    if (type == WTP_INVOKE) {
        wtp_handle_invoke(bts, flow, tid, flags, fixed[0], data, data_length);
        return;
    }
    GSMBtsWtpTransaction *transaction = wtp_find(bts, flow, tid);
    if (!transaction)
        return;
    switch (type) {
        case WTP_SEGMENTED_INVOKE:
            if (transaction->state == WTP_RECEIVING) {
                wtp_store_segment(transaction, fixed[0], flags, data, data_length);
            } else if (flags & WTP_NO_SEGMENTATION) {
                wtp_send_group_ack(transaction, fixed[0]);
            }
            break;
        case WTP_ACK:
            wtp_handle_ack(transaction, flags, number);
            break;
        case WTP_NEGATIVE_ACK:
            wtp_handle_negative_ack(transaction, data, data_length);
            break;
        case WTP_ABORT:
            wtp_lose(transaction);
            break;
        default:
            wtp_abort(transaction, WTP_PROTOCOL_ERROR);
            break;
    }
}

void gsm_bts_wtp_handle_datagram(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *data, size_t length) {
    size_t offset = 1;

    if (length == 0)
        return;
    if (data[0] != WTP_CONCATENATED) {
        wtp_handle_pdu(bts, flow, data, length);
        return;
    }
    while (offset < length) {
        size_t pdu_length = data[offset++];
        if (pdu_length & WTP_LENGTH_LONG) {
            if (offset == length)
                return;
            pdu_length = ((pdu_length & ~WTP_LENGTH_LONG) << 8) | data[offset++];
        }
        if (pdu_length > length - offset)
            return;
        wtp_handle_pdu(bts, flow, &data[offset], pdu_length);
        offset += pdu_length;
    }
}

GSMBts *gsm_bts_wtp_get_bts(const GSMBtsWtpTransaction *transaction) {
    return transaction->bts;
}

void gsm_bts_wtp_send_result(GSMBtsWtpTransaction *transaction, const GByteArray *result) {
    size_t size_max = transaction->can_segment ? SEGMENTS_MAX * SEGMENT_BYTES : SEGMENT_BYTES;

    transaction->state = WTP_RESULT_RESPONSE_WAIT;
    if (result->len > size_max) {
        wtp_abort(transaction, transaction->can_segment ? WTP_MESSAGE_TOO_LARGE : WTP_NOT_IMPLEMENTED_SEGMENTATION);
        return;
    }
    transaction->result = g_byte_array_sized_new(result->len);
    g_byte_array_append(transaction->result, result->data, result->len);
    wtp_send_group(transaction, 0);
}

void gsm_bts_wtp_abort(GSMBtsWtpTransaction *transaction, uint8_t reason) {
    wtp_send_abort(transaction, WTP_ABORT_USER, reason);
    wtp_finish(transaction);
}

void gsm_bts_wtp_init(GSMBts *bts) {
    bts->wtp = g_new0(GSMBtsWtp, 1);
    QTAILQ_INIT(&bts->wtp->transactions);
}

void gsm_bts_wtp_cleanup(GSMBts *bts) {
    if (!bts->wtp)
        return;
    while (!QTAILQ_EMPTY(&bts->wtp->transactions))
        wtp_free(QTAILQ_FIRST(&bts->wtp->transactions));
    g_free(bts->wtp);
}
