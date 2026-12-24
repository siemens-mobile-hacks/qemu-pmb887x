/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define DCT_SIZE 8
#define BLOCK_PIXELS 16
#define LEVEL_SHIFT 128
#define MATRIX_FRACTION_BITS 12
/* Measured on a W2182: with 4 bits less than 1 % of the coefficients differ by one, and only with a divisor near 1. */
#define ROW_FRACTION_BITS 4
#define RECIPROCAL_SHIFT 8
#define RECIPROCALS_PER_WRITE 4
#define HUFFMAN_LENGTHS 16
#define AC_SYMBOLS 162
#define AC_END_OF_BLOCK 0x00
#define AC_ZERO_RUN 0xF0
#define ZERO_RUN_LENGTH 16
#define MARKER_PREFIX 0xFF
#define MARKER_END_OF_IMAGE 0xD9
#define STREAM_ALIGN 4

typedef struct HuffmanTable HuffmanTable;

/* Lengths and symbols as in a DHT segment. */
struct HuffmanTable {
    const uint8_t *counts;
    const uint8_t *symbols;
};

static const int16_t DCT_MATRIX[DCT_SIZE][DCT_SIZE] = {
    { 1448, 1448, 1448, 1448, 1448, 1448, 1448, 1448 },
    { 2009, 1703, 1138, 400, -400, -1138, -1703, -2009 },
    { 1892, 784, -784, -1892, -1892, -784, 784, 1892 },
    { 1703, -400, -2009, -1138, 1138, 2009, 400, -1703 },
    { 1448, -1448, -1448, 1448, 1448, -1448, -1448, 1448 },
    { 1138, -2009, 400, 1703, -1703, -400, 2009, -1138 },
    { 784, -1892, 1892, -784, -784, 1892, -1892, 784 },
    { 400, -1138, 1703, -2009, 2009, -1703, 1138, -400 },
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

static void jpeg_write_byte(W218xState *s, uint8_t value) {
    W218xJpeg *jpeg = &s->jpeg;
    W218xRtdmaPlanes output = w218x_rtdma_get_planes(s, W218X_RTDMA_VP_WR, jpeg->buffer);

    if (jpeg->buffer_bytes == output.pitch * output.lines) {
        w218x_rtdma_finish_buffer(s, W218X_RTDMA_VP_WR, jpeg->buffer);
        jpeg->buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VP_WR, jpeg->buffer);
        jpeg->buffer_bytes = 0;
        output = w218x_rtdma_get_planes(s, W218X_RTDMA_VP_WR, jpeg->buffer);
    }

    uint8_t *memory = w218x_get_memory(s, output.y + jpeg->buffer_bytes, 1);
    if (memory) {
        *memory = value;
        w218x_memory_written(s, memory, 1);
    }
    jpeg->buffer_bytes++;
    jpeg->stream_bytes++;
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

static void jpeg_write_magnitude(W218xState *s, int value) {
    jpeg_write_bits(s, value < 0 ? value - 1 : value, jpeg_get_magnitude_bits(value));
}

static void jpeg_transform(const uint8_t *pixels, uint32_t pitch, int *coefficients) {
    int rows[DCT_SIZE][DCT_SIZE];
    int row_shift = MATRIX_FRACTION_BITS - ROW_FRACTION_BITS;
    int column_shift = MATRIX_FRACTION_BITS + ROW_FRACTION_BITS;

    for (uint32_t y = 0; y < DCT_SIZE; y++) {
        for (uint32_t u = 0; u < DCT_SIZE; u++) {
            int sum = 1 << (row_shift - 1);
            for (uint32_t x = 0; x < DCT_SIZE; x++)
                sum += DCT_MATRIX[u][x] * (pixels[y * pitch + x] - LEVEL_SHIFT);
            rows[y][u] = sum >> row_shift;
        }
    }
    for (uint32_t v = 0; v < DCT_SIZE; v++) {
        for (uint32_t u = 0; u < DCT_SIZE; u++) {
            int sum = 1 << (column_shift - 1);
            for (uint32_t y = 0; y < DCT_SIZE; y++)
                sum += DCT_MATRIX[v][y] * rows[y][u];
            coefficients[v * DCT_SIZE + u] = sum >> column_shift;
        }
    }
}

/* Measured on a W2182: the product with the reciprocal of the divisor is cut towards zero. */
static int jpeg_quantize(int coefficient, uint8_t reciprocal) {
    return coefficient * reciprocal / (1 << RECIPROCAL_SHIFT);
}

static void jpeg_encode_block(
    W218xState *s,
    enum W218xJpegComponent component,
    const uint8_t *pixels,
    uint32_t pitch
) {
    enum W218xJpegTable table = component == W218X_JPEG_Y ? W218X_JPEG_TABLE_LUMA : W218X_JPEG_TABLE_CHROMA;
    const uint8_t *reciprocals = s->jpeg.reciprocals[table];
    int coefficients[W218X_JPEG_COEFFICIENTS];

    jpeg_transform(pixels, pitch, coefficients);

    int dc = jpeg_quantize(coefficients[0], reciprocals[0]);
    int difference = dc - s->jpeg.previous_dc[component];
    s->jpeg.previous_dc[component] = dc;
    jpeg_write_symbol(s, &DC_TABLE, jpeg_get_magnitude_bits(difference));
    jpeg_write_magnitude(s, difference);

    uint32_t zeros = 0;
    for (uint32_t i = 1; i < W218X_JPEG_COEFFICIENTS; i++) {
        int value = jpeg_quantize(coefficients[ZIGZAG[i]], reciprocals[i]);
        if (!value) {
            zeros++;
            continue;
        }
        for (; zeros >= ZERO_RUN_LENGTH; zeros -= ZERO_RUN_LENGTH)
            jpeg_write_symbol(s, &AC_TABLE, AC_ZERO_RUN);
        jpeg_write_symbol(s, &AC_TABLE, (zeros << 4) | jpeg_get_magnitude_bits(value));
        jpeg_write_magnitude(s, value);
        zeros = 0;
    }
    if (zeros)
        jpeg_write_symbol(s, &AC_TABLE, AC_END_OF_BLOCK);
}

static void jpeg_publish_count(W218xState *s) {
    s->mm[W218X_JM_JPEG_CNT / 4] = s->jpeg.stream_bytes / STREAM_ALIGN;
}

void w218x_jpeg_encode_block_row(W218xState *s, const W218xImage *image) {
    uint32_t chroma_pitch = image->width / 2;

    for (uint32_t x = 0; x < image->width; x += BLOCK_PIXELS) {
        for (uint32_t block = 0; block < 4; block++) {
            uint32_t block_x = x + (block & 1) * DCT_SIZE;
            uint32_t block_y = (block >> 1) * DCT_SIZE;
            jpeg_encode_block(s, W218X_JPEG_Y, &image->y[block_y * image->width + block_x], image->width);
        }
        jpeg_encode_block(s, W218X_JPEG_CB, &image->u[x / 2], chroma_pitch);
        jpeg_encode_block(s, W218X_JPEG_CR, &image->v[x / 2], chroma_pitch);
    }
    jpeg_publish_count(s);
}

void w218x_jpeg_start(W218xState *s) {
    W218xJpeg *jpeg = &s->jpeg;

    memset(jpeg->previous_dc, 0, sizeof(jpeg->previous_dc));
    jpeg->bits = 0;
    jpeg->bit_count = 0;
    jpeg->buffer = w218x_rtdma_get_first_buffer(s, W218X_RTDMA_VP_WR);
    jpeg->buffer_bytes = 0;
    jpeg->stream_bytes = 0;
    jpeg_publish_count(s);
}

/* Measured on a W2182: bytes FF fill the stream up to a whole number of words before the end marker. */
void w218x_jpeg_finish(W218xState *s) {
    W218xJpeg *jpeg = &s->jpeg;

    if (jpeg->bit_count)
        jpeg_write_bits(s, UINT32_MAX, 8 - jpeg->bit_count);
    while ((jpeg->stream_bytes + 2) % STREAM_ALIGN)
        jpeg_write_byte(s, MARKER_PREFIX);
    jpeg_write_byte(s, MARKER_PREFIX);
    jpeg_write_byte(s, MARKER_END_OF_IMAGE);
    jpeg_publish_count(s);
    w218x_rtdma_finish_buffer(s, W218X_RTDMA_VP_WR, jpeg->buffer);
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

void w218x_jpeg_reset(W218xState *s) {
    s->jpeg.table_index = 0;
    s->jpeg.stream_bytes = 0;
    jpeg_publish_count(s);
}
