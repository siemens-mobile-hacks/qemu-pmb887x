/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/ms/ms.h"

/* 24.008 Table 10.4: the GMM messages this stack sends and reads. */
enum GmmMessage {
    GMM_ATTACH_REQUEST = 0x01,
    GMM_ATTACH_ACCEPT = 0x02,
    GMM_ATTACH_COMPLETE = 0x03,
    GMM_ATTACH_REJECT = 0x04,
    GMM_DETACH_REQUEST = 0x05,
    GMM_DETACH_ACCEPT = 0x06,
    GMM_RAU_REQUEST = 0x08,
    GMM_RAU_ACCEPT = 0x09,
    GMM_RAU_COMPLETE = 0x0A,
    GMM_RAU_REJECT = 0x0B,
    GMM_AUTHENTICATION_REQUEST = 0x12,
    GMM_AUTHENTICATION_RESPONSE = 0x13,
    GMM_IDENTITY_REQUEST = 0x15,
    GMM_IDENTITY_RESPONSE = 0x16,
};

/* 24.008 10.5.5.2: attach types. */
enum GmmAttachType {
    GMM_ATTACH_GPRS = 1,
};

/* 24.008 10.5.5.5: the detach type of the mobile, and the one of the network asking for a new attach. */
enum GmmDetachType {
    GMM_DETACH_GPRS = 1,
};

enum GmmNetworkDetachType {
    GMM_DETACH_REATTACH_REQUIRED = 1,
    GMM_DETACH_REATTACH_NOT_REQUIRED = 2,
    GMM_DETACH_IMSI = 3,
};
#define GMM_DETACH_TYPE_MASK 0x07
#define GMM_DETACH_TYPE_OFFSET 2
#define GMM_CKSN_SHIFT 4

/* 24.008 10.5.5.18: update types. */
enum GmmUpdateType {
    GMM_UPDATE_RA = 0,
    GMM_UPDATE_PERIODIC = 3,
};

/* 24.008 10.5.5.14: the GMM causes of a reject the mobile acts on. */
enum GmmCause {
    GMM_CAUSE_ILLEGAL_MS = 3,
    GMM_CAUSE_ILLEGAL_ME = 6,
    GMM_CAUSE_GPRS_NOT_ALLOWED = 7,
    GMM_CAUSE_GPRS_AND_NON_GPRS_NOT_ALLOWED = 8,
    GMM_CAUSE_MS_IDENTITY_NOT_DERIVED = 9,
    GMM_CAUSE_IMPLICITLY_DETACHED = 10,
    GMM_CAUSE_PLMN_NOT_ALLOWED = 11,
    GMM_CAUSE_LA_NOT_ALLOWED = 12,
    GMM_CAUSE_ROAMING_NOT_ALLOWED = 13,
    GMM_CAUSE_GPRS_NOT_ALLOWED_IN_PLMN = 14,
    GMM_CAUSE_NO_SUITABLE_CELLS_IN_LA = 15,
    GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE = 95,
    GMM_CAUSE_INVALID_MANDATORY_INFORMATION = 96,
    GMM_CAUSE_MESSAGE_TYPE_NONEXISTENT = 97,
    GMM_CAUSE_IE_NONEXISTENT = 99,
    GMM_CAUSE_PROTOCOL_ERROR = 111,
};
#define GMM_REJECT_CAUSE_OFFSET 2
/* 24.008 9.4.17: Force to standby and a spare half octet follow the cause of a Routing Area Update Reject. */
#define GMM_RAU_REJECT_IES_OFFSET 4
/* 24.008 10.5.1.4: the type of identity in the first octet of a Mobile Identity. */
#define GMM_MI_TYPE_MASK 0x07

/*
 * 24.008 9.4.2 and 9.4.15: Attach Accept and Routing Area Update Accept, offsets from the protocol discriminator,
 * and their optional IEs.
 */
#define GMM_ACCEPT_T3312 3
#define GMM_ATTACH_ACCEPT_RAI 5
#define GMM_RAU_ACCEPT_RAI 4
#define GMM_IEI_HALF_OCTET 0x80
#define GMM_IEI_HALF_OCTET_MASK 0xF0

/*
 * 24.008 Tables 9.4.2, 9.4.9, 9.4.10, 9.4.14 and 9.4.15: the optional IEs of the GMM messages this stack reads and
 * sends; GPRS ciphering key sequence number is a half-octet IE.
 */
enum GmmIei {
    GMM_IEI_READY_TIMER = 0x17,
    GMM_IEI_ALLOCATED_PTMSI = 0x18,
    GMM_IEI_PTMSI_SIGNATURE = 0x19,
    GMM_IEI_OLD_PTMSI_SIGNATURE = 0x19,
    GMM_IEI_RAND = 0x21,
    GMM_IEI_SRES = 0x22,
    GMM_IEI_IMEISV = 0x23,
    GMM_IEI_CAUSE = 0x25,
    GMM_IEI_DRX_PARAMETER = 0x27,
    GMM_IEI_T3302 = 0x2A,
    GMM_IEI_NETWORK_CAPABILITY = 0x31,
    GMM_IEI_GPRS_CKSN = 0x80,
};

