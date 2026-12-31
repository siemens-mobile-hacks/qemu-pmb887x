/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/host-utils.h"
#include "hw/gsm/gsm-coding.h"

#include "gsm-coding-internal.h"

#define GSM_TAIL_BITS 3
#define GSM_STEALING_FLAG_BITS 2
#define GSM_NORMAL_TSC_START 61
#define GSM_NORMAL_TSC_MIN_MATCHES 23
#define GSM_ACCESS_EXTENDED_TAIL_BITS 8
#define GSM_ACCESS_SYNC_MIN_MATCHES 37

#define GSM_CONV_MEMORY 4
#define GSM_CONV_STATES_MAX (1 << GSM_CONV_MEMORY_MAX)

#define GSM_XCCH_DATA_BITS 184
#define GSM_XCCH_PARITY_BITS 40
#define GSM_XCCH_UNCODED_BITS (GSM_XCCH_DATA_BITS + GSM_XCCH_PARITY_BITS)
#define GSM_XCCH_INTERLEAVE_COLUMNS 57
#define GSM_XCCH_INTERLEAVE_STEP 49
#define GSM_XCCH_INTERLEAVE_HALF_GROUP 4
#define GSM_XCCH_INTERLEAVE_GROUP 8
#define GSM_FIRE_POLYNOMIAL 0x0004820009ULL

/* 45.003 5.1.2 to 5.1.4: the PDTCH blocks of CS-2, CS-3 and CS-4. */
#define GSM_CS2_DATA_BITS 271
#define GSM_CS3_DATA_BITS 315
#define GSM_CS4_DATA_BITS 431
#define GSM_CS_USF_BITS 3
#define GSM_CS_USF_CODE_BITS 6
#define GSM_CS4_USF_CODE_BITS 12
#define GSM_CS_PARITY_BITS 16
#define GSM_CS_POLYNOMIAL 0x1021
#define GSM_CS2_UNCODED_BITS (GSM_CS_USF_CODE_BITS + GSM_CS2_DATA_BITS - GSM_CS_USF_BITS + GSM_CS_PARITY_BITS)
#define GSM_CS3_UNCODED_BITS (GSM_CS_USF_CODE_BITS + GSM_CS3_DATA_BITS - GSM_CS_USF_BITS + GSM_CS_PARITY_BITS)
#define GSM_CS2_CODED_BITS (2 * (GSM_CS2_UNCODED_BITS + GSM_CONV_MEMORY))
#define GSM_CS3_CODED_BITS (2 * (GSM_CS3_UNCODED_BITS + GSM_CONV_MEMORY))
#define GSM_STEALING_FLAGS_PER_BLOCK 8

/* 45.003 3.1: 50 class Ia bits with 3 parity bits and 132 class Ib bits are coded, 78 class II bits are not. */
#define GSM_TCH_FS_CLASS_1A_BITS 50
#define GSM_TCH_FS_CLASS_1_BITS 182
#define GSM_TCH_FS_PARITY_BITS 3
#define GSM_TCH_FS_POLYNOMIAL 0x3
#define GSM_TCH_FS_UNCODED_BITS (GSM_TCH_FS_CLASS_1_BITS + GSM_TCH_FS_PARITY_BITS)
#define GSM_TCH_FS_CLASS_1_CODED_BITS (2 * (GSM_TCH_FS_UNCODED_BITS + GSM_CONV_MEMORY))
#define GSM_TCH_HALF_BLOCK_BURSTS (GSM_TCH_BLOCK_BURSTS / 2)

#define GSM_RACH_DATA_BITS 8
#define GSM_RACH_PARITY_BITS 6
#define GSM_RACH_UNCODED_BITS (GSM_RACH_DATA_BITS + GSM_RACH_PARITY_BITS)
/* 45.003 5.3.2: the code word of 11 bits is punctured to the size of the access burst. */
#define GSM_RACH_EXTENDED_DATA_BITS 11
#define GSM_RACH_EXTENDED_UNCODED_BITS (GSM_RACH_EXTENDED_DATA_BITS + GSM_RACH_PARITY_BITS)
#define GSM_RACH_EXTENDED_CODED_BITS (2 * (GSM_RACH_EXTENDED_UNCODED_BITS + GSM_CONV_MEMORY))
#define GSM_RACH_POLYNOMIAL 0x2F
#define GSM_BSIC_BITS 6

#define GSM_SCH_DATA_BITS 25
#define GSM_SCH_PARITY_BITS 10
#define GSM_SCH_UNCODED_BITS (GSM_SCH_DATA_BITS + GSM_SCH_PARITY_BITS)
#define GSM_SCH_CODED_BITS (2 * (GSM_SCH_UNCODED_BITS + GSM_CONV_MEMORY))
#define GSM_SCH_CODED_HALF_BITS (GSM_SCH_CODED_BITS / 2)
#define GSM_SCH_TRAINING_START (GSM_TAIL_BITS + GSM_SCH_CODED_HALF_BITS)
#define GSM_SCH_DATA_SECOND_START 106
#define GSM_SCH_POLYNOMIAL 0x175
#define GSM_SCH_T1_HIGH_SHIFT 9
#define GSM_SCH_T1_HIGH_MASK 0x3
#define GSM_SCH_T1_MIDDLE_SHIFT 1
#define GSM_SCH_T1_MIDDLE_MASK 0xFF
#define GSM_SCH_T1_LOW_MASK 0x1
#define GSM_SCH_T2_MASK 0x1F
#define GSM_SCH_T3_PRIME_HIGH_MASK 0x3

/* 44.018 9.1.30: the SCH information octets, sent least significant bit of each octet first. */
#define GSM_SCH_BSIC_POSITION 2
#define GSM_SCH_T1_HIGH_POSITION 0
#define GSM_SCH_T1_MIDDLE_POSITION 8
#define GSM_SCH_T1_LOW_POSITION 23
#define GSM_SCH_T2_POSITION 18
#define GSM_SCH_T3_PRIME_HIGH_POSITION 16
#define GSM_SCH_T3_PRIME_LOW_POSITION 24

/* 43.020 3.3: COUNT = T1' || T3 || T2. */
#define GSM_COUNT_T1_POSITION 11
#define GSM_COUNT_T3_POSITION 5
#define GSM_COUNT_T1_MODULUS 2048

#define GSM_CONV_MAX_STEPS (GSM_CS3_UNCODED_BITS + GSM_CONV_MEMORY)
#define GSM_CONV_UNREACHABLE_METRIC (GSM_CONV_OUTPUTS_MAX * GSM_SOFT_BIT_ONE * GSM_CONV_MAX_STEPS + 1)

