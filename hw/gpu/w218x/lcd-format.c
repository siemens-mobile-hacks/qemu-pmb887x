/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"

#include "regs.h"
#include "w218x.h"

#define PORT_LINES MAKE_64BIT_MASK(0, 18)
#define PORT_CHANNEL_BITS 6
/* LCD_TYPE 0-3 are TFT panels with 3 + type bits per colour channel. */
#define TFT_CHANNEL_BITS_MIN 3
#define STN_LEVEL_BITS 4
#define STN_LEVELS BIT(STN_LEVEL_BITS)
#define STN_FIRST_TYPE 4
#define GROUP_COLORS_MAX 16
#define GROUP_HALVES 2
#define SPLIT_HALF_TRANSFERS 3
#define SPLIT_CLOCK_LINE 8
#define SPLIT_CLOCK_HIGH_TRANSFERS 6
#define SPLIT_CLOCK_PERIOD 16
/* Measured on a W2182: the shift clock of a split group after SPLIT_CLOCK_HIGH_TRANSFERS, bit 0 first. */
#define SPLIT_CLOCK_PATTERN 0xC633
#define DITHER_SHIFTS 5

enum TftModulation {
    TFT_MODULATION_OFF,
    TFT_MODULATION_ONE_BIT,
    TFT_MODULATION_TWO_BITS,
    TFT_MODULATION_DARKER,
};

/* Named after the share of lit pixels. */
enum Dither {
    DITHER_OFF,
    DITHER_2_OF_17,
    DITHER_1_OF_5,
    DITHER_1_OF_4,
    DITHER_1_OF_3,
    DITHER_2_OF_5,
    DITHER_3_OF_7,
    DITHER_1_OF_2,
    DITHER_4_OF_7,
    DITHER_3_OF_5,
    DITHER_2_OF_3,
    DITHER_12_OF_17,
    DITHER_3_OF_4,
    DITHER_4_OF_5,
    DITHER_15_OF_17,
    DITHER_ON,
};

typedef struct DitherPattern DitherPattern;
typedef struct StnType StnType;
typedef struct ColorChannel ColorChannel;

/* Bit n of @lit is pixel n of line 0 in frame 0. Every line and every frame shifts the pattern. */
struct DitherPattern {
    uint8_t period;
    uint32_t lit;
    uint8_t line_shifts[DITHER_SHIFTS];
    uint8_t frame_shifts[DITHER_SHIFTS];
    /* The shift per line and per frame of the patterns without shift tables. */
    uint8_t line_step;
    uint8_t frame_step;
};

/*
 * An STN panel takes one bit per colour and a group of colours with every shift clock. lines[n] is the port line of
 * colour n. The even and the odd colours of a split group go out one after the other.
 */
struct StnType {
    uint8_t pixel_colors;
    uint8_t group_colors;
    bool is_split;
    uint8_t lines[GROUP_COLORS_MAX];
};

struct ColorChannel {
    uint32_t value;
    uint32_t bits;
};

/* All tables are measured on a W2182. */
static const DitherPattern DITHERS[] = {
    [DITHER_OFF] = { .period = 1, .lit = 0x0 },
    [DITHER_2_OF_17] = { .period = 17, .lit = 0x00024, .line_step = 13, .frame_step = 6 },
    [DITHER_1_OF_5] = { .period = 5, .lit = 0x10, .line_shifts = { 0, 4, 1, 3, 2 }, .frame_shifts = { 0, 3, 1, 2, 4 } },
    [DITHER_1_OF_4] = { .period = 4, .lit = 0x8, .line_shifts = { 0, 3, 1, 2 }, .frame_shifts = { 0, 2, 1, 3 } },
    [DITHER_1_OF_3] = { .period = 3, .lit = 0x4, .line_step = 1, .frame_step = 1 },
    [DITHER_2_OF_5] = { .period = 5, .lit = 0x14, .line_step = 2, .frame_step = 1 },
    [DITHER_3_OF_7] = { .period = 7, .lit = 0x15, .line_step = 4, .frame_step = 1 },
    [DITHER_1_OF_2] = { .period = 2, .lit = 0x1, .line_step = 1, .frame_step = 1 },
    [DITHER_4_OF_7] = { .period = 7, .lit = 0x6A, .line_step = 4, .frame_step = 1 },
    [DITHER_3_OF_5] = { .period = 5, .lit = 0x0B, .line_step = 2, .frame_step = 1 },
    [DITHER_2_OF_3] = { .period = 3, .lit = 0x3, .line_step = 1, .frame_step = 1 },
    [DITHER_12_OF_17] = { .period = 17, .lit = 0x157FA, .line_step = 13, .frame_step = 7 },
    [DITHER_3_OF_4] = { .period = 4, .lit = 0x7, .line_shifts = { 0, 3, 1, 2 }, .frame_shifts = { 0, 2, 1, 3 } },
    [DITHER_4_OF_5] = { .period = 5, .lit = 0x0F, .line_shifts = { 0, 4, 1, 3, 2 }, .frame_shifts = { 0, 3, 1, 2, 4 } },
    [DITHER_15_OF_17] = { .period = 17, .lit = 0x1FFDB, .line_step = 13, .frame_step = 6 },
    [DITHER_ON] = { .period = 1, .lit = 0x1 },
};

