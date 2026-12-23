/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define PIXEL_BYTES 2
#define PIXEL_CHANNELS 3
#define CHANNEL_BITS 6
#define PHASES_PER_CHANNEL 2
/* LCD_FORMAT.LCD_TYPE 0-3 are panels with 3 + type bits per colour channel. */
#define LCD_TYPE_CHANNEL_BITS_MIN 3
#define RGB_FORMAT_CHANNEL_BYTES (4u << W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT_SHIFT)
/* Frames repeat without a trigger. */
#define CLOCK_MODE_CONTINUOUS (1u << W218X_TFT_CLI_CNTL_CLOCK_MODE_SHIFT)
#define BUS_WIDTH_8 (2u << W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT)

static bool tft_cli_is_enabled(W218xState *s) {
    return (s->mm[W218X_GRAPHIC_CNTL / 4] & W218X_GRAPHIC_CNTL_EN_CRTC) &&
        (s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_STREAM_EN);
}

static bool tft_cli_is_continuous(W218xState *s) {
    return (s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_CLOCK_MODE) == CLOCK_MODE_CONTINUOUS;
}

static uint32_t tft_cli_get_first_line(W218xState *s) {
    return s->mm[W218X_ACTIVE_V_DISP / 4] & W218X_ACTIVE_V_DISP_ACTIVE_V_START;
}

static uint32_t tft_cli_get_end_line(W218xState *s) {
    return (s->mm[W218X_ACTIVE_V_DISP / 4] & W218X_ACTIVE_V_DISP_ACTIVE_V_END) >>
        W218X_ACTIVE_V_DISP_ACTIVE_V_END_SHIFT;
}

static uint32_t tft_cli_get_first_pixel(W218xState *s) {
    return s->mm[W218X_ACTIVE_H_DISP / 4] & W218X_ACTIVE_H_DISP_ACTIVE_H_START;
}

static uint32_t tft_cli_get_end_pixel(W218xState *s) {
    return (s->mm[W218X_ACTIVE_H_DISP / 4] & W218X_ACTIVE_H_DISP_ACTIVE_H_END) >>
        W218X_ACTIVE_H_DISP_ACTIVE_H_END_SHIFT;
}

static bool tft_cli_is_format_supported(W218xState *s) {
    uint32_t port = s->mm[W218X_TFT_CLI_PORT_CNTL / 4];
    uint32_t lcd_type = s->mm[W218X_LCD_FORMAT / 4] & W218X_LCD_FORMAT_LCD_TYPE;

    return (s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_NATIVE_666) &&
        (port & W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH) == BUS_WIDTH_8 &&
        (port & W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT) == RGB_FORMAT_CHANNEL_BYTES &&
        (s->mm[W218X_GRAPHIC_CNTL / 4] & W218X_GRAPHIC_CNTL_FORMAT) == W218X_GRAPHIC_CNTL_FORMAT_RGB565 &&
        lcd_type + LCD_TYPE_CHANNEL_BITS_MIN <= CHANNEL_BITS;
}

static const uint8_t *tft_cli_get_surface_line(W218xState *s, uint32_t line, uint32_t pixels) {
    uint32_t address = s->tft_cli.surface_offset + (line - tft_cli_get_first_line(s)) * s->tft_cli.surface_pitch;

    return w218x_get_memory(s, address, pixels * PIXEL_BYTES);
}

static uint32_t rgb565_to_rgb666(uint16_t pixel) {
    uint32_t red = w218x_expand_channel_5_to_6(extract32(pixel, 11, 5));
    uint32_t green = extract32(pixel, 5, 6);
    uint32_t blue = w218x_expand_channel_5_to_6(extract32(pixel, 0, 5));

    return (red << (2 * CHANNEL_BITS)) | (green << CHANNEL_BITS) | blue;
}

