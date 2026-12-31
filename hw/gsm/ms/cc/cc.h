/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/gsm-ms.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsCc GSMMsCc;
typedef enum GSMMsCcState GSMMsCcState;

/* 24.008 5.1.2.1: the call states of the mobile, with the values of the Call State IE of 10.5.4.6. */
enum GSMMsCcState {
    GSM_MS_CC_NULL = 0,
    GSM_MS_CC_INITIATED = 1,
    GSM_MS_CC_MM_CONNECTION_PENDING = 2,
    GSM_MS_CC_PROCEEDING = 3,
    GSM_MS_CC_DELIVERED = 4,
    GSM_MS_CC_RECEIVED = 7,
    GSM_MS_CC_CONNECT_REQUEST = 8,
    GSM_MS_CC_CONFIRMED = 9,
    GSM_MS_CC_ACTIVE = 10,
    GSM_MS_CC_DISCONNECT_REQUEST = 11,
    GSM_MS_CC_RELEASE_REQUEST = 19,
};

/*
 * GSMMsCc: the one call of the mobile.
 * @timer: the timer of @state: T303, T310, T313, T305 or T308.
 * @transaction: the transaction identifier of 24.007 11.2.3.1.3, allocated by the mobile for an outgoing call.
 * @is_release_repeated: T308 ran out once and RELEASE was repeated.
 * @cause: the cause of 10.5.4.11 the call ends with.
 * @clir: whether SETUP asks to withhold the own number.
 */
struct GSMMsCc {
    GSMMsCcState state;
    QEMUTimer *timer;
    uint8_t transaction;
    bool is_release_repeated;
    uint8_t cause;
    GSMMsClir clir;
    GSMMsCall call;
};

void gsm_ms_cc_init(GSMMs *ms);
void gsm_ms_cc_finalize(GSMMs *ms);
void gsm_ms_cc_stop(GSMMs *ms);

void gsm_ms_cc_handle_connection(GSMMs *ms, bool is_accepted);
void gsm_ms_cc_handle_speech_channel(GSMMs *ms);
void gsm_ms_cc_handle_data(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_cc_handle_released(GSMMs *ms);
