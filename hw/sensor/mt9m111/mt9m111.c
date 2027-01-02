/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
#include "hw/power/power-pin.h"
#include "hw/sensor/camera-bus.h"
#include "hw/sensor/camera-renderer.h"
#include "qapi/error.h"
#include "system/debug-channel.h"
#include "system/videodev.h"
#include "regs.h"

#define TYPE_MT9M111 "mt9m111"
OBJECT_DECLARE_SIMPLE_TYPE(MT9M111State, MT9M111)

#define MT9M111_PAGE_REGS 256
#define MT9M111_PAGE_COUNT 3
#define MT9M111_REG_COUNT (MT9M111_PAGE_COUNT * MT9M111_PAGE_REGS)
/* Measured on an MT9M111: a register of a page that does not exist. */
#define MT9M111_ABSENT_VALUE 0xDEAD
/* Measured on an MT9M111: the bits of GLOBAL_CONTEXT_CONTROL that CONTEXT_CONTROL of the sensor page shows. */
#define MT9M111_SENSOR_CONTEXT_MASK 0x008F
#define MT9M111_ARRAY_WIDTH 1280
#define MT9M111_ARRAY_HEIGHT 1024
#define MT9M111_BYTES_PER_PIXEL 2
#define MT9M111_REDUCER_SIZE_MASK 0x7FF
#define MT9M111_REDUCER_PAN_BITS 11
/* Measured on an MT9M111: every line and frame has 8 more clocks and rows than the image and its blanking. */
#define MT9M111_BORDER 8
#define MT9M111_CLKIN_PER_MASTER_CLOCK 2
#define MT9M111_ZERO_CHROMA 0x80
#define MT9M111_BAR_COUNT 5
#define MT9M111_BAR_WIDTH (MT9M111_ARRAY_WIDTH / MT9M111_BAR_COUNT)
#define MT9M111_PATTERN_GROWING 1
#define MT9M111_PATTERN_FIRST_FLAT 2
#define MT9M111_LEVEL_MASK 0xFF
#define MT9M111_LUMA_BLACK 0x10
#define MT9M111_LEVEL_BITS 8
#define MT9M111_RAW_LOW_BITS 2
#define MT9M111_RAMP_ROWS_PER_LEVEL 4
#define MT9M111_ZONES_PER_FLICKER_PERIOD 4

typedef struct MT9M111Color MT9M111Color;
typedef struct MT9M111GammaPoint MT9M111GammaPoint;
typedef struct MT9M111RgbFormat MT9M111RgbFormat;
typedef struct MT9M111ContextSwitch MT9M111ContextSwitch;
typedef struct MT9M111Picture MT9M111Picture;
typedef struct MT9M111Readout MT9M111Readout;

enum MT9M111Output {
    MT9M111_OUTPUT_YCBCR,
    MT9M111_OUTPUT_RGB,
    MT9M111_OUTPUT_PROCESSED_BAYER,
    MT9M111_OUTPUT_RAW_BAYER,
};

struct MT9M111Color {
    uint8_t y;
    uint8_t cb;
    uint8_t cr;
};

struct MT9M111GammaPoint {
    uint8_t input;
    uint8_t output;
};

/* Widths and places of the red, green and blue levels in the 16 bits of a pixel. */
struct MT9M111RgbFormat {
    uint8_t bits[VIDEODEV_RGB_BYTES];
    uint8_t shifts[VIDEODEV_RGB_BYTES];
};

/* A bit of SEQUENCER_10 and the context bits that sequencer program 4 sets for it. */
struct MT9M111ContextSwitch {
    uint16_t enable;
    uint16_t context;
};

/* The output image and the part of the pixel array that it shows. */
struct MT9M111Picture {
    uint32_t width;
    uint32_t height;
    uint32_t array_x;
    uint32_t array_y;
    uint32_t array_width;
    uint32_t array_height;
    uint32_t output_format;
    uint32_t luma_offset;
    uint32_t luma_clip;
    uint32_t test_pattern;
    uint32_t mirror;
    uint32_t frame_level;
};

struct MT9M111Readout {
    uint32_t clock_hz;
    uint32_t line_clocks;
    uint32_t frame_rows;
    uint32_t row_skip;
};

struct MT9M111State {
    DeviceState parent_obj;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    DebugChannel dbg;
    Clock *clkin;
    PowerInput vdd;
    uint16_t regs[MT9M111_REG_COUNT];
    uint16_t page;

    /* A register passes as two bytes; half_reg and high_byte also serve BYTE_WISE_ADDR in a later transfer. */
    uint8_t index;
    bool has_index;
    bool is_low_byte;
    uint8_t half_reg;
    uint8_t high_byte;

    CameraSourcePort video;
    QEMUTimer *frame_timer;
    int64_t frame_start_ns;
    uint32_t frame_count;
    Videodev *videodev;
    CameraRenderer renderer;
    GBytes *scene;
    GBytes *frame;
    MT9M111Picture frame_picture;
    bool is_running;
};

/* Measured on an MT9M111 in line 100 of a full frame with a fixed exposure of 64 rows. */
static const MT9M111Color COLOR_BARS[MT9M111_BAR_COUNT] = {
    { 0x1F, 0x8D, 0x7E },
    { 0x3C, 0x78, 0x75 },
    { 0x29, 0x7D, 0x8B },
    { 0x45, 0x80, 0x80 },
    { 0x73, 0x67, 0xE1 },
};
/* Measured on an MT9M111: the first line shows the last bar in this colour. */
static const MT9M111Color LAST_BAR_FIRST_LINE = { 0x8C, 0x51, 0xDF };

/* Measured on an MT9M111 without the colour correction: patterns 2-6 give these levels at the default gamma. */
static const uint8_t FLAT_LEVELS[] = { 0x2E, 0x46, 0x6A, 0xA0, 0xE0 };

/* The default curve, R0x153-R0x157 of page 1. */
static const MT9M111GammaPoint GAMMA_CURVE[] = {
    { 0, 0x00 }, { 4, 0x14 }, { 8, 0x1E }, { 16, 0x2E }, { 32, 0x46 }, { 64, 0x6A }, { 96, 0x87 }, { 128, 0xA0 },
    { 160, 0xB7 }, { 192, 0xCC }, { 224, 0xE0 }, { 255, 0xFF },
};

static const MT9M111RgbFormat RGB_FORMATS[] = {
    [MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_RGB565 >> MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_SHIFT] = {
        .bits = { 5, 6, 5 }, .shifts = { 11, 5, 0 },
    },
    [MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_RGB555 >> MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_SHIFT] = {
        .bits = { 5, 5, 5 }, .shifts = { 10, 5, 0 },
    },
    [MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_RGB444X >> MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_SHIFT] = {
        .bits = { 4, 4, 4 }, .shifts = { 12, 8, 4 },
    },
    [MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_XRGB444 >> MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_SHIFT] = {
        .bits = { 4, 4, 4 }, .shifts = { 8, 4, 0 },
    },
};

/* Figure 7: the channel of a pixel by the lowest bits of its row and column. */
static const uint8_t BAYER_CHANNELS[2][2] = { { 1, 0 }, { 2, 1 } };

