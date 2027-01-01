/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/bts/bts.h"

/* 24.011 7.2.1 and 7.2.3: the CP-User data with its length, and the cause of CP-ERROR. */
#define CP_USER_DATA_LENGTH GSM48_L3_HEADER_BYTES
#define CP_USER_DATA (CP_USER_DATA_LENGTH + 1)
#define CP_CAUSE_INVALID_MANDATORY_INFORMATION 96
#define CP_CAUSE_MESSAGE_TYPE_UNKNOWN 97

/*
 * 24.011 5.3.2.1 and 10 leave TC1N and TR1N to the network. The longest CP-DATA takes 14 SACCH blocks of a TCH, every
 * second of which is free for it: 13.4 s. TR1N starts at the CP-ACK and outlasts TR2M, 20 s at most.
 */
#define TC1N_NS (20 * NANOSECONDS_PER_SECOND)
#define TR1N_NS (30 * NANOSECONDS_PER_SECOND)
#define CP_DATA_ATTEMPTS 3

/* 23.040 9.2.3.2: TP-MMS of a TPDU to the mobile; 0 stands for more messages. */
#define TP_NO_MORE_MESSAGES 0x04

static void gsm_bts_cp_send(
    GSMBtsConnection *connection,
    uint8_t transaction_octet,
    GSMCpMessage type,
    const uint8_t *data,
    size_t length
) {
    uint8_t message[CP_USER_DATA + GSM_SMS_RPDU_MAX] = { transaction_octet | GSM48_PD_SMS, type };

    memcpy(&message[GSM48_L3_HEADER_BYTES], data, length);
    gsm_lapdm_send(connection->lapdm, GSM_LAPDM_SAPI_3, message, GSM48_L3_HEADER_BYTES + length);
}

static void gsm_bts_cp_send_error(GSMBtsConnection *connection, uint8_t transaction_octet, uint8_t cause) {
    gsm_bts_cp_send(connection, transaction_octet, GSM_CP_ERROR, &cause, sizeof(cause));
}

/* The side that allocated the transaction, here the mobile for a submission, sends flag 0 (24.007 11.2.3.1.3). */
static uint8_t gsm_bts_sms_get_transaction_octet(
    const GSMBtsConnection *connection,
    const GSMBtsSmsTransfer *transfer
) {
    bool is_mobile_originated = transfer == &connection->sms.submission;

    return (is_mobile_originated ? GSM48_TI_FLAG : 0) | (transfer->transaction << GSM48_TI_SHIFT);
}

static void gsm_bts_sms_transmit(GSMBtsConnection *connection, GSMBtsSmsTransfer *transfer) {
    uint8_t user_data[1 + GSM_SMS_RPDU_MAX] = { transfer->rpdu_length };

    memcpy(&user_data[1], transfer->rpdu, transfer->rpdu_length);
    gsm_bts_cp_send(connection, gsm_bts_sms_get_transaction_octet(connection, transfer), GSM_CP_DATA, user_data,
        1 + transfer->rpdu_length);
    transfer->state = GSM_BTS_SMS_WAIT_CP_ACK;
    transfer->attempts++;
    timer_mod(transfer->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + TC1N_NS);
}

static void gsm_bts_sms_stop(GSMBtsSmsTransfer *transfer) {
    transfer->state = GSM_BTS_SMS_IDLE;
    transfer->attempts = 0;
    timer_del(transfer->timer);
}

bool gsm_bts_sms_is_active(const GSMBtsConnection *connection) {
    return connection->sms.submission.state != GSM_BTS_SMS_IDLE || connection->sms.delivery.state != GSM_BTS_SMS_IDLE;
}

static GSMBtsSmsDelivery *gsm_bts_sms_find_waiting(const GSMBts *bts) {
    GSMBtsSmsDelivery *delivery;

    QTAILQ_FOREACH(delivery, &bts->sms_deliveries, next) {
        if (!delivery->is_sending)
            return delivery;
    }
    return NULL;
}

