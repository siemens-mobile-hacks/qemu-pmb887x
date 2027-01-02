/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/cutils.h"
#include "hw/gsm/bts/bts.h"
#include "hw/modem/charset.h"

/* 24.008 table 11.2: T3250, T3260 and T3270 of the network; the classmark and ciphering steps of RR share them. */
#define MM_NETWORK_TIMER_NS (12 * NANOSECONDS_PER_SECOND)
/* Time for the CM message after CM SERVICE ACCEPT; a long short message takes 14 s on SACCH. */
#define MM_SERVICE_TIMER_NS (30 * NANOSECONDS_PER_SECOND)

/* A number is the last nine digits of the IMSI without leading zeros, as in bts/services/stack.py. */
#define NUMBER_IMSI_DIGITS 9

/*
 * 24.008 9.2.15, 9.2.9, 9.2.11 and 9.2.12 and 44.018 9.1.25: the offsets of the fields the cell reads; CM SERVICE
 * REQUEST and PAGING RESPONSE differ only in the high nibble and type before the classmark.
 */
#define LU_REQUEST_LAI 3
#define LU_REQUEST_CLASSMARK 8
#define LU_REQUEST_IDENTITY 9
#define IMSI_DETACH_IDENTITY 3
#define SERVICE_REQUEST_TYPE 2
#define SERVICE_REQUEST_CLASSMARK 3
#define SERVICE_REQUEST_IDENTITY 7
#define IDENTITY_RESPONSE_IDENTITY 2
#define AUTHENTICATION_RESPONSE_SRES 2

/* 24.008 10.5.1.6: A5/1 in the first octet of Classmark 2, with 0 for available, and A5/3 in the third one. */
#define CLASSMARK_NO_A5_1 0x08
#define CLASSMARK_A5_3 0x02

/* 24.008 10.5.1.4: Mobile Identity. */
#define IDENTITY_TYPE_MASK 0x07
#define IDENTITY_ODD_DIGITS 0x08
#define IDENTITY_FILLER 0x0F
#define IDENTITY_TMSI_HEADER 0xF4
#define IDENTITY_TMSI_BYTES 5

/* 23.003 2.4: the two highest bits of a TMSI are 11 only for a P-TMSI. */
#define TMSI_VALUE_MASK 0x3FFFFFFFU

#define NETWORK_FULL_NAME "PMB887X emulator"
#define NETWORK_SHORT_NAME "PMB887X"
#define NETWORK_NAME_MAX 32

/* 24.008 10.5.3.5a: the extension bit with the GSM default alphabet, and the spare bits of the last octet. */
#define NETWORK_NAME_GSM7 0x80
#define NETWORK_NAME_SPARE_BITS_MASK 0x07

typedef enum MmInformationElement MmInformationElement;
typedef enum MmCause MmCause;
typedef struct MmIdentity MmIdentity;

/* 24.008 9.2.15a. */
enum MmInformationElement {
    MM_INFORMATION_FULL_NAME = 0x43,
    MM_INFORMATION_SHORT_NAME = 0x45,
    MM_INFORMATION_TIME_ZONE = 0x46,
    MM_INFORMATION_UNIVERSAL_TIME = 0x47,
    MM_INFORMATION_DAYLIGHT_SAVING = 0x49,
};

/* 24.008 10.5.3.6. */
enum MmCause {
    MM_CAUSE_IMSI_UNKNOWN_IN_VLR = 0x04,
    MM_CAUSE_NETWORK_FAILURE = 0x11,
    MM_CAUSE_SERVICE_OPTION_NOT_SUPPORTED = 0x20,
    MM_CAUSE_MESSAGE_TYPE_UNKNOWN = 0x61,
};

struct MmIdentity {
    GSM48MobileIdentityType type;
    char imsi[GSM_BTS_IMSI_DIGITS_MAX + 1];
    uint32_t tmsi;
};

