/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "hw/gsm/bts/bts.h"

/* 23.011 2.1.2.1: SS-Status. */
#define SS_STATUS_ACTIVE 0x01
#define SS_STATUS_REGISTERED 0x02
#define SS_STATUS_PROVISIONED 0x04
#define SS_STATUS_QUIESCENT 0x08

/* 29.002 17.7.4: the tags of the arguments, of SS-Info, of ForwardingFeature and of InterrogateSS-Res. */
#define ARGUMENT_BEARER_SERVICE 0x82
#define ARGUMENT_TELESERVICE 0x83
#define ARGUMENT_NUMBER 0x84
#define ARGUMENT_NO_REPLY_TIME 0x85
#define INFO_FORWARDING 0xA0
#define INFO_BARRING 0xA1
#define FEATURE_TELESERVICE 0x83
#define FEATURE_STATUS 0x84
#define FEATURE_NUMBER 0x85
#define FEATURE_NO_REPLY_TIME 0x87
#define INTERROGATE_STATUS 0x80
#define INTERROGATE_GROUPS 0xA2
#define INTERROGATE_FORWARDING 0xA3
#define INTERROGATE_GENERIC 0xA4
#define CLIR_TEMPORARY_DEFAULT_ALLOWED 2

/* 24.080 4.4.2: the tags of NotifySS-Arg; the cell needs no answer to the operation. */
#define NOTIFY_CODE 0x81
#define NOTIFY_STATUS 0x84
#define NOTIFY_NOTIFICATION 0x85
#define NOTIFY_INVOKE_ID 1

/* 29.002 17.7.9: TeleserviceCode. */
#define TELESERVICE_ALL 0x00
#define TELESERVICE_ALL_SPEECH 0x10
#define TELESERVICE_TELEPHONY 0x11
#define TELESERVICE_ALL_SMS 0x20
#define TELESERVICE_SMS_MT 0x21
#define TELESERVICE_SMS_MO 0x22
#define TELESERVICE_ALL_DATA 0x70
#define TELESERVICE_ALL_EXCEPT_SMS 0x80

/* 22.082 3.2: the no reply condition timer in seconds; the network gives the first value. */
#define NO_REPLY_SECONDS_MIN 5
#define NO_REPLY_SECONDS_MAX 30
#define NO_REPLY_SECONDS_DEFAULT 20

#define PASSWORD_DEFAULT "0000"
/* 23.011: the count of wrong passwords that the network still accepts. */
#define WRONG_PASSWORDS_MAX 3

#define FORWARDING_FEATURE_MAX (4 * 3 + GSM_CC_NUMBER_IE_BYTES_MAX)
#define SERVICE_INFO_MAX 80

/* 24.008 10.5.4.7: the type of number. */
#define NUMBER_TYPE_MASK 0x70
#define NUMBER_TYPE_INTERNATIONAL 0x10
#define INTERNATIONAL_PREFIX "00"

typedef enum PasswordGuidance PasswordGuidance;
typedef enum PasswordFailure PasswordFailure;
typedef struct ServiceArgument ServiceArgument;

/* 29.002 17.7.4: GuidanceInfo. */
enum PasswordGuidance {
    PASSWORD_ENTER = 0,
    PASSWORD_ENTER_NEW = 1,
    PASSWORD_ENTER_NEW_AGAIN = 2,
};

/* 29.002 17.7.7: PW-RegistrationFailureCause. */
enum PasswordFailure {
    PASSWORD_INVALID_FORMAT = 1,
    PASSWORD_MISMATCH = 2,
};

/*
 * ServiceArgument: RegisterSS-Arg or SS-ForBS-Code.
 * @groups: the basic services it names, all of them without any.
 * @no_reply_seconds: zero when it is absent.
 */
struct ServiceArgument {
    uint8_t code;
    uint8_t groups;
    bool is_bearer_service;
    bool has_number;
    GSMCallNumber number;
    uint8_t no_reply_seconds;
};

static const uint8_t forwarding_codes[GSM_BTS_FORWARDINGS] = {
    [GSM_BTS_FORWARD_UNCONDITIONAL] = GSM_SS_CODE_CFU,
    [GSM_BTS_FORWARD_BUSY] = GSM_SS_CODE_CFB,
    [GSM_BTS_FORWARD_NO_REPLY] = GSM_SS_CODE_CFNRY,
    [GSM_BTS_FORWARD_NOT_REACHABLE] = GSM_SS_CODE_CFNRC,
};

