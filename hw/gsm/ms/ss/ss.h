/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/ms/l2/lapdm.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsSs GSMMsSs;
typedef enum GSMMsSsState GSMMsSsState;

enum GSMMsSsState {
    GSM_MS_SS_IDLE,
    GSM_MS_SS_WAIT_CONNECTION,
    GSM_MS_SS_WAIT_NETWORK,
    GSM_MS_SS_WAIT_USER,
    GSM_MS_SS_OPEN,
};

/*
 * GSMMsSs: the one USSD transaction of 24.090 6.1, started by the mobile or by the network. It waits for the MM
 * connection, for the network to answer the mobile, for the user to answer an unstructuredSS-Request, or stays open
 * after a notification, or a result or error in FACILITY, until the network releases it.
 * @is_mobile_originated: the mobile allocated @transaction, the transaction identifier of 24.007 11.2.3.1.3.
 * @invoke_id: the invoke ID of the unstructuredSS-Request the user answers.
 * @message: the REGISTER waiting for the MM connection.
 */
struct GSMMsSs {
    GSMMsSsState state;
    bool is_mobile_originated;
    uint8_t transaction;
    uint8_t invoke_id;
    uint8_t message[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t message_length;
};

void gsm_ms_ss_reset(GSMMs *ms);
void gsm_ms_ss_stop(GSMMs *ms);
void gsm_ms_ss_handle_connection(GSMMs *ms, bool is_accepted);
void gsm_ms_ss_handle_data(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_ss_handle_released(GSMMs *ms);
