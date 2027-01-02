/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define PIXEL_CHANNELS 3
#define CHANNEL_BITS 6
#define PHASES_PER_CYCLE 2
#define BUS_CYCLES_PER_PIXEL_MAX 3
#define PREFIX_BYTES 8
/* Measured on a W2182: at this number of port clocks per bus cycle the pixel clock starts to lose pixels. */
#define BUS_CYCLE_CLOCKS 5

/* Codes of TFT_CLI_PORT_CNTL.RGB_FORMAT, measured on a W2182. */
enum FrameFormat {
    FRAME_FORMAT_RGB444 = 0,
    FRAME_FORMAT_RGB565 = 1,
    FRAME_FORMAT_RGB444_WORDS = 2,
    FRAME_FORMAT_RGB332 = 3,
    FRAME_FORMAT_RGB666 = 4,
};

static uint32_t tft_cli_get_bus_width(W218xState *s) {
    return s->mm[W218X_TFT_CLI_PORT_CNTL / 4] & W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH;
}

static uint32_t tft_cli_get_format(W218xState *s) {
    uint32_t port = s->mm[W218X_TFT_CLI_PORT_CNTL / 4];

    return (port & W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT) >> W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT_SHIFT;
}

/* Measured on a W2182: with the other codes of LCD_BUS_WIDTH the panel gets nothing and the frame never ends. */
static bool tft_cli_has_bus(W218xState *s) {
    uint32_t bus_width = tft_cli_get_bus_width(s);

    return bus_width == W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_8BIT ||
        bus_width == W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_16BIT;
}

static uint32_t tft_cli_get_first_pixel(W218xState *s) {
    return s->mm[W218X_ACTIVE_H_DISP / 4] & W218X_ACTIVE_H_DISP_ACTIVE_H_START;
}

static uint32_t tft_cli_get_pixels(W218xState *s) {
    uint32_t end_pixel = (s->mm[W218X_ACTIVE_H_DISP / 4] & W218X_ACTIVE_H_DISP_ACTIVE_H_END) >>
        W218X_ACTIVE_H_DISP_ACTIVE_H_END_SHIFT;

    return MAX(end_pixel, tft_cli_get_first_pixel(s)) - tft_cli_get_first_pixel(s);
}

static bool tft_cli_is_wide(W218xState *s) {
    return tft_cli_get_bus_width(s) == W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_16BIT;
}

static bool tft_cli_has_native_rgb666(W218xState *s) {
    return (s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_NATIVE_666) != 0;
}

static bool tft_cli_is_format_supported(W218xState *s) {
    uint32_t format = tft_cli_get_format(s);

    if (!tft_cli_is_wide(s))
        return true;
    return format < FRAME_FORMAT_RGB666 || (format == FRAME_FORMAT_RGB666 && tft_cli_has_native_rgb666(s));
}

static void tft_cli_split_channels(const uint32_t *words, uint32_t count, uint8_t *channels) {
    for (uint32_t i = 0; i < count; i++, channels += PIXEL_CHANNELS) {
        channels[0] = extract32(words[i], 2 * CHANNEL_BITS, CHANNEL_BITS);
        channels[1] = extract32(words[i], CHANNEL_BITS, CHANNEL_BITS);
        channels[2] = extract32(words[i], 0, CHANNEL_BITS);
    }
}

static uint8_t encode_rgb332(const uint8_t *channels) {
    return (channels[0] << 5) | (extract32(channels[1], 0, 3) << 2) | extract32(channels[2], 1, 2);
}

static uint16_t encode_rgb444(const uint8_t *channels) {
    return (extract32(channels[0], 0, 4) << 8) | (extract32(channels[1], 0, 4) << 4) | extract32(channels[2], 0, 4);
}

static uint16_t encode_rgb565(const uint8_t *channels) {
    return (extract32(channels[0], 1, 5) << 11) | (channels[1] << 5) | extract32(channels[2], 1, 5);
}

static size_t tft_cli_encode_8_lines(enum FrameFormat format, const uint8_t *channels, uint32_t pixels, uint32_t *out) {
    size_t count = 0;

    for (uint32_t i = 0; i < pixels; i++, channels += PIXEL_CHANNELS) {
        uint16_t word = format == FRAME_FORMAT_RGB565 ? encode_rgb565(channels) : encode_rgb444(channels);

        switch (format) {
            case FRAME_FORMAT_RGB444:
                if (i % 2 == 0) {
                    out[count++] = extract32(word, 4, 8);
                    out[count++] = extract32(word, 0, 4) << 4;
                } else {
                    out[count - 1] |= extract32(word, 8, 4);
                    out[count++] = extract32(word, 0, 8);
                }
                break;
            case FRAME_FORMAT_RGB332:
                out[count++] = encode_rgb332(channels);
                break;
            case FRAME_FORMAT_RGB666:
                for (uint32_t channel = 0; channel < PIXEL_CHANNELS; channel++)
                    out[count++] = channels[channel];
                break;
            default:
                out[count++] = extract32(word, 8, 8);
                out[count++] = extract32(word, 0, 8);
                break;
        }
    }
    return count;
}