/* 24.008 10.5.7.3: GPRS timer, a unit in bits 6 to 8 and a value in bits 1 to 5. */
#define GPRS_TIMER_UNIT_SHIFT 5
#define GPRS_TIMER_VALUE_MASK 0x1F
#define GMM_IDENTITY_TYPE_OFFSET 2

/*
 * 24.008 9.4.9 and 9.4.10: Authentication and Ciphering Request and Response, offsets from the protocol
 * discriminator; 10.5.5.10: the value of an IMEISV request.
 */
#define GMM_AC_ALGORITHM 2
#define GMM_AC_ALGORITHM_MASK 0x07
#define GMM_AC_IMEISV_SHIFT 4
#define GMM_AC_IMEISV_REQUESTED 1
#define GMM_AC_REFERENCE 3
#define GMM_AC_REFERENCE_SHIFT 4
#define GMM_AC_OPTIONAL 4

/*
 * 24.008 10.5.5.12: MS network capability with GEA/1, SM capabilities on dedicated and GPRS channels, the SS
 * screening indicator 1, the R99 revision level, GEA/2 and GEA/3.
 */
static const uint8_t GMM_NETWORK_CAPABILITY[] = { 0xE5, 0x60 };
/* 24.008 10.5.5.6: DRX parameter without split paging and with 8 s of non-DRX mode after the transfer state. */
static const uint8_t GMM_DRX_PARAMETER[] = { 0x00, 0x04 };
/*
 * 24.008 10.5.5.12a: MS Radio Access Capability, one GSM E entry of 18 bits: RF power class 4, no A5 bits,
 * ES IND, GPRS multislot class 10 (45.002 Annex B: 4 receive, 2 transmit timeslots) without extended dynamic
 * allocation, then the end of the list.
 */
static const uint8_t GMM_RADIO_ACCESS_CAPABILITY[] = { 0x12, 0x51, 0x15, 0x40 };

enum GprsTimerUnit {
    GPRS_TIMER_2_SECONDS = 0,
    GPRS_TIMER_1_MINUTE = 1,
    GPRS_TIMER_DECIHOURS = 2,
    GPRS_TIMER_DEACTIVATED = 7,
};

/*
 * 24.008 4.7.3.1.5, 4.7.4.1.4 and 4.7.5.1.5: T3310, T3321 and T3330 repeat attach, detach and update every 15 s,
 * at most five times; T3302 (default 12 min, 11.2.2) retries a failed update.
 */
#define GMM_TIMER_NS (15 * NANOSECONDS_PER_SECOND)
#define GMM_MAX_ATTEMPTS 5
#define T3302_DEFAULT_NS (12 * 60 * NANOSECONDS_PER_SECOND)
#define T3311_NS (15 * NANOSECONDS_PER_SECOND)
#define GMM_T3302_IE_BYTES 3

/* 23.003 2.6: local, foreign and random TLLIs. */
#define TLLI_LOCAL 0xC0000000U
#define TLLI_FOREIGN 0x80000000U
#define TLLI_PTMSI_MASK 0x3FFFFFFFU
#define TLLI_RANDOM 0x78000000U
#define TLLI_RANDOM_MASK 0x07FFFFFFU

/* A foreign TLLI from a stored P-TMSI, otherwise a random one taken from the IMSI. */
static uint32_t gsm_ms_gmm_initial_tlli(GSMMs *ms) {
    uint32_t random = 0;

    if (ms->subscriber.ptmsi != GSM48_TMSI_NONE)
        return (ms->subscriber.ptmsi & TLLI_PTMSI_MASK) | TLLI_FOREIGN;
    for (const char *digit = ms->subscriber.imsi; *digit; digit++)
        random = random * 31 + (*digit - '0');
    return TLLI_RANDOM | (random & TLLI_RANDOM_MASK);
}

/* 24.008 9.4.1: Attach Request for a GPRS attach with the P-TMSI or the IMSI. */
static void gsm_ms_gmm_send_attach(GSMMs *ms) {
    GSMMsSubscriber *subscriber = &ms->subscriber;
    uint8_t message[GSM48_L3_HEADER_BYTES + 1 + sizeof(GMM_NETWORK_CAPABILITY) + 1 + sizeof(GMM_DRX_PARAMETER) +
        1 + GSM48_MOBILE_IDENTITY_MAX + GSM48_RAI_BYTES + 1 + sizeof(GMM_RADIO_ACCESS_CAPABILITY)];
    size_t length = 0;

    message[length++] = GSM48_PD_GMM;
    message[length++] = GMM_ATTACH_REQUEST;
    message[length++] = sizeof(GMM_NETWORK_CAPABILITY);
    memcpy(&message[length], GMM_NETWORK_CAPABILITY, sizeof(GMM_NETWORK_CAPABILITY));
    length += sizeof(GMM_NETWORK_CAPABILITY);
    message[length++] = (subscriber->gprs_cksn << GMM_CKSN_SHIFT) | GMM_ATTACH_GPRS;
    memcpy(&message[length], GMM_DRX_PARAMETER, sizeof(GMM_DRX_PARAMETER));
    length += sizeof(GMM_DRX_PARAMETER);
    length += gsm_ms_mm_put_identity(ms, subscriber->ptmsi, &message[length]);
    memcpy(&message[length], subscriber->rai, GSM48_RAI_BYTES);
    length += GSM48_RAI_BYTES;
    message[length++] = sizeof(GMM_RADIO_ACCESS_CAPABILITY);
    memcpy(&message[length], GMM_RADIO_ACCESS_CAPABILITY, sizeof(GMM_RADIO_ACCESS_CAPABILITY));
    length += sizeof(GMM_RADIO_ACCESS_CAPABILITY);

    ms->gmm.attempts++;
    timer_mod(ms->gmm.timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GMM_TIMER_NS);
    DEBUG_LOG(&ms->dbg, "GMM: attach request\n");
    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, message, length, false);
}

