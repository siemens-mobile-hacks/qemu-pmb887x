/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-tch.h"

#include "gsm-coding-internal.h"

/* 45.003 3.1: the full rate traffic channel. The class 1 bits are d(0) to d(181), their parity covers the first 50. */
#define GSM_TCH_CLASS_1A_BITS 50
#define GSM_TCH_CLASS_1_BITS 182
#define GSM_TCH_CLASS_2_BITS (GSM_FR_SPEECH_BITS - GSM_TCH_CLASS_1_BITS)
#define GSM_TCH_PARITY_BITS 3
#define GSM_TCH_POLYNOMIAL 0x3
#define GSM_TCH_UNCODED_BITS (GSM_TCH_CLASS_1_BITS + GSM_TCH_PARITY_BITS)
#define GSM_TCH_TAIL_BITS 4
#define GSM_TCH_CODED_BITS (2 * (GSM_TCH_UNCODED_BITS + GSM_TCH_TAIL_BITS))
#define GSM_EFR_PROTECTED_BITS 65
#define GSM_EFR_PARITY_BITS 8
#define GSM_EFR_PARITY_POSITION (GSM_FR_SPEECH_BITS - GSM_EFR_PARITY_BITS)
#define GSM_EFR_POLYNOMIAL 0x1D
#define GSM_EFR_PARITY_INVERSION 0xFF
#define GSM_EFR_REPETITIONS 2

/* 46.010 1.7: the RPE pulses come last in each of the four subframes. Those of class 1 are zero in a SID frame. */
#define GSM_FR_SUBFRAMES_START 36
#define GSM_FR_SUBFRAME_BITS 56
#define GSM_FR_PULSES_START 17

/* 45.003 3.2: the half rate traffic channel. The class 1 bits are d(0) to d(94), their parity covers the last 22. */
#define GSM_HS_CLASS_1_BITS 95
#define GSM_HS_CLASS_2_BITS (GSM_HR_SPEECH_BITS - GSM_HS_CLASS_1_BITS)
#define GSM_HS_PROTECTED_START 73
#define GSM_HS_UNCODED_BITS (GSM_HS_CLASS_1_BITS + GSM_TCH_PARITY_BITS)
#define GSM_HS_TAIL_BITS 6
#define GSM_HS_CODE_WORD_BITS (3 * (GSM_HS_UNCODED_BITS + GSM_HS_TAIL_BITS))
#define GSM_HS_CLASS_1_CODED_BITS (GSM_TCH_HS_CODED_BITS - GSM_HS_CLASS_2_BITS)
#define GSM_HS_INTERLEAVE_COLUMNS 57
/* 46.020: the mode of a frame, zero if it is unvoiced. */
#define GSM_HR_MODE_POSITION 34
/* 46.022 5.3: all bits after the first 33 are one in a SID frame. */
#define GSM_HR_SID_POSITION 33

/* 45.003 3.3 and 3.8: the data channels. */
#define GSM_TCH_DATA_CODE_WORD_BITS_MAX (2 * (GSM_TCH_F144_DATA_BITS + GSM_TCH_TAIL_BITS))
#define GSM_TCH_DATA_INTERLEAVE_COLUMNS 19
#define GSM_TCH_DATA_INTERLEAVE_ROWS 6

/* 45.003 4.3.5: each of the two stealing flags is set in four of the six bursts of a FACCH/H block. */
#define GSM_FACCH_HS_FLAG_BURSTS 4
#define GSM_FACCH_HS_FLAGS (2 * GSM_FACCH_HS_FLAG_BURSTS)

typedef bool GSMIsPuncturedFunc(size_t k);

