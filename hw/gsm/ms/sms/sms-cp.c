/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/* 24.007 11.2.3.1.3: the transaction identifier in the high nibble; the side that allocated it sends flag 0. */
#define CP_TI_FLAG 0x80
#define CP_TI_SHIFT 4
#define CP_TI_MASK 0x07
#define CP_HEADER_BYTES 2
#define CP_USER_DATA_LENGTH 2
#define CP_MO_TRANSACTION 0
/* 24.011 10: TR1M runs 35 to 45 s. */
#define TR1M_NS (40 * NANOSECONDS_PER_SECOND)

typedef enum CpMessage CpMessage;

/* 24.011 8.1.3: the CP message types. */
enum CpMessage {
    CP_DATA = 0x01,
    CP_ACK = 0x04,
    CP_ERROR = 0x10,
};

static void gsm_ms_cp_send(GSMMs *ms, bool is_mobile_originated, CpMessage type, const uint8_t *rpdu, size_t length) {
    uint8_t transaction = is_mobile_originated ? CP_MO_TRANSACTION : ms->sms.mt_transaction;
    uint8_t message[CP_HEADER_BYTES + 1 + GSM_MS_SMS_RPDU_MAX];
    size_t message_length = CP_HEADER_BYTES;

    message[0] = (is_mobile_originated ? 0 : CP_TI_FLAG) | (transaction << CP_TI_SHIFT) | GSM48_PD_SMS;
    message[1] = type;
    if (type == CP_DATA) {
        message[message_length++] = length;
        memcpy(&message[message_length], rpdu, length);
        message_length += length;
    }
    DEBUG_LOG(&ms->dbg, "SMS: CP %02x sent, TI %02x\n", type, message[0] >> CP_TI_SHIFT);
    gsm_lapdm_send(&ms->l2.lapdm, GSM_LAPDM_SAPI_3, message, message_length);
}

/* 24.011 5.2.1: a mobile originated message waits for an MM connection and the SAPI 3 link. */
bool gsm_ms_cp_submit(GSMMs *ms, const uint8_t *rpdu, size_t length) {
    GSMMsSms *sms = &ms->sms;

    if (sms->mo_state != GSM_MS_SMS_MO_IDLE || length > GSM_MS_SMS_RPDU_MAX)
        return false;
    memcpy(sms->rpdu, rpdu, length);
    sms->rpdu_length = length;
    sms->mo_state = GSM_MS_SMS_MO_WAIT_CONNECTION;
    timer_mod(sms->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + TR1M_NS);
    gsm_ms_mm_request_connection(ms, GSM_MS_CM_SMS);
    return true;
}

/* 24.011 5.2.2: the RP answer to a delivered message goes out on the link the network set up. */
void gsm_ms_cp_answer(GSMMs *ms, const uint8_t *rpdu, size_t length) {
    if (ms->sms.mt_state != GSM_MS_SMS_MT_WAIT_STORE)
        return;
    gsm_ms_cp_send(ms, false, CP_DATA, rpdu, length);
    ms->sms.mt_state = GSM_MS_SMS_MT_WAIT_CP_ACK;
}

static void gsm_ms_sms_end_mo(GSMMs *ms, bool is_failed) {
    ms->sms.mo_state = GSM_MS_SMS_MO_IDLE;
    timer_del(ms->sms.timer);
    gsm_ms_mm_release_connection(ms, GSM_MS_CM_SMS);
    if (is_failed)
        ms->ops->sms_sent(ms->opaque, GSM_MS_RP_CAUSE_TEMPORARY_FAILURE);
}

/* 24.011 5.2.1: the SAPI 3 link may already be up for a message the network delivers. */
void gsm_ms_sms_handle_connection(GSMMs *ms, bool is_accepted) {
    GSMMsSms *sms = &ms->sms;

    if (sms->mo_state != GSM_MS_SMS_MO_WAIT_CONNECTION)
        return;
    if (!is_accepted) {
        gsm_ms_sms_end_mo(ms, true);
        return;
    }
    sms->mo_state = GSM_MS_SMS_MO_WAIT_LINK;
    if (gsm_lapdm_is_established(&ms->l2.lapdm, GSM_LAPDM_SAPI_3)) {
        gsm_ms_sms_handle_link(ms);
    } else {
        gsm_lapdm_establish(&ms->l2.lapdm, GSM_LAPDM_SAPI_3, NULL, 0);
    }
}

void gsm_ms_sms_handle_link(GSMMs *ms) {
    GSMMsSms *sms = &ms->sms;

    if (sms->mo_state != GSM_MS_SMS_MO_WAIT_LINK)
        return;
    gsm_ms_cp_send(ms, true, CP_DATA, sms->rpdu, sms->rpdu_length);
    sms->mo_state = GSM_MS_SMS_MO_WAIT_CP_ACK;
}

/* 24.011 5.3.2: a lost link or RR connection ends only a transfer that already uses it, not one waiting for its own. */
void gsm_ms_sms_handle_link_error(GSMMs *ms) {
    GSMMsSmsMoState state = ms->sms.mo_state;

    if (state != GSM_MS_SMS_MO_IDLE && state != GSM_MS_SMS_MO_WAIT_CONNECTION)
        gsm_ms_sms_end_mo(ms, true);
}

