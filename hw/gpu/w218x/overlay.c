/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define STEP_BITS 12
#define STEP_ONE (1 << STEP_BITS)
#define WEIGHT_BITS 7
#define WEIGHT_ONE (1 << WEIGHT_BITS)
#define HALF_WORD_PIXELS 4
#define STREAM_PIXELS 4
#define STREAM_YUV_PIXELS 8
#define CHROMA_FILTER_PIXELS 8
#define LIMIT_MIN 16
#define LUMA_MAX 235
#define CHROMA_MAX 240
#define ZERO_CHROMA 128

typedef struct ScalePosition ScalePosition;

/* A place between two source pixels or lines. */
struct ScalePosition {
    uint32_t first;
    uint32_t second;
    uint32_t weight;
};

static uint32_t overlay_get_field(W218xState *s, uint32_t offset, uint32_t mask) {
    return w218x_layers_get_register(s, offset) & mask;
}

/*
 * Measured on a W2182: with HARDWARE_SELECT the overlay follows the last filled buffer of an RTDMA channel, but it
 * takes a new number only when the parity of the image count of that channel changes.
 */
void w218x_overlay_update_buffer(W218xState *s) {
    W218xOverlay *overlay = &s->layers.overlay;
    uint32_t source = w218x_layers_get_register(s, W218X_OV1_BUF_SOURCE);
    bool is_jpeg = (source & W218X_OV1_BUF_SOURCE_SOURCE) == W218X_OV1_BUF_SOURCE_SOURCE_VP_WR;
    enum W218xRtdmaChannel channel = is_jpeg ? W218X_RTDMA_VP_WR : W218X_RTDMA_VIP;
    bool is_odd = w218x_rtdma_get_frame_count(s, channel) % 2 != 0;

    if (!(source & W218X_OV1_BUF_SOURCE_HARDWARE_SELECT) || is_odd == overlay->is_image_count_odd)
        return;
    overlay->is_image_count_odd = is_odd;
    overlay->filled_buffer = w218x_rtdma_get_last_filled_buffer(s, channel);
}

static uint32_t overlay_get_buffer(W218xState *s) {
    bool is_hardware = overlay_get_field(s, W218X_OV1_BUF_SOURCE, W218X_OV1_BUF_SOURCE_HARDWARE_SELECT) != 0;
    uint32_t selected = s->mm[W218X_OV1_BUF_SELECT / 4] & W218X_OV1_BUF_SELECT_BUF;
    uint32_t buffer = is_hardware ? s->layers.overlay.filled_buffer : selected;

    return buffer < W218X_OVERLAY_BUFFERS ? buffer : 0;
}

static W218xSurface overlay_read_surface(W218xState *s, uint32_t control) {
    uint32_t buffer_registers = overlay_get_buffer(s) * (W218X_OV1_BUF1_Y_PNTR - W218X_OV1_BUF0_Y_PNTR);
    W218xSurface surface = {
        .format = (control & W218X_OV1_VIDEO_CNTL_FORMAT) >> W218X_OV1_VIDEO_CNTL_FORMAT_SHIFT,
        .swaps_red_blue = (control & W218X_OV1_VIDEO_CNTL_SWAP_RED_BLUE) != 0,
        .swaps_bytes = (control & W218X_OV1_VIDEO_CNTL_SWAP_BYTES) != 0,
        .rotate = overlay_get_field(s, W218X_OV1_ROTATE, W218X_OV1_ROTATE_ROTATION | W218X_OV1_ROTATE_FLIP),
        .line_bytes = ((control & W218X_OV1_VIDEO_CNTL_LINE_WORDS) >> W218X_OV1_VIDEO_CNTL_LINE_WORDS_SHIFT) * 4,
        .queue = s->layers.overlay.queue,
    };

    for (uint32_t i = 0; i < W218X_SURFACE_PLANES; i++) {
        uint32_t pointer = W218X_OV1_BUF0_Y_PNTR + buffer_registers + i * 4;
        surface.pointers[i] = overlay_get_field(s, pointer, W218X_OV1_BUF0_Y_PNTR_PNTR);
        surface.pitches[i] = overlay_get_field(s, W218X_OV1_Y_PITCH + i * 4, W218X_OV1_Y_PITCH_PITCH);
    }
    return surface;
}