/* 45.003 table 2: where each bit d(k) is in the frame of the full rate speech coder. */
static const uint16_t GSM_FR_BIT_ORDER[GSM_FR_SPEECH_BITS] = {
    5, 52, 108, 164, 220, 4, 11, 16, 3, 10, 15, 21, 42, 98, 154, 210, 51, 107, 163, 219, 9, 25, 29, 41, 97, 153,
    209, 40, 96, 152, 208, 39, 95, 151, 207, 38, 94, 150, 206, 50, 106, 162, 218, 2, 20, 32, 37, 93, 149, 205, 24,
    28, 44, 100, 156, 212, 36, 92, 148, 204, 46, 102, 158, 214, 1, 8, 14, 35, 19, 23, 31, 43, 99, 155, 211, 49, 105,
    161, 217, 55, 58, 61, 64, 67, 70, 73, 76, 79, 82, 85, 88, 91, 111, 114, 117, 120, 123, 126, 129, 132, 135, 138,
    141, 144, 147, 167, 170, 173, 176, 179, 182, 185, 188, 191, 194, 197, 200, 203, 223, 226, 229, 232, 235, 238,
    241, 244, 247, 250, 253, 256, 259, 45, 101, 157, 213, 48, 104, 160, 216, 54, 57, 60, 63, 66, 69, 72, 75, 78, 81,
    84, 87, 90, 110, 113, 116, 119, 122, 125, 128, 131, 134, 137, 140, 143, 146, 166, 169, 172, 175, 178, 181, 184,
    187, 190, 193, 196, 199, 202, 222, 225, 228, 231, 234, 237, 240, 243, 246, 249, 252, 255, 258, 0, 7, 13, 27, 30,
    34, 33, 12, 18, 17, 22, 47, 103, 159, 215, 53, 56, 59, 62, 65, 68, 71, 74, 77, 80, 83, 86, 89, 109, 112, 115,
    118, 121, 124, 127, 130, 133, 136, 139, 142, 145, 165, 168, 171, 174, 177, 180, 183, 186, 189, 192, 195, 198,
    201, 221, 224, 227, 230, 233, 236, 239, 242, 245, 248, 251, 254, 257, 6, 26,
};
/* 45.003 table 6: where each bit d(k) is in the preliminary coded bits w(1) to w(260), counted from 0. */
static const uint16_t GSM_EFR_BIT_ORDER[GSM_FR_SPEECH_BITS] = {
    38, 39, 40, 41, 42, 43, 145, 146, 147, 148, 149, 150, 93, 94, 200, 201, 47, 88, 99, 140, 44, 151, 95, 202, 1, 2,
    7, 9, 17, 18, 23, 45, 46, 152, 153, 96, 203, 3, 4, 10, 11, 15, 8, 5, 6, 12, 16, 19, 97, 204, 0, 13, 14, 20, 24,
    25, 27, 154, 206, 195, 247, 89, 141, 196, 248, 252, 253, 254, 255, 256, 257, 258, 259, 48, 100, 155, 207, 21,
    22, 26, 28, 51, 55, 59, 63, 67, 103, 107, 111, 115, 119, 158, 162, 166, 170, 174, 210, 214, 218, 222, 226, 90,
    142, 197, 249, 49, 101, 156, 208, 29, 30, 31, 32, 33, 34, 35, 98, 205, 52, 56, 60, 64, 68, 104, 108, 112, 116,
    120, 159, 163, 167, 171, 175, 211, 215, 219, 223, 227, 53, 57, 61, 65, 105, 109, 113, 117, 160, 164, 168, 172,
    212, 220, 224, 91, 143, 198, 250, 50, 102, 157, 209, 92, 144, 199, 251, 54, 58, 62, 66, 106, 110, 114, 118, 161,
    165, 169, 173, 213, 221, 225, 36, 37, 69, 71, 72, 121, 123, 124, 176, 178, 179, 228, 230, 231, 216, 217, 70,
    122, 177, 229, 73, 76, 79, 82, 85, 125, 128, 131, 134, 137, 180, 183, 186, 189, 192, 232, 235, 238, 241, 244,
    74, 77, 80, 83, 86, 126, 129, 132, 135, 138, 181, 184, 187, 190, 193, 233, 236, 239, 242, 245, 75, 78, 81, 84,
    87, 127, 130, 133, 136, 139, 182, 185, 188, 191, 194, 234, 237, 240, 243, 246,
};
/* 45.003 3.1.1.1: the bits s(1) to s(244) under the parity of the enhanced full rate speech, counted from 0. */
static const uint8_t GSM_EFR_PROTECTED_BIT_ORDER[GSM_EFR_PROTECTED_BITS] = {
    38, 39, 40, 41, 42, 43, 47, 86, 44, 1, 2, 7, 9, 17, 18, 23, 45, 46, 141, 142, 143, 144, 145, 146, 91, 92, 194,
    195, 97, 136, 147, 93, 196, 148, 149, 94, 197, 3, 4, 10, 11, 15, 8, 5, 6, 12, 16, 19, 95, 198, 0, 13, 14, 20,
    24, 25, 27, 150, 200, 189, 239, 87, 137, 190, 240,
};
/* 45.003 3.1.1.2: the bits s(70), s(120), s(173) and s(223) are repeated twice, each after the bit that follows it. */
static const uint8_t GSM_EFR_REPEATED_BITS[] = { 69, 119, 172, 222 };
/* 46.062 table 1: the bits s(1) to s(244) that are one in a SID frame, counted from 0. */
static const uint8_t GSM_EFR_SID_BITS[] = {
    45, 46, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 94, 95, 96, 98, 99, 100,
    101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 148, 149, 150, 151, 152,
    153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 196, 197, 198, 199,
    200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221,
};
/* 45.003 table 3a and 3b: where each bit d(k) is in the frame of the half rate speech coder. */
static const uint8_t GSM_HR_UNVOICED_BIT_ORDER[GSM_HR_SPEECH_BITS] = {
    3, 25, 52, 71, 90, 109, 15, 19, 20, 21, 22, 23, 26, 27, 28, 29, 30, 31, 61, 62, 63, 64, 65, 66, 67, 68, 74, 75, 76,
    77, 78, 79, 80, 81, 82, 83, 84, 32, 4, 33, 60, 59, 58, 57, 56, 55, 49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38,
    37, 36, 111, 92, 73, 54, 24, 110, 91, 72, 53, 14, 13, 12, 11, 10, 108, 89, 70, 51, 18, 17, 16, 107, 88, 69, 50, 9,
    8, 7, 6, 2, 5, 1, 0, 35, 34, 106, 105, 104, 103, 102, 101, 100, 99, 98, 97, 96, 95, 94, 93, 87, 86, 85,
};
static const uint8_t GSM_HR_VOICED_BIT_ORDER[GSM_HR_SPEECH_BITS] = {
    13, 14, 18, 19, 20, 53, 71, 89, 107, 54, 72, 90, 108, 55, 73, 91, 109, 44, 45, 46, 47, 48, 49, 50, 51, 52, 62, 63,
    64, 65, 68, 69, 70, 80, 66, 67, 56, 74, 92, 110, 57, 75, 93, 111, 33, 24, 32, 97, 31, 23, 96, 79, 61, 43, 95, 78,
    60, 42, 30, 29, 28, 22, 27, 26, 21, 4, 25, 15, 94, 77, 59, 41, 3, 76, 58, 40, 39, 17, 16, 12, 11, 10, 9, 2, 38, 37,
    36, 8, 7, 6, 5, 1, 0, 35, 34, 106, 105, 104, 103, 102, 101, 100, 99, 98, 88, 87, 86, 85, 84, 83, 82, 81,
};
/*
 * 45.003 table 4: the bits c(k) with an even k in the even positions of the first two bursts. The bit after each of
 * them is in the next position, two bursts later.
 */
