/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/* 24.007 11.2.3.1.3: the transaction identifier in the high nibble; the side that allocated it sends flag 0. */
#define SS_TI_FLAG 0x80
#define SS_TI_SHIFT 4
#define SS_TI_MASK 0x07
#define SS_MO_TRANSACTION 0
#define SS_MO_INVOKE_ID 1
/* 24.080 3.7.2: SS version indicator value 0, phase 2 protocol. */
#define SS_VERSION_PHASE_2 0
/* X.690 8.1.3: a length above 127 takes one more octet after 0x81. */
#define BER_LENGTH_LONG_1 0x81
#define BER_SHORT_LENGTH_MAX 127
#define BER_ID_BYTES 1
#define BER_LENGTH_MAX_BYTES 2
#define BER_INTEGER_BYTES 3
#define USSD_DCS_BYTES 1

typedef enum SsMessage SsMessage;
typedef enum SsIei SsIei;
typedef enum SsTag SsTag;
typedef enum SsOperation SsOperation;
typedef enum SsError SsError;
typedef enum SsInvokeProblem SsInvokeProblem;

/* 24.080 Table 3.1. */
enum SsMessage {
    SS_RELEASE_COMPLETE = 0x2A,
    SS_FACILITY = 0x3A,
    SS_REGISTER = 0x3B,
};

/* 24.080 Tables 2.3 to 2.5. */
enum SsIei {
    SS_IEI_FACILITY = 0x1C,
    SS_IEI_SS_VERSION = 0x7F,
};

/* 24.080 Tables 3.7 to 3.13 and X.690 8.7: component, ID, code, sequence and problem tags, and OCTET STRING. */
enum SsTag {
    SS_TAG_INTEGER = 0x02,
    SS_TAG_OCTET_STRING = 0x04,
    SS_TAG_SEQUENCE = 0x30,
    SS_TAG_LINKED_ID = 0x80,
    SS_TAG_INVOKE_PROBLEM = 0x81,
    SS_TAG_INVOKE = 0xA1,
    SS_TAG_RETURN_RESULT = 0xA2,
    SS_TAG_RETURN_ERROR = 0xA3,
    SS_TAG_REJECT = 0xA4,
};

/* 29.002 17.6.4: the USSD operation codes. */
enum SsOperation {
    SS_OP_PROCESS_USS_REQUEST = 59,
    SS_OP_USS_REQUEST = 60,
    SS_OP_USS_NOTIFY = 61,
};

/* 29.002 17.6.6: the error the mobile returns to a parallel USSD operation (24.090 5.1.1). */
enum SsError {
    SS_ERROR_USSD_BUSY = 72,
};

/* 24.080 Table 3.15. */
enum SsInvokeProblem {
    SS_PROBLEM_UNRECOGNIZED_OPERATION = 1,
    SS_PROBLEM_MISTYPED_PARAMETER = 2,
};

static size_t gsm_ms_ss_put_length(uint8_t *data, size_t length) {
    if (length <= BER_SHORT_LENGTH_MAX) {
        data[0] = length;
        return 1;
    }
    data[0] = BER_LENGTH_LONG_1;
    data[1] = length;
    return 2;
}

/* Writes @tag and the length of @value_length octets, then copies @value when it is not NULL. */
static size_t gsm_ms_ss_put_tlv(uint8_t *data, uint8_t tag, const uint8_t *value, size_t value_length) {
    size_t length = 0;

    data[length++] = tag;
    length += gsm_ms_ss_put_length(&data[length], value_length);
    if (value)
        memcpy(&data[length], value, value_length);
    return length + value_length;
}

static size_t gsm_ms_ss_put_integer(uint8_t *data, uint8_t tag, uint8_t value) {
    return gsm_ms_ss_put_tlv(data, tag, &value, 1);
}

/* 29.002 17.7.4: USSD-Arg and USSD-Res, both a SEQUENCE of the data coding scheme and the string. */
static size_t gsm_ms_ss_put_ussd(uint8_t *data, uint8_t dcs, const uint8_t *string, size_t length) {
    uint8_t content[BER_ID_BYTES + BER_LENGTH_MAX_BYTES + USSD_DCS_BYTES + BER_ID_BYTES + BER_LENGTH_MAX_BYTES +
        GSM_MS_USSD_STRING_MAX];
    size_t content_length = 0;

    content_length += gsm_ms_ss_put_tlv(&content[content_length], SS_TAG_OCTET_STRING, &dcs, USSD_DCS_BYTES);
    content_length += gsm_ms_ss_put_tlv(&content[content_length], SS_TAG_OCTET_STRING, string, length);
    return gsm_ms_ss_put_tlv(data, SS_TAG_SEQUENCE, content, content_length);
}