/*
 * Measured on a W2182: without NATIVE_666 the low 32 of the 36 bits of a pixel pair go out as two x1R5G5B5 words, low
 * word first, with one byte per channel.
 */
static size_t tft_cli_encode_packed_rgb666(const uint32_t *words, uint32_t pixels, uint32_t *out) {
    size_t count = 0;

    for (uint32_t i = 0; i + 1 < pixels; i += 2) {
        uint32_t pair = (words[i] << (PIXEL_CHANNELS * CHANNEL_BITS)) | words[i + 1];

        for (uint32_t half = 0; half < 2; half++) {
            uint16_t word = extract32(pair, half * 16, 16);

            out[count++] = w218x_expand_channel_5_to_6(extract32(word, 10, 5));
            out[count++] = w218x_expand_channel_5_to_6(extract32(word, 5, 5));
            out[count++] = w218x_expand_channel_5_to_6(extract32(word, 0, 5));
        }
    }
    return count;
}

/* Of every 16-bit word only the low byte is on the lines of the 8-bit panel bus. */
static size_t tft_cli_encode_16_lines(
    enum FrameFormat format,
    const uint8_t *channels,
    uint32_t pixels,
    uint32_t *out
) {
    size_t count = 0;

    switch (format) {
        case FRAME_FORMAT_RGB332:
            for (uint32_t i = 0; i < pixels; i += 2)
                out[count++] = encode_rgb332(&channels[i * PIXEL_CHANNELS]);
            break;
        case FRAME_FORMAT_RGB666:
            for (uint32_t i = 0; i + 1 < pixels * PIXEL_CHANNELS; i += 2)
                out[count++] = (uint8_t) ((channels[i] << CHANNEL_BITS) | channels[i + 1]);
            break;
        case FRAME_FORMAT_RGB565:
            for (uint32_t i = 0; i < pixels; i++)
                out[count++] = (uint8_t) encode_rgb565(&channels[i * PIXEL_CHANNELS]);
            break;
        default:
            for (uint32_t i = 0; i < pixels; i++)
                out[count++] = (uint8_t) encode_rgb444(&channels[i * PIXEL_CHANNELS]);
            break;
    }
    return count;
}

/*
 * Returns the bus cycles of the active line @line, or NULL if it puts nothing on the bus.
 * @lcd_format is the state after the lines before it.
 */
static uint32_t *tft_cli_encode_line(W218xState *s, W218xLcdFormat *lcd_format, uint32_t line, size_t *cycles) {
    uint32_t pixels = tft_cli_get_pixels(s);
    uint32_t first_pixel = tft_cli_get_first_pixel(s);
    uint32_t first_line = s->mm[W218X_ACTIVE_V_DISP / 4] & W218X_ACTIVE_V_DISP_ACTIVE_V_START;

    if (!pixels || !tft_cli_has_bus(s) || !tft_cli_is_format_supported(s))
        return NULL;

    g_autofree W218xColor *colors = g_new(W218xColor, first_pixel + pixels);
    g_autofree uint32_t *words = g_new(uint32_t, pixels);
    uint32_t *bytes = g_new(uint32_t, pixels * BUS_CYCLES_PER_PIXEL_MAX);

    w218x_layers_draw_line(s, first_line + line, colors, first_pixel + pixels);
    w218x_lcd_format_encode_line(
        s->mm[W218X_LCD_FORMAT / 4],
        s->mm[W218X_MMREG_454 / 4],
        lcd_format,
        line,
        &colors[first_pixel],
        pixels,
        words
    );

    if (tft_cli_get_format(s) == FRAME_FORMAT_RGB666 && !tft_cli_has_native_rgb666(s)) {
        *cycles = tft_cli_encode_packed_rgb666(words, pixels, bytes);
        return bytes;
    }

    g_autofree uint8_t *channels = g_new(uint8_t, pixels * PIXEL_CHANNELS);
    tft_cli_split_channels(words, pixels, channels);
    if (tft_cli_is_wide(s)) {
        *cycles = tft_cli_encode_16_lines(tft_cli_get_format(s), channels, pixels, bytes);
    } else {
        *cycles = tft_cli_encode_8_lines(tft_cli_get_format(s), channels, pixels, bytes);
    }
    return bytes;
}

static size_t tft_cli_get_line_capacity(W218xState *s, int64_t line_ns) {
    uint64_t clocks = muldiv64(line_ns, w218x_clock_get_panel_port_hz(s), NANOSECONDS_PER_SECOND);

    return clocks / BUS_CYCLE_CLOCKS;
}

