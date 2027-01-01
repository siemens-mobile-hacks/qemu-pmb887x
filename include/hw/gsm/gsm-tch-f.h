/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-coding.h"

/* 45.003 3.1.3: a new block starts every four bursts and shares them with the one before. */
#define GSM_TCH_BLOCK_PERIOD (GSM_TCH_BLOCK_BURSTS / 2)

typedef struct GSMTchReceiver GSMTchReceiver;
typedef struct GSMTchTransmitter GSMTchTransmitter;

/**
 * GSMTchReceiver: the last traffic bursts received, each at its number modulo GSM_TCH_BLOCK_BURSTS.
 * @next: the number of the burst that is due.
 */
struct GSMTchReceiver {
    uint32_t next;
    uint8_t bursts[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

/**
 * GSMTchTransmitter: the traffic bursts to send, in the same places, once a block was started (@is_active) at burst
 * @start.
 */
struct GSMTchTransmitter {
    bool is_active;
    uint32_t start;
    uint8_t bursts[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

/**
 * gsm_tch_find_burst: store in @burst_number the place of frame @frame_number among the traffic bursts of a TCH/F in
 * the hyperframe; return false for a SACCH or idle frame.
 */
bool gsm_tch_find_burst(uint32_t frame_number, uint32_t *burst_number);

/**
 * gsm_tch_find_sacch_burst: store in @burst_index the burst, 0 to 3, of the SACCH block of a TCH/F on @timeslot that
 * frame @frame_number carries; return false when it carries none.
 */
bool gsm_tch_find_sacch_burst(uint32_t frame_number, uint8_t timeslot, uint32_t *burst_index);

/**
 * gsm_tch_receive_burst: return the soft bits to fill for burst @burst_number, unknown until then. The bursts missed
 * since the last one are erased, so that no block takes stale ones instead.
 */
uint8_t *gsm_tch_receive_burst(GSMTchReceiver *receiver, uint32_t burst_number);

/**
 * gsm_tch_is_block_received: whether the last burst received ends a block for gsm_tch_receive_block().
 */
bool gsm_tch_is_block_received(const GSMTchReceiver *receiver);
GSMTchBlock gsm_tch_receive_block(
    const GSMTchReceiver *receiver,
    GSMFrFrame *speech,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);

/**
 * gsm_tch_start_block: start the block of burst @burst_number, a multiple of GSM_TCH_BLOCK_PERIOD;
 * gsm_tch_put_speech() or gsm_tch_put_facch() gives its contents.
 */
void gsm_tch_start_block(GSMTchTransmitter *transmitter, uint32_t burst_number);
void gsm_tch_put_speech(GSMTchTransmitter *transmitter, const GSMFrFrame *speech);
void gsm_tch_put_facch(GSMTchTransmitter *transmitter, const uint8_t block[GSM_XCCH_BLOCK_BYTES]);

/**
 * gsm_tch_get_burst: the data bits of burst @burst_number, NULL when no block has it.
 */
const uint8_t *gsm_tch_get_burst(const GSMTchTransmitter *transmitter, uint32_t burst_number);