static bool gsm_bts_mm_decode_imsi(const uint8_t *value, size_t length, char imsi[GSM_BTS_IMSI_DIGITS_MAX + 1]) {
    size_t digits = 2 * length - (value[0] & IDENTITY_ODD_DIGITS ? 1 : 2);

    if (digits < GSM_BTS_IMSI_DIGITS_MIN || digits > GSM_BTS_IMSI_DIGITS_MAX)
        return false;
    for (size_t i = 0; i < digits; i++) {
        uint8_t octet = value[(i + 1) / 2];
        uint8_t digit = i % 2 == 0 ? octet >> 4 : octet & 0x0F;
        if (digit > 9)
            return false;
        imsi[i] = '0' + digit;
    }
    imsi[digits] = '\0';
    return true;
}

/* Decodes the Mobile Identity whose length octet is at @offset; false unless it is a well-formed IMSI or TMSI. */
static bool gsm_bts_mm_decode_identity(
    const uint8_t *message,
    size_t length,
    size_t offset,
    MmIdentity *identity
) {
    if (length <= offset || message[offset] == 0 || length - offset - 1 < message[offset])
        return false;

    size_t value_length = message[offset];
    const uint8_t *value = &message[offset + 1];
    identity->type = value[0] & IDENTITY_TYPE_MASK;
    switch (identity->type) {
        case GSM48_MI_IMSI:
            return gsm_bts_mm_decode_imsi(value, value_length, identity->imsi);
        case GSM48_MI_TMSI:
            if (value_length != IDENTITY_TMSI_BYTES)
                return false;
            identity->tmsi = ldl_be_p(&value[1]);
            return true;
        default:
            return false;
    }
}

/* 24.008 4.3.1.5: until TMSI REALLOCATION COMPLETE the mobile may use the old and the new TMSI. */
static bool gsm_bts_mm_is_registered(const GSMBts *bts, const MmIdentity *identity) {
    const GSMBtsSubscriber *subscriber = &bts->subscriber;

    if (identity->type == GSM48_MI_IMSI)
        return strcmp(identity->imsi, subscriber->imsi) == 0;
    return identity->tmsi != GSM48_TMSI_NONE &&
        (identity->tmsi == subscriber->tmsi || identity->tmsi == subscriber->new_tmsi);
}

static void gsm_bts_mm_start_procedure(GSMBtsConnection *connection, GSMBtsMmProcedure procedure) {
    int64_t timeout_ns = procedure == GSM_BTS_MM_SERVICE ? MM_SERVICE_TIMER_NS : MM_NETWORK_TIMER_NS;

    connection->mm_procedure = procedure;
    timer_mod(connection->mm_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + timeout_ns);
}

static void gsm_bts_mm_stop(GSMBtsConnection *connection) {
    connection->mm_procedure = GSM_BTS_MM_NONE;
    timer_del(connection->mm_timer);
}

static bool gsm_bts_mm_is_service_waiting(const GSMBts *bts) {
    return bts->is_ussd_pending || gsm_bts_sms_is_waiting(bts) || gsm_bts_cc_is_paging(bts);
}

/*
 * A service that waited for the end of the lost connection pages the mobile; one whose page was answered fails with the
 * security procedures of the answer.
 */
void gsm_bts_mm_reset(GSMBtsConnection *connection) {
    bool was_service_open = connection->is_service_open;
    bool was_paged = connection->mm_request == GSM_BTS_MM_PAGING_RESPONSE;

    gsm_bts_mm_stop(connection);
    connection->mm_request = GSM_BTS_MM_LOCATION_UPDATE;
    connection->is_service_open = false;
    connection->has_classmark_2 = false;
    gsm_bts_cc_reset(connection);
    gsm_bts_ss_reset(connection);
    gsm_bts_sms_reset(connection);
    if (!gsm_bts_mm_is_service_waiting(connection->bts))
        return;
    if (was_service_open) {
        gsm_bts_mm_request_service(connection->bts);
    } else if (was_paged) {
        gsm_bts_mm_handle_paging_failed(connection->bts);
    }
}

/*
 * 24.008 4.3.1.5, 4.3.2.6 and 4.3.3.4: T3250, T3260 and T3270 end in the release of the RR connection. An accepted
 * service that the mobile does not start leaves the connection to the others.
 */
