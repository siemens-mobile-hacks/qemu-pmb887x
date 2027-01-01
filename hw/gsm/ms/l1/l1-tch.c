/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/*
 * 45.002 7 Table 1: in both halves of the 26-multiframe a TCH/F has 12 frames of traffic, up and down alike, and the
 * thirteenth is SACCH in one half and idle in the other. The SACCH block takes one burst of each of four multiframes
 * and starts 13 frames later on each next timeslot.
 */
#define GSM_MS_TCH_HALF_MULTIFRAME 13
#define GSM_MS_TCH_HALF_BURSTS 12
#define GSM_MS_TCH_MULTIFRAME_BURSTS (2 * GSM_MS_TCH_HALF_BURSTS)
#define GSM_MS_TCH_SACCH_START 12
#define GSM_MS_TCH_SACCH_CYCLE (GSM_XCCH_BLOCK_BURSTS * GSM_TRAFFIC_MULTIFRAME_FRAMES)
/* 45.003 3.1.3: a new block starts every four bursts and shares them with the one before. */
#define GSM_MS_TCH_BLOCK_PERIOD (GSM_TCH_BLOCK_BURSTS / 2)

/* The place of @network_frame among the traffic bursts of the hyperframe; false for the SACCH or idle frame. */
static bool gsm_ms_l1_tch_burst(uint32_t network_frame, uint32_t *burst_number) {
    uint32_t position = network_frame % GSM_MS_TCH_HALF_MULTIFRAME;

    *burst_number = network_frame / GSM_MS_TCH_HALF_MULTIFRAME * GSM_MS_TCH_HALF_BURSTS + position;
    return position < GSM_MS_TCH_HALF_BURSTS;
}

static bool gsm_ms_l1_tch_sacch(uint32_t network_frame, uint8_t timeslot, uint32_t *burst_index) {
    uint32_t start = GSM_MS_TCH_SACCH_START + GSM_MS_TCH_HALF_MULTIFRAME * timeslot;
    uint32_t position = (network_frame + GSM_MS_TCH_SACCH_CYCLE - start) % GSM_MS_TCH_SACCH_CYCLE;

    *burst_index = position / GSM_TRAFFIC_MULTIFRAME_FRAMES;
    return position % GSM_TRAFFIC_MULTIFRAME_FRAMES == 0;
}

bool gsm_ms_l1_tch_frame(GSMMs *ms, uint64_t frame) {
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    uint32_t burst;

    return gsm_ms_l1_tch_burst(network_frame, &burst) ||
        gsm_ms_l1_tch_sacch(network_frame, ms->l1.dedicated.timeslot, &burst);
}

/* The bursts missed since the last one are erased, so that no block takes stale ones instead. */
static void gsm_ms_l1_receive_tch(GSMMs *ms, uint64_t frame, uint32_t burst_number) {
    GSMMsL1Tch *tch = &ms->l1.tch;
    const uint8_t *bursts[GSM_TCH_BLOCK_BURSTS];
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame speech;

    uint32_t missed = MIN(burst_number - tch->next_rx, GSM_TCH_BLOCK_BURSTS);
    for (uint32_t i = 0; i <= missed; i++)
        memset(tch->rx[(burst_number - i) % GSM_TCH_BLOCK_BURSTS], GSM_SOFT_BIT_UNKNOWN, GSM_BURST_DATA_BITS);
    tch->next_rx = burst_number + 1;
    gsm_ms_l1_read_dedicated(ms, frame, tch->rx[burst_number % GSM_TCH_BLOCK_BURSTS]);
    if (tch->next_rx % GSM_MS_TCH_BLOCK_PERIOD != 0)
        return;

    for (uint32_t i = 0; i < GSM_TCH_BLOCK_BURSTS; i++)
        bursts[i] = tch->rx[(tch->next_rx + i) % GSM_TCH_BLOCK_BURSTS];
    GSMTchBlock type = gsm_tch_decode(bursts, &speech, block);
    if (tch->is_speech)
        ms->ops->speech_received(ms->opaque, type == GSM_TCH_BLOCK_SPEECH ? &speech : NULL);
    if (type == GSM_TCH_BLOCK_FACCH)
        gsm_lapdm_receive(&ms->l2.lapdm, block, sizeof(block));
}

