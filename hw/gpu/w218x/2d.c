/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "qemu/host-utils.h"

#include "regs.h"
#include "w218x.h"

#define REGS_BASE 0x2000
#define REGS_END W218X_WAIT_UNTIL
/* Measured on a W2182: a surface starts at a multiple of 16 bytes, its pitch is a multiple of 8 pixels. */
#define OFFSET_MASK 0x00FFFFF0
#define PITCH_MASK 0x00003FF8
/* The fields of the PITCH_OFFSET registers count 16 bytes and 16 pixels. */
#define PITCH_OFFSET_UNIT 16
#define REFERENCE_OFFSET_UNIT 16
#define REFERENCE_PITCH_UNIT 8
#define COORDINATE_BITS 14
#define MOTION_BLOCK_SIZE 8
#define BRUSH_PIXELS_MIN 8
#define HALF_BITS 16

#define CLOCK_UNITS W218X_2D_SCALE_ONE
/* Measured on a W2182: the time of the shortest rectangle. */
#define OPERATION_CLOCKS_MIN 7
/* Measured on a W2182 */
#define HANGING_BRUSHES (BIT(3) | BIT(4) | BIT(5) | BIT(9) | BIT(11) | BIT(12))
/* Measured on a W2182: these E2 operations never end without a destination datatype. */
#define HANGING_E2_OPCODES 0x0001FF0C
/* Measured on a W2182: operations end, but write nothing. */
#define DESTINATION_WRITE_DISABLE (2U << W218X_MMREG_23E8_UNK2_SHIFT)

bool w218x_2d_has_register(uint32_t offset) {
    return offset >= REGS_BASE && offset < REGS_END;
}

bool w218x_2d_is_host_data(uint32_t offset) {
    return offset >= W218X_HOST_DATA(0) && offset <= W218X_HOST_DATA_LAST;
}

bool w218x_2d_is_blocked(W218xState *s, uint32_t offset) {
    if (w218x_2d_is_host_data(offset))
        return s->d2.host_data_count == W218X_2D_HOST_DATA_DWORDS;
    return s->d2.is_running && w218x_2d_has_register(offset);
}

/* Measured on a W2182: host data that no operation has used keeps the engine busy. */
bool w218x_2d_is_busy(W218xState *s) {
    return s->d2.is_running || s->d2.host_data_count;
}

static int d2_get_low_coordinate(uint32_t value) {
    return sextract32(value, 0, COORDINATE_BITS);
}

static int d2_get_high_coordinate(uint32_t value) {
    return sextract32(value, HALF_BITS, COORDINATE_BITS);
}

static int d2_read_coordinate(W218xState *s, uint32_t offset) {
    return d2_get_low_coordinate(s->mm[offset / 4]);
}

/* Measured on a W2182: a pair register writes the registers of its two coordinates and reads 0. */
static void d2_write_coordinates(W218xState *s, uint32_t offset, uint32_t high_reg, uint32_t low_reg) {
    uint32_t value = s->mm[offset / 4];

    s->mm[high_reg / 4] = extract32(value, HALF_BITS, COORDINATE_BITS);
    s->mm[low_reg / 4] = extract32(value, 0, COORDINATE_BITS);
    s->mm[offset / 4] = 0;
}

static W218x2dStep d2_decode_step(bool is_major_x, bool is_x_forward, bool is_y_forward) {
    int x = is_x_forward ? 1 : -1;
    int y = is_y_forward ? 1 : -1;

    if (is_major_x)
        return (W218x2dStep) { .pixel_x = x, .line_y = y };
    return (W218x2dStep) { .pixel_y = y, .line_x = x };
}

static void d2_decode_steps(W218xState *s, W218x2dOperation *op) {
    uint32_t control = s->mm[W218X_DP_CNTL / 4];

    op->dst_step = d2_decode_step(
        control & W218X_DP_CNTL_DST_MAJOR_X,
        control & W218X_DP_CNTL_DST_X_DIR,
        control & W218X_DP_CNTL_DST_Y_DIR
    );
    op->src_step = op->dst_step;
    if (s->mm[W218X_DP_MIX / 4] & W218X_DP_MIX_DIS_SRC_USES_DST_DIRMAJ) {
        op->src_step = d2_decode_step(
            control & W218X_DP_CNTL_SRC_MAJOR_X,
            control & W218X_DP_CNTL_SRC_X_DIR,
            control & W218X_DP_CNTL_SRC_Y_DIR
        );
    }
}

