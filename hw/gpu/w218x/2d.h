/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_GPU_W218X_2D_H
#define HW_GPU_W218X_2D_H

#define W218X_2D_HOST_DATA_DWORDS 9
/* The increments of a scaled source count 1/4096 pixel. */
#define W218X_2D_SCALE_BITS 12
#define W218X_2D_SCALE_ONE (1 << W218X_2D_SCALE_BITS)

enum W218x2dDstDatatype {
    DST_DATATYPE_NONE = 0,
    DST_DATATYPE_4BPP = 1,
    DST_DATATYPE_8BPP = 2,
    DST_DATATYPE_ARGB1555 = 3,
    DST_DATATYPE_RGB565 = 4,
    DST_DATATYPE_ARGB4444 = 5,
};

enum W218x2dSrcDatatype {
    SRC_DATATYPE_MONO_OPAQUE = 0,
    SRC_DATATYPE_MONO_ZEROS_TRANSPARENT = 1,
    SRC_DATATYPE_MONO_ONES_TRANSPARENT = 2,
    SRC_DATATYPE_SAME_AS_DST = 3,
    SRC_DATATYPE_SOLID = 4,
    SRC_DATATYPE_4BPP = 5,
    SRC_DATATYPE_SAME_AS_DST_6 = 6,
    SRC_DATATYPE_SAME_AS_DST_7 = 7,
};

enum W218x2dSource {
    SOURCE_MEM_LINEAR = 1,
    SOURCE_MEM_RECTANGULAR = 2,
    SOURCE_HOSTDATA_BIT = 3,
    SOURCE_HOSTDATA_BYTE = 4,
};

enum W218x2dBrush {
    BRUSH_MONO_OPAQUE = 0,
    BRUSH_MONO_ZEROS_TRANSPARENT = 1,
    BRUSH_MONO_ONES_TRANSPARENT = 2,
    BRUSH_PEN_OPAQUE = 6,
    BRUSH_PEN_ZEROS_TRANSPARENT = 7,
    BRUSH_PEN_ONES_TRANSPARENT = 8,
    BRUSH_COLOR = 10,
    BRUSH_SOLID = 13,
    BRUSH_NONE = 15,
};

enum W218x2dRop3 {
    ROP3_SRCCOPY = 0xCC,
    ROP3_PATCOPY = 0xF0,
};

enum W218x2dE2Opcode {
    E2_GLOBAL_ALPHA_ADD_SRC2 = 0,
    E2_GLOBAL_ALPHA_SUB_SRC2 = 1,
    E2_SRC1_ADD_SRC2 = 2,
    E2_SRC1_SUB_SRC2 = 3,
    E2_DST_SADDBLEND_SRC2 = 4,
    E2_DST_CADDBLEND_SRC2 = 5,
    E2_DST_CSUBBLEND_SRC2 = 6,
    E2_LF_SRC2 = 7,
    E2_SCALE_SRC2 = 8,
    E2_STRETCH_SRC2 = 9,
    E2_SRC1_4BPP_EXPAND = 10,
    E2_MC1 = 11,
    E2_MC2 = 12,
    E2_MC1_IDCT = 13,
    E2_MC2_IDCT = 14,
    E2_IDCT_ONLY_IFRAME = 15,
    E2_DELTA = 16,
};

/* Frequent simple operations skip the generic pixel pipeline. */
enum W218x2dPath {
    PATH_GENERIC,
    PATH_FILL,
    PATH_COPY,
};

typedef struct W218x2d W218x2d;
typedef struct W218x2dOperation W218x2dOperation;
typedef struct W218x2dStep W218x2dStep;
typedef struct W218x2dStream W218x2dStream;
typedef struct W218x2dSurface W218x2dSurface;

struct W218x2dSurface {
    uint32_t offset;
    uint32_t pitch;
    int x;
    int y;
};

/* Moves of a position to the next pixel of a line and to the next line. */
struct W218x2dStep {
    int8_t pixel_x;
    int8_t pixel_y;
    int8_t line_x;
    int8_t line_y;
};

/* The size of a source that repeats over the destination, 0 when the source has the size of the destination. */
struct W218x2dStream {
    int width;
    int height;
};

/* The registers of the operation, decoded at its start; pixel and line are the next ones to draw. */
struct W218x2dOperation {
    enum W218x2dDstDatatype dst_datatype;
    enum W218x2dSrcDatatype src_datatype;
    enum W218x2dSource src_source;
    enum W218x2dBrush brush;
    enum W218x2dE2Opcode e2_opcode;
    enum W218x2dPath path;
    uint8_t dst_bits;
    uint8_t src_bits;
    uint8_t host_bits;
    uint8_t rop3;
    uint8_t rop4_bkgd;
    uint8_t brush_pixels;
    bool is_e2;
    bool is_rop4;
    bool is_line;
    bool is_lsb_first;
    bool is_brush_readable;
    bool is_brush_used;
    bool is_src_bit_reversed;
    bool has_src2_surface;
    bool has_row_ramp;
    bool is_idct_used;
    bool has_color_compare;
    bool is_write_disabled;
    W218x2dSurface dst;
    W218x2dSurface src;
    W218x2dSurface src2;
    W218x2dStream src_stream;
    W218x2dStream src2_stream;
    W218x2dStep dst_step;
    W218x2dStep src_step;
    uint32_t write_mask;
    int clip_left;
    int clip_top;
    int clip_right;
    int clip_bottom;
    int src_clip_right;
    int src_clip_bottom;
    int picture_right;
    int picture_bottom;
    int line_delta_x;
    int line_delta_y;
    int line_pixels;
    int lines;
    int pixel;
    int line;
};

/* The engine accounts its time in 1/4096 of a system clock. */
struct W218x2d {
    W218x2dOperation operation;
    bool is_running;
    bool is_hung;
    int64_t units_left;
    int64_t latency_units;
    uint32_t pixel_units;
    uint32_t padding_units;
    uint32_t host_data[W218X_2D_HOST_DATA_DWORDS];
    uint8_t host_data_count;
    uint32_t host_shifter;
    uint8_t host_shifter_bits;
    uint8_t pen_bit;
    uint32_t row_start_color;
};

#endif
