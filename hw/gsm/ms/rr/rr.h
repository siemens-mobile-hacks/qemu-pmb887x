/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/gsm48.h"
#include "hw/gsm/ms/l1/l1.h"
#include "hw/gsm/ms/l2/lapdm.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsRr GSMMsRr;
typedef struct GSMMsRrCell GSMMsRrCell;
typedef struct GSMMsRrFound GSMMsRrFound;
typedef struct GSMMsRrWait GSMMsRrWait;
typedef struct GSMMsRrOldChannel GSMMsRrOldChannel;
typedef enum GSMMsRrState GSMMsRrState;
typedef enum GSMMsRrCause GSMMsRrCause;
typedef enum GSMMsRrAssignment GSMMsRrAssignment;

#define GSM_MS_RR_RACH_HISTORY 3
#define GSM_MS_RR_FOUND_MAX GSM_MS_PLMNS_MAX

enum GSMMsRrState {
    GSM_MS_RR_NULL,
    GSM_MS_RR_SEARCHING,
    GSM_MS_RR_READING,
    GSM_MS_RR_IDLE,
    GSM_MS_RR_ACCESS,
    GSM_MS_RR_DEDICATED,
};

/* 44.018 9.1.8 Table 9.1.8.1: the establishment causes this stack uses. */
enum GSMMsRrCause {
    GSM_MS_RR_CAUSE_LOCATION_UPDATING,
    GSM_MS_RR_CAUSE_PAGING_RESPONSE,
    GSM_MS_RR_CAUSE_ORIGINATING_CALL,
    GSM_MS_RR_CAUSE_OTHER_SDCCH,
    GSM_MS_RR_CAUSE_PACKET_ACCESS,
};

/* 44.018 3.4.3: a change of the dedicated channel, up to the main link on the new one or back on the old one. */
enum GSMMsRrAssignment {
    GSM_MS_RR_ASSIGNMENT_NONE,
    GSM_MS_RR_ASSIGNMENT_NEW_CHANNEL,
    GSM_MS_RR_ASSIGNMENT_OLD_CHANNEL,
};

/*
 * GSMMsRrCell: the serving cell as its system information describes it.
 * @has_si3: SI3 arrived, so the cell can be camped on.
 * @is_msc_r99: the MSC is of R99 or later (MSCR), so N(SD) counts modulo 4.
 * @ccch_timeslots: the timeslots that carry a CCCH (CCCH-CONF).
 * @t3212: the periodic updating period in decihours, 0 for none.
 */
struct GSMMsRrCell {
    uint16_t arfcn;
    uint8_t bsic;
    bool has_si3;
    uint8_t lai[GSM48_LAI_BYTES];
    uint16_t cell_identity;
    bool is_combined;
    bool is_msc_r99;
    uint8_t ccch_timeslots;
    uint8_t ag_blocks_reserved;
    uint8_t pa_multiframes;
    bool is_attach_allowed;
    uint8_t t3212;
    bool neci;
    uint8_t max_retransmissions;
    uint8_t tx_integer;
    bool is_barred;
    uint8_t rxlev_access_min;
    int radio_link_timeout;
};

/* A cell a search found: its channel and location area, and whether it passed cell selection. */
struct GSMMsRrFound {
    uint16_t arfcn;
    uint8_t lai[GSM48_LAI_BYTES];
    bool is_suitable;
};

/* The wait indication of 44.018 10.5.2.43 in an Immediate Assignment Reject: the end of its timer and its cell. */
struct GSMMsRrWait {
    int64_t end_ns;
    uint16_t arfcn;
};

/* 44.018 3.4.3.3: a dedicated channel with the operational parameters it had before an assignment. */
struct GSMMsRrOldChannel {
    GSMMsL1ChannelDescription description;
    bool is_speech;
    uint8_t ms_power_level;
    bool is_ciphering;
    GSMA5Algorithm cipher;
};