static const MT9M111ContextSwitch CONTEXT_SWITCHES[] = {
    {
        .enable = MT9M111_SEQUENCER_10_SWITCH_SENSOR,
        .context = MT9M111_GLOBAL_CONTEXT_CONTROL_HBLANK_SEL_B | MT9M111_GLOBAL_CONTEXT_CONTROL_VBLANK_SEL_B |
            MT9M111_GLOBAL_CONTEXT_CONTROL_READ_MODE_B,
    },
    { .enable = MT9M111_SEQUENCER_10_SWITCH_GAMMA, .context = MT9M111_GLOBAL_CONTEXT_CONTROL_GAMMA_B },
    { .enable = MT9M111_SEQUENCER_10_SWITCH_CTRL2, .context = MT9M111_GLOBAL_CONTEXT_CONTROL_CTRL2_B },
    { .enable = MT9M111_SEQUENCER_10_SWITCH_RESIZE, .context = MT9M111_GLOBAL_CONTEXT_CONTROL_RESIZE_B },
    { .enable = MT9M111_SEQUENCER_10_SWITCH_UNK11, .context = MT9M111_GLOBAL_CONTEXT_CONTROL_UNK11 },
    { .enable = MT9M111_SEQUENCER_10_SWITCH_DEFECTCOR, .context = MT9M111_GLOBAL_CONTEXT_CONTROL_DEFECTCOR_B },
    { .enable = MT9M111_SEQUENCER_10_SWITCH_UNK13, .context = MT9M111_GLOBAL_CONTEXT_CONTROL_UNK13 },
};

