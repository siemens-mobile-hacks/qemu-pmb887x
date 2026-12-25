/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define STEP_FRACTION_BITS 12
#define GRAPHIC_PIXEL_BYTES 2
#define LUMA_MIN 16
#define LUMA_MAX 235
#define CHROMA_MIN 16
#define CHROMA_MAX 240
#define ZERO_CHROMA 128

/* Codes of OV1_VIDEO_CNTL.FORMAT. */
enum OverlayFormat {
    OVERLAY_FORMAT_YUV422 = 0x20,
    OVERLAY_FORMAT_YUV420 = 0x21,
    OVERLAY_FORMAT_NV12 = 0x31,
};

static uint32_t overlay_get_format(const W218xOverlayConfig *config) {
    return (config->control & W218X_OV1_VIDEO_CNTL_FORMAT) >> W218X_OV1_VIDEO_CNTL_FORMAT_SHIFT;
}

static bool overlay_is_format_supported(enum OverlayFormat format) {
    return format == OVERLAY_FORMAT_YUV422 || format == OVERLAY_FORMAT_YUV420 || format == OVERLAY_FORMAT_NV12;
}

static bool overlay_is_supported(W218xState *s, const W218xOverlayConfig *config) {
    uint32_t rotate = s->mm[W218X_OV1_ROTATE / 4] & (W218X_OV1_ROTATE_ROTATION | W218X_OV1_ROTATE_FLIP);

    if (config->control & W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN)
        return false;
    return !rotate && overlay_is_format_supported(overlay_get_format(config));
}

static uint32_t overlay_get_buffer(W218xState *s) {
    const W218xOverlayConfig *config = &s->overlay.config;

    if (!(config->buffer_source & W218X_OV1_BUF_SOURCE_HARDWARE_SELECT))
        return config->buffer_select;
    if ((config->buffer_source & W218X_OV1_BUF_SOURCE_SOURCE) == W218X_OV1_BUF_SOURCE_SOURCE_VP_WR)
        return w218x_rtdma_get_last_filled_buffer(s, W218X_RTDMA_VP_WR);
    return w218x_rtdma_get_last_filled_buffer(s, W218X_RTDMA_VIP);
}

static W218xOverlayConfig overlay_read_config(W218xState *s) {
    uint32_t horizontal = s->mm[W218X_OV1_H_WINDOW / 4];
    uint32_t vertical = s->mm[W218X_OV1_V_WINDOW / 4];
    bool is_scaled = (s->mm[W218X_OV1_SCALE_CNTL / 4] & W218X_OV1_SCALE_CNTL_SCALE_EN) != 0;
    W218xOverlayConfig config = {
        .control = s->mm[W218X_OV1_VIDEO_CNTL / 4],
        .graphic_key = s->mm[W218X_OV1_GRAPHIC_KEY / 4],
        .first_pixel = horizontal & W218X_OV1_H_WINDOW_START,
        .end_pixel = (horizontal & W218X_OV1_H_WINDOW_END) >> W218X_OV1_H_WINDOW_END_SHIFT,
        .first_line = vertical & W218X_OV1_V_WINDOW_START,
        .end_line = (vertical & W218X_OV1_V_WINDOW_END) >> W218X_OV1_V_WINDOW_END_SHIFT,
        .pixel_step = is_scaled ? s->mm[W218X_OV1_H_STEP / 4] & W218X_OV1_H_STEP_STEP : 1 << STEP_FRACTION_BITS,
        .line_step = is_scaled ? s->mm[W218X_OV1_V_STEP / 4] & W218X_OV1_V_STEP_STEP : 1 << STEP_FRACTION_BITS,
        .source_width = s->mm[W218X_OV1_SRC_WIDTH / 4] & W218X_OV1_SRC_WIDTH_SIZE,
        .source_lines = s->mm[W218X_OV1_SRC_HEIGHT / 4] & W218X_OV1_SRC_HEIGHT_SIZE,
        .y_pitch = s->mm[W218X_OV1_Y_PITCH / 4] & W218X_OV1_Y_PITCH_PITCH,
        .u_pitch = s->mm[W218X_OV1_U_PITCH / 4] & W218X_OV1_U_PITCH_PITCH,
        .v_pitch = s->mm[W218X_OV1_V_PITCH / 4] & W218X_OV1_V_PITCH_PITCH,
        .buffer_source = s->mm[W218X_OV1_BUF_SOURCE / 4],
        .buffer_select = s->mm[W218X_OV1_BUF_SELECT / 4] & W218X_OV1_BUF_SELECT_BUF,
    };

    for (uint32_t i = 0; i < W218X_OVERLAY_BUFFERS * W218X_OVERLAY_PLANES; i++) {
        uint32_t pointer = s->mm[W218X_OV1_BUF0_Y_PNTR / 4 + i];
        config.pointers[i / W218X_OVERLAY_PLANES][i % W218X_OVERLAY_PLANES] = pointer & W218X_OV1_BUF0_Y_PNTR_PNTR;
    }

    config.is_enabled = (config.control & W218X_OV1_VIDEO_CNTL_ENABLE) && config.source_width && config.source_lines;
    if (config.is_enabled && !overlay_is_supported(s, &config)) {
        DEBUG_UNIMP(&s->dbg, "overlay control %08X, rotation %08X\n", config.control, s->mm[W218X_OV1_ROTATE / 4]);
        config.is_enabled = false;
    }
    return config;
}

