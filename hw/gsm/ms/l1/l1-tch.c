/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

bool gsm_ms_l1_tch_frame(GSMMs *ms, uint64_t frame) {
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    uint32_t burst;

    return gsm_tch_find_burst(network_frame, &burst) ||
        gsm_tch_find_sacch_burst(network_frame, ms->l1.dedicated.timeslot, &burst);
}

static void gsm_ms_l1_receive_tch(GSMMs *ms, uint64_t frame, uint32_t burst_number) {
    GSMMsL1Tch *tch = &ms->l1.tch;
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame speech;

    gsm_ms_l1_read_dedicated(ms, frame, gsm_tch_receive_burst(&tch->rx, burst_number));
    if (!gsm_tch_is_block_received(&tch->rx))
        return;

    GSMTchBlock type = gsm_tch_receive_block(&tch->rx, &speech, block);
    if (tch->is_speech)
        ms->ops->speech_received(ms->opaque, type == GSM_TCH_BLOCK_SPEECH ? &speech : NULL);
    if (type == GSM_TCH_BLOCK_FACCH)
        gsm_lapdm_receive(&ms->l2.lapdm, block, sizeof(block));
}

/*
 * FACCH steals the speech it needs and fills the channel when there is no speech. A link that fails here may end or
 * change the channel, which takes the block back.
 */
static void gsm_ms_l1_prepare_tch_block(GSMMs *ms, uint32_t network_frame, uint32_t burst_number) {
    GSMMsL1Tch *tch = &ms->l1.tch;
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame speech;

    gsm_tch_start_block(&tch->tx, burst_number);
    bool is_signalling = gsm_lapdm_transmit_dcch(&ms->l2.lapdm, network_frame, block, sizeof(block));
    if (!tch->tx.is_active)
        return;

    if (tch->is_speech)
        ms->ops->speech_requested(ms->opaque, &speech);
    if (is_signalling || !tch->is_speech) {
        gsm_tch_put_facch(&tch->tx, block);
    } else {
        gsm_tch_put_speech(&tch->tx, &speech);
    }
}

static void gsm_ms_l1_transmit_tch(GSMMs *ms, uint64_t frame, uint32_t burst_number) {
    if (burst_number % GSM_TCH_BLOCK_PERIOD == 0)
        gsm_ms_l1_prepare_tch_block(ms, gsm_ms_l1_network_frame(ms, frame), burst_number);

    const uint8_t *data = gsm_tch_get_burst(&ms->l1.tch.tx, burst_number);
    if (data)
        gsm_ms_l1_send_dedicated(ms, frame, data);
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

    if (gsm_tch_find_burst(network_frame, &burst)) {
        gsm_ms_l1_receive_tch(ms, frame, burst);
        if (ms->l1.dedicated.channel == GSM_MS_L1_TCH_F)
            gsm_ms_l1_transmit_tch(ms, frame, burst);
    } else if (gsm_tch_find_sacch_burst(network_frame, ms->l1.dedicated.timeslot, &burst)) {
        gsm_ms_l1_handle_tch_sacch(ms, frame, burst);
    }
}