static void d2_decode_clips(W218xState *s, W218x2dOperation *op) {
    uint32_t gmc = s->mm[W218X_DP_GUI_MASTER_CNTL / 4];
    bool is_clipped = (gmc & W218X_DP_GUI_MASTER_CNTL_GMC_DST_CLIPPING) != 0;
    bool is_second_default = !is_clipped && (gmc & W218X_DP_GUI_MASTER_CNTL_GMC_DEFAULT_SEL);
    uint32_t default_reg = is_second_default ? W218X_DEFAULT2_SC_BOTTOM_RIGHT : W218X_DEFAULT_SC_BOTTOM_RIGHT;
    uint32_t default_end = s->mm[default_reg / 4];

    op->clip_right = d2_get_low_coordinate(default_end);
    op->clip_bottom = d2_get_high_coordinate(default_end);
    if (is_clipped) {
        op->clip_left = MAX(d2_read_coordinate(s, W218X_SC_LEFT), 0);
        op->clip_top = MAX(d2_read_coordinate(s, W218X_SC_TOP), 0);
        op->clip_right = MIN(op->clip_right, d2_read_coordinate(s, W218X_SC_RIGHT));
        op->clip_bottom = MIN(op->clip_bottom, d2_read_coordinate(s, W218X_SC_BOTTOM));
    }

    op->src_clip_right = INT_MAX;
    op->src_clip_bottom = INT_MAX;
    if (gmc & W218X_DP_GUI_MASTER_CNTL_GMC_SRC_CLIPPING) {
        op->src_clip_right = d2_read_coordinate(s, W218X_SRC_SC_RIGHT);
        op->src_clip_bottom = d2_read_coordinate(s, W218X_SRC_SC_BOTTOM);
    }
}

static void d2_split_pitch_offset(uint32_t value, uint32_t *offset, uint32_t *pitch) {
    *offset = extract32(value, 0, 20) * PITCH_OFFSET_UNIT;
    *pitch = extract32(value, 20, 10) * PITCH_OFFSET_UNIT;
}

static void d2_decode_surfaces(W218xState *s, W218x2dOperation *op) {
    uint32_t gmc = s->mm[W218X_DP_GUI_MASTER_CNTL / 4];
    uint32_t default_offset;
    uint32_t default_pitch;

    d2_split_pitch_offset(s->mm[W218X_DEFAULT_PITCH_OFFSET / 4], &default_offset, &default_pitch);
    op->dst = (W218x2dSurface) {
        .offset = default_offset,
        .pitch = default_pitch,
        .x = d2_read_coordinate(s, W218X_DST_X),
        .y = d2_read_coordinate(s, W218X_DST_Y),
    };
    op->src = (W218x2dSurface) {
        .offset = default_offset,
        .pitch = default_pitch,
        .x = d2_read_coordinate(s, W218X_SRC_X),
        .y = d2_read_coordinate(s, W218X_SRC_Y),
    };
    op->src2 = (W218x2dSurface) {
        .offset = s->mm[W218X_SRC2_OFFSET / 4] & OFFSET_MASK,
        .pitch = s->mm[W218X_SRC2_PITCH / 4] & PITCH_MASK,
        .x = d2_read_coordinate(s, W218X_SRC2_X),
        .y = d2_read_coordinate(s, W218X_SRC2_Y),
    };
    if (gmc & W218X_DP_GUI_MASTER_CNTL_GMC_DST_PITCH_OFFSET_CNTL) {
        op->dst.offset = s->mm[W218X_DST_OFFSET / 4] & OFFSET_MASK;
        op->dst.pitch = s->mm[W218X_DST_PITCH / 4] & PITCH_MASK;
    }
    if (gmc & W218X_DP_GUI_MASTER_CNTL_GMC_SRC_PITCH_OFFSET_CNTL) {
        op->src.offset = s->mm[W218X_SRC_OFFSET / 4] & OFFSET_MASK;
        op->src.pitch = s->mm[W218X_SRC_PITCH / 4] & PITCH_MASK;
    }
}

static W218x2dStream d2_decode_stream(W218xState *s, uint32_t width_reg, uint32_t height_reg) {
    W218x2dStream stream = {
        .width = extract32(s->mm[width_reg / 4], 0, COORDINATE_BITS),
        .height = extract32(s->mm[height_reg / 4], 0, COORDINATE_BITS),
    };

    return stream.width && stream.height ? stream : (W218x2dStream) { };
}

static bool d2_is_e2_sum(const W218x2dOperation *op) {
    return op->is_e2 && (op->e2_opcode == E2_SRC1_ADD_SRC2 || op->e2_opcode == E2_SRC1_SUB_SRC2);
}

