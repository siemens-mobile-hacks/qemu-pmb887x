/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define PIXEL_BYTES 2
#define PIXEL_CHANNELS 3
#define CHANNEL_BITS 6
#define PHASES_PER_CYCLE 2
#define BUS_CYCLES_PER_PIXEL_MAX 3
/* LCD_FORMAT.LCD_TYPE 0-3 are panels with 3 + type bits per colour channel. */
#define LCD_TYPE_CHANNEL_BITS_MIN 3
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

static uint32_t tft_cli_get_lcd_type(W218xState *s) {
    return s->mm[W218X_LCD_FORMAT / 4] & W218X_LCD_FORMAT_LCD_TYPE;
}

static bool tft_cli_is_format_supported(W218xState *s) {
    bool is_wide = tft_cli_get_bus_width(s) == W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_16BIT;

    return (s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_NATIVE_666) &&
        (s->mm[W218X_GRAPHIC_CNTL / 4] & W218X_GRAPHIC_CNTL_FORMAT) == W218X_GRAPHIC_CNTL_FORMAT_RGB565 &&
        (!is_wide || tft_cli_get_format(s) <= FRAME_FORMAT_RGB666) &&
        tft_cli_get_lcd_type(s) + LCD_TYPE_CHANNEL_BITS_MIN <= CHANNEL_BITS;
}

static uint32_t rgb565_to_rgb666(uint16_t pixel) {
    uint32_t red = w218x_expand_channel_5_to_6(extract32(pixel, 11, 5));
    uint32_t green = extract32(pixel, 5, 6);
    uint32_t blue = w218x_expand_channel_5_to_6(extract32(pixel, 0, 5));

    return (red << (2 * CHANNEL_BITS)) | (green << CHANNEL_BITS) | blue;
}

/* Splits the RGB666 pixels into channels with the bits of LCD_TYPE. */
static void tft_cli_split_channels(W218xState *s, const uint32_t *pixels, uint32_t count, uint8_t *channels) {
    uint32_t unused_bits = CHANNEL_BITS - LCD_TYPE_CHANNEL_BITS_MIN - tft_cli_get_lcd_type(s);

    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t channel = 0; channel < PIXEL_CHANNELS; channel++) {
            uint32_t shift = (PIXEL_CHANNELS - 1 - channel) * CHANNEL_BITS;
            channels[i * PIXEL_CHANNELS + channel] = extract32(pixels[i], shift, CHANNEL_BITS) >> unused_bits;
        }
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

/* Returns the bus cycles of the active line @line, or NULL if it puts nothing on the bus. */
static uint32_t *tft_cli_encode_line(W218xState *s, uint32_t line, size_t *cycles) {
    uint32_t pixels = tft_cli_get_pixels(s);
    uint32_t address = s->tft_cli.surface_offset + line * s->tft_cli.surface_pitch;
    const uint8_t *surface = w218x_get_memory(s, address, pixels * PIXEL_BYTES);

    if (!pixels || !surface || !tft_cli_has_bus(s) || !tft_cli_is_format_supported(s))
        return NULL;

    g_autofree uint32_t *colors = g_new(uint32_t, pixels);
    g_autofree uint8_t *channels = g_new(uint8_t, pixels * PIXEL_CHANNELS);
    uint32_t *bytes = g_new(uint32_t, pixels * BUS_CYCLES_PER_PIXEL_MAX);

    for (uint32_t i = 0; i < pixels; i++)
        colors[i] = rgb565_to_rgb666(lduw_le_p(&surface[i * PIXEL_BYTES]));
    w218x_overlay_draw(s, line, 0, pixels, surface, colors);
    tft_cli_split_channels(s, colors, pixels, channels);

    if (tft_cli_get_bus_width(s) == W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_16BIT) {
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

void w218x_tft_cli_begin_frame(W218xState *s) {
    s->tft_cli.is_overrun = false;
    s->tft_cli.surface_offset = s->mm[W218X_GRAPHIC_OFFSET / 4] & W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET;
    s->tft_cli.surface_pitch = s->mm[W218X_GRAPHIC_PITCH / 4] & W218X_GRAPHIC_PITCH_GRAPHIC_PITCH;
    if (tft_cli_has_bus(s) && !tft_cli_is_format_supported(s))
        DEBUG_UNIMP(&s->dbg, "TFT-CLI frame format\n");
}

/* A line longer than its time on the bus loses the pixels at its end; a W2182 loses groups inside the line. */
void w218x_tft_cli_send_line(W218xState *s, uint32_t line, int64_t line_ns) {
    size_t cycles;
    g_autofree uint32_t *bytes = tft_cli_encode_line(s, line, &cycles);

    if (!bytes)
        return;

    size_t capacity = tft_cli_get_line_capacity(s, line_ns);
    if (cycles > capacity) {
        s->tft_cli.is_overrun = true;
        cycles = capacity;
    }
    w218x_lcd_pads_send(s, false, bytes, cycles);
}

bool w218x_tft_cli_end_frame(W218xState *s) {
    if (!tft_cli_has_bus(s) || s->tft_cli.is_overrun)
        return false;
    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT;
    w218x_irq_update(s);
    return true;
}

/* The bus while a frame runs: the byte on the panel data lines and the write strobe. */
bool w218x_tft_cli_sample_bus(W218xState *s, uint8_t *data, bool *strobe) {
    W218xScanPosition position;

    if (!w218x_display_get_stream_position(s, &position))
        return false;

    *data = 0;
    *strobe = true;

    uint32_t pixels = tft_cli_get_pixels(s);
    int64_t first_pixel_ns = tft_cli_get_first_pixel(s) * position.line_ns / position.line_pixels;
    int64_t active_ns = pixels * position.line_ns / position.line_pixels;
    int64_t elapsed_ns = position.time_ns - first_pixel_ns;
    if (!position.is_active || elapsed_ns < 0 || elapsed_ns >= active_ns)
        return true;

    size_t cycles;
    g_autofree uint32_t *bytes = tft_cli_encode_line(s, position.active_line, &cycles);
    if (!bytes)
        return true;

    uint32_t phase = muldiv64(elapsed_ns, cycles * PHASES_PER_CYCLE, active_ns);
    *data = bytes[phase / PHASES_PER_CYCLE];
    *strobe = phase % PHASES_PER_CYCLE != 0;
    return true;
}
