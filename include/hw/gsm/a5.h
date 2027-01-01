/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#define GSM_A5_BURST_BITS 114
#define GSM_KC_BYTES 8

typedef enum GSMA5Algorithm GSMA5Algorithm;

/* 43.020: the A5 algorithms, numbered as their names; Ciphering Mode Command codes A5/n as n - 1 (44.018 10.5.2.9). */
enum GSMA5Algorithm {
    GSM_A5_1 = 1,
    GSM_A5_3 = 3,
};

/**
 * gsm_a5_keystream: store the 114-bit keystreams of the 22-bit COUNT @count
 * (gsm_frame_number_to_count) for the downlink and the uplink burst, one bit
 * per byte, under the 64-bit key @kc as the SIM returns it (43.020, 55.216).
 */
void gsm_a5_keystream(
    GSMA5Algorithm algorithm,
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t count,
    uint8_t downlink[GSM_A5_BURST_BITS],
    uint8_t uplink[GSM_A5_BURST_BITS]
);
