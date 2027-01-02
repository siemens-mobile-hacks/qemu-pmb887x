/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define BRUSH_MONO_ROW_BYTES_MIN 4
#define PEN_BITS 32
#define PEN_ALIGNMENT 16
#define VECTOR_FRACTION_BITS 2

#define ALPHA_MAX 15
#define ALPHA_WEIGHT_BITS 4
#define ARGB1555_ALPHA 8
#define SCALE_WEIGHT_BITS 4
#define SCALE_WEIGHT_ONE (1 << SCALE_WEIGHT_BITS)
#define SCALE_WEIGHT_SHIFT (W218X_2D_SCALE_BITS - SCALE_WEIGHT_BITS)
/* Measured on a W2182: a scaled operation takes its source positions in quarter pixels. */
#define SCALE_POSITION_UNIT (W218X_2D_SCALE_ONE / 4)

#define CHANNELS_MAX 4
#define CHANNEL_ALPHA 3

/* The shift codes above 5 shift by 8, or join the shifts by 3, 5 and 8. */
#define SHIFT_CODES 8
#define SHIFT_BY_8 6
#define SHIFT_JOINED 7

/* The order of the source and brush datatypes. */
enum MonoType {
    MONO_OPAQUE = 0,
    MONO_ZEROS_TRANSPARENT = 1,
    MONO_ONES_TRANSPARENT = 2,
};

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
    /* Measured on a W2182: the results of 4 bpp operands are wider than a pixel. */
    [DST_DATATYPE_4BPP] = { { }, 1, { { 0, 8 } } },
    [DST_DATATYPE_8BPP] = { { 0x00FF }, 1, { { 0, 8 } } },
    [DST_DATATYPE_ARGB1555] = { { 0x7C1F, 0x83E0 }, 4, { { 10, 5 }, { 5, 5 }, { 0, 5 }, { 15, 1 } } },
    [DST_DATATYPE_RGB565] = { { 0xF81F, 0x07E0 }, 3, { { 11, 5 }, { 5, 6 }, { 0, 5 } } },
    [DST_DATATYPE_ARGB4444] = { { 0x0F0F, 0xF0F0 }, 4, { { 8, 4 }, { 4, 4 }, { 0, 4 }, { 12, 4 } } },
};

static uint8_t memory_read8(W218xState *s, uint32_t address) {
    const uint8_t *memory = w218x_get_memory(s, address, 1);
    return memory ? *memory : *w218x_get_unmapped_memory(s, address);
}

static uint16_t memory_read16(W218xState *s, uint32_t address) {
    const uint8_t *memory = w218x_get_memory(s, address, 2);
    return lduw_le_p(memory ? memory : w218x_get_unmapped_memory(s, address));
}

static uint32_t surface_get_index(const W218x2dSurface *surface, int x, int y) {
    return (uint32_t) y * surface->pitch + x;
}

/* A pixel before the start of the surface has a negative index. */
static uint32_t surface_get_address(const W218x2dSurface *surface, uint32_t index, uint32_t bits) {
    int64_t bit = (int64_t) (int32_t) index * bits;

    return surface->offset + (bit >> 3);
}

static uint32_t surface_read(W218xState *s, const W218x2dSurface *surface, int x, int y) {
    uint32_t bits = s->d2.operation.dst_bits;
    uint32_t index = surface_get_index(surface, x, y);
    uint32_t address = surface_get_address(surface, index, bits);

    switch (bits) {
        case 4:
            return extract32(memory_read8(s, address), (index & 1) * 4, 4);
        case 8:
            return memory_read8(s, address);
        default:
            return memory_read16(s, address);
    }
}

static void destination_write(W218xState *s, int x, int y, uint32_t color) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t bytes = DIV_ROUND_UP(op->dst_bits, 8);
    uint32_t index = surface_get_index(&op->dst, x, y);
    uint8_t *memory = w218x_get_memory(s, surface_get_address(&op->dst, index, op->dst_bits), bytes);

    if (!memory || op->is_write_disabled)
        return;
    switch (op->dst_bits) {
        case 4:
            *memory = deposit32(*memory, (index & 1) * 4, 4, color);
            break;
        case 8:
            *memory = color;
            break;
        default:
            stw_le_p(memory, color);
            break;
    }
    w218x_memory_written(s, memory, bytes);
}