/* Measured on a W2182: the sums always repeat their sources, a raster operation does so on request. */
static void d2_decode_streams(W218xState *s, W218x2dOperation *op) {
    bool is_rop_repeated = !op->is_e2 && (s->mm[W218X_DP_MIX / 4] & W218X_DP_MIX_DIS_ROP_SRC_USES_DST_W_H);

    if (is_rop_repeated || d2_is_e2_sum(op))
        op->src_stream = d2_decode_stream(s, W218X_SRC_WIDTH, W218X_SRC_HEIGHT);
    if (d2_is_e2_sum(op))
        op->src2_stream = d2_decode_stream(s, W218X_SRC2_WIDTH, W218X_SRC2_HEIGHT);
}

static enum W218x2dE2Opcode d2_decode_e2_opcode(W218xState *s) {
    enum W218x2dE2Opcode opcode = s->mm[W218X_E2_ARITHMETIC_CNTL / 4] & W218X_E2_ARITHMETIC_CNTL_OPCODE;
    bool is_delta_forced = (s->mm[W218X_DEBUG1 / 4] & W218X_DEBUG1_FORCE_DELTA) != 0;

    return is_delta_forced && opcode == E2_SRC1_ADD_SRC2 ? E2_DELTA : opcode;
}

static enum W218x2dSrcDatatype d2_decode_src_datatype(uint32_t datatype) {
    enum W218x2dSrcDatatype src_datatype =
        (datatype & W218X_DP_DATATYPE_DP_SRC_DATATYPE) >> W218X_DP_DATATYPE_DP_SRC_DATATYPE_SHIFT;

    if (src_datatype == SRC_DATATYPE_SAME_AS_DST_6 || src_datatype == SRC_DATATYPE_SAME_AS_DST_7)
        return SRC_DATATYPE_SAME_AS_DST;
    return src_datatype;
}

static uint8_t d2_get_dst_bits(enum W218x2dDstDatatype datatype) {
    switch (datatype) {
        case DST_DATATYPE_4BPP:
            return 4;
        case DST_DATATYPE_8BPP:
            return 8;
        case DST_DATATYPE_ARGB1555:
        case DST_DATATYPE_RGB565:
        case DST_DATATYPE_ARGB4444:
            return 16;
        default:
            return 0;
    }
}

static uint8_t d2_get_src_bits(const W218x2dOperation *op) {
    switch (op->src_datatype) {
        case SRC_DATATYPE_MONO_OPAQUE:
        case SRC_DATATYPE_MONO_ZEROS_TRANSPARENT:
        case SRC_DATATYPE_MONO_ONES_TRANSPARENT:
            return 1;
        case SRC_DATATYPE_4BPP:
            return 4;
        case SRC_DATATYPE_SAME_AS_DST:
            return op->dst_bits;
        default:
            return 0;
    }
}

/* Measured on a W2182: bit 3 of the first index has no effect. */
static W218x2dSurface d2_decode_reference(W218xState *s, const W218x2dOperation *op, uint32_t index) {
    static const uint32_t REFERENCE_REGS[] = {
        W218X_REF1_PITCH_OFFSET, W218X_REF2_PITCH_OFFSET, W218X_REF3_PITCH_OFFSET,
        W218X_REF4_PITCH_OFFSET, W218X_REF5_PITCH_OFFSET, W218X_REF6_PITCH_OFFSET,
    };

    index %= ARRAY_SIZE(REFERENCE_REGS) + 2;
    if (index == ARRAY_SIZE(REFERENCE_REGS))
        return op->src;
    if (index > ARRAY_SIZE(REFERENCE_REGS))
        return op->src2;

    uint32_t value = s->mm[REFERENCE_REGS[index] / 4];
    return (W218x2dSurface) {
        .offset = (value & W218X_REF1_PITCH_OFFSET_OFFSET) * REFERENCE_OFFSET_UNIT,
        .pitch = ((value & W218X_REF1_PITCH_OFFSET_PITCH) >> W218X_REF1_PITCH_OFFSET_PITCH_SHIFT) *
            REFERENCE_PITCH_UNIT,
    };
}

/* Measured on a W2182: a multiplied picture of more than 2^13 pixels has a negative size. */
static int d2_get_picture_edge(int edge, uint32_t multiplier) {
    return sextract32(((edge + 1) << multiplier) - 1, 0, COORDINATE_BITS);
}

