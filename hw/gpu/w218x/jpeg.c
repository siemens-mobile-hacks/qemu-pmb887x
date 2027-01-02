/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define LEVEL_SHIFT 128
#define DCT_FACTORS 8
#define ROW_FRACTION_BITS 4
#define ROW_ROUNDING 18
#define ROW_SHIFT 5
#define COLUMN_ROUNDING 254
#define COLUMN_SHIFT 9
#define BYPASS_PIXEL_BITS 5
#define BYPASS_PIXEL_SHIFT 4
#define BYPASS_HELD_BITS 6
#define RECIPROCAL_SHIFT 8
#define RECIPROCALS_PER_WRITE 4
#define HUFFMAN_LENGTHS 16
#define AC_SYMBOLS 162
#define AC_END_OF_BLOCK 0x00
#define AC_ZERO_RUN 0xF0
#define AC_MAGNITUDE_BITS_MAX 10
#define ZERO_RUN_LENGTH 16
#define MARKER_PREFIX 0xFF
#define MARKER_RESTART 0xD0
#define MARKER_RESTART_NUMBERS 8
#define MARKER_END_OF_IMAGE 0xD9
#define MARKER_BYTES 2
#define RESTART_UNIT_MCUS 4
#define WORD_BYTES 4
#define LUMA_BLOCKS 4
#define COEFFICIENT_RUN_SHIFT 12
#define COEFFICIENT_LEVEL_MASK 0xFFF

typedef struct HuffmanTable HuffmanTable;

/* Lengths and symbols as in a DHT segment. */
struct HuffmanTable {
    const uint8_t *counts;
    const uint8_t *symbols;
};

/* An entry k stands for the factor cos(k * pi / 16) / 2 of a sample, a negative one for its opposite. */
static const int8_t DCT_MATRIX[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE] = {
    { 4, 4, 4, 4, 4, 4, 4, 4 },
    { 1, 3, 5, 7, -7, -5, -3, -1 },
    { 2, 6, -6, -2, -2, -6, 6, 2 },
    { 3, -7, -1, -5, 5, 1, 7, -3 },
    { 4, -4, -4, 4, 4, -4, -4, 4 },
    { 5, -1, 7, 3, -3, -7, 1, -5 },
    { 6, -2, 2, -6, -6, 2, -2, 6 },
    { 7, -5, 3, -1, 1, -3, 5, -7 },
};

static const uint8_t ZIGZAG[W218X_JPEG_COEFFICIENTS] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

