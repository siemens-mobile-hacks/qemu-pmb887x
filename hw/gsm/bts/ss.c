/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/bts/bts.h"
#include "hw/modem/charset.h"

#define SS_NETWORK_TRANSACTION 0
/* 23.038 clause 5: the GSM 7 bit default alphabet, language unspecified. */
#define USSD_DCS_GSM7 0x0F
#define USSD_SEPTETS_MAX (GSM_USSD_STRING_MAX * 8 / 7)
/* 29.002 17.6.4 gives the operations of the network 1 to 10 minutes. */
#define SS_ANSWER_TIMEOUT_NS (60 * NANOSECONDS_PER_SECOND)

typedef struct SsInvoke SsInvoke;

/* SsInvoke: an Invoke component (24.080 Table 3.3); @parameters follow the operation code. */
struct SsInvoke {
    uint8_t id;
    uint8_t operation;
    const uint8_t *parameters;
    size_t parameters_length;
};

static GSMUssdString gsm_bts_ss_encode_text(const char *text) {
    GSMUssdString string = { .dcs = USSD_DCS_GSM7 };
    uint8_t septets[USSD_SEPTETS_MAX + 1];
    glong char_count;
    g_autofree gunichar *chars = g_utf8_to_ucs4_fast(text, -1, &char_count);
    int count = charset_unicode_to_gsm7(chars, char_count, septets, USSD_SEPTETS_MAX - 1);

    assert(count >= 0);
    string.length = charset_pack_gsm7(septets, charset_pad_ussd(septets, count), 0, string.data);
    return string;
}

/* Returns the text in UTF-8, or NULL when it is not in the GSM default alphabet. */
static char *gsm_bts_ss_decode_text(const GSMUssdString *string) {
    uint8_t septets[USSD_SEPTETS_MAX];
    gunichar chars[USSD_SEPTETS_MAX];

    if (charset_get_cbs_coding(string->dcs) != CHARSET_CODING_GSM7)
        return NULL;

    size_t count = charset_unpack_ussd(string->data, string->length, septets);
    size_t char_count = charset_gsm7_to_unicode(septets, count, chars, ARRAY_SIZE(chars));
    return g_ucs4_to_utf8(chars, char_count, NULL, NULL, NULL);
}

/*
 * 24.080 2.3 to 2.5: the Facility is an LV in FACILITY, mandatory in REGISTER and optional in RELEASE COMPLETE. The
 * side that allocated the transaction sends flag 0 (24.007 11.2.3.1.3).
 */
static void gsm_bts_ss_send(
    GSMBtsConnection *connection,
    uint8_t transaction_octet,
    GSMSsMessage type,
    const uint8_t *component,
    size_t component_length
) {
    uint8_t message[GSM_LAPDM_MESSAGE_MAX] = { transaction_octet | GSM48_PD_SS, type };
    size_t length = GSM48_L3_HEADER_BYTES;

    if (type == GSM_SS_FACILITY) {
        message[length++] = component_length;
        memcpy(&message[length], component, component_length);
        length += component_length;
    } else if (component_length > 0) {
        length += gsm_ss_put_ie(&message[length], GSM_SS_IEI_FACILITY, component, component_length);
    }
    gsm_bts_rr_send(connection, message, length);
}

static uint8_t gsm_bts_ss_get_transaction_octet(const GSMBtsSs *ss) {
    return (ss->is_mobile_originated ? GSM48_TI_FLAG : 0) | (ss->transaction << GSM48_TI_SHIFT);
}

void gsm_bts_ss_reset(GSMBtsConnection *connection) {
    connection->ss.is_active = false;
    connection->ss.service = GSM_BTS_USSD_NONE;
    connection->ss.request = (GSMBtsServiceRequest) { 0 };
    timer_del(connection->ss.timer);
}

static void gsm_bts_ss_start(GSMBtsConnection *connection, bool is_mobile_originated, uint8_t transaction) {
    GSMBtsSs *ss = &connection->ss;

    ss->is_active = true;
    ss->is_mobile_originated = is_mobile_originated;
    ss->transaction = transaction;
}