/* The datasheet defaults; the registers it lists without one hold values measured after a reset. */
static const uint16_t MT9M111_RESET_REGS[MT9M111_REG_COUNT] = {
    [MT9M111_CHIP_VERSION] = 0x143A, [MT9M111_ROW_START] = 0x000C, [MT9M111_COLUMN_START] = 0x001E,
    [MT9M111_WINDOW_HEIGHT] = 0x0400, [MT9M111_WINDOW_WIDTH] = 0x0500, [MT9M111_HORIZONTAL_BLANKING_B] = 0x0184,
    [MT9M111_VERTICAL_BLANKING_B] = 0x002A, [MT9M111_HORIZONTAL_BLANKING_A] = 0x00BE,
    [MT9M111_VERTICAL_BLANKING_A] = 0x0011, [MT9M111_SHUTTER_WIDTH] = 0x0219, [MT9M111_ROW_SPEED] = 0x0011,
    [MT9M111_RESET] = 0x0008, [MT9M111_READ_MODE_B] = 0x0300, [MT9M111_READ_MODE_A] = 0x040C,
    [MT9M111_FLASH_CONTROL] = 0x0608, [MT9M111_GREEN1_GAIN] = 0x0020, [MT9M111_BLUE_GAIN] = 0x0020,
    [MT9M111_RED_GAIN] = 0x0020, [MT9M111_GREEN2_GAIN] = 0x0020, [MT9M111_GLOBAL_GAIN] = 0x0020,
    [MT9M111_UNK_034] = 0xC019, [MT9M111_UNK_041] = 0x00D7, [MT9M111_UNK_05F] = 0x231D, [MT9M111_UNK_060] = 0x0080,
    [MT9M111_CHIP_VERSION_COPY] = 0x143A, [MT9M111_APERTURE_CORR] = 0x0003, [MT9M111_OPER_MODE_CTRL] = 0x700E,
    [MT9M111_OUTPUT_FORMAT_CTRL] = 0x0080, [MT9M111_COLOR_SATURATION] = 0x0005, [MT9M111_LUMA_OFFSET] = 0x0010,
    [MT9M111_LUMA_CLIP] = 0xF010, [MT9M111_OUTPUT_FORMAT_CTRL2_A] = 0x0200, [MT9M111_LENS_CORR_1] = 0x042A,
    [MT9M111_LENS_CORR_2] = 0x0400, [MT9M111_GAMMA_CORR_1] = 0x1E14, [MT9M111_GAMMA_CORR_2] = 0x462E,
    [MT9M111_GAMMA_CORR_3] = 0x876A, [MT9M111_GAMMA_CORR_4] = 0xB7A0, [MT9M111_GAMMA_CORR_5] = 0xE0CC,
    [MT9M111_LENS_CORR_3] = 0x0007, [MT9M111_LENS_CORR_4] = 0xDD0C, [MT9M111_LENS_CORR_5] = 0xF4E8,
    [MT9M111_LENS_CORR_6] = 0x04FC, [MT9M111_LENS_CORR_7] = 0xE20C, [MT9M111_LENS_CORR_8] = 0xF6EC,
    [MT9M111_LENS_CORR_9] = 0x02FC, [MT9M111_LENS_CORR_10] = 0xDD0C, [MT9M111_LENS_CORR_11] = 0xF4E8,
    [MT9M111_LENS_CORR_12] = 0x00FA, [MT9M111_LENS_CORR_13] = 0x8832, [MT9M111_LENS_CORR_14] = 0xDDB2,
    [MT9M111_LENS_CORR_15] = 0xF7EA, [MT9M111_LENS_CORR_16] = 0x0002, [MT9M111_LENS_CORR_17] = 0xBA1E,
    [MT9M111_LENS_CORR_18] = 0xECD3, [MT9M111_LENS_CORR_19] = 0xF7F1, [MT9M111_LENS_CORR_20] = 0x00FF,
    [MT9M111_LENS_CORR_21] = 0xBF1E, [MT9M111_LENS_CORR_22] = 0xEED6, [MT9M111_LENS_CORR_23] = 0xF7F2,
    [MT9M111_LENS_CORR_24] = 0x0003, [MT9M111_OUTPUT_FORMAT_CTRL2_B] = 0x0200, [MT9M111_REDUCER_XZOOM_B] = 0x0500,
    [MT9M111_REDUCER_XSIZE_B] = 0x0500, [MT9M111_REDUCER_YZOOM_B] = 0x0400, [MT9M111_REDUCER_YSIZE_B] = 0x0400,
    [MT9M111_REDUCER_XZOOM_A] = 0x0500, [MT9M111_REDUCER_XSIZE_A] = 0x0280, [MT9M111_REDUCER_YZOOM_A] = 0x0400,
    [MT9M111_REDUCER_YSIZE_A] = 0x0200, [MT9M111_REDUCER_XZOOM_CURRENT] = 0x0500,
    [MT9M111_REDUCER_YZOOM_CURRENT] = 0x0400, [MT9M111_REDUCER_ZOOM_STEP] = 0x0504,
    [MT9M111_REDUCER_ZOOM_CTRL] = 0x0010, [MT9M111_CLOCK_CTRL] = 0x0002, [MT9M111_UNIFORM_CLOCKING] = 0x0101,
    [MT9M111_LENS_CORR_25] = 0x110B, [MT9M111_LENS_CORR_26] = 0x3C27, [MT9M111_LENS_CORR_27] = 0x110A,
    [MT9M111_LENS_CORR_28] = 0x3222, [MT9M111_LENS_CORR_29] = 0x160B, [MT9M111_LENS_CORR_30] = 0x3224,
    [MT9M111_LENS_CORR_31] = 0x240C, [MT9M111_LENS_CORR_32] = 0x5E3C, [MT9M111_LENS_CORR_33] = 0x007F,
    [MT9M111_LENS_CORR_34] = 0x2008, [MT9M111_LENS_CORR_35] = 0x4E37, [MT9M111_LENS_CORR_36] = 0x0064,
    [MT9M111_LENS_CORR_37] = 0x210F, [MT9M111_LENS_CORR_38] = 0x4B32, [MT9M111_LENS_CORR_39] = 0x0064,
    [MT9M111_GAMMA_CORR_7] = 0x1E14, [MT9M111_GAMMA_CORR_8] = 0x462E, [MT9M111_GAMMA_CORR_9] = 0x876A,
    [MT9M111_GAMMA_CORR_10] = 0xB7A0, [MT9M111_GAMMA_CORR_11] = 0xE0CC, [MT9M111_EFFECTS_MODE] = 0x7000,
    [MT9M111_EFFECTS_SEPIA] = 0xB023, [MT9M111_COLOR_CORR_1] = 0x006E, [MT9M111_COLOR_CORR_2] = 0x2923,
    [MT9M111_COLOR_CORR_3] = 0x0524, [MT9M111_COLOR_CORR_4] = 0x0092, [MT9M111_COLOR_CORR_5] = 0x0016,
    [MT9M111_COLOR_CORR_6] = 0x0008, [MT9M111_COLOR_CORR_7] = 0x00AB, [MT9M111_COLOR_CORR_8] = 0x0093,
    [MT9M111_COLOR_CORR_9] = 0x0058, [MT9M111_COLOR_CORR_10] = 0x004D, [MT9M111_COLOR_CORR_11] = 0x00A9,
    [MT9M111_COLOR_CORR_12] = 0x00A0, [MT9M111_COLOR_CORR_13] = 0x0040, [MT9M111_COLOR_CORR_14] = 0x0080,
    [MT9M111_COLOR_CORR_15] = 0x0080, [MT9M111_COLOR_CORR_16] = 0x0175, [MT9M111_COLOR_CORR_17] = 0x0016,
    [MT9M111_COLOR_CORR_18] = 0x0043, [MT9M111_COLOR_CORR_19] = 0x000C, [MT9M111_COLOR_CORR_21] = 0x0015,
    [MT9M111_COLOR_CORR_22] = 0x001F, [MT9M111_COLOR_CORR_23] = 0x0016, [MT9M111_COLOR_CORR_24] = 0x0098,
    [MT9M111_COLOR_CORR_25] = 0x004C, [MT9M111_AWB_1] = 0x00A0, [MT9M111_AWB_2] = 0xC814, [MT9M111_AWB_3] = 0x8080,
    [MT9M111_AWB_4] = 0xD960, [MT9M111_AWB_5] = 0xD960, [MT9M111_AWB_6] = 0x7F00, [MT9M111_AE_WINDOW_H] = 0x8000,
    [MT9M111_AE_WINDOW_V] = 0x8008, [MT9M111_AWB_7] = 0xEF04, [MT9M111_AWB_8] = 0x8D73, [MT9M111_AWB_9] = 0x00D0,
    [MT9M111_AE_CENTER_WINDOW_H] = 0x6020, [MT9M111_AE_CENTER_WINDOW_V] = 0x6020, [MT9M111_AWB_WINDOW] = 0xF0A0,
    [MT9M111_AE_TARGET] = 0x0C4A, [MT9M111_AE_SPEED_A] = 0xDF20, [MT9M111_AUTO_EXPOSURE_1] = 0x146E,
    [MT9M111_AUTO_EXPOSURE_2] = 0x7810, [MT9M111_AUTO_EXPOSURE_3] = 0x0300, [MT9M111_AUTO_EXPOSURE_4] = 0x0440,
    [MT9M111_AUTO_EXPOSURE_5] = 0x068C, [MT9M111_AUTO_EXPOSURE_6] = 0x068C, [MT9M111_AUTO_EXPOSURE_7] = 0x068C,
    [MT9M111_AUTO_EXPOSURE_8] = 0x068C, [MT9M111_AUTO_EXPOSURE_9] = 0x17D9, [MT9M111_AWB_13] = 0x1CFF,
    [MT9M111_AUTO_EXPOSURE_10] = 0x0004, [MT9M111_AUTO_EXPOSURE_11] = 0xD900, [MT9M111_AUTO_EXPOSURE_14] = 0x0219,
    [MT9M111_AUTO_EXPOSURE_15] = 0x0284, [MT9M111_AUTO_EXPOSURE_16] = 0x0219, [MT9M111_AUTO_EXPOSURE_17] = 0x0284,
    [MT9M111_FLICKER_CTRL] = 0x8002, [MT9M111_UNK_25C] = 0x120C, [MT9M111_UNK_25D] = 0x1512,
    [MT9M111_COLOR_CORR_26] = 0x683C, [MT9M111_COLOR_CORR_27] = 0x3008, [MT9M111_COLOR_CORR_28] = 0x0002,
    [MT9M111_AE_DIGITAL_GAIN] = 0x1010, [MT9M111_UNK_264] = 0x59FC, [MT9M111_AE_DIGITAL_GAIN_LIMIT] = 0x4010,
    [MT9M111_AUTO_EXPOSURE_19] = 0x03FC, [MT9M111_AUTO_EXPOSURE_20] = 0x0301, [MT9M111_AUTO_EXPOSURE_21] = 0x00C1,
    [MT9M111_AUTO_EXPOSURE_22] = 0x03A1, [MT9M111_AUTO_EXPOSURE_23] = 0x03D4, [MT9M111_AUTO_EXPOSURE_24] = 0x03D7,
    [MT9M111_AUTO_EXPOSURE_25] = 0x0399, [MT9M111_AUTO_EXPOSURE_26] = 0x03F8, [MT9M111_AUTO_EXPOSURE_27] = 0x001C,
    [MT9M111_AUTO_EXPOSURE_28] = 0x03BD, [MT9M111_AUTO_EXPOSURE_29] = 0x03DB, [MT9M111_AUTO_EXPOSURE_30] = 0x03BD,
    [MT9M111_AUTO_EXPOSURE_31] = 0x03FC, [MT9M111_AUTO_EXPOSURE_32] = 0x03DE, [MT9M111_AUTO_EXPOSURE_33] = 0x03DE,
    [MT9M111_AUTO_EXPOSURE_34] = 0x03DE, [MT9M111_AUTO_EXPOSURE_35] = 0x03DE, [MT9M111_AUTO_EXPOSURE_36] = 0x001F,
    [MT9M111_AUTO_EXPOSURE_37] = 0x0041, [MT9M111_AUTO_EXPOSURE_38] = 0x0363, [MT9M111_UNK_298] = 0x00FF,
    [MT9M111_AE_SPEED_B] = 0xDF20, [MT9M111_SEQUENCER_2] = 0x0100, [MT9M111_SEQUENCER_5] = 0x21A0,
    [MT9M111_SEQUENCER_6] = 0x1E9B, [MT9M111_SEQUENCER_7] = 0x4A4A, [MT9M111_SEQUENCER_8] = 0x168D,
    [MT9M111_SEQUENCER_9] = 0x004D, [MT9M111_SEQUENCER_11] = 0x0208, [MT9M111_AWB_14] = 0x0008,
    [MT9M111_COLOR_CORR_29] = 0x006E, [MT9M111_COLOR_CORR_30] = 0x0087, [MT9M111_COLOR_CORR_31] = 0x0036,
    [MT9M111_COLOR_CORR_32] = 0x000D, [MT9M111_COLOR_CORR_33] = 0x00AB, [MT9M111_COLOR_CORR_34] = 0x0088,
    [MT9M111_COLOR_CORR_35] = 0x0048, [MT9M111_COLOR_CORR_36] = 0x0057, [MT9M111_COLOR_CORR_37] = 0x005E,
    [MT9M111_COLOR_CORR_38] = 0x007A, [MT9M111_COLOR_CORR_39] = 0x503F, [MT9M111_COLOR_CORR_40] = 0xA880,
};

