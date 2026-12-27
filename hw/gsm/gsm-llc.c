/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-llc.h"

/* 44.064 5.5: CRC-24 processed LSB first, preset to ones and sent inverted. */
#define GSM_LLC_FCS_POLYNOMIAL 0xAD85DDU
#define GSM_LLC_FCS_MASK 0xFFFFFFU

uint32_t gsm_llc_fcs(const uint8_t *data, size_t length) {
    uint32_t crc = GSM_LLC_FCS_MASK;

    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (uint32_t bit = 0; bit < 8; bit++)
            crc = (crc & 1) ? ((crc >> 1) ^ GSM_LLC_FCS_POLYNOMIAL) : (crc >> 1);
    }
    return ~crc & GSM_LLC_FCS_MASK;
}
