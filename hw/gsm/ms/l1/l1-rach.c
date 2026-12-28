/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/*
 * 45.002 7 Table 3: on a combined CCCH+SDCCH/4 timeslot the uplink frames that carry no SDCCH/4 or SACCH/4 are
 * RACH; on a CCCH timeslot without SDCCH every uplink frame is.
 */
static bool gsm_ms_l1_is_rach_position(bool is_combined, uint32_t position) {
    if (!is_combined)
        return true;
    return position == 4 || position == 5 || (position >= 14 && position <= 36) || position == 45 || position == 46;
}

bool gsm_ms_l1_rach_frame(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t position = gsm_ms_l1_network_frame(ms, frame) % GSM_CONTROL_MULTIFRAME_FRAMES;

    return l1->is_rach_pending && gsm_ms_l1_is_rach_position(l1->is_combined, position);
}

/*
 * 44.018 3.3.1.1.2: the access burst goes out after the random number of RACH slots RR chose, on the CCCH of the
 * CCCH group (45.002 6.5.1 iii).
 */
void gsm_ms_l1_handle_rach(GSMMs *ms, uint64_t frame) {
    GSMMsL1 *l1 = &ms->l1;

    if (!gsm_ms_l1_rach_frame(ms, frame))
        return;
    if (l1->rach_slots > 0) {
        l1->rach_slots--;
        return;
    }

    uint8_t coded[GSM_RACH_CODED_BITS];
    GSMUplinkBurst burst;
    gsm_rach_encode(l1->rach_ra, l1->bsic, coded);
    gsm_uplink_access_burst(&burst, coded);
    gsm_ms_l1_send_burst(ms, frame, l1->ccch_timeslot, &burst);
    l1->is_rach_pending = false;
    gsm_ms_rr_handle_rach_sent(ms, gsm_ms_l1_network_frame(ms, frame));
}

void gsm_ms_l1_send_rach(GSMMs *ms, uint8_t ra, uint32_t slots) {
    GSMMsL1 *l1 = &ms->l1;

    l1->rach_ra = ra;
    l1->rach_slots = slots;
    l1->is_rach_pending = true;
    gsm_ms_l1_schedule(ms);
}