/* 45.003 table 2: the bits of a full rate speech frame, as they follow in GSMFrFrame, in order of importance. */
static const uint16_t GSM_TCH_FS_BIT_ORDER[GSM_FR_FRAME_BITS] = {
    0, 47, 103, 159, 215, 1, 6, 12, 2, 7, 13, 17, 36, 92, 148, 204, 48, 104, 160, 216,
    8, 22, 26, 37, 93, 149, 205, 38, 94, 150, 206, 39, 95, 151, 207, 40, 96, 152, 208, 49,
    105, 161, 217, 3, 18, 30, 41, 97, 153, 209, 23, 27, 43, 99, 155, 211, 42, 98, 154, 210,
    45, 101, 157, 213, 4, 9, 14, 33, 19, 24, 31, 44, 100, 156, 212, 50, 106, 162, 218, 53,
    56, 59, 62, 65, 68, 71, 74, 77, 80, 83, 86, 89, 109, 112, 115, 118, 121, 124, 127, 130,
    133, 136, 139, 142, 145, 165, 168, 171, 174, 177, 180, 183, 186, 189, 192, 195, 198, 201, 221, 224,
    227, 230, 233, 236, 239, 242, 245, 248, 251, 254, 257, 46, 102, 158, 214, 51, 107, 163, 219, 54,
    57, 60, 63, 66, 69, 72, 75, 78, 81, 84, 87, 90, 110, 113, 116, 119, 122, 125, 128, 131,
    134, 137, 140, 143, 146, 166, 169, 172, 175, 178, 181, 184, 187, 190, 193, 196, 199, 202, 222, 225,
    228, 231, 234, 237, 240, 243, 246, 249, 252, 255, 258, 5, 10, 15, 28, 32, 34, 35, 16, 20,
    21, 25, 52, 108, 164, 220, 55, 58, 61, 64, 67, 70, 73, 76, 79, 82, 85, 88, 91, 111,
    114, 117, 120, 123, 126, 129, 132, 135, 138, 141, 144, 147, 167, 170, 173, 176, 179, 182, 185, 188,
    191, 194, 197, 200, 203, 223, 226, 229, 232, 235, 238, 241, 244, 247, 250, 253, 256, 259, 11, 29,
};

static const char *const GSM_NORMAL_TSC[GSM_TSC_COUNT] = {
    "00100101110000100010010111",
    "00101101110111100010110111",
    "01000011101110100100001110",
    "01000111101101000100011110",
    "00011010111001000001101011",
    "01001110101100000100111010",
    "10100111110110001010011111",
    "11101111000100101110111100",
};
static const char GSM_ACCESS_SYNC[] = "01001011011111111001100110101010001111000";
static const char GSM_ACCESS_EXTENDED_TAIL[] = "00111010";
static const char GSM_SCH_TRAINING[] = "1011100101100010000001000000111100101101010001010111011000011011";
static const char GSM_DUMMY_BURST[] =
    "0001111101101110110000010100100111000001001000100000001111100011100010111000101110001010111010010100"
    "011001100111001111010011111000100101111101010000";

const GSMConvCode GSM_CONV_HALF_RATE = {
    .memory = GSM_CONV_MEMORY, .outputs_count = 2, .feedback = 0x01, .polynomials = { 0x19, 0x1B },
};

void gsm_normal_burst(GSMBurst *burst, uint8_t tsc, const uint8_t data[GSM_BURST_DATA_BITS]) {
    memset(burst->bits, 0, sizeof(burst->bits));
    memcpy(&burst->bits[GSM_TAIL_BITS], data, GSM_BURST_HALF_DATA_BITS);
    for (size_t i = 0; GSM_NORMAL_TSC[tsc][i] != '\0'; i++)
        burst->bits[GSM_NORMAL_TSC_START + i] = GSM_NORMAL_TSC[tsc][i] == '1';
    memcpy(&burst->bits[GSM_BURST_BITS - GSM_TAIL_BITS - GSM_BURST_HALF_DATA_BITS],
        &data[GSM_BURST_HALF_DATA_BITS], GSM_BURST_HALF_DATA_BITS);
}

void gsm_dummy_burst(GSMBurst *burst) {
    for (size_t i = 0; i < GSM_BURST_BITS; i++)
        burst->bits[i] = GSM_DUMMY_BURST[i] == '1';
}

uint64_t gsm_crc(const uint8_t *bits, size_t count, uint64_t polynomial, uint32_t width) {
    uint64_t top = 1ULL << (width - 1);
    uint64_t mask = (top << 1) - 1;
    uint64_t crc = 0;

    for (size_t i = 0; i < count; i++) {
        crc ^= (uint64_t) bits[i] << (width - 1);
        crc = (crc & top) ? ((crc << 1) ^ polynomial) : (crc << 1);
        crc &= mask;
    }
    return crc ^ mask;
}

void gsm_crc_to_bits(uint64_t crc, uint32_t width, uint8_t *bits) {
    for (uint32_t i = 0; i < width; i++)
        bits[i] = (crc >> (width - 1 - i)) & 1;
}

static uint8_t gsm_conv_parity(uint32_t value) {
    return ctpop32(value) & 1;
}

/*
 * A recursive code is the same as the code without the feedback for the bits r(k) of 45.003, which are the input bits
 * plus the feedback. The termination makes these bits zero.
 */
void gsm_conv_encode(const GSMConvCode *code, const uint8_t *input, size_t count, uint8_t *coded) {
    uint32_t history = 0;

    for (size_t i = 0; i < count + code->memory; i++) {
        history <<= 1;
        if (i < count)
            history |= input[i] ^ gsm_conv_parity(history & code->feedback);
        for (size_t output = 0; output < code->outputs_count; output++)
            *coded++ = gsm_conv_parity(history & code->polynomials[output]);
    }
}

uint32_t gsm_soft_bit_cost(uint8_t soft_bit, uint8_t expected) {
    return expected ? GSM_SOFT_BIT_ONE - soft_bit : soft_bit;
}

/* The outputs for each history, one bit per output. */
static void gsm_conv_expected_outputs(const GSMConvCode *code, uint8_t *expected) {
    for (uint32_t history = 0; history < 2 << code->memory; history++) {
        expected[history] = 0;
        for (size_t output = 0; output < code->outputs_count; output++)
            expected[history] |= gsm_conv_parity(history & code->polynomials[output]) << output;
    }
}