void gsm_bts_ss_release(GSMBtsConnection *connection, const uint8_t *component, size_t component_length) {
    gsm_bts_ss_send(connection, gsm_bts_ss_get_transaction_octet(&connection->ss), GSM_SS_RELEASE_COMPLETE, component,
        component_length);
    gsm_bts_ss_reset(connection);
    gsm_bts_mm_run_services(connection);
}

/* An operation of the cell, in REGISTER when it starts the transaction. */
void gsm_bts_ss_start_operation(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const uint8_t *argument,
    size_t length
) {
    GSMBtsSs *ss = &connection->ss;
    GSMSsMessage type = ss->is_active ? GSM_SS_FACILITY : GSM_SS_REGISTER;
    uint8_t component[GSM_LAPDM_MESSAGE_MAX];

    if (!ss->is_active)
        gsm_bts_ss_start(connection, false, SS_NETWORK_TRANSACTION);
    size_t component_length = gsm_ss_put_invoke(component, ++ss->network_invoke_id, operation, argument, length);
    gsm_bts_ss_send(connection, gsm_bts_ss_get_transaction_octet(ss), type, component, component_length);
    timer_mod(ss->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + SS_ANSWER_TIMEOUT_NS);
}

/* The result of the operation that started the transaction of the mobile. */
void gsm_bts_ss_finish_operation(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const uint8_t *result,
    size_t length
) {
    uint8_t component[GSM_LAPDM_MESSAGE_MAX];

    gsm_bts_ss_release(connection, component,
        gsm_ss_put_return_result(component, connection->ss.mobile_invoke_id, operation, result, length));
}

/* 24.090 5.1.1 and 5.2.1: a request or notification. */
void gsm_bts_ss_invoke(GSMBtsConnection *connection, GSMSsOperation operation, const char *text) {
    GSMUssdString string = gsm_bts_ss_encode_text(text);
    uint8_t argument[GSM_SS_PARAMETER_MAX];

    gsm_bts_ss_start_operation(connection, operation, argument, gsm_ss_put_ussd(argument, &string));
}

/* 24.090 5.1.1 and 6.1: RELEASE COMPLETE, with the result @text for a transaction of the mobile, which may be NULL. */
void gsm_bts_ss_finish(GSMBtsConnection *connection, const char *text) {
    uint8_t result[GSM_SS_PARAMETER_MAX];

    if (!text) {
        gsm_bts_ss_release(connection, NULL, 0);
        return;
    }
    GSMUssdString string = gsm_bts_ss_encode_text(text);
    gsm_bts_ss_finish_operation(connection, GSM_SS_OP_PROCESS_USS_REQUEST, result, gsm_ss_put_ussd(result, &string));
}

void gsm_bts_ss_refuse(GSMBtsConnection *connection, GSMSsError error) {
    uint8_t component[GSM_SS_FAILURE_COMPONENT_BYTES];

    gsm_bts_ss_release(connection, component,
        gsm_ss_put_return_error(component, connection->ss.mobile_invoke_id, error));
}

static void gsm_bts_ss_reject(GSMBtsConnection *connection, GSMSsInvokeProblem problem) {
    uint8_t component[GSM_SS_FAILURE_COMPONENT_BYTES];

    gsm_bts_ss_release(connection, component,
        gsm_ss_put_reject(component, connection->ss.mobile_invoke_id, problem));
}

