/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-air.h"
#include "hw/gsm/ms/ms.h"

/*
 * The timer of L1 fires at the end of each TDMA frame that has work: reading a
 * downlink burst, sending an uplink burst. Frames in between are skipped, but
 * never more than GSM_MS_L1_MAX_SKIP so that the network keeps getting the
 * uplink completion of every frame in time.
 */
#define GSM_MS_L1_MAX_SKIP 8

static bool gsm_ms_l1_is_needed(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;

    switch (l1->mode) {
        case GSM_MS_L1_SCAN:
        case GSM_MS_L1_SYNC:
            return true;
        case GSM_MS_L1_CAMPED:
            if (l1->dedicated.channel != GSM_MS_L1_NO_CHANNEL)
                return gsm_ms_l1_dedicated_frame(ms, frame);
            if (l1->is_packet)
                return gsm_ms_l1_pdch_frame(ms, frame);
            return gsm_ms_l1_ccch_frame(ms, frame) || gsm_ms_l1_rach_frame(ms, frame);
        case GSM_MS_L1_OFF:
            break;
    }
    return false;
}

void gsm_ms_l1_schedule(GSMMs *ms) {
    GSMMsL1 *l1 = &ms->l1;
    uint64_t now = gsm_air_frame_count(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    uint64_t frame = MAX(now, l1->next_frame);

    if (l1->mode == GSM_MS_L1_OFF) {
        timer_del(l1->timer);
        return;
    }
    uint64_t limit = frame + GSM_MS_L1_MAX_SKIP;
    while (frame < limit && !gsm_ms_l1_is_needed(ms, frame))
        frame++;
    l1->timer_frame = frame;
    timer_mod(l1->timer, gsm_air_frames_to_ns(frame + 1));
}

static void gsm_ms_l1_handle_frame(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;

    switch (l1->mode) {
        case GSM_MS_L1_SCAN:
            gsm_ms_l1_handle_scan(ms, frame);
            break;
        case GSM_MS_L1_SYNC:
            gsm_ms_l1_handle_sync(ms, frame);
            break;
        case GSM_MS_L1_CAMPED:
            if (l1->dedicated.channel != GSM_MS_L1_NO_CHANNEL) {
                gsm_ms_l1_handle_dedicated(ms, frame);
            } else if (l1->is_packet) {
                gsm_ms_l1_handle_pdch(ms, frame);
            } else {
                gsm_ms_l1_handle_ccch(ms, frame);
                gsm_ms_l1_handle_rach(ms, frame);
            }
            break;
        case GSM_MS_L1_OFF:
            break;
    }
}

/* The uplink bursts of a frame are on air before its end, so the timer delivers them and completes the frame. */
static void gsm_ms_l1_handle_timer(void *opaque) {
    GSMMs *ms = opaque;
    GSMMsL1 *l1 = &ms->l1;
    GSMNetworkClass *network_class = GSM_NETWORK_GET_CLASS(ms->network);
    uint64_t frame = l1->timer_frame;

    l1->next_frame = frame + 1;
    gsm_ms_l1_handle_frame(ms, frame);
    if (network_class->uplink_complete && l1->mode != GSM_MS_L1_OFF)
        network_class->uplink_complete(ms->network, frame % GSM_HYPERFRAME_FRAMES);
    gsm_ms_l1_schedule(ms);
}

uint32_t gsm_ms_l1_network_frame(GSMMs *ms, uint64_t frame) {
    return (frame % GSM_HYPERFRAME_FRAMES + ms->l1.fn_offset) % GSM_HYPERFRAME_FRAMES;
}

bool gsm_ms_l1_read_burst(GSMMs *ms, uint64_t frame, uint8_t timeslot, GSMBurst *burst) {
    GSMNetworkClass *network_class = GSM_NETWORK_GET_CLASS(ms->network);

    return network_class->downlink_burst(ms->network, ms->l1.arfcn, frame % GSM_HYPERFRAME_FRAMES, timeslot, burst);
}

void gsm_ms_l1_send_burst(GSMMs *ms, uint64_t frame, uint8_t timeslot, const GSMUplinkBurst *burst) {
    GSMNetworkClass *network_class = GSM_NETWORK_GET_CLASS(ms->network);

    if (network_class->uplink_burst)
        network_class->uplink_burst(ms->network, ms->l1.arfcn, frame % GSM_HYPERFRAME_FRAMES, timeslot, burst);
}

/* A burst of another block than the one in @block starts it anew; a missing burst stays erased. */
void gsm_ms_l1_collect(GSMMsL1Block *block, uint32_t start, uint32_t burst_index, const GSMBurst *burst) {
    if (!block->has_start || block->start != start || burst_index == 0) {
        block->has_start = true;
        block->start = start;
        memset(block->data, GSM_SOFT_BIT_UNKNOWN, sizeof(block->data));
    }
    if (burst)
        gsm_burst_data(burst, block->data[burst_index]);
}

bool gsm_ms_l1_in_block(uint32_t position, uint32_t start, uint32_t *burst_index) {
    if (position < start || position >= start + GSM_XCCH_BLOCK_BURSTS)
        return false;
    *burst_index = position - start;
    return true;
}

void gsm_ms_l1_init(GSMMs *ms) {
    ms->l1.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_l1_handle_timer, ms);
}

void gsm_ms_l1_finalize(GSMMs *ms) {
    timer_free(ms->l1.timer);
}

void gsm_ms_l1_start(GSMMs *ms) {
    GSMMsL1 *l1 = &ms->l1;

    *l1 = (GSMMsL1) { .timer = l1->timer };
    gsm_ms_l1_scan(ms);
}

void gsm_ms_l1_stop(GSMMs *ms) {
    ms->l1.mode = GSM_MS_L1_OFF;
    ms->l1.dedicated.channel = GSM_MS_L1_NO_CHANNEL;
    timer_del(ms->l1.timer);
}
