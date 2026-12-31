/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/gsm-ms.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsCc GSMMsCc;
typedef struct GSMMsDtmfTone GSMMsDtmfTone;
typedef enum GSMMsCcState GSMMsCcState;
typedef enum GSMMsDtmfState GSMMsDtmfState;

#define GSM_MS_DTMF_TONES_MAX 32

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

/* 24.008 5.5.7: the tone of one digit, from START DTMF to the answer to STOP DTMF. */
enum GSMMsDtmfState {
    GSM_MS_DTMF_IDLE,
    GSM_MS_DTMF_STARTING,
    GSM_MS_DTMF_SOUNDING,
    GSM_MS_DTMF_STOPPING,
};

/* A tone lasts @duration_ms, or as long as @is_held. */
struct GSMMsDtmfTone {
    char digit;
    bool is_held;
    uint32_t duration_ms;
};

/*
 * GSMMsCc: the one call of the mobile.
 * @timer: the timer of @state: T303, T310, T313, T305 or T308.
 * @transaction: the transaction identifier of 24.007 11.2.3.1.3, allocated by the mobile for an outgoing call.
 * @is_release_repeated: T308 ran out once and RELEASE was repeated.
 * @cause: the cause of 10.5.4.11 the call ends with.
 * @clir: whether SETUP asks to withhold the own number.
 * @dtmf_timer: T336, the duration of the tone or T337, by @dtmf_state; not running while the tone is held.
 * @dtmf_tones: the @dtmf_count tones asked for; @dtmf_state is the one of the first.
 */
struct GSMMsCc {
    GSMMsCcState state;
    QEMUTimer *timer;
    uint8_t transaction;
    bool is_release_repeated;
    uint8_t cause;
    GSMMsClir clir;
    GSMMsCall call;
    GSMMsDtmfState dtmf_state;
    QEMUTimer *dtmf_timer;
    GSMMsDtmfTone dtmf_tones[GSM_MS_DTMF_TONES_MAX];
    size_t dtmf_count;
};

void gsm_ms_cc_init(GSMMs *ms);
void gsm_ms_cc_finalize(GSMMs *ms);
void gsm_ms_cc_stop(GSMMs *ms);

void gsm_ms_cc_handle_connection(GSMMs *ms, bool is_accepted);
void gsm_ms_cc_handle_speech_channel(GSMMs *ms);
void gsm_ms_cc_handle_data(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_cc_handle_released(GSMMs *ms);
