/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 24.080 3.7.2: SS version indicator value 0, phase 2 protocol. */
#define GSM_SS_VERSION_PHASE_2 0
/* 29.002 17.7.4: maxUSSD-StringLength. */
#define GSM_USSD_STRING_MAX 160
/* The argument of an operation, its result or the parameter of an error: a USSD-String is the longest. */
#define GSM_SS_PARAMETER_MAX (GSM_USSD_STRING_MAX + 9)
/* A Return Error or Reject: its header, the INTEGERs of the invoke ID and of the code, and a parameter of one octet. */
#define GSM_SS_FAILURE_COMPONENT_BYTES 11

typedef enum GSMSsMessage GSMSsMessage;
typedef enum GSMSsIei GSMSsIei;
typedef enum GSMSsTag GSMSsTag;
typedef enum GSMSsOperation GSMSsOperation;
typedef enum GSMSsError GSMSsError;
typedef enum GSMSsInvokeProblem GSMSsInvokeProblem;
typedef enum GSMSsCode GSMSsCode;
typedef struct GSMUssdString GSMUssdString;

/* 24.080 Table 3.1. */
enum GSMSsMessage {
    GSM_SS_RELEASE_COMPLETE = 0x2A,
    GSM_SS_FACILITY = 0x3A,
    GSM_SS_REGISTER = 0x3B,
};

/* 24.080 Tables 2.3 to 2.5. */
enum GSMSsIei {
    GSM_SS_IEI_FACILITY = 0x1C,
    GSM_SS_IEI_VERSION = 0x7F,
};

/* 24.080 Tables 3.7 to 3.13 and X.690 clause 8: component, ID, code, sequence and problem tags, and plain types. */
enum GSMSsTag {
    GSM_SS_TAG_INTEGER = 0x02,
    GSM_SS_TAG_OCTET_STRING = 0x04,
    GSM_SS_TAG_ENUMERATED = 0x0A,
    GSM_SS_TAG_NUMERIC_STRING = 0x12,
    GSM_SS_TAG_SEQUENCE = 0x30,
    GSM_SS_TAG_LINKED_ID = 0x80,
    GSM_SS_TAG_INVOKE_PROBLEM = 0x81,
    GSM_SS_TAG_INVOKE = 0xA1,
    GSM_SS_TAG_RETURN_RESULT = 0xA2,
    GSM_SS_TAG_RETURN_ERROR = 0xA3,
    GSM_SS_TAG_REJECT = 0xA4,
};

/* 29.002 17.6.4 and 24.080 4.2.2. */
enum GSMSsOperation {
    GSM_SS_OP_REGISTER_SS = 10,
    GSM_SS_OP_ERASE_SS = 11,
    GSM_SS_OP_ACTIVATE_SS = 12,
    GSM_SS_OP_DEACTIVATE_SS = 13,
    GSM_SS_OP_INTERROGATE_SS = 14,
    GSM_SS_OP_NOTIFY_SS = 16,
    GSM_SS_OP_REGISTER_PASSWORD = 17,
    GSM_SS_OP_GET_PASSWORD = 18,
    GSM_SS_OP_PROCESS_USS_REQUEST = 59,
    GSM_SS_OP_USS_REQUEST = 60,
    GSM_SS_OP_USS_NOTIFY = 61,
};

/* 29.002 17.6.6. */
enum GSMSsError {
    GSM_SS_ERROR_BEARER_SERVICE_NOT_PROVISIONED = 10,
    GSM_SS_ERROR_TELESERVICE_NOT_PROVISIONED = 11,
    GSM_SS_ERROR_ILLEGAL_OPERATION = 16,
    GSM_SS_ERROR_STATUS = 17,
    GSM_SS_ERROR_INCOMPATIBILITY = 20,
    GSM_SS_ERROR_DATA_MISSING = 35,
    GSM_SS_ERROR_UNEXPECTED_DATA_VALUE = 36,
    GSM_SS_ERROR_PASSWORD_REGISTRATION_FAILURE = 37,
    GSM_SS_ERROR_NEGATIVE_PASSWORD_CHECK = 38,
    GSM_SS_ERROR_PASSWORD_ATTEMPTS_VIOLATION = 43,
    GSM_SS_ERROR_UNKNOWN_ALPHABET = 71,
    GSM_SS_ERROR_USSD_BUSY = 72,
};

/* 24.080 Table 3.15. */
enum GSMSsInvokeProblem {
    GSM_SS_PROBLEM_UNRECOGNIZED_OPERATION = 1,
    GSM_SS_PROBLEM_MISTYPED_PARAMETER = 2,
};