/* The patterns of a level by STN_FM; a colour is on where either pattern is lit. */
static const uint8_t STN_DITHERS[][STN_LEVELS][2] = {
    {
        { DITHER_OFF }, { DITHER_OFF }, { DITHER_OFF }, { DITHER_OFF },
        { DITHER_OFF }, { DITHER_OFF }, { DITHER_OFF }, { DITHER_OFF },
        { DITHER_ON }, { DITHER_ON }, { DITHER_ON }, { DITHER_ON },
        { DITHER_ON }, { DITHER_ON }, { DITHER_ON }, { DITHER_ON },
    },
    {
        { DITHER_OFF }, { DITHER_OFF }, { DITHER_1_OF_4 }, { DITHER_1_OF_4 },
        { DITHER_1_OF_3 }, { DITHER_1_OF_3 }, { DITHER_1_OF_2 }, { DITHER_1_OF_2 },
        { DITHER_2_OF_3 }, { DITHER_2_OF_3 }, { DITHER_3_OF_4 }, { DITHER_3_OF_4 },
        { DITHER_15_OF_17 }, { DITHER_15_OF_17 }, { DITHER_ON }, { DITHER_ON },
    },
    {
        { DITHER_OFF }, { DITHER_2_OF_17 }, { DITHER_1_OF_5 }, { DITHER_1_OF_4 },
        { DITHER_1_OF_3 }, { DITHER_2_OF_5 }, { DITHER_3_OF_7 }, { DITHER_1_OF_2 },
        { DITHER_4_OF_7 }, { DITHER_3_OF_5 }, { DITHER_2_OF_3 }, { DITHER_12_OF_17 },
        { DITHER_3_OF_4 }, { DITHER_4_OF_5 }, { DITHER_15_OF_17 }, { DITHER_ON },
    },
    {
        { DITHER_OFF }, { DITHER_2_OF_17 }, { DITHER_1_OF_4, DITHER_1_OF_5 }, { DITHER_1_OF_4 },
        { DITHER_1_OF_3 }, { DITHER_1_OF_3, DITHER_2_OF_5 }, { DITHER_1_OF_2, DITHER_3_OF_7 }, { DITHER_1_OF_2 },
        { DITHER_2_OF_3, DITHER_4_OF_7 }, { DITHER_2_OF_3, DITHER_3_OF_5 }, { DITHER_2_OF_3 }, { DITHER_12_OF_17 },
        { DITHER_15_OF_17 }, { DITHER_15_OF_17, DITHER_4_OF_5 }, { DITHER_ON }, { DITHER_ON },
    },
};

static const StnType STN_TYPES[] = {
    { .pixel_colors = 3, .group_colors = 4, .lines = { 7, 6, 17, 16 } },
    { .pixel_colors = 3, .group_colors = 16, .is_split = true,
        .lines = { 7, 7, 6, 6, 17, 17, 16, 16, 15, 15, 14, 14, 13, 13, 12, 12 } },
    { .pixel_colors = 3, .group_colors = 8, .lines = { 7, 6, 17, 16, 15, 14, 13, 12 } },
    { .pixel_colors = 3, .group_colors = 16, .lines = { 3, 11, 2, 10, 1, 9, 0, 8, 7, 15, 6, 14, 17, 13, 16, 12 } },
    { .pixel_colors = 1, .group_colors = 4, .lines = { 7, 6, 17, 16 } },
    { .pixel_colors = 1, .group_colors = 8, .lines = { 7, 6, 17, 16, 15, 14, 13, 12 } },
};

static bool dither_is_lit(enum Dither dither, uint32_t x, uint32_t line, uint32_t frame) {
    const DitherPattern *pattern = &DITHERS[dither];
    uint32_t line_phase = line % pattern->period;
    uint32_t frame_phase = frame % pattern->period;
    uint32_t shift = (line_phase * pattern->line_step) + (frame_phase * pattern->frame_step);

    if (pattern->period <= DITHER_SHIFTS)
        shift += pattern->line_shifts[line_phase] + pattern->frame_shifts[frame_phase];
    return (pattern->lit & BIT((x + shift) % pattern->period)) != 0;
}