/*
 * Code the block that starts at @burst_number into the bits it owns, next to those of the block before it: FACCH
 * steals the speech it needs and fills the channel when there is no speech. A link that fails here may end or change
 * the channel, which takes the block back.
 */
static void gsm_ms_l1_prepare_tch_block(GSMMs *ms, uint32_t network_frame, uint32_t burst_number) {
    GSMMsL1Tch *tch = &ms->l1.tch;
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame speech;

    if (!tch->has_tx || tch->tx_start + GSM_MS_TCH_BLOCK_PERIOD != burst_number)
        memset(tch->tx, 0, sizeof(tch->tx));
    tch->has_tx = true;
    tch->tx_start = burst_number;
    bool is_signalling = gsm_lapdm_transmit_dcch(&ms->l2.lapdm, network_frame, block, sizeof(block));
    if (!tch->has_tx)
        return;

    if (tch->is_speech)
        ms->ops->speech_requested(ms->opaque, &speech);
    if (is_signalling || !tch->is_speech) {
        gsm_facch_encode(block, data);
    } else {
        gsm_tch_fs_encode(&speech, data);
    }
    for (uint32_t i = 0; i < GSM_TCH_BLOCK_BURSTS; i++) {
        uint8_t *burst = tch->tx[(burst_number + i) % GSM_TCH_BLOCK_BURSTS];
        if (i >= GSM_MS_TCH_BLOCK_PERIOD)
            memset(burst, 0, GSM_BURST_DATA_BITS);
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
            burst[bit] |= data[i][bit];
    }
}

static void gsm_ms_l1_transmit_tch(GSMMs *ms, uint64_t frame, uint32_t burst_number) {
    GSMMsL1Tch *tch = &ms->l1.tch;

    if (burst_number % GSM_MS_TCH_BLOCK_PERIOD == 0)
        gsm_ms_l1_prepare_tch_block(ms, gsm_ms_l1_network_frame(ms, frame), burst_number);
    if (tch->has_tx && burst_number - tch->tx_start < GSM_MS_TCH_BLOCK_PERIOD)
        gsm_ms_l1_send_dedicated(ms, frame, tch->tx[burst_number % GSM_TCH_BLOCK_BURSTS]);
}

static void gsm_ms_l1_handle_tch_sacch(GSMMs *ms, uint64_t frame, uint32_t burst_index) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t start = gsm_ms_l1_network_frame(ms, frame) - burst_index * GSM_TRAFFIC_MULTIFRAME_FRAMES;

    gsm_ms_l1_collect(&l1->rx, start, burst_index, NULL);
    gsm_ms_l1_read_dedicated(ms, frame, l1->rx.data[burst_index]);
    if (burst_index == GSM_XCCH_BLOCK_BURSTS - 1)
        gsm_ms_l1_handle_dedicated_block(ms, true);
    if (l1->dedicated.channel == GSM_MS_L1_TCH_F && gsm_ms_l1_prepare_dedicated_block(ms, start, burst_index, true))
        gsm_ms_l1_send_dedicated(ms, frame, l1->tx.data[burst_index]);
}

void gsm_ms_l1_handle_tch(GSMMs *ms, uint64_t frame) {
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    uint32_t burst;

    if (gsm_ms_l1_tch_burst(network_frame, &burst)) {
        gsm_ms_l1_receive_tch(ms, frame, burst);
        if (ms->l1.dedicated.channel == GSM_MS_L1_TCH_F)
            gsm_ms_l1_transmit_tch(ms, frame, burst);
    } else if (gsm_ms_l1_tch_sacch(network_frame, ms->l1.dedicated.timeslot, &burst)) {
        gsm_ms_l1_handle_tch_sacch(ms, frame, burst);
    }
}