static const uint8_t barring_codes[GSM_BTS_BARRINGS] = {
    [GSM_BTS_BAR_OUTGOING] = GSM_SS_CODE_BAOC,
    [GSM_BTS_BAR_OUTGOING_INTERNATIONAL] = GSM_SS_CODE_BOIC,
    [GSM_BTS_BAR_OUTGOING_EXCEPT_HOME] = GSM_SS_CODE_BOIC_EXCEPT_HOME,
    [GSM_BTS_BAR_INCOMING] = GSM_SS_CODE_BAIC,
    [GSM_BTS_BAR_INCOMING_ROAMING] = GSM_SS_CODE_BIC_ROAMING,
};

/* Whether a request with the code @request, which may stand for a group, concerns the service @code. */
static bool gsm_bts_services_is_covered(uint8_t code, uint8_t request) {
    switch (request) {
        case GSM_SS_CODE_ALL_FORWARDING:
            return code >= GSM_SS_CODE_CFU && code <= GSM_SS_CODE_CFNRC;
        case GSM_SS_CODE_CONDITIONAL_FORWARDING:
            return code >= GSM_SS_CODE_CFB && code <= GSM_SS_CODE_CFNRC;
        case GSM_SS_CODE_ALL_BARRING:
            return code >= GSM_SS_CODE_BAOC && code <= GSM_SS_CODE_BIC_ROAMING;
        case GSM_SS_CODE_OUTGOING_BARRING:
            return code >= GSM_SS_CODE_BAOC && code <= GSM_SS_CODE_BOIC_EXCEPT_HOME;
        case GSM_SS_CODE_INCOMING_BARRING:
            return code >= GSM_SS_CODE_BAIC && code <= GSM_SS_CODE_BIC_ROAMING;
        default:
            return code == request;
    }
}

static bool gsm_bts_services_is_forwarding_code(uint8_t code) {
    return code == GSM_SS_CODE_ALL_FORWARDING || code == GSM_SS_CODE_CFU ||
        (code >= GSM_SS_CODE_CONDITIONAL_FORWARDING && code <= GSM_SS_CODE_CFNRC);
}

static bool gsm_bts_services_is_barring_code(uint8_t code) {
    return (code >= GSM_SS_CODE_ALL_BARRING && code <= GSM_SS_CODE_BOIC_EXCEPT_HOME) ||
        (code >= GSM_SS_CODE_INCOMING_BARRING && code <= GSM_SS_CODE_BIC_ROAMING);
}

static bool gsm_bts_services_is_international(const GSMCallNumber *number) {
    return (number->type & NUMBER_TYPE_MASK) == NUMBER_TYPE_INTERNATIONAL ||
        g_str_has_prefix(number->digits, INTERNATIONAL_PREFIX);
}

static uint8_t gsm_bts_services_decode_teleservice(uint8_t code) {
    switch (code) {
        case TELESERVICE_ALL:
            return GSM_BTS_SERVICE_SPEECH | GSM_BTS_SERVICE_SMS;
        case TELESERVICE_ALL_SPEECH:
        case TELESERVICE_TELEPHONY:
        case TELESERVICE_ALL_EXCEPT_SMS:
            return GSM_BTS_SERVICE_SPEECH;
        case TELESERVICE_ALL_SMS:
        case TELESERVICE_SMS_MT:
        case TELESERVICE_SMS_MO:
        case TELESERVICE_ALL_DATA:
            return GSM_BTS_SERVICE_SMS;
        default:
            return 0;
    }
}

static bool gsm_bts_services_decode_argument(const uint8_t *data, size_t length, ServiceArgument *argument) {
    const uint8_t *sequence, *value;
    size_t sequence_length, value_length;
    size_t offset = 0;
    uint8_t tag;

    *argument = (ServiceArgument) { .groups = GSM_BTS_SERVICE_SPEECH | GSM_BTS_SERVICE_SMS };
    if (!gsm_ss_read_tlv(data, length, &offset, &tag, &sequence, &sequence_length) || tag != GSM_SS_TAG_SEQUENCE)
        return false;
    offset = 0;
    if (!gsm_ss_read_integer(sequence, sequence_length, &offset, GSM_SS_TAG_OCTET_STRING, &argument->code))
        return false;
    while (offset < sequence_length) {
        if (!gsm_ss_read_tlv(sequence, sequence_length, &offset, &tag, &value, &value_length) || !value_length)
            return false;
        switch (tag) {
            case ARGUMENT_BEARER_SERVICE:
                argument->is_bearer_service = true;
                break;
            case ARGUMENT_TELESERVICE:
                argument->groups = gsm_bts_services_decode_teleservice(value[0]);
                break;
            case ARGUMENT_NUMBER:
                argument->has_number = true;
                gsm_cc_read_number(value, value_length, &argument->number);
                break;
            case ARGUMENT_NO_REPLY_TIME:
                argument->no_reply_seconds = value[0];
                break;
        }
    }
    return true;
}