static uint8_t tft_cli_encode_channel(W218xState *s, uint32_t pixel, uint32_t channel) {
    uint32_t lcd_type = s->mm[W218X_LCD_FORMAT / 4] & W218X_LCD_FORMAT_LCD_TYPE;
    uint8_t value = extract32(pixel, (PIXEL_CHANNELS - 1 - channel) * CHANNEL_BITS, CHANNEL_BITS);

    return value >> (CHANNEL_BITS - LCD_TYPE_CHANNEL_BITS_MIN - lcd_type);
}

/* Makes the RGB666 pixels of a display line from the graphics at @surface and the overlay. */
static void tft_cli_compose_pixels(
    W218xState *s,
    uint32_t line,
    uint32_t first_pixel,
    uint32_t count,
    const uint8_t *surface,
    uint32_t *pixels
) {
    for (uint32_t i = 0; i < count; i++)
        pixels[i] = rgb565_to_rgb666(lduw_le_p(&surface[i * PIXEL_BYTES]));
    w218x_overlay_draw(s, line - tft_cli_get_first_line(s), first_pixel, count, surface, pixels);
}

static void tft_cli_send_line(W218xState *s) {
    uint32_t first_pixel = tft_cli_get_first_pixel(s);
    uint32_t end_pixel = tft_cli_get_end_pixel(s);

    if (end_pixel <= first_pixel || !tft_cli_is_format_supported(s))
        return;

    uint32_t pixels = end_pixel - first_pixel;
    const uint8_t *surface = tft_cli_get_surface_line(s, s->tft_cli.line, pixels);
    if (!surface)
        return;

    g_autofree uint32_t *colors = g_new(uint32_t, pixels);
    g_autofree uint32_t *bytes = g_new(uint32_t, pixels * PIXEL_CHANNELS);
    tft_cli_compose_pixels(s, s->tft_cli.line, 0, pixels, surface, colors);
    for (uint32_t i = 0; i < pixels * PIXEL_CHANNELS; i++)
        bytes[i] = tft_cli_encode_channel(s, colors[i / PIXEL_CHANNELS], i % PIXEL_CHANNELS);
    w218x_lcd_pads_send(s, false, bytes, pixels * PIXEL_CHANNELS);
}

static void tft_cli_schedule_line(W218xState *s) {
    timer_mod(&s->tft_cli.line_timer, s->tft_cli.frame_start_ns + (s->tft_cli.line + 1) * s->tft_cli.line_ns);
}

static void tft_cli_latch_surface(W218xState *s) {
    s->tft_cli.surface_offset = s->mm[W218X_GRAPHIC_OFFSET / 4] & W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET;
    s->tft_cli.surface_pitch = s->mm[W218X_GRAPHIC_PITCH / 4] & W218X_GRAPHIC_PITCH_GRAPHIC_PITCH;
}

static int64_t tft_cli_get_next_frame_ns(W218xState *s) {
    uint32_t period_lines = MAX(w218x_display_get_lines(s), tft_cli_get_end_line(s));

    return s->tft_cli.frame_start_ns + period_lines * s->tft_cli.line_ns;
}

static void tft_cli_begin_frame(W218xState *s, int64_t start_ns) {
    s->tft_cli.is_active = true;
    s->tft_cli.is_continuous = tft_cli_is_continuous(s);
    s->tft_cli.frame_start_ns = start_ns;
    s->tft_cli.line_ns = w218x_display_get_line_ns(s);
    s->tft_cli.line = tft_cli_get_first_line(s);
    tft_cli_latch_surface(s);
    tft_cli_schedule_line(s);
}

static void tft_cli_end_frame(W218xState *s) {
    s->tft_cli.is_active = false;
    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT;
    w218x_irq_update(s);
    if (tft_cli_is_continuous(s))
        tft_cli_begin_frame(s, tft_cli_get_next_frame_ns(s));
    w218x_command_fifo_release(s, W218X_WAIT_UNTIL_WAIT_VSYNC);
}

