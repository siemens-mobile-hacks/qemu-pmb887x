/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/gsm/gsm-coding.h"

#define XCCH_BURST_CODED_BITS 114
#define XCCH_STEALING_FLAG_BIT 57
#define XCCH_STEALING_FLAG_BITS 2
#define XCCH_ERASED_BITS 60

typedef struct XCCHVector XCCHVector;
typedef struct RACHVector RACHVector;
typedef struct RACHExtendedVector RACHExtendedVector;
typedef struct PDTCHVector PDTCHVector;
typedef struct TCHVector TCHVector;

struct XCCHVector {
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    const char *bursts[GSM_XCCH_BLOCK_BURSTS];
};

struct PDTCHVector {
    size_t length;
    uint8_t block[GSM_PDTCH_BLOCK_BYTES_MAX];
    const char *bursts[GSM_XCCH_BLOCK_BURSTS];
};

/* '-' marks a bit of the block before or after. */
struct TCHVector {
    union {
        uint8_t data[GSM_FR_FRAME_BYTES];
        uint8_t block[GSM_XCCH_BLOCK_BYTES];
    };
    const char *bursts[GSM_TCH_BLOCK_BURSTS];
};

struct RACHVector {
    uint8_t ra;
    uint8_t bsic;
    const char *coded;
};

struct RACHExtendedVector {
    uint16_t ra;
    uint8_t bsic;
    const char *coded;
};

/* libosmocore tests/coding/coding_test.ok: the coded bits of each burst without the stealing flags. */
static const XCCHVector XCCH_VECTORS[] = {
    {
        .block = { 0x03, 0x03, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
        .bursts = {
            "100000010000100000000100000000000000000000101000010000001"
            "010000100000010000001000000101000010100000000000001000000",
            "000000010010000000010000000010000001000010100001000000000"
            "000000100000010000101000000000000000000001000000000001000",
            "000000000010000000010000100000000000001010000101000010100"
            "001000000101000000001001010000000000000100000010100001000",
            "010100000010000000000000100000010000000000000000000010000"
            "000010010000000010000001000000001000000000001000000000000",
        },
    },
    {
        .block = { 0xa3, 0xaf, 0x5f, 0xc6, 0x36, 0x43, 0x44, 0xab, 0xd9, 0x6d, 0x7d, 0x62, 0x24, 0xc9, 0xd2, 0x92, 0xfa, 0x27, 0x5d, 0x71, 0x7a, 0x59, 0xa8 },
        .bursts = {
            "100101111001010011001000001110111100100110011000010001010"
            "001010000001111000110110001010011010011101101010100000000",
            "101010010101101011000100001001011101101110100001100010101"
            "000000001101011111000011000010110011110101111111101010010",
            "001001110100011001111111100011010111101010110100100000010"
            "110111000100010000101000011001100101001000000011111111000",
            "100100110110111001001001101000011110001111000101111101011"
            "000101111010101001011000100010000011000011010010100001011",
        },
    },
    {
        .block = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17 },
        .bursts = {
            "111011100001111000010010111001000101001111000001010011101"
            "110111110010100101110100100110001010110111110101111000100",
            "001110111011000100010011110000011010111001101111100101001"
            "011000101000100010001101111101001010100111011101100010110",
            "000000001111110110011100001111111010110111011100100101101"
            "010101010010111011101110000010101000011111101110010011100",
            "110100100101000000000101110110000111001011111010101101110"
            "110110010111110101010011111011010010110000100000011111101",
        },
    },
};

/*
 * libosmocoding gsm0503_pdtch_encode() output for CS-2, CS-3 and CS-4 blocks: all 116 bits of each burst, the
 * stealing flags included. The last octet holds the 7, 3 and 7 bits that follow the whole octets.
 */