/* 23.082 1.1.3: an active CFU makes the conditional forwardings quiescent. */
static bool gsm_bts_services_is_quiescent(const GSMBtsServices *services, GSMBtsForwardingCondition condition) {
    return condition != GSM_BTS_FORWARD_UNCONDITIONAL && services->forwardings[GSM_BTS_FORWARD_UNCONDITIONAL].is_active;
}

static uint8_t gsm_bts_services_get_forwarding_status(
    const GSMBtsServices *services,
    GSMBtsForwardingCondition condition
) {
    const GSMBtsForwarding *forwarding = &services->forwardings[condition];
    uint8_t status = SS_STATUS_PROVISIONED;

    if (forwarding->is_registered)
        status |= SS_STATUS_REGISTERED;
    if (forwarding->is_active) {
        status |= SS_STATUS_ACTIVE;
        if (gsm_bts_services_is_quiescent(services, condition))
            status |= SS_STATUS_QUIESCENT;
    }
    return status;
}

const GSMCallNumber *gsm_bts_services_find_forwarding(const GSMBts *bts, GSMBtsForwardingCondition condition) {
    const GSMBtsServices *services = &bts->services;
    const GSMBtsForwarding *forwarding = &services->forwardings[condition];

    if (!forwarding->is_active || gsm_bts_services_is_quiescent(services, condition))
        return NULL;
    return &forwarding->number;
}

uint8_t gsm_bts_services_get_forwarding_code(GSMBtsForwardingCondition condition) {
    return forwarding_codes[condition];
}

int64_t gsm_bts_services_get_no_reply_time(const GSMBts *bts) {
    return bts->services.forwardings[GSM_BTS_FORWARD_NO_REPLY].no_reply_seconds * NANOSECONDS_PER_SECOND;
}

static size_t gsm_bts_services_put_notification(uint8_t *ie, uint8_t code, uint8_t tag, uint8_t value) {
    uint8_t content[GSM_BTS_NOTIFICATION_IE_BYTES], argument[GSM_BTS_NOTIFICATION_IE_BYTES];
    uint8_t component[GSM_BTS_NOTIFICATION_IE_BYTES];
    size_t length = gsm_ss_put_octet(content, NOTIFY_CODE, code);

    length += gsm_ss_put_octet(&content[length], tag, value);
    length = gsm_ss_put_tlv(argument, GSM_SS_TAG_SEQUENCE, content, length);
    length = gsm_ss_put_invoke(component, NOTIFY_INVOKE_ID, GSM_SS_OP_NOTIFY_SS, argument, length);
    return gsm_ss_put_ie(ie, GSM_SS_IEI_FACILITY, component, length);
}

size_t gsm_bts_services_put_forwarded(uint8_t *ie, uint8_t code, GSMBtsForwardedParty party) {
    return gsm_bts_services_put_notification(ie, code, NOTIFY_NOTIFICATION, party);
}

/* 24.082 1.1.1 and 2.1.1: with an outgoing call the network reminds of an active forwarding. */
size_t gsm_bts_services_put_reminder(const GSMBts *bts, uint8_t *ie) {
    uint8_t status = SS_STATUS_PROVISIONED | SS_STATUS_REGISTERED | SS_STATUS_ACTIVE;

    for (GSMBtsForwardingCondition condition = 0; condition < GSM_BTS_FORWARDINGS; condition++) {
        if (!bts->services.forwardings[condition].is_active)
            continue;
        uint8_t code = condition == GSM_BTS_FORWARD_UNCONDITIONAL ? GSM_SS_CODE_CFU :
            GSM_SS_CODE_CONDITIONAL_FORWARDING;
        return gsm_bts_services_put_notification(ie, code, NOTIFY_STATUS, status);
    }
    return 0;
}

/* 24.088 1.1 and 2.1. */
size_t gsm_bts_services_put_barring(uint8_t *ie, GSMSsCode code) {
    return gsm_bts_services_put_notification(ie, code, NOTIFY_STATUS, SS_STATUS_PROVISIONED | SS_STATUS_ACTIVE);
}

/*
 * 22.088 1.1: the cell knows no country codes, so an international number is always a foreign one, and the service
 * centre of a short message is always at home.
 */