static void gsm_bts_mm_handle_timer(void *opaque) {
    GSMBtsConnection *connection = opaque;

    if (connection->is_service_open) {
        gsm_bts_mm_stop(connection);
        gsm_bts_mm_run_services(connection);
    } else {
        gsm_bts_rr_release(connection);
    }
}

void gsm_bts_mm_init(GSMBtsConnection *connection) {
    connection->mm_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_mm_handle_timer, connection);
    gsm_bts_ss_init(connection);
    gsm_bts_sms_init(connection);
}

void gsm_bts_mm_cleanup(GSMBtsConnection *connection) {
    gsm_bts_ss_cleanup(connection);
    gsm_bts_sms_cleanup(connection);
    timer_free(connection->mm_timer);
}

static void gsm_bts_mm_send_cause(GSMBtsConnection *connection, GSM48MmMessage type, uint8_t cause) {
    uint8_t message[] = { GSM48_PD_MM, type, cause };

    gsm_bts_rr_send(connection, message, sizeof(message));
}

/* A new subscriber takes a number, a known one gets the messages that waited for it. */
static void gsm_bts_mm_handle_attached(GSMBts *bts, bool is_new) {
    const char *imsi = bts->subscriber.imsi;
    const char *digits = &imsi[MAX(strlen(imsi), NUMBER_IMSI_DIGITS) - NUMBER_IMSI_DIGITS];
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];

    bts->subscriber.is_attached = true;
    if (is_new) {
        snprintf(number, sizeof(number), "%" PRIu64, g_ascii_strtoull(digits, NULL, 10));
        gsm_peer_claim(bts->peer, bts->number ? bts->number : number);
        if (bts->sends_provisioning)
            gsm_bts_push_send_provisioning(bts);
    }
    gsm_bts_smsc_alert(bts);
}

static size_t gsm_bts_mm_encode_network_name(uint8_t *element, MmInformationElement iei, const char *name) {
    gunichar characters[NETWORK_NAME_MAX];
    uint8_t septets[NETWORK_NAME_MAX];
    int count = charset_te_to_unicode(CHARSET_IRA, name, characters, ARRAY_SIZE(characters));
    int septet_count = charset_unicode_to_gsm7(characters, count, septets, sizeof(septets));
    size_t length = charset_pack_gsm7(septets, septet_count, 0, &element[3]);

    element[0] = iei;
    element[1] = 1 + length;
    element[2] = NETWORK_NAME_GSM7 | ((length * 8 - septet_count * 7) & NETWORK_NAME_SPARE_BITS_MASK);
    return 3 + length;
}

/* 24.008 4.3.6: the names of the network and its time. */
static void gsm_bts_mm_send_information(GSMBtsConnection *connection) {
    g_autoptr(GDateTime) now = g_date_time_new_now_local();
    uint8_t timestamp[GSM_SMS_TIMESTAMP_BYTES];
    uint8_t message[GSM_LAPDM_MESSAGE_MAX] = { GSM48_PD_MM, GSM48_MT_MM_INFORMATION };
    size_t length = GSM48_L3_HEADER_BYTES;

    gsm_bts_encode_timestamp(true, timestamp);
    length += gsm_bts_mm_encode_network_name(&message[length], MM_INFORMATION_FULL_NAME, NETWORK_FULL_NAME);
    length += gsm_bts_mm_encode_network_name(&message[length], MM_INFORMATION_SHORT_NAME, NETWORK_SHORT_NAME);
    message[length++] = MM_INFORMATION_TIME_ZONE;
    message[length++] = timestamp[GSM_SMS_TIMESTAMP_BYTES - 1];
    message[length++] = MM_INFORMATION_UNIVERSAL_TIME;
    memcpy(&message[length], timestamp, sizeof(timestamp));
    length += sizeof(timestamp);
    message[length++] = MM_INFORMATION_DAYLIGHT_SAVING;
    message[length++] = 1;
    message[length++] = g_date_time_is_daylight_savings(now);
    gsm_bts_rr_send(connection, message, length);
}

