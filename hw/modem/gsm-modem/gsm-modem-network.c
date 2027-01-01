/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/coroutine.h"
#include "qemu/cutils.h"
#include "qemu/main-loop.h"
#include "qemu/aio.h"
#include "hw/smartcard/gsm11.h"

#include "gsm-modem-internal.h"

/* GSM 11.11 10.3.13, 10.3.16, 10.3.17, 10.3.32 and 10.3.33: the files the stack keeps on the SIM. */
enum GsmEf {
    GSM_EF_KC = 0x6F20,
    GSM_EF_KCGPRS = 0x6F52,
    GSM_EF_LOCIGPRS = 0x6F53,
    GSM_EF_FPLMN = 0x6F7B,
    GSM_EF_LOCI = 0x6F7E,
};

/* GSM 11.11 10.3.17 and 10.3.33: the update status of EF LOCI and EF LOCIGPRS; the other values are reserved. */
enum GsmLociStatus {
    GSM_LOCI_UPDATED = 0,
    GSM_LOCI_NOT_UPDATED = 1,
    GSM_LOCI_PLMN_NOT_ALLOWED = 2,
    GSM_LOCI_AREA_NOT_ALLOWED = 3,
};

#define GSM_KC_FILE_BYTES (GSM_KC_BYTES + 1)
#define GSM_LOCI_TMSI 0
#define GSM_LOCI_LAI 4
#define GSM_LOCI_STATUS 10
#define GSM_LOCI_BYTES 11
#define GSM_LOCI_STATUS_MASK 0x07
#define GSM_KC_CKSN_MASK 0x07
/* GSM 11.11 10.3.32 and 10.3.33: EF KcGPRS is laid out as EF Kc. */
#define GSM_LOCIGPRS_PTMSI 0
#define GSM_LOCIGPRS_SIGNATURE 4
#define GSM_LOCIGPRS_RAI 7
#define GSM_LOCIGPRS_STATUS 13
#define GSM_LOCIGPRS_BYTES 14

/* 24.008 10.5.3.5a: octet 3 of a Network Name IE. */
#define NETWORK_NAME_CODING_SHIFT 4
#define NETWORK_NAME_CODING_MASK 0x07
#define NETWORK_NAME_SPARE_BITS_MASK 0x07

enum NetworkNameCoding {
    NETWORK_NAME_GSM7 = 0,
    NETWORK_NAME_UCS2 = 1,
};

typedef struct GsmModemAuthentication GsmModemAuthentication;
typedef struct GsmModemSubscriberUpdate GsmModemSubscriberUpdate;

struct GsmModemAuthentication {
    GsmModem *s;
    GSMMsDomain domain;
    uint8_t rand[GSM48_RAND_BYTES];
};

struct GsmModemSubscriberUpdate {
    GsmModem *s;
    GSMMsSubscriber subscriber;
};

/*
 * GSM 11.11 10.3.17 and 10.3.33: a SIM without valid location data reads as no TMSI or P-TMSI, a deleted LAI and
 * RAI and not updated.
 */
static GSMMsUpdateStatus gsm_modem_decode_update_status(uint8_t status) {
    switch (status & GSM_LOCI_STATUS_MASK) {
        case GSM_LOCI_UPDATED:
            return GSM_MS_UPDATED;
        case GSM_LOCI_PLMN_NOT_ALLOWED:
            return GSM_MS_PLMN_NOT_ALLOWED;
        case GSM_LOCI_AREA_NOT_ALLOWED:
            return GSM_MS_ROAMING_NOT_ALLOWED;
        default:
            return GSM_MS_NOT_UPDATED;
    }
}