/* Measured on a W2182 with every bit alone. */
static void overlay_apply_debug(W218xOverlayFrame *frame, uint32_t debug) {
    W218xWindow *window = &frame->window;

    if (debug & W218X_DISP_DEBUG_LAYERS_LATE) {
        window->top++;
        window->bottom++;
        frame->surface.skipped_bytes = W218X_LAYER_QUEUE_BYTES;
    }
    if (debug & W218X_DISP_DEBUG_OVERLAY_EARLY_LINE)
        window->top--;
    if (debug & W218X_DISP_DEBUG_OVERLAY_ALL_LINES) {
        window->top = 0;
        window->bottom = INT_MAX;
        frame->first_source_line = window->left ? 2 : 1;
    }
}

/* Measured on a W2182: every line of a scaled overlay takes this many pixels from its source. */
static uint32_t overlay_get_stream_pixels(const W218xOverlayFrame *frame) {
    uint32_t group = w218x_surface_is_yuv(&frame->surface) ? STREAM_YUV_PIXELS : STREAM_PIXELS;
    int pixels = MAX(frame->window.right - frame->window.left, 1);

    return ROUND_UP(((pixels - 1) * frame->pixel_step >> STEP_BITS) + 2, group);
}

static void overlay_read_frame(W218xState *s) {
    W218xOverlayFrame *frame = &s->layers.overlay.frame;
    uint32_t control = w218x_layers_get_register(s, W218X_OV1_VIDEO_CNTL);

    *frame = (W218xOverlayFrame) {
        .is_enabled = (control & W218X_OV1_VIDEO_CNTL_ENABLE) != 0,
        .control = control,
        .surface = overlay_read_surface(s, control),
        .window = w218x_layers_get_window(s, W218X_OV1_H_WINDOW, W218X_OV1_V_WINDOW),
        .scale_control = w218x_layers_get_register(s, W218X_OV1_SCALE_CNTL),
        .pixel_step = overlay_get_field(s, W218X_OV1_H_STEP, W218X_OV1_H_STEP_STEP),
        .line_step = overlay_get_field(s, W218X_OV1_V_STEP, W218X_OV1_V_STEP_STEP),
        .source_pixels = overlay_get_field(s, W218X_OV1_SRC_WIDTH, W218X_OV1_SRC_WIDTH_SIZE),
        .source_lines = overlay_get_field(s, W218X_OV1_SRC_HEIGHT, W218X_OV1_SRC_HEIGHT_SIZE),
        .graphic_key = w218x_layers_get_register(s, W218X_OV1_GRAPHIC_KEY),
        .video_key = w218x_layers_get_register(s, W218X_OV1_VIDEO_KEY),
        .blend = w218x_layers_get_register(s, W218X_OV1_BLEND_CNTL),
        .yuv_control = s->mm[W218X_DISP_YUV_CNTL / 4],
    };

    const W218xWindow *window = &frame->window;
    enum W218xRotation rotation = frame->surface.rotate & W218X_OV1_ROTATE_ROTATION;
    frame->is_scaled = (frame->scale_control & W218X_OV1_SCALE_CNTL_SCALE_EN) != 0;
    if (frame->is_scaled) {
        /* Measured on a W2182: the lines of a layer that is turned by 90 or 270 degrees step through OV1_SRC_WIDTH. */
        if (rotation == W218X_ROTATION_90 || rotation == W218X_ROTATION_270) {
            uint32_t source_width = frame->source_pixels;
            frame->source_pixels = frame->source_lines;
            frame->source_lines = source_width;
        }
        frame->is_enabled = frame->is_enabled && frame->source_pixels && frame->source_lines;
        frame->surface.lines = frame->source_lines;
        frame->surface.step_bytes = frame->surface.line_bytes;
        frame->stream_pixels = overlay_get_stream_pixels(frame);
    } else {
        frame->surface.lines = MAX(window->bottom - window->top, 0);
        frame->surface.step_bytes = w218x_surface_get_line_bytes(&frame->surface, MAX(window->right - window->left, 0));
    }
    overlay_apply_debug(frame, s->mm[W218X_DISP_DEBUG / 4]);
}

void w218x_overlay_begin_frame(W218xState *s) {
    w218x_overlay_update_buffer(s);
    overlay_read_frame(s);
}