static uint32_t tft_cli_get_prefix_bytes(W218xState *s) {
    return s->mm[W218X_CLI_CMD_PREFIX / 4] & W218X_CLI_CMD_PREFIX_COUNT;
}

/* Measured on a W2182: on 16 lines an odd number of bytes repeats the prefix without end, and no image follows. */
static bool tft_cli_has_endless_prefix(W218xState *s) {
    return tft_cli_is_wide(s) && tft_cli_get_prefix_bytes(s) % 2 != 0;
}

/*
 * The commands before a frame. Measured on a W2182: after the eighth byte they start again with the first one. On 16
 * lines a strobe takes two bytes, and the 8-bit panel bus has the first one.
 */
static void tft_cli_send_prefix(W218xState *s) {
    uint32_t count = tft_cli_get_prefix_bytes(s);
    uint64_t items = deposit64(s->mm[W218X_CLI_CMD_PREFIX_DATA0 / 4], 32, 32, s->mm[W218X_CLI_CMD_PREFIX_DATA1 / 4]);
    uint32_t data_items = (s->mm[W218X_CLI_CMD_PREFIX_TYPE / 4] & W218X_CLI_CMD_PREFIX_TYPE_DATA_ITEM) >>
        W218X_CLI_CMD_PREFIX_TYPE_DATA_ITEM_SHIFT;

    for (uint32_t i = 0; i < count; i += tft_cli_is_wide(s) ? 2 : 1) {
        uint32_t index = i % PREFIX_BYTES;
        uint32_t byte = extract64(items, index * 8, 8);

        w218x_lcd_pads_send(s, !(data_items & BIT(index)), &byte, 1);
    }
}

void w218x_tft_cli_start_stream(W218xState *s) {
    w218x_lcd_format_start(&s->tft_cli.lcd_format);
    s->tft_cli.lines_left = 0;
}

void w218x_tft_cli_begin_frame(W218xState *s, uint32_t lines) {
    s->tft_cli.lines_left = lines;
    s->tft_cli.is_overrun = false;
    if (!tft_cli_has_bus(s))
        return;
    if (!tft_cli_is_format_supported(s))
        DEBUG_UNIMP(&s->dbg, "TFT-CLI frame format\n");
    tft_cli_send_prefix(s);
}

/* A line longer than its time on the bus loses the pixels at its end; a W2182 loses groups inside the line. */
static void tft_cli_put_line(W218xState *s, uint32_t line, int64_t line_ns) {
    if (tft_cli_has_endless_prefix(s)) {
        tft_cli_send_prefix(s);
        return;
    }

    size_t cycles;
    g_autofree uint32_t *bytes = tft_cli_encode_line(s, &s->tft_cli.lcd_format, line, &cycles);

    if (!bytes)
        return;

    size_t capacity = tft_cli_get_line_capacity(s, line_ns);
    if (cycles > capacity) {
        s->tft_cli.is_overrun = true;
        cycles = capacity;
    }
    w218x_lcd_pads_send(s, false, bytes, cycles);
}

bool w218x_tft_cli_send_line(W218xState *s, uint32_t line, int64_t line_ns) {
    if (!s->tft_cli.lines_left)
        return false;
    tft_cli_put_line(s, line, line_ns);
    s->tft_cli.lines_left--;
    return s->tft_cli.lines_left == 0;
}

bool w218x_tft_cli_end_frame(W218xState *s) {
    s->tft_cli.lcd_format.frame++;
    if (!tft_cli_has_bus(s) || tft_cli_has_endless_prefix(s) || s->tft_cli.is_overrun)
        return false;
    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT;
    w218x_irq_update(s);
    return true;
}

bool w218x_tft_cli_sample_bus(W218xState *s, W218xBusSample *sample) {
    W218xScanPosition position;

    if (!w218x_display_get_stream_position(s, &position))
        return false;

    *sample = (W218xBusSample) { .is_strobe_high = true, .is_image = true };

    uint32_t pixels = tft_cli_get_pixels(s);
    int64_t first_pixel_ns = tft_cli_get_first_pixel(s) * position.line_ns / position.line_pixels;
    int64_t active_ns = pixels * position.line_ns / position.line_pixels;
    int64_t elapsed_ns = position.time_ns - first_pixel_ns;
    if (!position.is_active || !s->tft_cli.lines_left || elapsed_ns < 0 || elapsed_ns >= active_ns)
        return true;

    W218xLcdFormat lcd_format = s->tft_cli.lcd_format;
    size_t cycles;
    g_autofree uint32_t *bytes = tft_cli_encode_line(s, &lcd_format, position.active_line, &cycles);
    if (!bytes)
        return true;

    uint32_t phase = muldiv64(elapsed_ns, cycles * PHASES_PER_CYCLE, active_ns);
    sample->data = bytes[phase / PHASES_PER_CYCLE];
    sample->is_strobe_high = phase % PHASES_PER_CYCLE != 0;
    return true;
}
