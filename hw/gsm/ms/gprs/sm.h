/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsSm GSMMsSm;
typedef struct GSMMsPdpContext GSMMsPdpContext;
typedef enum GSMMsPdpState GSMMsPdpState;

#define GSM_MS_SM_CONTEXTS 4
/*
 * 24.008 9.5.1: Activate PDP Context Request with an APN of up to 100 octets (23.003 9.1) and protocol configuration
 * options with PAP and IPCP.
 */
#define GSM_MS_SM_REQUEST_MAX 300

enum GSMMsPdpState {
    GSM_MS_PDP_INACTIVE,
    GSM_MS_PDP_ACTIVATING,
    GSM_MS_PDP_ACTIVE,
    GSM_MS_PDP_DEACTIVATING,
};

/*
 * GSMMsPdpContext: an IPv4 PDP context.
 * @request: the Activate or Deactivate PDP Context Request repeated on T3380 or T3390, @request_length octets; the
 * timer of the context runs out at @deadline_ns.
 * @dns: the primary and secondary DNS servers the network gave, zero when it gave none.
 */
struct GSMMsPdpContext {
    GSMMsPdpState state;
    uint8_t nsapi;
    uint8_t ti;
    uint8_t llc_sapi;
    uint8_t address[GSM_MS_IPV4_BYTES];
    uint8_t dns[GSM_MS_DNS_SERVERS][GSM_MS_IPV4_BYTES];
    uint8_t request[GSM_MS_SM_REQUEST_MAX];
    size_t request_length;
    uint32_t attempts;
    int64_t deadline_ns;
};

/*
 * GSMMsSm:
 * @timer: the earliest T3380 or T3390 of the contexts being activated or deactivated.
 */
struct GSMMsSm {
    GSMMsPdpContext contexts[GSM_MS_SM_CONTEXTS];
    QEMUTimer *timer;
};

void gsm_ms_sm_init(GSMMs *ms);
void gsm_ms_sm_finalize(GSMMs *ms);
void gsm_ms_sm_reset(GSMMs *ms);
void gsm_ms_sm_handle_message(GSMMs *ms, const uint8_t *message, size_t length);
GSMMsPdpContext *gsm_ms_sm_find_context(GSMMs *ms, uint8_t nsapi);