void gsm_conv_decode(const GSMConvCode *code, const uint8_t *soft_bits, size_t count, uint8_t *output) {
    size_t steps = count + code->memory;
    uint32_t states_count = 1 << code->memory;
    uint8_t expected[2 * GSM_CONV_STATES_MAX];
    uint8_t oldest_bits[GSM_CONV_MAX_STEPS][GSM_CONV_STATES_MAX];
    uint32_t metrics[GSM_CONV_STATES_MAX] = { 0 };
    uint32_t state = 0;

    gsm_conv_expected_outputs(code, expected);
    for (uint32_t s = 1; s < states_count; s++)
        metrics[s] = GSM_CONV_UNREACHABLE_METRIC;

    for (size_t i = 0; i < steps; i++) {
        uint32_t costs[1 << GSM_CONV_OUTPUTS_MAX] = { 0 };
        uint32_t next[GSM_CONV_STATES_MAX];

        for (uint32_t bits = 0; bits < 1 << code->outputs_count; bits++) {
            for (size_t o = 0; o < code->outputs_count; o++)
                costs[bits] += gsm_soft_bit_cost(soft_bits[i * code->outputs_count + o], (bits >> o) & 1);
        }
        for (uint32_t to = 0; to < states_count; to++) {
            uint32_t history1 = to | states_count;
            uint32_t metric0 = metrics[to >> 1] + costs[expected[to]];
            uint32_t metric1 = metrics[history1 >> 1] + costs[expected[history1]];

            next[to] = MIN(metric0, metric1);
            oldest_bits[i][to] = metric1 < metric0;
        }
        memcpy(metrics, next, states_count * sizeof(metrics[0]));
    }

    for (size_t i = steps; i-- > 0;) {
        uint32_t history = state | (oldest_bits[i][state] << code->memory);

        if (i < count)
            output[i] = gsm_conv_parity(history & code->feedback);
        state = history >> 1;
    }
}

static void gsm_bytes_to_bits(const uint8_t *bytes, size_t bit_count, uint8_t *bits) {
    for (size_t i = 0; i < bit_count; i++)
        bits[i] = (bytes[i / 8] >> (i % 8)) & 1;
}

static void gsm_bits_to_bytes(const uint8_t *bits, size_t bit_count, uint8_t *bytes) {
    memset(bytes, 0, DIV_ROUND_UP(bit_count, 8));
    for (size_t i = 0; i < bit_count; i++)
        bytes[i / 8] |= bits[i] << (i % 8);
}

size_t gsm_interleaved_to_data_bit(size_t position) {
    return position < GSM_STEALING_FLAG_FIRST ? position : position + GSM_STEALING_FLAG_BITS;
}

static size_t gsm_interleaved_bit(size_t k) {
    return gsm_interleaved_to_data_bit((2 * ((GSM_XCCH_INTERLEAVE_STEP * k) % GSM_XCCH_INTERLEAVE_COLUMNS)) +
        ((k % GSM_XCCH_INTERLEAVE_GROUP) / GSM_XCCH_INTERLEAVE_HALF_GROUP));
}

size_t gsm_xcch_interleaved_position(size_t k, size_t *burst) {
    *burst = k % GSM_XCCH_BLOCK_BURSTS;
    return gsm_interleaved_bit(k);
}

void gsm_xcch_encode_bits(const uint8_t block[GSM_XCCH_BLOCK_BYTES], uint8_t coded[GSM_XCCH_CODED_BITS]) {
    uint8_t uncoded[GSM_XCCH_UNCODED_BITS];
    uint64_t parity;

    gsm_bytes_to_bits(block, GSM_XCCH_DATA_BITS, uncoded);
    parity = gsm_crc(uncoded, GSM_XCCH_DATA_BITS, GSM_FIRE_POLYNOMIAL, GSM_XCCH_PARITY_BITS);
    gsm_crc_to_bits(parity, GSM_XCCH_PARITY_BITS, &uncoded[GSM_XCCH_DATA_BITS]);
    gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, GSM_XCCH_UNCODED_BITS, coded);
}

bool gsm_xcch_decode_bits(const uint8_t coded[GSM_XCCH_CODED_BITS], uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    uint8_t uncoded[GSM_XCCH_UNCODED_BITS];
    uint8_t parity[GSM_XCCH_PARITY_BITS];

    gsm_conv_decode(&GSM_CONV_HALF_RATE, coded, GSM_XCCH_UNCODED_BITS, uncoded);
    gsm_crc_to_bits(gsm_crc(uncoded, GSM_XCCH_DATA_BITS, GSM_FIRE_POLYNOMIAL, GSM_XCCH_PARITY_BITS),
        GSM_XCCH_PARITY_BITS, parity);
    if (memcmp(parity, &uncoded[GSM_XCCH_DATA_BITS], sizeof(parity)) != 0)
        return false;

    gsm_bits_to_bytes(uncoded, GSM_XCCH_DATA_BITS, block);
    return true;
}

void gsm_xcch_encode(
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_xcch_encode_bits(block, coded);
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_xcch_interleaved_position(k, &burst);

        data[burst][bit] = coded[k];
    }
    for (size_t burst = 0; burst < GSM_XCCH_BLOCK_BURSTS; burst++) {
        data[burst][GSM_STEALING_FLAG_FIRST] = 1;
        data[burst][GSM_STEALING_FLAG_SECOND] = 1;
    }
}

bool gsm_xcch_decode(
    const uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_xcch_interleaved_position(k, &burst);

        coded[k] = soft_bits[burst][bit];
    }
    return gsm_xcch_decode_bits(coded, block);
}

/* 45.003 3.1.4 and 4.2.5: hu, the second flag, tells about the even bits and hl, the first flag, about the odd ones. */
static size_t gsm_tch_stealing_flag(size_t burst) {
    return burst < GSM_TCH_HALF_BLOCK_BURSTS ? GSM_STEALING_FLAG_SECOND : GSM_STEALING_FLAG_FIRST;
}

/* 45.003 3.1.3: a block takes the even bits of its first four bursts and the odd bits of the last four. */
static void gsm_tch_interleave(
    const uint8_t coded[GSM_XCCH_CODED_BITS],
    bool is_stolen,
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++)
        data[k % GSM_TCH_BLOCK_BURSTS][gsm_interleaved_bit(k)] = coded[k];
    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++)
        data[burst][gsm_tch_stealing_flag(burst)] = is_stolen;
}

void gsm_facch_encode(
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_xcch_encode_bits(block, coded);
    gsm_tch_interleave(coded, true, data);
}

static size_t gsm_fr_frame_bit(size_t position) {
    return GSM_FR_SIGNATURE_BITS + GSM_TCH_FS_BIT_ORDER[position];
}

