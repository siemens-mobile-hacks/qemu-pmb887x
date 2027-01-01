/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-ss.h"

/* X.690 8.1.3: a length above 127 takes one more octet after 0x81. */
#define BER_LENGTH_LONG_1 0x81
#define BER_SHORT_LENGTH_MAX 127
#define BER_HEADER_MAX_BYTES 3
#define BER_OCTET_BYTES 3
#define IE_HEADER_BYTES 2
#define USSD_DCS_BYTES 1
#define USSD_CONTENT_MAX (2 * BER_HEADER_MAX_BYTES + USSD_DCS_BYTES + GSM_USSD_STRING_MAX)
#define RESULT_MAX (BER_OCTET_BYTES + GSM_SS_PARAMETER_MAX)
#define COMPONENT_CONTENT_MAX (BER_OCTET_BYTES + BER_HEADER_MAX_BYTES + RESULT_MAX)

size_t gsm_ss_put_ie(uint8_t *data, GSMSsIei iei, const uint8_t *value, size_t length) {
    assert(length <= UINT8_MAX);
    data[0] = iei;
    data[1] = length;
    memcpy(&data[IE_HEADER_BYTES], value, length);
    return IE_HEADER_BYTES + length;
}

bool gsm_ss_find_ie(const uint8_t *ies, size_t length, GSMSsIei iei, const uint8_t **value, size_t *value_length) {
    size_t offset = 0;

    while (offset + IE_HEADER_BYTES <= length) {
        size_t size = ies[offset + 1];
        if (offset + IE_HEADER_BYTES + size > length)
            return false;
        if (ies[offset] == iei) {
            *value = &ies[offset + IE_HEADER_BYTES];
            *value_length = size;
            return true;
        }
        offset += IE_HEADER_BYTES + size;
    }
    return false;
}

size_t gsm_ss_put_tlv(uint8_t *data, uint8_t tag, const uint8_t *value, size_t length) {
    size_t size = 0;

    data[size++] = tag;
    if (length > BER_SHORT_LENGTH_MAX)
        data[size++] = BER_LENGTH_LONG_1;
    data[size++] = length;
    memcpy(&data[size], value, length);
    return size + length;
}

size_t gsm_ss_put_octet(uint8_t *data, uint8_t tag, uint8_t value) {
    return gsm_ss_put_tlv(data, tag, &value, 1);
}

size_t gsm_ss_put_ussd(uint8_t *data, const GSMUssdString *string) {
    uint8_t content[USSD_CONTENT_MAX];
    size_t length = gsm_ss_put_tlv(content, GSM_SS_TAG_OCTET_STRING, &string->dcs, USSD_DCS_BYTES);

    length += gsm_ss_put_tlv(&content[length], GSM_SS_TAG_OCTET_STRING, string->data, string->length);
    return gsm_ss_put_tlv(data, GSM_SS_TAG_SEQUENCE, content, length);
}

/* 24.080 Table 3.3. */
size_t gsm_ss_put_invoke(
    uint8_t *component,
    uint8_t invoke_id,
    GSMSsOperation operation,
    const uint8_t *argument,
    size_t length
) {
    uint8_t content[COMPONENT_CONTENT_MAX];
    size_t size = gsm_ss_put_octet(content, GSM_SS_TAG_INTEGER, invoke_id);

    assert(length <= GSM_SS_PARAMETER_MAX);
    size += gsm_ss_put_octet(&content[size], GSM_SS_TAG_INTEGER, operation);
    memcpy(&content[size], argument, length);
    return gsm_ss_put_tlv(component, GSM_SS_TAG_INVOKE, content, size + length);
}

