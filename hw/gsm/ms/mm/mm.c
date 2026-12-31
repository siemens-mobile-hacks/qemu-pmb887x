/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/ms/ms.h"

/* 24.008 10.5.1.4: Mobile Identity octets. */
#define MI_TYPE_MASK 0x07
#define MI_ODD 0x08
#define MI_DIGIT_SHIFT 4
#define MI_FILLER 0xF0
#define MI_TMSI_BYTES 5
#define IMEISV_SVN "00"
#define IMEI_DIGITS_WITHOUT_CHECK 14

/* 24.008 9.2: message layouts, offsets from the protocol discriminator. */
#define AUTH_REQUEST_CKSN 2
#define AUTH_REQUEST_RAND 3
#define AUTH_REQUEST_BYTES (AUTH_REQUEST_RAND + GSM48_RAND_BYTES)
#define IDENTITY_REQUEST_TYPE 2
#define LU_ACCEPT_LAI 2
#define LU_ACCEPT_OPTIONAL (LU_ACCEPT_LAI + GSM48_LAI_BYTES)
#define LU_REJECT_CAUSE 2
#define TMSI_REALLOCATION_LAI 2
#define TMSI_REALLOCATION_IDENTITY (TMSI_REALLOCATION_LAI + GSM48_LAI_BYTES)
#define LU_REQUEST_TYPE_CKSN_SHIFT 4

/*
 * 24.008 10.5.3.3: the CM service types of short message service, supplementary service activation and mobile
 * originating call establishment.
 */
static const uint8_t CM_SERVICE_TYPES[GSM_MS_CM_SERVICES] = {
    [GSM_MS_CM_SMS] = 4,
    [GSM_MS_CM_SS] = 8,
    [GSM_MS_CM_CC] = 1,
};

/* 24.008 Table 9.2.18: the information elements of MM Information; the time zone and time are TV, the rest TLV. */
#define MM_INFO_LOCAL_TIME_ZONE_BYTES 2
#define MM_INFO_UNIVERSAL_TIME_BYTES 8

typedef enum MmInfoIei MmInfoIei;

enum MmInfoIei {
    MM_INFO_FULL_NAME_IEI = 0x43,
    MM_INFO_SHORT_NAME_IEI = 0x45,
    MM_INFO_LOCAL_TIME_ZONE_IEI = 0x46,
    MM_INFO_UNIVERSAL_TIME_IEI = 0x47,
};

/* 24.008 11.2: T3211 retries a failed update after 15 s; after four attempts the mobile waits for T3212. */
#define T3210_NS (20 * NANOSECONDS_PER_SECOND)
#define T3211_NS (15 * NANOSECONDS_PER_SECOND)
#define MM_MAX_ATTEMPTS 4
#define T3212_DECIHOUR_NS (6 * 60 * NANOSECONDS_PER_SECOND)
#define T3220_NS (5 * NANOSECONDS_PER_SECOND)
#define T3230_NS (15 * NANOSECONDS_PER_SECOND)
#define T3240_NS (10 * NANOSECONDS_PER_SECOND)

static size_t gsm_ms_mm_put_digits(GSM48MobileIdentityType type, const char *digits, uint8_t *identity) {
    size_t count = strlen(digits);
    size_t length = count / 2 + 1;

    identity[0] = length;
    identity[1] = ((digits[0] - '0') << MI_DIGIT_SHIFT) | (count % 2 ? MI_ODD : 0) | type;
    for (size_t i = 1; i < count; i += 2) {
        uint8_t high = i + 1 < count ? (digits[i + 1] - '0') << MI_DIGIT_SHIFT : MI_FILLER;
        identity[1 + (i + 1) / 2] = high | (digits[i] - '0');
    }
    return 1 + length;
}

/* 24.008 4.4.3 and 9.2.15: the TMSI when one is allocated, the IMSI otherwise. */
size_t gsm_ms_mm_put_identity(GSMMs *ms, uint32_t tmsi, uint8_t *identity) {
    if (tmsi == GSM48_TMSI_NONE)
        return gsm_ms_mm_put_digits(GSM48_MI_IMSI, ms->subscriber.imsi, identity);
    identity[0] = MI_TMSI_BYTES;
    identity[1] = MI_FILLER | GSM48_MI_TMSI;
    stl_be_p(&identity[2], tmsi);
    return 1 + MI_TMSI_BYTES;
}

/* 24.008 10.5.5.9: the identity type of an Identity Request, an IMSI for an unknown one. */
size_t gsm_ms_mm_put_requested_identity(GSMMs *ms, uint8_t type, uint32_t tmsi, uint8_t *identity) {
    switch (type & MI_TYPE_MASK) {
        case GSM48_MI_IMEI:
            return gsm_ms_mm_put_digits(GSM48_MI_IMEI, ms->subscriber.imei, identity);
        case GSM48_MI_IMEISV:
            return gsm_ms_mm_put_imeisv(ms, identity);
        case GSM48_MI_TMSI:
            return gsm_ms_mm_put_identity(ms, tmsi, identity);
        default:
            return gsm_ms_mm_put_digits(GSM48_MI_IMSI, ms->subscriber.imsi, identity);
    }
}

size_t gsm_ms_mm_put_imeisv(GSMMs *ms, uint8_t *identity) {
    char digits[IMEI_DIGITS_WITHOUT_CHECK + sizeof(IMEISV_SVN)];

    snprintf(digits, sizeof(digits), "%.*s%s", IMEI_DIGITS_WITHOUT_CHECK, ms->subscriber.imei, IMEISV_SVN);
    return gsm_ms_mm_put_digits(GSM48_MI_IMEISV, digits, identity);
}