static bool gsm_bts_ss_decode_invoke(const uint8_t *facility, size_t length, SsInvoke *invoke) {
    const uint8_t *content;
    size_t content_length;
    size_t offset = 0;
    uint8_t tag, linked_id;

    if (!gsm_ss_read_tlv(facility, length, &offset, &tag, &content, &content_length) || tag != GSM_SS_TAG_INVOKE)
        return false;
    offset = 0;
    if (!gsm_ss_read_integer(content, content_length, &offset, GSM_SS_TAG_INTEGER, &invoke->id))
        return false;
    bool has_linked_id = offset < content_length && content[offset] == GSM_SS_TAG_LINKED_ID;
    if (has_linked_id && !gsm_ss_read_integer(content, content_length, &offset, GSM_SS_TAG_LINKED_ID, &linked_id))
        return false;
    if (!gsm_ss_read_integer(content, content_length, &offset, GSM_SS_TAG_INTEGER, &invoke->operation))
        return false;
    invoke->parameters = &content[offset];
    invoke->parameters_length = content_length - offset;
    return true;
}

static void gsm_bts_ss_handle_ussd_request(GSMBtsConnection *connection, const SsInvoke *invoke) {
    GSMUssdString string;

    if (!gsm_ss_read_ussd(invoke->parameters, invoke->parameters_length, &string)) {
        gsm_bts_ss_reject(connection, GSM_SS_PROBLEM_MISTYPED_PARAMETER);
        return;
    }
    g_autofree char *text = gsm_bts_ss_decode_text(&string);
    if (!text) {
        gsm_bts_ss_refuse(connection, GSM_SS_ERROR_UNKNOWN_ALPHABET);
        return;
    }
    gsm_bts_ussd_handle_request(connection, text);
}