/* Motion compensation: the two sources are references with their vectors in quarter pixels. */
static void d2_decode_motion(W218xState *s, W218x2dOperation *op) {
    uint32_t start = s->mm[W218X_MVC_CNTL_START / 4];
    uint32_t multiplier =
        (s->mm[W218X_DST_PITCH / 4] & W218X_DST_PITCH_MC_DST_PITCH_MUL) >> W218X_DST_PITCH_MC_DST_PITCH_MUL_SHIFT;
    uint32_t picture = s->mm[W218X_DEFAULT_SC_BOTTOM_RIGHT / 4];
    bool is_clipped = op->src_clip_right != INT_MAX;
    int right = is_clipped ? op->src_clip_right : d2_get_low_coordinate(picture);
    int bottom = is_clipped ? op->src_clip_bottom : d2_get_high_coordinate(picture);
    W218x2dSurface first = d2_decode_reference(s, op, extract32(start, 0, 4));
    W218x2dSurface second = d2_decode_reference(s, op, start >> W218X_MVC_CNTL_START_MC_CNTL_SRC_2_INDEX_SHIFT);

    first.x = op->src.x;
    first.y = op->src.y;
    second.x = op->src2.x;
    second.y = op->src2.y;
    op->src = first;
    op->src2 = second;
    op->picture_right = d2_get_picture_edge(right, multiplier);
    op->picture_bottom = d2_get_picture_edge(bottom, multiplier);
    op->src_clip_right = INT_MAX;
    op->src_clip_bottom = INT_MAX;
    op->dst.pitch <<= multiplier;
    op->is_idct_used = op->e2_opcode >= E2_MC1_IDCT;
}

static bool d2_is_motion(const W218x2dOperation *op) {
    return op->is_e2 && op->e2_opcode >= E2_MC1 && op->e2_opcode <= E2_IDCT_ONLY_IFRAME;
}

static W218x2dOperation d2_decode_operation(W218xState *s) {
    uint32_t gmc = s->mm[W218X_DP_GUI_MASTER_CNTL / 4];
    uint32_t datatype = s->mm[W218X_DP_DATATYPE / 4];
    uint32_t mix = s->mm[W218X_DP_MIX / 4];
    W218x2dOperation op = {
        .dst_datatype = datatype & W218X_DP_DATATYPE_DP_DST_DATATYPE,
        .src_datatype = d2_decode_src_datatype(datatype),
        .src_source = (mix & W218X_DP_MIX_DP_SRC_SOURCE) >> W218X_DP_MIX_DP_SRC_SOURCE_SHIFT,
        .brush = (datatype & W218X_DP_DATATYPE_DP_BRUSH_DATATYPE) >> W218X_DP_DATATYPE_DP_BRUSH_DATATYPE_SHIFT,
        .brush_pixels =
            BRUSH_PIXELS_MIN << ((datatype & W218X_DP_DATATYPE_BRUSH_SIZE) >> W218X_DP_DATATYPE_BRUSH_SIZE_SHIFT),
        .e2_opcode = d2_decode_e2_opcode(s),
        .rop3 = (mix & W218X_DP_MIX_DP_ROP3) >> W218X_DP_MIX_DP_ROP3_SHIFT,
        .rop4_bkgd = mix & W218X_DP_MIX_DP_ROP4_BKGD,
        .is_e2 = (mix & W218X_DP_MIX_DP_OP) != 0,
        .is_rop4 = (mix & W218X_DP_MIX_DP_ROP_TYPE) != 0,
        .is_lsb_first = (datatype & W218X_DP_DATATYPE_DP_BYTE_PIX_ORDER) != 0,
        .is_brush_readable = (mix & W218X_DP_MIX_DP_SRC2_SOURCE) != 0,
        .is_src_bit_reversed = (s->mm[W218X_DEBUG0 / 4] & W218X_DEBUG0_SRC_BIT_REVERSE) != 0,
        .has_src2_surface = (datatype & W218X_DP_DATATYPE_DP_SRC2_TYPE) != 0,
        .has_color_compare = !(gmc & W218X_DP_GUI_MASTER_CNTL_GMC_CLR_CMP_FCN_DIS),
        .is_write_disabled = (s->mm[W218X_MMREG_23E8 / 4] & DESTINATION_WRITE_DISABLE) != 0,
        .write_mask = UINT32_MAX,
    };

    if (!(gmc & W218X_DP_GUI_MASTER_CNTL_GMC_WR_MSK_DIS))
        op.write_mask = s->mm[W218X_DP_WRITE_MSK / 4];
    op.dst_bits = d2_get_dst_bits(op.dst_datatype);
    op.src_bits = d2_get_src_bits(&op);
    if (op.is_rop4) {
        op.host_bits = 1;
    } else if (op.src_source == SOURCE_HOSTDATA_BIT || op.src_source == SOURCE_HOSTDATA_BYTE) {
        op.host_bits = op.src_bits;
    }
    op.has_row_ramp = op.is_e2 && op.e2_opcode <= E2_DST_CSUBBLEND_SRC2 &&
        (s->mm[W218X_E2_ARITHMETIC_CNTL / 4] & W218X_E2_ARITHMETIC_CNTL_AUTOINC);
    d2_decode_surfaces(s, &op);
    d2_decode_streams(s, &op);
    d2_decode_steps(s, &op);
    d2_decode_clips(s, &op);
    if (d2_is_motion(&op))
        d2_decode_motion(s, &op);
    return op;
}