bool gsm_ms_mm_matches_identity(GSMMs *ms, const uint8_t *identity, size_t length) {
    uint8_t encoded[1 + GSM48_MOBILE_IDENTITY_MAX];

    if (length == 0)
        return false;
    switch (identity[0] & MI_TYPE_MASK) {
        case GSM48_MI_TMSI:
            return length == MI_TMSI_BYTES && ms->subscriber.tmsi != GSM48_TMSI_NONE &&
                ldl_be_p(&identity[1]) == ms->subscriber.tmsi;
        case GSM48_MI_IMSI: {
            size_t encoded_length = gsm_ms_mm_put_digits(GSM48_MI_IMSI, ms->subscriber.imsi, encoded) - 1;
            return length == encoded_length && memcmp(identity, &encoded[1], length) == 0;
        }
        default:
            return false;
    }
}

static GSMMsCell gsm_ms_mm_cell(GSMMs *ms) {
    GSMMsRrCell *cell = &ms->rr.cell;
    GSMMsCell reported = { .arfcn = cell->arfcn, .bsic = cell->bsic, .cell_identity = cell->cell_identity };

    memcpy(reported.lai, cell->lai, GSM48_LAI_BYTES);
    return reported;
}

static void gsm_ms_mm_report(GSMMs *ms, GSMMsRegistration registration) {
    GSMMsMm *mm = &ms->mm;
    bool has_cell = mm->state != GSM_MS_MM_NO_CELL;
    GSMMsCell cell = gsm_ms_mm_cell(ms);

    ms->ops->registration(ms->opaque, registration, has_cell ? &cell : NULL);
}

/* 27.007 7.2: registered in the home PLMN of the SIM, or roaming in another one. */
static void gsm_ms_mm_report_registered(GSMMs *ms) {
    bool is_home = memcmp(ms->rr.cell.lai, ms->subscriber.home_plmn, GSM_MS_PLMN_BYTES) == 0;

    gsm_ms_mm_report(ms, is_home ? GSM_MS_REGISTRATION_HOME : GSM_MS_REGISTRATION_ROAMING);
}

bool gsm_ms_mm_is_forbidden_plmn(GSMMs *ms, const uint8_t *plmn) {
    for (size_t i = 0; i < GSM_MS_FORBIDDEN_PLMNS; i++) {
        if (!memcmp(ms->subscriber.forbidden_plmns[i], plmn, GSM_MS_PLMN_BYTES))
            return true;
    }
    return false;
}

/*
 * 23.122 3.1: the home PLMN never goes on the forbidden list. GSM 11.11 10.3.16: the new PLMN goes to the fourth
 * position and the list shifts, losing its first entry only when no entry is free.
 */
static void gsm_ms_mm_forbid_plmn(GSMMs *ms, const uint8_t *plmn) {
    uint8_t (*plmns)[GSM_MS_PLMN_BYTES] = ms->subscriber.forbidden_plmns;
    bool is_home = !memcmp(plmn, ms->subscriber.home_plmn, GSM_MS_PLMN_BYTES);
    size_t lost = 0;

    if (is_home || gsm_ms_mm_is_forbidden_plmn(ms, plmn))
        return;
    while (lost < GSM_MS_FORBIDDEN_PLMNS - 1 && plmns[lost][0] != GSM_MS_PLMN_FREE)
        lost++;
    if (plmns[lost][0] != GSM_MS_PLMN_FREE)
        lost = 0;
    memmove(plmns[lost], plmns[lost + 1], (GSM_MS_FORBIDDEN_PLMNS - 1 - lost) * GSM_MS_PLMN_BYTES);
    memcpy(plmns[GSM_MS_FORBIDDEN_PLMNS - 1], plmn, GSM_MS_PLMN_BYTES);
}

/* 23.122 3.1: a successful registration takes the PLMN off the forbidden list. */
static void gsm_ms_mm_allow_plmn(GSMMs *ms, const uint8_t *plmn) {
    for (size_t i = 0; i < GSM_MS_FORBIDDEN_PLMNS; i++) {
        if (!memcmp(ms->subscriber.forbidden_plmns[i], plmn, GSM_MS_PLMN_BYTES))
            memset(ms->subscriber.forbidden_plmns[i], GSM_MS_PLMN_FREE, GSM_MS_PLMN_BYTES);
    }
}

static bool gsm_ms_mm_is_forbidden_la(GSMMs *ms, const uint8_t *lai) {
    for (size_t i = 0; i < ms->mm.forbidden_la_count; i++) {
        if (!memcmp(ms->mm.forbidden_las[i], lai, GSM48_LAI_BYTES))
            return true;
    }
    return false;
}

/* 24.008 4.4.4.7: the forbidden location areas live until the radio goes off; a full list loses its oldest entry. */
static void gsm_ms_mm_forbid_la(GSMMs *ms, const uint8_t *lai) {
    GSMMsMm *mm = &ms->mm;

    if (gsm_ms_mm_is_forbidden_la(ms, lai))
        return;
    if (mm->forbidden_la_count == GSM_MS_MM_FORBIDDEN_LAS) {
        memmove(mm->forbidden_las[0], mm->forbidden_las[1], (GSM_MS_MM_FORBIDDEN_LAS - 1) * GSM48_LAI_BYTES);
        mm->forbidden_la_count--;
    }
    memcpy(mm->forbidden_las[mm->forbidden_la_count++], lai, GSM48_LAI_BYTES);
}

/*
 * 23.122 4.4.3.1: by hand only the selected PLMN; automatically the registered PLMN first, then the home PLMN,
 * then any other that is not forbidden. Returns the rank, lower first, or -1 for a cell not to camp on.
 */
int gsm_ms_mm_rank_cell(GSMMs *ms, const uint8_t *lai) {
    GSMMsMm *mm = &ms->mm;
    const GSMMsSubscriber *subscriber = &ms->subscriber;

    if (gsm_ms_mm_is_forbidden_la(ms, lai))
        return -1;
    if (mm->is_manual)
        return memcmp(lai, mm->selected_plmn, GSM_MS_PLMN_BYTES) ? -1 : 0;
    if (gsm_ms_mm_is_forbidden_plmn(ms, lai))
        return -1;
    if (!memcmp(lai, subscriber->lai, GSM_MS_PLMN_BYTES))
        return 0;
    return memcmp(lai, subscriber->home_plmn, GSM_MS_PLMN_BYTES) ? 2 : 1;
}

