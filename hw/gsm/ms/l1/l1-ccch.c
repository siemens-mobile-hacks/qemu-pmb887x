/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/*
 * 45.002 7 Table 3: the first frame of BCCH Norm and of each CCCH block in a 51-multiframe. The mobile reads BCCH
 * on TS0 and the CCCH on the timeslot of its CCCH group (6.5.1 iii).
 */
#define GSM_MS_BCCH_START 2
#define GSM_MS_CCCH_BLOCKS_COMBINED 3
static const uint8_t GSM_MS_CCCH_STARTS[] = { 6, 12, 16, 22, 26, 32, 36, 42, 46 };

typedef enum GSMMsL1IdleBlock GSMMsL1IdleBlock;

enum GSMMsL1IdleBlock {
    GSM_MS_L1_IDLE_NONE,
    GSM_MS_L1_IDLE_BCCH,
    GSM_MS_L1_IDLE_CCCH,
    GSM_MS_L1_IDLE_PAGING,
};

static size_t gsm_ms_l1_ccch_blocks(GSMMsL1 *l1) {
    return l1->is_combined ? GSM_MS_CCCH_BLOCKS_COMBINED : ARRAY_SIZE(GSM_MS_CCCH_STARTS);
}

/* 45.002 6.5.3: the paging block of the group comes once in every BS_PA_MFRMS 51-multiframes. */
static bool gsm_ms_l1_is_paging_block(GSMMsL1 *l1, uint32_t network_frame, size_t block) {
    uint32_t multiframe = network_frame / GSM_CONTROL_MULTIFRAME_FRAMES;

    return l1->pa_multiframes != 0 && block == l1->paging_block &&
        multiframe % l1->pa_multiframes == l1->paging_multiframe;
}

/* The block in @frame that idle mode wants, and the position of the frame in it. */
static GSMMsL1IdleBlock gsm_ms_l1_wanted_block(GSMMs *ms, uint64_t frame, uint32_t *burst_index) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    uint32_t position = network_frame % GSM_CONTROL_MULTIFRAME_FRAMES;

    if (l1->reads_bcch && gsm_ms_l1_in_block(position, GSM_MS_BCCH_START, burst_index))
        return GSM_MS_L1_IDLE_BCCH;
    for (size_t block = 0; block < gsm_ms_l1_ccch_blocks(l1); block++) {
        if (!gsm_ms_l1_in_block(position, GSM_MS_CCCH_STARTS[block], burst_index))
            continue;
        if (gsm_ms_l1_is_paging_block(l1, network_frame, block))
            return GSM_MS_L1_IDLE_PAGING;
        return l1->reads_all_ccch || l1->is_non_drx ? GSM_MS_L1_IDLE_CCCH : GSM_MS_L1_IDLE_NONE;
    }
    return GSM_MS_L1_IDLE_NONE;
}

bool gsm_ms_l1_ccch_frame(GSMMs *ms, uint64_t frame) {
    uint32_t burst_index;

    return gsm_ms_l1_wanted_block(ms, frame, &burst_index) != GSM_MS_L1_IDLE_NONE;
}

void gsm_ms_l1_handle_ccch(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t burst_index;
    GSMBurst burst;

    GSMMsL1IdleBlock wanted = gsm_ms_l1_wanted_block(ms, frame, &burst_index);
    if (wanted == GSM_MS_L1_IDLE_NONE)
        return;

    uint32_t start = gsm_ms_l1_network_frame(ms, frame) - burst_index;
    uint8_t timeslot = wanted == GSM_MS_L1_IDLE_BCCH ? 0 : l1->ccch_timeslot;
    bool is_burst = gsm_ms_l1_read_burst(ms, frame, timeslot, &burst);
    gsm_ms_l1_collect(&l1->rx, start, burst_index, is_burst ? &burst : NULL);
    if (burst_index != GSM_XCCH_BLOCK_BURSTS - 1)
        return;

    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    bool is_decoded = gsm_xcch_decode(l1->rx.data, block);
    if (wanted == GSM_MS_L1_IDLE_PAGING)
        gsm_ms_rr_handle_paging_result(ms, is_decoded);
    if (!is_decoded)
        return;
    if (wanted == GSM_MS_L1_IDLE_BCCH) {
        gsm_ms_rr_handle_bcch(ms, start, block);
    } else {
        gsm_ms_rr_handle_ccch(ms, start, block);
    }
}

void gsm_ms_l1_configure_ccch(
    GSMMs *ms,
    bool is_combined,
    uint8_t ag_blocks_reserved,
    uint8_t pa_multiframes,
    GSMMsL1Paging paging
) {
    GSMMsL1 *l1 = &ms->l1;

    l1->is_combined = is_combined;
    l1->ccch_timeslot = paging.timeslot;
    l1->pa_multiframes = pa_multiframes;

    uint32_t paging_blocks = gsm_ms_l1_ccch_blocks(l1) - ag_blocks_reserved;
    l1->paging_multiframe = paging.group / paging_blocks;
    l1->paging_block = ag_blocks_reserved + paging.group % paging_blocks;
    gsm_ms_l1_schedule(ms);
}

void gsm_ms_l1_read_bcch(GSMMs *ms, bool reads_bcch) {
    ms->l1.reads_bcch = reads_bcch;
    gsm_ms_l1_schedule(ms);
}

void gsm_ms_l1_read_all_ccch(GSMMs *ms, bool reads_all_ccch) {
    ms->l1.reads_all_ccch = reads_all_ccch;
    gsm_ms_l1_schedule(ms);
}

/* 44.060 5.5.1.5: after the packet transfer mode the mobile reads every CCCH block for the non-DRX period. */
void gsm_ms_l1_set_non_drx(GSMMs *ms, bool is_non_drx) {
    ms->l1.is_non_drx = is_non_drx;
    gsm_ms_l1_schedule(ms);
}