static const PDTCHVector PDTCH_VECTORS[] = {
    {
        .length = 33,
        .block = {
            0x45, 0x47, 0x4e, 0x55, 0x5c, 0x63, 0x6a, 0x71, 0x78, 0x7f, 0x86, 0x8d,
            0x94, 0x9b, 0xa2, 0xa9, 0xb0, 0xb7, 0xbe, 0xc5, 0xcc, 0xd3, 0xda, 0xe1,
            0xe8, 0xef, 0xf6, 0xfd, 0x04, 0x0b, 0x12, 0x19, 0x20, 0x27,
        },
        .bursts = {
            "1011111010110001001010111111110111001010010000110001011111"
            "1101111110000100111011000110011000001100100100111011101010",
            "1001101001101010111010000111010110010011010011011111011000"
            "0001001100100010100111110001111111110101011001010010001000",
            "1010100001011000010010100101101001000110000000000001110011"
            "0011101101111011011110100000101011100000001101101101011001",
            "1111100011011110100100110101000101011111110110000111001000"
            "0101111100100000010110000110011000111110010110110101111000",
        },
    },
    {
        .length = 39,
        .block = {
            0x47, 0x4a, 0x51, 0x58, 0x5f, 0x66, 0x6d, 0x74, 0x7b, 0x82, 0x89, 0x90,
            0x97, 0x9e, 0xa5, 0xac, 0xb3, 0xba, 0xc1, 0xc8, 0xcf, 0xd6, 0xdd, 0xe4,
            0xeb, 0xf2, 0xf9, 0x00, 0x07, 0x0e, 0x15, 0x1c, 0x23, 0x2a, 0x31, 0x38,
            0x3f, 0x46, 0x4d, 0x04,
        },
        .bursts = {
            "1001101111110100101010000001010100000100101011011001011000"
            "0010100110000000111001010010101111111101100001010111001010",
            "0100111000011101001001010100110001101111011000000001100001"
            "0010111101011110001010111011000111001111101010100110000101",
            "1101000111111010110100001110000110111000110000000011010110"
            "0100110111000000111111000111001001111110010100011100100000",
            "0110000001011110000000100101010010010001111101101100000000"
            "1010011011001110010111100010110111100000011100001000101011",
        },
    },
    {
        .length = 53,
        .block = {
            0x47, 0x4d, 0x54, 0x5b, 0x62, 0x69, 0x70, 0x77, 0x7e, 0x85, 0x8c, 0x93,
            0x9a, 0xa1, 0xa8, 0xaf, 0xb6, 0xbd, 0xc4, 0xcb, 0xd2, 0xd9, 0xe0, 0xe7,
            0xee, 0xf5, 0xfc, 0x03, 0x0a, 0x11, 0x18, 0x1f, 0x26, 0x2d, 0x34, 0x3b,
            0x42, 0x49, 0x50, 0x57, 0x5e, 0x65, 0x6c, 0x73, 0x7a, 0x81, 0x88, 0x8f,
            0x96, 0x9d, 0xa4, 0xab, 0xb2, 0x39,
        },
        .bursts = {
            "1001101100011001001110010011100110110001001100111001000110"
            "0001101111000110011011110100110001101100011001001110010011",
            "0100000000010110101110111110000101000100001111101011101000"
            "1101000100000111101011101111000001010101001011111011101011",
            "0100000101011110101111111110101010111111000000010101000000"
            "1000010100000010111110101010111111101010110101010000011101",
            "0000010001000100000100011011101011101110111010111011001111"
            "0110111011001011101110110100010001000001000100010100010001",
        },
    },
};

/* libosmocoding gsm0503_rach_ext_encode() output for an 8-bit RA. */
static const RACHVector RACH_VECTORS[] = {
    { 0x00, 0x00, "000000000000000011101001101001000011" },
    { 0x7A, 0x00, "001101110101010111011111001001110011" },
    { 0x7A, 0x3F, "001101110101010100110110100000110000" },
    { 0xE5, 0x1A, "110111101100011001011110100001111111" },
};

/* The output of gsm0503_rach_ext_encode() of libosmocoding. */
static const RACHExtendedVector RACH_EXTENDED_VECTORS[] = {
    { 0x000, 0x3F, "000000000000000000000000000000000000" },
    { 0x7F9, 0x07, "101011010101010010000000111010110001" },
    { 0x2A5, 0x2B, "001011110001000100001011011011111100" },
};