/* Measured on a W2182: the addresses and the buffer stay the same until the next frame. */
void w218x_overlay_update_frame(W218xState *s) {
    W218xSurface *surface = &s->layers.overlay.frame.surface;
    uint32_t pointers[W218X_SURFACE_PLANES];

    memcpy(pointers, surface->pointers, sizeof(pointers));
    overlay_read_frame(s);
    memcpy(surface->pointers, pointers, sizeof(pointers));
}

static uint8_t mix_channel(uint8_t first, uint8_t second, uint32_t weight) {
    return (first * (WEIGHT_ONE - weight) + second * weight) / WEIGHT_ONE;
}

/* Measured on a W2182: the scaler gives channels with all their bits. */
static W218xColor mix_colors(W218xColor first, W218xColor second, uint32_t weight) {
    return (W218xColor) {
        .red = mix_channel(first.red, second.red, weight),
        .green = mix_channel(first.green, second.green, weight),
        .blue = mix_channel(first.blue, second.blue, weight),
    };
}

static ScalePosition scale_get_position(uint32_t offset, uint32_t size, bool is_interpolated) {
    uint32_t index = offset >> STEP_BITS;

    return (ScalePosition) {
        .first = MIN(index, size - 1),
        .second = MIN(index + 1, size - 1),
        .weight = is_interpolated ? extract32(offset, STEP_BITS - WEIGHT_BITS, WEIGHT_BITS) : 0,
    };
}

/* Measured on a W2182: a reduction takes the nearest line and repeats the last one that is inside of the source. */
static ScalePosition overlay_get_line_position(const W218xOverlayFrame *frame, uint32_t line) {
    uint32_t step = frame->line_step;

    if (step >= STEP_ONE) {
        uint32_t last_line = (frame->source_lines * STEP_ONE - STEP_ONE / 2 - 1) / step;
        return scale_get_position(MIN(line, last_line) * step + STEP_ONE / 2, frame->source_lines, false);
    }
    if (frame->scale_control & W218X_OV1_SCALE_CNTL_FILTER_VERT)
        return scale_get_position(line ? line * step + STEP_ONE : 0, frame->source_lines, false);
    return scale_get_position(line * step, frame->source_lines, true);
}

static void overlay_read_memory_line(
    W218xState *s,
    const W218xSurface *surface,
    uint32_t line,
    uint32_t first_pixel,
    W218xColor *colors,
    uint32_t count
) {
    bool has_half_words = w218x_surface_is_scaled_from_half_words(surface) && !surface->rotate;

    if (!first_pixel && !has_half_words) {
        w218x_surface_read_line(s, surface, line, count, colors, NULL);
        return;
    }

    uint32_t memory_pixels = (first_pixel + count) * (has_half_words ? 2 : 1);
    g_autofree W218xColor *memory_colors = g_new(W218xColor, memory_pixels);

    w218x_surface_read_line(s, surface, line, memory_pixels, memory_colors, NULL);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t column = first_pixel + i;
        colors[i] = memory_colors[has_half_words ? column + QEMU_ALIGN_DOWN(column, HALF_WORD_PIXELS) : column];
    }
}

/*
 * Measured on a W2182: every line of the overlay adds LINE_WORDS words of its source line to a stream, and the scaler
 * takes a number of pixels of its own from it.
 */
static void overlay_read_source_line(
    W218xState *s,
    const W218xOverlayFrame *frame,
    uint32_t line,
    bool is_second,
    W218xColor *colors,
    uint32_t count
) {
    const W218xSurface *surface = &frame->surface;
    uint32_t added_pixels = w218x_surface_get_line_pixels(surface);

    if (w218x_surface_is_scaled_from_half_words(surface))
        added_pixels /= 2;
    if (surface->rotate || !added_pixels) {
        ScalePosition lines = overlay_get_line_position(frame, line);
        overlay_read_memory_line(s, surface, is_second ? lines.second : lines.first, 0, colors, count);
        return;
    }

    uint32_t position = line * frame->stream_pixels;
    while (count) {
        ScalePosition lines = overlay_get_line_position(frame, position / added_pixels);
        uint32_t column = position % added_pixels;
        uint32_t run = MIN(count, added_pixels - column);

        overlay_read_memory_line(s, surface, is_second ? lines.second : lines.first, column, colors, run);
        position += run;
        colors += run;
        count -= run;
    }
}

