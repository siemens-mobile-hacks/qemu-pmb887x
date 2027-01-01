/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/* 44.006 5.1: the control field of the UI frames of format B4. */
#define L2_CONTROL_UI 0x03

static void gsm_ms_l2_handle_established(
    GSMLapdm *lapdm,
    GSMLapdmSapi sapi,
    const uint8_t *_message,
    size_t _length
) {
    gsm_ms_rr_handle_l2_established(container_of(lapdm, GSMMs, l2.lapdm), sapi);
}

static void gsm_ms_l2_handle_received(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length) {
    gsm_ms_rr_handle_l2_data(container_of(lapdm, GSMMs, l2.lapdm), sapi, message, length);
}

static void gsm_ms_l2_handle_released(GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    gsm_ms_rr_handle_l2_released(container_of(lapdm, GSMMs, l2.lapdm), sapi);
}

static void gsm_ms_l2_handle_failed(GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    gsm_ms_rr_handle_l2_error(container_of(lapdm, GSMMs, l2.lapdm), sapi);
}

static const GSMLapdmOps gsm_ms_l2_ops = {
    .established = gsm_ms_l2_handle_established,
    .received = gsm_ms_l2_handle_received,
    .released = gsm_ms_l2_handle_released,
    .failed = gsm_ms_l2_handle_failed,
};

void gsm_ms_l2_init(GSMMs *ms) {
    gsm_lapdm_init(&ms->l2.lapdm, GSM_LAPDM_MOBILE, &gsm_ms_l2_ops);
}

static GSMLapdmChannel gsm_ms_l2_get_channel(GSMMs *ms) {
    return ms->l1.dedicated.channel == GSM_MS_L1_TCH_F ? GSM_LAPDM_FACCH_F : GSM_LAPDM_SDCCH;
}

void gsm_ms_l2_reset(GSMMs *ms) {
    ms->l2.is_report_due = false;
    gsm_lapdm_reset(&ms->l2.lapdm, gsm_ms_l2_get_channel(ms));
}

/* 44.018 3.4.3.1: on the new channel the main link starts over. */
void gsm_ms_l2_reestablish(GSMMs *ms) {
    ms->l2.is_report_due = false;
    gsm_lapdm_reestablish(&ms->l2.lapdm, gsm_ms_l2_get_channel(ms));
}

/* 44.006 5.1: on SACCH the network sends SI5 and SI6 in UI frames of format B4, which the stack does not use. */
void gsm_ms_l2_receive_sacch(GSMMs *ms, const uint8_t *frame, size_t length) {
    if (frame[1] != L2_CONTROL_UI)
        gsm_lapdm_receive(&ms->l2.lapdm, frame, length);
}

/*
 * 44.018 3.4.1.2: SACCH carries a measurement report at least in every second block, SAPI 3 messages of a mobile on a
 * TCH in the others.
 */
void gsm_ms_l2_transmit_sacch(GSMMs *ms, uint32_t network_frame, uint8_t *frame, size_t length) {
    GSMMsL2 *l2 = &ms->l2;
    uint8_t report[GSM_XCCH_BLOCK_BYTES];

    if (!l2->is_report_due && gsm_lapdm_transmit_sacch(&l2->lapdm, network_frame, frame, length)) {
        l2->is_report_due = true;
        return;
    }
    l2->is_report_due = false;
    size_t report_length = gsm_ms_rr_measurement_report(ms, report, length - GSM_LAPDM_HEADER_BYTES);
    gsm_lapdm_put_unit_data(&l2->lapdm, frame, length, report, report_length);
}