static void gsm_ms_mm_start_selection(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;

    mm->state = GSM_MS_MM_NO_CELL;
    mm->needs_selection = !gsm_ms_rr_search(ms);
    if (!mm->needs_selection)
        gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_SEARCHING);
}

bool gsm_ms_select_plmn(GSMMs *ms, const uint8_t *plmn) {
    GSMMsMm *mm = &ms->mm;

    mm->is_manual = plmn != NULL;
    if (plmn)
        memcpy(mm->selected_plmn, plmn, GSM_MS_PLMN_BYTES);
    if (!ms->is_started || mm->is_sim_invalid || mm->state == GSM_MS_MM_DETACHING)
        return false;
    gsm_ms_mm_start_selection(ms);
    return true;
}

bool gsm_ms_list_plmns(GSMMs *ms) {
    if (!ms->is_started || ms->mm.state == GSM_MS_MM_DETACHING)
        return false;
    ms->mm.needs_listing = !gsm_ms_rr_search(ms);
    return true;
}

static void gsm_ms_mm_start_t3212(GSMMs *ms) {
    uint8_t t3212 = ms->rr.cell.t3212;

    if (t3212 == 0) {
        timer_del(ms->mm.timer);
        return;
    }
    timer_mod(ms->mm.timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + t3212 * T3212_DECIHOUR_NS);
}

/* 24.008 4.4.4.7 and 4.4.4.9: the TMSI, LAI and cipher key sequence number go with the update status. */
static void gsm_ms_mm_forget_location(GSMMs *ms, GSMMsUpdateStatus status) {
    GSMMsSubscriber *subscriber = &ms->subscriber;

    subscriber->tmsi = GSM48_TMSI_NONE;
    subscriber->cksn = GSM48_CKSN_NONE;
    memset(subscriber->lai, GSM_MS_PLMN_FREE, GSM48_LAI_BYTES);
    subscriber->update_status = status;
    ms->ops->update_subscriber(ms->opaque, subscriber);
}

/* 24.008 4.4.4.6, 4.4.4.7 and 4.5.3.1: with no MM connection left the mobile waits T3240 for the RR release. */
static void gsm_ms_mm_wait_release(GSMMs *ms) {
    if (gsm_ms_rr_is_connected(ms))
        timer_mod(ms->mm.connection_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3240_NS);
}

/* 24.008 4.4.4.1: Location Updating Request with the stored LAI and the TMSI or IMSI; T3210 guards the answer. */
static void gsm_ms_mm_start_update(GSMMs *ms, GSM48LocationUpdatingType type) {
    GSMMsMm *mm = &ms->mm;
    uint8_t message[GSM48_L3_HEADER_BYTES + 1 + GSM48_LAI_BYTES + GSM48_CLASSMARK_1_BYTES + 1 +
        GSM48_MOBILE_IDENTITY_MAX];
    size_t length = 0;

    mm->update_type = type;
    mm->is_update_pending = ms->rr.state != GSM_MS_RR_IDLE;
    if (mm->is_update_pending)
        return;
    message[length++] = GSM48_PD_MM;
    message[length++] = GSM48_MT_MM_LOCATION_UPDATING_REQUEST;
    message[length++] = (ms->subscriber.cksn << LU_REQUEST_TYPE_CKSN_SHIFT) | type;
    memcpy(&message[length], ms->subscriber.lai, GSM48_LAI_BYTES);
    length += GSM48_LAI_BYTES;
    gsm_ms_rr_put_classmark1(ms, &message[length++]);
    length += gsm_ms_mm_put_identity(ms, ms->subscriber.tmsi, &message[length]);

    mm->state = GSM_MS_MM_UPDATING;
    timer_del(mm->connection_timer);
    timer_mod(mm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3210_NS);
    DEBUG_LOG(&ms->dbg, "MM: location updating, type %u\n", type);
    gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_SEARCHING);
    gsm_ms_rr_establish(ms, GSM_MS_RR_CAUSE_LOCATION_UPDATING, message, length);
}

/*
 * 24.008 4.4.4.9: an update that failed with the stored LAI of the cell and the SIM updated keeps the service until
 * T3211 retries it; otherwise the location is forgotten and T3211, or T3212 after four attempts, retries.
 */
static void gsm_ms_mm_retry_later(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;
    bool is_same_area = memcmp(ms->subscriber.lai, ms->rr.cell.lai, GSM48_LAI_BYTES) == 0;

    mm->attempts++;
    if (mm->attempts < MM_MAX_ATTEMPTS && ms->subscriber.update_status == GSM_MS_UPDATED && is_same_area) {
        mm->state = GSM_MS_MM_REGISTERED;
        timer_mod(mm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3211_NS);
        gsm_ms_mm_report_registered(ms);
        return;
    }
    gsm_ms_mm_forget_location(ms, GSM_MS_NOT_UPDATED);
    mm->state = GSM_MS_MM_UPDATE_NEEDED;
    if (mm->attempts < MM_MAX_ATTEMPTS) {
        timer_mod(mm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3211_NS);
    } else {
        gsm_ms_mm_start_t3212(ms);
    }
    gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_SEARCHING);
}