static void tft_cli_handle_line(void *opaque) {
    W218xState *s = opaque;

    if (s->tft_cli.line == tft_cli_get_first_line(s)) {
        tft_cli_latch_surface(s);
        if (!tft_cli_is_format_supported(s))
            DEBUG_UNIMP(&s->dbg, "TFT-CLI frame format\n");
        w218x_display_handle_vblank(s);
    }

    tft_cli_send_line(s);
    s->tft_cli.line++;
    if (s->tft_cli.line < tft_cli_get_end_line(s)) {
        tft_cli_schedule_line(s);
    } else {
        tft_cli_end_frame(s);
    }
}

void w218x_tft_cli_trigger(W218xState *s) {
    if (tft_cli_is_enabled(s) && !s->tft_cli.is_active)
        tft_cli_begin_frame(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/*
 * Continuous frames start in the vertical blank. Measured on a W2182: without CLOCK_MODE the current frame, or in the
 * vertical blank the next one, is still sent completely before the port runs from the CLI clock.
 */
void w218x_tft_cli_update(W218xState *s) {
    if (!tft_cli_is_enabled(s)) {
        s->tft_cli.is_active = false;
        s->tft_cli.cli_clock_ns = 0;
        timer_del(&s->tft_cli.line_timer);
    } else if (s->tft_cli.is_active) {
        if (s->tft_cli.is_continuous && !tft_cli_is_continuous(s))
            s->tft_cli.cli_clock_ns = tft_cli_get_next_frame_ns(s);
        s->tft_cli.is_continuous = tft_cli_is_continuous(s);
    } else if (tft_cli_is_continuous(s)) {
        int64_t blank_lines = (int64_t) w218x_display_get_lines(s) - tft_cli_get_end_line(s);
        int64_t blank_ns = MAX(blank_lines, 0) * w218x_display_get_line_ns(s);
        tft_cli_begin_frame(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + blank_ns);
    }
}

bool w218x_tft_cli_has_cli_clock(W218xState *s) {
    uint32_t control = s->mm[W218X_TFT_CLI_CNTL / 4];

    return (control & W218X_TFT_CLI_CNTL_STREAM_EN) && !(control & W218X_TFT_CLI_CNTL_CLOCK_MODE) &&
        qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= s->tft_cli.cli_clock_ns;
}

bool w218x_tft_cli_sample_bus(W218xState *s, uint8_t *data, bool *strobe) {
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - s->tft_cli.frame_start_ns;

    if (!s->tft_cli.is_active || elapsed_ns < 0)
        return false;

    uint32_t line = elapsed_ns / s->tft_cli.line_ns;
    uint32_t phases = w218x_display_get_line_pixels(s) * PIXEL_CHANNELS * PHASES_PER_CHANNEL;
    uint32_t phase = muldiv64(elapsed_ns % s->tft_cli.line_ns, phases, s->tft_cli.line_ns);
    uint32_t channel = phase / PHASES_PER_CHANNEL;
    uint32_t pixel = channel / PIXEL_CHANNELS;
    uint32_t first_pixel = tft_cli_get_first_pixel(s);
    bool is_active_line = line >= tft_cli_get_first_line(s) && line < tft_cli_get_end_line(s);
    bool is_active_pixel = pixel >= first_pixel && pixel < tft_cli_get_end_pixel(s);
    const uint8_t *surface = NULL;

    if (is_active_line && is_active_pixel && tft_cli_is_format_supported(s))
        surface = tft_cli_get_surface_line(s, line, pixel - first_pixel + 1);
    *strobe = !surface || phase % PHASES_PER_CHANNEL != 0;
    *data = 0;
    if (surface) {
        uint32_t x = pixel - first_pixel;
        uint32_t color;
        tft_cli_compose_pixels(s, line, x, 1, &surface[x * PIXEL_BYTES], &color);
        *data = tft_cli_encode_channel(s, color, channel % PIXEL_CHANNELS);
    }
    return true;
}

void w218x_tft_cli_init(W218xState *s) {
    timer_init_ns(&s->tft_cli.line_timer, QEMU_CLOCK_VIRTUAL, tft_cli_handle_line, s);
}
