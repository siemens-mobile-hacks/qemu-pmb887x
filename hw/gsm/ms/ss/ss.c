/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

#define SS_MO_TRANSACTION 0
#define SS_MO_INVOKE_ID 1

/* 24.007 11.2.3.1.3: the message header of the current transaction, as the mobile sends it. */
static size_t gsm_ms_ss_put_header(GSMMs *ms, uint8_t *message, GSMSsMessage type) {
    GSMMsSs *ss = &ms->ss;

    message[0] = (ss->is_mobile_originated ? 0 : GSM48_TI_FLAG) | (ss->transaction << GSM48_TI_SHIFT) | GSM48_PD_SS;
    message[1] = type;
    return GSM48_L3_HEADER_BYTES;
}

/* 24.080 2.3 and 2.5: FACILITY carries @component as an LV, RELEASE COMPLETE as an optional Facility TLV. */
static void gsm_ms_ss_send(GSMMs *ms, GSMSsMessage type, const uint8_t *component, size_t component_length) {
    uint8_t message[GSM_LAPDM_MESSAGE_MAX];
    size_t length = gsm_ms_ss_put_header(ms, message, type);

    if (type == GSM_SS_FACILITY) {
        message[length++] = component_length;
        memcpy(&message[length], component, component_length);
        length += component_length;
    } else if (component_length) {
        length += gsm_ss_put_ie(&message[length], GSM_SS_IEI_FACILITY, component, component_length);
    }
    DEBUG_LOG(&ms->dbg, "SS: message %02x sent, TI %02x\n", type, message[0] >> GSM48_TI_SHIFT);
    gsm_ms_rr_send(ms, message, length);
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
    uint8_t component[GSM_LAPDM_MESSAGE_MAX];
    size_t component_length;

    if (!ms->is_started || length == 0 || length > GSM_USSD_STRING_MAX)
        return false;

    GSMUssdString ussd = { .dcs = dcs, .length = length };
    uint8_t parameter[GSM_SS_PARAMETER_MAX];
    memcpy(ussd.data, string, length);
    size_t parameter_length = gsm_ss_put_ussd(parameter, &ussd);
    switch (ss->state) {
        case GSM_MS_SS_IDLE: {
            component_length = gsm_ss_put_invoke(component, SS_MO_INVOKE_ID, GSM_SS_OP_PROCESS_USS_REQUEST, parameter,
                parameter_length);
            ss->is_mobile_originated = true;
            ss->transaction = SS_MO_TRANSACTION;
            ss->message_length = gsm_ms_ss_put_header(ms, ss->message, GSM_SS_REGISTER);
            ss->message_length += gsm_ss_put_ie(&ss->message[ss->message_length], GSM_SS_IEI_FACILITY, component,
                component_length);
            uint8_t version = GSM_SS_VERSION_PHASE_2;
            ss->message_length += gsm_ss_put_ie(&ss->message[ss->message_length], GSM_SS_IEI_VERSION, &version, 1);
            ss->state = GSM_MS_SS_WAIT_CONNECTION;
            gsm_ms_mm_request_connection(ms, GSM_MS_CM_SS);
            return true;
        }
        case GSM_MS_SS_WAIT_USER:
            component_length = gsm_ss_put_return_result(component, ss->invoke_id, GSM_SS_OP_USS_REQUEST, parameter,
                parameter_length);
            ss->state = GSM_MS_SS_WAIT_NETWORK;
            gsm_ms_ss_send(ms, GSM_SS_FACILITY, component, component_length);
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
            gsm_ms_ss_send(ms, GSM_SS_RELEASE_COMPLETE, NULL, 0);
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

static void gsm_ms_ss_send_reject(GSMMs *ms, uint8_t invoke_id, GSMSsInvokeProblem problem) {
    uint8_t component[GSM_SS_FAILURE_COMPONENT_BYTES];
    size_t length = gsm_ss_put_reject(component, invoke_id, problem);

    gsm_ms_ss_send(ms, GSM_SS_FACILITY, component, length);
}

/*
 * 24.090 5.1.1 and 5.2.1: an unstructuredSS-Request waits for the answer of the user; an unstructuredSS-Notify is
 * acknowledged with an empty Return Result and leaves the dialogue open. Another operation is rejected.
 */
static void gsm_ms_ss_handle_invoke(GSMMs *ms, const uint8_t *content, size_t length) {
    GSMMsSs *ss = &ms->ss;
    size_t offset = 0;
    uint8_t invoke_id, linked_id, operation;

    if (!gsm_ss_read_integer(content, length, &offset, GSM_SS_TAG_INTEGER, &invoke_id))
        return;
    bool has_linked_id = offset < length && content[offset] == GSM_SS_TAG_LINKED_ID;
    if (has_linked_id && !gsm_ss_read_integer(content, length, &offset, GSM_SS_TAG_LINKED_ID, &linked_id))
        return;
    if (!gsm_ss_read_integer(content, length, &offset, GSM_SS_TAG_INTEGER, &operation))
        return;
    if (operation != GSM_SS_OP_USS_REQUEST && operation != GSM_SS_OP_USS_NOTIFY) {
        gsm_ms_ss_send_reject(ms, invoke_id, GSM_SS_PROBLEM_UNRECOGNIZED_OPERATION);
        return;
    }
    GSMUssdString ussd;
    if (!gsm_ss_read_ussd(&content[offset], length - offset, &ussd)) {
        gsm_ms_ss_send_reject(ms, invoke_id, GSM_SS_PROBLEM_MISTYPED_PARAMETER);
        return;
    }
    if (operation == GSM_SS_OP_USS_REQUEST) {
        ss->invoke_id = invoke_id;
        ss->state = GSM_MS_SS_WAIT_USER;
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_REQUEST, ussd.dcs, ussd.data, ussd.length);
        return;
    }
    uint8_t component[GSM_LAPDM_MESSAGE_MAX];
    ss->state = GSM_MS_SS_OPEN;
    gsm_ms_ss_send(ms, GSM_SS_FACILITY, component,
        gsm_ss_put_return_result(component, invoke_id, GSM_SS_OP_USS_NOTIFY, NULL, 0));
    ms->ops->ussd(ms->opaque, GSM_MS_USSD_RESULT, ussd.dcs, ussd.data, ussd.length);
}

/* 24.090 6.1: the Return Result of the ProcessUnstructuredSS-Request carries the answer of the application. */
static void gsm_ms_ss_handle_return_result(GSMMs *ms, const uint8_t *content, size_t length) {
    const uint8_t *sequence;
    size_t sequence_length;
    size_t offset = 0, sequence_offset = 0;
    uint8_t invoke_id, tag, operation;
    GSMUssdString ussd;

    if (!gsm_ss_read_integer(content, length, &offset, GSM_SS_TAG_INTEGER, &invoke_id))
        return;
    bool has_string = gsm_ss_read_tlv(content, length, &offset, &tag, &sequence, &sequence_length) &&
        tag == GSM_SS_TAG_SEQUENCE &&
        gsm_ss_read_integer(sequence, sequence_length, &sequence_offset, GSM_SS_TAG_INTEGER, &operation) &&
        gsm_ss_read_ussd(&sequence[sequence_offset], sequence_length - sequence_offset, &ussd);
    ms->ss.state = GSM_MS_SS_OPEN;
    if (has_string) {
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_RESULT, ussd.dcs, ussd.data, ussd.length);
    } else {
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_RESULT, 0, NULL, 0);
    }
}

