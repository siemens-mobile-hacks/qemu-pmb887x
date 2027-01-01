/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/a5.h"

/* 44.064 5.5: the frame check sequence closes every LLC frame, least significant octet first. */
#define GSM_LLC_FCS_BYTES 3

typedef enum GSMLlcAlgorithm GSMLlcAlgorithm;

/* 24.008 10.5.5.3: the ciphering algorithms. */
enum GSMLlcAlgorithm {
    GSM_LLC_NO_CIPHERING = 0,
    GSM_LLC_GEA1 = 1,
    GSM_LLC_GEA2 = 2,
    GSM_LLC_GEA3 = 3,
};

/**
 * gsm_llc_fcs: the 24-bit frame check sequence of 44.064 5.5 over @length octets of @data.
 */
uint32_t gsm_llc_fcs(const uint8_t *data, size_t length);

/**
 * gsm_llc_cipher_ui: cipher or decipher the information field and the FCS of a UI frame, @length octets of @data, with
 * the input of 44.064 A.2.1 made of @iov_ui, @sapi and @count, the N(U) of the frame plus the overflow counter.
 */
void gsm_llc_cipher_ui(
    GSMLlcAlgorithm algorithm,
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t iov_ui,
    uint8_t sapi,
    uint32_t count,
    bool is_downlink,
    uint8_t *data,
    size_t length
);

/**
 * gsm_llc_receive_count: the N(U) @nu of a received UI frame plus its overflow counter, the closest value to @last,
 * the count of the latest valid frame.
 */
uint32_t gsm_llc_receive_count(uint32_t last, uint16_t nu);