bool gsm_bts_services_is_call_barred(const GSMBts *bts, const GSMCallNumber *number) {
    const uint8_t *barrings = bts->services.barrings;
    uint8_t international = barrings[GSM_BTS_BAR_OUTGOING_INTERNATIONAL] | barrings[GSM_BTS_BAR_OUTGOING_EXCEPT_HOME];

    if (barrings[GSM_BTS_BAR_OUTGOING] & GSM_BTS_SERVICE_SPEECH)
        return true;
    return (international & GSM_BTS_SERVICE_SPEECH) && gsm_bts_services_is_international(number);
}

bool gsm_bts_services_is_message_barred(const GSMBts *bts) {
    return bts->services.barrings[GSM_BTS_BAR_OUTGOING] & GSM_BTS_SERVICE_SMS;
}

/* 22.082 1.6.88.7: BIC-Roam bars only abroad and is quiescent while CFU is active. */
bool gsm_bts_services_is_incoming_barred(const GSMBts *bts, GSMBtsServiceGroup group) {
    const GSMBtsServices *services = &bts->services;
    bool is_abroad = strncmp(bts->subscriber.imsi, bts->plmn, GSM48_MCC_DIGITS) != 0;
    bool is_forwarded = group == GSM_BTS_SERVICE_SPEECH &&
        services->forwardings[GSM_BTS_FORWARD_UNCONDITIONAL].is_active;

    if (services->barrings[GSM_BTS_BAR_INCOMING] & group)
        return true;
    return is_abroad && !is_forwarded && (services->barrings[GSM_BTS_BAR_INCOMING_ROAMING] & group);
}

static size_t gsm_bts_services_put_forwarding_feature(
    const GSMBtsServices *services,
    GSMBtsForwardingCondition condition,
    uint8_t *data
) {
    const GSMBtsForwarding *forwarding = &services->forwardings[condition];
    uint8_t content[FORWARDING_FEATURE_MAX];
    size_t length = gsm_ss_put_octet(content, FEATURE_TELESERVICE, TELESERVICE_ALL_SPEECH);

    length += gsm_ss_put_octet(&content[length], FEATURE_STATUS,
        gsm_bts_services_get_forwarding_status(services, condition));
    if (forwarding->is_registered) {
        length += gsm_cc_put_number(&content[length], FEATURE_NUMBER, &forwarding->number);
        if (condition == GSM_BTS_FORWARD_NO_REPLY)
            length += gsm_ss_put_octet(&content[length], FEATURE_NO_REPLY_TIME, forwarding->no_reply_seconds);
    }
    return gsm_ss_put_tlv(data, GSM_SS_TAG_SEQUENCE, content, length);
}

/* 24.082 1.2.1: the answer to a request for several forwardings tells about the first of them. */
static void gsm_bts_services_finish_forwarding(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    GSMBtsForwardingCondition condition
) {
    uint8_t feature[SERVICE_INFO_MAX], content[SERVICE_INFO_MAX], info[SERVICE_INFO_MAX];
    size_t feature_length = gsm_bts_services_put_forwarding_feature(&connection->bts->services, condition, feature);
    size_t length = gsm_ss_put_octet(content, GSM_SS_TAG_OCTET_STRING, forwarding_codes[condition]);

    length += gsm_ss_put_tlv(&content[length], GSM_SS_TAG_SEQUENCE, feature, feature_length);
    length = gsm_ss_put_tlv(info, INFO_FORWARDING, content, length);
    gsm_bts_ss_finish_operation(connection, operation, info, length);
}

/* 22.082 1.6.88: forwarding and the barring of the calls it would take or make exclude each other. */
static bool gsm_bts_services_is_forwarding_barred(const GSMBtsServices *services, const GSMCallNumber *number) {
    uint8_t all = services->barrings[GSM_BTS_BAR_OUTGOING] | services->barrings[GSM_BTS_BAR_INCOMING];
    uint8_t international = services->barrings[GSM_BTS_BAR_OUTGOING_INTERNATIONAL] |
        services->barrings[GSM_BTS_BAR_OUTGOING_EXCEPT_HOME];

    if (all & GSM_BTS_SERVICE_SPEECH)
        return true;
    return (international & GSM_BTS_SERVICE_SPEECH) && gsm_bts_services_is_international(number);
}