/* 45.003 3.1.2.1: the even class I bits go up from the start, the odd ones down from the end, the parity between. */
static size_t gsm_tch_fs_reordered_position(size_t position) {
    return position % 2 == 0 ? position / 2 : GSM_TCH_FS_UNCODED_BITS - 1 - position / 2;
}

void gsm_tch_fs_encode(const GSMFrFrame *frame, uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    uint8_t bits[GSM_FR_FRAME_BITS];
    uint8_t uncoded[GSM_TCH_FS_UNCODED_BITS];
    uint8_t coded[GSM_XCCH_CODED_BITS];

    for (size_t i = 0; i < GSM_FR_FRAME_BITS; i++) {
        size_t bit = gsm_fr_frame_bit(i);
        bits[i] = (frame->data[bit / 8] >> (7 - bit % 8)) & 1;
    }
    uint64_t parity = gsm_crc(bits, GSM_TCH_FS_CLASS_1A_BITS, GSM_TCH_FS_POLYNOMIAL, GSM_TCH_FS_PARITY_BITS);
    for (size_t i = 0; i < GSM_TCH_FS_CLASS_1_BITS; i++)
        uncoded[gsm_tch_fs_reordered_position(i)] = bits[i];
    gsm_crc_to_bits(parity, GSM_TCH_FS_PARITY_BITS, &uncoded[GSM_TCH_FS_CLASS_1_BITS / 2]);

    gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, GSM_TCH_FS_UNCODED_BITS, coded);
    memcpy(&coded[GSM_TCH_FS_CLASS_1_CODED_BITS], &bits[GSM_TCH_FS_CLASS_1_BITS],
        GSM_FR_FRAME_BITS - GSM_TCH_FS_CLASS_1_BITS);
    gsm_tch_interleave(coded, false, data);
}

static bool gsm_tch_fs_decode_bits(const uint8_t coded[GSM_XCCH_CODED_BITS], GSMFrFrame *frame) {
    uint8_t bits[GSM_FR_FRAME_BITS];
    uint8_t uncoded[GSM_TCH_FS_UNCODED_BITS];
    uint8_t parity[GSM_TCH_FS_PARITY_BITS];

    gsm_conv_decode(&GSM_CONV_HALF_RATE, coded, GSM_TCH_FS_UNCODED_BITS, uncoded);
    for (size_t i = 0; i < GSM_TCH_FS_CLASS_1_BITS; i++)
        bits[i] = uncoded[gsm_tch_fs_reordered_position(i)];
    for (size_t i = GSM_TCH_FS_CLASS_1_BITS; i < GSM_FR_FRAME_BITS; i++) {
        size_t k = GSM_TCH_FS_CLASS_1_CODED_BITS + i - GSM_TCH_FS_CLASS_1_BITS;
        bits[i] = coded[k] >= GSM_SOFT_BIT_THRESHOLD;
    }
    gsm_crc_to_bits(gsm_crc(bits, GSM_TCH_FS_CLASS_1A_BITS, GSM_TCH_FS_POLYNOMIAL, GSM_TCH_FS_PARITY_BITS),
        GSM_TCH_FS_PARITY_BITS, parity);
    if (memcmp(parity, &uncoded[GSM_TCH_FS_CLASS_1_BITS / 2], sizeof(parity)) != 0)
        return false;

    memset(frame, 0, sizeof(*frame));
    frame->data[0] = GSM_FR_SIGNATURE << (8 - GSM_FR_SIGNATURE_BITS);
    for (size_t i = 0; i < GSM_FR_FRAME_BITS; i++) {
        size_t bit = gsm_fr_frame_bit(i);
        frame->data[bit / 8] |= bits[i] << (7 - bit % 8);
    }
    return true;
}

GSMTchBlock gsm_tch_decode(
    const uint8_t *const soft_bits[GSM_TCH_BLOCK_BURSTS],
    GSMFrFrame *frame,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];
    size_t stolen = 0;

    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++)
        coded[k] = soft_bits[k % GSM_TCH_BLOCK_BURSTS][gsm_interleaved_bit(k)];
    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++)
        stolen += soft_bits[burst][gsm_tch_stealing_flag(burst)] >= GSM_SOFT_BIT_THRESHOLD;

    if (stolen > GSM_TCH_BLOCK_BURSTS / 2)
        return gsm_xcch_decode_bits(coded, block) ? GSM_TCH_BLOCK_FACCH : GSM_TCH_BLOCK_BAD;
    return gsm_tch_fs_decode_bits(coded, frame) ? GSM_TCH_BLOCK_SPEECH : GSM_TCH_BLOCK_BAD;
}

/* 45.003 5.1: the coding schemes of the PDTCH. */
enum GsmCodingScheme {
    GSM_CS1,
    GSM_CS2,
    GSM_CS3,
    GSM_CS4,
    GSM_CODING_SCHEMES,
};

/* 45.003 5.1.1 to 5.1.4: the stealing flags q(0) to q(7) of each coding scheme, q(0) in the most significant bit. */
static const uint8_t GSM_CS_STEALING_FLAGS[GSM_CODING_SCHEMES] = {
    [GSM_CS1] = 0xFF, [GSM_CS2] = 0xC8, [GSM_CS3] = 0x21, [GSM_CS4] = 0x16,
};
static const size_t GSM_CS_DATA_BITS[GSM_CODING_SCHEMES] = {
    [GSM_CS1] = GSM_XCCH_DATA_BITS, [GSM_CS2] = GSM_CS2_DATA_BITS, [GSM_CS3] = GSM_CS3_DATA_BITS,
    [GSM_CS4] = GSM_CS4_DATA_BITS,
};
/* 45.003 5.1.2.2 and 5.1.4.2: the precoded USF of CS-2 and CS-3 and of CS-4, u'(0) in the most significant bit. */
static const uint8_t GSM_CS_USF_CODES[] = { 0x00, 0x0B, 0x16, 0x1D, 0x25, 0x2E, 0x33, 0x38 };
static const uint16_t GSM_CS4_USF_CODES[] = { 0x000, 0x0DD, 0x376, 0x3AB, 0xD0B, 0xDD6, 0xE7D, 0xEA0 };

