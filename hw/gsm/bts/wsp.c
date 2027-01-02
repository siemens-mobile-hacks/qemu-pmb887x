/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/bts/bts.h"

/* WAP-230 8.1.2 and 8.4.1.2. */
#define UINTVAR_MORE 0x80
#define UINTVAR_BYTES_MAX 5
#define SHORT_INTEGER 0x80
#define SHORT_LENGTH_MAX 30
#define LENGTH_QUOTE 31

/* 8.1.2: returns the octets read, 0 when they are not a uintvar. */
static size_t wsp_decode_uintvar(const uint8_t *data, size_t length, uint32_t *value) {
    *value = 0;
    for (size_t i = 0; i < MIN(length, UINTVAR_BYTES_MAX); i++) {
        *value = (*value << 7) | (data[i] & ~UINTVAR_MORE);
        if (!(data[i] & UINTVAR_MORE))
            return i + 1;
    }
    return 0;
}

size_t gsm_bts_wsp_get_value_length(const uint8_t *data, size_t length) {
    uint32_t value_length;

    if (length == 0)
        return 0;
    if (data[0] & SHORT_INTEGER)
        return 1;
    if (data[0] <= SHORT_LENGTH_MAX)
        return 1 + data[0] <= length ? 1 + data[0] : 0;
    if (data[0] == LENGTH_QUOTE) {
        size_t prefix = wsp_decode_uintvar(&data[1], length - 1, &value_length);
        return prefix > 0 && value_length <= length - 1 - prefix ? 1 + prefix + value_length : 0;
    }
    const uint8_t *end = memchr(data, 0, length);
    return end ? end - data + 1 : 0;
}

const uint8_t *gsm_bts_wsp_get_contents(const uint8_t *value, size_t *length) {
    uint32_t contents_length;
    size_t prefix = 1;

    if (*length > 1 && value[0] == LENGTH_QUOTE)
        prefix += wsp_decode_uintvar(&value[1], *length - 1, &contents_length);
    *length -= prefix;
    return &value[prefix];
}