static void mt9m111_reset_pages(MT9M111State *s, uint32_t first_page, uint32_t count) {
    uint32_t first = first_page * MT9M111_PAGE_REGS;

    memcpy(&s->regs[first], &MT9M111_RESET_REGS[first], count * MT9M111_PAGE_REGS * sizeof(s->regs[0]));
}

static bool mt9m111_is_held_in_reset(MT9M111State *s, uint32_t reg) {
    uint16_t mask = reg < MT9M111_PAGE_REGS ? MT9M111_RESET_RESET_MODE : MT9M111_RESET_RESET_SOC;

    return (s->regs[MT9M111_RESET] & mask) != 0;
}

static uint16_t mt9m111_read_reg(MT9M111State *s, uint32_t reg) {
    if (reg >= MT9M111_REG_COUNT)
        return MT9M111_ABSENT_VALUE;
    if (reg >= MT9M111_PAGE_REGS && mt9m111_is_held_in_reset(s, reg))
        return 0;

    switch (reg) {
        case MT9M111_CONTEXT_CONTROL:
            return s->regs[MT9M111_GLOBAL_CONTEXT_CONTROL] & MT9M111_SENSOR_CONTEXT_MASK;
        case MT9M111_GLOBAL_GAIN:
            return s->regs[MT9M111_GREEN1_GAIN];
        default:
            return s->regs[reg];
    }
}

static uint16_t mt9m111_read(MT9M111State *s, uint8_t index) {
    uint32_t reg = s->page * MT9M111_PAGE_REGS + index;
    uint16_t value = index == MT9M111_PAGE_MAP ? s->page : mt9m111_read_reg(s, reg);

    DEBUG_IO_READ(&s->dbg, reg, 2, value);
    return value;
}

static bool mt9m111_has_context_b(MT9M111State *s, uint16_t selector) {
    return (s->regs[MT9M111_GLOBAL_CONTEXT_CONTROL] & selector) != 0;
}

/* Places the zoom window along one axis; a centred pan moves the middle of the window from the middle of the array. */
static void mt9m111_get_zoom_window(uint16_t pan, uint16_t zoom, uint32_t array_size, uint32_t *start, uint32_t *size) {
    int32_t window_size = CLAMP(zoom & MT9M111_REDUCER_SIZE_MASK, 1, array_size);
    int32_t window_start = pan & MT9M111_REDUCER_XPAN_A_OFFSET;

    if (pan & MT9M111_REDUCER_XPAN_A_CENTERED)
        window_start = sextract32(pan, 0, MT9M111_REDUCER_PAN_BITS) + ((int32_t) array_size - window_size) / 2;
    *start = CLAMP(window_start, 0, (int32_t) array_size - window_size);
    *size = window_size;
}

static uint32_t mt9m111_get_ramp(const MT9M111Picture *picture) {
    return picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP;
}

/* Processed Bayer needs the RGB bit, otherwise the output stays YCbCr. */
static enum MT9M111Output mt9m111_get_output(const MT9M111Picture *picture) {
    if (picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_BYPASS_IFP)
        return MT9M111_OUTPUT_RAW_BAYER;
    if (!(picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB))
        return MT9M111_OUTPUT_YCBCR;
    if (picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_PROCESSED_BAYER)
        return MT9M111_OUTPUT_PROCESSED_BAYER;
    return MT9M111_OUTPUT_RGB;
}

static uint32_t mt9m111_get_line_bytes(const MT9M111Picture *picture) {
    if (mt9m111_get_output(picture) == MT9M111_OUTPUT_PROCESSED_BAYER)
        return picture->width;
    return picture->width * MT9M111_BYTES_PER_PIXEL;
}

static MT9M111Picture mt9m111_get_picture(MT9M111State *s) {
    bool is_size_b = mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_RESIZE_B);
    bool is_format_b = mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_CTRL2_B);
    bool is_read_mode_b = mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_READ_MODE_B);
    uint16_t read_mode = s->regs[is_read_mode_b ? MT9M111_READ_MODE_B : MT9M111_READ_MODE_A];
    uint32_t width = s->regs[is_size_b ? MT9M111_REDUCER_XSIZE_B : MT9M111_REDUCER_XSIZE_A];
    uint32_t height = s->regs[is_size_b ? MT9M111_REDUCER_YSIZE_B : MT9M111_REDUCER_YSIZE_A];
    uint16_t x_pan = s->regs[is_size_b ? MT9M111_REDUCER_XPAN_B : MT9M111_REDUCER_XPAN_A];
    uint16_t y_pan = s->regs[is_size_b ? MT9M111_REDUCER_YPAN_B : MT9M111_REDUCER_YPAN_A];
    uint16_t x_zoom = s->regs[is_size_b ? MT9M111_REDUCER_XZOOM_B : MT9M111_REDUCER_XZOOM_A];
    uint16_t y_zoom = s->regs[is_size_b ? MT9M111_REDUCER_YZOOM_B : MT9M111_REDUCER_YZOOM_A];
    MT9M111Picture picture = {
        .width = CLAMP(width & MT9M111_REDUCER_SIZE_MASK, 2, MT9M111_ARRAY_WIDTH) & ~1,
        .height = CLAMP(height & MT9M111_REDUCER_SIZE_MASK, 1, MT9M111_ARRAY_HEIGHT),
        .output_format = s->regs[is_format_b ? MT9M111_OUTPUT_FORMAT_CTRL2_B : MT9M111_OUTPUT_FORMAT_CTRL2_A],
        .luma_offset = (s->regs[MT9M111_LUMA_OFFSET] & MT9M111_LUMA_OFFSET_Y) >> MT9M111_LUMA_OFFSET_Y_SHIFT,
        .luma_clip = s->regs[MT9M111_LUMA_CLIP],
        .test_pattern = s->regs[MT9M111_TPG_CTRL] & MT9M111_TPG_CTRL_TPG_SEL,
        .mirror = read_mode & (MT9M111_READ_MODE_B_MIRROR_ROWS | MT9M111_READ_MODE_B_MIRROR_COLS),
    };

    if (mt9m111_get_ramp(&picture) == MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_FRAME)
        picture.frame_level = s->frame_count & MT9M111_LEVEL_MASK;
    mt9m111_get_zoom_window(x_pan, x_zoom, MT9M111_ARRAY_WIDTH, &picture.array_x, &picture.array_width);
    mt9m111_get_zoom_window(y_pan, y_zoom, MT9M111_ARRAY_HEIGHT, &picture.array_y, &picture.array_height);
    return picture;
}

static uint32_t mt9m111_get_skip(uint16_t read_mode, uint16_t skip_2x, uint16_t skip_4x) {
    if (read_mode & skip_4x)
        return 4;
    return (read_mode & skip_2x) ? 2 : 1;
}