/* The coding scheme whose stealing flags are nearest to the received ones. */
static enum GsmCodingScheme gsm_pdtch_coding_scheme(
    const uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint32_t best_cost = UINT32_MAX;
    enum GsmCodingScheme best = GSM_CS1;

    for (enum GsmCodingScheme cs = GSM_CS1; cs < GSM_CODING_SCHEMES; cs++) {
        uint32_t cost = 0;
        for (size_t m = 0; m < GSM_STEALING_FLAGS_PER_BLOCK; m++) {
            uint8_t expected = (GSM_CS_STEALING_FLAGS[cs] >> (GSM_STEALING_FLAGS_PER_BLOCK - 1 - m)) & 1;
            size_t bit = m % 2 ? GSM_STEALING_FLAG_SECOND : GSM_STEALING_FLAG_FIRST;
            cost += gsm_soft_bit_cost(soft_bits[m / 2][bit], expected);
        }
        if (cost < best_cost) {
            best_cost = cost;
            best = cs;
        }
    }
    return best;
}

/* The USF whose code word is nearest to the received bits. */
static uint8_t gsm_pdtch_decode_usf(const uint8_t *bits, size_t count) {
    uint32_t best_cost = UINT32_MAX;
    uint8_t best = 0;

    for (uint8_t usf = 0; usf < ARRAY_SIZE(GSM_CS_USF_CODES); usf++) {
        uint16_t code = count == GSM_CS4_USF_CODE_BITS ? GSM_CS4_USF_CODES[usf] : GSM_CS_USF_CODES[usf];
        uint32_t cost = 0;
        for (size_t i = 0; i < count; i++)
            cost += bits[i] != ((code >> (count - 1 - i)) & 1);
        if (cost < best_cost) {
            best_cost = cost;
            best = usf;
        }
    }
    return best;
}

/* 45.003 5.1.2.3 and 5.1.3.3: the coded bits CS-2 and CS-3 do not transmit. */
static bool gsm_pdtch_is_punctured(enum GsmCodingScheme coding_scheme, size_t k) {
    if (k < 3)
        return false;
    if (coding_scheme == GSM_CS2) {
        size_t j = (k - 3) / 4;
        return (k - 3) % 4 == 0 && j >= 3 && j <= 146 && j % 12 != 9;
    }
    size_t j = (k - 3) / 6;
    return ((k - 3) % 6 == 0 || (k - 3) % 6 == 2) && j >= 2 && j <= 111;
}

/*
 * 45.003 5.1.2 to 5.1.4: the USF code word, the data bits after the USF and the parity, convolutionally coded and
 * punctured for CS-2 and CS-3, sent as they are for CS-4. Returns the bits of the USF and the data after it.
 */
static bool gsm_pdtch_decode_bits(
    const uint8_t coded[GSM_XCCH_CODED_BITS],
    enum GsmCodingScheme coding_scheme,
    uint8_t *data
) {
    uint8_t uncoded[GSM_CS4_USF_CODE_BITS + GSM_CS4_DATA_BITS + GSM_CS_PARITY_BITS];
    size_t data_bits = GSM_CS_DATA_BITS[coding_scheme];
    size_t usf_code_bits = coding_scheme == GSM_CS4 ? GSM_CS4_USF_CODE_BITS : GSM_CS_USF_CODE_BITS;
    size_t uncoded_bits = usf_code_bits + data_bits - GSM_CS_USF_BITS + GSM_CS_PARITY_BITS;
    uint8_t parity[GSM_CS_PARITY_BITS];

    if (coding_scheme == GSM_CS4) {
        for (size_t k = 0; k < uncoded_bits; k++)
            uncoded[k] = coded[k] >= GSM_SOFT_BIT_THRESHOLD;
    } else {
        uint8_t full[GSM_CS3_CODED_BITS];
        size_t full_bits = 2 * (uncoded_bits + GSM_CONV_MEMORY);
        size_t next = 0;
        for (size_t k = 0; k < full_bits; k++)
            full[k] = gsm_pdtch_is_punctured(coding_scheme, k) ? GSM_SOFT_BIT_UNKNOWN : coded[next++];
        gsm_conv_decode(&GSM_CONV_HALF_RATE, full, uncoded_bits, uncoded);
    }
    uint8_t usf = gsm_pdtch_decode_usf(uncoded, usf_code_bits);
    for (size_t i = 0; i < GSM_CS_USF_BITS; i++)
        data[i] = (usf >> (GSM_CS_USF_BITS - 1 - i)) & 1;
    memcpy(&data[GSM_CS_USF_BITS], &uncoded[usf_code_bits], data_bits - GSM_CS_USF_BITS);
    gsm_crc_to_bits(gsm_crc(data, data_bits, GSM_CS_POLYNOMIAL, GSM_CS_PARITY_BITS), GSM_CS_PARITY_BITS, parity);
    return memcmp(parity, &uncoded[uncoded_bits - GSM_CS_PARITY_BITS], sizeof(parity)) == 0;
}

size_t gsm_pdtch_decode(
    const uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_PDTCH_BLOCK_BYTES_MAX]
) {
    enum GsmCodingScheme coding_scheme = gsm_pdtch_coding_scheme(soft_bits);
    uint8_t coded[GSM_XCCH_CODED_BITS];
    uint8_t data[GSM_CS4_DATA_BITS];

    if (coding_scheme == GSM_CS1)
        return gsm_xcch_decode(soft_bits, block) ? GSM_XCCH_BLOCK_BYTES : 0;
    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_xcch_interleaved_position(k, &burst);
        coded[k] = soft_bits[burst][bit];
    }
    if (!gsm_pdtch_decode_bits(coded, coding_scheme, data))
        return 0;
    gsm_bits_to_bytes(data, GSM_CS_DATA_BITS[coding_scheme], block);
    return GSM_CS_DATA_BITS[coding_scheme] / 8;
}

static enum GsmCodingScheme gsm_pdtch_length_to_coding_scheme(size_t length) {
    enum GsmCodingScheme coding_scheme = GSM_CS1;

    while (GSM_CS_DATA_BITS[coding_scheme] / 8 != length)
        coding_scheme++;
    return coding_scheme;
}