static bool d2_is_brush_solid(const W218x2dOperation *op) {
    return op->brush == BRUSH_SOLID || op->brush == BRUSH_NONE;
}

static bool d2_is_brush_used(const W218x2dOperation *op) {
    return !op->is_e2 && ((op->rop3 >> 4) ^ (op->rop3 & 0xF)) != 0;
}

static enum W218x2dPath d2_get_path(const W218x2dOperation *op) {
    bool is_pixel_copied = op->src_datatype == SRC_DATATYPE_SAME_AS_DST && op->src_source == SOURCE_MEM_RECTANGULAR &&
        !op->src_stream.width && !op->is_src_bit_reversed;
    bool is_src_opaque = op->src_datatype != SRC_DATATYPE_MONO_ZEROS_TRANSPARENT &&
        op->src_datatype != SRC_DATATYPE_MONO_ONES_TRANSPARENT;
    bool is_generic = op->is_e2 || op->is_rop4 || op->is_line || op->has_color_compare || op->host_bits ||
        op->write_mask != UINT32_MAX || !op->dst_step.pixel_x || !op->src_step.pixel_x || op->dst_bits == 4;

    if (is_generic || !d2_is_brush_solid(op))
        return PATH_GENERIC;
    if (op->rop3 == ROP3_PATCOPY && op->src_clip_right == INT_MAX && is_src_opaque)
        return PATH_FILL;
    if (op->rop3 == ROP3_SRCCOPY && is_pixel_copied)
        return PATH_COPY;
    return PATH_GENERIC;
}

/*
 * Measured on a W2182: the engine draws a pixel per clock. A 16 bpp PATCOPY fill draws two, a scaled operation
 * waits for the source pixels and rows that it skips.
 */
static uint32_t d2_get_pixel_units(W218xState *s, const W218x2dOperation *op) {
    bool is_solid_fill = d2_is_brush_solid(op) && op->rop3 == ROP3_PATCOPY && op->write_mask == UINT32_MAX &&
        !op->is_e2 && !op->is_rop4 && !op->is_line && !op->host_bits;

    if (op->is_e2 && (op->e2_opcode == E2_SCALE_SRC2 || op->e2_opcode == E2_STRETCH_SRC2)) {
        uint32_t increment = s->mm[W218X_SRC_INC / 4];
        uint32_t x_increment = increment & W218X_SRC_INC_SRC_XINC;
        uint32_t y_increment = (increment & W218X_SRC_INC_SRC_YINC) >> W218X_SRC_INC_SRC_YINC_SHIFT;
        uint32_t skipped_rows = MIN(MAX(y_increment, W218X_2D_SCALE_ONE) - W218X_2D_SCALE_ONE, W218X_2D_SCALE_ONE);

        return MAX(x_increment, W218X_2D_SCALE_ONE) + skipped_rows / 4;
    }
    if (is_solid_fill && op->dst_bits == 16)
        return CLOCK_UNITS / 2;
    return CLOCK_UNITS;
}

/* Measured on a W2182: a 16 bpp row takes the time of whole dwords. */
static uint32_t d2_count_padding_pixels(const W218x2dOperation *op) {
    bool is_scaled = op->is_e2 && (op->e2_opcode == E2_SCALE_SRC2 || op->e2_opcode == E2_STRETCH_SRC2);

    if (op->dst_bits != 16 || is_scaled || op->is_line || op->host_bits || !op->dst_step.pixel_x)
        return 0;
    int first_x = op->dst_step.pixel_x > 0 ? op->dst.x : op->dst.x - op->line_pixels + 1;
    return (first_x & 1) + ((first_x + op->line_pixels) & 1);
}

/* Measured on a W2182: such operations never end. */
static bool d2_is_hanging(W218xState *s, const W218x2dOperation *op) {
    if (!op->is_e2)
        return d2_is_brush_used(op) && (HANGING_BRUSHES & BIT(op->brush));
    if (op->dst_datatype == DST_DATATYPE_NONE)
        return (HANGING_E2_OPCODES & BIT(op->e2_opcode)) != 0;
    if (op->e2_opcode == E2_STRETCH_SRC2) {
        W218x2dStream source = d2_decode_stream(s, W218X_SRC_WIDTH, W218X_SRC_HEIGHT);
        int width = op->dst_step.pixel_x ? op->line_pixels : op->lines;
        int height = op->dst_step.pixel_x ? op->lines : op->line_pixels;

        return source.width != width + 1 || source.height != height;
    }
    return false;
}