static void gsm_bts_services_register_forwarding(GSMBtsConnection *connection, const ServiceArgument *argument) {
    GSMBts *bts = connection->bts;
    GSMBtsServices *services = &bts->services;
    const GSMCallNumber *number = &argument->number;
    size_t digits = strlen(number->digits);
    bool is_time_valid = !argument->no_reply_seconds ||
        (argument->no_reply_seconds >= NO_REPLY_SECONDS_MIN && argument->no_reply_seconds <= NO_REPLY_SECONDS_MAX);
    int first = -1;

    if (!argument->has_number) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_DATA_MISSING);
        return;
    }
    if (!digits || digits > GSM_PEER_NUMBER_DIGITS_MAX || strspn(number->digits, "0123456789") != digits ||
        strcmp(number->digits, gsm_peer_get_number(bts->peer)) == 0 || !is_time_valid) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_UNEXPECTED_DATA_VALUE);
        return;
    }
    if (gsm_bts_services_is_forwarding_barred(services, number)) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_INCOMPATIBILITY);
        return;
    }
    for (int i = 0; i < GSM_BTS_FORWARDINGS; i++) {
        GSMBtsForwarding *forwarding = &services->forwardings[i];
        if (!gsm_bts_services_is_covered(forwarding_codes[i], argument->code))
            continue;
        forwarding->is_registered = true;
        forwarding->is_active = true;
        forwarding->number = *number;
        if (argument->no_reply_seconds)
            forwarding->no_reply_seconds = argument->no_reply_seconds;
        if (first < 0)
            first = i;
    }
    gsm_bts_services_finish_forwarding(connection, GSM_SS_OP_REGISTER_SS, first);
}

/* 23.082 1.1.2 to 1.1.4: activation and deactivation need a registered number, erasure does not. */
static void gsm_bts_services_change_forwarding(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const ServiceArgument *argument
) {
    GSMBtsServices *services = &connection->bts->services;
    bool is_affected[GSM_BTS_FORWARDINGS];
    bool is_barred = false;
    int first = -1;

    for (int i = GSM_BTS_FORWARDINGS - 1; i >= 0; i--) {
        const GSMBtsForwarding *forwarding = &services->forwardings[i];
        is_affected[i] = gsm_bts_services_is_covered(forwarding_codes[i], argument->code) &&
            (forwarding->is_registered || operation == GSM_SS_OP_ERASE_SS);
        if (!is_affected[i])
            continue;
        first = i;
        is_barred = is_barred || gsm_bts_services_is_forwarding_barred(services, &forwarding->number);
    }
    if (first < 0) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_STATUS);
        return;
    }
    if (operation == GSM_SS_OP_ACTIVATE_SS && is_barred) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_INCOMPATIBILITY);
        return;
    }
    for (int i = first; i < GSM_BTS_FORWARDINGS; i++) {
        if (!is_affected[i])
            continue;
        services->forwardings[i].is_active = operation == GSM_SS_OP_ACTIVATE_SS;
        services->forwardings[i].is_registered = operation != GSM_SS_OP_ERASE_SS;
    }
    gsm_bts_services_finish_forwarding(connection, operation, first);
}

/* 24.082 1.6 and 1.7.2: a mobile of phase 1, without an SS Version Indicator, learns of active forwardings only. */
static void gsm_bts_services_interrogate_forwarding(
    GSMBtsConnection *connection,
    const ServiceArgument *argument,
    bool is_phase_2
) {
    const GSMBtsServices *services = &connection->bts->services;
    uint8_t feature[SERVICE_INFO_MAX], result[SERVICE_INFO_MAX];
    int condition = -1;

    for (int i = 0; i < GSM_BTS_FORWARDINGS; i++) {
        if (forwarding_codes[i] == argument->code)
            condition = i;
    }
    if (condition < 0) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_ILLEGAL_OPERATION);
        return;
    }
    bool has_data = is_phase_2 ? services->forwardings[condition].is_registered :
        gsm_bts_services_find_forwarding(connection->bts, condition) != NULL;
    size_t length;
    if (has_data) {
        length = gsm_bts_services_put_forwarding_feature(services, condition, feature);
        length = gsm_ss_put_tlv(result, INTERROGATE_FORWARDING, feature, length);
    } else {
        length = gsm_ss_put_octet(result, INTERROGATE_STATUS,
            gsm_bts_services_get_forwarding_status(services, condition));
    }
    gsm_bts_ss_finish_operation(connection, GSM_SS_OP_INTERROGATE_SS, result, length);
}

static void gsm_bts_services_handle_forwarding(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const ServiceArgument *argument,
    bool is_phase_2
) {
    if (!(argument->groups & GSM_BTS_SERVICE_SPEECH)) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_TELESERVICE_NOT_PROVISIONED);
        return;
    }
    switch (operation) {
        case GSM_SS_OP_REGISTER_SS:
            gsm_bts_services_register_forwarding(connection, argument);
            break;
        case GSM_SS_OP_INTERROGATE_SS:
            gsm_bts_services_interrogate_forwarding(connection, argument, is_phase_2);
            break;
        default:
            gsm_bts_services_change_forwarding(connection, operation, argument);
            break;
    }
}