/* Measured on a W2182: the weights are 5, 9 and 2 of 16, and the panel types fill the low bits differently. */
static ColorChannel color_get_luma(const W218xColor *color, uint32_t type) {
    if (type >= STN_FIRST_TYPE) {
        uint32_t sum = ((color->red >> 4) * 5) + ((color->green >> 4) * 9) + ((color->blue >> 4) * 2);

        return (ColorChannel) { .value = (sum + 12) >> 4, .bits = STN_LEVEL_BITS };
    }

    uint32_t fill = type + TFT_CHANNEL_BITS_MIN < PORT_CHANNEL_BITS ? 1 : 0;
    uint32_t red = (color->red >> 2) | fill;
    uint32_t blue = (color->blue >> 2) | fill;
    uint32_t sum = (red * 5) + ((color->green >> 2) * 9) + (blue * 2);
    return (ColorChannel) { .value = sum >> 4, .bits = PORT_CHANNEL_BITS };
}

/* The frame modulation works on R5G6B5 colours. */
static ColorChannel color_get_channel(const W218xColor *color, uint32_t index) {
    switch (index) {
        case 0:
            return (ColorChannel) { .value = color->red >> 3, .bits = 5 };
        case 1:
            return (ColorChannel) { .value = color->green >> 2, .bits = 6 };
        default:
            return (ColorChannel) { .value = color->blue >> 3, .bits = 5 };
    }
}

/* The modulation shows the highest dropped bits as a share of brighter pixels and moves the scale one step down. */
static uint32_t tft_modulate(
    enum TftModulation modulation,
    ColorChannel channel,
    uint32_t output_bits,
    uint32_t x,
    uint32_t line,
    uint32_t frame
) {
    static const uint8_t SHARES[][4] = {
        [TFT_MODULATION_ONE_BIT] = { DITHER_1_OF_2, DITHER_ON },
        [TFT_MODULATION_TWO_BITS] = { DITHER_1_OF_3, DITHER_1_OF_2, DITHER_2_OF_3, DITHER_ON },
    };
    uint32_t dropped_bits = channel.bits - output_bits;
    uint32_t value = channel.value >> dropped_bits;

    if (value == 0)
        return 0;
    if (modulation == TFT_MODULATION_DARKER)
        return value - 1;

    uint32_t share_bits = MIN((uint32_t) modulation, dropped_bits);
    if (share_bits == 0)
        return value;

    uint32_t share = extract32(channel.value, dropped_bits - share_bits, share_bits);
    return value - 1 + dither_is_lit(SHARES[share_bits][share], x, line, frame);
}

static uint32_t tft_pack_channels(uint32_t red, uint32_t green, uint32_t blue) {
    return (red << (2 * PORT_CHANNEL_BITS)) | (green << PORT_CHANNEL_BITS) | blue;
}

static void tft_encode_line(
    uint32_t control,
    uint32_t type,
    uint32_t line,
    uint32_t frame,
    const W218xColor *colors,
    uint32_t pixels,
    uint32_t *words
) {
    enum TftModulation modulation = (control & W218X_LCD_FORMAT_TFT_FM) >> W218X_LCD_FORMAT_TFT_FM_SHIFT;
    bool is_mono = (control & W218X_LCD_FORMAT_COLOR_TO_MONO) != 0;
    uint32_t output_bits = TFT_CHANNEL_BITS_MIN + type;
    uint32_t dropped_bits = 8 - output_bits;

    if (modulation == TFT_MODULATION_OFF && !is_mono) {
        for (uint32_t x = 0; x < pixels; x++) {
            words[x] = tft_pack_channels(colors[x].red >> dropped_bits, colors[x].green >> dropped_bits,
                colors[x].blue >> dropped_bits);
        }
        return;
    }

    for (uint32_t x = 0; x < pixels; x++) {
        ColorChannel luma = color_get_luma(&colors[x], type);
        uint32_t values[W218X_COLOR_CHANNELS];

        for (uint32_t i = 0; i < W218X_COLOR_CHANNELS; i++) {
            ColorChannel channel = is_mono ? luma : color_get_channel(&colors[x], i);

            if (channel.bits < output_bits) {
                channel.value = w218x_expand_channel_5_to_6(channel.value);
                channel.bits = output_bits;
            }
            values[i] = tft_modulate(modulation, channel, output_bits, x, line, frame);
        }
        words[x] = tft_pack_channels(values[0], values[1], values[2]);
    }
}

static bool stn_is_color_on(uint32_t control, ColorChannel channel, uint32_t x, uint32_t line, uint32_t frame) {
    uint32_t modulation = (control & W218X_LCD_FORMAT_STN_FM) >> W218X_LCD_FORMAT_STN_FM_SHIFT;
    const uint8_t *dithers = STN_DITHERS[modulation][channel.value >> (channel.bits - STN_LEVEL_BITS)];

    return dither_is_lit(dithers[0], x, line, frame) || dither_is_lit(dithers[1], x, line, frame);
}