static void gsm_ms_gmm_start_attach(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;

    gmm->state = GSM_MS_GMM_REGISTERING;
    gmm->attempts = 0;
    gmm->tlli = gsm_ms_gmm_initial_tlli(ms);
    ms->llc.algorithm = 0;
    ms->ops->gprs_registration(ms->opaque, GSM_MS_REGISTRATION_SEARCHING);
    gsm_ms_gmm_send_attach(ms);
}

/* 24.008 4.2.4.2.2 and 4.7.3.1: T3311 or T3302 starts the next attempt; T3302 resets the attach attempt counter. */
static void gsm_ms_gmm_attempt_attach(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;

    if (gmm->attach_attempts >= GMM_MAX_ATTEMPTS)
        gmm->attach_attempts = 0;
    gsm_ms_gmm_start_attach(ms);
}

/* 24.008 4.2.4.2.2: an attach the upper layers ask for while T3311 or T3302 runs acts as if the timer expired. */
bool gsm_ms_gprs_attach(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;

    if (!ms->is_started || gmm->state == GSM_MS_GMM_DEREGISTERING)
        return false;
    if (gmm->state == GSM_MS_GMM_DEREGISTERED) {
        gsm_ms_gmm_start_attach(ms);
    } else if (gmm->state == GSM_MS_GMM_ATTEMPTING_TO_ATTACH) {
        gsm_ms_gmm_attempt_attach(ms);
    }
    return true;
}

/* 24.008 9.4.5.1: Detach Request. */
static void gsm_ms_gmm_send_detach(GSMMs *ms) {
    uint8_t message[] = { GSM48_PD_GMM, GMM_DETACH_REQUEST, GMM_DETACH_GPRS };

    ms->gmm.attempts++;
    DEBUG_LOG(&ms->dbg, "GMM: detach request\n");
    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, message, sizeof(message), true);
}

static void gsm_ms_gmm_end_detach(GSMMs *ms) {
    timer_del(ms->gmm.timer);
    ms->gmm.state = GSM_MS_GMM_DEREGISTERED;
    ms->ops->gprs_registration(ms->opaque, GSM_MS_REGISTRATION_IDLE);
}

/* 24.008 4.7.4.1: the PDP contexts end at once; T3321 repeats the request until Detach Accept. */
bool gsm_ms_gprs_detach(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;

    if (gmm->state == GSM_MS_GMM_DEREGISTERED)
        return false;
    if (gmm->state == GSM_MS_GMM_ATTEMPTING_TO_ATTACH) {
        gsm_ms_gmm_end_detach(ms);
        return false;
    }
    if (gmm->state == GSM_MS_GMM_DEREGISTERING)
        return true;
    timer_del(gmm->periodic_timer);
    gsm_ms_sm_reset(ms);
    gmm->attempts = 0;
    gsm_ms_gmm_send_detach(ms);
    gmm->state = GSM_MS_GMM_DEREGISTERING;
    timer_mod(gmm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GMM_TIMER_NS);
    return true;
}

/* The optional IEs of the GMM messages: TV IEs of known length, half-octet ones, TLV ones. */
static size_t gsm_ms_gmm_ie_length(const uint8_t *ies, size_t length) {
    switch (ies[0]) {
        case GMM_IEI_PTMSI_SIGNATURE:
            return 1 + GSM48_PTMSI_SIGNATURE_BYTES;
        case GMM_IEI_RAND:
            return 1 + GSM48_RAND_BYTES;
        case GMM_IEI_READY_TIMER:
        case GMM_IEI_CAUSE:
            return 2;
    }
    if (ies[0] & GMM_IEI_HALF_OCTET)
        return 1;
    return length > 1 ? 2 + ies[1] : length + 1;
}

/* 24.008 10.5.7.3: the period of a GPRS timer, 0 when deactivated; the units not defined count minutes. */
static int64_t gsm_ms_gmm_timer_ns(uint8_t timer) {
    int64_t value = timer & GPRS_TIMER_VALUE_MASK;

    switch (timer >> GPRS_TIMER_UNIT_SHIFT) {
        case GPRS_TIMER_2_SECONDS:
            return value * 2 * NANOSECONDS_PER_SECOND;
        case GPRS_TIMER_1_MINUTE:
            return value * 60 * NANOSECONDS_PER_SECOND;
        case GPRS_TIMER_DECIHOURS:
            return value * 360 * NANOSECONDS_PER_SECOND;
        case GPRS_TIMER_DEACTIVATED:
            return 0;
        default:
            return value * 60 * NANOSECONDS_PER_SECOND;
    }
}