/* 24.007 11.2.3.1.3: the message header of the current transaction, as the mobile sends it. */
static size_t gsm_ms_ss_put_header(GSMMs *ms, uint8_t *message, SsMessage type) {
    GSMMsSs *ss = &ms->ss;

    message[0] = (ss->is_mobile_originated ? 0 : SS_TI_FLAG) | (ss->transaction << SS_TI_SHIFT) | GSM48_PD_SS;
    message[1] = type;
    return GSM48_L3_HEADER_BYTES;
}

/* 24.080 2.3 and 2.5: FACILITY carries @component as an LV, RELEASE COMPLETE as an optional Facility TLV. */
static void gsm_ms_ss_send(GSMMs *ms, SsMessage type, const uint8_t *component, size_t component_length) {
    uint8_t message[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t length = gsm_ms_ss_put_header(ms, message, type);

    if (type == SS_FACILITY) {
        message[length++] = component_length;
        memcpy(&message[length], component, component_length);
        length += component_length;
    } else if (component_length) {
        length += gsm_ms_ss_put_tlv(&message[length], SS_IEI_FACILITY, component, component_length);
    }
    DEBUG_LOG(&ms->dbg, "SS: message %02x sent, TI %02x\n", type, message[0] >> SS_TI_SHIFT);
    gsm_ms_rr_send(ms, message, length);
}

/* 24.080 3.6.1 Table 3.4: a Return Result, with the operation and its USSD-Res when @string is not NULL. */
static size_t gsm_ms_ss_put_return_result(
    uint8_t *component,
    uint8_t invoke_id,
    uint8_t dcs,
    const uint8_t *string,
    size_t length
) {
    uint8_t content[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t content_length = gsm_ms_ss_put_integer(content, SS_TAG_INTEGER, invoke_id);

    if (string) {
        uint8_t result[GSM_MS_LAPDM_MESSAGE_MAX];
        size_t result_length = gsm_ms_ss_put_integer(result, SS_TAG_INTEGER, SS_OP_USS_REQUEST);
        result_length += gsm_ms_ss_put_ussd(&result[result_length], dcs, string, length);
        content_length += gsm_ms_ss_put_tlv(&content[content_length], SS_TAG_SEQUENCE, result, result_length);
    }
    return gsm_ms_ss_put_tlv(component, SS_TAG_RETURN_RESULT, content, content_length);
}

/* 24.080 3.6.1 Table 3.3: the Invoke of a ProcessUnstructuredSS-Request with its USSD-Arg. */
static size_t gsm_ms_ss_put_invoke(
    uint8_t *component,
    uint8_t invoke_id,
    uint8_t dcs,
    const uint8_t *string,
    size_t length
) {
    uint8_t content[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t content_length = gsm_ms_ss_put_integer(content, SS_TAG_INTEGER, invoke_id);

    content_length += gsm_ms_ss_put_integer(&content[content_length], SS_TAG_INTEGER, SS_OP_PROCESS_USS_REQUEST);
    content_length += gsm_ms_ss_put_ussd(&content[content_length], dcs, string, length);
    return gsm_ms_ss_put_tlv(component, SS_TAG_INVOKE, content, content_length);
}

static void gsm_ms_ss_end(GSMMs *ms) {
    ms->ss.state = GSM_MS_SS_IDLE;
    if (ms->ss.is_mobile_originated)
        gsm_ms_mm_release_connection(ms, GSM_MS_CM_SS);
}

/*
 * 24.090 6.1: the mobile starts a dialogue with REGISTER and a ProcessUnstructuredSS-Request on the MM connection,
 * and answers an unstructuredSS-Request of the network with a Return Result in FACILITY.
 */
bool gsm_ms_ussd_send(GSMMs *ms, uint8_t dcs, const uint8_t *string, size_t length) {
    GSMMsSs *ss = &ms->ss;
    uint8_t component[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t component_length;

    if (!ms->is_started || length == 0 || length > GSM_MS_USSD_STRING_MAX)
        return false;
    switch (ss->state) {
        case GSM_MS_SS_IDLE: {
            component_length = gsm_ms_ss_put_invoke(component, SS_MO_INVOKE_ID, dcs, string, length);
            ss->is_mobile_originated = true;
            ss->transaction = SS_MO_TRANSACTION;
            ss->message_length = gsm_ms_ss_put_header(ms, ss->message, SS_REGISTER);
            ss->message_length += gsm_ms_ss_put_tlv(&ss->message[ss->message_length], SS_IEI_FACILITY, component,
                component_length);
            uint8_t version = SS_VERSION_PHASE_2;
            ss->message_length += gsm_ms_ss_put_tlv(&ss->message[ss->message_length], SS_IEI_SS_VERSION, &version, 1);
            ss->state = GSM_MS_SS_WAIT_CONNECTION;
            gsm_ms_mm_request_connection(ms, GSM_MS_CM_SS);
            return true;
        }
        case GSM_MS_SS_WAIT_USER:
            component_length = gsm_ms_ss_put_return_result(component, ss->invoke_id, dcs, string, length);
            ss->state = GSM_MS_SS_WAIT_NETWORK;
            gsm_ms_ss_send(ms, SS_FACILITY, component, component_length);
            return true;
        default:
            return false;
    }
}

/* 24.090 5.1.1 and 6.1: the mobile may clear the transaction at any time with RELEASE COMPLETE. */
void gsm_ms_ussd_cancel(GSMMs *ms) {
    switch (ms->ss.state) {
        case GSM_MS_SS_IDLE:
            return;
        case GSM_MS_SS_WAIT_CONNECTION:
            break;
        default:
            gsm_ms_ss_send(ms, SS_RELEASE_COMPLETE, NULL, 0);
            break;
    }
    gsm_ms_ss_end(ms);
}

/* An MM connection accepted after the user cancelled the dialogue is not needed any more. */
void gsm_ms_ss_handle_connection(GSMMs *ms, bool is_accepted) {
    GSMMsSs *ss = &ms->ss;

    if (ss->state != GSM_MS_SS_WAIT_CONNECTION) {
        if (is_accepted)
            gsm_ms_mm_release_connection(ms, GSM_MS_CM_SS);
        return;
    }
    if (!is_accepted) {
        ss->state = GSM_MS_SS_IDLE;
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_FAILED, 0, NULL, 0);
        return;
    }
    ss->state = GSM_MS_SS_WAIT_NETWORK;
    DEBUG_LOG(&ms->dbg, "SS: register sent\n");
    gsm_ms_rr_send(ms, ss->message, ss->message_length);
}

/* X.690 8.1: the identifier and length of the element at @offset; false when it does not fit in @length. */
static bool gsm_ms_ss_read_tlv(
    const uint8_t *data,
    size_t length,
    size_t *offset,
    uint8_t *tag,
    const uint8_t **value,
    size_t *value_length
) {
    size_t position = *offset;

    if (position + BER_ID_BYTES + 1 > length)
        return false;
    *tag = data[position++];
    size_t element_length = data[position++];
    if (element_length == BER_LENGTH_LONG_1) {
        if (position >= length)
            return false;
        element_length = data[position++];
    } else if (element_length > BER_SHORT_LENGTH_MAX) {
        return false;
    }
    if (position + element_length > length)
        return false;
    *value = &data[position];
    *value_length = element_length;
    *offset = position + element_length;
    return true;
}

static bool gsm_ms_ss_read_integer(
    const uint8_t *data,
    size_t length,
    size_t *offset,
    uint8_t expected_tag,
    uint8_t *value
) {
    const uint8_t *element;
    size_t element_length;
    uint8_t tag;

    if (!gsm_ms_ss_read_tlv(data, length, offset, &tag, &element, &element_length))
        return false;
    if (tag != expected_tag || element_length != 1)
        return false;
    *value = element[0];
    return true;
}

/* 29.002 17.7.4: the data coding scheme and string of a USSD-Arg or USSD-Res; extensions after them are skipped. */
static bool gsm_ms_ss_read_ussd(
    const uint8_t *data,
    size_t length,
    uint8_t *dcs,
    const uint8_t **string,
    size_t *string_length
) {
    const uint8_t *sequence, *element;
    size_t sequence_length, element_length;
    size_t offset = 0;
    uint8_t tag;

    if (!gsm_ms_ss_read_tlv(data, length, &offset, &tag, &sequence, &sequence_length) || tag != SS_TAG_SEQUENCE)
        return false;
    offset = 0;
    if (!gsm_ms_ss_read_tlv(sequence, sequence_length, &offset, &tag, &element, &element_length))
        return false;
    if (tag != SS_TAG_OCTET_STRING || element_length != USSD_DCS_BYTES)
        return false;
    *dcs = element[0];
    if (!gsm_ms_ss_read_tlv(sequence, sequence_length, &offset, &tag, string, string_length))
        return false;
    return tag == SS_TAG_OCTET_STRING && *string_length >= 1 && *string_length <= GSM_MS_USSD_STRING_MAX;
}

static void gsm_ms_ss_send_reject(GSMMs *ms, uint8_t invoke_id, SsInvokeProblem problem) {
    uint8_t content[2 * BER_INTEGER_BYTES];
    size_t content_length = gsm_ms_ss_put_integer(content, SS_TAG_INTEGER, invoke_id);
    uint8_t component[BER_ID_BYTES + 1 + sizeof(content)];

    content_length += gsm_ms_ss_put_integer(&content[content_length], SS_TAG_INVOKE_PROBLEM, problem);
    gsm_ms_ss_send(ms, SS_FACILITY, component, gsm_ms_ss_put_tlv(component, SS_TAG_REJECT, content, content_length));
}

/*
 * 24.090 5.1.1 and 5.2.1: an unstructuredSS-Request waits for the answer of the user; an unstructuredSS-Notify is
 * acknowledged with an empty Return Result and leaves the dialogue open. Another operation is rejected.
 */
static void gsm_ms_ss_handle_invoke(GSMMs *ms, const uint8_t *content, size_t length) {
    GSMMsSs *ss = &ms->ss;
    size_t offset = 0;
    uint8_t invoke_id, linked_id, operation;

    if (!gsm_ms_ss_read_integer(content, length, &offset, SS_TAG_INTEGER, &invoke_id))
        return;
    bool has_linked_id = offset < length && content[offset] == SS_TAG_LINKED_ID;
    if (has_linked_id && !gsm_ms_ss_read_integer(content, length, &offset, SS_TAG_LINKED_ID, &linked_id))
        return;
    if (!gsm_ms_ss_read_integer(content, length, &offset, SS_TAG_INTEGER, &operation))
        return;
    if (operation != SS_OP_USS_REQUEST && operation != SS_OP_USS_NOTIFY) {
        gsm_ms_ss_send_reject(ms, invoke_id, SS_PROBLEM_UNRECOGNIZED_OPERATION);
        return;
    }
    const uint8_t *string;
    size_t string_length;
    uint8_t dcs;
    if (!gsm_ms_ss_read_ussd(&content[offset], length - offset, &dcs, &string, &string_length)) {
        gsm_ms_ss_send_reject(ms, invoke_id, SS_PROBLEM_MISTYPED_PARAMETER);
        return;
    }
    if (operation == SS_OP_USS_REQUEST) {
        ss->invoke_id = invoke_id;
        ss->state = GSM_MS_SS_WAIT_USER;
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_REQUEST, dcs, string, string_length);
        return;
    }
    uint8_t component[BER_ID_BYTES + 1 + BER_INTEGER_BYTES];
    ss->state = GSM_MS_SS_OPEN;
    gsm_ms_ss_send(ms, SS_FACILITY, component, gsm_ms_ss_put_return_result(component, invoke_id, 0, NULL, 0));
    ms->ops->ussd(ms->opaque, GSM_MS_USSD_RESULT, dcs, string, string_length);
}

/* 24.090 6.1: the Return Result of the ProcessUnstructuredSS-Request carries the answer of the application. */
static void gsm_ms_ss_handle_return_result(GSMMs *ms, const uint8_t *content, size_t length) {
    const uint8_t *sequence, *string = NULL;
    size_t sequence_length, string_length = 0;
    size_t offset = 0, sequence_offset = 0;
    uint8_t invoke_id, tag, operation, dcs = 0;

    if (!gsm_ms_ss_read_integer(content, length, &offset, SS_TAG_INTEGER, &invoke_id))
        return;
    bool has_result = gsm_ms_ss_read_tlv(content, length, &offset, &tag, &sequence, &sequence_length) &&
        tag == SS_TAG_SEQUENCE &&
        gsm_ms_ss_read_integer(sequence, sequence_length, &sequence_offset, SS_TAG_INTEGER, &operation);
    if (has_result && !gsm_ms_ss_read_ussd(&sequence[sequence_offset], sequence_length - sequence_offset, &dcs, &string,
        &string_length)) {
        string = NULL;
        string_length = 0;
    }
    ms->ss.state = GSM_MS_SS_OPEN;
    ms->ops->ussd(ms->opaque, GSM_MS_USSD_RESULT, dcs, string, string_length);
}

/* 24.080 3.6: the first component of a Facility; Return Error and Reject end the operation of the mobile. */
static void gsm_ms_ss_handle_facility(GSMMs *ms, const uint8_t *facility, size_t length) {
    const uint8_t *content;
    size_t content_length;
    size_t offset = 0;
    uint8_t tag;

    if (!gsm_ms_ss_read_tlv(facility, length, &offset, &tag, &content, &content_length))
        return;
    DEBUG_LOG(&ms->dbg, "SS: component %02x received\n", tag);
    switch (tag) {
        case SS_TAG_INVOKE:
            gsm_ms_ss_handle_invoke(ms, content, content_length);
            break;
        case SS_TAG_RETURN_RESULT:
            gsm_ms_ss_handle_return_result(ms, content, content_length);
            break;
        case SS_TAG_RETURN_ERROR:
        case SS_TAG_REJECT:
            ms->ss.state = GSM_MS_SS_OPEN;
            ms->ops->ussd(ms->opaque, GSM_MS_USSD_FAILED, 0, NULL, 0);
            break;
    }
}

/* 24.090 5.1.1: a USSD operation of the network beside the transaction in progress gets USSD-Busy. */
static void gsm_ms_ss_refuse_register(GSMMs *ms, uint8_t header, const uint8_t *facility, size_t length) {
    const uint8_t *content;
    size_t content_length;
    size_t offset = 0, content_offset = 0;
    uint8_t tag, invoke_id;

    if (!gsm_ms_ss_read_tlv(facility, length, &offset, &tag, &content, &content_length) || tag != SS_TAG_INVOKE)
        return;
    if (!gsm_ms_ss_read_integer(content, content_length, &content_offset, SS_TAG_INTEGER, &invoke_id))
        return;

    uint8_t content_out[2 * BER_INTEGER_BYTES];
    uint8_t component[BER_ID_BYTES + 1 + sizeof(content_out)];
    size_t content_out_length = gsm_ms_ss_put_integer(content_out, SS_TAG_INTEGER, invoke_id);
    content_out_length += gsm_ms_ss_put_integer(&content_out[content_out_length], SS_TAG_INTEGER, SS_ERROR_USSD_BUSY);
    size_t component_length = gsm_ms_ss_put_tlv(component, SS_TAG_RETURN_ERROR, content_out, content_out_length);

    uint8_t message[GSM48_L3_HEADER_BYTES + BER_ID_BYTES + 1 + sizeof(component)];
    message[0] = SS_TI_FLAG | (header & (SS_TI_MASK << SS_TI_SHIFT)) | GSM48_PD_SS;
    message[1] = SS_RELEASE_COMPLETE;
    size_t message_length = GSM48_L3_HEADER_BYTES +
        gsm_ms_ss_put_tlv(&message[GSM48_L3_HEADER_BYTES], SS_IEI_FACILITY, component, component_length);
    DEBUG_LOG(&ms->dbg, "SS: parallel register refused\n");
    gsm_ms_rr_send(ms, message, message_length);
}

/* 24.080 2.5: RELEASE COMPLETE may carry a Cause and a Facility; the Facility is all the mobile looks at. */
static bool gsm_ms_ss_find_facility(
    const uint8_t *ies,
    size_t length,
    const uint8_t **facility,
    size_t *facility_length
) {
    size_t offset = 0;
    uint8_t iei;

    while (offset < length) {
        if (!gsm_ms_ss_read_tlv(ies, length, &offset, &iei, facility, facility_length))
            return false;
        if (iei == SS_IEI_FACILITY)
            return true;
    }
    return false;
}

/* 24.090 5 and 6: RELEASE COMPLETE ends the dialogue, without an answer when the mobile or the user waits. */
static void gsm_ms_ss_handle_release(GSMMs *ms, const uint8_t *ies, size_t length) {
    GSMMsSsState state = ms->ss.state;
    bool is_waiting = state == GSM_MS_SS_WAIT_NETWORK || state == GSM_MS_SS_WAIT_USER;
    const uint8_t *facility;
    size_t facility_length;

    if (gsm_ms_ss_find_facility(ies, length, &facility, &facility_length))
        gsm_ms_ss_handle_facility(ms, facility, facility_length);
    bool is_answered = ms->ss.state != state;
    gsm_ms_ss_end(ms);
    if (is_waiting && !is_answered)
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_RELEASED, 0, NULL, 0);
}

/* 24.090 5 and 6: REGISTER of the network starts a dialogue, FACILITY goes on with it, RELEASE COMPLETE ends it. */
void gsm_ms_ss_handle_data(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsSs *ss = &ms->ss;
    uint8_t transaction = (message[0] >> SS_TI_SHIFT) & SS_TI_MASK;
    bool is_mobile_allocated = message[0] & SS_TI_FLAG;
    uint8_t type = message[1] & GSM48_MT_MASK;
    bool is_current = ss->state != GSM_MS_SS_IDLE && ss->state != GSM_MS_SS_WAIT_CONNECTION &&
        transaction == ss->transaction && is_mobile_allocated == ss->is_mobile_originated;

    DEBUG_LOG(&ms->dbg, "SS: message %02x received, TI %02x\n", type, message[0] >> SS_TI_SHIFT);
    switch (type) {
        case SS_REGISTER: {
            const uint8_t *facility;
            size_t facility_length;
            const uint8_t *ies = &message[GSM48_L3_HEADER_BYTES];
            size_t ies_length = length - GSM48_L3_HEADER_BYTES;
            if (is_mobile_allocated || !gsm_ms_ss_find_facility(ies, ies_length, &facility, &facility_length))
                return;
            if (ss->state != GSM_MS_SS_IDLE) {
                gsm_ms_ss_refuse_register(ms, message[0], facility, facility_length);
                return;
            }
            ss->is_mobile_originated = false;
            ss->transaction = transaction;
            ss->state = GSM_MS_SS_OPEN;
            gsm_ms_ss_handle_facility(ms, facility, facility_length);
            break;
        }
        case SS_FACILITY:
            if (is_current && length > GSM48_L3_HEADER_BYTES && GSM48_L3_HEADER_BYTES + 1 + message[2] <= length)
                gsm_ms_ss_handle_facility(ms, &message[GSM48_L3_HEADER_BYTES + 1], message[2]);
            break;
        case SS_RELEASE_COMPLETE:
            if (is_current)
                gsm_ms_ss_handle_release(ms, &message[GSM48_L3_HEADER_BYTES], length - GSM48_L3_HEADER_BYTES);
            break;
    }
}

/* 24.010 3.2: the release of the RR connection ends the transaction on it. */
void gsm_ms_ss_handle_released(GSMMs *ms) {
    GSMMsSsState state = ms->ss.state;

    if (state == GSM_MS_SS_IDLE || state == GSM_MS_SS_WAIT_CONNECTION)
        return;
    ms->ss.state = GSM_MS_SS_IDLE;
    if (state == GSM_MS_SS_WAIT_NETWORK || state == GSM_MS_SS_WAIT_USER)
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_RELEASED, 0, NULL, 0);
}

void gsm_ms_ss_reset(GSMMs *ms) {
    ms->ss = (GSMMsSs) { .state = GSM_MS_SS_IDLE };
}

void gsm_ms_ss_stop(GSMMs *ms) {
    bool is_active = ms->ss.state != GSM_MS_SS_IDLE;

    gsm_ms_ss_reset(ms);
    if (is_active)
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_RELEASED, 0, NULL, 0);
}