static const uint8_t GSM_HS_INTERLEAVED_BITS[GSM_TCH_HS_HALF_BURSTS][GSM_HS_INTERLEAVE_COLUMNS] = {
    {
        0, 38, 76, 114, 152, 190, 18, 56, 94, 132, 170, 208, 8, 46, 84, 122, 160, 198, 28, 66, 104, 142, 180, 218, 4,
        42, 80, 118, 156, 194, 22, 60, 98, 136, 174, 212, 12, 50, 88, 126, 164, 202, 34, 72, 110, 148, 186, 224, 16,
        54, 92, 130, 168, 206, 36, 74, 112,
    },
    {
        150, 188, 226, 14, 52, 90, 128, 166, 204, 32, 70, 108, 146, 184, 222, 10, 48, 86, 124, 162, 200, 30, 68, 106,
        144, 182, 220, 6, 44, 82, 120, 158, 196, 24, 62, 100, 138, 176, 214, 2, 40, 78, 116, 154, 192, 26, 64, 102,
        140, 178, 216, 20, 58, 96, 134, 172, 210,
    },
};

/* 45.003 3.2.2.3: G4, G5 and G6. */
static const GSMConvCode GSM_CONV_HS = {
    .memory = GSM_HS_TAIL_BITS, .outputs_count = 3, .feedback = 0x01, .polynomials = { 0x6D, 0x53, 0x5F },
};

/* 45.003 3.1.4: the first half of a block has the even bits of its bursts and the second half the odd ones. */
static size_t gsm_tch_stealing_flag(size_t half) {
    return half == 0 ? GSM_STEALING_FLAG_SECOND : GSM_STEALING_FLAG_FIRST;
}