/* 24.008 4.3.4.1: IMSI Detach Indication goes out on the RR connection, or on a new one when there is none. */
static void gsm_ms_mm_send_detach(GSMMs *ms) {
    uint8_t message[GSM48_L3_HEADER_BYTES + GSM48_CLASSMARK_1_BYTES + 1 + GSM48_MOBILE_IDENTITY_MAX];
    size_t length = 0;

    message[length++] = GSM48_PD_MM;
    message[length++] = GSM48_MT_MM_IMSI_DETACH_INDICATION;
    gsm_ms_rr_put_classmark1(ms, &message[length++]);
    length += gsm_ms_mm_put_identity(ms, ms->subscriber.tmsi, &message[length]);

    DEBUG_LOG(&ms->dbg, "MM: IMSI detach\n");
    if (gsm_ms_rr_is_connected(ms)) {
        gsm_ms_rr_send(ms, message, length);
    } else {
        gsm_ms_rr_establish(ms, GSM_MS_RR_CAUSE_OTHER_SDCCH, message, length);
    }
}

static void gsm_ms_mm_notify_connection(GSMMs *ms, GSMMsCmService service, bool is_accepted) {
    switch (service) {
        case GSM_MS_CM_SMS:
            gsm_ms_sms_handle_connection(ms, is_accepted);
            break;
        case GSM_MS_CM_SS:
            gsm_ms_ss_handle_connection(ms, is_accepted);
            break;
        case GSM_MS_CM_CC:
            gsm_ms_cc_handle_connection(ms, is_accepted);
            break;
    }
}

/* The next CM entity that waited for its CM Service Request asks again. */
static void gsm_ms_mm_request_pending(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;

    for (GSMMsCmService service = 0; service < GSM_MS_CM_SERVICES; service++) {
        if (mm->pending_services & BIT(service)) {
            mm->pending_services &= ~BIT(service);
            gsm_ms_mm_request_connection(ms, service);
            return;
        }
    }
}

/* 24.008 4.4.1: an update is needed when the SIM is not updated in the cell's location area. */
void gsm_ms_mm_handle_cell(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;
    GSMMsSubscriber *subscriber = &ms->subscriber;
    bool is_same_area = memcmp(subscriber->lai, ms->rr.cell.lai, GSM48_LAI_BYTES) == 0;

    if (mm->state == GSM_MS_MM_DETACHING) {
        if (mm->is_detach_pending) {
            mm->is_detach_pending = false;
            gsm_ms_mm_send_detach(ms);
        }
        return;
    }
    if (mm->state == GSM_MS_MM_DENIED) {
        gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_DENIED);
        return;
    }
    if (mm->state == GSM_MS_MM_UPDATING || mm->state == GSM_MS_MM_CONNECTED)
        return;
    if (subscriber->update_status != GSM_MS_UPDATED || !is_same_area) {
        gsm_ms_mm_start_update(ms, GSM48_LU_NORMAL);
        return;
    }
    if (!mm->is_attached && ms->rr.cell.is_attach_allowed) {
        gsm_ms_mm_start_update(ms, GSM48_LU_IMSI_ATTACH);
        return;
    }
    if (mm->is_update_pending) {
        gsm_ms_mm_start_update(ms, mm->update_type);
        return;
    }
    mm->state = GSM_MS_MM_REGISTERED;
    if (!timer_pending(mm->timer))
        gsm_ms_mm_start_t3212(ms);
    gsm_ms_mm_report_registered(ms);
    gsm_ms_mm_request_pending(ms);
}

/* Without a cell a detach waits for T3220. */
void gsm_ms_mm_handle_no_cell(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;

    if (mm->state == GSM_MS_MM_DETACHING)
        return;
    if (mm->state != GSM_MS_MM_DENIED)
        mm->state = GSM_MS_MM_NO_CELL;
    gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_SEARCHING);
}

/*
 * 24.008 4.5.1.1 and 4.5.1.2: the answer to a CM Service Request stops T3230; without an MM connection left the mobile
 * waits for the RR release. A CM entity that waited for this request asks next, on a new RR connection when the
 * establishment failed.
 */
static void gsm_ms_mm_end_connection(GSMMs *ms, bool is_accepted) {
    GSMMsMm *mm = &ms->mm;
    GSMMsCmService service = mm->requested_service;

    DEBUG_LOG(&ms->dbg, "MM: connection %s\n", is_accepted ? "accepted" : "refused");
    timer_del(mm->connection_timer);
    if (is_accepted)
        mm->connected_services |= BIT(service);
    mm->state = mm->connected_services ? GSM_MS_MM_CONNECTED : GSM_MS_MM_REGISTERED;
    if (!mm->connected_services)
        gsm_ms_mm_wait_release(ms);
    gsm_ms_mm_notify_connection(ms, service, is_accepted);
    gsm_ms_mm_request_pending(ms);
}

/*
 * 24.008 4.5.1.1: CM Service Request asks for an MM connection for the CM entity @service, on the RR connection when
 * one is up, also beside the MM connection of another entity; a connection being set up or released, and the request
 * of another entity, are waited for. When the network releases the reused connection before it answers, the request
 * goes out again on a new one.
 */