static void d2_start(W218xState *s, const W218x2dOperation *op) {
    W218x2d *d2 = &s->d2;

    if (op->line_pixels <= 0 || op->lines <= 0)
        return;
    if (s->held_resets & W218X_RBBM_SOFT_RESET_SOFT_RESET_E2)
        return;
    s->has_cp_reset = false;
    DEBUG_LOG(&s->dbg, "2D %s %dx%d at %d,%d from %d,%d, ROP %02X, E2 %d\n", op->is_line ? "line" : "rectangle",
        op->line_pixels, op->lines, op->dst.x, op->dst.y, op->src.x, op->src.y, op->rop3,
        op->is_e2 ? op->e2_opcode : -1);

    d2->is_hung = d2_is_hanging(s, op);
    if (!op->dst_bits && !d2->is_hung) {
        DEBUG_GUEST_ERROR(&s->dbg, "2D operation with unknown destination datatype %d\n", op->dst_datatype);
        return;
    }

    d2->operation = *op;
    d2->operation.path = d2_get_path(op);
    d2->operation.is_brush_used = d2_is_brush_used(op);
    d2->is_running = true;
    d2->pixel_units = d2_get_pixel_units(s, op);
    d2->padding_units = d2_count_padding_pixels(op) * d2->pixel_units;
    int64_t row_units = (int64_t) op->line_pixels * d2->pixel_units + d2->padding_units;
    d2->latency_units = OPERATION_CLOCKS_MIN * CLOCK_UNITS - row_units * op->lines;
    d2->host_shifter_bits = 0;
    w218x_engine_update(s);
    if (!d2->is_hung)
        w218x_engine_kick(s);
}

static void d2_start_rectangle(W218xState *s) {
    W218x2dOperation op = d2_decode_operation(s);
    int width = d2_read_coordinate(s, W218X_DST_WIDTH);
    int height = d2_read_coordinate(s, W218X_DST_HEIGHT);
    bool is_major_x = op.dst_step.pixel_x != 0;
    bool is_x_forward = op.dst_step.pixel_x + op.dst_step.line_x > 0;

    /* Measured on a W2182: a byte of two pixels is written only when its lower pixel is inside the rectangle. */
    if (op.dst_bits == 4)
        op.clip_left = MAX(op.clip_left, ROUND_UP(is_x_forward ? op.dst.x : op.dst.x - width + 1, 2));
    op.line_pixels = is_major_x ? width : height;
    op.lines = is_major_x ? height : width;
    d2_start(s, &op);
}

/* Measured on a W2182: the other sizes draw nothing. */
static void d2_start_motion(W218xState *s) {
    W218x2dOperation op = d2_decode_operation(s);

    if (!d2_is_motion(&op))
        return;
    switch (s->mm[W218X_MVC_CNTL_START / 4] & W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL) {
        case W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SIZE_8X4:
            op.lines = MOTION_BLOCK_SIZE / 2;
            break;
        case W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SIZE_8X8:
            op.lines = MOTION_BLOCK_SIZE;
            break;
    }
    op.line_pixels = MOTION_BLOCK_SIZE;
    d2_start(s, &op);
}

/* The end point is not drawn without LINE_LAST_POINT, but every line has a point. */
static void d2_start_line(W218xState *s) {
    uint32_t start = s->mm[W218X_DST_LINE_START / 4];
    uint32_t end = s->mm[W218X_DST_LINE_END / 4];
    W218x2dOperation op = d2_decode_operation(s);

    op.is_line = true;
    op.dst.x = d2_get_low_coordinate(start);
    op.dst.y = d2_get_high_coordinate(start);
    op.line_delta_x = d2_get_low_coordinate(end) - op.dst.x;
    op.line_delta_y = d2_get_high_coordinate(end) - op.dst.y;
    op.line_pixels = MAX(abs(op.line_delta_x), abs(op.line_delta_y));
    if (s->mm[W218X_DEBUG0 / 4] & W218X_DEBUG0_LINE_LAST_POINT)
        op.line_pixels++;
    op.line_pixels = MAX(op.line_pixels, 1);
    op.lines = 1;
    s->mm[W218X_DST_LINE_START / 4] = end;
    d2_start(s, &op);
}

static void d2_copy_field(uint32_t *target, uint32_t target_mask, uint32_t source, uint32_t source_mask) {
    uint32_t value = (source & source_mask) >> ctz32(source_mask);

    *target = (*target & ~target_mask) | (value << ctz32(target_mask));
}