/*
 * GSMMsRr:
 * @ra: the random reference of the pending access burst.
 * @rach_ras, @rach_frames: the RA and network frame of the last access bursts, newest last, for the Request
 * Reference.
 * @initial: the first L3 message of the connection being set up, sent in the SABM.
 * @send_sequence: V(SD) of 24.007 11.2.3.2.3, the send sequence number of the next MM, CC or SS message.
 * @found: the cells whose SI3 the current search read, @found_count of them.
 * @is_camping: the search is over and the mobile synchronizes to the cell it picked.
 * @downlink_counter: DSC of 45.008 6.5 while camped.
 * @radio_link_counter: S of 45.008 5.2 in dedicated mode.
 * @is_speech: the mode of @channel is speech full rate version 1, otherwise signalling only.
 * @is_ciphering_ordered: a Ciphering Mode Command arrived on this RR connection.
 * @old_channel: the channel to go back to when @assignment fails.
 * @is_rejected: an Immediate Assignment Reject answered the access; RR listens to the CCCH until T3126 or T3146
 * ends.
 * @t3122, @t3142: the wait of the last reject of an RR connection and of a packet access.
 */
struct GSMMsRr {
    GSMMsRrState state;
    QEMUTimer *timer;
    GSMMsRrCell cell;
    uint32_t random;

    GSMMsRrCause cause;
    uint8_t ra;
    uint8_t rach_ras[GSM_MS_RR_RACH_HISTORY];
    uint32_t rach_frames[GSM_MS_RR_RACH_HISTORY];
    uint32_t rach_count;
    uint32_t rach_attempts;
    uint8_t initial[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t initial_length;
    uint8_t send_sequence;
    GSMMsRrFound found[GSM_MS_RR_FOUND_MAX];
    size_t found_count;
    bool is_camping;
    int downlink_counter;
    int radio_link_counter;
    GSMMsL1ChannelDescription channel;
    bool is_speech;
    bool is_ciphering_ordered;
    GSMMsRrAssignment assignment;
    GSMMsRrOldChannel old_channel;
    bool is_rejected;
    GSMMsRrWait t3122;
    GSMMsRrWait t3142;
};

void gsm_ms_rr_init(GSMMs *ms);
void gsm_ms_rr_finalize(GSMMs *ms);
void gsm_ms_rr_start(GSMMs *ms);
void gsm_ms_rr_stop(GSMMs *ms);

/* Requests of MM. */
bool gsm_ms_rr_search(GSMMs *ms);
bool gsm_ms_rr_request_packet_access(GSMMs *ms);
void gsm_ms_rr_establish(GSMMs *ms, GSMMsRrCause cause, const uint8_t *message, size_t length);
void gsm_ms_rr_send(GSMMs *ms, const uint8_t *message, size_t length);
void gsm_ms_rr_abort(GSMMs *ms);
bool gsm_ms_rr_is_connected(GSMMs *ms);
int64_t gsm_ms_rr_get_wait_ns(GSMMs *ms, const GSMMsRrWait *wait);
void gsm_ms_rr_put_classmark1(GSMMs *ms, uint8_t *classmark);
size_t gsm_ms_rr_put_classmark2(GSMMs *ms, uint8_t *classmark);

/* Indications of L1. */
void gsm_ms_rr_handle_search_done(GSMMs *ms);
void gsm_ms_rr_handle_sync(GSMMs *ms, uint16_t arfcn, uint8_t bsic);
void gsm_ms_rr_handle_bcch(GSMMs *ms, uint32_t frame, const uint8_t *block);
void gsm_ms_rr_handle_ccch(GSMMs *ms, uint32_t frame, const uint8_t *block);
void gsm_ms_rr_handle_rach_sent(GSMMs *ms, uint32_t frame);

/* Indications of LAPDm. */
void gsm_ms_rr_handle_l2_established(GSMMs *ms, GSMMsLapdmSapi sapi);
void gsm_ms_rr_handle_l2_data(GSMMs *ms, GSMMsLapdmSapi sapi, const uint8_t *message, size_t length);
void gsm_ms_rr_handle_l2_released(GSMMs *ms, GSMMsLapdmSapi sapi);
void gsm_ms_rr_handle_paging_result(GSMMs *ms, bool is_decoded);
void gsm_ms_rr_handle_sacch_result(GSMMs *ms, bool is_decoded);
void gsm_ms_rr_handle_l2_error(GSMMs *ms, GSMMsLapdmSapi sapi);
size_t gsm_ms_rr_measurement_report(GSMMs *ms, uint8_t *report, size_t size);

/* rr-si.c and rr-select.c */
void gsm_ms_rr_parse_system_information(GSMMs *ms, const uint8_t *message, size_t length);
bool gsm_ms_rr_is_suitable(GSMMs *ms);
GSMMsL1Paging gsm_ms_rr_get_paging(GSMMs *ms);