void gsm_ms_mm_request_connection(GSMMs *ms, GSMMsCmService service) {
    GSMMsMm *mm = &ms->mm;
    uint8_t message[GSM48_L3_HEADER_BYTES + 1 + 1 + GSM48_CLASSMARK_2_BYTES + 1 + GSM48_MOBILE_IDENTITY_MAX];
    size_t length = 0;

    if (mm->connected_services & BIT(service)) {
        gsm_ms_mm_notify_connection(ms, service, true);
        return;
    }
    if (mm->state == GSM_MS_MM_CONNECTING) {
        mm->pending_services |= BIT(service);
        return;
    }
    if (mm->state != GSM_MS_MM_REGISTERED && mm->state != GSM_MS_MM_CONNECTED) {
        gsm_ms_mm_notify_connection(ms, service, false);
        return;
    }
    message[length++] = GSM48_PD_MM;
    message[length++] = GSM48_MT_MM_CM_SERVICE_REQUEST;
    message[length++] = (ms->subscriber.cksn << LU_REQUEST_TYPE_CKSN_SHIFT) | CM_SERVICE_TYPES[service];
    length += gsm_ms_rr_put_classmark2(ms, &message[length]);
    length += gsm_ms_mm_put_identity(ms, ms->subscriber.tmsi, &message[length]);

    DEBUG_LOG(&ms->dbg, "MM: CM service request, type %u\n", CM_SERVICE_TYPES[service]);
    if (gsm_ms_rr_is_connected(ms)) {
        mm->state = GSM_MS_MM_CONNECTING;
        mm->requested_service = service;
        mm->is_request_reusing = true;
        timer_mod(mm->connection_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3230_NS);
        gsm_ms_rr_send(ms, message, length);
    } else if (ms->rr.state == GSM_MS_RR_IDLE) {
        mm->state = GSM_MS_MM_CONNECTING;
        mm->requested_service = service;
        mm->is_request_reusing = false;
        GSMMsRrCause cause =
            service == GSM_MS_CM_CC ? GSM_MS_RR_CAUSE_ORIGINATING_CALL : GSM_MS_RR_CAUSE_OTHER_SDCCH;
        gsm_ms_rr_establish(ms, cause, message, length);
    } else {
        mm->pending_services |= BIT(service);
    }
}

/* 24.008 4.5.1.2: ciphering started on a CM Service Request also accepts the service. */
void gsm_ms_mm_handle_ciphering(GSMMs *ms) {
    if (ms->mm.state == GSM_MS_MM_CONNECTING)
        gsm_ms_mm_end_connection(ms, true);
}

/* 24.008 4.5.1.3: the first CM message of the network on the RR connection is an MM connection. */
void gsm_ms_mm_accept_connection(GSMMs *ms, GSMMsCmService service) {
    GSMMsMm *mm = &ms->mm;

    mm->connected_services |= BIT(service);
    if (mm->state != GSM_MS_MM_REGISTERED)
        return;
    mm->state = GSM_MS_MM_CONNECTED;
    timer_del(mm->connection_timer);
}

/* 24.008 4.5.3.1: a CM entity releases its MM connection once its transaction has ended. */
void gsm_ms_mm_release_connection(GSMMs *ms, GSMMsCmService service) {
    GSMMsMm *mm = &ms->mm;

    mm->pending_services &= ~BIT(service);
    if (!(mm->connected_services & BIT(service)))
        return;
    mm->connected_services &= ~BIT(service);
    if (mm->state != GSM_MS_MM_CONNECTED || mm->connected_services)
        return;
    mm->state = GSM_MS_MM_REGISTERED;
    gsm_ms_mm_wait_release(ms);
}

/*
 * 24.008 4.5.1.7: a CM entity gives up its accepted MM connection before its first message; beside another MM
 * connection it is only released.
 */
void gsm_ms_mm_abort_connection(GSMMs *ms, GSMMsCmService service) {
    uint8_t message[] = { GSM48_PD_MM, GSM48_MT_MM_CM_SERVICE_ABORT };

    if (ms->mm.connected_services == BIT(service))
        gsm_ms_rr_send(ms, message, sizeof(message));
    gsm_ms_mm_release_connection(ms, service);
}

/*
 * The main link is up: a waiting detach or CM Service Request goes out on the new connection, and a CM Service Request
 * sent in the SABM starts T3230 (24.008 4.5.1.1). An IMSI Detach Indication sent in the SABM leaves the release of
 * the channel to the network until T3220 (24.008 4.3.4.3).
 */
void gsm_ms_mm_handle_established(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;

    if (mm->state == GSM_MS_MM_DETACHING && mm->is_detach_pending) {
        mm->is_detach_pending = false;
        gsm_ms_mm_send_detach(ms);
    } else if (mm->state == GSM_MS_MM_REGISTERED && mm->pending_services) {
        gsm_ms_mm_request_pending(ms);
    } else if (mm->state == GSM_MS_MM_CONNECTING) {
        timer_mod(mm->connection_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3230_NS);
    }
}

/*
 * 24.008 4.4.4.9 b: an update whose access got an Immediate Assignment Reject, or that T3122 kept from starting, is
 * not counted as an attempt; it starts again when T3122 has run out.
 */
static void gsm_ms_mm_handle_update_failure(GSMMs *ms, bool is_rejected) {
    GSMMsMm *mm = &ms->mm;

    if (!is_rejected) {
        gsm_ms_mm_retry_later(ms);
        return;
    }
    mm->state = GSM_MS_MM_UPDATE_NEEDED;
    timer_mod(mm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + gsm_ms_rr_get_wait_ns(ms, &ms->rr.t3122));
}

void gsm_ms_mm_handle_establish_failure(GSMMs *ms, bool is_rejected) {
    if (ms->mm.state == GSM_MS_MM_DETACHING) {
        gsm_ms_stop(ms);
    } else if (ms->mm.state == GSM_MS_MM_CONNECTING) {
        gsm_ms_mm_end_connection(ms, false);
    } else if (ms->mm.state == GSM_MS_MM_UPDATING) {
        gsm_ms_mm_handle_update_failure(ms, is_rejected);
    }
}

/* The RR connection is gone with its MM connections: the CM transactions on them have ended and what waited goes on. */
void gsm_ms_mm_handle_released(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;

    timer_del(mm->connection_timer);
    mm->connected_services = 0;
    gsm_ms_sms_handle_released(ms);
    gsm_ms_ss_handle_released(ms);
    gsm_ms_cc_handle_released(ms);
    switch (mm->state) {
        case GSM_MS_MM_DETACHING:
            if (!mm->is_detach_pending) {
                gsm_ms_stop(ms);
                return;
            }
            break;
        case GSM_MS_MM_UPDATING:
            gsm_ms_mm_retry_later(ms);
            break;
        case GSM_MS_MM_CONNECTING:
            if (mm->is_request_reusing) {
                mm->state = GSM_MS_MM_REGISTERED;
                gsm_ms_mm_request_connection(ms, mm->requested_service);
            } else {
                gsm_ms_mm_end_connection(ms, false);
            }
            break;
        case GSM_MS_MM_CONNECTED:
            mm->state = GSM_MS_MM_REGISTERED;
            if (!mm->is_update_pending && mm->attempts == 0)
                gsm_ms_mm_start_t3212(ms);
            break;
        default:
            break;
    }
    gsm_ms_mm_handle_idle(ms);
}