/*
 * libosmocore tests/coding/coding_test.ok: the 78 coded SCH bits of the information octets 03 03 01 00, BSIC 0 and
 * T1 = 1542, T2 = 0, T3' = 2, which is frame 2045784.
 */
#define SCH_VECTOR_BSIC 0
#define SCH_VECTOR_FRAME 2045784
#define SCH_CODED_HALF_BITS 39
#define SCH_TAIL_BITS 3
#define SCH_DATA_SECOND_START 106
static const char SCH_VECTOR_CODED[] =
    "111001110011000011100111001100001101001111000000000011010000011010110111111100";

/* Frames that carry SCH: the second frame of each group of ten in a 51-frame multiframe. */
static const uint32_t SCH_FRAMES[] = { 1, 11, 41, 51 * 26 + 21, GSM_HYPERFRAME_FRAMES - 51 + 31, 2045784 };

static size_t coded_bit_position(size_t bit) {
    return bit < XCCH_STEALING_FLAG_BIT ? bit : bit + XCCH_STEALING_FLAG_BITS;
}

static void test_xcch_encode(void) {
    for (size_t v = 0; v < ARRAY_SIZE(XCCH_VECTORS); v++) {
        uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];

        gsm_xcch_encode(XCCH_VECTORS[v].block, data);
        for (size_t burst = 0; burst < GSM_XCCH_BLOCK_BURSTS; burst++) {
            for (size_t bit = 0; bit < XCCH_BURST_CODED_BITS; bit++)
                g_assert_cmpuint(data[burst][coded_bit_position(bit)], ==, XCCH_VECTORS[v].bursts[burst][bit] == '1');
            for (size_t flag = 0; flag < XCCH_STEALING_FLAG_BITS; flag++)
                g_assert_cmpuint(data[burst][XCCH_STEALING_FLAG_BIT + flag], ==, 1);
        }
    }
}

static void test_xcch_decode_erased_bits(void) {
    for (size_t v = 0; v < ARRAY_SIZE(XCCH_VECTORS); v++) {
        uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
        uint8_t block[GSM_XCCH_BLOCK_BYTES];

        for (size_t burst = 0; burst < GSM_XCCH_BLOCK_BURSTS; burst++) {
            memset(soft_bits[burst], GSM_SOFT_BIT_ONE, GSM_BURST_DATA_BITS);
            for (size_t bit = 0; bit < XCCH_BURST_CODED_BITS; bit++) {
                bool one = XCCH_VECTORS[v].bursts[burst][bit] == '1';

                soft_bits[burst][coded_bit_position(bit)] = one ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
            }
        }
        memset(soft_bits[0], GSM_SOFT_BIT_UNKNOWN, XCCH_ERASED_BITS);

        g_assert_true(gsm_xcch_decode(soft_bits, block));
        g_assert_cmpmem(block, sizeof(block), XCCH_VECTORS[v].block, sizeof(XCCH_VECTORS[v].block));
    }
}

static void test_xcch_decode_rejects_parity_error(void) {
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t block[GSM_XCCH_BLOCK_BYTES] = { 0 };
    uint8_t other[GSM_XCCH_BLOCK_BYTES] = { 0 };

    other[0] = 0x01;
    gsm_xcch_encode(other, data);
    gsm_xcch_encode(XCCH_VECTORS[0].block, soft_bits);
    for (size_t burst = 0; burst < GSM_XCCH_BLOCK_BURSTS; burst++) {
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++) {
            uint8_t hard = burst < GSM_XCCH_BLOCK_BURSTS / 2 ? soft_bits[burst][bit] : data[burst][bit];

            soft_bits[burst][bit] = hard ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
        }
    }

    g_assert_false(gsm_xcch_decode(soft_bits, block));
}

static void pdtch_vector_soft_bits(
    const PDTCHVector *vector,
    uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    for (size_t burst = 0; burst < GSM_XCCH_BLOCK_BURSTS; burst++) {
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
            soft_bits[burst][bit] = vector->bursts[burst][bit] == '1' ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
    }
}

