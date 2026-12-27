/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define BRUSH_SIZE 8
#define BRUSH_MONO_ROW_BYTES 4
/* Measured on a W2182: an 8x8 brush starts at a multiple of its size. */
#define BRUSH_MONO_BYTES (BRUSH_SIZE * BRUSH_MONO_ROW_BYTES)
#define BRUSH_COLOR_BYTES (BRUSH_SIZE * BRUSH_SIZE * 2)
#define PEN_BITS 32

#define ALPHA_MAX 15
#define ALPHA_WEIGHT_BITS 4
#define ARGB1555_ALPHA 8
#define SCALE_WEIGHT_BITS 4
#define SCALE_WEIGHT_ONE (1 << SCALE_WEIGHT_BITS)
#define SCALE_WEIGHT_SHIFT (W218X_2D_SCALE_BITS - SCALE_WEIGHT_BITS)
/* Measured on a W2182: a scaled operation takes its source positions in quarter pixels. */
#define SCALE_POSITION_UNIT (W218X_2D_SCALE_ONE / 4)

#define CHANNELS_MAX 4

enum Compare {
    COMPARE_FALSE = 0,
    COMPARE_TRUE = 1,
    COMPARE_DRAW_ON_EQUAL = 4,
    COMPARE_DRAW_ON_NOT_EQUAL = 5,
    COMPARE_FLIP_ON_EQUAL = 7,
};

enum CompareSource {
    COMPARE_SOURCE_DST = 0,
    COMPARE_SOURCE_SRC = 1,
    COMPARE_SOURCE_SRC_AND_DST = 2,
    COMPARE_SOURCE_HILITE = 3,
};

enum Blend {
    BLEND_GLOBAL_ALPHA = 0,
    BLEND_ZERO = 1,
    BLEND_SRC2_ALPHA = 2,
    BLEND_DST_ALPHA = 3,
    BLEND_ALPHA_PLANE = 4,
};

struct Channel {
    uint8_t shift;
    uint8_t bits;
};

struct PixelFormat {
    uint32_t weight_masks[2];
    uint8_t channel_count;
    struct Channel channels[CHANNELS_MAX];
};

/* The colour of one input of the raster operation. Transparent pixels keep the destination. */
struct Input {
    uint32_t color;
    bool is_transparent;
};

/*
 * The channels are red, green, blue and alpha, in the order of the GLOBAL_ALPHA bytes. The channels of a weight mask
 * have room above them for a multiplication by a weight.
 */
static const struct PixelFormat PIXEL_FORMATS[] = {
    [DST_DATATYPE_8BPP] = { { 0x00FF }, 1, { { 0, 8 } } },
    [DST_DATATYPE_ARGB1555] = { { 0x7C1F, 0x83E0 }, 4, { { 10, 5 }, { 5, 5 }, { 0, 5 }, { 15, 1 } } },
    [DST_DATATYPE_RGB565] = { { 0xF81F, 0x07E0 }, 3, { { 11, 5 }, { 5, 6 }, { 0, 5 } } },
    [DST_DATATYPE_ARGB4444] = { { 0x0F0F, 0xF0F0 }, 4, { { 8, 4 }, { 4, 4 }, { 0, 4 }, { 12, 4 } } },
};

static uint8_t memory_read8(W218xState *s, uint32_t address) {
    const uint8_t *memory = w218x_get_memory(s, address, 1);
    return memory ? *memory : 0;
}

static uint16_t memory_read16(W218xState *s, uint32_t address) {
    const uint8_t *memory = w218x_get_memory(s, address, 2);
    return memory ? lduw_le_p(memory) : 0;
}

static uint32_t surface_get_index(const W218x2dSurface *surface, int x, int y) {
    return (uint32_t) y * surface->pitch + x;
}

static uint32_t surface_read(W218xState *s, const W218x2dSurface *surface, int x, int y) {
    uint32_t index = surface_get_index(surface, x, y);

    if (s->d2.operation.dst_bits == 8)
        return memory_read8(s, surface->offset + index);
    return memory_read16(s, surface->offset + index * 2);
}