void gsm_pdtch_encode(
    const uint8_t *block,
    size_t length,
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    enum GsmCodingScheme coding_scheme = gsm_pdtch_length_to_coding_scheme(length);
    size_t data_bits = GSM_CS_DATA_BITS[coding_scheme];
    bool is_cs4 = coding_scheme == GSM_CS4;
    size_t usf_code_bits = is_cs4 ? GSM_CS4_USF_CODE_BITS : GSM_CS_USF_CODE_BITS;
    size_t uncoded_bits = usf_code_bits + data_bits - GSM_CS_USF_BITS + GSM_CS_PARITY_BITS;
    uint8_t bits[GSM_CS4_DATA_BITS];
    uint8_t uncoded[GSM_CS4_USF_CODE_BITS + GSM_CS4_DATA_BITS + GSM_CS_PARITY_BITS];
    uint8_t coded[GSM_CS3_CODED_BITS];

    if (coding_scheme == GSM_CS1) {
        gsm_xcch_encode(block, data);
        return;
    }

    gsm_bytes_to_bits(block, data_bits, bits);

    uint8_t usf = (bits[0] << 2) | (bits[1] << 1) | bits[2];
    uint16_t usf_code = is_cs4 ? GSM_CS4_USF_CODES[usf] : GSM_CS_USF_CODES[usf];

    gsm_crc_to_bits(usf_code, usf_code_bits, uncoded);
    memcpy(&uncoded[usf_code_bits], &bits[GSM_CS_USF_BITS], data_bits - GSM_CS_USF_BITS);
    gsm_crc_to_bits(gsm_crc(bits, data_bits, GSM_CS_POLYNOMIAL, GSM_CS_PARITY_BITS), GSM_CS_PARITY_BITS,
        &uncoded[uncoded_bits - GSM_CS_PARITY_BITS]);

    if (is_cs4) {
        memcpy(coded, uncoded, uncoded_bits);
    } else {
        uint8_t full[GSM_CS3_CODED_BITS];
        size_t count = 0;

        gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, uncoded_bits, full);
        for (size_t k = 0; k < 2 * (uncoded_bits + GSM_CONV_MEMORY); k++) {
            if (!gsm_pdtch_is_punctured(coding_scheme, k))
                coded[count++] = full[k];
        }
    }

    for (size_t k = 0; k < GSM_XCCH_CODED_BITS; k++) {
        size_t burst;
        size_t bit = gsm_xcch_interleaved_position(k, &burst);

        data[burst][bit] = coded[k];
    }
    for (size_t m = 0; m < GSM_STEALING_FLAGS_PER_BLOCK; m++) {
        size_t bit = m % 2 ? GSM_STEALING_FLAG_SECOND : GSM_STEALING_FLAG_FIRST;

        data[m / 2][bit] = (GSM_CS_STEALING_FLAGS[coding_scheme] >> (GSM_STEALING_FLAGS_PER_BLOCK - 1 - m)) & 1;
    }
}

bool gsm_rach_decode(const uint8_t soft_bits[GSM_RACH_CODED_BITS], uint8_t bsic, uint8_t *ra) {
    uint8_t uncoded[GSM_RACH_UNCODED_BITS];
    uint8_t parity[GSM_RACH_PARITY_BITS];

    gsm_conv_decode(&GSM_CONV_HALF_RATE, soft_bits, GSM_RACH_UNCODED_BITS, uncoded);
    gsm_crc_to_bits(gsm_crc(uncoded, GSM_RACH_DATA_BITS, GSM_RACH_POLYNOMIAL, GSM_RACH_PARITY_BITS),
        GSM_RACH_PARITY_BITS, parity);
    for (size_t i = 0; i < GSM_RACH_PARITY_BITS; i++) {
        uint8_t bsic_bit = (bsic >> (GSM_BSIC_BITS - 1 - i)) & 1;

        if ((parity[i] ^ bsic_bit) != uncoded[GSM_RACH_DATA_BITS + i])
            return false;
    }

    gsm_bits_to_bytes(uncoded, GSM_RACH_DATA_BITS, ra);
    return true;
}

static size_t gsm_count_matches(const uint8_t *soft_bits, const char *sequence) {
    size_t matches = 0;

    for (size_t i = 0; sequence[i] != '\0'; i++) {
        if (soft_bits[i] == GSM_SOFT_BIT_UNKNOWN)
            continue;
        if ((soft_bits[i] >= GSM_SOFT_BIT_THRESHOLD) == (sequence[i] == '1'))
            matches++;
    }
    return matches;
}

static bool gsm_uplink_find_sequence(
    const GSMUplinkBurst *burst,
    const char *sequence,
    size_t sequence_offset,
    size_t min_matches,
    size_t *start
) {
    size_t length = strlen(sequence);
    size_t best_matches = 0;

    for (size_t position = sequence_offset; position + length <= GSM_UPLINK_WINDOW_SYMBOLS; position++) {
        size_t matches = gsm_count_matches(&burst->soft_bits[position], sequence);

        if (matches > best_matches) {
            best_matches = matches;
            *start = position - sequence_offset;
        }
    }
    return best_matches >= min_matches;
}

bool gsm_uplink_find_normal_burst(const GSMUplinkBurst *burst, uint8_t tsc, size_t *start) {
    return gsm_uplink_find_sequence(burst, GSM_NORMAL_TSC[tsc], GSM_NORMAL_TSC_START, GSM_NORMAL_TSC_MIN_MATCHES,
        start);
}

bool gsm_uplink_find_access_burst(const GSMUplinkBurst *burst, size_t *start) {
    return gsm_uplink_find_sequence(burst, GSM_ACCESS_SYNC, GSM_ACCESS_EXTENDED_TAIL_BITS,
        GSM_ACCESS_SYNC_MIN_MATCHES, start);
}

static uint8_t gsm_uplink_soft_bit(const GSMUplinkBurst *burst, size_t position) {
    return position < GSM_UPLINK_WINDOW_SYMBOLS ? burst->soft_bits[position] : GSM_SOFT_BIT_UNKNOWN;
}

void gsm_uplink_normal_burst_data(const GSMUplinkBurst *burst, size_t start, uint8_t data[GSM_BURST_DATA_BITS]) {
    size_t second_half = GSM_BURST_BITS - GSM_TAIL_BITS - GSM_BURST_HALF_DATA_BITS;

    for (size_t i = 0; i < GSM_BURST_HALF_DATA_BITS; i++) {
        data[i] = gsm_uplink_soft_bit(burst, start + GSM_TAIL_BITS + i);
        data[GSM_BURST_HALF_DATA_BITS + i] = gsm_uplink_soft_bit(burst, start + second_half + i);
    }
}

void gsm_uplink_access_burst_data(const GSMUplinkBurst *burst, size_t start, uint8_t data[GSM_RACH_CODED_BITS]) {
    size_t data_start = start + GSM_ACCESS_EXTENDED_TAIL_BITS + strlen(GSM_ACCESS_SYNC);

    for (size_t i = 0; i < GSM_RACH_CODED_BITS; i++)
        data[i] = gsm_uplink_soft_bit(burst, data_start + i);
}

