/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-coding.h"

/*
 * The blocks of a traffic channel are interleaved diagonally: a block shares its bursts with the blocks before and
 * after it. The encoders write only the bits of their own block, and the decoders ignore the others.
 */
#define GSM_TCH_FS_HALF_BURSTS (GSM_TCH_BLOCK_BURSTS / 2)
#define GSM_TCH_HS_BLOCK_BURSTS 4
#define GSM_TCH_HS_HALF_BURSTS (GSM_TCH_HS_BLOCK_BURSTS / 2)
#define GSM_FACCH_HS_BLOCK_BURSTS 6
#define GSM_TCH_DATA_BLOCK_BURSTS 22
#define GSM_TCH_HS_CODED_BITS 228

#define GSM_FR_SPEECH_BITS 260
#define GSM_EFR_SPEECH_BITS 244
#define GSM_HR_SPEECH_BITS 112
#define GSM_TCH_F96_DATA_BITS 240
#define GSM_TCH_F144_DATA_BITS 290

/**
 * gsm_tch_fr_encode: code the bits b1 to b260 (46.010) of a full rate speech frame like a TCH/FS block (45.003 3.1)
 * into its half of the data bits of eight bursts. The other half, of the blocks before and after it, stays as it is.
 */
void gsm_tch_fr_encode(
    const uint8_t speech[GSM_FR_SPEECH_BITS],
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_fr_decode: decode the TCH/FS block in the soft data bits of eight bursts into the bits b1 to b260 of
 * @speech; return false when the parity check fails, @speech is then the best guess.
 */
bool gsm_tch_fr_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t speech[GSM_FR_SPEECH_BITS]
);

/**
 * gsm_tch_efr_encode: the same as gsm_tch_fr_encode for the bits s(1) to s(244) (46.060) of an enhanced full rate
 * speech frame, coded like a TCH/EFS block.
 */
void gsm_tch_efr_encode(
    const uint8_t speech[GSM_EFR_SPEECH_BITS],
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_efr_decode: the same as gsm_tch_fr_decode for a TCH/EFS block.
 */
bool gsm_tch_efr_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t speech[GSM_EFR_SPEECH_BITS]
);

/**
 * gsm_facch_decode: decode the FACCH/F block in the soft data bits of eight bursts; return false when the parity
 * check fails.
 */
bool gsm_facch_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);

/**
 * gsm_tch_is_stolen: whether the stealing flags of the eight bursts of a block say that it is a FACCH/F block.
 */
bool gsm_tch_is_stolen(const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]);

/**
 * gsm_tch_fr_count_sid_errors: how many bits of a full rate speech frame differ from the SID code word (46.012 5.3).
 */
size_t gsm_tch_fr_count_sid_errors(const uint8_t speech[GSM_FR_SPEECH_BITS]);

/**
 * gsm_tch_efr_count_sid_errors: the same for an enhanced full rate speech frame (46.062 5.3).
 */
size_t gsm_tch_efr_count_sid_errors(const uint8_t speech[GSM_EFR_SPEECH_BITS]);

/**
 * gsm_tch_hs_encode: code a half rate speech frame, whose parameters are in the order of 46.020 with the most
 * significant bit first, like a TCH/HS block (45.003 3.2).
 */
void gsm_tch_hs_encode(
    const uint8_t speech[GSM_HR_SPEECH_BITS],
    uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_hs_decode: the opposite of gsm_tch_hs_encode; return false when the parity check fails, @speech is then the
 * best guess.
 */
bool gsm_tch_hs_decode(
    const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t speech[GSM_HR_SPEECH_BITS]
);

/**
 * gsm_tch_hs_is_stolen: whether a FACCH/H block has taken the bits of a half rate block.
 */
bool gsm_tch_hs_is_stolen(const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]);

/**
 * gsm_tch_hs_count_sid_bits: count the bits of the SID code word (46.022 5.3) that are set in a half rate speech
 * frame, up to 62 in class 1 and up to 79 in total.
 */
void gsm_tch_hs_count_sid_bits(
    const uint8_t speech[GSM_HR_SPEECH_BITS],
    size_t *class_1_bits,
    size_t *all_bits
);

/**
 * gsm_facch_hs_encode: code the 23-byte L2 block @block like a FACCH/H block (45.003 4.3), which takes the place of two
 * half rate blocks, and set its stealing flags.
 */
void gsm_facch_hs_encode(
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t data[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_facch_hs_decode: the opposite of gsm_facch_hs_encode; return false when the parity check fails.
 */
bool gsm_facch_hs_decode(
    const uint8_t soft_bits[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);

/**
 * gsm_facch_hs_is_present: whether the stealing flags of six bursts say that they are a whole FACCH/H block.
 */
bool gsm_facch_hs_is_present(const uint8_t soft_bits[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]);

/**
 * gsm_tch_data_encode: code a block of a data channel, TCH/F9.6 (45.003 3.3) with 240 bits or TCH/F14.4 (45.003 3.8)
 * with 290. The bits that the stealing flags in @data give to a FACCH do not change.
 */
void gsm_tch_data_encode(
    const uint8_t *bits,
    size_t bits_count,
    uint8_t data[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_data_decode: the opposite of gsm_tch_data_encode. A data block has no parity.
 */
void gsm_tch_data_decode(
    const uint8_t soft_bits[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    size_t bits_count,
    uint8_t *bits
);