static struct Input mono_to_color(
    W218xState *s,
    bool is_set,
    enum MonoType type,
    uint32_t frgd_reg,
    uint32_t bkgd_reg
) {
    return (struct Input) {
        .color = s->mm[(is_set ? frgd_reg : bkgd_reg) / 4],
        .is_transparent = type == (is_set ? MONO_ONES_TRANSPARENT : MONO_ZEROS_TRANSPARENT),
    };
}

/* Measured on a W2182: a pattern without a memory location reads zeros. */
static uint8_t brush_read8(W218xState *s, uint32_t address) {
    const W218x2dOperation *op = &s->d2.operation;
    uint8_t value = op->is_brush_readable ? memory_read8(s, address) : 0;

    return op->is_lsb_first ? value : revbit8(value);
}

static struct Input brush_read_mono(W218xState *s, uint32_t address, uint32_t bit, enum MonoType type) {
    bool is_set = brush_read8(s, address + bit / 8) & BIT(bit % 8);

    return mono_to_color(s, is_set, type, W218X_DP_BRUSH_FRGD_CLR, W218X_DP_BRUSH_BKGD_CLR);
}

/* Measured on a W2182: a pattern starts at a multiple of its size. */
static struct Input brush_read(W218xState *s, int x, int y) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t offset = s->mm[W218X_BRUSH_OFFSET / 4];
    uint32_t origin = s->mm[W218X_BRUSH_Y_X / 4];
    uint32_t pixel_mask = op->brush_pixels - 1;
    uint32_t column = (x + (origin & W218X_BRUSH_Y_X_BRUSH_X)) & pixel_mask;
    uint32_t row = (y + ((origin & W218X_BRUSH_Y_X_BRUSH_Y) >> W218X_BRUSH_Y_X_BRUSH_Y_SHIFT)) & pixel_mask;

    switch (op->brush) {
        case BRUSH_MONO_OPAQUE:
        case BRUSH_MONO_ZEROS_TRANSPARENT:
        case BRUSH_MONO_ONES_TRANSPARENT: {
            uint32_t row_bytes = MAX(op->brush_pixels / 8, BRUSH_MONO_ROW_BYTES_MIN);
            uint32_t start = QEMU_ALIGN_DOWN(offset, op->brush_pixels * row_bytes);

            return brush_read_mono(s, start + row * row_bytes, column, op->brush - BRUSH_MONO_OPAQUE);
        }

        case BRUSH_PEN_OPAQUE:
        case BRUSH_PEN_ZEROS_TRANSPARENT:
        case BRUSH_PEN_ONES_TRANSPARENT: {
            uint8_t pen_bit = s->d2.pen_bit % PEN_BITS;

            s->d2.pen_bit = pen_bit + 1;
            return brush_read_mono(s, QEMU_ALIGN_DOWN(offset, PEN_ALIGNMENT), pen_bit, op->brush - BRUSH_PEN_OPAQUE);
        }

        case BRUSH_COLOR: {
            uint32_t start = QEMU_ALIGN_DOWN(offset, op->brush_pixels * op->brush_pixels * 2);
            uint32_t address = start + (row * op->brush_pixels + column) * 2;

            return (struct Input) { .color = brush_read8(s, address) | (brush_read8(s, address + 1) << 8) };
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

static uint8_t source_read8(W218xState *s, uint32_t address) {
    const W218x2dOperation *op = &s->d2.operation;
    bool is_reversed = op->is_src_bit_reversed && op->src_datatype == SRC_DATATYPE_SAME_AS_DST;
    uint8_t value = memory_read8(s, address);

    return is_reversed ? revbit8(value) : value;
}

/* Measured on a W2182: the undocumented source locations read zeros. */
static uint32_t source_read_memory(W218xState *s, int x, int y) {
    const W218x2dOperation *op = &s->d2.operation;
    uint32_t index = surface_get_index(&op->src, x, y);

    if (op->src_source != SOURCE_MEM_LINEAR && op->src_source != SOURCE_MEM_RECTANGULAR)
        return 0;
    if (op->src_source == SOURCE_MEM_LINEAR)
        index = surface_get_index(&op->src, op->src.x, op->src.y) + op->line * op->line_pixels + op->pixel;

    uint32_t address = surface_get_address(&op->src, index, op->src_bits);

    if (op->src_bits == 16)
        return source_read8(s, address) | (source_read8(s, address + 1) << 8);
    return extract32(source_read8(s, address), (index * op->src_bits) & 7, op->src_bits);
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
        case SRC_DATATYPE_MONO_ZEROS_TRANSPARENT:
        case SRC_DATATYPE_MONO_ONES_TRANSPARENT: {
            enum MonoType type = op->src_datatype - SRC_DATATYPE_MONO_OPAQUE;

            return mono_to_color(s, value, type, W218X_DP_SRC_FRGD_CLR, W218X_DP_SRC_BKGD_CLR);
        }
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

static int e2_shift(uint32_t control, int value) {
    uint32_t code = ((control & W218X_E2_ARITHMETIC_CNTL_SHIFTRIGHT) >> W218X_E2_ARITHMETIC_CNTL_SHIFTRIGHT_SHIFT) %
        SHIFT_CODES;
    bool is_left = control & W218X_E2_ARITHMETIC_CNTL_SHIFT_LEFT;

    if (code == SHIFT_JOINED)
        return is_left ? (value * 8) | (value * 32) | (value * 256) : (value >> 3) | (value >> 5) | (value >> 8);
    if (code == SHIFT_BY_8)
        code = 8;
    return is_left ? value * (1 << code) : value >> code;
}

/* Measured on a W2182: with DST_SIGNED this bit of an 8 bit operand makes it negative. */
static int e2_get_signed(const struct Channel *channel, int value, int sign_bit) {
    return channel->bits == 8 && (value & BIT(sign_bit)) ? value - (32 << sign_bit) : value;
}

static uint32_t e2_combine(W218xState *s, uint32_t src1, uint32_t src2, uint32_t destination) {
    const W218x2dOperation *op = &s->d2.operation;
    const struct PixelFormat *format = &PIXEL_FORMATS[op->dst_datatype];
    uint32_t control = s->mm[W218X_E2_ARITHMETIC_CNTL / 4];
    enum Blend src_blend = (control & W218X_E2_ARITHMETIC_CNTL_SRCBLEND) >> W218X_E2_ARITHMETIC_CNTL_SRCBLEND_SHIFT;
    enum Blend dst_blend = (control & W218X_E2_ARITHMETIC_CNTL_DSTBLEND) >> W218X_E2_ARITHMETIC_CNTL_DSTBLEND_SHIFT;
    bool is_src_inverted = control & W218X_E2_ARITHMETIC_CNTL_SRCBLEND_INV;
    bool is_dst_inverted = control & W218X_E2_ARITHMETIC_CNTL_DSTBLEND_INV;
    bool is_signed = control & W218X_E2_ARITHMETIC_CNTL_DST_SIGNED;
    bool is_saturated = is_signed || (control & W218X_E2_ARITHMETIC_CNTL_CLAMP);
    uint32_t result = 0;

    for (int i = 0; i < format->channel_count; i++) {
        const struct Channel *channel = &format->channels[i];
        int alpha = extract32(s->mm[W218X_GLOBAL_ALPHA / 4], i * 8, 4);
        int src_factor = blend_get_factor(op, src_blend, is_src_inverted, alpha, src1, src2, destination);
        int dst_factor = blend_get_factor(op, dst_blend, is_dst_inverted, alpha, src1, src2, destination);
        int a = channel_get(channel, src1);
        int b = channel_get(channel, src2);
        int d = channel_get(channel, destination);
        /* Measured on a W2182: ARGB4444 takes the global alpha of its alpha channel only as a blend weight. */
        bool is_alpha_added = !op->has_row_ramp && !(op->dst_datatype == DST_DATATYPE_ARGB4444 && i == CHANNEL_ALPHA);
        int added_alpha = is_alpha_added ? alpha : 0;
        int weighted_destination = op->has_row_ramp ? 0 : d * (dst_factor + 1);
        int value = 0;

        if (is_signed) {
            added_alpha = e2_get_signed(channel, added_alpha, 3);
            a = e2_get_signed(channel, a, 3);
            weighted_destination = e2_get_signed(channel, weighted_destination, 7);
        }

        /* Measured on a W2182: with DST_SIGNED the subtractions add. */
        switch (op->e2_opcode) {
            case E2_GLOBAL_ALPHA_ADD_SRC2:
                value = b + added_alpha;
                break;
            case E2_GLOBAL_ALPHA_SUB_SRC2:
                value = is_signed ? b + added_alpha : b - added_alpha;
                break;
            case E2_SRC1_ADD_SRC2:
                value = e2_shift(control, b + a);
                break;
            case E2_SRC1_SUB_SRC2:
                value = e2_shift(control, is_signed ? b + a : b - a);
                break;
            case E2_DST_SADDBLEND_SRC2:
                value = src_factor ? (b * (src_factor + 1) + d * (ALPHA_MAX - src_factor)) >> ALPHA_WEIGHT_BITS : d;
                break;
            case E2_DST_CADDBLEND_SRC2:
                value = (b * (src_factor + 1) + weighted_destination) >> ALPHA_WEIGHT_BITS;
                break;
            case E2_DST_CSUBBLEND_SRC2:
                value = b * (src_factor + 1) + (is_signed ? weighted_destination : -weighted_destination);
                value >>= ALPHA_WEIGHT_BITS;
                break;
            default:
                break;
        }
        if (is_saturated)
            value = MIN(MAX(value, 0), (1 << channel->bits) - 1);
        result = channel_set(channel, result, value);
    }
    return result;
}

/* Measured on a W2182: with AUTOINC every pixel adds GLOBAL_ALPHA once more to the result of the first one. */
static uint32_t e2_read_row_ramp(W218xState *s) {
    const W218x2dOperation *op = &s->d2.operation;
    const struct PixelFormat *format = &PIXEL_FORMATS[op->dst_datatype];
    uint32_t result = 0;

    for (int i = 0; i < format->channel_count; i++) {
        const struct Channel *channel = &format->channels[i];
        int first = channel_get(channel, s->d2.row_start_color);
        int step = extract32(s->mm[W218X_GLOBAL_ALPHA / 4], i * 8, 8);

        result = channel_set(channel, result, first + op->pixel * step);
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

/* Measured on a W2182: bit 1 of a vector selects a half pixel, bit 0 has no effect, the edges of the picture repeat. */
static int motion_read_prediction(W218xState *s, const W218x2dSurface *reference) {
    const W218x2dOperation *op = &s->d2.operation;
    int x = (reference->x >> VECTOR_FRACTION_BITS) + op->pixel;
    int y = (reference->y >> VECTOR_FRACTION_BITS) + op->line;
    int sum = 0;

    for (int i = 0; i < 4; i++) {
        int sample_x = x + (i % 2 ? extract32(reference->x, 1, 1) : 0);
        int sample_y = y + (i / 2 ? extract32(reference->y, 1, 1) : 0);
        sample_x = MIN(MAX(sample_x, 0), op->picture_right);
        sample_y = MIN(MAX(sample_y, 0), op->picture_bottom);
        sum += memory_read8(s, reference->offset + surface_get_index(reference, sample_x, sample_y));
    }
    return (sum + 2) >> 2;
}

static uint32_t motion_execute(W218xState *s) {
    const W218x2dOperation *op = &s->d2.operation;
    int value = 0;

    if (op->e2_opcode == E2_IDCT_ONLY_IFRAME) {
        value = w218x_idct_get_intra_bias(s);
    } else {
        value = motion_read_prediction(s, &op->src);
        if (op->e2_opcode == E2_MC2 || op->e2_opcode == E2_MC2_IDCT)
            value = (value + motion_read_prediction(s, &op->src2) + 1) >> 1;
    }
    if (op->is_idct_used)
        value += w218x_idct_get_pixel(s, op->pixel % W218X_IDCT_BLOCK_SIZE, op->line % W218X_IDCT_BLOCK_SIZE);
    value = e2_shift(s->mm[W218X_E2_ARITHMETIC_CNTL / 4], value);
    return MIN(MAX(value, 0), UINT8_MAX);
}

static uint32_t e2_execute(W218xState *s, uint32_t src1, uint32_t src2, uint32_t destination) {
    switch (s->d2.operation.e2_opcode) {
        case E2_LF_SRC2:
            return 0;
        case E2_SCALE_SRC2:
        case E2_STRETCH_SRC2:
            return e2_scale(s);
        case E2_SRC1_4BPP_EXPAND: {
            if (s->d2.operation.dst_bits == 4)
                return src1;
            uint32_t red_blue = extract32(src1, 2, 2);
            return (red_blue << 11) | (extract32(src1, 0, 4) << 5) | red_blue;
        }
        case E2_MC1 ... E2_IDCT_ONLY_IFRAME:
            return motion_execute(s);
        case E2_DELTA:
            return e2_delta(s);
        default:
            if (!s->d2.operation.has_row_ramp)
                return e2_combine(s, src1, src2, destination);
            if (s->d2.operation.pixel == 0)
                s->d2.row_start_color = e2_combine(s, 0, src2, destination);
            return e2_read_row_ramp(s);
    }
}

/* Measured on a W2182: a point halfway between two pixels moves on only in lines that go up. */
static void line_get_position(const W218x2dOperation *op, int *x, int *y) {
    int width = abs(op->line_delta_x);
    int height = abs(op->line_delta_y);
    int length = MAX(MAX(width, height), 1);
    int rounding = op->line_delta_y < 0 ? length : length - 1;
    int minor = (2 * MIN(width, height) * op->pixel + rounding) / (2 * length);
    int x_offset = width >= height ? op->pixel : minor;
    int y_offset = width >= height ? minor : op->pixel;

    *x = op->dst.x + (op->line_delta_x < 0 ? -x_offset : x_offset);
    *y = op->dst.y + (op->line_delta_y < 0 ? -y_offset : y_offset);
}

static void source_get_offset(const W218x2dOperation *op, const W218x2dStream *stream, int pixel, int *x, int *y) {
    int column = pixel;
    int row = op->line;

    if (stream->width) {
        int position = op->line * op->line_pixels + pixel;

        column = position % stream->width;
        row = position / stream->width % stream->height;
    }
    *x = column * op->src_step.pixel_x + row * op->src_step.line_x;
    *y = column * op->src_step.pixel_y + row * op->src_step.line_y;
}

static uint32_t source2_read(W218xState *s) {
    const W218x2dOperation *op = &s->d2.operation;
    int x;
    int y;

    source_get_offset(op, &op->src2_stream, op->has_row_ramp ? 0 : op->pixel, &x, &y);
    return surface_read(s, &op->src2, op->src2.x + x, op->src2.y + y);
}

static bool d2_is_visible(const W218x2dOperation *op, int x, int y, int src_x, int src_y) {
    return x >= op->clip_left && x < op->clip_right && y >= op->clip_top && y < op->clip_bottom &&
        src_x < op->src_clip_right && src_y < op->src_clip_bottom;
}

static void d2_draw_pixel(W218xState *s) {
    W218x2d *d2 = &s->d2;
    const W218x2dOperation *op = &d2->operation;
    int src_dx;
    int src_dy;

    source_get_offset(op, &op->src_stream, op->pixel, &src_dx, &src_dy);

    int src_x = op->src.x + src_dx;
    int src_y = op->src.y + src_dy;
    int x = op->dst.x + op->pixel * op->dst_step.pixel_x + op->line * op->dst_step.line_x;
    int y = op->dst.y + op->pixel * op->dst_step.pixel_y + op->line * op->dst_step.line_y;

    if (op->is_line)
        line_get_position(op, &x, &y);

    uint32_t host_value = op->host_bits ? host_data_read(d2) : 0;
    struct Input pattern = brush_read(s, x, y);

    bool is_visible = d2_is_visible(op, x, y, src_x, src_y);
    bool is_row_start_needed = op->has_row_ramp && op->pixel == 0;

    if (!is_visible && !is_row_start_needed)
        return;

    struct Input source = { .color = s->mm[W218X_DP_SRC_FRGD_CLR / 4] };
    bool is_host_source = op->host_bits && !op->is_rop4;

    if (op->src_bits)
        source = source_convert(s, is_host_source ? host_value : source_read_memory(s, src_x, src_y));

    uint32_t destination = surface_read(s, &op->dst, x, y);
    uint32_t color;

    if (op->is_e2) {
        uint32_t src2 = op->has_src2_surface ? source2_read(s) : pattern.color;

        color = e2_execute(s, source.color, src2, destination);
        /* Measured on a W2182: an odd pixel of 4 bpp takes bits 7:4 of the result. */
        if (op->dst_bits == 4 && op->e2_opcode <= E2_DST_CSUBBLEND_SRC2 && (surface_get_index(&op->dst, x, y) & 1))
            color >>= 4;
        if (!is_visible)
            return;
    } else if (op->is_rop4) {
        color = rop3_execute(host_value ? op->rop3 : op->rop4_bkgd, pattern.color, source.color, destination);
    } else {
        if ((op->is_brush_used && pattern.is_transparent) || source.is_transparent)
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