bool gsm_bts_sms_is_waiting(const GSMBts *bts) {
    return gsm_bts_sms_find_waiting(bts) != NULL;
}

static void gsm_bts_sms_end_delivery(GSMBts *bts, GSMBtsSmsDelivery *delivery, GSMBtsSmsResult result) {
    QTAILQ_REMOVE(&bts->sms_deliveries, delivery, next);
    if (delivery->done)
        delivery->done(delivery->opaque, result);
    g_free(delivery);
}

/* Ends the transfer to the mobile before the report, whose receiver may start the next one. */
static void gsm_bts_sms_finish_delivery(GSMBtsConnection *connection, GSMBtsSmsResult result) {
    GSMBtsSmsDelivery *delivery = connection->sms.current;

    connection->sms.current = NULL;
    gsm_bts_sms_stop(&connection->sms.delivery);
    gsm_bts_sms_end_delivery(connection->bts, delivery, result);
}

void gsm_bts_sms_deliver(
    GSMBts *bts,
    const GSMBtsSmsAddress *smsc,
    const uint8_t *tpdu,
    size_t tpdu_length,
    GSMBtsSmsDone *done,
    void *opaque
) {
    GSMBtsSmsDelivery *delivery = g_new0(GSMBtsSmsDelivery, 1);

    assert(tpdu_length <= sizeof(delivery->tpdu));
    delivery->smsc = *smsc;
    memcpy(delivery->tpdu, tpdu, tpdu_length);
    delivery->tpdu_length = tpdu_length;
    delivery->done = done;
    delivery->opaque = opaque;
    QTAILQ_INSERT_TAIL(&bts->sms_deliveries, delivery, next);
    gsm_bts_mm_request_service(bts);
}

/* A message already on its way to the mobile goes on without a report. */
void gsm_bts_sms_cancel(GSMBts *bts, void *opaque) {
    GSMBtsSmsDelivery *delivery, *next;

    QTAILQ_FOREACH_SAFE(delivery, &bts->sms_deliveries, next, next) {
        if (delivery->opaque != opaque)
            continue;
        delivery->done = NULL;
        if (!delivery->is_sending)
            gsm_bts_sms_end_delivery(bts, delivery, GSM_BTS_SMS_ABSENT);
    }
}

void gsm_bts_sms_fail_waiting(GSMBts *bts) {
    GSMBtsSmsDelivery *delivery;

    while ((delivery = gsm_bts_sms_find_waiting(bts)))
        gsm_bts_sms_end_delivery(bts, delivery, GSM_BTS_SMS_ABSENT);
}

/*
 * 24.011 7.3.1.1: RP-DATA to the mobile. Every message gets a transaction identifier other than the last one, so that
 * its CP-DATA can stand for the CP-ACK that ends the transfer before it (5.3.2.1).
 */
void gsm_bts_sms_start_delivery(GSMBtsConnection *connection) {
    GSMBts *bts = connection->bts;
    GSMBtsSmsTransfer *transfer = &connection->sms.delivery;
    GSMBtsSmsDelivery *delivery = gsm_bts_sms_find_waiting(bts);
    size_t length = 0;

    if (transfer->state != GSM_BTS_SMS_IDLE || !delivery)
        return;
    delivery->is_sending = true;
    connection->sms.current = delivery;
    if (gsm_bts_sms_is_waiting(bts))
        delivery->tpdu[0] &= ~TP_NO_MORE_MESSAGES;

    transfer->transaction = (transfer->transaction + 1) % GSM48_TI_RESERVED;
    transfer->rpdu[length++] = GSM_RP_DATA_NETWORK;
    transfer->rpdu[length++] = ++bts->rp_reference;
    transfer->rpdu[length++] = delivery->smsc.length;
    memcpy(&transfer->rpdu[length], delivery->smsc.value, delivery->smsc.length);
    length += delivery->smsc.length;
    transfer->rpdu[length++] = 0;
    transfer->rpdu[length++] = delivery->tpdu_length;
    memcpy(&transfer->rpdu[length], delivery->tpdu, delivery->tpdu_length);
    transfer->rpdu_length = length + delivery->tpdu_length;

    if (gsm_lapdm_is_established(connection->lapdm, GSM_LAPDM_SAPI_3)) {
        gsm_bts_sms_transmit(connection, transfer);
    } else {
        transfer->state = GSM_BTS_SMS_WAIT_LINK;
        gsm_lapdm_establish(connection->lapdm, GSM_LAPDM_SAPI_3, NULL, 0);
    }
}