static void d2_write_gui_master_cntl(W218xState *s, uint32_t gmc) {
    uint32_t *datatype = &s->mm[W218X_DP_DATATYPE / 4];
    uint32_t *mix = &s->mm[W218X_DP_MIX / 4];

    d2_copy_field(datatype, W218X_DP_DATATYPE_DP_DST_DATATYPE, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE);
    d2_copy_field(datatype, W218X_DP_DATATYPE_DP_BRUSH_DATATYPE, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE);
    d2_copy_field(datatype, W218X_DP_DATATYPE_DP_SRC_DATATYPE, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE);
    d2_copy_field(datatype, W218X_DP_DATATYPE_DP_BYTE_PIX_ORDER, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_BYTE_PIX_ORDER);
    d2_copy_field(mix, W218X_DP_MIX_DP_ROP3, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_ROP3);
    d2_copy_field(mix, W218X_DP_MIX_DP_SRC_SOURCE, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE);
    d2_copy_field(mix, W218X_DP_MIX_DP_OP, gmc, W218X_DP_GUI_MASTER_CNTL_GMC_DP_OP);
    s->mm[W218X_DP_CNTL / 4] |= W218X_DP_CNTL_DST_X_DIR | W218X_DP_CNTL_DST_Y_DIR;
}

/* Measured on a W2182: the PITCH_OFFSET registers of the surfaces read 0. */
static void d2_write_pitch_offset(W218xState *s, uint32_t offset, uint32_t offset_reg, uint32_t pitch_reg) {
    d2_split_pitch_offset(s->mm[offset / 4], &s->mm[offset_reg / 4], &s->mm[pitch_reg / 4]);
    s->mm[offset / 4] = 0;
}

static void d2_write_dst_dir(W218xState *s, uint32_t value) {
    uint32_t *control = &s->mm[W218X_DP_CNTL / 4];

    *control &= ~(W218X_DP_CNTL_DST_X_DIR | W218X_DP_CNTL_DST_Y_DIR);
    if (value & W218X_DP_CNTL_DST_DIR_DST_X_DIR)
        *control |= W218X_DP_CNTL_DST_X_DIR;
    if (value & W218X_DP_CNTL_DST_DIR_DST_Y_DIR)
        *control |= W218X_DP_CNTL_DST_Y_DIR;
}

static void d2_push_host_data(W218xState *s, uint32_t value) {
    W218x2d *d2 = &s->d2;

    if (s->held_resets & W218X_RBBM_SOFT_RESET_SOFT_RESET_E2)
        return;
    d2->host_data[d2->host_data_count++] = value;
    w218x_engine_update(s);
    if (d2->is_running)
        w218x_engine_kick(s);
}

void w218x_2d_handle_write(W218xState *s, uint32_t offset, uint32_t value) {
    switch (offset) {
        case W218X_DP_GUI_MASTER_CNTL:
            d2_write_gui_master_cntl(s, value);
            break;

        case W218X_DP_CNTL_DST_DIR:
            d2_write_dst_dir(s, value);
            break;

        case W218X_BRUSH_Y_X:
            s->d2.pen_bit = value & W218X_BRUSH_Y_X_BRUSH_X;
            break;

        case W218X_DST_X_Y:
            d2_write_coordinates(s, offset, W218X_DST_X, W218X_DST_Y);
            break;

        case W218X_DST_Y_X:
            d2_write_coordinates(s, offset, W218X_DST_Y, W218X_DST_X);
            break;

        case W218X_SRC_X_Y:
            d2_write_coordinates(s, offset, W218X_SRC_X, W218X_SRC_Y);
            break;

        case W218X_SRC_Y_X:
            d2_write_coordinates(s, offset, W218X_SRC_Y, W218X_SRC_X);
            break;

        case W218X_SRC2_X_Y:
            d2_write_coordinates(s, offset, W218X_SRC2_X, W218X_SRC2_Y);
            break;

        case W218X_SC_TOP_LEFT:
            d2_write_coordinates(s, offset, W218X_SC_TOP, W218X_SC_LEFT);
            break;

        case W218X_SC_BOTTOM_RIGHT:
            d2_write_coordinates(s, offset, W218X_SC_BOTTOM, W218X_SC_RIGHT);
            break;

        case W218X_SRC_SC_BOTTOM_RIGHT:
            d2_write_coordinates(s, offset, W218X_SRC_SC_BOTTOM, W218X_SRC_SC_RIGHT);
            break;

        case W218X_DST_PITCH_OFFSET:
            d2_write_pitch_offset(s, offset, W218X_DST_OFFSET, W218X_DST_PITCH);
            break;

        case W218X_SRC_PITCH_OFFSET:
            d2_write_pitch_offset(s, offset, W218X_SRC_OFFSET, W218X_SRC_PITCH);
            break;

        case W218X_SRC2_PITCH_OFFSET:
            d2_write_pitch_offset(s, offset, W218X_SRC2_OFFSET, W218X_SRC2_PITCH);
            break;

        case W218X_MVC_CNTL_START:
            s->mm[W218X_DST_OFFSET / 4] = value & W218X_MVC_CNTL_START_MC_CNTL_DST_OFFSET;
            d2_copy_field(&s->mm[W218X_DST_PITCH / 4], W218X_DST_PITCH_MC_DST_PITCH_MUL, value,
                W218X_MVC_CNTL_START_MC_DST_PITCH_MUL);
            d2_start_motion(s);
            break;

        case W218X_DST_HEIGHT_Y:
            d2_write_coordinates(s, offset, W218X_DST_HEIGHT, W218X_DST_Y);
            break;

        case W218X_DST_WIDTH:
            d2_start_rectangle(s);
            break;

        case W218X_DST_WIDTH_HEIGHT:
            d2_write_coordinates(s, offset, W218X_DST_WIDTH, W218X_DST_HEIGHT);
            d2_start_rectangle(s);
            break;

        case W218X_DST_HEIGHT_WIDTH:
            d2_write_coordinates(s, offset, W218X_DST_HEIGHT, W218X_DST_WIDTH);
            d2_start_rectangle(s);
            break;

        case W218X_DST_HEIGHT_WIDTH_8:
            s->mm[W218X_DST_WIDTH / 4] = extract32(value, 16, 8);
            s->mm[W218X_DST_HEIGHT / 4] = extract32(value, 24, 8);
            s->mm[offset / 4] = 0;
            d2_start_rectangle(s);
            break;

        case W218X_DST_WIDTH_X:
            d2_write_coordinates(s, offset, W218X_DST_WIDTH, W218X_DST_X);
            d2_start_rectangle(s);
            break;

        case W218X_DST_LINE_END:
            d2_start_line(s);
            break;

        case W218X_HOST_DATA(0) ... W218X_HOST_DATA_LAST:
            d2_push_host_data(s, value);
            break;
    }
}

