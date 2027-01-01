/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/gsm-ms.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsMm GSMMsMm;
typedef enum GSMMsMmState GSMMsMmState;
typedef enum GSMMsCmService GSMMsCmService;

#define GSM_MS_MM_FORBIDDEN_LAS 10

enum GSMMsMmState {
    GSM_MS_MM_NULL,
    GSM_MS_MM_NO_CELL,
    GSM_MS_MM_UPDATE_NEEDED,
    GSM_MS_MM_UPDATING,
    GSM_MS_MM_REGISTERED,
    GSM_MS_MM_CONNECTING,
    GSM_MS_MM_CONNECTED,
    GSM_MS_MM_DENIED,
    GSM_MS_MM_DETACHING,
};

/* The CM entities that ask MM for an MM connection. */
enum GSMMsCmService {
    GSM_MS_CM_SMS,
    GSM_MS_CM_SS,
    GSM_MS_CM_CC,
};

#define GSM_MS_CM_SERVICES (GSM_MS_CM_CC + 1)

/*
 * GSMMsMm:
 * @timer: T3210 while updating, T3211 while an update waits for a retry, T3212 while registered, T3220 while
 * detaching.
 * @connection_timer: T3230 while a CM Service Request waits for its answer, T3240 while the mobile waits for the
 * network to release an RR connection that no MM connection uses.
 * @is_attached: the IMSI was attached since the radio went on.
 * @attempts: the location updating attempts counter of 24.008 4.4.4.9.
 * @update_type: the type of the last location update, repeated by T3211.
 * @is_update_pending: a location update waits for a cell or for RR to go idle.
 * @cksn: the cipher key sequence number of the authentication in progress.
 * @connected_services: the CM entities with an MM connection, as bits of GSMMsCmService.
 * @pending_services: the CM entities whose CM Service Request waits for the RR connection or for the one before.
 * @requested_service: the CM entity of the CM Service Request in progress.
 * @is_request_reusing: the CM Service Request went out on the RR connection of an earlier procedure.
 * @is_detach_pending: the IMSI Detach Indication waits for the RR connection to come up or go.
 * @is_authenticating: an Authentication Request waits for the answer of the SIM.
 * @is_manual, @selected_plmn: the PLMN selection mode of 23.122 and the PLMN selected by hand.
 * @needs_selection: a PLMN selection waits for the release of the RR connection.
 * @needs_listing: a search for the PLMN list waits for the release of the RR connection.
 * @is_sim_invalid: a reject of 24.008 4.4.4.7 made the SIM invalid until the radio goes off.
 * @forbidden_las: the forbidden location areas of causes 12 and 13, @forbidden_la_count of them.
 */
struct GSMMsMm {
    GSMMsMmState state;
    QEMUTimer *timer;
    QEMUTimer *connection_timer;
    bool is_attached;
    uint32_t attempts;
    GSM48LocationUpdatingType update_type;
    bool is_update_pending;
    uint8_t cksn;
    uint8_t connected_services;
    uint8_t pending_services;
    GSMMsCmService requested_service;
    bool is_request_reusing;
    bool is_detach_pending;
    bool is_authenticating;
    bool is_manual;
    uint8_t selected_plmn[GSM_MS_PLMN_BYTES];
    bool needs_selection;
    bool needs_listing;
    bool is_sim_invalid;
    uint8_t forbidden_las[GSM_MS_MM_FORBIDDEN_LAS][GSM48_LAI_BYTES];
    size_t forbidden_la_count;
};

void gsm_ms_mm_init(GSMMs *ms);
void gsm_ms_mm_handle_authenticated(GSMMs *ms, const uint8_t sres[GSM48_SRES_BYTES], const uint8_t kc[GSM_KC_BYTES]);
void gsm_ms_mm_finalize(GSMMs *ms);
void gsm_ms_mm_start(GSMMs *ms);
void gsm_ms_mm_stop(GSMMs *ms);
void gsm_ms_mm_detach(GSMMs *ms);
void gsm_ms_mm_request_connection(GSMMs *ms, GSMMsCmService service);
void gsm_ms_mm_accept_connection(GSMMs *ms, GSMMsCmService service);
void gsm_ms_mm_abort_connection(GSMMs *ms, GSMMsCmService service);
void gsm_ms_mm_release_connection(GSMMs *ms, GSMMsCmService service);
int gsm_ms_mm_rank_cell(GSMMs *ms, const uint8_t *lai);
bool gsm_ms_mm_is_forbidden_plmn(GSMMs *ms, const uint8_t *plmn);

void gsm_ms_mm_handle_cell(GSMMs *ms);
void gsm_ms_mm_handle_no_cell(GSMMs *ms);
void gsm_ms_mm_handle_established(GSMMs *ms);
void gsm_ms_mm_handle_establish_failure(GSMMs *ms, bool is_rejected);
void gsm_ms_mm_handle_data(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_mm_handle_released(GSMMs *ms);
void gsm_ms_mm_handle_idle(GSMMs *ms);
void gsm_ms_mm_handle_ciphering(GSMMs *ms);

/* 24.008 10.5.1.4: Mobile Identity with its length octet, @tmsi or the IMSI when it is GSM48_TMSI_NONE. */
size_t gsm_ms_mm_put_identity(GSMMs *ms, uint32_t tmsi, uint8_t *identity);
size_t gsm_ms_mm_put_requested_identity(GSMMs *ms, uint8_t type, uint32_t tmsi, uint8_t *identity);
size_t gsm_ms_mm_put_imeisv(GSMMs *ms, uint8_t *identity);
bool gsm_ms_mm_matches_identity(GSMMs *ms, const uint8_t *identity, size_t length);