/* 24.080 3.6: the first component of a Facility; Return Error and Reject end the operation of the mobile. */
static void gsm_ms_ss_handle_facility(GSMMs *ms, const uint8_t *facility, size_t length) {
    const uint8_t *content;
    size_t content_length;
    size_t offset = 0;
    uint8_t tag;

    if (!gsm_ss_read_tlv(facility, length, &offset, &tag, &content, &content_length))
        return;
    DEBUG_LOG(&ms->dbg, "SS: component %02x received\n", tag);
    switch (tag) {
        case GSM_SS_TAG_INVOKE:
            gsm_ms_ss_handle_invoke(ms, content, content_length);
            break;
        case GSM_SS_TAG_RETURN_RESULT:
            gsm_ms_ss_handle_return_result(ms, content, content_length);
            break;
        case GSM_SS_TAG_RETURN_ERROR:
        case GSM_SS_TAG_REJECT:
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

    if (!gsm_ss_read_tlv(facility, length, &offset, &tag, &content, &content_length) || tag != GSM_SS_TAG_INVOKE)
        return;
    if (!gsm_ss_read_integer(content, content_length, &content_offset, GSM_SS_TAG_INTEGER, &invoke_id))
        return;

    uint8_t component[GSM_SS_FAILURE_COMPONENT_BYTES];
    size_t component_length = gsm_ss_put_return_error(component, invoke_id, GSM_SS_ERROR_USSD_BUSY);
    uint8_t message[GSM_LAPDM_MESSAGE_MAX] = {
        GSM48_TI_FLAG | (header & (GSM48_TI_MASK << GSM48_TI_SHIFT)) | GSM48_PD_SS,
        GSM_SS_RELEASE_COMPLETE,
    };
    size_t message_length = GSM48_L3_HEADER_BYTES +
        gsm_ss_put_ie(&message[GSM48_L3_HEADER_BYTES], GSM_SS_IEI_FACILITY, component, component_length);
    DEBUG_LOG(&ms->dbg, "SS: parallel register refused\n");
    gsm_ms_rr_send(ms, message, message_length);
}

/* 24.090 5 and 6: RELEASE COMPLETE ends the dialogue, without an answer when the mobile or the user waits. */
static void gsm_ms_ss_handle_release(GSMMs *ms, const uint8_t *ies, size_t length) {
    GSMMsSsState state = ms->ss.state;
    bool is_waiting = state == GSM_MS_SS_WAIT_NETWORK || state == GSM_MS_SS_WAIT_USER;
    const uint8_t *facility;
    size_t facility_length;

    if (gsm_ss_find_ie(ies, length, GSM_SS_IEI_FACILITY, &facility, &facility_length))
        gsm_ms_ss_handle_facility(ms, facility, facility_length);
    bool is_answered = ms->ss.state != state;
    gsm_ms_ss_end(ms);
    if (is_waiting && !is_answered)
        ms->ops->ussd(ms->opaque, GSM_MS_USSD_RELEASED, 0, NULL, 0);
}

/* 24.090 5 and 6: REGISTER of the network starts a dialogue, FACILITY goes on with it, RELEASE COMPLETE ends it. */
void gsm_ms_ss_handle_data(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsSs *ss = &ms->ss;
    uint8_t transaction = (message[0] >> GSM48_TI_SHIFT) & GSM48_TI_MASK;
    bool is_mobile_allocated = message[0] & GSM48_TI_FLAG;
    uint8_t type = message[1] & GSM48_MT_MASK;
    bool is_current = ss->state != GSM_MS_SS_IDLE && ss->state != GSM_MS_SS_WAIT_CONNECTION &&
        transaction == ss->transaction && is_mobile_allocated == ss->is_mobile_originated;

    DEBUG_LOG(&ms->dbg, "SS: message %02x received, TI %02x\n", type, message[0] >> GSM48_TI_SHIFT);
    switch (type) {
        case GSM_SS_REGISTER: {
            const uint8_t *facility;
            size_t facility_length;
            const uint8_t *ies = &message[GSM48_L3_HEADER_BYTES];
            size_t ies_length = length - GSM48_L3_HEADER_BYTES;
            if (is_mobile_allocated)
                return;
            if (!gsm_ss_find_ie(ies, ies_length, GSM_SS_IEI_FACILITY, &facility, &facility_length))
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
        case GSM_SS_FACILITY:
            if (is_current && length > GSM48_L3_HEADER_BYTES && GSM48_L3_HEADER_BYTES + 1 + message[2] <= length)
                gsm_ms_ss_handle_facility(ms, &message[GSM48_L3_HEADER_BYTES + 1], message[2]);
            break;
        case GSM_SS_RELEASE_COMPLETE:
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
