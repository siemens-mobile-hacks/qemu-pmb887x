/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 24.008 10.5.4.5: speech on a full rate channel, version 1 only. */
#define GSM_CC_BEARER_FULL_RATE_ONLY 0x20
#define GSM_CC_BEARER_SPEECH_VERSION_1 0x80
#define GSM_CC_BEARER_TRANSFER_MASK 0x07
#define GSM_CC_BEARER_TRANSFER_SPEECH 0
#define GSM_CC_BEARER_IE_BYTES 4
/* The network sends octet 3 alone: the extension bit and the fixed value of the radio channel requirement. */
#define GSM_CC_BEARER_NETWORK_SPEECH 0xA0

/* 24.008 10.5.4.7 to 10.5.4.9: the digits of the BCD numbers in the order of their codes. */
#define GSM_CC_BCD_DIGITS "0123456789*#abc"
/* Longer than any number of the public network; 24.008 10.5.4.7 allows as much in SETUP. */
#define GSM_CALL_DIGITS_MAX 40
/* 24.008 10.5.4.7: an unknown type of number in the ISDN numbering plan. */
#define GSM_CC_NUMBER_UNKNOWN 0x81
#define GSM_CC_NUMBER_IE_BYTES_MAX (3 + GSM_CALL_DIGITS_MAX / 2)

/* 24.008 10.5.4.11 and 10.5.4.21: Cause and Progress Indicator in the coding standard of the GSM PLMNs. */
#define GSM_CC_CODING_GSM 0x60
#define GSM_CC_EXTENSION 0x80
#define GSM_CC_VALUE_MASK 0x7F
#define GSM_CC_CAUSE_BYTES 3
/* 24.008 10.5.4.6: Call State in the coding standard of the GSM PLMNs. */
#define GSM_CC_CALL_STATE_CODING_GSM 0xC0
#define GSM_CC_CALL_STATE_MASK 0x3F

typedef enum GSMCcMessage GSMCcMessage;
typedef enum GSMCcIei GSMCcIei;
typedef enum GSMCcCause GSMCcCause;
typedef enum GSMCcLocation GSMCcLocation;
typedef enum GSMCcProgress GSMCcProgress;
typedef struct GSMCallNumber GSMCallNumber;

/* 24.008 10.4: the CC message types. */
enum GSMCcMessage {
    GSM_CC_ALERTING = 0x01,
    GSM_CC_CALL_PROCEEDING = 0x02,
    GSM_CC_PROGRESS = 0x03,
    GSM_CC_SETUP = 0x05,
    GSM_CC_CONNECT = 0x07,
    GSM_CC_CALL_CONFIRMED = 0x08,
    GSM_CC_CONNECT_ACKNOWLEDGE = 0x0F,
    GSM_CC_DISCONNECT = 0x25,
    GSM_CC_RELEASE_COMPLETE = 0x2A,
    GSM_CC_RELEASE = 0x2D,
    GSM_CC_STOP_DTMF = 0x31,
    GSM_CC_STOP_DTMF_ACKNOWLEDGE = 0x32,
    GSM_CC_STATUS_ENQUIRY = 0x34,
    GSM_CC_START_DTMF = 0x35,
    GSM_CC_START_DTMF_ACKNOWLEDGE = 0x36,
    GSM_CC_START_DTMF_REJECT = 0x37,
    GSM_CC_FACILITY = 0x3A,
    GSM_CC_STATUS = 0x3D,
    GSM_CC_NOTIFY = 0x3E,
};

/* 24.008 9.3: the information elements either side reads or sends. */
enum GSMCcIei {
    GSM_CC_IEI_BEARER_CAPABILITY = 0x04,
    GSM_CC_IEI_CAUSE = 0x08,
    GSM_CC_IEI_FACILITY = 0x1C,
    GSM_CC_IEI_PROGRESS_INDICATOR = 0x1E,
    GSM_CC_IEI_KEYPAD_FACILITY = 0x2C,
    GSM_CC_IEI_SIGNAL = 0x34,
    GSM_CC_IEI_CONNECTED_NUMBER = 0x4C,
    GSM_CC_IEI_CALLING_NUMBER = 0x5C,
    GSM_CC_IEI_CALLED_NUMBER = 0x5E,
    GSM_CC_IEI_REDIRECTING_NUMBER = 0x74,
    GSM_CC_IEI_CLIR_SUPPRESSION = 0xA1,
    GSM_CC_IEI_CLIR_INVOCATION = 0xA2,
};