static void destination_write(W218xState *s, int x, int y, uint32_t color) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t bytes = op->dst_bits / 8;
    uint8_t *memory = w218x_get_memory(s, op->dst.offset + surface_get_index(&op->dst, x, y) * bytes, bytes);

    if (!memory || op->is_write_disabled)
        return;
    if (bytes == 1) {
        *memory = color;
    } else {
        stw_le_p(memory, color);
    }
    w218x_memory_written(s, memory, bytes);
}

static struct Input mono_to_color(W218xState *s, bool is_set, bool is_opaque, uint32_t frgd_reg, uint32_t bkgd_reg) {
    return (struct Input) {
        .color = s->mm[(is_set ? frgd_reg : bkgd_reg) / 4],
        .is_transparent = !is_set && !is_opaque,
    };
}

static struct Input brush_read_mono(W218xState *s, bool is_set, bool is_opaque) {
    return mono_to_color(s, is_set, is_opaque, W218X_DP_BRUSH_FRGD_CLR, W218X_DP_BRUSH_BKGD_CLR);
}

static struct Input brush_read(W218xState *s, int x, int y) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t offset = s->mm[W218X_BRUSH_OFFSET / 4];
    uint32_t origin = s->mm[W218X_BRUSH_Y_X / 4];
    uint32_t column = (x + (origin & W218X_BRUSH_Y_X_BRUSH_X)) % BRUSH_SIZE;
    uint32_t row = (y + ((origin & W218X_BRUSH_Y_X_BRUSH_Y) >> W218X_BRUSH_Y_X_BRUSH_Y_SHIFT)) % BRUSH_SIZE;

    switch (op->brush) {
        case BRUSH_8X8_MONO_OPAQUE:
        case BRUSH_8X8_MONO_TRANSPARENT: {
            uint32_t row_offset = QEMU_ALIGN_DOWN(offset, BRUSH_MONO_BYTES) + row * BRUSH_MONO_ROW_BYTES;
            uint8_t bits = revbit8(memory_read8(s, row_offset));

            return brush_read_mono(s, bits & BIT(column), op->brush == BRUSH_8X8_MONO_OPAQUE);
        }

        case BRUSH_32X1_MONO_OPAQUE:
        case BRUSH_32X1_MONO_TRANSPARENT: {
            uint8_t pen_bit = s->d2.pen_bit % PEN_BITS;
            uint8_t bits = revbit8(memory_read8(s, offset + pen_bit / 8));

            s->d2.pen_bit = pen_bit + 1;
            return brush_read_mono(s, bits & BIT(pen_bit % 8), op->brush == BRUSH_32X1_MONO_OPAQUE);
        }

        case BRUSH_8X8_COLOR: {
            uint32_t pixel_offset = (row * BRUSH_SIZE + column) * 2;
            uint16_t color = memory_read16(s, QEMU_ALIGN_DOWN(offset, BRUSH_COLOR_BYTES) + pixel_offset);

            return (struct Input) { .color = op->is_lsb_first ? color : bswap16(revbit16(color)) };
        }

        default:
            return (struct Input) { .color = s->mm[W218X_DP_BRUSH_FRGD_CLR / 4] };
    }
}

static uint32_t host_data_read(W218x2d *d2) {
    uint32_t value = extract32(d2->host_shifter, 0, d2->operation.host_bits);

    d2->host_shifter >>= d2->operation.host_bits;
    d2->host_shifter_bits -= d2->operation.host_bits;
    return value;
}

static uint32_t source_read_memory(W218xState *s, int x, int y) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t index = surface_get_index(&op->src, x, y);

    if (op->src_source == SOURCE_MEM_LINEAR)
        index = surface_get_index(&op->src, op->src.x, op->src.y) + op->line * op->line_pixels + op->pixel;

    int64_t bit = (int64_t) (int32_t) index * op->src_bits;
    uint32_t address = op->src.offset + (bit >> 3);

    if (op->src_bits == 16)
        return memory_read16(s, address);
    return extract32(memory_read8(s, address), bit & 7, op->src_bits);
}

static uint16_t grey4_to_rgb565(uint32_t level) {
    uint32_t red_blue = (level << 1) | (level >> 3);
    uint32_t green = (level << 2) | (level >> 2);

    return (red_blue << 11) | (green << 5) | red_blue;
}