static void overlay_read_scaled_line(
    W218xState *s,
    const W218xOverlayFrame *frame,
    uint32_t line,
    W218xColor *colors,
    uint32_t count
) {
    bool is_interpolated = !(frame->scale_control & W218X_OV1_SCALE_CNTL_FILTER_HORZ);
    uint32_t line_weight = overlay_get_line_position(frame, line).weight;
    g_autofree W218xColor *first = g_new(W218xColor, frame->source_pixels);
    g_autofree W218xColor *second = line_weight ? g_new(W218xColor, frame->source_pixels) : NULL;

    overlay_read_source_line(s, frame, line, false, first, frame->source_pixels);
    if (second)
        overlay_read_source_line(s, frame, line, true, second, frame->source_pixels);

    for (uint32_t x = 0; x < count; x++) {
        ScalePosition pixels = scale_get_position(x * frame->pixel_step, frame->source_pixels, is_interpolated);

        colors[x] = mix_colors(first[pixels.first], first[pixels.second], pixels.weight);
        if (second) {
            W218xColor below = mix_colors(second[pixels.first], second[pixels.second], pixels.weight);
            colors[x] = mix_colors(colors[x], below, line_weight);
        }
    }
}

/*
 * Measured on a W2182: a pixel takes a quarter of its chroma from the nearest neighbour pair, except the last pixel of
 * every 8. The scaler ignores the filter.
 */
static void overlay_filter_chroma(W218xColor *colors, uint32_t count) {
    W218xColor previous = colors[0];

    for (uint32_t x = 1; x < count; x++) {
        W218xColor color = colors[x];
        bool is_right = x % 2 != 0;

        if (x % CHROMA_FILTER_PIXELS != CHROMA_FILTER_PIXELS - 1 && !(is_right && x + 1 == count)) {
            W218xColor neighbour = is_right ? colors[x + 1] : previous;
            colors[x].green = (color.green * 3 + neighbour.green) / 4;
            colors[x].blue = (color.blue * 3 + neighbour.blue) / 4;
        }
        previous = color;
    }
}

/* Measured on a W2182: exact for every measured colour. Without YUV2RGB_EN the channels show Y, U and V. */
static W218xColor convert_yuv(W218xColor yuv, uint32_t control) {
    bool has_upper_limit = !(control & W218X_DISP_YUV_CNTL_DIS_LIMIT);
    int luma_max = has_upper_limit ? LUMA_MAX : UINT8_MAX;
    int chroma_max = has_upper_limit ? CHROMA_MAX : UINT8_MAX;
    int luma = (37 * (CLAMP(yuv.red, LIMIT_MIN, luma_max) - LIMIT_MIN) + 16) >> 5;
    int u = CLAMP(yuv.green, LIMIT_MIN, chroma_max) - ZERO_CHROMA;
    int v = CLAMP(yuv.blue, LIMIT_MIN, chroma_max) - ZERO_CHROMA;
    int red = (control & W218X_DISP_YUV_CNTL_YUV2RGB_OPTION) ? (25 * v) >> 4 : 2 * v;

    return (W218xColor) {
        .red = CLAMP(luma + red, 0, UINT8_MAX),
        .green = CLAMP(luma - ((25 * u) >> 6) - ((52 * v) >> 6), 0, UINT8_MAX),
        .blue = CLAMP(luma + 2 * u, 0, UINT8_MAX),
    };
}

static void overlay_read_line(
    W218xState *s,
    const W218xOverlayFrame *frame,
    uint32_t line,
    W218xColor *colors,
    uint32_t count
) {
    bool is_yuv = w218x_surface_is_yuv(&frame->surface);

    if (frame->is_scaled) {
        overlay_read_scaled_line(s, frame, line, colors, count);
    } else {
        w218x_surface_read_line(s, &frame->surface, line, count, colors, NULL);
        if (is_yuv && (frame->control & W218X_OV1_VIDEO_CNTL_CHROMA_FILTER))
            overlay_filter_chroma(colors, count);
    }
    if (is_yuv && (frame->yuv_control & W218X_DISP_YUV_CNTL_YUV2RGB_EN)) {
        for (uint32_t x = 0; x < count; x++)
            colors[x] = convert_yuv(colors[x], frame->yuv_control);
    }
    if (s->layers.gamma_control & W218X_GAMMA_CNTL_OV1_EN)
        w218x_gamma_correct(s, colors, count);
}