static void coroutine_fn gsm_modem_read_subscriber(GsmModem *s, GSMMsSubscriber *subscriber) {
    uint8_t loci[GSM_LOCI_BYTES];
    uint8_t locigprs[GSM_LOCIGPRS_BYTES];
    uint8_t kc[GSM_KC_FILE_BYTES];
    char home_plmn[GSM_MODEM_PLMN_TEXT_SIZE];
    uint8_t fplmn[GSM_MS_FORBIDDEN_PLMNS * GSM_MS_PLMN_BYTES];

    *subscriber = (GSMMsSubscriber) {
        .tmsi = GSM48_TMSI_NONE, .cksn = GSM48_CKSN_NONE, .update_status = GSM_MS_NOT_UPDATED,
        .ptmsi = GSM48_TMSI_NONE, .gprs_cksn = GSM48_CKSN_NONE, .gprs_update_status = GSM_MS_NOT_UPDATED,
    };
    memset(subscriber->rai, GSM_MS_PLMN_FREE, sizeof(subscriber->rai));
    memset(subscriber->lai, GSM_MS_PLMN_FREE, sizeof(subscriber->lai));
    memset(subscriber->home_plmn, GSM_MS_PLMN_FREE, sizeof(subscriber->home_plmn));
    memset(subscriber->forbidden_plmns, GSM_MS_PLMN_FREE, sizeof(subscriber->forbidden_plmns));
    gsm_modem_get_home_plmn(s, home_plmn);
    gsm_modem_plmn_from_text(home_plmn, subscriber->home_plmn);
    sim_access_get_imsi_digits(&s->sim, subscriber->imsi, sizeof(subscriber->imsi));
    pstrcpy(subscriber->imei, sizeof(subscriber->imei), gsm_modem_get_imei(s));

    if (sim_access_read_binary(&s->sim, GSM_EF_LOCI, 0, loci, sizeof(loci)) == GSM11_STATUS_SUCCESS) {
        subscriber->tmsi = ldl_be_p(&loci[GSM_LOCI_TMSI]);
        memcpy(subscriber->lai, &loci[GSM_LOCI_LAI], GSM48_LAI_BYTES);
        subscriber->update_status = gsm_modem_decode_update_status(loci[GSM_LOCI_STATUS]);
    }
    if (sim_access_read_binary(&s->sim, GSM_EF_KC, 0, kc, sizeof(kc)) == GSM11_STATUS_SUCCESS) {
        memcpy(subscriber->kc, kc, GSM_KC_BYTES);
        subscriber->cksn = kc[GSM_KC_BYTES] & GSM_KC_CKSN_MASK;
    }
    if (sim_access_read_binary(&s->sim, GSM_EF_FPLMN, 0, fplmn, sizeof(fplmn)) == GSM11_STATUS_SUCCESS)
        memcpy(subscriber->forbidden_plmns, fplmn, sizeof(fplmn));
    if (sim_access_read_binary(&s->sim, GSM_EF_LOCIGPRS, 0, locigprs, sizeof(locigprs)) == GSM11_STATUS_SUCCESS) {
        subscriber->ptmsi = ldl_be_p(&locigprs[GSM_LOCIGPRS_PTMSI]);
        memcpy(subscriber->ptmsi_signature, &locigprs[GSM_LOCIGPRS_SIGNATURE], GSM48_PTMSI_SIGNATURE_BYTES);
        memcpy(subscriber->rai, &locigprs[GSM_LOCIGPRS_RAI], GSM48_RAI_BYTES);
        subscriber->gprs_update_status = gsm_modem_decode_update_status(locigprs[GSM_LOCIGPRS_STATUS]);
    }
    if (sim_access_read_binary(&s->sim, GSM_EF_KCGPRS, 0, kc, sizeof(kc)) == GSM11_STATUS_SUCCESS) {
        memcpy(subscriber->gprs_kc, kc, GSM_KC_BYTES);
        subscriber->gprs_cksn = kc[GSM_KC_BYTES] & GSM_KC_CKSN_MASK;
    }
}

static void coroutine_fn gsm_modem_run_radio_start(void *opaque) {
    GsmModem *s = opaque;
    GSMMsSubscriber subscriber;

    gsm_modem_read_subscriber(s, &subscriber);
    s->is_ms_starting = false;
    if (s->is_radio_on) {
        gsm_ms_start(s->ms, &subscriber);
    } else {
        s->is_ms_running = false;
        gsm_modem_cancel_plmn_wait(s);
        gsm_modem_finish_sim_stop(s);
    }
}

static void gsm_modem_start_radio(GsmModem *s) {
    if (s->is_ms_running)
        return;
    s->is_ms_running = true;
    s->is_ms_starting = true;
    qemu_coroutine_enter(qemu_coroutine_create(gsm_modem_run_radio_start, s));
}

/*
 * 3GPP TS 27.007 section 8.2 and GSM 11.11 section 11.2.2: +CFUN 0 switches the SIM off once the stack has detached
 * and stored its location information and cipher key on the SIM.
 */
void gsm_modem_finish_sim_stop(GsmModem *s) {
    if (!s->is_sim_stop_pending || s->is_ms_running || s->subscriber_writes)
        return;
    s->is_sim_stop_pending = false;
    sim_access_stop(&s->sim);
}