static struct Input source_convert(W218xState *s, uint32_t value) {
    const W218x2dOperation *op = &s->d2.operation;

    switch (op->src_datatype) {
        case SRC_DATATYPE_MONO_OPAQUE:
        case SRC_DATATYPE_MONO_TRANSPARENT:
            return mono_to_color(
                s,
                value,
                op->src_datatype == SRC_DATATYPE_MONO_OPAQUE,
                W218X_DP_SRC_FRGD_CLR,
                W218X_DP_SRC_BKGD_CLR
            );
        case SRC_DATATYPE_4BPP:
            return (struct Input) { .color = op->is_e2 ? value : grey4_to_rgb565(value) };
        default:
            return (struct Input) { .color = value };
    }
}

static uint32_t rop3_execute(uint8_t rop3, uint32_t pattern, uint32_t source, uint32_t destination) {
    uint32_t result = 0;

    for (uint32_t code = 0; code < 8; code++) {
        if (rop3 & BIT(code)) {
            result |= ((code & 4) ? pattern : ~pattern) & ((code & 2) ? source : ~source) &
                ((code & 1) ? destination : ~destination);
        }
    }
    return result;
}

static bool compare_passes(enum Compare function, uint32_t difference) {
    switch (function) {
        case COMPARE_TRUE:
            return false;
        case COMPARE_DRAW_ON_EQUAL:
            return difference == 0;
        case COMPARE_DRAW_ON_NOT_EQUAL:
            return difference != 0;
        default:
            return true;
    }
}

/* Returns false when the pixel keeps the destination. */
static bool color_compare(W218xState *s, uint32_t source, uint32_t destination, uint32_t *color) {
    uint32_t control = s->mm[W218X_CLR_CMP_CNTL / 4];
    uint32_t mask = s->mm[W218X_CLR_CMP_MSK / 4] & MAKE_64BIT_MASK(0, s->d2.operation.dst_bits);
    uint32_t src_difference = (source ^ s->mm[W218X_CLR_CMP_CLR_SRC / 4]) & mask;
    uint32_t dst_difference = (destination ^ s->mm[W218X_CLR_CMP_CLR_DST / 4]) & mask;
    enum Compare src_function = control & W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC;
    enum Compare dst_function =
        (control & W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST) >> W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_SHIFT;
    enum CompareSource compare_source =
        (control & W218X_CLR_CMP_CNTL_CLR_CMP_SRC) >> W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SHIFT;
    bool is_src_passed = compare_passes(src_function, src_difference);
    bool is_dst_passed = dst_function != COMPARE_FLIP_ON_EQUAL && compare_passes(dst_function, dst_difference);

    switch (compare_source) {
        case COMPARE_SOURCE_DST:
            return is_dst_passed;

        case COMPARE_SOURCE_SRC:
            if (src_function == COMPARE_FLIP_ON_EQUAL && src_difference == 0)
                *color = source ^ s->mm[W218X_DP_SRC_FRGD_CLR / 4];
            return is_src_passed;

        case COMPARE_SOURCE_SRC_AND_DST:
            return is_src_passed && is_dst_passed;

        case COMPARE_SOURCE_HILITE:
            *color = s->mm[(is_src_passed ? W218X_DP_BRUSH_BKGD_CLR : W218X_DP_BRUSH_FRGD_CLR) / 4];
            return is_src_passed || is_dst_passed;
    }
    return true;
}

static int channel_get(const struct Channel *channel, uint32_t color) {
    return extract32(color, channel->shift, channel->bits);
}

static uint32_t channel_set(const struct Channel *channel, uint32_t color, int value) {
    return deposit32(color, channel->shift, channel->bits, value);
}

static int pixel_get_alpha(enum W218x2dDstDatatype datatype, uint32_t color) {
    switch (datatype) {
        case DST_DATATYPE_ARGB1555:
            return (color & BIT(15)) ? ARGB1555_ALPHA : 0;
        case DST_DATATYPE_ARGB4444:
            return extract32(color, 12, 4);
        default:
            return 0;
    }
}