static void test_pdtch_encode(void) {
    for (size_t v = 0; v < ARRAY_SIZE(PDTCH_VECTORS); v++) {
        uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];

        gsm_pdtch_encode(PDTCH_VECTORS[v].block, PDTCH_VECTORS[v].length, data);
        for (size_t burst = 0; burst < GSM_XCCH_BLOCK_BURSTS; burst++) {
            for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
                g_assert_cmpuint(data[burst][bit], ==, PDTCH_VECTORS[v].bursts[burst][bit] == '1');
        }
    }
}

static void test_pdtch_decode(void) {
    for (size_t v = 0; v < ARRAY_SIZE(PDTCH_VECTORS); v++) {
        const PDTCHVector *vector = &PDTCH_VECTORS[v];
        uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
        uint8_t block[GSM_PDTCH_BLOCK_BYTES_MAX];

        pdtch_vector_soft_bits(vector, soft_bits);
        g_assert_cmpuint(gsm_pdtch_decode(soft_bits, block), ==, vector->length);
        g_assert_cmpmem(block, vector->length + 1, vector->block, vector->length + 1);
    }
}

/* CS-4 has no convolutional code: one wrong data bit leaves the parity unmatched. */
static void test_pdtch_decode_rejects_parity_error(void) {
    const PDTCHVector *vector = &PDTCH_VECTORS[ARRAY_SIZE(PDTCH_VECTORS) - 1];
    uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t block[GSM_PDTCH_BLOCK_BYTES_MAX];

    pdtch_vector_soft_bits(vector, soft_bits);
    soft_bits[1][0] ^= GSM_SOFT_BIT_ONE;
    g_assert_cmpuint(gsm_pdtch_decode(soft_bits, block), ==, 0);
}

/* libosmocore tests/coding/coding_test.ok: the data bits of each burst with the stealing flags. */
static const TCHVector SPEECH_VECTOR = {
    .data = {
        0xd0, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f,
        0x20,
    },
    .bursts = {
        "0-1-0-1-1-0-0-0-0-0-1-0-0-0-1-1-1-0-1-0-0-0-0-0-1-1-1-1-0-"
        "0-0-0-0-1-1-1-1-0-1-1-1-0-1-0-0-0-0-1-0-1-0-0-0-0-1-1-0-0-",
        "1-0-1-0-1-0-1-0-1-0-1-1-1-0-1-1-0-1-0-1-0-0-0-0-1-1-0-0-1-"
        "0-1-1-1-0-1-0-0-1-0-0-0-1-0-0-0-0-1-0-0-0-0-1-0-0-1-1-0-1-",
        "1-1-1-0-0-1-0-1-1-0-0-0-0-1-1-1-1-0-0-1-0-0-1-1-1-0-0-0-0-"
        "0-1-0-0-1-0-1-0-1-0-0-0-0-0-1-0-0-0-1-0-1-0-0-1-1-0-0-0-1-",
        "0-0-0-0-0-1-0-1-0-1-1-1-0-1-1-0-1-0-1-0-0-1-0-0-0-1-1-0-0-"
        "0-1-0-1-0-0-1-1-0-0-1-0-0-0-0-1-1-0-0-0-1-0-0-0-0-0-0-1-1-",
        "-0-0-1-0-1-0-1-0-1-0-0-0-1-1-1-1-0-0-1-0-1-0-0-0-0-1-0-1-0"
        "-0-1-1-0-0-0-1-1-1-1-1-1-1-0-1-1-1-1-1-1-1-1-0-1-0-1-1-0-0",
        "-1-0-1-0-1-0-1-1-0-1-1-0-0-0-0-1-0-1-0-1-0-0-0-0-0-1-0-0-0"
        "-0-1-0-1-1-1-1-0-1-1-0-1-1-1-0-1-0-0-0-1-0-0-0-1-0-1-0-1-1",
        "-1-0-0-1-1-0-1-1-0-0-0-1-1-1-1-0-1-1-0-1-0-0-0-0-0-1-1-1-0"
        "-0-1-0-1-1-0-0-0-1-0-1-0-1-1-0-0-0-1-1-0-1-0-1-1-1-1-0-1-0",
        "-0-1-0-1-1-0-1-0-0-1-1-0-0-0-1-1-1-1-1-0-0-1-1-0-1-1-0-0-0"
        "-1-0-0-0-0-1-0-0-1-1-1-1-1-0-1-0-1-1-0-1-1-1-0-0-1-0-0-1-1",
    },
};

