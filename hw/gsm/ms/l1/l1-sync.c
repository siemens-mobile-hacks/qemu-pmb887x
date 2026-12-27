/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-air.h"
#include "hw/gsm/ms/ms.h"

/* 45.005 2: the channels of GSM 850, P-GSM and E-GSM 900, DCS 1800 and PCS 1900. */
#define GSM_MS_GSM850_FIRST 128
#define GSM_MS_GSM850_LAST 251
#define GSM_MS_EGSM_LOW_LAST 124
#define GSM_MS_EGSM_HIGH_FIRST 975
#define GSM_MS_EGSM_HIGH_LAST 1023
#define GSM_MS_DCS1800_FIRST 512
#define GSM_MS_DCS1800_LAST 885
#define GSM_MS_PCS1900_LAST 810

/* 45.008 6.2: without a carrier the search starts again after a 51-multiframe. */
#define GSM_MS_SCAN_RETRY_FRAMES GSM_CONTROL_MULTIFRAME_FRAMES
/* Two 51-multiframes hold ten FCCH and SCH pairs; a carrier without one in that time is not a BCCH carrier. */
#define GSM_MS_SYNC_FRAMES (2 * GSM_CONTROL_MULTIFRAME_FRAMES)

static bool gsm_ms_l1_has_carrier(GSMMs *ms, uint64_t frame, uint16_t arfcn) {
    GSMNetworkClass *network_class = GSM_NETWORK_GET_CLASS(ms->network);
    GSMBurst burst;

    return network_class->downlink_burst(ms->network, arfcn, frame % GSM_HYPERFRAME_FRAMES, 0, &burst);
}

static void gsm_ms_l1_add_carriers(GSMMs *ms, uint64_t frame, uint16_t first, uint16_t last, uint16_t flags) {
    GSMMsL1 *l1 = &ms->l1;

    for (uint32_t arfcn = first; arfcn <= last && l1->carrier_count < GSM_MS_L1_CARRIERS_MAX; arfcn++) {
        if (gsm_ms_l1_has_carrier(ms, frame, arfcn | flags))
            l1->carriers[l1->carrier_count++] = arfcn | flags;
    }
}

/*
 * The power scan of 45.008 6.2 measures every channel; here the network tells which channels carry a burst at all,
 * all in one frame.
 */
void gsm_ms_l1_handle_scan(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;

    l1->carrier_count = 0;
    gsm_ms_l1_add_carriers(ms, frame, 0, GSM_MS_EGSM_LOW_LAST, 0);
    gsm_ms_l1_add_carriers(ms, frame, GSM_MS_GSM850_FIRST, GSM_MS_GSM850_LAST, 0);
    gsm_ms_l1_add_carriers(ms, frame, GSM_MS_DCS1800_FIRST, GSM_MS_DCS1800_LAST, 0);
    gsm_ms_l1_add_carriers(ms, frame, GSM_MS_EGSM_HIGH_FIRST, GSM_MS_EGSM_HIGH_LAST, 0);
    gsm_ms_l1_add_carriers(ms, frame, GSM_MS_DCS1800_FIRST, GSM_MS_PCS1900_LAST, GSM_ARFCN_PCS1900);
    DEBUG_LOG(&ms->dbg, "L1: %zu carriers\n", l1->carrier_count);

    if (l1->carrier_count == 0) {
        l1->next_frame = frame + GSM_MS_SCAN_RETRY_FRAMES;
        gsm_ms_rr_handle_search_done(ms);
        return;
    }
    l1->carrier_index = 0;
    l1->arfcn = l1->carriers[0];
    l1->sync_frames = 0;
    l1->was_fcch = false;
    l1->mode = GSM_MS_L1_SYNC;
}

static bool gsm_ms_l1_is_fcch(const GSMBurst *burst) {
    for (size_t i = 0; i < GSM_BURST_BITS; i++) {
        if (burst->bits[i])
            return false;
    }
    return true;
}

/* After the last carrier the search is over; a new one starts after a 51-multiframe unless RR picks a cell. */
static void gsm_ms_l1_next_carrier(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;

    if (++l1->carrier_index >= l1->carrier_count) {
        l1->mode = GSM_MS_L1_SCAN;
        l1->next_frame = frame + GSM_MS_SCAN_RETRY_FRAMES;
        gsm_ms_rr_handle_search_done(ms);
        return;
    }
    l1->mode = GSM_MS_L1_SYNC;
    l1->arfcn = l1->carriers[l1->carrier_index];
    l1->sync_frames = 0;
    l1->was_fcch = false;
}

void gsm_ms_l1_sync_next(GSMMs *ms) {
    gsm_ms_l1_next_carrier(ms, gsm_air_frame_count(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL)));
    gsm_ms_l1_schedule(ms);
}

/* RR picked the cell on @arfcn: synchronize to it alone. */
void gsm_ms_l1_sync_carrier(GSMMs *ms, uint16_t arfcn) {
    GSMMsL1 *l1 = &ms->l1;

    l1->carriers[0] = arfcn;
    l1->carrier_count = 1;
    l1->carrier_index = 0;
    l1->arfcn = arfcn;
    l1->sync_frames = 0;
    l1->was_fcch = false;
    l1->mode = GSM_MS_L1_SYNC;
    l1->next_frame = 0;
    gsm_ms_l1_schedule(ms);
}

/* 45.010 5: the SCH right after an FCCH burst gives the BSIC and the frame number of the cell. */
void gsm_ms_l1_handle_sync(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t network_frame;
    uint8_t bsic;
    GSMBurst burst;

    bool is_burst = gsm_ms_l1_read_burst(ms, frame, 0, &burst);
    bool was_fcch = l1->was_fcch;
    l1->was_fcch = is_burst && gsm_ms_l1_is_fcch(&burst);

    bool is_sch = is_burst && was_fcch && gsm_sch_decode(&burst, &bsic, &network_frame) &&
        network_frame % GSM_CONTROL_MULTIFRAME_FRAMES % GSM_SCH_FCCH_PERIOD == 1;
    if (!is_sch) {
        if (++l1->sync_frames >= GSM_MS_SYNC_FRAMES)
            gsm_ms_l1_next_carrier(ms, frame);
        return;
    }

    l1->bsic = bsic;
    l1->fn_offset = (network_frame + GSM_HYPERFRAME_FRAMES - frame % GSM_HYPERFRAME_FRAMES) % GSM_HYPERFRAME_FRAMES;
    l1->mode = GSM_MS_L1_CAMPED;
    DEBUG_LOG(&ms->dbg, "L1: ARFCN %u BSIC %u frame %u\n", l1->arfcn & GSM_ARFCN_NUMBER, bsic, network_frame);
    gsm_ms_rr_handle_sync(ms, l1->arfcn, bsic);
}

void gsm_ms_l1_scan(GSMMs *ms) {
    GSMMsL1 *l1 = &ms->l1;

    l1->mode = GSM_MS_L1_SCAN;
    l1->dedicated.channel = GSM_MS_L1_NO_CHANNEL;
    l1->reads_bcch = false;
    l1->reads_all_ccch = false;
    l1->is_packet = false;
    l1->is_non_drx = false;
    l1->pa_multiframes = 0;
    l1->is_rach_pending = false;
    l1->is_ciphering = false;
    gsm_ms_l1_schedule(ms);
}