/* 24.008 Table 10.5.127: the progress descriptions that keep T310 from starting (5.2.1.3). */
enum GSMCcProgress {
    GSM_CC_PROGRESS_NOT_END_TO_END = 1,
    GSM_CC_PROGRESS_DESTINATION_NON_PLMN = 2,
    GSM_CC_PROGRESS_QUEUEING = 64,
};

/* 24.008 Table 10.5.123: the causes either side gives or tells apart. */
enum GSMCcCause {
    GSM_CC_CAUSE_UNASSIGNED_NUMBER = 1,
    GSM_CC_CAUSE_NORMAL = 16,
    GSM_CC_CAUSE_USER_BUSY = 17,
    GSM_CC_CAUSE_NO_USER_RESPONDING = 18,
    GSM_CC_CAUSE_NO_ANSWER = 19,
    GSM_CC_CAUSE_CALL_REJECTED = 21,
    GSM_CC_CAUSE_DESTINATION_OUT_OF_ORDER = 27,
    GSM_CC_CAUSE_STATUS_RESPONSE = 30,
    GSM_CC_CAUSE_NO_CHANNEL = 34,
    GSM_CC_CAUSE_TEMPORARY_FAILURE = 41,
    GSM_CC_CAUSE_BEARER_NOT_IMPLEMENTED = 65,
    GSM_CC_CAUSE_INVALID_TRANSACTION = 81,
    GSM_CC_CAUSE_INCOMPATIBLE_DESTINATION = 88,
    GSM_CC_CAUSE_INVALID_MANDATORY_INFORMATION = 96,
    GSM_CC_CAUSE_MESSAGE_NOT_IMPLEMENTED = 97,
    GSM_CC_CAUSE_TYPE_NOT_COMPATIBLE_WITH_STATE = 98,
    GSM_CC_CAUSE_NOT_COMPATIBLE_WITH_STATE = 101,
    GSM_CC_CAUSE_TIMER_RECOVERY = 102,
    GSM_CC_CAUSE_INTERWORKING = 127,
};

/* 24.008 table 10.5.122: the side that gives a cause. */
enum GSMCcLocation {
    GSM_CC_LOCATION_USER = 0,
    GSM_CC_LOCATION_LOCAL_NETWORK = 2,
};

/**
 * GSMCallNumber: a party number.
 * @digits: 0-9, *, #, a, b and c, NUL-terminated; empty when it is unknown.
 * @type: the type of number and numbering plan octet of 24.008 10.5.4.7, 0x81 or 0x91 in most cases.
 * @is_withheld: the network does not present it.
 */
struct GSMCallNumber {
    char digits[GSM_CALL_DIGITS_MAX + 1];
    uint8_t type;
    bool is_withheld;
};

/**
 * gsm_cc_find: return the value of the element @iei among the @length octets of @ies and store its length in
 * @value_length, NULL when it is absent. An element of one octet has no value: the pointer is to the element itself.
 */
const uint8_t *gsm_cc_find(const uint8_t *ies, size_t length, GSMCcIei iei, size_t *value_length);

/**
 * gsm_cc_read_number: decode the @length octets of a party number element (24.008 10.5.4.7 to 10.5.4.9).
 */
void gsm_cc_read_number(const uint8_t *value, size_t length, GSMCallNumber *number);

/**
 * gsm_cc_put_number: write a party number element with its IEI to @ie, GSM_CC_NUMBER_IE_BYTES_MAX at most; returns
 * its length. A withheld or an unknown number has a presentation indicator and no digits.
 */
size_t gsm_cc_put_number(uint8_t *ie, GSMCcIei iei, const GSMCallNumber *number);

/**
 * gsm_cc_put_bearer: write the Bearer Capability of full rate speech with its IEI; returns GSM_CC_BEARER_IE_BYTES.
 */
size_t gsm_cc_put_bearer(uint8_t *ie);

/**
 * gsm_cc_encode_cause: write a Cause element without its IEI, as where it is mandatory.
 */
void gsm_cc_encode_cause(uint8_t ie[GSM_CC_CAUSE_BYTES], GSMCcLocation location, uint8_t cause);

/**
 * gsm_cc_decode_cause: the cause in the @length octets of a Cause element after its length octet.
 */
uint8_t gsm_cc_decode_cause(const uint8_t *value, size_t length);