static const TCHVector FACCH_VECTOR = {
    .block = {
        0xa3, 0xaf, 0x5f, 0x00, 0x36, 0x43, 0x44, 0xab, 0xd9, 0x6d, 0x7d, 0x62, 0x24, 0xc9, 0xd2, 0x92,
        0xfa, 0x27, 0x5d, 0x71, 0x7a, 0x59, 0xa8,
    },
    .bursts = {
        "1-0-0-1-1-0-0-0-0-0-1-0-0-1-1-1-1-0-1-0-0-1-1-0-0-0-0-0-0-"
        "1-0-0-0-0-0-1-0-0-0-1-1-0-0-0-0-1-0-0-1-1-1-0-0-0-0-0-0-0-",
        "0-1-1-0-0-0-0-1-1-0-0-0-1-1-0-0-1-0-1-1-1-1-0-0-1-0-1-1-1-"
        "1-0-0-0-0-1-1-1-1-1-0-0-1-0-0-0-1-0-1-1-0-1-0-1-1-0-0-1-1-",
        "0-1-0-1-1-0-0-1-0-1-1-1-1-0-1-0-0-1-1-0-1-1-0-0-1-0-0-0-0-"
        "1-1-1-1-0-1-0-1-0-0-0-0-0-1-1-1-0-1-1-1-1-0-0-0-1-1-0-1-1-",
        "1-0-0-1-0-1-1-1-0-0-1-0-1-1-0-0-1-1-0-1-1-0-0-0-1-1-0-0-1-"
        "1-0-1-1-0-0-1-0-0-1-1-1-1-0-0-0-0-0-0-1-1-1-1-0-0-0-1-1-1-",
        "-0-1-1-1-0-1-1-0-1-0-0-0-0-1-0-1-1-1-0-1-0-1-0-0-1-0-1-1-1"
        "-0-1-1-1-0-0-1-1-0-1-0-1-1-1-1-0-1-1-0-1-0-1-1-1-1-1-0-0-0",
        "-0-0-0-1-1-1-0-0-1-1-1-0-0-0-1-1-0-1-0-1-0-0-0-1-0-0-0-0-1"
        "-0-0-0-1-1-0-0-1-1-1-0-1-0-0-1-1-0-0-1-0-0-1-1-1-0-1-1-0-0",
        "-0-0-1-1-1-0-1-0-1-1-0-1-0-0-1-1-1-0-0-0-0-1-0-0-0-0-0-1-1"
        "-1-1-0-0-0-0-0-0-0-0-1-0-0-1-0-1-0-0-0-1-0-0-0-0-1-1-1-0-0",
        "-1-1-1-1-1-0-1-0-1-0-0-1-0-0-1-1-0-0-0-1-1-1-1-1-1-1-1-1-1"
        "-0-1-0-1-1-1-1-1-1-0-1-0-1-0-1-1-0-1-0-0-1-0-0-1-1-0-0-0-1",
    },
};

static void tch_assert_encoded(const TCHVector *vector, uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++) {
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++) {
            uint8_t expected = vector->bursts[burst][bit] == '-' ? UINT8_MAX : vector->bursts[burst][bit] - '0';
            g_assert_cmpuint(data[burst][bit], ==, expected);
        }
    }
}

static void test_tch_encode(void) {
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    GSMFrFrame frame;

    memset(data, UINT8_MAX, sizeof(data));
    memcpy(frame.data, SPEECH_VECTOR.data, sizeof(frame.data));
    gsm_tch_fs_encode(&frame, data);
    tch_assert_encoded(&SPEECH_VECTOR, data);

    memset(data, UINT8_MAX, sizeof(data));
    gsm_facch_encode(FACCH_VECTOR.block, data);
    tch_assert_encoded(&FACCH_VECTOR, data);
}