static size_t gsm_bts_services_put_groups(uint8_t *data, uint8_t groups) {
    size_t length = 0;

    if (groups & GSM_BTS_SERVICE_SPEECH)
        length += gsm_ss_put_octet(&data[length], FEATURE_TELESERVICE, TELESERVICE_ALL_SPEECH);
    if (groups & GSM_BTS_SERVICE_SMS)
        length += gsm_ss_put_octet(&data[length], FEATURE_TELESERVICE, TELESERVICE_ALL_SMS);
    return length;
}

static void gsm_bts_services_interrogate_barring(GSMBtsConnection *connection, const ServiceArgument *argument) {
    uint8_t groups[SERVICE_INFO_MAX], result[SERVICE_INFO_MAX];
    int program = -1;

    for (int i = 0; i < GSM_BTS_BARRINGS; i++) {
        if (barring_codes[i] == argument->code)
            program = i;
    }
    if (program < 0) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_ILLEGAL_OPERATION);
        return;
    }
    size_t length = gsm_bts_services_put_groups(groups, connection->bts->services.barrings[program]);
    if (length > 0) {
        length = gsm_ss_put_tlv(result, INTERROGATE_GROUPS, groups, length);
    } else {
        length = gsm_ss_put_octet(result, INTERROGATE_STATUS, SS_STATUS_PROVISIONED);
    }
    gsm_bts_ss_finish_operation(connection, GSM_SS_OP_INTERROGATE_SS, result, length);
}

static void gsm_bts_services_finish_barring(GSMBtsConnection *connection, const GSMBtsServiceRequest *request) {
    static const uint8_t groups[] = { GSM_BTS_SERVICE_SPEECH, GSM_BTS_SERVICE_SMS };
    bool is_active = request->operation == GSM_SS_OP_ACTIVATE_SS;
    uint8_t features[SERVICE_INFO_MAX], content[SERVICE_INFO_MAX], info[SERVICE_INFO_MAX];
    size_t features_length = 0;

    for (size_t i = 0; i < ARRAY_SIZE(groups); i++) {
        uint8_t feature[SERVICE_INFO_MAX];
        if (!(request->groups & groups[i]))
            continue;
        size_t length = gsm_bts_services_put_groups(feature, groups[i]);
        length += gsm_ss_put_octet(&feature[length], FEATURE_STATUS,
            SS_STATUS_PROVISIONED | (is_active ? SS_STATUS_ACTIVE : 0));
        features_length += gsm_ss_put_tlv(&features[features_length], GSM_SS_TAG_SEQUENCE, feature, length);
    }
    size_t length = gsm_ss_put_octet(content, GSM_SS_TAG_OCTET_STRING, request->code);
    length += gsm_ss_put_tlv(&content[length], GSM_SS_TAG_SEQUENCE, features, features_length);
    length = gsm_ss_put_tlv(info, INFO_BARRING, content, length);
    gsm_bts_ss_finish_operation(connection, request->operation, info, length);
}

/* 22.082 1.6.88 and 23.088 figure 6.3: a call forwarding that the barring would contradict keeps it from activation. */
static bool gsm_bts_services_is_barring_excluded(const GSMBts *bts, GSMBtsBarring barring) {
    for (GSMBtsForwardingCondition condition = 0; condition < GSM_BTS_FORWARDINGS; condition++) {
        const GSMCallNumber *number = gsm_bts_services_find_forwarding(bts, condition);
        if (!number)
            continue;
        switch (barring) {
            case GSM_BTS_BAR_OUTGOING:
            case GSM_BTS_BAR_INCOMING:
                return true;
            case GSM_BTS_BAR_OUTGOING_INTERNATIONAL:
            case GSM_BTS_BAR_OUTGOING_EXCEPT_HOME:
                if (gsm_bts_services_is_international(number))
                    return true;
                break;
            case GSM_BTS_BAR_INCOMING_ROAMING:
                if (condition == GSM_BTS_FORWARD_UNCONDITIONAL)
                    return true;
                break;
            case GSM_BTS_BARRINGS:
                break;
        }
    }
    return false;
}