void gsm_tch_fs_interleave_half(
    const uint8_t coded[GSM_XCCH_CODED_BITS],
    size_t half,
    bool is_stolen,
    uint8_t data[GSM_TCH_FS_HALF_BURSTS][GSM_BURST_DATA_BITS]
) {
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_xcch_interleaved_position(k, &burst);

        if (k % GSM_TCH_BLOCK_BURSTS / GSM_TCH_FS_HALF_BURSTS == half)
            data[burst][bit] = coded[k];
    }
    for (size_t burst = 0; burst < GSM_TCH_FS_HALF_BURSTS; burst++)
        data[burst][gsm_tch_stealing_flag(half)] = is_stolen;
}

void gsm_tch_fs_deinterleave_half(
    const uint8_t soft_bits[GSM_TCH_FS_HALF_BURSTS][GSM_BURST_DATA_BITS],
    size_t half,
    uint8_t coded[GSM_XCCH_CODED_BITS]
) {
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_xcch_interleaved_position(k, &burst);

        if (k % GSM_TCH_BLOCK_BURSTS / GSM_TCH_FS_HALF_BURSTS == half)
            coded[k] = soft_bits[burst][bit];
    }
}

void gsm_tch_hs_interleave_half(
    const uint8_t coded[GSM_TCH_HS_CODED_BITS],
    size_t half,
    uint8_t data[GSM_TCH_HS_HALF_BURSTS][GSM_BURST_DATA_BITS]
) {
    for (size_t burst = 0; burst < GSM_TCH_HS_HALF_BURSTS; burst++) {
        for (size_t column = 0; column < GSM_HS_INTERLEAVE_COLUMNS; column++) {
            size_t bit = gsm_interleaved_to_data_bit(2 * column + half);

            data[burst][bit] = coded[GSM_HS_INTERLEAVED_BITS[burst][column] + half];
        }
        data[burst][gsm_tch_stealing_flag(half)] = 0;
    }
}

void gsm_tch_hs_deinterleave_half(
    const uint8_t soft_bits[GSM_TCH_HS_HALF_BURSTS][GSM_BURST_DATA_BITS],
    size_t half,
    uint8_t coded[GSM_TCH_HS_CODED_BITS]
) {
    for (size_t burst = 0; burst < GSM_TCH_HS_HALF_BURSTS; burst++) {
        for (size_t column = 0; column < GSM_HS_INTERLEAVE_COLUMNS; column++) {
            size_t bit = gsm_interleaved_to_data_bit(2 * column + half);

            coded[GSM_HS_INTERLEAVED_BITS[burst][column] + half] = soft_bits[burst][bit];
        }
    }
}

/* 45.003 3.1.1.3: w(1) to w(252), the speech bits with the copies of the repeated ones. */
static void gsm_efr_repeat_bits(const uint8_t speech[GSM_EFR_SPEECH_BITS], uint8_t *coded) {
    size_t position = 0;
    size_t count = 0;

    for (size_t i = 0; i < ARRAY_SIZE(GSM_EFR_REPEATED_BITS); i++) {
        size_t repeated = GSM_EFR_REPEATED_BITS[i];
        size_t end = repeated + 2;

        memcpy(&coded[count], &speech[position], end - position);
        count += end - position;
        position = end;
        memset(&coded[count], speech[repeated], GSM_EFR_REPETITIONS);
        count += GSM_EFR_REPETITIONS;
    }
    memcpy(&coded[count], &speech[position], GSM_EFR_SPEECH_BITS - position);
}

static void gsm_efr_drop_repetitions(const uint8_t *coded, uint8_t speech[GSM_EFR_SPEECH_BITS]) {
    size_t position = 0;

    for (size_t i = 0; i < ARRAY_SIZE(GSM_EFR_REPEATED_BITS); i++) {
        size_t end = GSM_EFR_REPEATED_BITS[i] + 2;

        memcpy(&speech[position], &coded[position + i * GSM_EFR_REPETITIONS], end - position);
        position = end;
    }
    memcpy(&speech[position], &coded[position + ARRAY_SIZE(GSM_EFR_REPEATED_BITS) * GSM_EFR_REPETITIONS],
        GSM_EFR_SPEECH_BITS - position);
}

static void gsm_efr_parity(const uint8_t speech[GSM_EFR_SPEECH_BITS], uint8_t parity[GSM_EFR_PARITY_BITS]) {
    uint8_t bits[GSM_EFR_PROTECTED_BITS];

    for (size_t i = 0; i < GSM_EFR_PROTECTED_BITS; i++)
        bits[i] = speech[GSM_EFR_PROTECTED_BIT_ORDER[i]];
    gsm_crc_to_bits(gsm_crc(bits, GSM_EFR_PROTECTED_BITS, GSM_EFR_POLYNOMIAL, GSM_EFR_PARITY_BITS) ^
        GSM_EFR_PARITY_INVERSION, GSM_EFR_PARITY_BITS, parity);
}