static int blend_get_factor(
    const W218x2dOperation *op,
    enum Blend blend,
    bool is_inverted,
    int global_alpha,
    uint32_t src1,
    uint32_t src2,
    uint32_t destination
) {
    int factor = 0;

    switch (blend) {
        case BLEND_GLOBAL_ALPHA:
            factor = global_alpha;
            break;
        case BLEND_ZERO:
            break;
        case BLEND_SRC2_ALPHA:
            factor = pixel_get_alpha(op->dst_datatype, src2);
            break;
        case BLEND_DST_ALPHA:
            factor = pixel_get_alpha(op->dst_datatype, destination);
            break;
        case BLEND_ALPHA_PLANE:
            factor = extract32(src1, 0, 4);
            break;
    }
    return is_inverted ? ALPHA_MAX - factor : factor;
}

static uint32_t e2_combine(W218xState *s, uint32_t src1, uint32_t src2, uint32_t destination) {
    const W218x2dOperation *op = &s->d2.operation;
    const struct PixelFormat *format = &PIXEL_FORMATS[op->dst_datatype];
    uint32_t control = s->mm[W218X_E2_ARITHMETIC_CNTL / 4];
    enum Blend src_blend = (control & W218X_E2_ARITHMETIC_CNTL_SRCBLEND) >> W218X_E2_ARITHMETIC_CNTL_SRCBLEND_SHIFT;
    enum Blend dst_blend = (control & W218X_E2_ARITHMETIC_CNTL_DSTBLEND) >> W218X_E2_ARITHMETIC_CNTL_DSTBLEND_SHIFT;
    bool is_src_inverted = control & W218X_E2_ARITHMETIC_CNTL_SRCBLEND_INV;
    bool is_dst_inverted = control & W218X_E2_ARITHMETIC_CNTL_DSTBLEND_INV;
    uint32_t result = 0;

    for (int i = 0; i < format->channel_count; i++) {
        const struct Channel *channel = &format->channels[i];
        int alpha = extract32(s->mm[W218X_GLOBAL_ALPHA / 4], i * 8, 4);
        int src_factor = blend_get_factor(op, src_blend, is_src_inverted, alpha, src1, src2, destination);
        int dst_factor = blend_get_factor(op, dst_blend, is_dst_inverted, alpha, src1, src2, destination);
        int a = channel_get(channel, src1);
        int b = channel_get(channel, src2);
        int d = channel_get(channel, destination);
        int value = 0;

        switch (op->e2_opcode) {
            case E2_GLOBAL_ALPHA_ADD_SRC2:
                value = b + alpha;
                break;
            case E2_GLOBAL_ALPHA_SUB_SRC2:
                value = b - alpha;
                break;
            case E2_SRC1_ADD_SRC2:
                value = a + b;
                break;
            case E2_SRC1_SUB_SRC2:
                value = b - a;
                break;
            case E2_DST_SADDBLEND_SRC2:
                value = src_factor ? (b * (src_factor + 1) + d * (ALPHA_MAX - src_factor)) >> ALPHA_WEIGHT_BITS : d;
                break;
            case E2_DST_CADDBLEND_SRC2:
                value = (b * (src_factor + 1) + d * (dst_factor + 1)) >> ALPHA_WEIGHT_BITS;
                break;
            case E2_DST_CSUBBLEND_SRC2:
                value = (b * (src_factor + 1) - d * (dst_factor + 1)) >> ALPHA_WEIGHT_BITS;
                break;
            default:
                break;
        }
        if (control & W218X_E2_ARITHMETIC_CNTL_CLAMP)
            value = MIN(MAX(value, 0), (1 << channel->bits) - 1);
        result = channel_set(channel, result, value);
    }
    return result;
}

static uint32_t e2_interpolate(const W218x2dOperation *op, uint32_t first, uint32_t second, uint32_t weight) {
    const struct PixelFormat *format = &PIXEL_FORMATS[op->dst_datatype];
    uint32_t result = 0;

    for (size_t i = 0; i < ARRAY_SIZE(format->weight_masks); i++) {
        uint32_t mask = format->weight_masks[i];
        uint32_t sum = (first & mask) * (SCALE_WEIGHT_ONE - weight) + (second & mask) * weight;
        result |= (sum >> SCALE_WEIGHT_BITS) & mask;
    }
    return result;
}