static bool key_is_matched(uint32_t key, uint16_t graphic_pixel) {
    uint16_t value = key & W218X_OV1_GRAPHIC_KEY_VALUE;
    uint16_t mask = key >> W218X_OV1_GRAPHIC_KEY_MASK_SHIFT;

    return !((graphic_pixel ^ value) & mask);
}

static uint8_t blend_channel(uint32_t blend, uint8_t graphic, uint8_t overlay) {
    uint32_t graphic_quarters = (blend & W218X_OV1_BLEND_CNTL_GRAPHIC_QUARTER) ? 1 : 2;
    uint32_t overlay_quarters = (blend & W218X_OV1_BLEND_CNTL_OV1_QUARTER) ? 1 : 2;

    switch (blend & W218X_OV1_BLEND_CNTL_MODE) {
        case W218X_OV1_BLEND_CNTL_MODE_AND:
            return graphic & overlay;
        case W218X_OV1_BLEND_CNTL_MODE_OR:
            return graphic | overlay;
        case W218X_OV1_BLEND_CNTL_MODE_INVERT:
            return ~overlay;
        default:
            if (blend & W218X_OV1_BLEND_CNTL_OPAQUE)
                return overlay;
            return (graphic * graphic_quarters + overlay * overlay_quarters) / 4;
    }
}

static W218xColor blend_colors(uint32_t blend, W218xColor graphic, W218xColor overlay) {
    return (W218xColor) {
        .red = blend_channel(blend, graphic.red | graphic.low_bits, overlay.red | overlay.low_bits),
        .green = blend_channel(blend, graphic.green | graphic.low_bits, overlay.green | overlay.low_bits),
        .blue = blend_channel(blend, graphic.blue | graphic.low_bits, overlay.blue | overlay.low_bits),
    };
}

/*
 * Measured on a W2182: both keys compare the graphics; the video key selects the pixels that blend. Without the
 * graphics the graphic key has no effect.
 */
static W218xColor overlay_combine(
    W218xState *s,
    W218xColor graphic,
    W218xColor overlay,
    uint16_t graphic_pixel
) {
    const W218xOverlayFrame *frame = &s->layers.overlay.frame;
    bool has_graphic_key = s->layers.graphic.is_enabled && (frame->control & W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN) != 0;
    bool has_video_key = (frame->control & W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN) != 0;

    if (has_graphic_key && !key_is_matched(frame->graphic_key, graphic_pixel))
        return graphic;
    if (!(frame->blend & W218X_OV1_BLEND_CNTL_BLEND_EN))
        return overlay;
    if (has_video_key && !key_is_matched(frame->video_key, graphic_pixel))
        return overlay;
    return blend_colors(frame->blend, graphic, overlay);
}

/* The window counts from the start of the graphics. */
void w218x_overlay_draw(W218xState *s, int line, W218xColor *colors, const uint16_t *keys, int count) {
    const W218xOverlayFrame *frame = &s->layers.overlay.frame;
    const W218xWindow *window = &frame->window;
    int window_line = line - s->layers.graphic.window.top;
    int left = s->layers.graphic.window.left + window->left;
    int pixels = MIN(window->right - window->left, count - left);

    if (!frame->is_enabled || window_line < window->top || window_line >= window->bottom || pixels <= 0)
        return;

    g_autofree W218xColor *overlay = g_new(W218xColor, pixels);
    overlay_read_line(s, frame, frame->first_source_line + window_line - window->top, overlay, pixels);
    for (int i = 0; i < pixels; i++)
        colors[left + i] = overlay_combine(s, colors[left + i], overlay[i], keys[left + i]);
}

void w218x_overlay_end_frame(W218xState *s) {
    W218xOverlay *overlay = &s->layers.overlay;
    const W218xSurface *surface = &overlay->frame.surface;

    if (overlay->frame.is_enabled && w218x_surface_has_format(surface) && !surface->rotate)
        w218x_surface_fill_queue(s, surface, overlay->queue);
}