/* The radio of the stack runs while the SIM is ready, +CFUN is 1 and +COPS is not 2; switching it off detaches. */
void gsm_modem_update_radio(GsmModem *s) {
    bool is_wanted = s->ms && s->sim.state == SIM_STATE_READY && s->functionality == 1 &&
        s->cops_mode != GSM_COPS_DEREGISTER;

    if (is_wanted == s->is_radio_on)
        return;
    s->is_radio_on = is_wanted;
    s->is_ms_starting = is_wanted;
    if (is_wanted) {
        gsm_modem_start_radio(s);
    } else {
        gsm_modem_waiters_wake(&s->plmn_waiters);
        gsm_ms_detach(s->ms);
    }
}

void gsm_modem_cancel_plmn_wait(GsmModem *s) {
    gsm_modem_waiters_wake(&s->plmn_waiters);
}

static void gsm_modem_handle_network_registration(void *opaque, GSMMsRegistration state, const GSMMsCell *cell) {
    GsmModem *s = opaque;

    s->network_registration = state;
    s->has_network_cell = cell != NULL;
    if (cell)
        s->network_cell = *cell;
    DEBUG_LOG(&s->dbg, "network registration %d\n", state);
    if (state == GSM_MS_REGISTRATION_IDLE) {
        s->is_ms_running = false;
        gsm_modem_cancel_plmn_wait(s);
        gsm_modem_gprs_reset(s);
        if (s->is_radio_on)
            gsm_modem_start_radio(s);
        gsm_modem_finish_sim_stop(s);
    }
    gsm_modem_update_registration(s);
    gsm_modem_report_gprs_registration(s);
}

static void coroutine_fn gsm_modem_run_authentication(void *opaque) {
    g_autofree GsmModemAuthentication *authentication = opaque;
    GsmModem *s = authentication->s;
    uint8_t sres[GSM48_SRES_BYTES];
    uint8_t kc[GSM_KC_BYTES];

    uint16_t sw = sim_access_run_gsm_algorithm(&s->sim, authentication->rand, sres, kc);
    if (sw == GSM11_STATUS_SUCCESS && s->is_radio_on)
        gsm_ms_authenticated(s->ms, authentication->domain, sres, kc);
}

static void gsm_modem_authenticate(void *opaque, GSMMsDomain domain, const uint8_t rand[GSM48_RAND_BYTES]) {
    GsmModemAuthentication *authentication = g_new(GsmModemAuthentication, 1);

    authentication->s = opaque;
    authentication->domain = domain;
    memcpy(authentication->rand, rand, GSM48_RAND_BYTES);
    qemu_coroutine_enter(qemu_coroutine_create(gsm_modem_run_authentication, authentication));
}

static void coroutine_fn gsm_modem_write_subscriber(void *opaque) {
    g_autofree GsmModemSubscriberUpdate *update = opaque;
    const GSMMsSubscriber *subscriber = &update->subscriber;
    uint8_t loci[GSM_LOCI_BYTES] = { 0 };
    uint8_t locigprs[GSM_LOCIGPRS_BYTES];
    uint8_t kc[GSM_KC_FILE_BYTES];
    uint8_t kcgprs[GSM_KC_FILE_BYTES];

    stl_be_p(&loci[GSM_LOCI_TMSI], subscriber->tmsi);
    memcpy(&loci[GSM_LOCI_LAI], subscriber->lai, GSM48_LAI_BYTES);
    loci[GSM_LOCI_STATUS] = subscriber->update_status;
    memcpy(kc, subscriber->kc, GSM_KC_BYTES);
    kc[GSM_KC_BYTES] = subscriber->cksn;
    stl_be_p(&locigprs[GSM_LOCIGPRS_PTMSI], subscriber->ptmsi);
    memcpy(&locigprs[GSM_LOCIGPRS_SIGNATURE], subscriber->ptmsi_signature, GSM48_PTMSI_SIGNATURE_BYTES);
    memcpy(&locigprs[GSM_LOCIGPRS_RAI], subscriber->rai, GSM48_RAI_BYTES);
    locigprs[GSM_LOCIGPRS_STATUS] = subscriber->gprs_update_status;
    memcpy(kcgprs, subscriber->gprs_kc, GSM_KC_BYTES);
    kcgprs[GSM_KC_BYTES] = subscriber->gprs_cksn;
    sim_access_update_binary(&update->s->sim, GSM_EF_LOCI, 0, loci, sizeof(loci));
    sim_access_update_binary(&update->s->sim, GSM_EF_KC, 0, kc, sizeof(kc));
    sim_access_update_binary(&update->s->sim, GSM_EF_LOCIGPRS, 0, locigprs, sizeof(locigprs));
    sim_access_update_binary(&update->s->sim, GSM_EF_KCGPRS, 0, kcgprs, sizeof(kcgprs));
    sim_access_update_binary(&update->s->sim, GSM_EF_FPLMN, 0, subscriber->forbidden_plmns[0],
        sizeof(subscriber->forbidden_plmns));
    update->s->subscriber_writes--;
    gsm_modem_finish_sim_stop(update->s);
}