/* 45.003 3.1.2: the bits d(0) to d(259) of a frame as coded bits. */
static void gsm_tch_encode_bits(const uint8_t bits[GSM_FR_SPEECH_BITS], uint8_t coded[GSM_XCCH_CODED_BITS]) {
    uint8_t uncoded[GSM_TCH_UNCODED_BITS];

    for (size_t k = 0; k < GSM_TCH_CLASS_1_BITS / 2; k++) {
        uncoded[k] = bits[2 * k];
        uncoded[GSM_TCH_UNCODED_BITS - 1 - k] = bits[2 * k + 1];
    }
    gsm_crc_to_bits(gsm_crc(bits, GSM_TCH_CLASS_1A_BITS, GSM_TCH_POLYNOMIAL, GSM_TCH_PARITY_BITS),
        GSM_TCH_PARITY_BITS, &uncoded[GSM_TCH_CLASS_1_BITS / 2]);
    gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, GSM_TCH_UNCODED_BITS, coded);
    memcpy(&coded[GSM_TCH_CODED_BITS], &bits[GSM_TCH_CLASS_1_BITS], GSM_TCH_CLASS_2_BITS);
}

static bool gsm_tch_decode_bits(const uint8_t coded[GSM_XCCH_CODED_BITS], uint8_t bits[GSM_FR_SPEECH_BITS]) {
    uint8_t uncoded[GSM_TCH_UNCODED_BITS];
    uint8_t parity[GSM_TCH_PARITY_BITS];

    gsm_conv_decode(&GSM_CONV_HALF_RATE, coded, GSM_TCH_UNCODED_BITS, uncoded);
    for (size_t k = 0; k < GSM_TCH_CLASS_1_BITS / 2; k++) {
        bits[2 * k] = uncoded[k];
        bits[2 * k + 1] = uncoded[GSM_TCH_UNCODED_BITS - 1 - k];
    }
    for (size_t k = 0; k < GSM_TCH_CLASS_2_BITS; k++)
        bits[GSM_TCH_CLASS_1_BITS + k] = coded[GSM_TCH_CODED_BITS + k] >= GSM_SOFT_BIT_THRESHOLD;
    gsm_crc_to_bits(gsm_crc(bits, GSM_TCH_CLASS_1A_BITS, GSM_TCH_POLYNOMIAL, GSM_TCH_PARITY_BITS),
        GSM_TCH_PARITY_BITS, parity);
    return memcmp(parity, &uncoded[GSM_TCH_CLASS_1_BITS / 2], sizeof(parity)) == 0;
}

void gsm_tch_fr_encode(
    const uint8_t speech[GSM_FR_SPEECH_BITS],
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t bits[GSM_FR_SPEECH_BITS];
    uint8_t coded[GSM_XCCH_CODED_BITS];

    for (size_t k = 0; k < GSM_FR_SPEECH_BITS; k++)
        bits[k] = speech[GSM_FR_BIT_ORDER[k]];
    gsm_tch_encode_bits(bits, coded);
    gsm_tch_fs_interleave_half(coded, 0, false, data);
    gsm_tch_fs_interleave_half(coded, 1, false, &data[GSM_TCH_FS_HALF_BURSTS]);
}

bool gsm_tch_fr_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t speech[GSM_FR_SPEECH_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];
    uint8_t bits[GSM_FR_SPEECH_BITS];

    gsm_tch_fs_deinterleave_half(soft_bits, 0, coded);
    gsm_tch_fs_deinterleave_half(&soft_bits[GSM_TCH_FS_HALF_BURSTS], 1, coded);

    bool is_valid = gsm_tch_decode_bits(coded, bits);

    for (size_t k = 0; k < GSM_FR_SPEECH_BITS; k++)
        speech[GSM_FR_BIT_ORDER[k]] = bits[k];
    return is_valid;
}

void gsm_tch_efr_encode(
    const uint8_t speech[GSM_EFR_SPEECH_BITS],
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t preliminary[GSM_FR_SPEECH_BITS];
    uint8_t bits[GSM_FR_SPEECH_BITS];
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_efr_repeat_bits(speech, preliminary);
    gsm_efr_parity(speech, &preliminary[GSM_EFR_PARITY_POSITION]);
    for (size_t k = 0; k < GSM_FR_SPEECH_BITS; k++)
        bits[k] = preliminary[GSM_EFR_BIT_ORDER[k]];
    gsm_tch_encode_bits(bits, coded);
    gsm_tch_fs_interleave_half(coded, 0, false, data);
    gsm_tch_fs_interleave_half(coded, 1, false, &data[GSM_TCH_FS_HALF_BURSTS]);
}