/* 23.088 6.1.2.2: a new program takes the place of the active one of the same direction. */
static void gsm_bts_services_change_barring(GSMBtsConnection *connection, const GSMBtsServiceRequest *request) {
    GSMBts *bts = connection->bts;
    bool is_outgoing = gsm_bts_services_is_covered(request->code, GSM_SS_CODE_OUTGOING_BARRING);
    GSMSsCode direction = is_outgoing ? GSM_SS_CODE_OUTGOING_BARRING : GSM_SS_CODE_INCOMING_BARRING;
    bool is_activation = request->operation == GSM_SS_OP_ACTIVATE_SS;
    uint8_t replaced = is_activation ? direction : request->code;

    for (int i = 0; i < GSM_BTS_BARRINGS && is_activation; i++) {
        bool is_excluded = barring_codes[i] == request->code && (request->groups & GSM_BTS_SERVICE_SPEECH) &&
            gsm_bts_services_is_barring_excluded(bts, i);
        if (is_excluded) {
            gsm_bts_ss_refuse(connection, GSM_SS_ERROR_INCOMPATIBILITY);
            return;
        }
    }
    for (int i = 0; i < GSM_BTS_BARRINGS; i++) {
        if (gsm_bts_services_is_covered(barring_codes[i], replaced))
            bts->services.barrings[i] &= ~request->groups;
        if (is_activation && barring_codes[i] == request->code)
            bts->services.barrings[i] |= request->groups;
    }
    gsm_bts_services_finish_barring(connection, request);
}

static void gsm_bts_services_ask_password(GSMBtsConnection *connection, PasswordGuidance guidance) {
    uint8_t argument[GSM_SS_FAILURE_COMPONENT_BYTES];

    connection->ss.request.guidance = guidance;
    gsm_bts_ss_start_operation(connection, GSM_SS_OP_GET_PASSWORD, argument,
        gsm_ss_put_octet(argument, GSM_SS_TAG_ENUMERATED, guidance));
}

/* 24.010 4: the password goes before the request itself; too many wrong ones block it for good. */
static void gsm_bts_services_start_protected(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    uint8_t code,
    uint8_t groups
) {
    if (connection->bts->services.wrong_passwords > WRONG_PASSWORDS_MAX) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_PASSWORD_ATTEMPTS_VIOLATION);
        return;
    }
    connection->ss.request = (GSMBtsServiceRequest) { .operation = operation, .code = code, .groups = groups };
    gsm_bts_services_ask_password(connection, PASSWORD_ENTER);
}

/* 24.088 1.3 to 1.6: only a single program can be activated or interrogated. */
static void gsm_bts_services_handle_barring(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const ServiceArgument *argument
) {
    bool is_group = argument->code == GSM_SS_CODE_ALL_BARRING || argument->code == GSM_SS_CODE_OUTGOING_BARRING ||
        argument->code == GSM_SS_CODE_INCOMING_BARRING;

    if (operation == GSM_SS_OP_INTERROGATE_SS) {
        gsm_bts_services_interrogate_barring(connection, argument);
    } else if (operation == GSM_SS_OP_DEACTIVATE_SS || (operation == GSM_SS_OP_ACTIVATE_SS && !is_group)) {
        gsm_bts_services_start_protected(connection, operation, argument->code, argument->groups);
    } else {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_ILLEGAL_OPERATION);
    }
}

/* 24.081 and 23.011 2.1.3.2: a service that is not provisioned has no bit in SS-Status. */
static void gsm_bts_services_handle_identification(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    GSMSsCode code
) {
    uint8_t content[SERVICE_INFO_MAX], result[SERVICE_INFO_MAX];
    bool is_provisioned = code == GSM_SS_CODE_CLIP || code == GSM_SS_CODE_CLIR || code == GSM_SS_CODE_COLP;
    uint8_t status = is_provisioned ? SS_STATUS_PROVISIONED | SS_STATUS_ACTIVE : 0;
    size_t length;

    if (operation != GSM_SS_OP_INTERROGATE_SS) {
        gsm_bts_ss_refuse(connection, is_provisioned ? GSM_SS_ERROR_ILLEGAL_OPERATION : GSM_SS_ERROR_STATUS);
        return;
    }
    if (code == GSM_SS_CODE_CLIR) {
        length = gsm_ss_put_octet(content, GSM_SS_TAG_OCTET_STRING, status);
        length += gsm_ss_put_octet(&content[length], GSM_SS_TAG_ENUMERATED, CLIR_TEMPORARY_DEFAULT_ALLOWED);
        length = gsm_ss_put_tlv(result, INTERROGATE_GENERIC, content, length);
    } else {
        length = gsm_ss_put_octet(result, INTERROGATE_STATUS, status);
    }
    gsm_bts_ss_finish_operation(connection, operation, result, length);
}

