/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/gsm-coding.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsLlcFrame GSMMsLlcFrame;
typedef struct GSMMsRlcmac GSMMsRlcmac;
typedef struct GSMMsRlcmacUplink GSMMsRlcmacUplink;
typedef struct GSMMsRlcmacDownlink GSMMsRlcmacDownlink;
typedef struct GSMMsRlcmacPoll GSMMsRlcmacPoll;
typedef enum GSMMsRlcmacPollAnswer GSMMsRlcmacPollAnswer;

/* 44.060 9.1.1: sequence numbers modulo 128 and a window of 64 blocks in GPRS. */
#define GSM_MS_RLC_SNS 128
#define GSM_MS_RLC_WINDOW 64
/* 44.064 8.9.9: the longest LLC frame, N201-I of 1520 octets with its header and FCS. */
#define GSM_MS_LLC_FRAME_MAX 1529
#define GSM_MS_RLCMAC_QUEUE 8
#define GSM_MS_RLCMAC_POLLS 4

/* An LLC frame waiting for RLC, or being reassembled from it. */
struct GSMMsLlcFrame {
    uint8_t data[GSM_MS_LLC_FRAME_MAX];
    size_t length;
};

/* 44.060 10.4.5: what the mobile sends in a block the network polled for. */
enum GSMMsRlcmacPollAnswer {
    GSM_MS_RLCMAC_CONTROL_ACK,
    GSM_MS_RLCMAC_DOWNLINK_ACK,
};

/* A block the network polled for, on the uplink of the timeslot of the poll. */
struct GSMMsRlcmacPoll {
    uint32_t block_start;
    uint8_t timeslot;
    GSMMsRlcmacPollAnswer answer;
};

/*
 * GSMMsRlcmacUplink: the uplink TBF in acknowledged mode with dynamic allocation.
 * @is_access: a packet access on RACH is under way.
 * @has_tlli: the blocks carry the TLLI for contention resolution (44.060 7.1.2.3).
 * @frames: the LLC frames of the TBF, @frame_count of them; @frame_index and @frame_offset point at the next octet
 * to put into a new block.
 * @block_count: the blocks the TBF takes, counted when it starts; @created of them exist.
 * @grant_block: the uplink block the last USF granted.
 * The arrays come last: a new TBF clears the fields before them.
 */
struct GSMMsRlcmacUplink {
    bool is_access;
    bool is_active;
    uint8_t tfi;
    uint8_t usf;
    uint8_t timeslot;
    bool has_tlli;
    bool is_final_acked;
    uint8_t vs;
    uint8_t va;
    uint32_t block_count;
    uint32_t created;
    size_t frame_count;
    size_t frame_index;
    size_t frame_offset;
    uint32_t grant_block;
    bool has_grant;
    uint32_t idle_blocks;
    bool is_acked[GSM_MS_RLC_SNS];
    bool is_nacked[GSM_MS_RLC_SNS];
    uint8_t blocks[GSM_MS_RLC_SNS][GSM_XCCH_BLOCK_BYTES];
    GSMMsLlcFrame frames[GSM_MS_RLCMAC_QUEUE];
};

/*
 * GSMMsRlcmacDownlink: the downlink TBF in acknowledged mode.
 * @timeslots: the PDCHs of the TBF, TN 0 in bit 0.
 * @vq, @vr: the receive window state of 44.060 9.1.5.
 * @frame: the LLC frame being reassembled.
 * The arrays come last: a new TBF clears the fields before them.
 */
struct GSMMsRlcmacDownlink {
    bool is_active;
    uint8_t tfi;
    uint8_t timeslots;
    uint8_t vq;
    uint8_t vr;
    bool is_final_received;
    uint8_t final_bsn;
    bool is_received[GSM_MS_RLC_SNS];
    uint8_t block_lengths[GSM_MS_RLC_SNS];
    uint8_t blocks[GSM_MS_RLC_SNS][GSM_PDTCH_BLOCK_BYTES_MAX];
    GSMMsLlcFrame frame;
};

/*
 * GSMMsRlcmac: RLC/MAC of the packet transfer mode on one PDCH, CS-1 coded.
 * @queue: the LLC frames waiting for an uplink TBF, @queued of them.
 * @polls: the blocks the network polled for, @poll_count of them.
 * @rx_timeslot: the timeslot of the downlink block being handled.
 * @t3192_end: the network frame when T3192 ends the stay on the PDCH after the last TBF.
 * @is_poll_answered: a poll was answered in the current block period; the TBF it ends and the channel change wait
 * for the next one, so that all bursts of the answer go out; @ends_uplink: the answer was the final Packet Control
 * Ack of the uplink TBF.
 * @non_drx_timer: ends the non-DRX period after the packet transfer mode.
 */
struct GSMMsRlcmac {
    GSMMsLlcFrame queue[GSM_MS_RLCMAC_QUEUE];
    size_t queued;
    GSMMsRlcmacUplink ul;
    GSMMsRlcmacDownlink dl;
    GSMMsRlcmacPoll polls[GSM_MS_RLCMAC_POLLS];
    size_t poll_count;
    uint8_t rx_timeslot;
    bool needs_uplink;
    bool is_t3192_running;
    bool is_poll_answered;
    bool ends_uplink;
    uint32_t t3192_end;
    QEMUTimer *non_drx_timer;
};

void gsm_ms_rlcmac_init(GSMMs *ms);
void gsm_ms_rlcmac_finalize(GSMMs *ms);
void gsm_ms_rlcmac_reset(GSMMs *ms);
bool gsm_ms_rlcmac_send(GSMMs *ms, const uint8_t *frame, size_t length);
void gsm_ms_rlcmac_request_uplink(GSMMs *ms);

/* Indications of RR and L1. */
void gsm_ms_rlcmac_handle_assignment(GSMMs *ms, const uint8_t *message, size_t length, bool is_access_answer);
void gsm_ms_rlcmac_handle_access_failure(GSMMs *ms);
void gsm_ms_rlcmac_handle_block(
    GSMMs *ms,
    uint8_t timeslot,
    uint32_t block_start,
    const uint8_t *block,
    size_t length
);
bool gsm_ms_rlcmac_take_block(GSMMs *ms, uint32_t block_start, uint8_t *timeslot, uint8_t block[GSM_XCCH_BLOCK_BYTES]);
