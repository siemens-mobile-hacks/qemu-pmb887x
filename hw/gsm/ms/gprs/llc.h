/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

typedef struct GSMMs GSMMs;
typedef struct GSMMsLlc GSMMsLlc;

/* 44.064 6.2.3: the SAPIs of GMM and of the default user data. */
#define GSM_MS_LLC_SAPI_GMM 1
#define GSM_MS_LLC_SAPI_DATA 3
#define GSM_MS_LLC_SAPIS 16
/* 44.064 8.9.9: the default N201-U, the longest information field of a UI frame. */
#define GSM_MS_LLC_N201_U 500

/*
 * GSMMsLlc: LLC in unacknowledged operation.
 * @nu: the N(U) of the next UI frame of each SAPI, with its overflow counter in @send_oc.
 * @receive_nu: the N(U) of the last UI frame received on each SAPI, with its overflow counter in @receive_oc.
 * @algorithm: the GEA of 24.008 10.5.5.3 that ciphers the UI frames, 0 for none.
 * @iov_ui: the input offset of the UI frame ciphering, set by XID.
 * @n201_u: the N201-U of each SAPI, the default or the one XID agreed.
 */
struct GSMMsLlc {
    uint16_t nu[GSM_MS_LLC_SAPIS];
    uint32_t send_oc[GSM_MS_LLC_SAPIS];
    uint16_t receive_nu[GSM_MS_LLC_SAPIS];
    uint32_t receive_oc[GSM_MS_LLC_SAPIS];
    uint8_t algorithm;
    uint32_t iov_ui;
    uint16_t n201_u[GSM_MS_LLC_SAPIS];
};

void gsm_ms_llc_reset(GSMMs *ms);
bool gsm_ms_llc_send(GSMMs *ms, uint8_t sapi, const uint8_t *info, size_t length, bool is_cipherable);
void gsm_ms_llc_handle_frame(GSMMs *ms, const uint8_t *frame, size_t length);