bool gsm_bts_services_handle_request(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const uint8_t *parameters,
    size_t length,
    bool is_phase_2
) {
    ServiceArgument argument;

    if (!gsm_bts_services_decode_argument(parameters, length, &argument))
        return false;
    if (argument.is_bearer_service) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_BEARER_SERVICE_NOT_PROVISIONED);
    } else if (!argument.groups) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_TELESERVICE_NOT_PROVISIONED);
    } else if (gsm_bts_services_is_forwarding_code(argument.code)) {
        gsm_bts_services_handle_forwarding(connection, operation, &argument, is_phase_2);
    } else if (gsm_bts_services_is_barring_code(argument.code)) {
        gsm_bts_services_handle_barring(connection, operation, &argument);
    } else {
        gsm_bts_services_handle_identification(connection, operation, argument.code);
    }
    return true;
}

/* 24.010 4.2: the password belongs to call barring, whose code or that of all services the mobile sends. */
bool gsm_bts_services_handle_password_request(GSMBtsConnection *connection, const uint8_t *parameters, size_t length) {
    size_t offset = 0;
    uint8_t code;

    if (!gsm_ss_read_integer(parameters, length, &offset, GSM_SS_TAG_OCTET_STRING, &code))
        return false;
    if (code == GSM_SS_CODE_ALL || code == GSM_SS_CODE_ALL_BARRING) {
        gsm_bts_services_start_protected(connection, GSM_SS_OP_REGISTER_PASSWORD, code, 0);
    } else {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_UNEXPECTED_DATA_VALUE);
    }
    return true;
}

static void gsm_bts_services_refuse_password(GSMBtsConnection *connection, PasswordFailure failure) {
    uint8_t component[GSM_SS_FAILURE_COMPONENT_BYTES];

    gsm_bts_ss_release(connection, component,
        gsm_ss_put_password_failure(component, connection->ss.mobile_invoke_id, failure));
}

static void gsm_bts_services_check_password(GSMBtsConnection *connection, const char *password) {
    GSMBtsServices *services = &connection->bts->services;
    const GSMBtsServiceRequest *request = &connection->ss.request;

    if (strcmp(password, services->password) != 0) {
        services->wrong_passwords++;
        gsm_bts_ss_refuse(connection, services->wrong_passwords > WRONG_PASSWORDS_MAX ?
            GSM_SS_ERROR_PASSWORD_ATTEMPTS_VIOLATION : GSM_SS_ERROR_NEGATIVE_PASSWORD_CHECK);
        return;
    }
    services->wrong_passwords = 0;
    if (request->operation == GSM_SS_OP_REGISTER_PASSWORD) {
        gsm_bts_services_ask_password(connection, PASSWORD_ENTER_NEW);
    } else {
        gsm_bts_services_change_barring(connection, request);
    }
}

/* 24.010 4.1 and 4.2: the answer of the mobile to GetPassword. */
void gsm_bts_services_handle_password(GSMBtsConnection *connection, const uint8_t *digits, size_t length) {
    GSMBtsServiceRequest *request = &connection->ss.request;
    char password[GSM_BTS_PASSWORD_DIGITS + 1] = { 0 };
    uint8_t result[GSM_SS_FAILURE_COMPONENT_BYTES];

    if (length == GSM_BTS_PASSWORD_DIGITS)
        memcpy(password, digits, length);
    bool is_valid = strspn(password, "0123456789") == GSM_BTS_PASSWORD_DIGITS;
    switch (request->guidance) {
        case PASSWORD_ENTER:
            gsm_bts_services_check_password(connection, password);
            break;
        case PASSWORD_ENTER_NEW:
            if (is_valid) {
                pstrcpy(request->new_password, sizeof(request->new_password), password);
                gsm_bts_services_ask_password(connection, PASSWORD_ENTER_NEW_AGAIN);
            } else {
                gsm_bts_services_refuse_password(connection, PASSWORD_INVALID_FORMAT);
            }
            break;
        case PASSWORD_ENTER_NEW_AGAIN:
            if (strcmp(password, request->new_password) != 0) {
                gsm_bts_services_refuse_password(connection, PASSWORD_MISMATCH);
                break;
            }
            pstrcpy(connection->bts->services.password, sizeof(connection->bts->services.password), password);
            gsm_bts_ss_finish_operation(connection, GSM_SS_OP_REGISTER_PASSWORD, result,
                gsm_ss_put_tlv(result, GSM_SS_TAG_NUMERIC_STRING, digits, length));
            break;
    }
}

void gsm_bts_services_init(GSMBts *bts) {
    pstrcpy(bts->services.password, sizeof(bts->services.password), PASSWORD_DEFAULT);
    bts->services.forwardings[GSM_BTS_FORWARD_NO_REPLY].no_reply_seconds = NO_REPLY_SECONDS_DEFAULT;
}