uint32_t gsm_frame_number_to_count(uint32_t frame_number) {
    uint32_t t1 = (frame_number / (GSM_TRAFFIC_MULTIFRAME_FRAMES * GSM_CONTROL_MULTIFRAME_FRAMES)) %
        GSM_COUNT_T1_MODULUS;
    uint32_t t2 = frame_number % GSM_TRAFFIC_MULTIFRAME_FRAMES;
    uint32_t t3 = frame_number % GSM_CONTROL_MULTIFRAME_FRAMES;

    return (t1 << GSM_COUNT_T1_POSITION) | (t3 << GSM_COUNT_T3_POSITION) | t2;
}

static void gsm_put_sequence(uint8_t *bits, const char *sequence) {
    for (size_t i = 0; sequence[i] != '\0'; i++)
        bits[i] = sequence[i] == '1';
}

uint32_t gsm_sch_information(uint8_t bsic, uint32_t frame_number) {
    uint32_t t1 = frame_number / (GSM_TRAFFIC_MULTIFRAME_FRAMES * GSM_CONTROL_MULTIFRAME_FRAMES);
    uint32_t t2 = frame_number % GSM_TRAFFIC_MULTIFRAME_FRAMES;
    uint32_t t3_prime = (frame_number % GSM_CONTROL_MULTIFRAME_FRAMES - 1) / GSM_SCH_FCCH_PERIOD;

    return ((bsic & GSM_BSIC_MAX) << GSM_SCH_BSIC_POSITION) |
        (((t1 >> GSM_SCH_T1_HIGH_SHIFT) & GSM_SCH_T1_HIGH_MASK) << GSM_SCH_T1_HIGH_POSITION) |
        (((t1 >> GSM_SCH_T1_MIDDLE_SHIFT) & GSM_SCH_T1_MIDDLE_MASK) << GSM_SCH_T1_MIDDLE_POSITION) |
        ((t1 & GSM_SCH_T1_LOW_MASK) << GSM_SCH_T1_LOW_POSITION) | (t2 << GSM_SCH_T2_POSITION) |
        ((t3_prime >> 1) << GSM_SCH_T3_PRIME_HIGH_POSITION) | ((t3_prime & 1) << GSM_SCH_T3_PRIME_LOW_POSITION);
}

void gsm_sch_burst(GSMBurst *burst, uint8_t bsic, uint32_t frame_number) {
    uint32_t information = gsm_sch_information(bsic, frame_number);
    uint8_t uncoded[GSM_SCH_UNCODED_BITS];
    uint8_t coded[GSM_SCH_CODED_BITS];

    for (size_t i = 0; i < GSM_SCH_DATA_BITS; i++)
        uncoded[i] = (information >> i) & 1;
    gsm_crc_to_bits(gsm_crc(uncoded, GSM_SCH_DATA_BITS, GSM_SCH_POLYNOMIAL, GSM_SCH_PARITY_BITS),
        GSM_SCH_PARITY_BITS, &uncoded[GSM_SCH_DATA_BITS]);
    gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, GSM_SCH_UNCODED_BITS, coded);

    memset(burst->bits, 0, sizeof(burst->bits));
    memcpy(&burst->bits[GSM_TAIL_BITS], coded, GSM_SCH_CODED_HALF_BITS);
    gsm_put_sequence(&burst->bits[GSM_SCH_TRAINING_START], GSM_SCH_TRAINING);
    memcpy(&burst->bits[GSM_SCH_DATA_SECOND_START], &coded[GSM_SCH_CODED_HALF_BITS], GSM_SCH_CODED_HALF_BITS);
}

/* 45.002 3.3.2.2: FN = 51 * ((T3 - T2) mod 26) + T3 + 51 * 26 * T1, with T3 = 10 * T3' + 1. */
bool gsm_sch_decode(const GSMBurst *burst, uint8_t *bsic, uint32_t *frame_number) {
    uint8_t coded[GSM_SCH_CODED_BITS];
    uint8_t uncoded[GSM_SCH_UNCODED_BITS];
    uint8_t parity[GSM_SCH_PARITY_BITS];
    uint32_t information = 0;

    for (size_t i = 0; i < GSM_SCH_CODED_HALF_BITS; i++) {
        coded[i] = burst->bits[GSM_TAIL_BITS + i] ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
        coded[GSM_SCH_CODED_HALF_BITS + i] = burst->bits[GSM_SCH_DATA_SECOND_START + i] ? GSM_SOFT_BIT_ONE :
            GSM_SOFT_BIT_ZERO;
    }
    gsm_conv_decode(&GSM_CONV_HALF_RATE, coded, GSM_SCH_UNCODED_BITS, uncoded);
    gsm_crc_to_bits(gsm_crc(uncoded, GSM_SCH_DATA_BITS, GSM_SCH_POLYNOMIAL, GSM_SCH_PARITY_BITS),
        GSM_SCH_PARITY_BITS, parity);
    if (memcmp(parity, &uncoded[GSM_SCH_DATA_BITS], sizeof(parity)) != 0)
        return false;

    for (size_t i = 0; i < GSM_SCH_DATA_BITS; i++)
        information |= (uint32_t) uncoded[i] << i;
    uint32_t t1 = (((information >> GSM_SCH_T1_HIGH_POSITION) & GSM_SCH_T1_HIGH_MASK) << GSM_SCH_T1_HIGH_SHIFT) |
        (((information >> GSM_SCH_T1_MIDDLE_POSITION) & GSM_SCH_T1_MIDDLE_MASK) << GSM_SCH_T1_MIDDLE_SHIFT) |
        ((information >> GSM_SCH_T1_LOW_POSITION) & GSM_SCH_T1_LOW_MASK);
    uint32_t t2 = (information >> GSM_SCH_T2_POSITION) & GSM_SCH_T2_MASK;
    uint32_t t3_prime = (((information >> GSM_SCH_T3_PRIME_HIGH_POSITION) & GSM_SCH_T3_PRIME_HIGH_MASK) << 1) |
        ((information >> GSM_SCH_T3_PRIME_LOW_POSITION) & 1);
    uint32_t t3 = GSM_SCH_FCCH_PERIOD * t3_prime + 1;

    *bsic = (information >> GSM_SCH_BSIC_POSITION) & GSM_BSIC_MAX;
    *frame_number = GSM_CONTROL_MULTIFRAME_FRAMES * ((t3 + GSM_TRAFFIC_MULTIFRAME_FRAMES - t2) %
        GSM_TRAFFIC_MULTIFRAME_FRAMES) + t3 + GSM_CONTROL_MULTIFRAME_FRAMES * GSM_TRAFFIC_MULTIFRAME_FRAMES * t1;
    return true;
}