static MT9M111Readout mt9m111_get_readout(MT9M111State *s) {
    bool is_hblank_b = mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_HBLANK_SEL_B);
    bool is_vblank_b = mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_VBLANK_SEL_B);
    bool is_read_mode_b = mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_READ_MODE_B);
    uint32_t hblank = s->regs[is_hblank_b ? MT9M111_HORIZONTAL_BLANKING_B : MT9M111_HORIZONTAL_BLANKING_A];
    uint32_t vblank = s->regs[is_vblank_b ? MT9M111_VERTICAL_BLANKING_B : MT9M111_VERTICAL_BLANKING_A];
    uint16_t read_mode = s->regs[is_read_mode_b ? MT9M111_READ_MODE_B : MT9M111_READ_MODE_A];
    uint32_t row_skip =
        mt9m111_get_skip(read_mode, MT9M111_READ_MODE_B_ROW_SKIP_2X, MT9M111_READ_MODE_B_ROW_SKIP_4X);
    uint32_t col_skip =
        mt9m111_get_skip(read_mode, MT9M111_READ_MODE_B_COL_SKIP_2X, MT9M111_READ_MODE_B_COL_SKIP_4X);
    uint32_t clock_period = MAX(s->regs[MT9M111_ROW_SPEED] & MT9M111_ROW_SPEED_PIXEL_CLK_PERIOD, 1);
    uint32_t frame_rows = s->regs[MT9M111_WINDOW_HEIGHT] / row_skip + MT9M111_BORDER + vblank;

    if (read_mode & MT9M111_READ_MODE_B_LOW_POWER_RD)
        clock_period *= 2;
    return (MT9M111Readout) {
        .clock_hz = MAX(clock_get_hz(s->clkin) / MT9M111_CLKIN_PER_MASTER_CLOCK / clock_period, 1),
        .line_clocks = s->regs[MT9M111_WINDOW_WIDTH] / col_skip + MT9M111_BORDER + hblank,
        .frame_rows = MAX(frame_rows, s->regs[MT9M111_SHUTTER_WIDTH]),
        .row_skip = row_skip,
    };
}

/*
 * The reducer spreads its output lines evenly over the sensor rows of the zoom window. Figure 10, Table 20: FRAME_VALID
 * falls after the last LINE_VALID of the frame. R0x13A:1 bit 9: by default the data is launched off the falling edge of
 * PIXCLK for capture on the rising edge; the pixel clock inversions are not modelled.
 */
static CameraSignals mt9m111_get_signals(const MT9M111Readout *readout, const MT9M111Picture *picture) {
    uint64_t rows_to_lines = picture->height * readout->row_skip;
    uint64_t row_pclks = readout->line_clocks * MT9M111_BYTES_PER_PIXEL;
    uint32_t first_active_line = picture->array_y * picture->height / picture->array_height;

    return (CameraSignals) {
        .pclk_hz = (uint64_t) readout->clock_hz * MT9M111_BYTES_PER_PIXEL,
        .line_pclks = MAX(row_pclks * picture->array_height / rows_to_lines, 1),
        .frame_lines = readout->frame_rows * rows_to_lines / picture->array_height,
        .first_active_line = first_active_line,
        .active_lines = picture->height,
        .active_width = mt9m111_get_line_bytes(picture) / MT9M111_BYTES_PER_PIXEL,
        .vsync_lines = first_active_line + picture->height,
    };
}

/* The mean colour of the scene pixels that output pixel @x, @y covers. */
static void mt9m111_sample_scene(
    const uint8_t *scene,
    const MT9M111Picture *picture,
    uint32_t x,
    uint32_t y,
    int rgb[VIDEODEV_RGB_BYTES]
) {
    if (picture->mirror & MT9M111_READ_MODE_B_MIRROR_COLS)
        x = picture->width - 1 - x;
    if (picture->mirror & MT9M111_READ_MODE_B_MIRROR_ROWS)
        y = picture->height - 1 - y;

    uint32_t left = picture->array_x + x * picture->array_width / picture->width;
    uint32_t right = picture->array_x + (x + 1) * picture->array_width / picture->width;
    uint32_t top = picture->array_y + y * picture->array_height / picture->height;
    uint32_t bottom = picture->array_y + (y + 1) * picture->array_height / picture->height;
    uint32_t columns = MAX(right - left, 1);
    uint32_t rows = MAX(bottom - top, 1);

    memset(rgb, 0, sizeof(int) * VIDEODEV_RGB_BYTES);
    for (uint32_t row = top; row < top + rows; row++) {
        const uint8_t *pixel = &scene[(row * MT9M111_ARRAY_WIDTH + left) * VIDEODEV_RGB_BYTES];
        for (uint32_t i = 0; i < columns * VIDEODEV_RGB_BYTES; i++)
            rgb[i % VIDEODEV_RGB_BYTES] += pixel[i];
    }
    for (uint32_t i = 0; i < VIDEODEV_RGB_BYTES; i++)
        rgb[i] /= (int) (columns * rows);
}

static uint8_t mt9m111_rgb_to_y(const MT9M111Picture *picture, const int rgb[VIDEODEV_RGB_BYTES]) {
    int luma = ((77 * rgb[0] + 150 * rgb[1] + 29 * rgb[2]) >> 8) + (int8_t) picture->luma_offset;
    int min = picture->luma_clip & MT9M111_LUMA_CLIP_MIN;
    int max = (picture->luma_clip & MT9M111_LUMA_CLIP_MAX) >> MT9M111_LUMA_CLIP_MAX_SHIFT;

    return MIN(MAX(luma, min), max);
}

static void mt9m111_write_pair(
    const MT9M111Picture *picture,
    uint8_t first_y,
    uint8_t second_y,
    uint8_t cb,
    uint8_t cr,
    uint8_t *out
) {
    bool is_cr_first = (picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_CB_CR) != 0;
    uint32_t luma_byte = (picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_C_Y) ? 0 : 1;

    out[luma_byte] = first_y;
    out[luma_byte + 2] = second_y;
    out[luma_byte ^ 1] = is_cr_first ? cr : cb;
    out[(luma_byte ^ 1) + 2] = is_cr_first ? cb : cr;
}

static uint32_t mt9m111_get_ramp_level(const MT9M111Picture *picture, uint32_t x, uint32_t y) {
    switch (mt9m111_get_ramp(picture)) {
        case MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_COL:
            return x & MT9M111_LEVEL_MASK;

        case MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_ROW:
            return y & MT9M111_LEVEL_MASK;

        default:
            return picture->frame_level;
    }
}

static const MT9M111Color *mt9m111_get_bar(const MT9M111Picture *picture, uint32_t x, uint32_t y) {
    uint32_t column = picture->array_x + x * picture->array_width / picture->width;
    uint32_t row = picture->array_y + y * picture->array_height / picture->height;
    uint32_t bar = column / MT9M111_BAR_WIDTH;

    return row == 0 && bar == MT9M111_BAR_COUNT - 1 ? &LAST_BAR_FIRST_LINE : &COLOR_BARS[bar];
}

static uint32_t mt9m111_correct_gamma(uint32_t level) {
    const MT9M111GammaPoint *point = GAMMA_CURVE;

    while (level > point[1].input)
        point++;
    return point[0].output +
        (level - point[0].input) * (point[1].output - point[0].output) / (point[1].input - point[0].input);
}

