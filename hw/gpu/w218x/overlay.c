/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define STEP_BITS 12
#define STEP_ONE (1 << STEP_BITS)
#define WEIGHT_BITS 7
#define WEIGHT_ONE (1 << WEIGHT_BITS)
#define PANEL_CHANNEL_BITS 6
#define PANEL_CHANNEL_MAX 63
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

void w218x_overlay_begin_frame(W218xState *s) {
    W218xOverlayFrame *frame = &s->layers.overlay.frame;
    uint32_t control = w218x_layers_get_register(s, W218X_OV1_VIDEO_CNTL);

    w218x_overlay_update_buffer(s);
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
    } else {
        frame->surface.lines = MAX(window->bottom - window->top, 0);
        frame->surface.step_bytes = w218x_surface_get_line_bytes(&frame->surface, MAX(window->right - window->left, 0));
    }
    overlay_apply_debug(frame, s->mm[W218X_DISP_DEBUG / 4]);
}

static uint8_t mix_channel(uint8_t first, uint8_t second, uint32_t weight) {
    return (first * (WEIGHT_ONE - weight) + second * weight) / WEIGHT_ONE;
}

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

static void overlay_read_scaled_line(
    W218xState *s,
    const W218xOverlayFrame *frame,
    uint32_t line,
    W218xColor *colors,
    uint32_t count
) {
    bool is_interpolated = !(frame->scale_control & W218X_OV1_SCALE_CNTL_FILTER_HORZ);
    ScalePosition lines = overlay_get_line_position(frame, line);
    g_autofree W218xColor *first = g_new(W218xColor, frame->source_pixels);
    g_autofree W218xColor *second = lines.weight ? g_new(W218xColor, frame->source_pixels) : NULL;

    w218x_surface_read_line(s, &frame->surface, lines.first, frame->source_pixels, first, NULL);
    if (second)
        w218x_surface_read_line(s, &frame->surface, lines.second, frame->source_pixels, second, NULL);

    for (uint32_t x = 0; x < count; x++) {
        ScalePosition pixels = scale_get_position(x * frame->pixel_step, frame->source_pixels, is_interpolated);

        colors[x] = mix_colors(first[pixels.first], first[pixels.second], pixels.weight);
        if (second) {
            W218xColor below = mix_colors(second[pixels.first], second[pixels.second], pixels.weight);
            colors[x] = mix_colors(colors[x], below, lines.weight);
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
        w218x_gamma_correct(s, colors, count, w218x_surface_is_rgb(&frame->surface));
}

static bool key_is_matched(uint32_t key, uint16_t graphic_pixel) {
    uint16_t value = key & W218X_OV1_GRAPHIC_KEY_VALUE;
    uint16_t mask = key >> W218X_OV1_GRAPHIC_KEY_MASK_SHIFT;

    return !((graphic_pixel ^ value) & mask);
}

/* Measured on a W2182: the layers blend with the bits that the panel gets. */
static uint8_t blend_channel(uint32_t blend, uint8_t graphic, uint8_t overlay) {
    uint32_t below = graphic >> (8 - PANEL_CHANNEL_BITS);
    uint32_t above = overlay >> (8 - PANEL_CHANNEL_BITS);
    uint32_t result = above;

    switch (blend & W218X_OV1_BLEND_CNTL_MODE) {
        case W218X_OV1_BLEND_CNTL_MODE_AND:
            result = below & above;
            break;
        case W218X_OV1_BLEND_CNTL_MODE_OR:
            result = below | above;
            break;
        case W218X_OV1_BLEND_CNTL_MODE_INVERT:
            result = above ^ PANEL_CHANNEL_MAX;
            break;
        case W218X_OV1_BLEND_CNTL_MODE_ALPHA:
            if (!(blend & W218X_OV1_BLEND_CNTL_OPAQUE)) {
                uint32_t below_quarters = (blend & W218X_OV1_BLEND_CNTL_GRAPHIC_QUARTER) ? 1 : 2;
                uint32_t above_quarters = (blend & W218X_OV1_BLEND_CNTL_OV1_QUARTER) ? 1 : 2;
                uint32_t rounding = below_quarters + above_quarters > 2 ? 2 : 1;
                result = (below * below_quarters + above * above_quarters + rounding) / 4;
            }
            break;
    }
    return result << (8 - PANEL_CHANNEL_BITS);
}

/* Measured on a W2182: both keys compare the graphics; the video key selects the pixels that blend. */
static W218xColor overlay_combine(
    const W218xOverlayFrame *frame,
    W218xColor graphic,
    W218xColor overlay,
    uint16_t graphic_pixel
) {
    bool has_graphic_key = (frame->control & W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN) != 0;
    bool has_video_key = (frame->control & W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN) != 0;

    if (has_graphic_key && !key_is_matched(frame->graphic_key, graphic_pixel))
        return graphic;
    if (!(frame->blend & W218X_OV1_BLEND_CNTL_BLEND_EN))
        return overlay;
    if (has_video_key && !key_is_matched(frame->video_key, graphic_pixel))
        return overlay;
    return (W218xColor) {
        .red = blend_channel(frame->blend, graphic.red, overlay.red),
        .green = blend_channel(frame->blend, graphic.green, overlay.green),
        .blue = blend_channel(frame->blend, graphic.blue, overlay.blue),
    };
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
        colors[left + i] = overlay_combine(frame, colors[left + i], overlay[i], keys[left + i]);
}

void w218x_overlay_end_frame(W218xState *s) {
    W218xOverlay *overlay = &s->layers.overlay;
    const W218xSurface *surface = &overlay->frame.surface;

    if (overlay->frame.is_enabled && w218x_surface_has_format(surface) && !surface->rotate)
        w218x_surface_fill_queue(s, surface, overlay->queue);
}