void gsm_burst_data(const GSMBurst *burst, uint8_t data[GSM_BURST_DATA_BITS]) {
    size_t second_half = GSM_BURST_BITS - GSM_TAIL_BITS - GSM_BURST_HALF_DATA_BITS;

    for (size_t i = 0; i < GSM_BURST_HALF_DATA_BITS; i++) {
        data[i] = burst->bits[GSM_TAIL_BITS + i] ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
        data[GSM_BURST_HALF_DATA_BITS + i] = burst->bits[second_half + i] ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
    }
}

static void gsm_rach_add_parity(uint8_t *uncoded, size_t data_bits, uint8_t bsic) {
    uint8_t parity[GSM_RACH_PARITY_BITS];

    gsm_crc_to_bits(gsm_crc(uncoded, data_bits, GSM_RACH_POLYNOMIAL, GSM_RACH_PARITY_BITS),
        GSM_RACH_PARITY_BITS, parity);
    for (size_t i = 0; i < GSM_RACH_PARITY_BITS; i++)
        uncoded[data_bits + i] = parity[i] ^ ((bsic >> (GSM_BSIC_BITS - 1 - i)) & 1);
}

void gsm_rach_encode(uint8_t ra, uint8_t bsic, uint8_t coded[GSM_RACH_CODED_BITS]) {
    uint8_t uncoded[GSM_RACH_UNCODED_BITS];

    gsm_bytes_to_bits(&ra, GSM_RACH_DATA_BITS, uncoded);
    gsm_rach_add_parity(uncoded, GSM_RACH_DATA_BITS, bsic);
    gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, GSM_RACH_UNCODED_BITS, coded);
}

static bool gsm_rach_extended_is_punctured(size_t bit) {
    return bit == 0 || bit == 2 || bit == 5 || bit == 37 || bit == 39 || bit == 41;
}

void gsm_rach_extended_encode(uint16_t ra, uint8_t bsic, uint8_t coded[GSM_RACH_CODED_BITS]) {
    uint8_t octets[] = { ra >> (GSM_RACH_EXTENDED_DATA_BITS - 8), ra & 7 };
    uint8_t uncoded[GSM_RACH_EXTENDED_UNCODED_BITS];
    uint8_t code_word[GSM_RACH_EXTENDED_CODED_BITS];
    size_t position = 0;

    gsm_bytes_to_bits(octets, GSM_RACH_EXTENDED_DATA_BITS, uncoded);
    gsm_rach_add_parity(uncoded, GSM_RACH_EXTENDED_DATA_BITS, bsic);
    gsm_conv_encode(&GSM_CONV_HALF_RATE, uncoded, GSM_RACH_EXTENDED_UNCODED_BITS, code_word);
    for (size_t i = 0; i < GSM_RACH_EXTENDED_CODED_BITS; i++) {
        if (!gsm_rach_extended_is_punctured(i))
            coded[position++] = code_word[i];
    }
}

static void gsm_uplink_put_bits(GSMUplinkBurst *uplink, size_t start, const uint8_t *bits, size_t count) {
    for (size_t i = 0; i < count && start + i < GSM_UPLINK_WINDOW_SYMBOLS; i++)
        uplink->soft_bits[start + i] = bits[i] ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
}

void gsm_uplink_normal_burst(GSMUplinkBurst *uplink, const GSMBurst *burst, uint8_t timing_advance) {
    memset(uplink->soft_bits, GSM_SOFT_BIT_UNKNOWN, sizeof(uplink->soft_bits));
    uplink->phase_256 = 0;
    gsm_uplink_put_bits(uplink, GSM_UPLINK_LEAD_SYMBOLS - MIN(timing_advance, GSM_UPLINK_LEAD_SYMBOLS), burst->bits,
        GSM_BURST_BITS);
}

void gsm_uplink_access_burst(GSMUplinkBurst *uplink, const uint8_t coded[GSM_RACH_CODED_BITS]) {
    uint8_t bits[GSM_ACCESS_EXTENDED_TAIL_BITS + sizeof(GSM_ACCESS_SYNC) - 1 + GSM_RACH_CODED_BITS + GSM_TAIL_BITS];
    size_t sync_start = GSM_ACCESS_EXTENDED_TAIL_BITS;
    size_t data_start = sync_start + strlen(GSM_ACCESS_SYNC);

    memset(bits, 0, sizeof(bits));
    gsm_put_sequence(bits, GSM_ACCESS_EXTENDED_TAIL);
    gsm_put_sequence(&bits[sync_start], GSM_ACCESS_SYNC);
    memcpy(&bits[data_start], coded, GSM_RACH_CODED_BITS);

    memset(uplink->soft_bits, GSM_SOFT_BIT_UNKNOWN, sizeof(uplink->soft_bits));
    uplink->phase_256 = 0;
    gsm_uplink_put_bits(uplink, GSM_UPLINK_LEAD_SYMBOLS, bits, sizeof(bits));
}

void gsm_bit_writer_put(GSMBitWriter *writer, uint32_t value, uint32_t count) {
    for (uint32_t i = count; i-- > 0;) {
        size_t byte = writer->position / 8;
        uint8_t mask = 0x80 >> (writer->position % 8);

        if ((value >> i) & 1) {
            writer->data[byte] |= mask;
        } else {
            writer->data[byte] &= ~mask;
        }
        writer->position++;
    }
}

static bool gsm_bit_padding(size_t position) {
    return (GSM_MACBLOCK_PADDING >> (7 - (position % 8))) & 1;
}

void gsm_bit_writer_put_lh(GSMBitWriter *writer, bool high) {
    bool low = gsm_bit_padding(writer->position);

    gsm_bit_writer_put(writer, high ? !low : low, 1);
}

void gsm_bit_writer_pad(GSMBitWriter *writer, size_t bytes) {
    while (writer->position < bytes * 8)
        gsm_bit_writer_put_lh(writer, false);
}

uint32_t gsm_bit_reader_get(GSMBitReader *reader, uint32_t count) {
    uint32_t value = 0;

    for (uint32_t i = 0; i < count; i++) {
        bool bit = false;
        if (reader->position < reader->size) {
            bit = (reader->data[reader->position / 8] >> (7 - (reader->position % 8))) & 1;
        } else {
            reader->is_overrun = true;
        }
        value = (value << 1) | bit;
        reader->position++;
    }
    return value;
}

bool gsm_bit_reader_get_lh(GSMBitReader *reader) {
    bool low = gsm_bit_padding(reader->position);

    return gsm_bit_reader_get(reader, 1) != low;
}
