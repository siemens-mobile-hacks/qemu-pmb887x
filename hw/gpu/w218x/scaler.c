/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "regs.h"
#include "w218x.h"

#define ZOOM_UNIT 16
#define ZOOM_TAPS 4
#define ZOOM_WEIGHT_SHIFT 7
#define ZOOM_WEIGHT_STEP (128 / ZOOM_UNIT)
#define FETCH_BYTES 4
#define SCALE_SHIFTS 4
#define SCALE_TAPS 5
#define CHROMA_WIDTH (W218X_MCU_PIXELS / 2)

typedef struct ScaleFilter ScaleFilter;
typedef struct ZoomLine ZoomLine;

/*
 * Measured on a W2182 with noise images: the taps start one pixel left of every reduced group and skip @skipped pixels
 * and lines. Left of the image the pixel @left_edge repeats. All lines of the group have the same weight.
 */
struct ScaleFilter {
    uint8_t taps[SCALE_TAPS];
    uint8_t taps_count;
    uint8_t taps_sum;
    uint8_t skipped;
    uint8_t left_edge;
};

/* One line of input pixels from column @first on. */
struct ZoomLine {
    int first;
    uint8_t pixels[ZOOM_UNIT + ZOOM_TAPS];
};

static const ScaleFilter LUMA_FILTERS[SCALE_SHIFTS] = {
    [1] = { .taps = { 1, 2, 1 }, .taps_count = 3, .taps_sum = 4, .left_edge = 1 },
    [2] = { .taps = { 1, 2, 2, 2, 1 }, .taps_count = 5, .taps_sum = 8 },
    [3] = { .taps = { 1, 2, 2, 2, 1 }, .taps_count = 5, .taps_sum = 8, .skipped = 4 },
};

static const ScaleFilter CHROMA_FILTERS[SCALE_SHIFTS] = {
    [1] = { .taps = { 1, 2, 1 }, .taps_count = 3, .taps_sum = 4, .left_edge = 1 },
    [2] = { .taps = { 1, 1, 1, 1 }, .taps_count = 4, .taps_sum = 4 },
    [3] = { .taps = { 1, 1, 1, 1 }, .taps_count = 4, .taps_sum = 4, .skipped = 4 },
};

/* Measured on a W2182: weights in 1/128 for the positions n/16 between two pixels; positions above 8 mirror them. */
static const int8_t SHARP_WEIGHTS[ZOOM_UNIT / 2 + 1][ZOOM_TAPS] = {
    { 0, 127, 0, 0 },
    { -2, 123, 8, -1 },
    { -4, 117, 17, -3 },
    { -6, 111, 26, -4 },
    { -7, 104, 35, -5 },
    { -8, 97, 44, -6 },
    { -8, 89, 53, -7 },
    { -8, 80, 62, -7 },
    { -8, 71, 71, -8 },
};

static bool zoom_is_sharp(uint32_t mode, bool is_chroma) {
    return mode == W218X_DZ_CNTL_MODE_SHARP || (mode == W218X_DZ_CNTL_MODE_SHARP_LUMA && !is_chroma);
}

static void zoom_get_weights(uint32_t mode, bool is_chroma, uint32_t position, int weights[ZOOM_TAPS]) {
    if (zoom_is_sharp(mode, is_chroma)) {
        bool is_mirrored = position > ZOOM_UNIT / 2;
        const int8_t *row = SHARP_WEIGHTS[is_mirrored ? ZOOM_UNIT - position : position];
        for (uint32_t tap = 0; tap < ZOOM_TAPS; tap++)
            weights[tap] = row[is_mirrored ? ZOOM_TAPS - 1 - tap : tap];
        if (is_chroma)
            weights[0] = weights[ZOOM_TAPS - 1] = 0;
        return;
    }

    int right = mode == W218X_DZ_CNTL_MODE_REPEAT ? 0 : ZOOM_WEIGHT_STEP * position;
    weights[0] = 0;
    weights[1] = INT8_MAX - right;
    weights[2] = right;
    weights[3] = 0;
}