/* 24.008 4.7.2.7: a deactivated T3302 means its default value. */
static int64_t gsm_ms_gmm_t3302_ns(uint8_t timer) {
    if ((timer >> GPRS_TIMER_UNIT_SHIFT) == GPRS_TIMER_DEACTIVATED)
        return T3302_DEFAULT_NS;
    return gsm_ms_gmm_timer_ns(timer);
}

static void gsm_ms_gmm_start_periodic_timer(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;

    if (gmm->periodic_ns) {
        timer_mod(gmm->periodic_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + gmm->periodic_ns);
    } else {
        timer_del(gmm->periodic_timer);
    }
}

/*
 * 24.008 4.7.3.1.3 and 4.7.5.1.3: the accepted mobile stores the RAI and a new P-TMSI, takes a local TLLI and
 * confirms the P-TMSI with @complete; T3312 starts over. 4.7.2.7: without a T3302 value an accept restores the default
 * T3302, except one of a periodic update.
 */
static void gsm_ms_gmm_handle_accept(
    GSMMs *ms,
    const uint8_t *message,
    size_t length,
    size_t rai_offset,
    uint8_t complete
) {
    GSMMsGmm *gmm = &ms->gmm;
    GSMMsSubscriber *subscriber = &ms->subscriber;
    bool has_ptmsi = false;

    if (length < rai_offset + GSM48_RAI_BYTES)
        return;
    gmm->periodic_ns = gsm_ms_gmm_timer_ns(message[GMM_ACCEPT_T3312]);
    if (complete == GMM_ATTACH_COMPLETE || gmm->update_type != GMM_UPDATE_PERIODIC)
        gmm->t3302_ns = T3302_DEFAULT_NS;
    memcpy(subscriber->rai, &message[rai_offset], GSM48_RAI_BYTES);
    for (size_t offset = rai_offset + GSM48_RAI_BYTES; offset < length;) {
        size_t ie_length = gsm_ms_gmm_ie_length(&message[offset], length - offset);
        if (offset + ie_length > length)
            break;
        if (message[offset] == GMM_IEI_PTMSI_SIGNATURE)
            memcpy(subscriber->ptmsi_signature, &message[offset + 1], GSM48_PTMSI_SIGNATURE_BYTES);
        bool is_ptmsi = message[offset] == GMM_IEI_ALLOCATED_PTMSI && ie_length == 2 + 1 + sizeof(uint32_t) &&
            (message[offset + 2] & GMM_MI_TYPE_MASK) == GSM48_MI_TMSI;
        if (message[offset] == GMM_IEI_T3302 && ie_length == GMM_T3302_IE_BYTES)
            gmm->t3302_ns = gsm_ms_gmm_t3302_ns(message[offset + 2]);
        if (is_ptmsi) {
            subscriber->ptmsi = ldl_be_p(&message[offset + 3]);
            has_ptmsi = true;
        }
        offset += ie_length;
    }
    subscriber->gprs_update_status = GSM_MS_UPDATED;
    ms->ops->update_subscriber(ms->opaque, subscriber);
    timer_del(gmm->timer);
    gmm->state = GSM_MS_GMM_REGISTERED;
    gmm->attach_attempts = 0;
    gsm_ms_gmm_start_periodic_timer(ms);
    DEBUG_LOG(&ms->dbg, "GMM: %s accepted, P-TMSI %08x\n", complete == GMM_ATTACH_COMPLETE ? "attach" : "update",
        subscriber->ptmsi);
    if (has_ptmsi) {
        uint8_t message_complete[] = { GSM48_PD_GMM, complete };
        gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, message_complete, sizeof(message_complete), true);
    }
    if (subscriber->ptmsi != GSM48_TMSI_NONE)
        gmm->tlli = (subscriber->ptmsi & TLLI_PTMSI_MASK) | TLLI_LOCAL;
    bool is_home = memcmp(subscriber->rai, subscriber->home_plmn, GSM_MS_PLMN_BYTES) == 0;
    ms->ops->gprs_registration(ms->opaque, is_home ? GSM_MS_REGISTRATION_HOME : GSM_MS_REGISTRATION_ROAMING);
}

/* 24.008 4.7.3.1.4 and 4.7.5.1.4: the P-TMSI, its signature, the RAI and the GPRS CKSN are deleted. */
static void gsm_ms_gmm_forget_identity(GSMMs *ms) {
    GSMMsSubscriber *subscriber = &ms->subscriber;

    subscriber->ptmsi = GSM48_TMSI_NONE;
    memset(subscriber->ptmsi_signature, 0, sizeof(subscriber->ptmsi_signature));
    memset(subscriber->rai, GSM_MS_PLMN_FREE, sizeof(subscriber->rai));
    subscriber->gprs_cksn = GSM48_CKSN_NONE;
}

/*
 * 24.008 4.7.3.1.5: a failed attach is tried again on T3311; after the fifth attempt the GPRS identity goes and T3302
 * waits for the next one.
 */