/* 24.080 Table 3.4. */
size_t gsm_ss_put_return_result(
    uint8_t *component,
    uint8_t invoke_id,
    GSMSsOperation operation,
    const uint8_t *result,
    size_t length
) {
    uint8_t content[COMPONENT_CONTENT_MAX];
    size_t size = gsm_ss_put_octet(content, GSM_SS_TAG_INTEGER, invoke_id);

    assert(length <= GSM_SS_PARAMETER_MAX);
    if (length > 0) {
        uint8_t sequence[RESULT_MAX];
        size_t sequence_length = gsm_ss_put_octet(sequence, GSM_SS_TAG_INTEGER, operation);
        memcpy(&sequence[sequence_length], result, length);
        size += gsm_ss_put_tlv(&content[size], GSM_SS_TAG_SEQUENCE, sequence, sequence_length + length);
    }
    return gsm_ss_put_tlv(component, GSM_SS_TAG_RETURN_RESULT, content, size);
}

static size_t gsm_ss_put_failure(
    uint8_t *component,
    GSMSsTag component_tag,
    uint8_t invoke_id,
    GSMSsTag code_tag,
    uint8_t code
) {
    uint8_t content[2 * BER_OCTET_BYTES];
    size_t length = gsm_ss_put_octet(content, GSM_SS_TAG_INTEGER, invoke_id);

    length += gsm_ss_put_octet(&content[length], code_tag, code);
    return gsm_ss_put_tlv(component, component_tag, content, length);
}

/* 24.080 Table 3.5. */
size_t gsm_ss_put_return_error(uint8_t *component, uint8_t invoke_id, GSMSsError error) {
    return gsm_ss_put_failure(component, GSM_SS_TAG_RETURN_ERROR, invoke_id, GSM_SS_TAG_INTEGER, error);
}

size_t gsm_ss_put_password_failure(uint8_t *component, uint8_t invoke_id, uint8_t cause) {
    uint8_t content[3 * BER_OCTET_BYTES];
    size_t length = gsm_ss_put_octet(content, GSM_SS_TAG_INTEGER, invoke_id);

    length += gsm_ss_put_octet(&content[length], GSM_SS_TAG_INTEGER, GSM_SS_ERROR_PASSWORD_REGISTRATION_FAILURE);
    length += gsm_ss_put_octet(&content[length], GSM_SS_TAG_ENUMERATED, cause);
    return gsm_ss_put_tlv(component, GSM_SS_TAG_RETURN_ERROR, content, length);
}

/* 24.080 Table 3.6. */
size_t gsm_ss_put_reject(uint8_t *component, uint8_t invoke_id, GSMSsInvokeProblem problem) {
    return gsm_ss_put_failure(component, GSM_SS_TAG_REJECT, invoke_id, GSM_SS_TAG_INVOKE_PROBLEM, problem);
}

bool gsm_ss_read_tlv(
    const uint8_t *data,
    size_t length,
    size_t *offset,
    uint8_t *tag,
    const uint8_t **value,
    size_t *value_length
) {
    size_t position = *offset;

    if (position + 2 > length)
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

bool gsm_ss_read_integer(
    const uint8_t *data,
    size_t length,
    size_t *offset,
    uint8_t expected_tag,
    uint8_t *value
) {
    const uint8_t *element;
    size_t element_length;
    uint8_t tag;

    if (!gsm_ss_read_tlv(data, length, offset, &tag, &element, &element_length))
        return false;
    if (tag != expected_tag || element_length != 1)
        return false;
    *value = element[0];
    return true;
}

bool gsm_ss_read_ussd(const uint8_t *data, size_t length, GSMUssdString *string) {
    const uint8_t *sequence, *element;
    size_t sequence_length, element_length;
    size_t offset = 0;
    uint8_t tag;

    if (!gsm_ss_read_tlv(data, length, &offset, &tag, &sequence, &sequence_length) || tag != GSM_SS_TAG_SEQUENCE)
        return false;
    offset = 0;
    if (!gsm_ss_read_integer(sequence, sequence_length, &offset, GSM_SS_TAG_OCTET_STRING, &string->dcs))
        return false;
    if (!gsm_ss_read_tlv(sequence, sequence_length, &offset, &tag, &element, &element_length))
        return false;
    if (tag != GSM_SS_TAG_OCTET_STRING || element_length == 0 || element_length > GSM_USSD_STRING_MAX)
        return false;
    memcpy(string->data, element, element_length);
    string->length = element_length;
    return true;
}