/* Measured on a W2182: every component uses the luminance tables of ITU-T T.81 Annex K. */
static const uint8_t DC_COUNTS[HUFFMAN_LENGTHS] = { 0, 1, 5, 1, 1, 1, 1, 1, 1 };
static const uint8_t DC_VALUES[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
static const uint8_t AC_COUNTS[HUFFMAN_LENGTHS] = { 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 125 };
static const uint8_t AC_VALUES[AC_SYMBOLS] = {
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0,
    0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
    0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5,
    0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
    0xF9, 0xFA,
};

static const HuffmanTable DC_TABLE = { .counts = DC_COUNTS, .symbols = DC_VALUES };
static const HuffmanTable AC_TABLE = { .counts = AC_COUNTS, .symbols = AC_VALUES };

static uint32_t jpeg_get_mode(W218xState *s) {
    return s->image_path.config.control & W218X_JM_CONTROL_JM_CTL_MODE;
}

static void jpeg_flush(W218xState *s) {
    W218xJpeg *jpeg = &s->jpeg;
    bool is_swapped = (s->image_path.config.control & W218X_JM_CONTROL_JM_CTL_BIGENDIAN) != 0;

    for (uint32_t i = 0; is_swapped && i < jpeg->burst_bytes; i += WORD_BYTES)
        stl_be_p(&jpeg->burst[i], ldl_le_p(&jpeg->burst[i]));
    w218x_image_path_write_output(s, jpeg->burst, jpeg->burst_bytes);
    jpeg->burst_bytes = 0;
}

/* Measured on a W2182: the stream reaches the output channel in bursts of four words. */
static void jpeg_write_byte(W218xState *s, uint8_t value) {
    W218xJpeg *jpeg = &s->jpeg;

    jpeg->burst[jpeg->burst_bytes++] = value;
    jpeg->stream_bytes++;
    if (jpeg->burst_bytes == sizeof(jpeg->burst))
        jpeg_flush(s);
}

static void jpeg_write_bits(W218xState *s, uint32_t value, uint32_t count) {
    W218xJpeg *jpeg = &s->jpeg;

    jpeg->bits = (jpeg->bits << count) | (value & ((1U << count) - 1));
    jpeg->bit_count += count;
    while (jpeg->bit_count >= 8) {
        jpeg->bit_count -= 8;
        uint8_t byte = jpeg->bits >> jpeg->bit_count;
        jpeg_write_byte(s, byte);
        if (byte == MARKER_PREFIX)
            jpeg_write_byte(s, 0);
    }
}

static void jpeg_write_symbol(W218xState *s, const HuffmanTable *table, uint8_t symbol) {
    const uint8_t *symbols = table->symbols;
    uint32_t code = 0;

    for (uint32_t length = 1; length <= HUFFMAN_LENGTHS; length++) {
        uint32_t count = table->counts[length - 1];
        const uint8_t *found = memchr(symbols, symbol, count);
        if (found) {
            jpeg_write_bits(s, code + (found - symbols), length);
            return;
        }
        symbols += count;
        code = (code + count) << 1;
    }
    g_assert_not_reached();
}

static uint32_t jpeg_get_magnitude_bits(int value) {
    return 32 - clz32(abs(value));
}

static void jpeg_write_magnitude(W218xState *s, int value, uint32_t bits) {
    jpeg_write_bits(s, value < 0 ? value - 1 : value, bits);
}

/*
 * Measured on a W2182: the chip multiplies with shifts and adds, and each term loses its fraction. products[k] are
 * about 32 * cos(k * pi / 16) / 2 of the samples. This gives every coefficient recorded from the chip exactly.
 */
static void jpeg_multiply_samples(const int *samples, int products[DCT_FACTORS][W218X_JPEG_BLOCK_SIZE]) {
    for (uint32_t i = 0; i < W218X_JPEG_BLOCK_SIZE; i++) {
        int sample = samples[i];

        products[1][i] = ((63 * sample) >> 2) - ((7 * sample) >> 7);
        products[2][i] = 14 * sample + ((3 * sample) >> 2) + (sample >> 5);
        products[3][i] = 14 * sample - ((3 * sample) >> 2) + ((7 * sample) >> 7);
        products[4][i] = ((23 * sample) >> 1) - ((3 * sample) >> 4);
        products[5][i] = ((71 * sample) >> 3) + ((7 * sample) >> 9);
        products[6][i] = 6 * sample + (sample >> 3) - (sample >> 9);
        products[7][i] = ((25 * sample) >> 3) - (sample >> 8);
    }
}

/* Transforms the columns of the input. */
static void jpeg_transform_columns(
    const int input[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE],
    int rounding,
    int shift,
    int output[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE]
) {
    int sums[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE] = { };

    for (uint32_t y = 0; y < W218X_JPEG_BLOCK_SIZE; y++) {
        int products[DCT_FACTORS][W218X_JPEG_BLOCK_SIZE];

        jpeg_multiply_samples(input[y], products);
        for (uint32_t v = 0; v < W218X_JPEG_BLOCK_SIZE; v++) {
            const int *product = products[abs(DCT_MATRIX[v][y])];
            int sign = DCT_MATRIX[v][y] < 0 ? -1 : 1;

            for (uint32_t x = 0; x < W218X_JPEG_BLOCK_SIZE; x++)
                sums[v][x] += sign * product[x];
        }
    }
    for (uint32_t v = 0; v < W218X_JPEG_BLOCK_SIZE; v++) {
        for (uint32_t x = 0; x < W218X_JPEG_BLOCK_SIZE; x++)
            output[v][x] = (sums[v][x] + rounding) >> shift;
    }
}

static void jpeg_transform(W218xState *s, const uint8_t *pixels, uint32_t pitch, int level_shift, int *coefficients) {
    int samples[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE];
    int rows[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE];
    int transposed_rows[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE];
    int columns[W218X_JPEG_BLOCK_SIZE][W218X_JPEG_BLOCK_SIZE];

    for (uint32_t y = 0; y < W218X_JPEG_BLOCK_SIZE; y++) {
        for (uint32_t x = 0; x < W218X_JPEG_BLOCK_SIZE; x++)
            samples[x][y] = (pixels[y * pitch + x] - level_shift) * (1 << ROW_FRACTION_BITS);
    }
    jpeg_transform_columns(samples, ROW_ROUNDING, ROW_SHIFT, transposed_rows);
    for (uint32_t y = 0; y < W218X_JPEG_BLOCK_SIZE; y++) {
        for (uint32_t u = 0; u < W218X_JPEG_BLOCK_SIZE; u++)
            rows[y][u] = transposed_rows[u][y];
    }
    jpeg_transform_columns(rows, COLUMN_ROUNDING, COLUMN_SHIFT, columns);
    memcpy(coefficients, columns, sizeof(columns));
    for (uint32_t v = 0; v < W218X_JPEG_BLOCK_SIZE; v++)
        s->jpeg.held_coefficients[v] = columns[v][W218X_JPEG_BLOCK_SIZE - 1];
}

/*
 * Measured on a W2182: the pixels replace the low bits of the transform output. Its other bits hold the last
 * coefficient of the row from the last transformed block, also after a reset of the codec.
 */
static void jpeg_bypass_transform(
    W218xState *s,
    const uint8_t *pixels,
    uint32_t pitch,
    int level_shift,
    int *coefficients
) {
    for (uint32_t y = 0; y < W218X_JPEG_BLOCK_SIZE; y++) {
        uint32_t held = extract32(s->jpeg.held_coefficients[y], BYPASS_PIXEL_BITS, BYPASS_HELD_BITS);

        for (uint32_t x = 0; x < W218X_JPEG_BLOCK_SIZE; x++) {
            int sample = pixels[y * pitch + x] - level_shift;
            coefficients[y * W218X_JPEG_BLOCK_SIZE + x] =
                (held << BYPASS_PIXEL_BITS) | extract32(sample, BYPASS_PIXEL_SHIFT, BYPASS_PIXEL_BITS);
        }
    }
}

/* Measured on a W2182: the product with the reciprocal of the divisor is cut towards zero. */
static int jpeg_quantize(int coefficient, uint8_t reciprocal) {
    return coefficient * reciprocal / (1 << RECIPROCAL_SHIFT);
}

static void jpeg_encode_dc(W218xState *s, enum W218xJpegComponent component, int dc) {
    int difference = dc - s->jpeg.previous_dc[component];

    s->jpeg.previous_dc[component] = dc;
    uint32_t bits = jpeg_get_magnitude_bits(difference);
    jpeg_write_symbol(s, &DC_TABLE, bits);
    jpeg_write_magnitude(s, difference, bits);
}

/* Measured on a W2182: a level of 11 bits, which only the bypass of the transform gives, loses its top bit. */
static void jpeg_encode_ac(W218xState *s, const int *levels) {
    uint32_t zeros = 0;

    for (uint32_t i = 1; i < W218X_JPEG_COEFFICIENTS; i++) {
        if (!levels[i]) {
            zeros++;
            continue;
        }
        for (; zeros >= ZERO_RUN_LENGTH; zeros -= ZERO_RUN_LENGTH)
            jpeg_write_symbol(s, &AC_TABLE, AC_ZERO_RUN);
        uint32_t bits = MIN(jpeg_get_magnitude_bits(levels[i]), AC_MAGNITUDE_BITS_MAX);
        jpeg_write_symbol(s, &AC_TABLE, (zeros << 4) | bits);
        jpeg_write_magnitude(s, levels[i], bits);
        zeros = 0;
    }
    if (zeros)
        jpeg_write_symbol(s, &AC_TABLE, AC_END_OF_BLOCK);
}

static void jpeg_write_coefficient(W218xState *s, uint32_t zeros, int level) {
    uint32_t code = (zeros << COEFFICIENT_RUN_SHIFT) | (level & COEFFICIENT_LEVEL_MASK);

    jpeg_write_byte(s, code >> 8);
    jpeg_write_byte(s, code);
}

/*
 * Measured on a W2182: the DC level, then every other level with the zeros before it. 16 zeros have their own code. A
 * zero code ends the block unless its last level is not zero.
 */
static void jpeg_write_coefficients(W218xState *s, const int *levels) {
    uint32_t zeros = 0;

    jpeg_write_coefficient(s, 0, levels[0]);
    for (uint32_t i = 1; i < W218X_JPEG_COEFFICIENTS; i++) {
        if (!levels[i]) {
            zeros++;
            continue;
        }
        for (; zeros >= ZERO_RUN_LENGTH; zeros -= ZERO_RUN_LENGTH)
            jpeg_write_coefficient(s, ZERO_RUN_LENGTH - 1, 0);
        jpeg_write_coefficient(s, zeros, levels[i]);
        zeros = 0;
    }
    if (zeros)
        jpeg_write_coefficient(s, 0, 0);
}

static void jpeg_encode_block(
    W218xState *s,
    uint32_t mode,
    enum W218xJpegComponent component,
    const uint8_t *pixels,
    uint32_t pitch
) {
    enum W218xJpegTable table = component == W218X_JPEG_Y ? W218X_JPEG_TABLE_LUMA : W218X_JPEG_TABLE_CHROMA;
    const uint8_t *reciprocals = s->jpeg.latched_reciprocals[table];
    int level_shift = mode == W218X_JM_CONTROL_JM_CTL_MODE_MPEG_DIFF_ENCODE ? 0 : LEVEL_SHIFT;
    int coefficients[W218X_JPEG_COEFFICIENTS];
    int levels[W218X_JPEG_COEFFICIENTS];

    if (s->mm[W218X_IDCT_CONTROL / 4] & W218X_IDCT_CONTROL_DCT_BYPASS) {
        jpeg_bypass_transform(s, pixels, pitch, level_shift, coefficients);
    } else {
        jpeg_transform(s, pixels, pitch, level_shift, coefficients);
    }
    for (uint32_t i = 0; i < W218X_JPEG_COEFFICIENTS; i++)
        levels[i] = jpeg_quantize(coefficients[ZIGZAG[i]], reciprocals[i]);

    switch (mode) {
        case W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE:
            jpeg_encode_dc(s, component, levels[0]);
            jpeg_encode_ac(s, levels);
            break;
        case W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE_DC:
            jpeg_encode_dc(s, component, levels[0]);
            break;
        default:
            jpeg_write_coefficients(s, levels);
            break;
    }
}

static void jpeg_publish_count(W218xState *s) {
    s->mm[W218X_JM_JPEG_CNT / 4] = s->jpeg.stream_bytes / WORD_BYTES;
}

static void jpeg_pad_byte(W218xState *s) {
    if (s->jpeg.bit_count)
        jpeg_write_bits(s, UINT32_MAX, 8 - s->jpeg.bit_count);
}

static void jpeg_write_marker(W218xState *s, uint8_t marker) {
    jpeg_write_byte(s, MARKER_PREFIX);
    jpeg_write_byte(s, marker);
}

static void jpeg_restart(W218xState *s, uint32_t number) {
    jpeg_pad_byte(s);
    jpeg_write_marker(s, MARKER_RESTART + number % MARKER_RESTART_NUMBERS);
    memset(s->jpeg.previous_dc, 0, sizeof(s->jpeg.previous_dc));
}

static void jpeg_start_image(W218xState *s, uint32_t mode) {
    s->jpeg.stream_bytes = 0;
    if (mode == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE)
        memset(s->jpeg.previous_dc, 0, sizeof(s->jpeg.previous_dc));
}

void w218x_jpeg_encode_mcu(W218xState *s, uint32_t index, const W218xMcu *mcu) {
    uint32_t mode = jpeg_get_mode(s);
    uint32_t restart_units = s->image_path.config.control & W218X_JM_CONTROL_JM_CTL_RESTART_FREQ;
    uint32_t restart_mcus = (restart_units >> W218X_JM_CONTROL_JM_CTL_RESTART_FREQ_SHIFT) * RESTART_UNIT_MCUS;

    if (!index) {
        jpeg_start_image(s, mode);
    } else if (mode == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE && restart_mcus && index % restart_mcus == 0) {
        jpeg_restart(s, index / restart_mcus - 1);
    }
    for (uint32_t block = 0; block < LUMA_BLOCKS; block++) {
        uint32_t offset = (block / 2) * W218X_JPEG_BLOCK_SIZE * W218X_MCU_PIXELS + (block % 2) * W218X_JPEG_BLOCK_SIZE;
        jpeg_encode_block(s, mode, W218X_JPEG_Y, &mcu->luma[offset], W218X_MCU_PIXELS);
    }
    jpeg_encode_block(s, mode, W218X_JPEG_CB, mcu->chroma[0], W218X_JPEG_BLOCK_SIZE);
    jpeg_encode_block(s, mode, W218X_JPEG_CR, mcu->chroma[1], W218X_JPEG_BLOCK_SIZE);
    jpeg_publish_count(s);
}

static bool jpeg_has_stream(uint32_t mode) {
    return mode == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE || mode == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE_DC;
}

/*
 * Measured on a W2182: bytes FF fill the stream up to a whole number of words before the end marker. The coefficient
 * modes never end their image, so their last incomplete burst stays in the codec.
 */
bool w218x_jpeg_finish_image(W218xState *s) {
    W218xJpeg *jpeg = &s->jpeg;
    uint32_t mode = jpeg_get_mode(s);
    bool has_end_marker = (s->image_path.config.control & W218X_JM_CONTROL_JM_CTL_ENABLE_EOI) != 0;

    if (mode == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW)
        return true;
    if (!jpeg_has_stream(mode))
        return false;

    jpeg_pad_byte(s);
    while ((jpeg->stream_bytes + (has_end_marker ? MARKER_BYTES : 0)) % WORD_BYTES)
        jpeg_write_byte(s, MARKER_PREFIX);
    if (has_end_marker)
        jpeg_write_marker(s, MARKER_END_OF_IMAGE);
    jpeg_flush(s);
    jpeg_publish_count(s);
    return true;
}

/* The reciprocals arrive in zigzag order, the first one in the high byte. */
void w218x_jpeg_write_table(W218xState *s, uint32_t value) {
    W218xJpeg *jpeg = &s->jpeg;
    uint32_t table =
        (s->mm[W218X_JM_CONTROL / 4] & W218X_JM_CONTROL_JM_QTABLE_SELECT) >> W218X_JM_CONTROL_JM_QTABLE_SELECT_SHIFT;

    if (table < W218X_JPEG_TABLES)
        stl_be_p(&jpeg->reciprocals[table][jpeg->table_index], value);
    jpeg->table_index = (jpeg->table_index + RECIPROCALS_PER_WRITE) % W218X_JPEG_COEFFICIENTS;
}

/* Measured on a W2182: a table written while a macroblock is encoded applies to the next one. */
void w218x_jpeg_latch_tables(W218xState *s) {
    memcpy(s->jpeg.latched_reciprocals, s->jpeg.reciprocals, sizeof(s->jpeg.reciprocals));
}

/* Measured on a W2182: JM_SOFT_RESET does not clear JM_JPEG_CNT. */
void w218x_jpeg_reset_stream(W218xState *s) {
    W218xJpeg *jpeg = &s->jpeg;

    memset(jpeg->previous_dc, 0, sizeof(jpeg->previous_dc));
    jpeg->bits = 0;
    jpeg->bit_count = 0;
    jpeg->burst_bytes = 0;
}

void w218x_jpeg_reset(W218xState *s) {
    w218x_jpeg_reset_stream(s);
    s->jpeg.table_index = 0;
    s->jpeg.stream_bytes = 0;
    jpeg_publish_count(s);
}
