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
/* Measured on a W2182: the panel types fill the low bits of a short channel differently. */
#define SHORT_CHANNEL_FILL 0x03
#define TFT_RED_BLUE_FILL 0x07
#define STN_FILL 0x0F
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

/* Measured on a W2182: the weights are 5, 9 and 2 of 16, and the grey level has 6 bits. */
static uint8_t get_luma(const uint8_t *channels) {
    uint32_t sum = ((channels[0] >> 2) * 5) + ((channels[1] >> 2) * 9) + ((channels[2] >> 2) * 2);

    return ((sum >> 4) << 2) | SHORT_CHANNEL_FILL;
}

static void color_get_channels(const W218xColor *color, uint32_t type, bool is_mono, uint8_t *channels) {
    uint8_t red_blue_fill = 0;
    uint8_t green_fill = 0;

    if (color->low_bits) {
        bool is_stn = type >= STN_FIRST_TYPE;
        bool is_narrow = type + TFT_CHANNEL_BITS_MIN < PORT_CHANNEL_BITS;

        red_blue_fill = is_stn ? STN_FILL : (is_narrow ? TFT_RED_BLUE_FILL : SHORT_CHANNEL_FILL);
        green_fill = is_stn ? STN_FILL : SHORT_CHANNEL_FILL;
    }
    channels[0] = color->red | red_blue_fill;
    channels[1] = color->green | green_fill;
    channels[2] = color->blue | red_blue_fill;
    if (is_mono)
        memset(channels, get_luma(channels), W218X_COLOR_CHANNELS);
}

/* The modulation shows the highest dropped bits as a share of brighter pixels and moves the scale one step down. */
static uint32_t tft_modulate(
    enum TftModulation modulation,
    uint8_t channel,
    uint32_t output_bits,
    uint32_t x,
    uint32_t line,
    uint32_t frame
) {
    static const uint8_t SHARES[][4] = {
        [TFT_MODULATION_ONE_BIT] = { DITHER_1_OF_2, DITHER_ON },
        [TFT_MODULATION_TWO_BITS] = { DITHER_1_OF_3, DITHER_1_OF_2, DITHER_2_OF_3, DITHER_ON },
    };
    uint32_t dropped_bits = 8 - output_bits;
    uint32_t value = channel >> dropped_bits;

    if (value == 0 || modulation == TFT_MODULATION_OFF)
        return value;
    if (modulation == TFT_MODULATION_DARKER)
        return value - 1;

    uint32_t share = extract32(channel, dropped_bits - modulation, modulation);
    return value - 1 + dither_is_lit(SHARES[modulation][share], x, line, frame);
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
        uint8_t channels[W218X_COLOR_CHANNELS];
        uint32_t values[W218X_COLOR_CHANNELS];

        color_get_channels(&colors[x], type, is_mono, channels);
        for (uint32_t i = 0; i < W218X_COLOR_CHANNELS; i++)
            values[i] = tft_modulate(modulation, channels[i], output_bits, x, line, frame);
        words[x] = tft_pack_channels(values[0], values[1], values[2]);
    }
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

static uint32_t reverse_channel_lines(uint32_t channel) {
    return revbit32(channel) >> (32 - PORT_CHANNEL_BITS);
}

/* Measured on a W2182: the order acts on the six lines of a channel, so a narrower type loses some of its bits. */
static void tft_order_lines(uint32_t order, uint32_t type, uint32_t *words, uint32_t pixels) {
    uint32_t data_lines = lcd_format_get_data_lines(type);

    for (uint32_t x = 0; x < pixels; x++) {
        uint32_t red = extract32(words[x], 2 * PORT_CHANNEL_BITS, PORT_CHANNEL_BITS);
        uint32_t green = extract32(words[x], PORT_CHANNEL_BITS, PORT_CHANNEL_BITS);
        uint32_t blue = extract32(words[x], 0, PORT_CHANNEL_BITS);

        if (order & W218X_MMREG_454_SWAP_RED_BLUE) {
            uint32_t swapped = red;
            red = blue;
            blue = swapped;
        }
        if (order & W218X_MMREG_454_RED_REVERSE)
            red = reverse_channel_lines(red);
        if (order & W218X_MMREG_454_GREEN_REVERSE)
            green = reverse_channel_lines(green);
        if (order & W218X_MMREG_454_BLUE_REVERSE)
            blue = reverse_channel_lines(blue);
        words[x] = tft_pack_channels(red, green, blue) & data_lines;
    }
}

static bool stn_is_color_on(uint32_t control, uint8_t channel, uint32_t x, uint32_t line, uint32_t frame) {
    uint32_t modulation = (control & W218X_LCD_FORMAT_STN_FM) >> W218X_LCD_FORMAT_STN_FM_SHIFT;
    const uint8_t *dithers = STN_DITHERS[modulation][channel >> (8 - STN_LEVEL_BITS)];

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

        uint8_t channels[W218X_COLOR_CHANNELS];
        color_get_channels(&colors[x], type, is_mono, channels);
        for (uint32_t i = 0; i < stn->pixel_colors; i++) {
            uint32_t half = stn->is_split ? group_color % GROUP_HALVES : 0;

            if (stn_is_color_on(control, channels[i], x, line, format->frame))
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
    uint32_t line_order,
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
        if (line_order)
            tft_order_lines(line_order, type, words, pixels);
    } else {
        stn_encode_line(control, format, type, line, colors, pixels, words);
    }
    if (control & W218X_LCD_FORMAT_DATA_INV)
        lcd_format_invert_line(format, type, words, pixels);
    if (type >= STN_FIRST_TYPE && STN_TYPES[type - STN_FIRST_TYPE].is_split)
        stn_add_split_clock(words, pixels);
}
