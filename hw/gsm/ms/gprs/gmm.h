/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/gsm-ms.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsGmm GSMMsGmm;
typedef enum GSMMsGmmState GSMMsGmmState;

enum GSMMsGmmState {
    GSM_MS_GMM_DEREGISTERED,
    GSM_MS_GMM_ATTEMPTING_TO_ATTACH,
    GSM_MS_GMM_REGISTERING,
    GSM_MS_GMM_REGISTERED,
    GSM_MS_GMM_UPDATING,
    GSM_MS_GMM_DEREGISTERING,
};

/*
 * GSMMsGmm:
 * @tlli: the TLLI of 23.003 2.6 the mobile uses now.
 * @timer: T3310 while attaching, T3311 or T3302 while attempting to attach again, T3330 while updating the routing
 * area, T3321 while detaching.
 * @attempts: the attach, routing area update or detach requests sent so far.
 * @attach_attempts: the GPRS attach attempt counter of 24.008 4.7.3.1.5.
 * @t3302_ns: T3302 of 24.008 4.7.2.7, the value the network gave last or its default.
 * @periodic_timer: T3312 of the periodic routing area update, or T3302 after a failed one; @periodic_ns is the
 * period of T3312, 0 when deactivated.
 * @is_authenticating: an Authentication and Ciphering Request waits for the SIM; its A&C reference number, GPRS
 * CKSN, ciphering algorithm and IMEISV request are kept for the response.
 */
struct GSMMsGmm {
    GSMMsGmmState state;
    uint32_t tlli;
    QEMUTimer *timer;
    uint32_t attempts;
    uint32_t attach_attempts;
    int64_t t3302_ns;
    QEMUTimer *periodic_timer;
    int64_t periodic_ns;
    uint8_t update_type;
    bool is_authenticating;
    uint8_t ac_reference;
    uint8_t cksn;
    GSMLlcAlgorithm algorithm;
    bool is_imeisv_requested;
};

void gsm_ms_gmm_init(GSMMs *ms);
void gsm_ms_gmm_finalize(GSMMs *ms);
void gsm_ms_gmm_reset(GSMMs *ms);
void gsm_ms_gmm_handle_message(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_gmm_handle_cell(GSMMs *ms);
void gsm_ms_gmm_handle_authenticated(GSMMs *ms, const uint8_t sres[GSM48_SRES_BYTES], const uint8_t kc[GSM_KC_BYTES]);