/* 24.008 4.4.4.6 and 9.2.13: the accept carries a new TMSI, which the mobile confirms. */
static void gsm_bts_mm_accept_location_update(GSMBtsConnection *connection) {
    GSMBts *bts = connection->bts;
    GSMBtsSubscriber *subscriber = &bts->subscriber;
    uint8_t accept[GSM48_L3_HEADER_BYTES + GSM48_LAI_BYTES + 2 + IDENTITY_TMSI_BYTES] = {
        GSM48_PD_MM, GSM48_MT_MM_LOCATION_UPDATING_ACCEPT
    };
    uint8_t *identity = &accept[GSM48_L3_HEADER_BYTES + GSM48_LAI_BYTES];

    bool is_new = strcmp(connection->imsi, subscriber->imsi) != 0;
    if (is_new) {
        pstrcpy(subscriber->imsi, sizeof(subscriber->imsi), connection->imsi);
        subscriber->tmsi = GSM48_TMSI_NONE;
    }
    subscriber->new_tmsi = g_random_int() & TMSI_VALUE_MASK;
    memcpy(&accept[GSM48_L3_HEADER_BYTES], bts->lai, GSM48_LAI_BYTES);
    identity[0] = GSM48_MOBILE_IDENTITY_IEI;
    identity[1] = IDENTITY_TMSI_BYTES;
    identity[2] = IDENTITY_TMSI_HEADER;
    stl_be_p(&identity[3], subscriber->new_tmsi);
    gsm_bts_rr_send(connection, accept, sizeof(accept));
    gsm_bts_mm_send_information(connection);
    gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_TMSI_REALLOCATION);
    gsm_bts_mm_handle_attached(bts, is_new);
}

/* 24.008 4.4.4.7 and 4.5.1.1; a paged mobile has no request to reject. */
static void gsm_bts_mm_reject(GSMBtsConnection *connection, uint8_t cause) {
    switch (connection->mm_request) {
        case GSM_BTS_MM_LOCATION_UPDATE:
            gsm_bts_mm_send_cause(connection, GSM48_MT_MM_LOCATION_UPDATING_REJECT, cause);
            break;
        case GSM_BTS_MM_CM_SERVICE:
            gsm_bts_mm_send_cause(connection, GSM48_MT_MM_CM_SERVICE_REJECT, cause);
            break;
        case GSM_BTS_MM_PAGING_RESPONSE:
            break;
    }
    gsm_bts_rr_release(connection);
}

static void gsm_bts_mm_accept_service(GSMBtsConnection *connection) {
    static const uint8_t accept[] = { GSM48_PD_MM, GSM48_MT_MM_CM_SERVICE_ACCEPT };

    gsm_bts_rr_send(connection, accept, sizeof(accept));
    gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_SERVICE);
}

/* A service that pages the mobile goes on the connection the mobile opened itself. */
static void gsm_bts_mm_open_service(GSMBtsConnection *connection) {
    connection->is_service_open = true;
    gsm_bts_rr_stop_paging(connection->bts);
}

/* The mobile is identified, and authenticated and ciphered when the cell is set to. */
static void gsm_bts_mm_handle_secured(GSMBtsConnection *connection) {
    switch (connection->mm_request) {
        case GSM_BTS_MM_LOCATION_UPDATE:
            gsm_bts_mm_accept_location_update(connection);
            break;
        case GSM_BTS_MM_CM_SERVICE:
            gsm_bts_mm_open_service(connection);
            gsm_bts_mm_accept_service(connection);
            break;
        case GSM_BTS_MM_PAGING_RESPONSE:
            gsm_bts_mm_open_service(connection);
            gsm_bts_mm_run_services(connection);
            break;
    }
}

/* 24.008 4.3.2.1. */
static void gsm_bts_mm_start_authentication(GSMBtsConnection *connection) {
    uint8_t request[GSM48_L3_HEADER_BYTES + 1 + GSM48_RAND_BYTES] = {
        GSM48_PD_MM, GSM48_MT_MM_AUTHENTICATION_REQUEST
    };

    request[GSM48_L3_HEADER_BYTES] = gsm_bts_create_challenge(connection->bts, &request[GSM48_L3_HEADER_BYTES + 1],
        connection->sres, connection->kc);
    gsm_bts_rr_send(connection, request, sizeof(request));
    gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_AUTHENTICATION);
}