/* Returns false when the next pixel has to wait for host data. */
static bool d2_fetch_host_data(W218xState *s) {
    W218x2d *d2 = &s->d2;
    const W218x2dOperation *op = &d2->operation;

    if (op->src_source == SOURCE_HOSTDATA_BYTE && op->pixel == 0) {
        uint32_t row_padding = d2->host_shifter_bits % 8;

        d2->host_shifter >>= row_padding;
        d2->host_shifter_bits -= row_padding;
    }
    if (d2->host_shifter_bits)
        return true;
    if (!d2->host_data_count)
        w218x_command_fifo_advance(s);
    if (!d2->host_data_count)
        return false;

    d2->host_shifter = d2->host_data[0];
    d2->host_shifter_bits = 32;
    if (!op->is_lsb_first)
        d2->host_shifter = bswap32(revbit32(d2->host_shifter));
    d2->host_data_count--;
    memmove(&d2->host_data[0], &d2->host_data[1], d2->host_data_count * sizeof(d2->host_data[0]));
    return true;
}

void w218x_2d_run(W218xState *s, uint32_t clocks) {
    W218x2d *d2 = &s->d2;
    W218x2dOperation *op = &d2->operation;
    bool is_starved = false;

    d2->units_left += (int64_t) clocks * CLOCK_UNITS;
    while (d2->is_running && !d2->is_hung && !is_starved && d2->units_left > 0) {
        if (d2->latency_units > 0) {
            int64_t units = MIN(d2->latency_units, d2->units_left);
            d2->latency_units -= units;
            d2->units_left -= units;
        } else if (op->line == op->lines) {
            if (op->is_idct_used && op->lines)
                w218x_idct_take_block(s);
            d2->is_running = false;
            w218x_command_fifo_advance(s);
        } else if ((op->host_bits && !d2_fetch_host_data(s)) || (op->is_idct_used && !w218x_idct_has_block(s))) {
            is_starved = true;
        } else {
            int affordable_pixels = DIV_ROUND_UP(d2->units_left, d2->pixel_units);
            int count = op->host_bits ? 1 : MIN(affordable_pixels, op->line_pixels - op->pixel);

            w218x_2d_draw(s, count);
            d2->units_left -= (int64_t) count * d2->pixel_units;
            if (op->pixel == op->line_pixels) {
                op->pixel = 0;
                op->line++;
                d2->units_left -= d2->padding_units;
            }
        }
    }

    if (d2->is_running && !d2->is_hung && !is_starved) {
        w218x_command_fifo_advance(s);
        w218x_engine_kick(s);
    } else {
        d2->units_left = 0;
    }
}

void w218x_2d_reset(W218xState *s) {
    s->d2 = (W218x2d) { };
}