void gsm_bts_sms_handle_link(GSMBtsConnection *connection) {
    if (connection->sms.delivery.state == GSM_BTS_SMS_WAIT_LINK)
        gsm_bts_sms_transmit(connection, &connection->sms.delivery);
}

/* 24.011 5.3.2.2: without the link of SAPI 3 both transfers end. */
void gsm_bts_sms_reset(GSMBtsConnection *connection) {
    gsm_bts_sms_stop(&connection->sms.submission);
    if (connection->sms.delivery.state != GSM_BTS_SMS_IDLE)
        gsm_bts_sms_finish_delivery(connection, GSM_BTS_SMS_ABSENT);
}

/* 24.011 7.3.3 and 7.3.4: the answer to a message or a notification of the mobile, in the same transaction. */
static void gsm_bts_rp_answer(
    GSMBtsConnection *connection,
    uint8_t reference,
    GSMRpCause cause,
    const uint8_t *report,
    size_t report_length
) {
    GSMBtsSmsTransfer *transfer = &connection->sms.submission;
    size_t length = 0;

    transfer->rpdu[length++] = cause == GSM_RP_CAUSE_NONE ? GSM_RP_ACK_NETWORK : GSM_RP_ERROR_NETWORK;
    transfer->rpdu[length++] = reference;
    if (cause != GSM_RP_CAUSE_NONE) {
        transfer->rpdu[length++] = sizeof(uint8_t);
        transfer->rpdu[length++] = cause;
    }
    if (report_length > 0) {
        transfer->rpdu[length++] = GSM_SMS_RP_USER_DATA_IEI;
        transfer->rpdu[length++] = report_length;
        memcpy(&transfer->rpdu[length], report, report_length);
        length += report_length;
    }
    transfer->rpdu_length = length;
    transfer->attempts = 0;
    gsm_bts_sms_transmit(connection, transfer);
}

/* 24.011 7.3.1.2: RP-DATA from the mobile has no originator address. */
static void gsm_bts_rp_handle_data(GSMBtsConnection *connection, const uint8_t *rpdu, size_t length) {
    uint8_t report[GSM_BTS_SUBMIT_REPORT_BYTES];
    size_t report_length = 0;
    GSMBtsSmsAddress smsc;
    size_t offset = GSM_SMS_RP_FIELDS;
    uint8_t reference = rpdu[GSM_SMS_RP_REFERENCE];
    bool is_valid = offset + 1 < length && rpdu[offset] == 0;

    offset++;
    is_valid = is_valid && rpdu[offset] >= GSM_SMS_RP_ADDRESS_MIN && rpdu[offset] <= GSM_SMS_RP_ADDRESS_MAX &&
        offset + 1 + rpdu[offset] < length;
    if (!is_valid) {
        gsm_bts_rp_answer(connection, reference, GSM_RP_CAUSE_INVALID_MANDATORY_INFORMATION, NULL, 0);
        return;
    }
    smsc.length = rpdu[offset];
    memcpy(smsc.value, &rpdu[offset + 1], smsc.length);
    offset += 1 + smsc.length;

    const uint8_t *tpdu = &rpdu[offset + 1];
    size_t tpdu_length = rpdu[offset];
    if (tpdu_length == 0 || offset + 1 + tpdu_length > length) {
        gsm_bts_rp_answer(connection, reference, GSM_RP_CAUSE_INVALID_MANDATORY_INFORMATION, NULL, 0);
        return;
    }
    if (gsm_bts_services_is_message_barred(connection->bts)) {
        gsm_bts_rp_answer(connection, reference, GSM_RP_CAUSE_CALL_BARRED, NULL, 0);
        return;
    }
    GSMRpCause cause = gsm_bts_smsc_submit(connection->bts, &smsc, tpdu, tpdu_length, report, &report_length);
    gsm_bts_rp_answer(connection, reference, cause, report, report_length);
}