static void gsm_ms_gmm_retry_attach(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;
    int64_t delay_ns = T3311_NS;

    gmm->attach_attempts++;
    if (gmm->attach_attempts >= GMM_MAX_ATTEMPTS) {
        gsm_ms_gmm_forget_identity(ms);
        ms->subscriber.gprs_update_status = GSM_MS_NOT_UPDATED;
        ms->ops->update_subscriber(ms->opaque, &ms->subscriber);
        delay_ns = gmm->t3302_ns;
    }
    gsm_ms_sm_reset(ms);
    gmm->state = GSM_MS_GMM_ATTEMPTING_TO_ATTACH;
    timer_mod(gmm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
    DEBUG_LOG(&ms->dbg, "GMM: attach attempt %u failed\n", gmm->attach_attempts);
    ms->ops->gprs_registration(ms->opaque, GSM_MS_REGISTRATION_IDLE);
}

/* 24.008 4.7.3.1.4: the attach reject causes that end the attempts; the others are abnormal cases of 4.7.3.1.5. */
static bool gsm_ms_gmm_is_final_attach_reject(uint8_t cause) {
    switch (cause) {
        case GMM_CAUSE_ILLEGAL_MS:
        case GMM_CAUSE_ILLEGAL_ME:
        case GMM_CAUSE_GPRS_NOT_ALLOWED:
        case GMM_CAUSE_GPRS_AND_NON_GPRS_NOT_ALLOWED:
        case GMM_CAUSE_PLMN_NOT_ALLOWED:
        case GMM_CAUSE_LA_NOT_ALLOWED:
        case GMM_CAUSE_ROAMING_NOT_ALLOWED:
        case GMM_CAUSE_GPRS_NOT_ALLOWED_IN_PLMN:
        case GMM_CAUSE_NO_SUITABLE_CELLS_IN_LA:
            return true;
        default:
            return false;
    }
}

/* 24.008 4.7.3.1.5 d: after these attach reject causes the attach attempt counter should be set to 5. */
static bool gsm_ms_gmm_is_protocol_error(uint8_t cause) {
    switch (cause) {
        case GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE:
        case GMM_CAUSE_INVALID_MANDATORY_INFORMATION:
        case GMM_CAUSE_MESSAGE_TYPE_NONEXISTENT:
        case GMM_CAUSE_IE_NONEXISTENT:
        case GMM_CAUSE_PROTOCOL_ERROR:
            return true;
        default:
            return false;
    }
}

/*
 * 24.008 4.7.3.1.4 and 4.7.5.1.4: a rejected attach or update leaves the mobile detached; some causes delete the
 * GPRS identity, and a routing area update the network cannot place is followed by a new attach. A final attach
 * reject sets the attach attempt counter to 5 for causes 3, 6, 7 and 8 and resets it for causes 11 to 15. 4.7.2.7:
 * the reject gives T3302, its default when the value is absent.
 */
static void gsm_ms_gmm_handle_reject(GSMMs *ms, const uint8_t *message, size_t length, bool is_update) {
    uint8_t cause = length > GMM_REJECT_CAUSE_OFFSET ? message[GMM_REJECT_CAUSE_OFFSET] : 0;
    bool is_reattach = false;

    ms->gmm.t3302_ns = T3302_DEFAULT_NS;
    for (size_t offset = is_update ? GMM_RAU_REJECT_IES_OFFSET : GMM_REJECT_CAUSE_OFFSET + 1; offset < length;) {
        size_t ie_length = gsm_ms_gmm_ie_length(&message[offset], length - offset);
        if (offset + ie_length > length)
            break;
        if (message[offset] == GMM_IEI_T3302 && ie_length == GMM_T3302_IE_BYTES)
            ms->gmm.t3302_ns = gsm_ms_gmm_t3302_ns(message[offset + 2]);
        offset += ie_length;
    }
    if (!is_update && !gsm_ms_gmm_is_final_attach_reject(cause)) {
        DEBUG_LOG(&ms->dbg, "GMM: attach rejected, cause %u\n", cause);
        if (gsm_ms_gmm_is_protocol_error(cause))
            ms->gmm.attach_attempts = GMM_MAX_ATTEMPTS;
        gsm_ms_gmm_retry_attach(ms);
        return;
    }
    if (!is_update)
        ms->gmm.attach_attempts = cause >= GMM_CAUSE_PLMN_NOT_ALLOWED ? 0 : GMM_MAX_ATTEMPTS;

    switch (cause) {
        case GMM_CAUSE_ILLEGAL_MS:
        case GMM_CAUSE_ILLEGAL_ME:
        case GMM_CAUSE_GPRS_NOT_ALLOWED:
        case GMM_CAUSE_GPRS_AND_NON_GPRS_NOT_ALLOWED:
            gsm_ms_gmm_forget_identity(ms);
            break;
        case GMM_CAUSE_MS_IDENTITY_NOT_DERIVED:
        case GMM_CAUSE_IMPLICITLY_DETACHED:
            gsm_ms_gmm_forget_identity(ms);
            is_reattach = is_update;
            break;
    }
    timer_del(ms->gmm.timer);
    timer_del(ms->gmm.periodic_timer);
    gsm_ms_sm_reset(ms);
    ms->gmm.state = GSM_MS_GMM_DEREGISTERED;
    ms->subscriber.gprs_update_status = GSM_MS_NOT_UPDATED;
    ms->ops->update_subscriber(ms->opaque, &ms->subscriber);
    DEBUG_LOG(&ms->dbg, "GMM: %s rejected, cause %u\n", is_update ? "update" : "attach", cause);
    if (is_reattach) {
        gsm_ms_gprs_attach(ms);
        return;
    }
    ms->ops->gprs_registration(ms->opaque, GSM_MS_REGISTRATION_DENIED);
}

/* 24.008 9.4.14: Routing Area Update Request with the old RAI and P-TMSI signature. */
static void gsm_ms_gmm_send_update(GSMMs *ms) {
    GSMMsSubscriber *subscriber = &ms->subscriber;
    uint8_t message[GSM48_L3_HEADER_BYTES + 1 + GSM48_RAI_BYTES + 1 + sizeof(GMM_RADIO_ACCESS_CAPABILITY) +
        1 + GSM48_PTMSI_SIGNATURE_BYTES + 1 + sizeof(GMM_DRX_PARAMETER) + 2 + sizeof(GMM_NETWORK_CAPABILITY)];
    size_t length = 0;

    message[length++] = GSM48_PD_GMM;
    message[length++] = GMM_RAU_REQUEST;
    message[length++] = (subscriber->gprs_cksn << GMM_CKSN_SHIFT) | ms->gmm.update_type;
    memcpy(&message[length], subscriber->rai, GSM48_RAI_BYTES);
    length += GSM48_RAI_BYTES;
    message[length++] = sizeof(GMM_RADIO_ACCESS_CAPABILITY);
    memcpy(&message[length], GMM_RADIO_ACCESS_CAPABILITY, sizeof(GMM_RADIO_ACCESS_CAPABILITY));
    length += sizeof(GMM_RADIO_ACCESS_CAPABILITY);
    if (subscriber->ptmsi != GSM48_TMSI_NONE) {
        message[length++] = GMM_IEI_OLD_PTMSI_SIGNATURE;
        memcpy(&message[length], subscriber->ptmsi_signature, GSM48_PTMSI_SIGNATURE_BYTES);
        length += GSM48_PTMSI_SIGNATURE_BYTES;
    }
    message[length++] = GMM_IEI_DRX_PARAMETER;
    memcpy(&message[length], GMM_DRX_PARAMETER, sizeof(GMM_DRX_PARAMETER));
    length += sizeof(GMM_DRX_PARAMETER);
    message[length++] = GMM_IEI_NETWORK_CAPABILITY;
    message[length++] = sizeof(GMM_NETWORK_CAPABILITY);
    memcpy(&message[length], GMM_NETWORK_CAPABILITY, sizeof(GMM_NETWORK_CAPABILITY));
    length += sizeof(GMM_NETWORK_CAPABILITY);

    ms->gmm.attempts++;
    timer_mod(ms->gmm.timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GMM_TIMER_NS);
    DEBUG_LOG(&ms->dbg, "GMM: routing area update request, type %u\n", ms->gmm.update_type);
    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, message, length, false);
}