bool gsm_tch_efr_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t speech[GSM_EFR_SPEECH_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];
    uint8_t bits[GSM_FR_SPEECH_BITS];
    uint8_t preliminary[GSM_FR_SPEECH_BITS];
    uint8_t parity[GSM_EFR_PARITY_BITS];

    gsm_tch_fs_deinterleave_half(soft_bits, 0, coded);
    gsm_tch_fs_deinterleave_half(&soft_bits[GSM_TCH_FS_HALF_BURSTS], 1, coded);

    bool is_valid = gsm_tch_decode_bits(coded, bits);

    for (size_t k = 0; k < GSM_FR_SPEECH_BITS; k++)
        preliminary[GSM_EFR_BIT_ORDER[k]] = bits[k];
    gsm_efr_drop_repetitions(preliminary, speech);
    gsm_efr_parity(speech, parity);
    return is_valid && memcmp(parity, &preliminary[GSM_EFR_PARITY_POSITION], sizeof(parity)) == 0;
}

bool gsm_facch_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_tch_fs_deinterleave_half(soft_bits, 0, coded);
    gsm_tch_fs_deinterleave_half(&soft_bits[GSM_TCH_FS_HALF_BURSTS], 1, coded);
    return gsm_xcch_decode_bits(coded, block);
}

bool gsm_tch_is_stolen(const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    uint32_t sum = 0;

    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++)
        sum += soft_bits[burst][gsm_tch_stealing_flag(burst / GSM_TCH_FS_HALF_BURSTS)];
    return sum >= GSM_TCH_BLOCK_BURSTS * GSM_SOFT_BIT_THRESHOLD;
}

size_t gsm_tch_fr_count_sid_errors(const uint8_t speech[GSM_FR_SPEECH_BITS]) {
    size_t errors = 0;

    for (size_t k = 0; k < GSM_TCH_CLASS_1_BITS; k++) {
        size_t position = GSM_FR_BIT_ORDER[k];

        if (position < GSM_FR_SUBFRAMES_START)
            continue;
        if ((position - GSM_FR_SUBFRAMES_START) % GSM_FR_SUBFRAME_BITS >= GSM_FR_PULSES_START)
            errors += speech[position];
    }
    return errors;
}

size_t gsm_tch_efr_count_sid_errors(const uint8_t speech[GSM_EFR_SPEECH_BITS]) {
    size_t errors = 0;

    for (size_t i = 0; i < ARRAY_SIZE(GSM_EFR_SID_BITS); i++)
        errors += !speech[GSM_EFR_SID_BITS[i]];
    return errors;
}

/* 45.003 3.2.2.3: the bits that are not transmitted. All bits that code the parity are. */
static bool gsm_tch_hs_is_punctured(size_t k) {
    size_t step = k / 3;

    return k % 3 == 1 && (step < GSM_HS_CLASS_1_BITS || step >= GSM_HS_UNCODED_BITS);
}

static void gsm_puncture(const uint8_t *code_word, size_t count, GSMIsPuncturedFunc *is_punctured, uint8_t *coded) {
    for (size_t k = 0; k < count; k++) {
        if (!is_punctured(k))
            *coded++ = code_word[k];
    }
}

static void gsm_depuncture(const uint8_t *coded, GSMIsPuncturedFunc *is_punctured, uint8_t *code_word, size_t count) {
    for (size_t k = 0; k < count; k++)
        code_word[k] = is_punctured(k) ? GSM_SOFT_BIT_UNKNOWN : *coded++;
}

static const uint8_t *gsm_hr_bit_order(bool is_voiced) {
    return is_voiced ? GSM_HR_VOICED_BIT_ORDER : GSM_HR_UNVOICED_BIT_ORDER;
}