/* RR is idle: after a release or a packet access, a waiting selection, search, detach, update or request goes on. */
void gsm_ms_mm_handle_idle(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;

    if (mm->needs_selection) {
        mm->needs_selection = false;
        mm->needs_listing = false;
        gsm_ms_mm_start_selection(ms);
        return;
    }
    bool is_connection_waiting = mm->state == GSM_MS_MM_REGISTERED && mm->pending_services;
    if (mm->needs_listing && !is_connection_waiting && mm->state != GSM_MS_MM_DETACHING) {
        mm->needs_listing = false;
        gsm_ms_rr_search(ms);
    }
    switch (mm->state) {
        case GSM_MS_MM_DETACHING:
            if (mm->is_detach_pending) {
                mm->is_detach_pending = false;
                gsm_ms_mm_send_detach(ms);
            }
            break;
        case GSM_MS_MM_REGISTERED:
        case GSM_MS_MM_UPDATE_NEEDED:
            if (mm->is_update_pending) {
                gsm_ms_mm_start_update(ms, mm->update_type);
            } else if (is_connection_waiting) {
                gsm_ms_mm_request_pending(ms);
            }
            break;
        default:
            break;
    }
}

static void gsm_ms_mm_handle_authentication(GSMMs *ms, const uint8_t *message, size_t length) {
    if (length < AUTH_REQUEST_BYTES)
        return;
    ms->mm.cksn = message[AUTH_REQUEST_CKSN] & GSM48_CKSN_MASK;
    ms->mm.is_authenticating = true;
    DEBUG_LOG(&ms->dbg, "MM: authentication request\n");
    ms->ops->authenticate(ms->opaque, GSM_MS_DOMAIN_CS, &message[AUTH_REQUEST_RAND]);
}

void gsm_ms_mm_handle_authenticated(GSMMs *ms, const uint8_t sres[GSM48_SRES_BYTES], const uint8_t kc[GSM_KC_BYTES]) {
    uint8_t response[GSM48_L3_HEADER_BYTES + GSM48_SRES_BYTES] = {
        GSM48_PD_MM, GSM48_MT_MM_AUTHENTICATION_RESPONSE
    };

    if (!ms->mm.is_authenticating)
        return;
    ms->mm.is_authenticating = false;
    DEBUG_LOG(&ms->dbg, "MM: authentication response\n");
    memcpy(ms->subscriber.kc, kc, GSM_KC_BYTES);
    ms->subscriber.cksn = ms->mm.cksn;
    ms->ops->update_subscriber(ms->opaque, &ms->subscriber);
    memcpy(&response[GSM48_L3_HEADER_BYTES], sres, GSM48_SRES_BYTES);
    gsm_ms_rr_send(ms, response, sizeof(response));
}

static void gsm_ms_mm_handle_identity(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t response[GSM48_L3_HEADER_BYTES + 1 + GSM48_MOBILE_IDENTITY_MAX] = {
        GSM48_PD_MM, GSM48_MT_MM_IDENTITY_RESPONSE
    };
    size_t response_length = GSM48_L3_HEADER_BYTES;

    if (length <= IDENTITY_REQUEST_TYPE)
        return;
    response_length += gsm_ms_mm_put_requested_identity(ms, message[IDENTITY_REQUEST_TYPE], ms->subscriber.tmsi,
        &response[response_length]);
    gsm_ms_rr_send(ms, response, response_length);
}

/* 24.008 4.3.1 and 4.4.4.6: a new TMSI is stored and confirmed; an IMSI in its place deletes the TMSI. */
static void gsm_ms_mm_take_identity(GSMMs *ms, const uint8_t *identity, size_t length) {
    static const uint8_t complete[] = { GSM48_PD_MM, GSM48_MT_MM_TMSI_REALLOCATION_COMPLETE };

    if (length == MI_TMSI_BYTES && (identity[0] & MI_TYPE_MASK) == GSM48_MI_TMSI) {
        ms->subscriber.tmsi = ldl_be_p(&identity[1]);
        gsm_ms_rr_send(ms, complete, sizeof(complete));
    } else if (length > 0 && (identity[0] & MI_TYPE_MASK) == GSM48_MI_IMSI) {
        ms->subscriber.tmsi = GSM48_TMSI_NONE;
    }
}

static void gsm_ms_mm_handle_accept(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsMm *mm = &ms->mm;
    GSMMsSubscriber *subscriber = &ms->subscriber;

    if (mm->state != GSM_MS_MM_UPDATING || length < LU_ACCEPT_OPTIONAL)
        return;
    memcpy(subscriber->lai, &message[LU_ACCEPT_LAI], GSM48_LAI_BYTES);
    if (length > LU_ACCEPT_OPTIONAL + 1 && message[LU_ACCEPT_OPTIONAL] == GSM48_MOBILE_IDENTITY_IEI) {
        size_t identity_length = message[LU_ACCEPT_OPTIONAL + 1];
        if (LU_ACCEPT_OPTIONAL + 2 + identity_length <= length)
            gsm_ms_mm_take_identity(ms, &message[LU_ACCEPT_OPTIONAL + 2], identity_length);
    }
    subscriber->update_status = GSM_MS_UPDATED;
    gsm_ms_mm_allow_plmn(ms, subscriber->lai);
    ms->ops->update_subscriber(ms->opaque, subscriber);

    mm->is_attached = true;
    mm->attempts = 0;
    mm->state = GSM_MS_MM_REGISTERED;
    gsm_ms_mm_start_t3212(ms);
    gsm_ms_mm_wait_release(ms);
    DEBUG_LOG(&ms->dbg, "MM: location updating accepted\n");
    gsm_ms_mm_report_registered(ms);
}

