/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define CHANNEL_REGISTERS (W218X_GAMMA_VALUE1_GREEN - W218X_GAMMA_VALUE1)
#define SEGMENTS 8
#define SEGMENT_SIZE 32
#define SLOPE_BITS 3
#define POINT_BITS 8
#define POINTS_PER_REGISTER 4
/* Measured on a W2182: the gamma input of a pixel in an RGB format has its two low bits set. */
#define RGB_LOW_BITS 3

/* The codes of GAMMA_SLOPE. */
enum GammaSlope {
    SLOPE_2 = 1,
    SLOPE_3 = 2,
    SLOPE_4 = 3,
    SLOPE_HALF = 4,
    SLOPE_QUARTER = 5,
};

static uint32_t gamma_scale(uint32_t value, enum GammaSlope slope) {
    switch (slope) {
        case SLOPE_2:
            return value * 2;
        case SLOPE_3:
            return value * 3;
        case SLOPE_4:
            return value * 4;
        case SLOPE_HALF:
            return value / 2;
        case SLOPE_QUARTER:
            return value / 4;
        default:
            return value;
    }
}

/* The output at the end of @segment. */
static uint32_t gamma_get_point(W218xState *s, uint32_t registers, uint32_t segment) {
    uint32_t points = s->mm[(W218X_GAMMA_VALUE1 + registers) / 4 + segment / POINTS_PER_REGISTER];

    return extract32(points, segment % POINTS_PER_REGISTER * POINT_BITS, POINT_BITS);
}

static void gamma_build_curve(W218xState *s, uint32_t channel) {
    uint32_t registers = channel * CHANNEL_REGISTERS;
    uint32_t slopes = s->mm[(W218X_GAMMA_SLOPE + registers) / 4];
    uint32_t start = 0;

    for (uint32_t segment = 0; segment < SEGMENTS; segment++) {
        uint32_t end = gamma_get_point(s, registers, segment);
        enum GammaSlope slope = extract32(slopes, segment * SLOPE_BITS, SLOPE_BITS);

        for (uint32_t i = 0; i < SEGMENT_SIZE; i++)
            s->layers.gamma[channel][segment * SEGMENT_SIZE + i] = MIN(start + gamma_scale(i, slope), end);
        start = end;
    }
}

void w218x_gamma_begin_frame(W218xState *s) {
    s->layers.gamma_control = s->mm[W218X_GAMMA_CNTL / 4];
    if (!(s->layers.gamma_control & (W218X_GAMMA_CNTL_GRAPHIC_EN | W218X_GAMMA_CNTL_OV1_EN)))
        return;
    for (uint32_t channel = 0; channel < W218X_COLOR_CHANNELS; channel++)
        gamma_build_curve(s, channel);
}

void w218x_gamma_correct(W218xState *s, W218xColor *colors, uint32_t count, bool is_rgb) {
    uint8_t low_bits = is_rgb ? RGB_LOW_BITS : 0;

    for (uint32_t i = 0; i < count; i++) {
        colors[i] = (W218xColor) {
            .red = s->layers.gamma[0][colors[i].red | low_bits],
            .green = s->layers.gamma[1][colors[i].green | low_bits],
            .blue = s->layers.gamma[2][colors[i].blue | low_bits],
        };
    }
}