/* The port repeats the last complete group until the next one is ready, also across lines and frames. */
static void stn_encode_line(
    uint32_t control,
    W218xLcdFormat *format,
    uint32_t type,
    uint32_t line,
    const W218xColor *colors,
    uint32_t pixels,
    uint32_t *words
) {
    const StnType *stn = &STN_TYPES[type - STN_FIRST_TYPE];
    bool is_mono = (control & W218X_LCD_FORMAT_COLOR_TO_MONO) != 0;
    uint32_t sent[GROUP_HALVES] = { format->group_lines, format->group_lines };
    uint32_t next[GROUP_HALVES] = { 0, 0 };
    uint32_t group_transfers = 0;
    uint32_t group_color = 0;

    for (uint32_t x = 0; x < pixels; x++) {
        words[x] = sent[group_transfers < SPLIT_HALF_TRANSFERS ? 0 : 1];
        group_transfers++;

        for (uint32_t i = 0; i < stn->pixel_colors; i++) {
            ColorChannel channel = is_mono ? color_get_luma(&colors[x], type) : color_get_channel(&colors[x], i);
            uint32_t half = stn->is_split ? group_color % GROUP_HALVES : 0;

            if (stn_is_color_on(control, channel, x, line, format->frame))
                next[half] |= BIT(stn->lines[group_color]);
            if (++group_color < stn->group_colors)
                continue;

            sent[0] = next[0];
            sent[1] = next[stn->is_split ? 1 : 0];
            next[0] = 0;
            next[1] = 0;
            group_transfers = 0;
            group_color = 0;
        }
    }
    format->group_lines = sent[1];
}

static uint32_t lcd_format_get_data_lines(uint32_t type) {
    uint32_t lines = 0;

    if (type < STN_FIRST_TYPE) {
        uint32_t channel = MAKE_64BIT_MASK(0, TFT_CHANNEL_BITS_MIN + type);

        return tft_pack_channels(channel, channel, channel);
    }
    for (uint32_t i = 0; i < STN_TYPES[type - STN_FIRST_TYPE].group_colors; i++)
        lines |= BIT(STN_TYPES[type - STN_FIRST_TYPE].lines[i]);
    return lines;
}

/* DATA_INV: a word goes out inverted when that switches fewer lines. The lines of a TFT panel idle high. */
static void lcd_format_invert_line(W218xLcdFormat *format, uint32_t type, uint32_t *words, uint32_t pixels) {
    uint32_t data_lines = lcd_format_get_data_lines(type);
    uint32_t sent = type < STN_FIRST_TYPE ? data_lines : format->sent_lines;

    for (uint32_t x = 0; x < pixels; x++) {
        if (ctpop32((words[x] ^ sent) & data_lines) * 2 > ctpop32(data_lines))
            words[x] ^= data_lines;
        sent = words[x];
    }
    format->sent_lines = sent;
}

static void stn_add_split_clock(uint32_t *words, uint32_t pixels) {
    for (uint32_t x = 0; x < pixels; x++) {
        bool is_high = x < SPLIT_CLOCK_HIGH_TRANSFERS ||
            (SPLIT_CLOCK_PATTERN & BIT((x - SPLIT_CLOCK_HIGH_TRANSFERS) % SPLIT_CLOCK_PERIOD));

        words[x] |= is_high ? BIT(SPLIT_CLOCK_LINE) : 0;
    }
}

void w218x_lcd_format_start(W218xLcdFormat *format) {
    *format = (W218xLcdFormat) { .group_lines = PORT_LINES, .sent_lines = PORT_LINES };
}

void w218x_lcd_format_encode_line(
    uint32_t control,
    W218xLcdFormat *format,
    uint32_t line,
    const W218xColor *colors,
    uint32_t pixels,
    uint32_t *words
) {
    uint32_t type = control & W218X_LCD_FORMAT_LCD_TYPE;

    if (type >= STN_FIRST_TYPE + ARRAY_SIZE(STN_TYPES)) {
        for (uint32_t x = 0; x < pixels; x++)
            words[x] = PORT_LINES;
        return;
    }

    if (type < STN_FIRST_TYPE) {
        tft_encode_line(control, type, line, format->frame, colors, pixels, words);
    } else {
        stn_encode_line(control, format, type, line, colors, pixels, words);
    }
    if (control & W218X_LCD_FORMAT_DATA_INV)
        lcd_format_invert_line(format, type, words, pixels);
    if (type >= STN_FIRST_TYPE && STN_TYPES[type - STN_FIRST_TYPE].is_split)
        stn_add_split_clock(words, pixels);
}