/*
 * 24.008 4.4.4.7: causes 11 to 13 and 15 forbid the PLMN or the location area; the mobile then selects again, but
 * by hand it stays without service until the user picks another PLMN.
 */
static void gsm_ms_mm_handle_area_reject(GSMMs *ms, uint8_t cause) {
    GSMMsMm *mm = &ms->mm;

    if (cause == GSM48_REJECT_PLMN_NOT_ALLOWED) {
        gsm_ms_mm_forbid_plmn(ms, ms->rr.cell.lai);
        gsm_ms_mm_forget_location(ms, GSM_MS_PLMN_NOT_ALLOWED);
    } else {
        gsm_ms_mm_forbid_la(ms, ms->rr.cell.lai);
        gsm_ms_mm_forget_location(ms, GSM_MS_ROAMING_NOT_ALLOWED);
    }
    mm->attempts = 0;
    if (mm->is_manual) {
        mm->state = GSM_MS_MM_DENIED;
        gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_DENIED);
        return;
    }
    mm->state = GSM_MS_MM_NO_CELL;
    mm->needs_selection = true;
}

/* 24.008 4.4.4.7: other causes leave the update to the release of the connection and 4.4.4.9. */
static void gsm_ms_mm_handle_reject(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsMm *mm = &ms->mm;
    uint8_t cause = length > LU_REJECT_CAUSE ? message[LU_REJECT_CAUSE] : 0;

    if (mm->state != GSM_MS_MM_UPDATING)
        return;
    DEBUG_LOG(&ms->dbg, "MM: location updating rejected, cause %u\n", cause);
    gsm_ms_mm_wait_release(ms);
    switch (cause) {
        case GSM48_REJECT_IMSI_UNKNOWN_IN_HLR:
        case GSM48_REJECT_ILLEGAL_MS:
        case GSM48_REJECT_ILLEGAL_ME:
            timer_del(mm->timer);
            gsm_ms_mm_forget_location(ms, GSM_MS_ROAMING_NOT_ALLOWED);
            mm->state = GSM_MS_MM_DENIED;
            mm->is_sim_invalid = true;
            gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_DENIED);
            return;
        case GSM48_REJECT_PLMN_NOT_ALLOWED:
        case GSM48_REJECT_LA_NOT_ALLOWED:
        case GSM48_REJECT_ROAMING_NOT_ALLOWED:
        case GSM48_REJECT_NO_SUITABLE_CELLS_IN_LA:
            timer_del(mm->timer);
            gsm_ms_mm_handle_area_reject(ms, cause);
            return;
        default:
            return;
    }
}

static void gsm_ms_mm_handle_reallocation(GSMMs *ms, const uint8_t *message, size_t length) {
    if (length <= TMSI_REALLOCATION_IDENTITY)
        return;
    memcpy(ms->subscriber.lai, &message[TMSI_REALLOCATION_LAI], GSM48_LAI_BYTES);
    size_t identity_length = message[TMSI_REALLOCATION_IDENTITY];
    if (TMSI_REALLOCATION_IDENTITY + 1 + identity_length <= length)
        gsm_ms_mm_take_identity(ms, &message[TMSI_REALLOCATION_IDENTITY + 1], identity_length);
    ms->ops->update_subscriber(ms->opaque, &ms->subscriber);
}

/* 24.008 4.3.2.5: an authentication reject leaves the SIM invalid until it is switched off. */
static void gsm_ms_mm_handle_authentication_reject(GSMMs *ms) {
    timer_del(ms->mm.timer);
    gsm_ms_mm_forget_location(ms, GSM_MS_ROAMING_NOT_ALLOWED);
    ms->mm.state = GSM_MS_MM_DENIED;
    ms->mm.is_sim_invalid = true;
    gsm_ms_mm_report(ms, GSM_MS_REGISTRATION_DENIED);
}

/* 24.008 9.2.15a: the network names itself and tells the time; only the names matter to the stack. */
static void gsm_ms_mm_handle_information(GSMMs *ms, const uint8_t *message, size_t length) {
    size_t offset = GSM48_L3_HEADER_BYTES;

    DEBUG_LOG(&ms->dbg, "MM: information, %zu octets\n", length);

    while (offset < length) {
        uint8_t iei = message[offset];
        if (iei == MM_INFO_LOCAL_TIME_ZONE_IEI) {
            offset += MM_INFO_LOCAL_TIME_ZONE_BYTES;
            continue;
        }
        if (iei == MM_INFO_UNIVERSAL_TIME_IEI) {
            offset += MM_INFO_UNIVERSAL_TIME_BYTES;
            continue;
        }
        if (offset + 1 >= length || offset + 2 + message[offset + 1] > length)
            return;
        const uint8_t *value = &message[offset + 2];
        uint8_t value_length = message[offset + 1];
        if ((iei == MM_INFO_FULL_NAME_IEI || iei == MM_INFO_SHORT_NAME_IEI) && value_length)
            ms->ops->network_name(ms->opaque, iei == MM_INFO_FULL_NAME_IEI, value, value_length);
        offset += 2 + value_length;
    }
}

