/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-tch.h"

#define GSM_SOFT_BIT_THRESHOLD 128
#define GSM_BURST_HALF_DATA_BITS 58
#define GSM_STEALING_FLAG_FIRST (GSM_BURST_HALF_DATA_BITS - 1)
#define GSM_STEALING_FLAG_SECOND GSM_BURST_HALF_DATA_BITS

#define GSM_XCCH_CODED_BITS 456

/* The page relay supplies speech in d-bit order. */
void gsm_tch_encode_bits(const uint8_t bits[GSM_FR_SPEECH_BITS], uint8_t coded[GSM_XCCH_CODED_BITS]);

#define GSM_CONV_MEMORY_MAX 6
#define GSM_CONV_OUTPUTS_MAX 5

typedef struct GSMConvCode GSMConvCode;

/**
 * GSMConvCode: a convolutional code of 45.003. Bit n of a polynomial is the coefficient of D^n.
 * @memory: the number of delays, also the number of steps that terminate the code.
 * @feedback: the denominator of a recursive code, 1 for the other codes.
 */
struct GSMConvCode {
    uint8_t memory;
    uint8_t outputs_count;
    uint8_t feedback;
    uint8_t polynomials[GSM_CONV_OUTPUTS_MAX];
};

/* 45.003 3.1.2.2: the code of the control channels and of the full rate traffic channels, G0 and G1. */
extern const GSMConvCode GSM_CONV_HALF_RATE;

/**
 * gsm_crc: the parity of @count bits, @width bits wide. 45.003 always wants a remainder of ones.
 */
uint64_t gsm_crc(const uint8_t *bits, size_t count, uint64_t polynomial, uint32_t width);

/**
 * gsm_crc_to_bits: write the @width low bits of @crc, the most significant first.
 */
void gsm_crc_to_bits(uint64_t crc, uint32_t width, uint8_t *bits);

/**
 * gsm_conv_encode: code @count bits and the termination, @outputs_count bits for each step.
 */
void gsm_conv_encode(const GSMConvCode *code, const uint8_t *input, size_t count, uint8_t *coded);

/**
 * gsm_conv_decode: find the @count bits whose code word is nearest to @soft_bits. The bits that were not transmitted
 * are GSM_SOFT_BIT_UNKNOWN.
 */
void gsm_conv_decode(const GSMConvCode *code, const uint8_t *soft_bits, size_t count, uint8_t *output);

/**
 * gsm_soft_bit_cost: how far a soft bit is from the bit @expected.
 */
uint32_t gsm_soft_bit_cost(uint8_t soft_bit, uint8_t expected);

/**
 * gsm_xcch_encode_bits: the bits c(0) to c(455) of a block of a control channel (45.003 4.1.2 and 4.1.3).
 */
void gsm_xcch_encode_bits(const uint8_t block[GSM_XCCH_BLOCK_BYTES], uint8_t coded[GSM_XCCH_CODED_BITS]);

/**
 * gsm_xcch_decode_bits: the opposite of gsm_xcch_encode_bits; return false when the parity check fails.
 */
bool gsm_xcch_decode_bits(const uint8_t coded[GSM_XCCH_CODED_BITS], uint8_t block[GSM_XCCH_BLOCK_BYTES]);

/**
 * gsm_interleaved_to_data_bit: the index in the data bits of a burst of the bit i(B, @position), the stealing flags are
 * in the middle of them.
 */
size_t gsm_interleaved_to_data_bit(size_t position);

/**
 * gsm_xcch_interleaved_position: where the bit c(@k) of a block of a control channel is (45.003 4.1.4), as the index
 * of its burst and, returned, of the data bit in that burst.
 */
size_t gsm_xcch_interleaved_position(size_t k, size_t *burst);

/**
 * gsm_tch_fs_interleave_half: put one half of the bits of a full rate block into its four bursts (45.003 3.1.3) and set
 * their stealing flags. Half 0 has the bits c(k) with k mod 8 < 4 in the even bits of the bursts, half 1 the others.
 */
void gsm_tch_fs_interleave_half(
    const uint8_t coded[GSM_XCCH_CODED_BITS],
    size_t half,
    bool is_stolen,
    uint8_t data[GSM_TCH_FS_HALF_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_fs_deinterleave_half: the opposite of gsm_tch_fs_interleave_half. The other half of @coded does not change.
 */
void gsm_tch_fs_deinterleave_half(
    const uint8_t soft_bits[GSM_TCH_FS_HALF_BURSTS][GSM_BURST_DATA_BITS],
    size_t half,
    uint8_t coded[GSM_XCCH_CODED_BITS]
);

/**
 * gsm_tch_hs_interleave_half: put one half of the bits of a half rate block into its two bursts (45.003 3.2.3) and
 * clear their stealing flags. Half 0 has the bits c(k) with an even k in the even bits of the bursts, half 1 the
 * others.
 */
void gsm_tch_hs_interleave_half(
    const uint8_t coded[GSM_TCH_HS_CODED_BITS],
    size_t half,
    uint8_t data[GSM_TCH_HS_HALF_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_hs_deinterleave_half: the opposite of gsm_tch_hs_interleave_half. The other half of @coded does not change.
 */
void gsm_tch_hs_deinterleave_half(
    const uint8_t soft_bits[GSM_TCH_HS_HALF_BURSTS][GSM_BURST_DATA_BITS],
    size_t half,
    uint8_t coded[GSM_TCH_HS_CODED_BITS]
);