static void gsm_bts_mm_handle_identified(GSMBtsConnection *connection, const char *imsi) {
    pstrcpy(connection->imsi, sizeof(connection->imsi), imsi);
    if (connection->bts->cipher == GSM_BTS_CIPHER_OFF || connection->cipher_state != GSM_BTS_NOT_CIPHERED) {
        gsm_bts_mm_handle_secured(connection);
    } else {
        gsm_bts_mm_start_authentication(connection);
    }
}

static void gsm_bts_mm_start_ciphering(GSMBtsConnection *connection) {
    GsmBtsCipher mode = connection->bts->cipher;
    bool has_a5_1 = !(connection->classmark[0] & CLASSMARK_NO_A5_1);
    bool has_a5_3 = connection->classmark[2] & CLASSMARK_A5_3;
    bool can_use_a5_1 = has_a5_1 && mode != GSM_BTS_CIPHER_A5_3;
    bool can_use_a5_3 = has_a5_3 && mode != GSM_BTS_CIPHER_A5_1;

    if (can_use_a5_1 || can_use_a5_3) {
        gsm_bts_rr_start_ciphering(connection, can_use_a5_3 ? GSM_A5_3 : GSM_A5_1);
        gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_CIPHERING);
    } else if (mode == GSM_BTS_CIPHER_AUTO) {
        gsm_bts_mm_stop(connection);
        gsm_bts_mm_handle_secured(connection);
    } else {
        gsm_bts_mm_reject(connection, MM_CAUSE_NETWORK_FAILURE);
    }
}

/* 24.008 4.3.2.5. Classmark 1 of the location update does not tell about A5/3, so the cell asks for Classmark 2. */
static void gsm_bts_mm_handle_authentication(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    static const uint8_t reject[] = { GSM48_PD_MM, GSM48_MT_MM_AUTHENTICATION_REJECT };
    static const uint8_t classmark_enquiry[] = { GSM48_PD_RR, GSM48_MT_RR_CLASSMARK_ENQUIRY };

    if (connection->mm_procedure != GSM_BTS_MM_AUTHENTICATION)
        return;
    if (length < AUTHENTICATION_RESPONSE_SRES + GSM48_SRES_BYTES ||
        memcmp(&message[AUTHENTICATION_RESPONSE_SRES], connection->sres, GSM48_SRES_BYTES) != 0) {
        gsm_bts_rr_send(connection, reject, sizeof(reject));
        gsm_bts_rr_release(connection);
        return;
    }
    if (connection->has_classmark_2 || connection->bts->cipher == GSM_BTS_CIPHER_A5_1) {
        gsm_bts_mm_start_ciphering(connection);
        return;
    }
    gsm_bts_rr_send(connection, classmark_enquiry, sizeof(classmark_enquiry));
    gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_CLASSMARK);
}

void gsm_bts_mm_handle_classmark(GSMBtsConnection *connection) {
    if (connection->mm_procedure == GSM_BTS_MM_CLASSMARK)
        gsm_bts_mm_start_ciphering(connection);
}

/* 24.008 4.5.1.1: to a mobile that asked for a service, the end of the ciphering mode setting is the acceptance. */
void gsm_bts_mm_handle_ciphered(GSMBtsConnection *connection) {
    if (connection->mm_procedure != GSM_BTS_MM_CIPHERING)
        return;
    if (connection->mm_request == GSM_BTS_MM_CM_SERVICE) {
        gsm_bts_mm_open_service(connection);
        gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_SERVICE);
        return;
    }
    gsm_bts_mm_stop(connection);
    gsm_bts_mm_handle_secured(connection);
}

