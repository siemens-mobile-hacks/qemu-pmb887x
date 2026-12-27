/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsSms GSMMsSms;
typedef enum GSMMsSmsMoState GSMMsSmsMoState;
typedef enum GSMMsSmsMtState GSMMsSmsMtState;

/* 24.011 8.1.4.1: CP-User data, an LV of up to 249 octets, holds an RPDU of up to 248. */
#define GSM_MS_SMS_RPDU_MAX 248

enum GSMMsSmsMoState {
    GSM_MS_SMS_MO_IDLE,
    GSM_MS_SMS_MO_WAIT_CONNECTION,
    GSM_MS_SMS_MO_WAIT_LINK,
    GSM_MS_SMS_MO_WAIT_CP_ACK,
    GSM_MS_SMS_MO_WAIT_RP_ACK,
};

enum GSMMsSmsMtState {
    GSM_MS_SMS_MT_IDLE,
    GSM_MS_SMS_MT_WAIT_STORE,
    GSM_MS_SMS_MT_WAIT_CP_ACK,
};

/*
 * GSMMsSms: one mobile originated and one mobile terminated short message transaction, which 24.011 5.2 lets run
 * at the same time. The mobile allocates transaction identifier 0 to the messages it sends.
 * @timer: TR1M of 24.011 10, from the request of the MM connection to the RP answer.
 * @rpdu: the RP-DATA waiting for the MM connection and the SAPI 3 link.
 * @rp_reference: the RP message reference of the next RP-DATA the mobile sends.
 * @mt_transaction: the transaction identifier the network allocated to the message being delivered.
 * @mt_reference: the RP message reference of the RP-DATA being delivered.
 */
struct GSMMsSms {
    QEMUTimer *timer;
    GSMMsSmsMoState mo_state;
    uint8_t rpdu[GSM_MS_SMS_RPDU_MAX];
    size_t rpdu_length;
    uint8_t rp_reference;

    GSMMsSmsMtState mt_state;
    uint8_t mt_transaction;
    uint8_t mt_reference;
};

void gsm_ms_sms_init(GSMMs *ms);
void gsm_ms_sms_finalize(GSMMs *ms);
void gsm_ms_sms_reset(GSMMs *ms);
void gsm_ms_sms_stop(GSMMs *ms);

/* sms-cp.c */
bool gsm_ms_cp_submit(GSMMs *ms, const uint8_t *rpdu, size_t length);
void gsm_ms_cp_answer(GSMMs *ms, const uint8_t *rpdu, size_t length);
void gsm_ms_sms_handle_connection(GSMMs *ms, bool is_accepted);
void gsm_ms_sms_handle_link(GSMMs *ms);
void gsm_ms_sms_handle_link_error(GSMMs *ms);
void gsm_ms_sms_handle_data(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_sms_handle_released(GSMMs *ms);

/* sms-rp.c */
void gsm_ms_rp_handle_answer(GSMMs *ms, const uint8_t *rpdu, size_t length);
bool gsm_ms_rp_handle_delivery(GSMMs *ms, const uint8_t *rpdu, size_t length);