/* 29.002 17.7.5: single services and the groups that stand for several of them. */
enum GSMSsCode {
    GSM_SS_CODE_ALL = 0x00,
    GSM_SS_CODE_CLIP = 0x11,
    GSM_SS_CODE_CLIR = 0x12,
    GSM_SS_CODE_COLP = 0x13,
    GSM_SS_CODE_ALL_FORWARDING = 0x20,
    GSM_SS_CODE_CFU = 0x21,
    GSM_SS_CODE_CONDITIONAL_FORWARDING = 0x28,
    GSM_SS_CODE_CFB = 0x29,
    GSM_SS_CODE_CFNRY = 0x2A,
    GSM_SS_CODE_CFNRC = 0x2B,
    GSM_SS_CODE_ALL_BARRING = 0x90,
    GSM_SS_CODE_OUTGOING_BARRING = 0x91,
    GSM_SS_CODE_BAOC = 0x92,
    GSM_SS_CODE_BOIC = 0x93,
    GSM_SS_CODE_BOIC_EXCEPT_HOME = 0x94,
    GSM_SS_CODE_INCOMING_BARRING = 0x99,
    GSM_SS_CODE_BAIC = 0x9A,
    GSM_SS_CODE_BIC_ROAMING = 0x9B,
};

/* GSMUssdString: a USSD-String with the data coding scheme @dcs of 23.038 clause 5. */
struct GSMUssdString {
    uint8_t dcs;
    uint8_t data[GSM_USSD_STRING_MAX];
    size_t length;
};

/**
 * gsm_ss_put_ie: write a type 4 information element (24.007 11.2.1.1.4); returns its size.
 */
size_t gsm_ss_put_ie(uint8_t *data, GSMSsIei iei, const uint8_t *value, size_t length);

/**
 * gsm_ss_find_ie: find the element @iei among the optional ones of REGISTER or RELEASE COMPLETE.
 */
bool gsm_ss_find_ie(const uint8_t *ies, size_t length, GSMSsIei iei, const uint8_t **value, size_t *value_length);

/**
 * gsm_ss_put_tlv: write a BER element of @length octets, 255 at most; returns its size.
 */
size_t gsm_ss_put_tlv(uint8_t *data, uint8_t tag, const uint8_t *value, size_t length);

/**
 * gsm_ss_put_octet: write a BER element with the one octet @value; returns its size.
 */
size_t gsm_ss_put_octet(uint8_t *data, uint8_t tag, uint8_t value);

/**
 * gsm_ss_read_tlv: read the BER element at @offset and move @offset behind it; false when it does not fit in @length.
 */
bool gsm_ss_read_tlv(
    const uint8_t *data,
    size_t length,
    size_t *offset,
    uint8_t *tag,
    const uint8_t **value,
    size_t *value_length
);

/**
 * gsm_ss_read_integer: read a one octet element with @expected_tag at @offset.
 */
bool gsm_ss_read_integer(
    const uint8_t *data,
    size_t length,
    size_t *offset,
    uint8_t expected_tag,
    uint8_t *value
);

/**
 * gsm_ss_read_ussd: read a USSD-Arg or USSD-Res (29.002 17.7.4); its extensions are skipped.
 */
bool gsm_ss_read_ussd(const uint8_t *data, size_t length, GSMUssdString *string);

/**
 * gsm_ss_put_ussd: write a USSD-Arg or USSD-Res; returns its size.
 */
size_t gsm_ss_put_ussd(uint8_t *data, const GSMUssdString *string);

/**
 * gsm_ss_put_invoke: write the Invoke component of an operation with its argument; returns its size.
 */
size_t gsm_ss_put_invoke(
    uint8_t *component,
    uint8_t invoke_id,
    GSMSsOperation operation,
    const uint8_t *argument,
    size_t length
);

/**
 * gsm_ss_put_return_result: write a Return Result, with @operation and its result when @length is not zero.
 */
size_t gsm_ss_put_return_result(
    uint8_t *component,
    uint8_t invoke_id,
    GSMSsOperation operation,
    const uint8_t *result,
    size_t length
);

/**
 * gsm_ss_put_return_error and gsm_ss_put_reject: write a component of GSM_SS_FAILURE_COMPONENT_BYTES at most.
 */
size_t gsm_ss_put_return_error(uint8_t *component, uint8_t invoke_id, GSMSsError error);
size_t gsm_ss_put_reject(uint8_t *component, uint8_t invoke_id, GSMSsInvokeProblem problem);

/**
 * gsm_ss_put_password_failure: write the Return Error of a password registration with its @cause (29.002 17.7.7).
 */
size_t gsm_ss_put_password_failure(uint8_t *component, uint8_t invoke_id, uint8_t cause);