static uint32_t e2_interpolate_row(W218xState *s, int x, int row) {
    const W218x2dOperation *op = &s->d2.operation;
    int column = x >> W218X_2D_SCALE_BITS;

    return e2_interpolate(
        op,
        surface_read(s, &op->src, column, row),
        surface_read(s, &op->src, column + 1, row),
        extract32(x, SCALE_WEIGHT_SHIFT, SCALE_WEIGHT_BITS)
    );
}

/* Measured on a W2182: SRC_X_Y starts the upper source row of every pixel, SRC2_X_Y the lower one. */
static uint32_t e2_scale(W218xState *s) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t increment = s->mm[W218X_SRC_INC / 4];
    int column = op->dst_step.pixel_x ? op->pixel : op->line;
    int row = op->dst_step.pixel_x ? op->line : op->pixel;
    int x_offset = column * (increment & W218X_SRC_INC_SRC_XINC);
    int y_offset = row * ((increment & W218X_SRC_INC_SRC_YINC) >> W218X_SRC_INC_SRC_YINC_SHIFT);
    int x = op->src.x * SCALE_POSITION_UNIT + x_offset;
    int y = op->src.y * SCALE_POSITION_UNIT + y_offset;

    if (op->e2_opcode == E2_STRETCH_SRC2)
        return surface_read(s, &op->src, x >> W218X_2D_SCALE_BITS, y >> W218X_2D_SCALE_BITS);

    int lower_x = op->src2.x * SCALE_POSITION_UNIT + x_offset;
    int lower_y = op->src2.y * SCALE_POSITION_UNIT + y_offset;
    uint32_t upper = e2_interpolate_row(s, x, y >> W218X_2D_SCALE_BITS);
    uint32_t lower = e2_interpolate_row(s, lower_x, lower_y >> W218X_2D_SCALE_BITS);

    return e2_interpolate(op, upper, lower, extract32(y, SCALE_WEIGHT_SHIFT, SCALE_WEIGHT_BITS));
}

/* Measured on a W2182: both sources are rows of bytes. */
static uint32_t e2_delta(W218xState *s) {
    const W218x2dOperation *op = &s->d2.operation;
    int x = op->pixel * op->src_step.pixel_x + op->line * op->src_step.line_x;
    int y = op->pixel * op->src_step.pixel_y + op->line * op->src_step.line_y;
    uint32_t index1 = surface_get_index(&op->src, op->src.x + x, op->src.y + y);
    uint32_t index2 = surface_get_index(&op->src2, op->src2.x + x, op->src2.y + y);

    return memory_read8(s, op->src2.offset + index2) - memory_read8(s, op->src.offset + index1);
}

static uint32_t e2_execute(W218xState *s, uint32_t src1, uint32_t src2, uint32_t destination) {
    switch (s->d2.operation.e2_opcode) {
        case E2_LF_SRC2:
            return 0;
        case E2_SCALE_SRC2:
        case E2_STRETCH_SRC2:
            return e2_scale(s);
        case E2_SRC1_4BPP_EXPAND: {
            uint32_t red_blue = extract32(src1, 2, 2);
            return (red_blue << 11) | (extract32(src1, 0, 4) << 5) | red_blue;
        }
        case E2_DELTA:
            return e2_delta(s);
        default:
            return e2_combine(s, src1, src2, destination);
    }
}

/* Ties of a line fall towards its start. */
static void line_get_position(const W218x2dOperation *op, int *x, int *y) {
    int width = abs(op->line_delta_x);
    int height = abs(op->line_delta_y);
    int minor = (2 * MIN(width, height) * op->pixel + op->line_pixels - 1) / (2 * op->line_pixels);
    int x_offset = width >= height ? op->pixel : minor;
    int y_offset = width >= height ? minor : op->pixel;

    *x = op->dst.x + (op->line_delta_x < 0 ? -x_offset : x_offset);
    *y = op->dst.y + (op->line_delta_y < 0 ? -y_offset : y_offset);
}