static void gsm_ms_gmm_start_update(GSMMs *ms, uint8_t update_type) {
    GSMMsGmm *gmm = &ms->gmm;

    gmm->state = GSM_MS_GMM_UPDATING;
    gmm->update_type = update_type;
    gmm->attempts = 0;
    gsm_ms_gmm_send_update(ms);
}

/*
 * 24.008 4.7.5.1: a cell of another location area belongs to another routing area; 23.003 2.6: the update names the
 * mobile by a foreign TLLI, its P-TMSI belonging to the old routing area.
 */
void gsm_ms_gmm_handle_cell(GSMMs *ms) {
    bool is_same_area = memcmp(ms->subscriber.rai, ms->rr.cell.lai, GSM48_LAI_BYTES) == 0;

    if (ms->gmm.state != GSM_MS_GMM_REGISTERED || is_same_area)
        return;
    ms->gmm.tlli = gsm_ms_gmm_initial_tlli(ms);
    gsm_ms_gmm_start_update(ms, GMM_UPDATE_RA);
}

/* 24.008 4.7.2.2 and 4.7.5.1.5: T3312 starts the periodic routing area update, T3302 repeats a failed one. */
static void gsm_ms_gmm_handle_periodic_timer(void *opaque) {
    GSMMs *ms = opaque;
    bool is_failed = ms->subscriber.gprs_update_status != GSM_MS_UPDATED;

    if (ms->gmm.state == GSM_MS_GMM_REGISTERED)
        gsm_ms_gmm_start_update(ms, is_failed ? ms->gmm.update_type : GMM_UPDATE_PERIODIC);
}

/*
 * 24.008 4.7.4.2: a detach the network starts is confirmed; a GPRS detach ends the PDP contexts and may ask for a
 * new attach, an IMSI detach concerns only the circuit switched domain.
 */