/* 24.011 9.3: a message without a reference and an RP-ERROR are ignored, an unknown one gets RP-ERROR. */
static void gsm_bts_rp_handle_submission(GSMBtsConnection *connection, const uint8_t *rpdu, size_t length) {
    if (length < GSM_SMS_RP_FIELDS) {
        gsm_bts_sms_stop(&connection->sms.submission);
        return;
    }
    switch (rpdu[0] & GSM_SMS_RP_MTI_MASK) {
        case GSM_RP_DATA_MS:
            gsm_bts_rp_handle_data(connection, rpdu, length);
            break;
        case GSM_RP_SMMA:
            gsm_bts_rp_answer(connection, rpdu[GSM_SMS_RP_REFERENCE], GSM_RP_CAUSE_NONE, NULL, 0);
            gsm_bts_smsc_alert(connection->bts);
            break;
        case GSM_RP_ERROR_MS:
            gsm_bts_sms_stop(&connection->sms.submission);
            break;
        default:
            gsm_bts_rp_answer(connection, rpdu[GSM_SMS_RP_REFERENCE], GSM_RP_CAUSE_MESSAGE_TYPE_UNKNOWN, NULL, 0);
            break;
    }
}

/* 24.011 9.3.4: an RP-ERROR without a cause counts as cause 111. */
static GSMBtsSmsResult gsm_bts_rp_decode_result(const uint8_t *rpdu, size_t length) {
    if ((rpdu[0] & GSM_SMS_RP_MTI_MASK) == GSM_RP_ACK_MS)
        return GSM_BTS_SMS_DELIVERED;

    bool has_cause = length > GSM_SMS_RP_FIELDS + 1 && rpdu[GSM_SMS_RP_FIELDS] > 0;
    uint8_t cause = has_cause ? rpdu[GSM_SMS_RP_FIELDS + 1] & GSM_SMS_RP_CAUSE_VALUE_MASK : GSM_RP_CAUSE_PROTOCOL_ERROR;
    return cause == GSM_RP_CAUSE_MEMORY_CAPACITY_EXCEEDED ? GSM_BTS_SMS_MEMORY_FULL : GSM_BTS_SMS_REJECTED;
}

/*
 * 24.011 5.3.2.1: the CP-DATA of the mobile starts a transfer and may stand for the CP-ACK of the last one; the same
 * transaction again repeats a CP-DATA whose CP-ACK was lost.
 */
static void gsm_bts_sms_handle_submission(
    GSMBtsConnection *connection,
    uint8_t transaction,
    uint8_t type,
    const uint8_t *rpdu,
    size_t length
) {
    GSMBtsSmsTransfer *transfer = &connection->sms.submission;
    bool is_current = transfer->state != GSM_BTS_SMS_IDLE && transaction == transfer->transaction;

    switch (type) {
        case GSM_CP_DATA:
            if (!is_current)
                transfer->transaction = transaction;
            gsm_bts_cp_send(connection, gsm_bts_sms_get_transaction_octet(connection, transfer), GSM_CP_ACK, NULL, 0);
            if (!is_current)
                gsm_bts_rp_handle_submission(connection, rpdu, length);
            break;
        case GSM_CP_ACK:
        case GSM_CP_ERROR:
            if (is_current)
                gsm_bts_sms_stop(transfer);
            break;
    }
}