/* 24.008 4.4.4.4 and 4.3.1.0: a TMSI of another location area or an unknown one makes the cell ask for the IMSI. */
static void gsm_bts_mm_handle_location_update(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    static const uint8_t identity_request[] = { GSM48_PD_MM, GSM48_MT_MM_IDENTITY_REQUEST, GSM48_MI_IMSI };
    const GSMBts *bts = connection->bts;
    MmIdentity identity;

    connection->mm_request = GSM_BTS_MM_LOCATION_UPDATE;
    if (bts->lu_reject_cause) {
        gsm_bts_mm_reject(connection, bts->lu_reject_cause);
        return;
    }
    if (length > LU_REQUEST_CLASSMARK)
        connection->classmark[0] = message[LU_REQUEST_CLASSMARK];
    bool is_decoded = gsm_bts_mm_decode_identity(message, length, LU_REQUEST_IDENTITY, &identity);
    if (is_decoded && identity.type == GSM48_MI_IMSI) {
        gsm_bts_mm_handle_identified(connection, identity.imsi);
        return;
    }
    if (is_decoded && memcmp(&message[LU_REQUEST_LAI], bts->lai, GSM48_LAI_BYTES) == 0 &&
        gsm_bts_mm_is_registered(bts, &identity)) {
        gsm_bts_mm_handle_identified(connection, bts->subscriber.imsi);
        return;
    }
    gsm_bts_rr_send(connection, identity_request, sizeof(identity_request));
    gsm_bts_mm_start_procedure(connection, GSM_BTS_MM_IDENTIFICATION);
}

static void gsm_bts_mm_handle_identity(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    MmIdentity identity;

    if (connection->mm_procedure != GSM_BTS_MM_IDENTIFICATION)
        return;
    if (!gsm_bts_mm_decode_identity(message, length, IDENTITY_RESPONSE_IDENTITY, &identity) ||
        identity.type != GSM48_MI_IMSI) {
        gsm_bts_rr_release(connection);
        return;
    }
    gsm_bts_mm_handle_identified(connection, identity.imsi);
}

static void gsm_bts_mm_handle_tmsi_complete(GSMBtsConnection *connection) {
    GSMBtsSubscriber *subscriber = &connection->bts->subscriber;

    if (connection->mm_procedure != GSM_BTS_MM_TMSI_REALLOCATION)
        return;
    subscriber->tmsi = subscriber->new_tmsi;
    gsm_bts_rr_release(connection);
}

/* The start CM SERVICE REQUEST and PAGING RESPONSE share: Classmark 2 and the identity of a registered mobile. */
static bool gsm_bts_mm_decode_service_start(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    const uint8_t *classmark = &message[SERVICE_REQUEST_CLASSMARK];
    MmIdentity identity;

    if (!gsm_bts_mm_decode_identity(message, length, SERVICE_REQUEST_IDENTITY, &identity) ||
        !gsm_bts_mm_is_registered(connection->bts, &identity))
        return false;
    connection->has_classmark_2 = classmark[0] == GSM48_CLASSMARK_2_BYTES;
    if (connection->has_classmark_2)
        memcpy(connection->classmark, &classmark[1], GSM48_CLASSMARK_2_BYTES);
    return true;
}

/* 24.008 4.5.1.1: cause 4 makes a mobile that is not registered here update its location. */
static void gsm_bts_mm_handle_service_request(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    connection->mm_request = GSM_BTS_MM_CM_SERVICE;
    if (!gsm_bts_mm_decode_service_start(connection, message, length)) {
        gsm_bts_mm_reject(connection, MM_CAUSE_IMSI_UNKNOWN_IN_VLR);
        return;
    }
    uint8_t service = message[SERVICE_REQUEST_TYPE] & GSM48_CM_SERVICE_TYPE_MASK;
    if (service != GSM48_CM_SERVICE_CALL && service != GSM48_CM_SERVICE_SS && service != GSM48_CM_SERVICE_SMS) {
        if (connection->is_service_open) {
            gsm_bts_mm_send_cause(connection, GSM48_MT_MM_CM_SERVICE_REJECT, MM_CAUSE_SERVICE_OPTION_NOT_SUPPORTED);
        } else {
            gsm_bts_mm_reject(connection, MM_CAUSE_SERVICE_OPTION_NOT_SUPPORTED);
        }
        return;
    }
    if (connection->is_service_open) {
        gsm_bts_mm_accept_service(connection);
        return;
    }
    gsm_bts_mm_handle_identified(connection, connection->bts->subscriber.imsi);
}

