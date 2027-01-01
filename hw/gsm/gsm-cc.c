/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-cc.h"

/* 24.007 11.2.1.1: an IEI with bit 8 set is a whole element of one octet. */
#define CC_IEI_ONE_OCTET 0x80

/* 24.008 10.5.4.7 to 10.5.4.9: the presentation indicator, and the filler of an odd count of digits. */
#define CC_NUMBER_PRESENTATION_SHIFT 5
#define CC_NUMBER_PRESENTATION_MASK 0x03
#define CC_NUMBER_PRESENTATION_ALLOWED 0
#define CC_NUMBER_PRESENTATION_RESTRICTED 1
#define CC_NUMBER_NOT_AVAILABLE 2
#define CC_NUMBER_NETWORK_PROVIDED 3
#define CC_BCD_FILLER 0xF

#define CC_CODING_MASK 0x60

const uint8_t *gsm_cc_find(const uint8_t *ies, size_t length, GSMCcIei iei, size_t *value_length) {
    size_t offset = 0;

    while (offset < length) {
        if (ies[offset] & CC_IEI_ONE_OCTET) {
            if (ies[offset] == iei) {
                *value_length = 0;
                return &ies[offset];
            }
            offset++;
            continue;
        }
        bool is_signal = ies[offset] == GSM_CC_IEI_SIGNAL;
        size_t header = is_signal ? 1 : 2;
        if (offset + 1 >= length)
            return NULL;
        size_t size = is_signal ? 1 : ies[offset + 1];
        if (offset + header + size > length)
            return NULL;
        if (ies[offset] == iei) {
            *value_length = size;
            return &ies[offset + header];
        }
        offset += header + size;
    }
    return NULL;
}

void gsm_cc_read_number(const uint8_t *value, size_t length, GSMCallNumber *number) {
    size_t count = 0;
    size_t offset = 1;

    *number = (GSMCallNumber) { 0 };
    if (!length)
        return;
    number->type = value[0] | GSM_CC_EXTENSION;
    if (!(value[0] & GSM_CC_EXTENSION)) {
        if (length < 2)
            return;
        uint8_t presentation = (value[1] >> CC_NUMBER_PRESENTATION_SHIFT) & CC_NUMBER_PRESENTATION_MASK;
        number->is_withheld = presentation != CC_NUMBER_PRESENTATION_ALLOWED;
        offset = 2;
    }
    for (size_t i = 0; i < 2 * (length - offset) && count < GSM_CALL_DIGITS_MAX; i++) {
        uint8_t digit = (value[offset + i / 2] >> (i % 2 * 4)) & 0xF;
        if (digit == CC_BCD_FILLER)
            break;
        number->digits[count++] = GSM_CC_BCD_DIGITS[digit];
    }
}

size_t gsm_cc_put_number(uint8_t *ie, GSMCcIei iei, const GSMCallNumber *number) {
    size_t count = strlen(number->digits);
    size_t length = 1 + DIV_ROUND_UP(count, 2);

    ie[0] = iei;
    if (number->is_withheld || !count) {
        uint8_t presentation = number->is_withheld ? CC_NUMBER_PRESENTATION_RESTRICTED : CC_NUMBER_NOT_AVAILABLE;
        ie[1] = 2;
        ie[2] = number->type & ~GSM_CC_EXTENSION;
        ie[3] = GSM_CC_EXTENSION | (presentation << CC_NUMBER_PRESENTATION_SHIFT) | CC_NUMBER_NETWORK_PROVIDED;
        return 4;
    }
    ie[1] = length;
    ie[2] = number->type;
    memset(&ie[3], 0xFF, length - 1);
    for (size_t i = 0; i < count; i++) {
        uint8_t digit = strchr(GSM_CC_BCD_DIGITS, number->digits[i]) - GSM_CC_BCD_DIGITS;
        ie[3 + i / 2] &= i % 2 ? (digit << 4) | CC_BCD_FILLER : (CC_BCD_FILLER << 4) | digit;
    }
    return 2 + length;
}

size_t gsm_cc_put_bearer(uint8_t *ie) {
    ie[0] = GSM_CC_IEI_BEARER_CAPABILITY;
    ie[1] = 2;
    ie[2] = GSM_CC_BEARER_FULL_RATE_ONLY | GSM_CC_BEARER_TRANSFER_SPEECH;
    ie[3] = GSM_CC_BEARER_SPEECH_VERSION_1;
    return GSM_CC_BEARER_IE_BYTES;
}

/* 24.008 10.5.4.11: octet 3a is there when octet 3 has no extension bit. */
uint8_t gsm_cc_decode_cause(const uint8_t *value, size_t length) {
    if (!length)
        return GSM_CC_CAUSE_NORMAL;
    if ((value[0] & CC_CODING_MASK) != GSM_CC_CODING_GSM)
        return GSM_CC_CAUSE_INTERWORKING;
    size_t offset = value[0] & GSM_CC_EXTENSION ? 1 : 2;
    return offset < length ? value[offset] & GSM_CC_VALUE_MASK : GSM_CC_CAUSE_NORMAL;
}

void gsm_cc_encode_cause(uint8_t ie[GSM_CC_CAUSE_BYTES], GSMCcLocation location, uint8_t cause) {
    ie[0] = GSM_CC_CAUSE_BYTES - 1;
    ie[1] = GSM_CC_EXTENSION | GSM_CC_CODING_GSM | location;
    ie[2] = GSM_CC_EXTENSION | cause;
}