void gsm_ms_mm_handle_data(GSMMs *ms, const uint8_t *message, size_t length) {
    if ((message[0] & GSM48_PD_MASK) != GSM48_PD_MM)
        return;
    switch (message[1] & GSM48_MT_MASK) {
        case GSM48_MT_MM_AUTHENTICATION_REQUEST:
            gsm_ms_mm_handle_authentication(ms, message, length);
            break;
        case GSM48_MT_MM_AUTHENTICATION_REJECT:
            gsm_ms_mm_handle_authentication_reject(ms);
            break;
        case GSM48_MT_MM_IDENTITY_REQUEST:
            gsm_ms_mm_handle_identity(ms, message, length);
            break;
        case GSM48_MT_MM_LOCATION_UPDATING_ACCEPT:
            gsm_ms_mm_handle_accept(ms, message, length);
            break;
        case GSM48_MT_MM_LOCATION_UPDATING_REJECT:
            gsm_ms_mm_handle_reject(ms, message, length);
            break;
        case GSM48_MT_MM_TMSI_REALLOCATION_COMMAND:
            gsm_ms_mm_handle_reallocation(ms, message, length);
            break;
        case GSM48_MT_MM_CM_SERVICE_ACCEPT:
            if (ms->mm.state == GSM_MS_MM_CONNECTING)
                gsm_ms_mm_end_connection(ms, true);
            break;
        case GSM48_MT_MM_CM_SERVICE_REJECT:
            if (ms->mm.state == GSM_MS_MM_CONNECTING)
                gsm_ms_mm_end_connection(ms, false);
            break;
        case GSM48_MT_MM_INFORMATION:
            gsm_ms_mm_handle_information(ms, message, length);
            break;
        default:
            DEBUG_LOG(&ms->dbg, "MM: message type %02x ignored\n", message[1] & GSM48_MT_MASK);
            break;
    }
}

/* 24.008 4.4.2: a T3212 that expires without service or during a connection updates when the mobile is idle again. */
static void gsm_ms_mm_handle_timer(void *opaque) {
    GSMMs *ms = opaque;
    GSMMsMm *mm = &ms->mm;
    GSM48LocationUpdatingType type = mm->attempts ? mm->update_type : GSM48_LU_PERIODIC;

    switch (mm->state) {
        case GSM_MS_MM_UPDATE_NEEDED:
            gsm_ms_mm_start_update(ms, mm->update_type);
            break;
        case GSM_MS_MM_REGISTERED:
            gsm_ms_mm_start_update(ms, type);
            break;
        case GSM_MS_MM_UPDATING:
            DEBUG_LOG(&ms->dbg, "MM: no answer to the location update (T3210)\n");
            gsm_ms_rr_abort(ms);
            break;
        case GSM_MS_MM_NO_CELL:
        case GSM_MS_MM_CONNECTING:
        case GSM_MS_MM_CONNECTED:
            mm->update_type = type;
            mm->is_update_pending = true;
            break;
        case GSM_MS_MM_DETACHING:
            gsm_ms_stop(ms);
            break;
        default:
            break;
    }
}

/*
 * 24.008 4.5.1.2 b: T3230 aborts the MM connection establishment, then the mobile waits for the RR release.
 * 11.2.1: T3240 aborts an RR connection the network keeps without an MM connection; a short message or a USSD
 * transaction the network starts on it is one (4.5.1.3).
 */
static void gsm_ms_mm_handle_connection_timer(void *opaque) {
    GSMMs *ms = opaque;

    if (ms->mm.state == GSM_MS_MM_CONNECTING) {
        DEBUG_LOG(&ms->dbg, "MM: no answer to the CM service request (T3230)\n");
        gsm_ms_mm_end_connection(ms, false);
        return;
    }
    bool is_ussd_from_network = ms->ss.state != GSM_MS_SS_IDLE && !ms->ss.is_mobile_originated;
    if (ms->sms.mt_state != GSM_MS_SMS_MT_IDLE || is_ussd_from_network) {
        gsm_ms_mm_wait_release(ms);
        return;
    }
    DEBUG_LOG(&ms->dbg, "MM: RR connection not released (T3240)\n");
    gsm_ms_rr_abort(ms);
}

void gsm_ms_mm_init(GSMMs *ms) {
    ms->mm.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_mm_handle_timer, ms);
    ms->mm.connection_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_mm_handle_connection_timer, ms);
}

void gsm_ms_mm_finalize(GSMMs *ms) {
    timer_free(ms->mm.timer);
    timer_free(ms->mm.connection_timer);
}

/* The PLMN selection mode is a setting of the user and outlives the radio. */
void gsm_ms_mm_start(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;
    GSMMsMm selection = *mm;

    *mm = (GSMMsMm) {
        .timer = mm->timer,
        .connection_timer = mm->connection_timer,
        .state = GSM_MS_MM_NO_CELL,
        .is_manual = selection.is_manual,
    };
    memcpy(mm->selected_plmn, selection.selected_plmn, GSM_MS_PLMN_BYTES);
}

/*
 * 24.008 4.3.4: an attached mobile in a cell that asks for attach and detach announces its switch off. The detach
 * ends with the release of the RR connection or with T3220; a connection being set up or released is waited for.
 */
void gsm_ms_mm_detach(GSMMs *ms) {
    GSMMsMm *mm = &ms->mm;
    bool is_registered = mm->state == GSM_MS_MM_REGISTERED || mm->state == GSM_MS_MM_CONNECTING ||
        mm->state == GSM_MS_MM_CONNECTED;

    if (!mm->is_attached || !is_registered || !ms->rr.cell.is_attach_allowed) {
        gsm_ms_stop(ms);
        return;
    }
    mm->state = GSM_MS_MM_DETACHING;
    mm->pending_services = 0;
    timer_mod(mm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3220_NS);
    if (gsm_ms_rr_is_connected(ms) || ms->rr.state == GSM_MS_RR_IDLE) {
        gsm_ms_mm_send_detach(ms);
    } else {
        mm->is_detach_pending = true;
    }
}

void gsm_ms_mm_stop(GSMMs *ms) {
    timer_del(ms->mm.timer);
    timer_del(ms->mm.connection_timer);
    ms->mm.state = GSM_MS_MM_NULL;
}