/* 24.008 4.5.1.3.1. */
static void gsm_bts_mm_handle_paging_response(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    if (!gsm_bts_mm_decode_service_start(connection, message, length)) {
        gsm_bts_rr_release(connection);
        return;
    }
    connection->mm_request = GSM_BTS_MM_PAGING_RESPONSE;
    gsm_bts_rr_stop_paging(connection->bts);
    gsm_bts_mm_handle_identified(connection, connection->bts->subscriber.imsi);
}

/* 24.008 4.3.4. */
static void gsm_bts_mm_handle_imsi_detach(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    GSMBts *bts = connection->bts;
    MmIdentity identity;

    if (gsm_bts_mm_decode_identity(message, length, IMSI_DETACH_IDENTITY, &identity) &&
        gsm_bts_mm_is_registered(bts, &identity))
        bts->subscriber.is_attached = false;
    gsm_bts_rr_release(connection);
}

/* 24.008 10.5.1.4: the TMSI, or the IMSI while the mobile has not confirmed the last TMSI (4.3.1.5). */
size_t gsm_bts_mm_encode_paging_identity(const GSMBts *bts, uint8_t identity[GSM48_MOBILE_IDENTITY_MAX]) {
    const GSMBtsSubscriber *subscriber = &bts->subscriber;
    size_t digits = strlen(subscriber->imsi);

    if (subscriber->tmsi != GSM48_TMSI_NONE && subscriber->tmsi == subscriber->new_tmsi) {
        identity[0] = IDENTITY_TMSI_HEADER;
        stl_be_p(&identity[1], subscriber->tmsi);
        return IDENTITY_TMSI_BYTES;
    }
    identity[0] = GSM48_MI_IMSI | (digits % 2 ? IDENTITY_ODD_DIGITS : 0) | ((subscriber->imsi[0] - '0') << 4);
    for (size_t i = 1; i < digits; i += 2) {
        uint8_t high = i + 1 < digits ? subscriber->imsi[i + 1] - '0' : IDENTITY_FILLER;
        identity[(i + 1) / 2] = (high << 4) | (subscriber->imsi[i] - '0');
    }
    return digits / 2 + 1;
}

/* 24.008 4.5.1.3.1: a service of the network goes on an open connection as soon as it is free, or pages the mobile. */
void gsm_bts_mm_request_service(GSMBts *bts) {
    for (size_t i = 0; i < GSM_BTS_CONNECTIONS_MAX; i++) {
        if (bts->connections[i].is_service_open) {
            gsm_bts_mm_run_services(&bts->connections[i]);
            return;
        }
    }
    if (bts->subscriber.is_attached) {
        gsm_bts_rr_start_paging(bts);
    } else {
        gsm_bts_mm_handle_paging_failed(bts);
    }
}

void gsm_bts_mm_handle_paging_failed(GSMBts *bts) {
    bts->is_ussd_pending = false;
    gsm_bts_sms_fail_waiting(bts);
    gsm_bts_cc_fail_paging(bts);
}

/* The messages with which the mobile starts a transaction of a service that the cell accepted. */
static bool gsm_bts_mm_is_service_start(const uint8_t *message) {
    uint8_t type = message[GSM48_MESSAGE_TYPE_OFFSET] & GSM48_MT_MASK;

    switch (message[0] & GSM48_PD_MASK) {
        case GSM48_PD_CC:
            return type == GSM_CC_SETUP;
        case GSM48_PD_SS:
            return type == GSM_SS_REGISTER;
        case GSM48_PD_SMS:
            return type == GSM_CP_DATA && !(message[0] & GSM48_TI_FLAG);
        default:
            return false;
    }
}