/* The level of a grey test pattern in @row of the pixel array. */
static uint32_t mt9m111_get_pattern_level(uint32_t pattern, uint32_t row) {
    if (pattern == MT9M111_PATTERN_GROWING)
        return mt9m111_correct_gamma(row / MT9M111_RAMP_ROWS_PER_LEVEL);
    return FLAT_LEVELS[pattern - MT9M111_PATTERN_FIRST_FLAT];
}

static void mt9m111_ycbcr_to_rgb(
    const MT9M111Picture *picture,
    const MT9M111Color *color,
    int rgb[VIDEODEV_RGB_BYTES]
) {
    int y = color->y - (int8_t) picture->luma_offset;
    int cb = color->cb - MT9M111_ZERO_CHROMA;
    int cr = color->cr - MT9M111_ZERO_CHROMA;

    rgb[0] = CLAMP(y + ((359 * cr) >> 8), 0, UINT8_MAX);
    rgb[1] = CLAMP(y - ((88 * cb + 183 * cr) >> 8), 0, UINT8_MAX);
    rgb[2] = CLAMP(y + ((454 * cb) >> 8), 0, UINT8_MAX);
}

static void mt9m111_get_pixel(
    const uint8_t *scene,
    const MT9M111Picture *picture,
    uint32_t x,
    uint32_t y,
    int rgb[VIDEODEV_RGB_BYTES]
) {
    uint32_t level = 0;

    if (mt9m111_get_ramp(picture)) {
        level = mt9m111_get_ramp_level(picture, x, y);
    } else if (picture->test_pattern == MT9M111_TPG_CTRL_TPG_SEL_COLOR_BARS) {
        mt9m111_ycbcr_to_rgb(picture, mt9m111_get_bar(picture, x, y), rgb);
        return;
    } else if (picture->test_pattern) {
        uint32_t row = picture->array_y + y * picture->array_height / picture->height;
        level = mt9m111_get_pattern_level(picture->test_pattern, row);
    } else if (scene) {
        mt9m111_sample_scene(scene, picture, x, y, rgb);
        return;
    }
    for (uint32_t i = 0; i < VIDEODEV_RGB_BYTES; i++)
        rgb[i] = level;
}

/* ITU-R BT.601 full-range YCbCr; a pair carries the mean chroma of its two pixels. */
static void mt9m111_render_ycbcr_pair(
    const uint8_t *scene,
    const MT9M111Picture *picture,
    uint32_t x,
    uint32_t y,
    uint8_t *out
) {
    if (mt9m111_get_ramp(picture)) {
        uint8_t level = mt9m111_get_ramp_level(picture, x, y);
        mt9m111_write_pair(picture, level, mt9m111_get_ramp_level(picture, x + 1, y), level, level, out);
        return;
    }
    if (picture->test_pattern == MT9M111_TPG_CTRL_TPG_SEL_COLOR_BARS) {
        const MT9M111Color *color = mt9m111_get_bar(picture, x, y);
        mt9m111_write_pair(picture, color->y, color->y, color->cb, color->cr, out);
        return;
    }

    int first[VIDEODEV_RGB_BYTES];
    int second[VIDEODEV_RGB_BYTES];
    mt9m111_get_pixel(scene, picture, x, y, first);
    mt9m111_get_pixel(scene, picture, x + 1, y, second);
    if (picture->test_pattern) {
        for (uint32_t i = 0; i < VIDEODEV_RGB_BYTES; i++) {
            first[i] += MT9M111_LUMA_BLACK;
            second[i] += MT9M111_LUMA_BLACK;
        }
    }

    int r = first[0] + second[0];
    int g = first[1] + second[1];
    int b = first[2] + second[2];
    uint8_t cb = MT9M111_ZERO_CHROMA + ((-43 * r - 85 * g + 128 * b) >> 9);
    uint8_t cr = MT9M111_ZERO_CHROMA + ((128 * r - 107 * g - 21 * b) >> 9);

    mt9m111_write_pair(picture, mt9m111_rgb_to_y(picture, first), mt9m111_rgb_to_y(picture, second), cb, cr, out);
}

/* Measured on an MT9M111: the levels are rounded, and the high byte comes first. */
static void mt9m111_write_rgb(const MT9M111Picture *picture, const int rgb[VIDEODEV_RGB_BYTES], uint8_t *out) {
    uint32_t index = (picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT) >>
        MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_SHIFT;
    const MT9M111RgbFormat *format = &RGB_FORMATS[index];
    uint16_t value = 0;

    for (uint32_t i = 0; i < VIDEODEV_RGB_BYTES; i++) {
        uint32_t lost_bits = MT9M111_LEVEL_BITS - format->bits[i];
        uint32_t level = (rgb[i] + BIT(lost_bits - 1)) >> lost_bits;
        value |= MIN(level, BIT(format->bits[i]) - 1) << format->shifts[i];
    }
    if (picture->output_format & MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_C_Y) {
        stw_le_p(out, value);
    } else {
        stw_be_p(out, value);
    }
}

static void mt9m111_render_line(const uint8_t *scene, const MT9M111Picture *picture, uint32_t y, uint8_t *line) {
    enum MT9M111Output output = mt9m111_get_output(picture);

    if (output == MT9M111_OUTPUT_YCBCR) {
        for (uint32_t x = 0; x < picture->width; x += 2)
            mt9m111_render_ycbcr_pair(scene, picture, x, y, &line[x * MT9M111_BYTES_PER_PIXEL]);
        return;
    }
    for (uint32_t x = 0; x < picture->width; x++) {
        int rgb[VIDEODEV_RGB_BYTES];

        mt9m111_get_pixel(scene, picture, x, y, rgb);
        uint8_t level = rgb[BAYER_CHANNELS[y % 2][x % 2]];
        if (output == MT9M111_OUTPUT_RGB) {
            mt9m111_write_rgb(picture, rgb, &line[x * MT9M111_BYTES_PER_PIXEL]);
        } else if (output == MT9M111_OUTPUT_PROCESSED_BAYER) {
            line[x] = level;
        } else {
            line[x * MT9M111_BYTES_PER_PIXEL] = level;
            line[x * MT9M111_BYTES_PER_PIXEL + 1] = level >> (MT9M111_LEVEL_BITS - MT9M111_RAW_LOW_BITS);
        }
    }
}

static GBytes *mt9m111_render_frame(GBytes *scene, const void *opaque) {
    const MT9M111Picture *picture = opaque;
    const uint8_t *pixels = scene ? g_bytes_get_data(scene, NULL) : NULL;
    size_t line_bytes = mt9m111_get_line_bytes(picture);
    uint8_t *frame = g_malloc(line_bytes * picture->height);

    for (uint32_t y = 0; y < picture->height; y++)
        mt9m111_render_line(pixels, picture, y, &frame[y * line_bytes]);
    return g_bytes_new_take(frame, line_bytes * picture->height);
}

static bool mt9m111_is_streaming(MT9M111State *s) {
    uint16_t stopped = MT9M111_RESET_RESET_MODE | MT9M111_RESET_ANALOG_STANDBY | MT9M111_RESET_RESET_SOC;

    if (!power_input_is_on(&s->vdd) || !clock_get_hz(s->clkin))
        return false;
    if (!(s->regs[MT9M111_RESET] & MT9M111_RESET_CHIP_ENABLE) || (s->regs[MT9M111_RESET] & stopped))
        return false;
    return !(s->regs[MT9M111_CLOCK_CTRL] & MT9M111_CLOCK_CTRL_SOC_STANDBY);
}