/* 24.011 5.3.2.1: the CP-DATA with the answer may stand for a lost CP-ACK. */
static void gsm_bts_sms_handle_delivery(
    GSMBtsConnection *connection,
    uint8_t transaction,
    uint8_t type,
    const uint8_t *rpdu,
    size_t length
) {
    GSMBtsSmsTransfer *transfer = &connection->sms.delivery;
    uint8_t transaction_octet = transaction << GSM48_TI_SHIFT;
    bool is_current = transfer->state != GSM_BTS_SMS_IDLE && transaction == transfer->transaction;

    if (type == GSM_CP_DATA)
        gsm_bts_cp_send(connection, transaction_octet, GSM_CP_ACK, NULL, 0);
    if (!is_current)
        return;
    switch (type) {
        case GSM_CP_DATA:
            if (length >= GSM_SMS_RP_FIELDS && rpdu[GSM_SMS_RP_REFERENCE] == transfer->rpdu[GSM_SMS_RP_REFERENCE])
                gsm_bts_sms_finish_delivery(connection, gsm_bts_rp_decode_result(rpdu, length));
            break;
        case GSM_CP_ACK:
            if (transfer->state == GSM_BTS_SMS_WAIT_CP_ACK) {
                transfer->state = GSM_BTS_SMS_WAIT_RP_ACK;
                timer_mod(transfer->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + TR1N_NS);
            }
            break;
        case GSM_CP_ERROR:
            gsm_bts_sms_finish_delivery(connection, GSM_BTS_SMS_ABSENT);
            break;
    }
}

void gsm_bts_sms_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    uint8_t transaction = (message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK;
    uint8_t answer_octet = (message[0] & ~GSM48_PD_MASK) ^ GSM48_TI_FLAG;
    bool is_submission = !(message[0] & GSM48_TI_FLAG);
    uint8_t type = message[GSM48_MESSAGE_TYPE_OFFSET];
    const uint8_t *rpdu = NULL;
    size_t rpdu_length = 0;

    if (type != GSM_CP_DATA && type != GSM_CP_ACK && type != GSM_CP_ERROR) {
        gsm_bts_cp_send_error(connection, answer_octet, CP_CAUSE_MESSAGE_TYPE_UNKNOWN);
        return;
    }
    if (type == GSM_CP_DATA) {
        if (length <= CP_USER_DATA_LENGTH || CP_USER_DATA + message[CP_USER_DATA_LENGTH] > length) {
            gsm_bts_cp_send_error(connection, answer_octet, CP_CAUSE_INVALID_MANDATORY_INFORMATION);
            return;
        }
        rpdu = &message[CP_USER_DATA];
        rpdu_length = message[CP_USER_DATA_LENGTH];
    }
    if (is_submission) {
        gsm_bts_sms_handle_submission(connection, transaction, type, rpdu, rpdu_length);
    } else {
        gsm_bts_sms_handle_delivery(connection, transaction, type, rpdu, rpdu_length);
    }
}

static void gsm_bts_sms_handle_submission_timer(void *opaque) {
    GSMBtsConnection *connection = opaque;
    GSMBtsSmsTransfer *transfer = &connection->sms.submission;

    if (transfer->attempts < CP_DATA_ATTEMPTS) {
        gsm_bts_sms_transmit(connection, transfer);
        return;
    }
    gsm_bts_sms_stop(transfer);
    gsm_bts_mm_run_services(connection);
}

static void gsm_bts_sms_handle_delivery_timer(void *opaque) {
    GSMBtsConnection *connection = opaque;
    GSMBtsSmsTransfer *transfer = &connection->sms.delivery;

    if (transfer->state == GSM_BTS_SMS_WAIT_CP_ACK && transfer->attempts < CP_DATA_ATTEMPTS) {
        gsm_bts_sms_transmit(connection, transfer);
        return;
    }
    gsm_bts_sms_finish_delivery(connection, GSM_BTS_SMS_ABSENT);
    gsm_bts_mm_run_services(connection);
}

void gsm_bts_sms_init(GSMBtsConnection *connection) {
    GSMBtsSms *sms = &connection->sms;

    sms->submission.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_sms_handle_submission_timer, connection);
    sms->delivery.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_sms_handle_delivery_timer, connection);
}

void gsm_bts_sms_cleanup(GSMBtsConnection *connection) {
    timer_free(connection->sms.submission.timer);
    timer_free(connection->sms.delivery.timer);
}