void gsm_tch_hs_encode(
    const uint8_t speech[GSM_HR_SPEECH_BITS],
    uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    bool is_voiced = speech[GSM_HR_MODE_POSITION] || speech[GSM_HR_MODE_POSITION + 1];
    const uint8_t *order = gsm_hr_bit_order(is_voiced);
    uint8_t uncoded[GSM_HS_UNCODED_BITS];
    uint8_t code_word[GSM_HS_CODE_WORD_BITS];
    uint8_t coded[GSM_TCH_HS_CODED_BITS];

    for (size_t k = 0; k < GSM_HS_CLASS_1_BITS; k++)
        uncoded[k] = speech[order[k]];
    gsm_crc_to_bits(gsm_crc(&uncoded[GSM_HS_PROTECTED_START], GSM_HS_CLASS_1_BITS - GSM_HS_PROTECTED_START,
        GSM_TCH_POLYNOMIAL, GSM_TCH_PARITY_BITS), GSM_TCH_PARITY_BITS, &uncoded[GSM_HS_CLASS_1_BITS]);
    gsm_conv_encode(&GSM_CONV_HS, uncoded, GSM_HS_UNCODED_BITS, code_word);
    gsm_puncture(code_word, GSM_HS_CODE_WORD_BITS, gsm_tch_hs_is_punctured, coded);
    for (size_t k = 0; k < GSM_HS_CLASS_2_BITS; k++)
        coded[GSM_HS_CLASS_1_CODED_BITS + k] = speech[order[GSM_HS_CLASS_1_BITS + k]];

    gsm_tch_hs_interleave_half(coded, 0, data);
    gsm_tch_hs_interleave_half(coded, 1, &data[GSM_TCH_HS_HALF_BURSTS]);
}

/* The mode is in the last class 1 bits in both orders. */
bool gsm_tch_hs_decode(
    const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t speech[GSM_HR_SPEECH_BITS]
) {
    uint8_t coded[GSM_TCH_HS_CODED_BITS];
    uint8_t code_word[GSM_HS_CODE_WORD_BITS];
    uint8_t uncoded[GSM_HS_UNCODED_BITS];
    uint8_t parity[GSM_TCH_PARITY_BITS];

    gsm_tch_hs_deinterleave_half(soft_bits, 0, coded);
    gsm_tch_hs_deinterleave_half(&soft_bits[GSM_TCH_HS_HALF_BURSTS], 1, coded);
    gsm_depuncture(coded, gsm_tch_hs_is_punctured, code_word, GSM_HS_CODE_WORD_BITS);
    gsm_conv_decode(&GSM_CONV_HS, code_word, GSM_HS_UNCODED_BITS, uncoded);

    const uint8_t *order = gsm_hr_bit_order(uncoded[GSM_HS_CLASS_1_BITS - 1] || uncoded[GSM_HS_CLASS_1_BITS - 2]);

    for (size_t k = 0; k < GSM_HS_CLASS_1_BITS; k++)
        speech[order[k]] = uncoded[k];
    for (size_t k = 0; k < GSM_HS_CLASS_2_BITS; k++)
        speech[order[GSM_HS_CLASS_1_BITS + k]] = coded[GSM_HS_CLASS_1_CODED_BITS + k] >= GSM_SOFT_BIT_THRESHOLD;
    gsm_crc_to_bits(gsm_crc(&uncoded[GSM_HS_PROTECTED_START], GSM_HS_CLASS_1_BITS - GSM_HS_PROTECTED_START,
        GSM_TCH_POLYNOMIAL, GSM_TCH_PARITY_BITS), GSM_TCH_PARITY_BITS, parity);
    return memcmp(parity, &uncoded[GSM_HS_CLASS_1_BITS], sizeof(parity)) == 0;
}

bool gsm_tch_hs_is_stolen(const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    uint32_t sum = 0;

    for (size_t burst = 0; burst < GSM_TCH_HS_BLOCK_BURSTS; burst++)
        sum += soft_bits[burst][gsm_tch_stealing_flag(burst / GSM_TCH_HS_HALF_BURSTS)];
    return sum >= GSM_TCH_HS_BLOCK_BURSTS * GSM_SOFT_BIT_THRESHOLD;
}

void gsm_tch_hs_count_sid_bits(
    const uint8_t speech[GSM_HR_SPEECH_BITS],
    size_t *class_1_bits,
    size_t *all_bits
) {
    *class_1_bits = 0;
    *all_bits = 0;
    for (size_t k = 0; k < GSM_HR_SPEECH_BITS; k++) {
        size_t position = GSM_HR_VOICED_BIT_ORDER[k];

        if (position < GSM_HR_SID_POSITION || !speech[position])
            continue;
        (*all_bits)++;
        if (k < GSM_HS_CLASS_1_BITS)
            (*class_1_bits)++;
    }
}