static GSMTchBlock tch_decode_vector(
    const TCHVector *vector,
    size_t erased_bits,
    GSMFrFrame *frame,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    const uint8_t *bursts[GSM_TCH_BLOCK_BURSTS];

    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++) {
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
            soft_bits[burst][bit] = vector->bursts[burst][bit] == '1' ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
        bursts[burst] = soft_bits[burst];
    }
    memset(&soft_bits[0][6], GSM_SOFT_BIT_UNKNOWN, erased_bits);
    return gsm_tch_decode(bursts, frame, block);
}

static void test_tch_decode(void) {
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame frame;

    g_assert_cmpint(tch_decode_vector(&SPEECH_VECTOR, 20, &frame, block), ==, GSM_TCH_BLOCK_SPEECH);
    g_assert_cmpmem(frame.data, sizeof(frame.data), SPEECH_VECTOR.data, sizeof(SPEECH_VECTOR.data));
    g_assert_cmpint(tch_decode_vector(&FACCH_VECTOR, 20, &frame, block), ==, GSM_TCH_BLOCK_FACCH);
    g_assert_cmpmem(block, sizeof(block), FACCH_VECTOR.block, sizeof(FACCH_VECTOR.block));
}

/* osmo-bts sends a block without speech as zero bits, parity included, to make the receiver discard it. */
static void test_tch_decode_rejects_empty_block(void) {
    uint8_t soft_bits[GSM_BURST_DATA_BITS] = { 0 };
    const uint8_t *bursts[GSM_TCH_BLOCK_BURSTS];
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame frame;

    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++)
        bursts[burst] = soft_bits;
    g_assert_cmpint(gsm_tch_decode(bursts, &frame, block), ==, GSM_TCH_BLOCK_BAD);
}

static void test_rach_decode(void) {
    for (size_t v = 0; v < ARRAY_SIZE(RACH_VECTORS); v++) {
        uint8_t soft_bits[GSM_RACH_CODED_BITS];
        uint8_t ra = 0;

        for (size_t bit = 0; bit < GSM_RACH_CODED_BITS; bit++)
            soft_bits[bit] = RACH_VECTORS[v].coded[bit] == '1' ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;

        g_assert_true(gsm_rach_decode(soft_bits, RACH_VECTORS[v].bsic, &ra));
        g_assert_cmphex(ra, ==, RACH_VECTORS[v].ra);
        g_assert_false(gsm_rach_decode(soft_bits, RACH_VECTORS[v].bsic ^ 1, &ra));
    }
}

static void test_sch_encode(void) {
    GSMBurst burst;

    gsm_sch_burst(&burst, SCH_VECTOR_BSIC, SCH_VECTOR_FRAME);
    for (size_t bit = 0; bit < SCH_CODED_HALF_BITS; bit++) {
        g_assert_cmpuint(burst.bits[SCH_TAIL_BITS + bit], ==, SCH_VECTOR_CODED[bit] == '1');
        g_assert_cmpuint(burst.bits[SCH_DATA_SECOND_START + bit], ==,
            SCH_VECTOR_CODED[SCH_CODED_HALF_BITS + bit] == '1');
    }
}

static void test_sch_decode(void) {
    for (uint8_t bsic = 0; bsic <= GSM_BSIC_MAX; bsic++) {
        for (size_t f = 0; f < ARRAY_SIZE(SCH_FRAMES); f++) {
            uint32_t frame_number = 0;
            uint8_t decoded_bsic = 0;
            GSMBurst burst;

            gsm_sch_burst(&burst, bsic, SCH_FRAMES[f]);
            g_assert_true(gsm_sch_decode(&burst, &decoded_bsic, &frame_number));
            g_assert_cmpuint(decoded_bsic, ==, bsic);
            g_assert_cmpuint(frame_number, ==, SCH_FRAMES[f]);
        }
    }
}