static bool d2_is_visible(const W218x2dOperation *op, int x, int y, int src_x, int src_y) {
    return x >= op->clip_left && x < op->clip_right && y >= op->clip_top && y < op->clip_bottom &&
        src_x < op->src_clip_right && src_y < op->src_clip_bottom;
}

static void d2_draw_pixel(W218xState *s) {
    W218x2d *d2 = &s->d2;
    const W218x2dOperation *op = &d2->operation;
    int src_dx = op->pixel * op->src_step.pixel_x + op->line * op->src_step.line_x;
    int src_dy = op->pixel * op->src_step.pixel_y + op->line * op->src_step.line_y;
    int src_x = op->src.x + src_dx;
    int src_y = op->src.y + src_dy;
    int x = op->dst.x + op->pixel * op->dst_step.pixel_x + op->line * op->dst_step.line_x;
    int y = op->dst.y + op->pixel * op->dst_step.pixel_y + op->line * op->dst_step.line_y;

    if (op->is_line)
        line_get_position(op, &x, &y);

    uint32_t host_value = op->host_bits ? host_data_read(d2) : 0;
    struct Input pattern = brush_read(s, x, y);

    if (!d2_is_visible(op, x, y, src_x, src_y))
        return;

    struct Input source = { .color = s->mm[W218X_DP_SRC_FRGD_CLR / 4] };
    bool is_host_source = op->host_bits && !op->is_rop4;

    if (op->src_bits)
        source = source_convert(s, is_host_source ? host_value : source_read_memory(s, src_x, src_y));

    uint32_t destination = surface_read(s, &op->dst, x, y);
    uint32_t color;

    if (op->is_e2) {
        uint32_t src2 = pattern.color;
        if (op->has_src2_surface)
            src2 = surface_read(s, &op->src2, op->src2.x + src_dx, op->src2.y + src_dy);
        color = e2_execute(s, source.color, src2, destination);
    } else if (op->is_rop4) {
        color = rop3_execute(host_value ? op->rop3 : op->rop4_bkgd, pattern.color, source.color, destination);
    } else {
        if (pattern.is_transparent || source.is_transparent)
            return;
        color = rop3_execute(op->rop3, pattern.color, source.color, destination);
    }

    if (op->has_color_compare && !color_compare(s, source.color, destination, &color))
        return;
    destination_write(s, x, y, (color & op->write_mask) | (destination & ~op->write_mask));
}

static void d2_draw_fill(W218xState *s, int count) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t color = s->mm[W218X_DP_BRUSH_FRGD_CLR / 4];
    int x = op->dst.x + op->pixel * op->dst_step.pixel_x;
    int y = op->dst.y + op->line * op->dst_step.line_y;

    for (int i = 0; i < count; i++, x += op->dst_step.pixel_x) {
        if (d2_is_visible(op, x, y, 0, 0))
            destination_write(s, x, y, color);
    }
}

static void d2_draw_copy(W218xState *s, int count) {
    const W218x2dOperation *op = &s->d2.operation;
    int x = op->dst.x + op->pixel * op->dst_step.pixel_x;
    int y = op->dst.y + op->line * op->dst_step.line_y;
    int src_x = op->src.x + op->pixel * op->src_step.pixel_x;
    int src_y = op->src.y + op->line * op->src_step.line_y;

    for (int i = 0; i < count; i++, x += op->dst_step.pixel_x, src_x += op->src_step.pixel_x) {
        if (d2_is_visible(op, x, y, src_x, src_y))
            destination_write(s, x, y, surface_read(s, &op->src, src_x, src_y));
    }
}

void w218x_2d_draw(W218xState *s, int count) {
    W218x2dOperation *op = &s->d2.operation;

    switch (op->path) {
        case PATH_FILL:
            d2_draw_fill(s, count);
            op->pixel += count;
            break;
        case PATH_COPY:
            d2_draw_copy(s, count);
            op->pixel += count;
            break;
        case PATH_GENERIC:
            for (int i = 0; i < count; i++, op->pixel++)
                d2_draw_pixel(s);
            break;
    }
}