/* Measured on a W2182: a line is fetched in words; right of its last word that word repeats. */
static void zoom_fetch_line(
    W218xState *s,
    const W218xZoomInput *input,
    uint32_t plane,
    uint32_t line,
    uint32_t width,
    ZoomLine *fetched
) {
    int fetched_width = ROUND_UP(width, FETCH_BYTES);
    int start = MAX(fetched->first, 0);
    int end = MIN(fetched->first + (int) sizeof(fetched->pixels), fetched_width);
    uint8_t last_word[FETCH_BYTES];

    if (end > start) {
        w218x_rtdma_transfer_read_line(s, input->source, plane, line, start, &fetched->pixels[start - fetched->first],
            end - start);
    }
    if (fetched->first < 0)
        fetched->pixels[0] = fetched->pixels[1];
    if (end == fetched->first + (int) sizeof(fetched->pixels))
        return;
    w218x_rtdma_transfer_read_line(s, input->source, plane, line, fetched_width - FETCH_BYTES, last_word, FETCH_BYTES);
    for (int column = MAX(end, start); column < fetched->first + (int) sizeof(fetched->pixels); column++)
        fetched->pixels[column - fetched->first] = last_word[column % FETCH_BYTES];
}

static uint8_t zoom_filter_pixel(const uint8_t *pixels, const int weights[ZOOM_TAPS]) {
    int sum = 1 << (ZOOM_WEIGHT_SHIFT - 1);

    for (uint32_t tap = 0; tap < ZOOM_TAPS; tap++)
        sum += weights[tap] * pixels[tap];
    return MIN(MAX(sum >> ZOOM_WEIGHT_SHIFT, 0), UINT8_MAX);
}

static void zoom_enlarge_line(
    W218xState *s,
    const W218xZoomInput *input,
    uint32_t plane,
    uint32_t line,
    uint32_t out_width,
    uint8_t *out
) {
    bool is_chroma = plane > 0;
    uint32_t mode = input->control & W218X_DZ_CNTL_MODE;
    uint32_t width = is_chroma ? DIV_ROUND_UP(input->source->config.width, 2) : input->source->config.width;
    uint32_t first_x = input->source->block_x * out_width;
    ZoomLine fetched = { .first = (int) (first_x * input->pixels / ZOOM_UNIT) - 1 };

    zoom_fetch_line(s, input, plane, line, width, &fetched);
    for (uint32_t x = 0; x < out_width; x++) {
        uint32_t position = (first_x + x) * input->pixels;
        int weights[ZOOM_TAPS];
        zoom_get_weights(mode, is_chroma, position % ZOOM_UNIT, weights);
        out[x] = zoom_filter_pixel(&fetched.pixels[(int) (position / ZOOM_UNIT) - 1 - fetched.first], weights);
    }
}

static void zoom_enlarge_plane(
    W218xState *s,
    const W218xZoomInput *input,
    uint32_t plane,
    uint32_t end_line,
    uint32_t width,
    uint32_t lines,
    uint8_t *out
) {
    bool is_interpolated = (input->control & W218X_DZ_CNTL_V_FILTER) != 0;
    uint8_t fetched[2][W218X_MCU_PIXELS];
    uint32_t fetched_line = UINT32_MAX;

    for (uint32_t y = 0; y < lines; y++) {
        uint32_t position = (input->source->block_y * lines + y) * input->pixels;
        uint32_t top = position / ZOOM_UNIT;
        uint32_t bottom_weight = is_interpolated ? position % ZOOM_UNIT * ZOOM_WEIGHT_STEP : 0;
        if (top != fetched_line) {
            zoom_enlarge_line(s, input, plane, top, width, fetched[0]);
            zoom_enlarge_line(s, input, plane, MIN(top + 1, end_line - 1), width, fetched[1]);
            fetched_line = top;
        }
        for (uint32_t x = 0; x < width; x++) {
            uint32_t sum = fetched[0][x] * (128 - bottom_weight) + fetched[1][x] * bottom_weight;
            out[y * width + x] = sum >> ZOOM_WEIGHT_SHIFT;
        }
    }
}

void w218x_scaler_enlarge(W218xState *s, const W218xZoomInput *input, W218xMcu *mcu) {
    bool is_yuv420 = mcu->chroma_lines < W218X_MCU_PIXELS;
    uint32_t chroma_end_line = is_yuv420 ? DIV_ROUND_UP(input->end_line, 2) : input->end_line;

    zoom_enlarge_plane(s, input, 0, input->end_line, W218X_MCU_PIXELS, W218X_MCU_PIXELS, mcu->luma);
    for (uint32_t i = 0; i < W218X_MCU_CHROMAS; i++)
        zoom_enlarge_plane(s, input, i + 1, chroma_end_line, CHROMA_WIDTH, mcu->chroma_lines, mcu->chroma[i]);
}