static void test_sch_decode_rejects_parity_error(void) {
    uint32_t frame_number;
    uint8_t bsic;
    GSMBurst burst;

    gsm_sch_burst(&burst, SCH_VECTOR_BSIC, SCH_VECTOR_FRAME);
    for (size_t bit = 0; bit < SCH_CODED_HALF_BITS; bit += 3)
        burst.bits[SCH_TAIL_BITS + bit] ^= 1;
    g_assert_false(gsm_sch_decode(&burst, &bsic, &frame_number));
}

static void test_rach_encode(void) {
    for (size_t v = 0; v < ARRAY_SIZE(RACH_VECTORS); v++) {
        uint8_t coded[GSM_RACH_CODED_BITS];

        gsm_rach_encode(RACH_VECTORS[v].ra, RACH_VECTORS[v].bsic, coded);
        for (size_t bit = 0; bit < GSM_RACH_CODED_BITS; bit++)
            g_assert_cmpuint(coded[bit], ==, RACH_VECTORS[v].coded[bit] == '1');
    }
}

static void test_rach_extended_encode(void) {
    for (size_t v = 0; v < ARRAY_SIZE(RACH_EXTENDED_VECTORS); v++) {
        uint8_t coded[GSM_RACH_CODED_BITS];

        gsm_rach_extended_encode(RACH_EXTENDED_VECTORS[v].ra, RACH_EXTENDED_VECTORS[v].bsic, coded);
        for (size_t bit = 0; bit < GSM_RACH_CODED_BITS; bit++)
            g_assert_cmpuint(coded[bit], ==, RACH_EXTENDED_VECTORS[v].coded[bit] == '1');
    }
}

/* The access burst the mobile builds must be found and decoded by the uplink receiver of the network. */
static void test_uplink_access_burst(void) {
    for (size_t v = 0; v < ARRAY_SIZE(RACH_VECTORS); v++) {
        uint8_t coded[GSM_RACH_CODED_BITS];
        uint8_t soft_bits[GSM_RACH_CODED_BITS];
        GSMUplinkBurst uplink;
        size_t start = 0;
        uint8_t ra = 0;

        gsm_rach_encode(RACH_VECTORS[v].ra, RACH_VECTORS[v].bsic, coded);
        gsm_uplink_access_burst(&uplink, coded);
        g_assert_true(gsm_uplink_find_access_burst(&uplink, &start));
        g_assert_cmpuint(start, ==, GSM_UPLINK_LEAD_SYMBOLS);
        gsm_uplink_access_burst_data(&uplink, start, soft_bits);
        g_assert_true(gsm_rach_decode(soft_bits, RACH_VECTORS[v].bsic, &ra));
        g_assert_cmphex(ra, ==, RACH_VECTORS[v].ra);
    }
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/gsm-coding/xcch-encode", test_xcch_encode);
    g_test_add_func("/gsm-coding/xcch-decode-erased-bits", test_xcch_decode_erased_bits);
    g_test_add_func("/gsm-coding/xcch-decode-rejects-parity-error", test_xcch_decode_rejects_parity_error);
    g_test_add_func("/gsm-coding/pdtch-encode", test_pdtch_encode);
    g_test_add_func("/gsm-coding/pdtch-decode", test_pdtch_decode);
    g_test_add_func("/gsm-coding/pdtch-decode-rejects-parity-error", test_pdtch_decode_rejects_parity_error);
    g_test_add_func("/gsm-coding/tch-encode", test_tch_encode);
    g_test_add_func("/gsm-coding/tch-decode", test_tch_decode);
    g_test_add_func("/gsm-coding/tch-decode-rejects-empty-block", test_tch_decode_rejects_empty_block);
    g_test_add_func("/gsm-coding/rach-decode", test_rach_decode);
    g_test_add_func("/gsm-coding/sch-encode", test_sch_encode);
    g_test_add_func("/gsm-coding/sch-decode", test_sch_decode);
    g_test_add_func("/gsm-coding/sch-decode-rejects-parity-error", test_sch_decode_rejects_parity_error);
    g_test_add_func("/gsm-coding/rach-encode", test_rach_encode);
    g_test_add_func("/gsm-coding/rach-extended-encode", test_rach_extended_encode);
    g_test_add_func("/gsm-coding/uplink-access-burst", test_uplink_access_burst);
    return g_test_run();
}
