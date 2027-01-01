/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

GSMMs *gsm_ms_new(GSMNetwork *network, const DebugChannel *parent_dbg, const GSMMsOps *ops, void *opaque) {
    GSMMs *ms = g_new0(GSMMs, 1);

    ms->network = network;
    ms->ops = ops;
    ms->opaque = opaque;
    debug_channel_init_child(&ms->dbg, parent_dbg, "MS");
    gsm_ms_l1_init(ms);
    gsm_ms_l2_init(ms);
    gsm_ms_rr_init(ms);
    gsm_ms_mm_init(ms);
    gsm_ms_sms_init(ms);
    gsm_ms_cc_init(ms);
    gsm_ms_rlcmac_init(ms);
    gsm_ms_gmm_init(ms);
    gsm_ms_sm_init(ms);
    return ms;
}

void gsm_ms_free(GSMMs *ms) {
    gsm_ms_sm_finalize(ms);
    gsm_ms_gmm_finalize(ms);
    gsm_ms_rlcmac_finalize(ms);
    gsm_ms_cc_finalize(ms);
    gsm_ms_sms_finalize(ms);
    gsm_ms_mm_finalize(ms);
    gsm_ms_rr_finalize(ms);
    gsm_ms_l1_finalize(ms);
    debug_channel_cleanup(&ms->dbg);
    g_free(ms);
}

void gsm_ms_start(GSMMs *ms, const GSMMsSubscriber *subscriber) {
    ms->subscriber = *subscriber;
    ms->is_started = true;
    gsm_ms_l2_reset(ms);
    gsm_ms_sms_reset(ms);
    gsm_ms_ss_reset(ms);
    gsm_ms_rlcmac_reset(ms);
    gsm_ms_llc_reset(ms);
    gsm_ms_sndcp_reset(ms);
    gsm_ms_gmm_reset(ms);
    gsm_ms_mm_start(ms);
    gsm_ms_rr_start(ms);
    gsm_ms_l1_start(ms);
    ms->ops->registration(ms->opaque, GSM_MS_REGISTRATION_SEARCHING, NULL);
}

void gsm_ms_detach(GSMMs *ms) {
    if (ms->is_started)
        gsm_ms_mm_detach(ms);
}

void gsm_ms_stop(GSMMs *ms) {
    if (!ms->is_started)
        return;
    ms->is_started = false;
    gsm_ms_l1_stop(ms);
    gsm_ms_rr_stop(ms);
    gsm_ms_mm_stop(ms);
    gsm_ms_sms_stop(ms);
    gsm_ms_ss_stop(ms);
    gsm_ms_cc_stop(ms);
    gsm_ms_sm_reset(ms);
    gsm_ms_gmm_reset(ms);
    gsm_ms_rlcmac_reset(ms);
    gsm_ms_l2_reset(ms);
    ms->ops->registration(ms->opaque, GSM_MS_REGISTRATION_IDLE, NULL);
}

void gsm_ms_authenticated(
    GSMMs *ms,
    GSMMsDomain domain,
    const uint8_t sres[GSM48_SRES_BYTES],
    const uint8_t kc[GSM_KC_BYTES]
) {
    switch (domain) {
        case GSM_MS_DOMAIN_CS:
            gsm_ms_mm_handle_authenticated(ms, sres, kc);
            break;
        case GSM_MS_DOMAIN_PS:
            gsm_ms_gmm_handle_authenticated(ms, sres, kc);
            break;
    }
}