/*
 * Measured on a W2182: a 4:2:0 line is the average of two 4:2:2 lines, rounded down. The zoom hands its lines over in
 * another order: there each half of an output line is the average of both halves of one input line.
 */
void w218x_scaler_halve_chroma(W218xMcu *mcu, bool is_enlarged) {
    uint32_t half = CHROMA_WIDTH / 2;

    for (uint32_t i = 0; i < W218X_MCU_CHROMAS; i++) {
        uint8_t *plane = mcu->chroma[i];
        for (uint32_t y = 0; y < W218X_MCU_PIXELS / 2; y++) {
            uint8_t line[CHROMA_WIDTH];
            for (uint32_t x = 0; x < CHROMA_WIDTH; x++) {
                uint32_t first = 2 * y * CHROMA_WIDTH + x;
                uint32_t second = first + CHROMA_WIDTH;
                if (is_enlarged) {
                    first = (2 * y + x / half) * CHROMA_WIDTH + x % half;
                    second = first + half;
                }
                line[x] = (plane[first] + plane[second]) / 2;
            }
            memcpy(&plane[y * CHROMA_WIDTH], line, CHROMA_WIDTH);
        }
    }
    mcu->chroma_lines = W218X_MCU_PIXELS / 2;
}

static uint8_t scale_get_pixel(const ScaleFilter *filter, const uint8_t *line, const uint8_t *left, int column) {
    if (column >= 0)
        return line[column];
    return left ? *left : line[filter->left_edge];
}

/* @left holds the last column of the block on the left, NULL at the left end of the image. */
static uint32_t scale_reduce_plane(
    const ScaleFilter *filter,
    const uint8_t *in,
    const uint8_t *left,
    uint32_t width,
    uint32_t lines,
    uint32_t shift,
    uint8_t *out
) {
    uint32_t step = 1 << shift;
    uint32_t total = filter->taps_sum * (step - filter->skipped);
    uint32_t size = 0;

    if (!shift) {
        memcpy(out, in, width * lines);
        return width * lines;
    }
    for (uint32_t y = 0; y < lines; y += step) {
        for (uint32_t x = 0; x < width; x += step) {
            uint32_t sum = total / 2;
            for (uint32_t line = y + filter->skipped; line < y + step; line++) {
                for (uint32_t tap = 0; tap < filter->taps_count; tap++) {
                    int column = (int) (x + filter->skipped + tap) - 1;
                    sum += filter->taps[tap] *
                        scale_get_pixel(filter, &in[line * width], left ? &left[line] : NULL, column);
                }
            }
            out[size++] = sum / total;
        }
    }
    return size;
}

static void scale_save_last_column(const uint8_t *in, uint32_t width, uint32_t lines, uint8_t *column) {
    for (uint32_t line = 0; line < lines; line++)
        column[line] = in[line * width + width - 1];
}

W218xReducedMcu w218x_scaler_reduce(W218xScaler *scaler, const W218xMcu *mcu, uint32_t shift, bool is_line_start) {
    W218xReducedMcu reduced;
    const uint8_t *left = is_line_start ? NULL : scaler->left_luma;

    reduced.luma_size = scale_reduce_plane(&LUMA_FILTERS[shift], mcu->luma, left, W218X_MCU_PIXELS, W218X_MCU_PIXELS,
        shift, reduced.luma);
    scale_save_last_column(mcu->luma, W218X_MCU_PIXELS, W218X_MCU_PIXELS, scaler->left_luma);
    for (uint32_t i = 0; i < W218X_MCU_CHROMAS; i++) {
        left = is_line_start ? NULL : scaler->left_chroma[i];
        reduced.chroma_size = scale_reduce_plane(&CHROMA_FILTERS[shift], mcu->chroma[i], left, CHROMA_WIDTH,
            mcu->chroma_lines, shift, reduced.chroma[i]);
        scale_save_last_column(mcu->chroma[i], CHROMA_WIDTH, mcu->chroma_lines, scaler->left_chroma[i]);
    }
    return reduced;
}