/* 45.003 4.3.4: the last two bits of each group of eight are in the odd bits of the middle bursts. */
static size_t gsm_facch_hs_interleaved_position(size_t k, size_t *burst) {
    size_t bit = gsm_xcch_interleaved_position(k, burst);
    size_t group_bit = k % GSM_TCH_BLOCK_BURSTS;

    *burst = group_bit < GSM_FACCH_HS_BLOCK_BURSTS ? group_bit : group_bit - GSM_TCH_HS_BLOCK_BURSTS;
    return bit;
}

void gsm_facch_hs_encode(
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t data[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_xcch_encode_bits(block, coded);
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_facch_hs_interleaved_position(k, &burst);

        data[burst][bit] = coded[k];
    }
    for (size_t burst = 0; burst < GSM_FACCH_HS_FLAG_BURSTS; burst++) {
        data[burst][GSM_STEALING_FLAG_SECOND] = 1;
        data[GSM_TCH_HS_HALF_BURSTS + burst][GSM_STEALING_FLAG_FIRST] = 1;
    }
}

bool gsm_facch_hs_decode(
    const uint8_t soft_bits[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_facch_hs_interleaved_position(k, &burst);

        coded[k] = soft_bits[burst][bit];
    }
    return gsm_xcch_decode_bits(coded, block);
}

/* Half of the flags are also set two bursts before the end of a block. */
bool gsm_facch_hs_is_present(const uint8_t soft_bits[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    uint32_t sum = 0;

    for (size_t burst = 0; burst < GSM_FACCH_HS_FLAG_BURSTS; burst++) {
        sum += soft_bits[burst][GSM_STEALING_FLAG_SECOND];
        sum += soft_bits[GSM_TCH_HS_HALF_BURSTS + burst][GSM_STEALING_FLAG_FIRST];
    }
    return sum > GSM_FACCH_HS_FLAGS * GSM_SOFT_BIT_ONE * 3 / 4;
}

/* 45.003 3.3.3. */
static bool gsm_tch_f96_is_punctured(size_t k) {
    return k % 15 == 11;
}

/* 45.003 3.8.3. */
static bool gsm_tch_f144_is_punctured(size_t k) {
    size_t position = k % 18;

    if (position == 1 || position == 6)
        return true;
    return k < 576 ? position == 11 || position == 15 : position == 8 || position == 11;
}

/* 45.003 3.3.4. */
static size_t gsm_tch_data_interleaved_position(size_t k, size_t *burst) {
    size_t column = k % GSM_TCH_DATA_INTERLEAVE_COLUMNS;

    *burst = column + k / (GSM_TCH_DATA_INTERLEAVE_COLUMNS * GSM_TCH_DATA_INTERLEAVE_ROWS);
    return gsm_interleaved_to_data_bit(
        column + GSM_TCH_DATA_INTERLEAVE_COLUMNS * (k % GSM_TCH_DATA_INTERLEAVE_ROWS));
}

static GSMIsPuncturedFunc *gsm_tch_data_puncturing(size_t bits_count) {
    return bits_count == GSM_TCH_F144_DATA_BITS ? gsm_tch_f144_is_punctured : gsm_tch_f96_is_punctured;
}

void gsm_tch_data_encode(
    const uint8_t *bits,
    size_t bits_count,
    uint8_t data[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t code_word[GSM_TCH_DATA_CODE_WORD_BITS_MAX];
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_conv_encode(&GSM_CONV_HALF_RATE, bits, bits_count, code_word);
    gsm_puncture(code_word, 2 * (bits_count + GSM_TCH_TAIL_BITS), gsm_tch_data_puncturing(bits_count), coded);
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_tch_data_interleaved_position(k, &burst);

        if (!data[burst][gsm_tch_stealing_flag(bit % 2)])
            data[burst][bit] = coded[k];
    }
}

void gsm_tch_data_decode(
    const uint8_t soft_bits[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    size_t bits_count,
    uint8_t *bits
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];
    uint8_t code_word[GSM_TCH_DATA_CODE_WORD_BITS_MAX];

    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_tch_data_interleaved_position(k, &burst);
        bool is_stolen = soft_bits[burst][gsm_tch_stealing_flag(bit % 2)] >= GSM_SOFT_BIT_THRESHOLD;

        coded[k] = is_stolen ? GSM_SOFT_BIT_UNKNOWN : soft_bits[burst][bit];
    }
    gsm_depuncture(coded, gsm_tch_data_puncturing(bits_count), code_word, 2 * (bits_count + GSM_TCH_TAIL_BITS));
    gsm_conv_decode(&GSM_CONV_HALF_RATE, code_word, bits_count, bits);
}