void gsm_bts_mm_handle_service_message(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    if (!connection->is_service_open)
        return;
    if (connection->mm_procedure == GSM_BTS_MM_SERVICE && gsm_bts_mm_is_service_start(message))
        gsm_bts_mm_stop(connection);
    switch (message[0] & GSM48_PD_MASK) {
        case GSM48_PD_CC:
            gsm_bts_cc_handle_message(connection, message, length);
            break;
        case GSM48_PD_SMS:
            gsm_bts_sms_handle_message(connection, message, length);
            gsm_bts_mm_run_services(connection);
            break;
        case GSM48_PD_SS:
            gsm_bts_ss_handle_message(connection, message, length);
            break;
    }
}

/*
 * Starts the services that wait; without any transaction the connection is released (24.008 4.5.3.1). During an
 * assignment nothing starts or ends. A call that has no traffic channel yet holds up the others, because the assignment
 * would cut the link of a short message.
 */
void gsm_bts_mm_run_services(GSMBtsConnection *connection) {
    if (!connection->is_service_open || connection->mm_procedure != GSM_BTS_MM_NONE || connection->is_assigning)
        return;
    gsm_bts_cc_start_pending(connection);
    bool has_call = gsm_bts_cc_is_active(connection);
    if (has_call && connection->lapdm == &connection->sdcch)
        return;
    gsm_bts_sms_start_delivery(connection);
    bool has_ss = connection->ss.is_active || gsm_bts_ussd_start_pending(connection);
    if (!has_call && !has_ss && !gsm_bts_sms_is_active(connection))
        gsm_bts_rr_release(connection);
}

void gsm_bts_mm_handle_sms_link_lost(GSMBtsConnection *connection) {
    gsm_bts_sms_reset(connection);
    gsm_bts_mm_run_services(connection);
}

/* 24.008 8.4: a message type the network does not know gets MM STATUS. */
void gsm_bts_mm_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    switch (message[GSM48_MESSAGE_TYPE_OFFSET] & GSM48_MT_MASK) {
        case GSM48_MT_MM_LOCATION_UPDATING_REQUEST:
            gsm_bts_mm_handle_location_update(connection, message, length);
            break;
        case GSM48_MT_MM_IDENTITY_RESPONSE:
            gsm_bts_mm_handle_identity(connection, message, length);
            break;
        case GSM48_MT_MM_AUTHENTICATION_RESPONSE:
            gsm_bts_mm_handle_authentication(connection, message, length);
            break;
        case GSM48_MT_MM_TMSI_REALLOCATION_COMPLETE:
            gsm_bts_mm_handle_tmsi_complete(connection);
            break;
        case GSM48_MT_MM_CM_SERVICE_REQUEST:
            gsm_bts_mm_handle_service_request(connection, message, length);
            break;
        case GSM48_MT_MM_CM_SERVICE_ABORT:
            gsm_bts_rr_release(connection);
            break;
        case GSM48_MT_MM_IMSI_DETACH_INDICATION:
            gsm_bts_mm_handle_imsi_detach(connection, message, length);
            break;
        case GSM48_MT_MM_STATUS:
            break;
        default:
            gsm_bts_mm_send_cause(connection, GSM48_MT_MM_STATUS, MM_CAUSE_MESSAGE_TYPE_UNKNOWN);
            break;
    }
}

/* 24.008 8.1: an initial message the network cannot handle releases the RR connection. */
void gsm_bts_mm_handle_initial(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    if (length < GSM48_L3_HEADER_BYTES) {
        gsm_bts_rr_release(connection);
        return;
    }

    uint8_t type = message[GSM48_MESSAGE_TYPE_OFFSET];
    if (message[0] == GSM48_PD_RR && type == GSM48_MT_RR_PAGING_RESPONSE) {
        gsm_bts_mm_handle_paging_response(connection, message, length);
        return;
    }
    if (message[0] != GSM48_PD_MM) {
        gsm_bts_rr_release(connection);
        return;
    }
    switch (type & GSM48_MT_MASK) {
        case GSM48_MT_MM_LOCATION_UPDATING_REQUEST:
        case GSM48_MT_MM_CM_SERVICE_REQUEST:
        case GSM48_MT_MM_IMSI_DETACH_INDICATION:
            gsm_bts_mm_handle_message(connection, message, length);
            break;
        default:
            gsm_bts_rr_release(connection);
            break;
    }
}