/* 24.011 5.2.1: the RP answer of the network ends the mobile originated transaction. */
static void gsm_ms_sms_handle_mo_message(GSMMs *ms, CpMessage type, const uint8_t *rpdu, size_t length) {
    GSMMsSms *sms = &ms->sms;
    bool is_waiting_answer = sms->mo_state == GSM_MS_SMS_MO_WAIT_CP_ACK || sms->mo_state == GSM_MS_SMS_MO_WAIT_RP_ACK;

    if (!is_waiting_answer)
        return;
    switch (type) {
        case CP_DATA:
            gsm_ms_cp_send(ms, true, CP_ACK, NULL, 0);
            gsm_ms_sms_end_mo(ms, false);
            gsm_ms_rp_handle_answer(ms, rpdu, length);
            break;
        case CP_ACK:
            if (sms->mo_state == GSM_MS_SMS_MO_WAIT_CP_ACK)
                sms->mo_state = GSM_MS_SMS_MO_WAIT_RP_ACK;
            break;
        case CP_ERROR:
            gsm_ms_sms_end_mo(ms, true);
            break;
    }
}

/*
 * 24.011 5.2.2 and 5.4: a repeated CP-DATA of the message being delivered is acknowledged again; one with another
 * transaction identifier stands for the awaited final CP-ACK.
 */
static void gsm_ms_sms_handle_mt_message(
    GSMMs *ms,
    uint8_t transaction,
    CpMessage type,
    const uint8_t *rpdu,
    size_t length
) {
    GSMMsSms *sms = &ms->sms;
    bool is_current = sms->mt_state != GSM_MS_SMS_MT_IDLE && transaction == sms->mt_transaction;
    bool can_deliver = sms->mt_state == GSM_MS_SMS_MT_IDLE || sms->mt_state == GSM_MS_SMS_MT_WAIT_CP_ACK;

    switch (type) {
        case CP_DATA:
            if (is_current) {
                gsm_ms_cp_send(ms, false, CP_ACK, NULL, 0);
            } else if (can_deliver) {
                sms->mt_transaction = transaction;
                gsm_ms_cp_send(ms, false, CP_ACK, NULL, 0);
                sms->mt_state = GSM_MS_SMS_MT_WAIT_STORE;
                if (!gsm_ms_rp_handle_delivery(ms, rpdu, length))
                    sms->mt_state = GSM_MS_SMS_MT_IDLE;
            }
            break;
        case CP_ACK:
            if (is_current && sms->mt_state == GSM_MS_SMS_MT_WAIT_CP_ACK)
                sms->mt_state = GSM_MS_SMS_MT_IDLE;
            break;
        case CP_ERROR:
            if (is_current)
                sms->mt_state = GSM_MS_SMS_MT_IDLE;
            break;
    }
}

void gsm_ms_sms_handle_data(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t transaction = (message[0] >> CP_TI_SHIFT) & CP_TI_MASK;
    bool is_mobile_allocated = message[0] & CP_TI_FLAG;
    const uint8_t *rpdu = NULL;
    size_t rpdu_length = 0;

    DEBUG_LOG(&ms->dbg, "SMS: CP %02x received, TI %02x\n", message[1], message[0] >> CP_TI_SHIFT);
    if (message[1] == CP_DATA) {
        if (length <= CP_USER_DATA_LENGTH || CP_HEADER_BYTES + 1 + message[CP_USER_DATA_LENGTH] > length)
            return;
        rpdu = &message[CP_HEADER_BYTES + 1];
        rpdu_length = message[CP_USER_DATA_LENGTH];
    }
    if (is_mobile_allocated) {
        if (transaction == CP_MO_TRANSACTION)
            gsm_ms_sms_handle_mo_message(ms, message[1], rpdu, rpdu_length);
    } else {
        gsm_ms_sms_handle_mt_message(ms, transaction, message[1], rpdu, rpdu_length);
    }
}

/* 24.011 5.3.2: the release of the RR connection ends the delivery and a transfer past its MM connection. */
void gsm_ms_sms_handle_released(GSMMs *ms) {
    ms->sms.mt_state = GSM_MS_SMS_MT_IDLE;
    gsm_ms_sms_handle_link_error(ms);
}

static void gsm_ms_sms_handle_timer(void *opaque) {
    GSMMs *ms = opaque;

    DEBUG_LOG(&ms->dbg, "SMS: TR1M expired\n");
    gsm_ms_sms_end_mo(ms, true);
}

void gsm_ms_sms_init(GSMMs *ms) {
    ms->sms.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_sms_handle_timer, ms);
}

void gsm_ms_sms_finalize(GSMMs *ms) {
    timer_free(ms->sms.timer);
}

void gsm_ms_sms_reset(GSMMs *ms) {
    GSMMsSms *sms = &ms->sms;

    timer_del(sms->timer);
    *sms = (GSMMsSms) { .timer = sms->timer, .rp_reference = sms->rp_reference };
}

void gsm_ms_sms_stop(GSMMs *ms) {
    bool is_sending = ms->sms.mo_state != GSM_MS_SMS_MO_IDLE;

    gsm_ms_sms_reset(ms);
    if (is_sending)
        ms->ops->sms_sent(ms->opaque, GSM_MS_RP_CAUSE_TEMPORARY_FAILURE);
}