static void gsm_ms_gmm_handle_detach_request(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t accept[] = { GSM48_PD_GMM, GMM_DETACH_ACCEPT };
    uint8_t type = length > GMM_DETACH_TYPE_OFFSET ? message[GMM_DETACH_TYPE_OFFSET] & GMM_DETACH_TYPE_MASK : 0;
    bool is_reattach = type == GMM_DETACH_REATTACH_REQUIRED;

    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, accept, sizeof(accept), true);
    if (type != GMM_DETACH_REATTACH_REQUIRED && type != GMM_DETACH_REATTACH_NOT_REQUIRED)
        return;
    timer_del(ms->gmm.timer);
    timer_del(ms->gmm.periodic_timer);
    gsm_ms_sm_reset(ms);
    ms->gmm.state = GSM_MS_GMM_DEREGISTERED;
    DEBUG_LOG(&ms->dbg, "GMM: detached by the network\n");
    if (is_reattach) {
        gsm_ms_gprs_attach(ms);
        return;
    }
    ms->ops->gprs_registration(ms->opaque, GSM_MS_REGISTRATION_IDLE);
}

static void gsm_ms_gmm_handle_identity_request(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t response[GSM48_L3_HEADER_BYTES + 1 + GSM48_MOBILE_IDENTITY_MAX] = {
        GSM48_PD_GMM, GMM_IDENTITY_RESPONSE
    };

    if (length <= GMM_IDENTITY_TYPE_OFFSET)
        return;
    size_t identity_length = gsm_ms_mm_put_requested_identity(ms, message[GMM_IDENTITY_TYPE_OFFSET],
        ms->subscriber.ptmsi, &response[GSM48_L3_HEADER_BYTES]);
    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, response, GSM48_L3_HEADER_BYTES + identity_length, false);
}

/* 24.008 9.4.10: the response carries the SRES of a challenge and the IMEISV when the network asked for it. */
static void gsm_ms_gmm_send_authentication_response(GSMMs *ms, const uint8_t *sres) {
    GSMMsGmm *gmm = &ms->gmm;
    uint8_t response[GSM48_L3_HEADER_BYTES + 1 + 1 + GSM48_SRES_BYTES + 1 + 1 + GSM48_MOBILE_IDENTITY_MAX] = {
        GSM48_PD_GMM, GMM_AUTHENTICATION_RESPONSE, gmm->ac_reference
    };
    size_t length = GSM48_L3_HEADER_BYTES + 1;

    if (sres) {
        response[length++] = GMM_IEI_SRES;
        memcpy(&response[length], sres, GSM48_SRES_BYTES);
        length += GSM48_SRES_BYTES;
    }
    if (gmm->is_imeisv_requested) {
        response[length++] = GMM_IEI_IMEISV;
        length += gsm_ms_mm_put_imeisv(ms, &response[length]);
    }
    DEBUG_LOG(&ms->dbg, "GMM: authentication response, GEA%u\n", gmm->algorithm);
    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, response, length, false);
}

/*
 * 24.008 4.7.7: the network may challenge the mobile and sets the ciphering algorithm, which LLC takes in use with
 * the Kc of the challenge, or with the stored one, once the response is sent.
 */
static void gsm_ms_gmm_handle_authentication_request(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsGmm *gmm = &ms->gmm;
    const uint8_t *rand = NULL;

    if (length < GMM_AC_OPTIONAL)
        return;
    gmm->algorithm = message[GMM_AC_ALGORITHM] & GMM_AC_ALGORITHM_MASK;
    gmm->is_imeisv_requested = (message[GMM_AC_ALGORITHM] >> GMM_AC_IMEISV_SHIFT) == GMM_AC_IMEISV_REQUESTED;
    gmm->ac_reference = message[GMM_AC_REFERENCE] >> GMM_AC_REFERENCE_SHIFT;
    gmm->cksn = GSM48_CKSN_NONE;
    for (size_t offset = GMM_AC_OPTIONAL; offset < length;) {
        size_t ie_length = gsm_ms_gmm_ie_length(&message[offset], length - offset);
        if (offset + ie_length > length)
            break;
        if (message[offset] == GMM_IEI_RAND)
            rand = &message[offset + 1];
        if ((message[offset] & GMM_IEI_HALF_OCTET_MASK) == GMM_IEI_GPRS_CKSN)
            gmm->cksn = message[offset] & GSM48_CKSN_MASK;
        offset += ie_length;
    }
    if (!rand) {
        gsm_ms_gmm_send_authentication_response(ms, NULL);
        ms->llc.algorithm = gmm->algorithm;
        return;
    }
    gmm->is_authenticating = true;
    DEBUG_LOG(&ms->dbg, "GMM: authentication request\n");
    ms->ops->authenticate(ms->opaque, GSM_MS_DOMAIN_PS, rand);
}

void gsm_ms_gmm_handle_authenticated(GSMMs *ms, const uint8_t sres[GSM48_SRES_BYTES], const uint8_t kc[GSM_KC_BYTES]) {
    GSMMsGmm *gmm = &ms->gmm;

    if (!gmm->is_authenticating)
        return;
    gmm->is_authenticating = false;
    memcpy(ms->subscriber.gprs_kc, kc, GSM_KC_BYTES);
    ms->subscriber.gprs_cksn = gmm->cksn;
    ms->ops->update_subscriber(ms->opaque, &ms->subscriber);
    gsm_ms_gmm_send_authentication_response(ms, sres);
    ms->llc.algorithm = gmm->algorithm;
}