static bool mt9m111_is_frame_visible(MT9M111State *s, const MT9M111Picture *picture) {
    if (s->regs[MT9M111_RESET] & MT9M111_RESET_OUTPUT_DISABLE)
        return false;
    if (mt9m111_has_context_b(s, MT9M111_GLOBAL_CONTEXT_CONTROL_BLANK_FRAMES))
        return false;

    MT9M111Picture shown = s->frame_picture;
    shown.frame_level = picture->frame_level;
    return memcmp(picture, &shown, sizeof(*picture)) == 0;
}

static bool mt9m111_is_full_frame_program(MT9M111State *s) {
    return (s->regs[MT9M111_SEQUENCER_4] & MT9M111_SEQUENCER_4_PROGRAM) == MT9M111_SEQUENCER_4_PROGRAM_FULL_FRAME;
}

/* Measured on an MT9M111: program 4 switches the selected contexts at the end of a frame and clears its start bit. */
static void mt9m111_run_sequencer(MT9M111State *s) {
    if (!(s->regs[MT9M111_SEQUENCER_3] & MT9M111_SEQUENCER_3_START) || !mt9m111_is_full_frame_program(s))
        return;
    for (int i = 0; i < ARRAY_SIZE(CONTEXT_SWITCHES); i++) {
        if (s->regs[MT9M111_SEQUENCER_10] & CONTEXT_SWITCHES[i].enable)
            s->regs[MT9M111_GLOBAL_CONTEXT_CONTROL] |= CONTEXT_SWITCHES[i].context;
    }
    s->regs[MT9M111_SEQUENCER_3] &= ~MT9M111_SEQUENCER_3_START;
}

static uint32_t mt9m111_get_pattern_luma(uint32_t pattern) {
    uint32_t sum = 0;

    if (pattern != MT9M111_TPG_CTRL_TPG_SEL_COLOR_BARS)
        return mt9m111_get_pattern_level(pattern, MT9M111_ARRAY_HEIGHT / 2);
    for (uint32_t i = 0; i < MT9M111_BAR_COUNT; i++)
        sum += COLOR_BARS[i].y - MT9M111_LUMA_BLACK;
    return sum / MT9M111_BAR_COUNT;
}

/*
 * Measured on an MT9M111: the exposure time is a number of zones of a quarter of the flicker period, and a picture
 * that stays dark drives it to the limit. The host camera has its own automatic exposure, so only the test patterns
 * are regulated here.
 */
static void mt9m111_adjust_exposure(MT9M111State *s) {
    uint32_t pattern = s->regs[MT9M111_TPG_CTRL] & MT9M111_TPG_CTRL_TPG_SEL;

    if (!pattern || !(s->regs[MT9M111_OPER_MODE_CTRL] & MT9M111_OPER_MODE_CTRL_AUTOEXPO_EN))
        return;

    uint32_t luma = mt9m111_get_pattern_luma(pattern);
    uint32_t target = s->regs[MT9M111_AE_TARGET] & MT9M111_AE_TARGET_LUMA;
    uint32_t range = (s->regs[MT9M111_AE_TARGET] & MT9M111_AE_TARGET_RANGE) >> MT9M111_AE_TARGET_RANGE_SHIFT;
    uint32_t max_zones = (s->regs[MT9M111_AUTO_EXPOSURE_3] & MT9M111_AUTO_EXPOSURE_3_MAX_ZONES) >>
        MT9M111_AUTO_EXPOSURE_3_MAX_ZONES_SHIFT;
    uint32_t zones = s->regs[MT9M111_AUTO_EXPOSURE_10];

    if (zones > max_zones || (luma > target + range && zones > 0)) {
        zones--;
    } else if (luma + range < target && zones < max_zones) {
        zones++;
    }
    s->regs[MT9M111_AUTO_EXPOSURE_10] = zones;
    s->regs[MT9M111_AUTO_EXPOSURE_12] = luma << MT9M111_LEVEL_BITS;
    s->regs[MT9M111_AUTO_EXPOSURE_13] = luma;
    s->regs[MT9M111_SHUTTER_WIDTH] =
        MAX(zones * s->regs[MT9M111_AUTO_EXPOSURE_14] / MT9M111_ZONES_PER_FLICKER_PERIOD, 1);
}

/*
 * The renderer gets every new scene and picture geometry here, one frame period before the video port shows them.
 * A frame whose geometry is not rendered yet does not appear, like the bad frames that the sensor hides.
 */
static void mt9m111_send_frame(MT9M111State *s) {
    mt9m111_run_sequencer(s);
    mt9m111_adjust_exposure(s);
    s->frame_count++;

    MT9M111Picture picture = mt9m111_get_picture(s);
    MT9M111Readout readout = mt9m111_get_readout(s);

    GBytes *scene = s->videodev ? videodev_read_frame(s->videodev, s->frame_start_ns) : NULL;
    if (scene) {
        g_clear_pointer(&s->scene, g_bytes_unref);
        s->scene = scene;
    }

    g_autoptr(GBytes) replaced = NULL;
    GBytes *rendered = camera_renderer_take(&s->renderer, &s->frame_picture);
    if (rendered) {
        replaced = s->frame;
        s->frame = rendered;
    }
    camera_renderer_request(&s->renderer, s->scene, &picture);

    if (mt9m111_is_frame_visible(s, &picture)) {
        CameraFrame frame = {
            .signals = mt9m111_get_signals(&readout, &picture),
            .data = g_bytes_get_data(s->frame, NULL),
        };
        camera_source_send_frame(&s->video, &frame);
    } else {
        camera_source_stop(&s->video);
    }

    uint64_t frame_clocks = (uint64_t) readout.line_clocks * readout.frame_rows;
    s->frame_start_ns += MAX(muldiv64(frame_clocks, NANOSECONDS_PER_SECOND, readout.clock_hz), SCALE_MS);
    timer_mod(s->frame_timer, s->frame_start_ns);
}

static void mt9m111_handle_frame_timer(void *opaque) {
    mt9m111_send_frame(opaque);
}

static void mt9m111_update_output(MT9M111State *s) {
    bool is_running = mt9m111_is_streaming(s);

    if (is_running == s->is_running)
        return;

    s->is_running = is_running;
    if (is_running) {
        if (s->videodev)
            videodev_start(s->videodev, MT9M111_ARRAY_WIDTH, MT9M111_ARRAY_HEIGHT);
        s->frame_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        mt9m111_send_frame(s);
    } else {
        timer_del(s->frame_timer);
        camera_source_stop(&s->video);
        if (s->videodev)
            videodev_stop(s->videodev);
        g_clear_pointer(&s->scene, g_bytes_unref);
    }
}

static void mt9m111_write_reset(MT9M111State *s, uint16_t value) {
    if (value & MT9M111_RESET_RESET_MODE) {
        mt9m111_reset_pages(s, 0, 1);
        value |= MT9M111_RESET_CHIP_ENABLE;
    }
    if (value & MT9M111_RESET_RESET_SOC)
        mt9m111_reset_pages(s, 1, MT9M111_PAGE_COUNT - 1);
    s->regs[MT9M111_RESET] = value & ~MT9M111_RESET_RESTART_FRAME;
    mt9m111_update_output(s);
}