static void gsm_modem_update_subscriber(void *opaque, const GSMMsSubscriber *subscriber) {
    GsmModemSubscriberUpdate *update = g_new(GsmModemSubscriberUpdate, 1);

    update->s = opaque;
    update->subscriber = *subscriber;
    update->s->subscriber_writes++;
    qemu_coroutine_enter(qemu_coroutine_create(gsm_modem_write_subscriber, update));
}

/*
 * 24.008 10.5.3.5a: the first octet holds the coding scheme and the number of spare bits in the last octet; the name
 * follows in packed GSM 7-bit (23.038) or UCS2.
 */
static void gsm_modem_handle_network_name(void *opaque, bool is_full, const uint8_t *name, size_t length) {
    GsmModem *s = opaque;
    GsmModemNetworkName *target = is_full ? &s->network_full_name : &s->network_short_name;
    enum NetworkNameCoding coding = (name[0] >> NETWORK_NAME_CODING_SHIFT) & NETWORK_NAME_CODING_MASK;
    unsigned spare_bits = name[0] & NETWORK_NAME_SPARE_BITS_MASK;
    const uint8_t *text = &name[1];
    size_t text_length = length - 1;

    if (!s->has_network_cell)
        return;
    switch (coding) {
        case NETWORK_NAME_GSM7: {
            size_t count = (text_length * 8 - MIN(spare_bits, text_length * 8)) / 7;
            uint8_t septets[GSM_MODEM_NETWORK_NAME_MAX * 2];
            count = MIN(count, sizeof(septets));
            charset_unpack_gsm7(text, count, 0, septets);
            target->length = charset_gsm7_to_unicode(septets, count, target->chars, ARRAY_SIZE(target->chars));
            break;
        }
        case NETWORK_NAME_UCS2:
            target->length = MIN(text_length / 2, ARRAY_SIZE(target->chars));
            for (size_t i = 0; i < target->length; i++)
                target->chars[i] = lduw_be_p(&text[i * 2]);
            break;
        default:
            return;
    }
    memcpy(target->plmn, s->network_cell.lai, GSM_MODEM_PLMN_BYTES);
    DEBUG_LOG(&s->dbg, "network %s name, %zu characters\n", is_full ? "full" : "short", target->length);
}

static void gsm_modem_handle_plmn_list(void *opaque, const GSMMsPlmn *plmns, size_t count) {
    GsmModem *s = opaque;

    memcpy(s->plmns, plmns, count * sizeof(*plmns));
    s->plmn_count = count;
    s->plmn_searches++;
    gsm_modem_waiters_wake(&s->plmn_waiters);
}

static const GSMMsOps gsm_modem_ms_ops = {
    .registration = gsm_modem_handle_network_registration,
    .authenticate = gsm_modem_authenticate,
    .update_subscriber = gsm_modem_update_subscriber,
    .sms_sent = gsm_modem_sms_handle_sent,
    .sms_received = gsm_modem_sms_deliver,
    .ussd = gsm_modem_handle_ussd,
    .call = gsm_modem_voice_handle_call,
    .speech_channel = gsm_modem_voice_handle_channel,
    .speech_requested = gsm_modem_voice_handle_requested,
    .speech_received = gsm_modem_voice_handle_received,
    .network_name = gsm_modem_handle_network_name,
    .plmn_list = gsm_modem_handle_plmn_list,
    .gprs_registration = gsm_modem_gprs_handle_registration,
    .pdp_context = gsm_modem_gprs_handle_pdp_context,
    .gprs_received = gsm_modem_gprs_handle_packet,
};

void gsm_modem_network_init(GsmModem *s) {
    if (s->network)
        s->ms = gsm_ms_new(s->network, &s->dbg, &gsm_modem_ms_ops, s);
}

void gsm_modem_network_finalize(GsmModem *s) {
    if (s->ms)
        gsm_ms_free(s->ms);
    s->ms = NULL;
    s->is_radio_on = false;
}