void gsm_ms_gmm_handle_message(GSMMs *ms, const uint8_t *message, size_t length) {
    if (length < GSM48_L3_HEADER_BYTES)
        return;
    if ((message[0] & GSM48_PD_MASK) == GSM48_PD_SM) {
        gsm_ms_sm_handle_message(ms, message, length);
        return;
    }
    if ((message[0] & GSM48_PD_MASK) != GSM48_PD_GMM)
        return;
    switch (message[1]) {
        case GMM_ATTACH_ACCEPT:
            if (ms->gmm.state == GSM_MS_GMM_REGISTERING || ms->gmm.state == GSM_MS_GMM_REGISTERED)
                gsm_ms_gmm_handle_accept(ms, message, length, GMM_ATTACH_ACCEPT_RAI, GMM_ATTACH_COMPLETE);
            break;
        case GMM_RAU_ACCEPT:
            if (ms->gmm.state == GSM_MS_GMM_UPDATING || ms->gmm.state == GSM_MS_GMM_REGISTERED)
                gsm_ms_gmm_handle_accept(ms, message, length, GMM_RAU_ACCEPT_RAI, GMM_RAU_COMPLETE);
            break;
        case GMM_ATTACH_REJECT:
            if (ms->gmm.state == GSM_MS_GMM_REGISTERING)
                gsm_ms_gmm_handle_reject(ms, message, length, false);
            break;
        case GMM_RAU_REJECT:
            if (ms->gmm.state == GSM_MS_GMM_UPDATING)
                gsm_ms_gmm_handle_reject(ms, message, length, true);
            break;
        case GMM_DETACH_ACCEPT:
            if (ms->gmm.state == GSM_MS_GMM_DEREGISTERING)
                gsm_ms_gmm_end_detach(ms);
            break;
        case GMM_DETACH_REQUEST:
            gsm_ms_gmm_handle_detach_request(ms, message, length);
            break;
        case GMM_IDENTITY_REQUEST:
            gsm_ms_gmm_handle_identity_request(ms, message, length);
            break;
        case GMM_AUTHENTICATION_REQUEST:
            gsm_ms_gmm_handle_authentication_request(ms, message, length);
            break;
    }
}

/*
 * 24.008 4.7.3.1.5, 4.7.4.1.4 and 4.7.5.1.5: T3310, T3321 and T3330 repeat the Attach, the Detach and the Routing
 * Area Update Request. After the fifth one a detach ends detached, an attach is attempted again later, and an update
 * keeps the attachment and its PDP contexts and is tried again on T3302.
 */
static void gsm_ms_gmm_handle_timer(void *opaque) {
    GSMMs *ms = opaque;
    GSMMsGmm *gmm = &ms->gmm;
    bool is_updating = gmm->state == GSM_MS_GMM_UPDATING;

    if (gmm->state == GSM_MS_GMM_DEREGISTERING) {
        if (gmm->attempts < GMM_MAX_ATTEMPTS) {
            gsm_ms_gmm_send_detach(ms);
            timer_mod(gmm->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GMM_TIMER_NS);
            return;
        }
        gsm_ms_gmm_end_detach(ms);
        return;
    }

    if (gmm->state == GSM_MS_GMM_ATTEMPTING_TO_ATTACH) {
        gsm_ms_gmm_attempt_attach(ms);
        return;
    }
    if (gmm->state != GSM_MS_GMM_REGISTERING && !is_updating)
        return;
    if (gmm->attempts < GMM_MAX_ATTEMPTS) {
        if (is_updating) {
            gsm_ms_gmm_send_update(ms);
        } else {
            gsm_ms_gmm_send_attach(ms);
        }
        return;
    }
    DEBUG_LOG(&ms->dbg, "GMM: %s failed\n", is_updating ? "routing area update" : "attach");
    if (is_updating) {
        gmm->state = GSM_MS_GMM_REGISTERED;
        ms->subscriber.gprs_update_status = GSM_MS_NOT_UPDATED;
        ms->ops->update_subscriber(ms->opaque, &ms->subscriber);
        timer_mod(gmm->periodic_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + gmm->t3302_ns);
        return;
    }
    gsm_ms_gmm_retry_attach(ms);
}

void gsm_ms_gmm_init(GSMMs *ms) {
    ms->gmm.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_gmm_handle_timer, ms);
    ms->gmm.periodic_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_gmm_handle_periodic_timer, ms);
}

void gsm_ms_gmm_finalize(GSMMs *ms) {
    timer_free(ms->gmm.timer);
    timer_free(ms->gmm.periodic_timer);
}

void gsm_ms_gmm_reset(GSMMs *ms) {
    GSMMsGmm *gmm = &ms->gmm;

    timer_del(gmm->timer);
    timer_del(gmm->periodic_timer);
    *gmm = (GSMMsGmm) {
        .timer = gmm->timer,
        .periodic_timer = gmm->periodic_timer,
        .state = GSM_MS_GMM_DEREGISTERED,
        .t3302_ns = T3302_DEFAULT_NS,
    };
}