/* 24.090 6.1: the mobile has one call independent transaction at a time; a second one gets USSD-Busy. */
static void gsm_bts_ss_handle_register(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    uint8_t transaction = (message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK;
    const uint8_t *ies = &message[GSM48_L3_HEADER_BYTES];
    size_t ies_length = length - GSM48_L3_HEADER_BYTES;
    GSMBtsSs *ss = &connection->ss;
    const uint8_t *facility, *version;
    size_t facility_length, version_length;
    SsInvoke invoke;
    bool is_phase_2 = gsm_ss_find_ie(ies, ies_length, GSM_SS_IEI_VERSION, &version, &version_length);
    bool is_decoded = gsm_ss_find_ie(ies, ies_length, GSM_SS_IEI_FACILITY, &facility, &facility_length) &&
        gsm_bts_ss_decode_invoke(facility, facility_length, &invoke);

    if (ss->is_active) {
        uint8_t component[GSM_SS_FAILURE_COMPONENT_BYTES];
        size_t component_length = is_decoded ?
            gsm_ss_put_return_error(component, invoke.id, GSM_SS_ERROR_USSD_BUSY) : 0;
        gsm_bts_ss_send(connection, GSM48_TI_FLAG | (transaction << GSM48_TI_SHIFT), GSM_SS_RELEASE_COMPLETE,
            component, component_length);
        return;
    }
    gsm_bts_ss_start(connection, true, transaction);
    if (!is_decoded) {
        gsm_bts_ss_finish(connection, NULL);
        return;
    }
    ss->mobile_invoke_id = invoke.id;
    switch (invoke.operation) {
        case GSM_SS_OP_PROCESS_USS_REQUEST:
            gsm_bts_ss_handle_ussd_request(connection, &invoke);
            break;
        case GSM_SS_OP_REGISTER_SS:
        case GSM_SS_OP_ERASE_SS:
        case GSM_SS_OP_ACTIVATE_SS:
        case GSM_SS_OP_DEACTIVATE_SS:
        case GSM_SS_OP_INTERROGATE_SS:
            if (!gsm_bts_services_handle_request(connection, invoke.operation, invoke.parameters,
                invoke.parameters_length, is_phase_2)) {
                gsm_bts_ss_reject(connection, GSM_SS_PROBLEM_MISTYPED_PARAMETER);
            }
            break;
        case GSM_SS_OP_REGISTER_PASSWORD:
            if (!gsm_bts_services_handle_password_request(connection, invoke.parameters, invoke.parameters_length))
                gsm_bts_ss_reject(connection, GSM_SS_PROBLEM_MISTYPED_PARAMETER);
            break;
        default:
            gsm_bts_ss_reject(connection, GSM_SS_PROBLEM_UNRECOGNIZED_OPERATION);
            break;
    }
}

/* The answer to GetPassword is a NumericString, that to a USSD operation a USSD-String or nothing (24.090 5.2.1). */
static void gsm_bts_ss_handle_return_result(GSMBtsConnection *connection, const uint8_t *content, size_t length) {
    const uint8_t *sequence, *password = NULL;
    size_t sequence_length, password_length;
    size_t offset = 0, sequence_offset = 0;
    uint8_t invoke_id, tag, operation;
    GSMUssdString string;

    if (!gsm_ss_read_integer(content, length, &offset, GSM_SS_TAG_INTEGER, &invoke_id) ||
        invoke_id != connection->ss.network_invoke_id)
        return;
    bool has_result = gsm_ss_read_tlv(content, length, &offset, &tag, &sequence, &sequence_length) &&
        tag == GSM_SS_TAG_SEQUENCE &&
        gsm_ss_read_integer(sequence, sequence_length, &sequence_offset, GSM_SS_TAG_INTEGER, &operation);
    if (connection->ss.request.operation) {
        bool has_password = has_result && operation == GSM_SS_OP_GET_PASSWORD &&
            gsm_ss_read_tlv(sequence, sequence_length, &sequence_offset, &tag, &password, &password_length);
        gsm_bts_services_handle_password(connection, password, has_password ? password_length : 0);
        return;
    }
    bool has_string = has_result &&
        gsm_ss_read_ussd(&sequence[sequence_offset], sequence_length - sequence_offset, &string);
    g_autofree char *text = has_string ? gsm_bts_ss_decode_text(&string) : NULL;
    gsm_bts_ussd_handle_reply(connection, text ? text : "");
}

/* 24.090 5.1.1: a mobile that cannot process the operation returns an error or a reject, which ends the dialogue. */
static void gsm_bts_ss_handle_facility(GSMBtsConnection *connection, const uint8_t *facility, size_t length) {
    const uint8_t *content;
    size_t content_length;
    size_t offset = 0;
    uint8_t tag;

    if (!gsm_ss_read_tlv(facility, length, &offset, &tag, &content, &content_length))
        return;
    switch (tag) {
        case GSM_SS_TAG_RETURN_RESULT:
            gsm_bts_ss_handle_return_result(connection, content, content_length);
            break;
        case GSM_SS_TAG_RETURN_ERROR:
        case GSM_SS_TAG_REJECT:
            gsm_bts_ss_finish(connection, NULL);
            break;
    }
}

void gsm_bts_ss_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    GSMBtsSs *ss = &connection->ss;
    bool is_mobile_allocated = !(message[0] & GSM48_TI_FLAG);
    bool is_current = ss->is_active && is_mobile_allocated == ss->is_mobile_originated &&
        ((message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK) == ss->transaction;
    const uint8_t *facility = &message[GSM48_L3_HEADER_BYTES];

    switch (message[GSM48_MESSAGE_TYPE_OFFSET] & GSM48_MT_MASK) {
        case GSM_SS_REGISTER:
            if (is_mobile_allocated)
                gsm_bts_ss_handle_register(connection, message, length);
            break;
        case GSM_SS_FACILITY:
            if (is_current && length > GSM48_L3_HEADER_BYTES && GSM48_L3_HEADER_BYTES + 1 + facility[0] <= length)
                gsm_bts_ss_handle_facility(connection, &facility[1], facility[0]);
            break;
        case GSM_SS_RELEASE_COMPLETE:
            if (is_current)
                gsm_bts_ss_reset(connection);
            break;
    }
    gsm_bts_mm_run_services(connection);
}

static void gsm_bts_ss_handle_timer(void *opaque) {
    gsm_bts_ss_finish(opaque, NULL);
}

void gsm_bts_ss_init(GSMBtsConnection *connection) {
    connection->ss.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_ss_handle_timer, connection);
}

void gsm_bts_ss_cleanup(GSMBtsConnection *connection) {
    timer_free(connection->ss.timer);
}
