/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/*
 * 45.002 6.3.2.2: a PDCH runs a 52-multiframe of twelve radio blocks of four frames; every thirteenth frame is idle.
 * The uplink blocks take the same frames as the downlink ones.
 */
#define GSM_MS_PDCH_GROUP_FRAMES 13

/* The PDCH block of @network_frame and the position of the frame in it; false in an idle frame. */
static bool gsm_ms_l1_pdch_block(uint32_t network_frame, uint32_t *block_start, uint32_t *burst_index) {
    uint32_t position = network_frame % GSM_PACKET_MULTIFRAME_FRAMES;
    uint32_t group = position / GSM_MS_PDCH_GROUP_FRAMES;

    if (position % GSM_MS_PDCH_GROUP_FRAMES == GSM_MS_PDCH_GROUP_FRAMES - 1)
        return false;
    *burst_index = (position - group) % GSM_XCCH_BLOCK_BURSTS;
    *block_start = network_frame - *burst_index;
    return true;
}

bool gsm_ms_l1_pdch_frame(GSMMs *ms, uint64_t frame) {
    uint32_t block_start;
    uint32_t burst_index;

    return gsm_ms_l1_pdch_block(gsm_ms_l1_network_frame(ms, frame), &block_start, &burst_index);
}

static void gsm_ms_l1_transmit_pdch(GSMMs *ms, uint64_t frame, uint32_t block_start, uint32_t burst_index) {
    GSMMsL1 *l1 = &ms->l1;

    if (burst_index == 0) {
        uint8_t block[GSM_XCCH_BLOCK_BYTES];
        if (!gsm_ms_rlcmac_take_block(ms, block_start, &l1->packet_tx_timeslot, block)) {
            l1->tx.has_start = false;
            return;
        }
        gsm_xcch_encode(block, l1->tx.data);
        l1->tx.has_start = true;
        l1->tx.start = block_start;
    } else if (!l1->tx.has_start || l1->tx.start != block_start) {
        return;
    }

    GSMBurst normal;
    GSMUplinkBurst burst;
    gsm_normal_burst(&normal, l1->packet_tsc, l1->tx.data[burst_index]);
    gsm_uplink_normal_burst(&burst, &normal, l1->timing_advance);
    gsm_ms_l1_send_burst(ms, frame, l1->packet_tx_timeslot, &burst);
}

static void gsm_ms_l1_receive_pdch(
    GSMMs *ms,
    uint64_t frame,
    uint8_t timeslot,
    uint32_t block_start,
    uint32_t burst_index
) {
    GSMMsL1Block *rx = &ms->l1.packet_rx[timeslot];
    GSMBurst burst;

    bool is_burst = gsm_ms_l1_read_burst(ms, frame, timeslot, &burst);
    gsm_ms_l1_collect(rx, block_start, burst_index, is_burst ? &burst : NULL);
    if (burst_index != GSM_XCCH_BLOCK_BURSTS - 1)
        return;

    uint8_t block[GSM_PDTCH_BLOCK_BYTES_MAX];
    size_t length = gsm_pdtch_decode(rx->data, block);
    gsm_ms_rlcmac_handle_block(ms, timeslot, block_start, block, length);
}

/* The uplink block starting in this frame was granted by a downlink block that has already been decoded. */
void gsm_ms_l1_handle_pdch(GSMMs *ms, uint64_t frame) {
    uint32_t block_start;
    uint32_t burst_index;

    if (!gsm_ms_l1_pdch_block(gsm_ms_l1_network_frame(ms, frame), &block_start, &burst_index))
        return;
    gsm_ms_l1_transmit_pdch(ms, frame, block_start, burst_index);
    for (uint8_t tn = 0; tn < GSM_TIMESLOTS && ms->l1.is_packet; tn++) {
        if (ms->l1.packet_timeslots & BIT(tn))
            gsm_ms_l1_receive_pdch(ms, frame, tn, block_start, burst_index);
    }
}

/*
 * 44.060 7.1.2.1 and 7.2.1.1: the assignments move the mobile to the PDCHs of its TBFs with the timing advance; the
 * PDCHs it already reads go on collecting their blocks.
 */
void gsm_ms_l1_start_packet(GSMMs *ms, uint8_t timeslots, uint8_t tsc, uint8_t timing_advance) {
    GSMMsL1 *l1 = &ms->l1;

    for (uint8_t tn = 0; tn < GSM_TIMESLOTS; tn++) {
        if ((timeslots & BIT(tn)) && !(l1->is_packet && (l1->packet_timeslots & BIT(tn))))
            l1->packet_rx[tn].has_start = false;
    }
    if (!l1->is_packet)
        l1->tx.has_start = false;
    l1->is_packet = true;
    l1->packet_timeslots = timeslots;
    l1->packet_tsc = tsc;
    l1->timing_advance = timing_advance;
    gsm_ms_l1_schedule(ms);
}

void gsm_ms_l1_stop_packet(GSMMs *ms) {
    ms->l1.is_packet = false;
    ms->l1.packet_timeslots = 0;
    gsm_ms_l1_schedule(ms);
}