/*
 * Measured on a W2182: a requested frame latches the registers. A frame shows the latched registers when a register
 * group is selected, otherwise the current ones.
 */
void w218x_overlay_handle_vblank(W218xState *s) {
    W218xOverlay *overlay = &s->overlay;
    uint32_t latch = s->mm[W218X_OV1_DB_BUF_CNTL / 4];
    bool is_double_buffered = (latch & W218X_OV1_DB_BUF_CNTL_EN_DB_BUF) != 0;
    bool is_requested = is_double_buffered && (latch & W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE);
    bool shows_latched = is_double_buffered && (latch & W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL);

    if (is_requested)
        overlay->latched = overlay_read_config(s);
    overlay->config = shows_latched ? overlay->latched : overlay_read_config(s);
    overlay->buffer = overlay_get_buffer(s);
}

static const uint8_t *overlay_get_plane_line(
    W218xState *s,
    enum W218xOverlayPlane plane,
    uint32_t line_offset,
    uint32_t size
) {
    return w218x_get_memory(s, s->overlay.config.pointers[s->overlay.buffer][plane] + line_offset, size);
}

/* Measured on a W2182 with YUV2RGB_OPTION 0: exact for every measured colour, reduced to 6 bits per channel. */
static uint32_t yuv_to_rgb666(uint8_t y, uint8_t u, uint8_t v) {
    int luma = (37 * (CLAMP(y, LUMA_MIN, LUMA_MAX) - LUMA_MIN) + 16) >> 5;
    int cb = CLAMP(u, CHROMA_MIN, CHROMA_MAX) - ZERO_CHROMA;
    int cr = CLAMP(v, CHROMA_MIN, CHROMA_MAX) - ZERO_CHROMA;
    uint32_t r = CLAMP(luma + 2 * cr, 0, 255) >> 2;
    uint32_t g = CLAMP(luma - ((25 * cb) >> 6) - ((52 * cr) >> 6), 0, 255) >> 2;
    uint32_t b = CLAMP(luma + 2 * cb, 0, 255) >> 2;

    return (r << 12) | (g << 6) | b;
}

static bool overlay_is_keyed(const W218xOverlayConfig *config, uint16_t graphic_pixel) {
    uint16_t value = config->graphic_key & W218X_OV1_GRAPHIC_KEY_VALUE;
    uint16_t mask = config->graphic_key >> W218X_OV1_GRAPHIC_KEY_MASK_SHIFT;

    return !(config->control & W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN) || !((graphic_pixel ^ value) & mask);
}

void w218x_overlay_draw(
    W218xState *s,
    uint32_t line,
    uint32_t first_pixel,
    uint32_t count,
    const uint8_t *graphic,
    uint32_t *pixels
) {
    const W218xOverlayConfig *config = &s->overlay.config;

    if (!config->is_enabled || s->overlay.buffer >= W218X_OVERLAY_BUFFERS)
        return;
    if (line < config->first_line || line >= config->end_line)
        return;

    uint32_t source_line =
        MIN(((line - config->first_line) * config->line_step) >> STEP_FRACTION_BITS, config->source_lines - 1);
    enum OverlayFormat format = overlay_get_format(config);
    uint32_t chroma_line = format == OVERLAY_FORMAT_YUV422 ? source_line : source_line / 2;
    uint32_t chroma_width = DIV_ROUND_UP(config->source_width, 2);
    uint32_t chroma_step = format == OVERLAY_FORMAT_NV12 ? 2 : 1;
    const uint8_t *y = overlay_get_plane_line(s, W218X_OVERLAY_Y, source_line * config->y_pitch, config->source_width);
    const uint8_t *u = overlay_get_plane_line(s, W218X_OVERLAY_U, chroma_line * config->u_pitch,
        chroma_width * chroma_step);
    if (!y || !u)
        return;

    const uint8_t *v = &u[1];
    if (format != OVERLAY_FORMAT_NV12)
        v = overlay_get_plane_line(s, W218X_OVERLAY_V, chroma_line * config->v_pitch, chroma_width);
    if (!v)
        return;

    uint32_t start = MAX(first_pixel, config->first_pixel);
    uint32_t end = MIN(first_pixel + count, config->end_pixel);
    for (uint32_t x = start; x < end; x++) {
        if (!overlay_is_keyed(config, lduw_le_p(&graphic[(x - first_pixel) * GRAPHIC_PIXEL_BYTES])))
            continue;
        uint32_t source_pixel =
            MIN(((x - config->first_pixel) * config->pixel_step) >> STEP_FRACTION_BITS, config->source_width - 1);
        uint32_t source_chroma = source_pixel / 2 * chroma_step;
        pixels[x - first_pixel] = yuv_to_rgb666(y[source_pixel], u[source_chroma], v[source_chroma]);
    }
}