static void mt9m111_write_reg(MT9M111State *s, uint32_t reg, uint16_t value) {
    if (reg == MT9M111_RESET) {
        mt9m111_write_reset(s, value);
        return;
    }
    if (reg >= MT9M111_REG_COUNT || mt9m111_is_held_in_reset(s, reg))
        return;

    switch (reg) {
        case MT9M111_CHIP_VERSION:
        case MT9M111_CHIP_VERSION_COPY:
        case MT9M111_LINE_COUNTER:
        case MT9M111_FRAME_COUNTER:
        case MT9M111_REDUCER_XZOOM_CURRENT:
        case MT9M111_REDUCER_YZOOM_CURRENT:
            break;

        case MT9M111_CONTEXT_CONTROL:
            s->regs[MT9M111_GLOBAL_CONTEXT_CONTROL] = value;
            break;

        case MT9M111_GLOBAL_GAIN:
            s->regs[MT9M111_GREEN1_GAIN] = value;
            s->regs[MT9M111_BLUE_GAIN] = value;
            s->regs[MT9M111_RED_GAIN] = value;
            s->regs[MT9M111_GREEN2_GAIN] = value;
            break;

        case MT9M111_SEQUENCER_3:
            s->regs[reg] = value;
            if ((value & MT9M111_SEQUENCER_3_START) && !mt9m111_is_full_frame_program(s))
                DEBUG_UNIMP(&s->dbg, "sequencer program %04X\n", s->regs[MT9M111_SEQUENCER_4]);
            break;

        case MT9M111_CLOCK_CTRL:
            s->regs[reg] = value;
            mt9m111_update_output(s);
            break;

        default:
            s->regs[reg] = value;
            break;
    }
}

static void mt9m111_write(MT9M111State *s, uint8_t index, uint16_t value) {
    uint32_t reg = s->page * MT9M111_PAGE_REGS + index;

    DEBUG_IO_WRITE(&s->dbg, reg, 2, value);
    if (index == MT9M111_PAGE_MAP) {
        s->page = value & MT9M111_PAGE_MAP_PAGE;
        return;
    }
    mt9m111_write_reg(s, reg, value);
}

static int mt9m111_event(I2CTarget *target, enum i2c_event event) {
    MT9M111State *s = MT9M111(OBJECT(target));

    if (!power_input_is_on(&s->vdd) || !clock_get_hz(s->clkin))
        return -1;

    if (event == I2C_START_SEND || event == I2C_START_SEND_ASYNC)
        s->has_index = false;
    s->is_low_byte = false;
    return 0;
}

static uint8_t mt9m111_recv(I2CTarget *target) {
    MT9M111State *s = MT9M111(OBJECT(target));

    if (s->index == MT9M111_BYTE_WISE_ADDR)
        return mt9m111_read(s, s->half_reg);

    uint16_t value = mt9m111_read(s, s->index);

    s->half_reg = s->index;
    s->is_low_byte = !s->is_low_byte;
    if (s->is_low_byte)
        return value >> 8;
    s->index++;
    return value;
}

static int mt9m111_send(I2CTarget *target, uint8_t data) {
    MT9M111State *s = MT9M111(OBJECT(target));

    if (!s->has_index) {
        s->index = data;
        s->has_index = true;
        return 0;
    }
    if (s->index == MT9M111_BYTE_WISE_ADDR) {
        mt9m111_write(s, s->half_reg, (s->high_byte << 8) | data);
        return 0;
    }

    s->is_low_byte = !s->is_low_byte;
    if (s->is_low_byte) {
        s->half_reg = s->index;
        s->high_byte = data;
        return 0;
    }
    mt9m111_write(s, s->index, (s->high_byte << 8) | data);
    s->index++;
    return 0;
}

static void mt9m111_reset(DeviceState *dev) {
    MT9M111State *s = MT9M111(dev);

    mt9m111_reset_pages(s, 0, MT9M111_PAGE_COUNT);
    s->page = 0;
    s->index = 0;
    s->has_index = false;
    s->is_low_byte = false;
    s->half_reg = 0;
    s->high_byte = 0;
    mt9m111_update_output(s);
}

/* MT9M111 datasheet, DC electrical characteristics. */
static const PowerInputSpec mt9m111_vdd = {
    .name = "VDD",
    .min_mv = 2500,
    .max_mv = 3100,
};

static void mt9m111_handle_vdd(PowerInput *input) {
    MT9M111State *s = container_of(input, MT9M111State, vdd);

    if (power_input_is_on(input)) {
        mt9m111_reset(DEVICE(s));
    } else {
        mt9m111_update_output(s);
    }
}

static void mt9m111_handle_clkin(void *opaque, ClockEvent _event) {
    mt9m111_update_output(opaque);
}

static void mt9m111_realize(DeviceState *dev, Error **errp) {
    MT9M111State *s = MT9M111(dev);

    if (!videodev_check(&s->videodev, errp))
        return;
    debug_channel_init_device_regs(&s->dbg, dev, &mt9m111_debug_regs);
    s->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, mt9m111_handle_frame_timer, s);
    camera_renderer_start(&s->renderer, "mt9m111-render", mt9m111_render_frame, sizeof(MT9M111Picture));
}

static void mt9m111_unrealize(DeviceState *dev) {
    MT9M111State *s = MT9M111(dev);

    camera_renderer_stop(&s->renderer);
    if (s->is_running && s->videodev)
        videodev_stop(s->videodev);
    timer_free(s->frame_timer);
    g_clear_pointer(&s->scene, g_bytes_unref);
    g_clear_pointer(&s->frame, g_bytes_unref);
    debug_channel_cleanup(&s->dbg);
}

static const Property mt9m111_properties[] = {
    DEFINE_PROP_UINT32("addr", MT9M111State, i2c_address, 0),
    DEFINE_PROP_LINK("videodev", MT9M111State, videodev, TYPE_VIDEODEV, Videodev *),
};

static void mt9m111_init(Object *obj) {
    static const char *const video_lines[CAMERA_SIGNALS] = {
        "PIXCLK", "LINE_VALID", "FRAME_VALID", "DOUT0", "DOUT1", "DOUT2", "DOUT3", "DOUT4", "DOUT5", "DOUT6", "DOUT7",
    };
    MT9M111State *s = MT9M111(obj);
    DeviceState *dev = DEVICE(obj);

    s->clkin = qdev_init_clock_in(dev, "CLKIN", mt9m111_handle_clkin, s, ClockUpdate);
    power_input_init(&s->vdd, dev, &mt9m111_vdd, mt9m111_handle_vdd);
    camera_source_port_init(&s->video, dev, "VIDEO");
    camera_source_port_add_pins(&s->video, video_lines);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "SCLK", "SDATA");
}

static void mt9m111_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *k = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, mt9m111_properties);
    device_class_set_legacy_reset(dc, mt9m111_reset);
    dc->realize = mt9m111_realize;
    dc->unrealize = mt9m111_unrealize;
    k->event = mt9m111_event;
    k->recv = mt9m111_recv;
    k->send = mt9m111_send;
}

static const TypeInfo mt9m111_types[] = {
    {
        .name = TYPE_MT9M111,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(MT9M111State),
        .instance_init = mt9m111_init,
        .class_init = mt9m111_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_I2C_TARGET },
            { }
        },
    },
};

DEFINE_TYPES(mt9m111_types)
