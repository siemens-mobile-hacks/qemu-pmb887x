/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define STEP_FRACTION_BITS 12
#define BUFFER_COUNT 3
#define BUFFER_POINTERS_BYTES (W218X_OV1_BUF1_Y_PNTR - W218X_OV1_BUF0_Y_PNTR)
#define GRAPHIC_PIXEL_BYTES 2
#define ZERO_CHROMA 128

/* Codes of OV1_VIDEO_CNTL.FORMAT. */
enum OverlayFormat {
    OVERLAY_FORMAT_YUV422 = 0x20,
    OVERLAY_FORMAT_YUV420 = 0x21,
};

static uint32_t overlay_get_format(W218xState *s) {
    return (s->overlay.control & W218X_OV1_VIDEO_CNTL_FORMAT) >> W218X_OV1_VIDEO_CNTL_FORMAT_SHIFT;
}

static bool overlay_is_supported(W218xState *s) {
    uint32_t rotate = s->mm[W218X_OV1_ROTATE / 4] & (W218X_OV1_ROTATE_ROTATION | W218X_OV1_ROTATE_FLIP);
    uint32_t format = overlay_get_format(s);

    if (s->overlay.control & W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN)
        return false;
    return !rotate && (format == OVERLAY_FORMAT_YUV422 || format == OVERLAY_FORMAT_YUV420);
}

static uint32_t overlay_get_buffer(W218xState *s) {
    uint32_t selection = s->mm[W218X_OV1_BUF_SOURCE / 4];

    if (!(selection & W218X_OV1_BUF_SOURCE_HARDWARE_SELECT))
        return s->mm[W218X_OV1_BUF_SELECT / 4] & W218X_OV1_BUF_SELECT_BUF;
    if ((selection & W218X_OV1_BUF_SOURCE_SOURCE) == W218X_OV1_BUF_SOURCE_SOURCE_VP_WR)
        return w218x_rtdma_get_last_filled_buffer(s, W218X_RTDMA_VP_WR);
    return w218x_rtdma_get_last_filled_buffer(s, W218X_RTDMA_VIP);
}

static void overlay_latch_geometry(W218xState *s) {
    W218xOverlay *overlay = &s->overlay;
    uint32_t horizontal = s->mm[W218X_OV1_H_WINDOW / 4];
    uint32_t vertical = s->mm[W218X_OV1_V_WINDOW / 4];
    bool is_scaled = (s->mm[W218X_OV1_SCALE_CNTL / 4] & W218X_OV1_SCALE_CNTL_SCALE_EN) != 0;

    overlay->control = s->mm[W218X_OV1_VIDEO_CNTL / 4];
    overlay->first_pixel = horizontal & W218X_OV1_H_WINDOW_START;
    overlay->end_pixel = (horizontal & W218X_OV1_H_WINDOW_END) >> W218X_OV1_H_WINDOW_END_SHIFT;
    overlay->first_line = vertical & W218X_OV1_V_WINDOW_START;
    overlay->end_line = (vertical & W218X_OV1_V_WINDOW_END) >> W218X_OV1_V_WINDOW_END_SHIFT;
    overlay->pixel_step = is_scaled ? s->mm[W218X_OV1_H_STEP / 4] & W218X_OV1_H_STEP_STEP : 1 << STEP_FRACTION_BITS;
    overlay->line_step = is_scaled ? s->mm[W218X_OV1_V_STEP / 4] & W218X_OV1_V_STEP_STEP : 1 << STEP_FRACTION_BITS;
    overlay->source_width = s->mm[W218X_OV1_SRC_WIDTH / 4] & W218X_OV1_SRC_WIDTH_SIZE;
    overlay->source_lines = s->mm[W218X_OV1_SRC_HEIGHT / 4] & W218X_OV1_SRC_HEIGHT_SIZE;
    overlay->y_pitch = s->mm[W218X_OV1_Y_PITCH / 4] & W218X_OV1_Y_PITCH_PITCH;
    overlay->u_pitch = s->mm[W218X_OV1_U_PITCH / 4] & W218X_OV1_U_PITCH_PITCH;
    overlay->v_pitch = s->mm[W218X_OV1_V_PITCH / 4] & W218X_OV1_V_PITCH_PITCH;
    overlay->is_enabled = (overlay->control & W218X_OV1_VIDEO_CNTL_ENABLE) && overlay->source_width &&
        overlay->source_lines;
    if (overlay->is_enabled && !overlay_is_supported(s)) {
        DEBUG_UNIMP(&s->dbg, "overlay control %08X, rotation %08X\n", overlay->control, s->mm[W218X_OV1_ROTATE / 4]);
        overlay->is_enabled = false;
    }
}

/* Runs at the start of a frame, before the double buffering request is cleared. */
void w218x_overlay_latch(W218xState *s) {
    uint32_t latch = s->mm[W218X_OV1_DB_BUF_CNTL / 4];
    bool is_double_buffered = (latch & W218X_OV1_DB_BUF_CNTL_EN_DB_BUF) != 0;

    if (!is_double_buffered || (latch & W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE))
        overlay_latch_geometry(s);
    s->overlay.buffer = overlay_get_buffer(s);
}

static const uint8_t *overlay_get_plane_line(W218xState *s, uint32_t pointer, uint32_t line_offset, uint32_t size) {
    uint32_t address = s->mm[(pointer + s->overlay.buffer * BUFFER_POINTERS_BYTES) / 4];

    return w218x_get_memory(s, (address & W218X_OV1_BUF0_Y_PNTR_PNTR) + line_offset, size);
}

/* ITU-R BT.601 full range, reduced to 6 bits per channel. */
static uint32_t yuv_to_rgb666(uint8_t y, uint8_t u, uint8_t v) {
    int cb = u - ZERO_CHROMA;
    int cr = v - ZERO_CHROMA;
    uint32_t r = CLAMP(y + ((359 * cr) >> 8), 0, 255) >> 2;
    uint32_t g = CLAMP(y - ((88 * cb + 183 * cr) >> 8), 0, 255) >> 2;
    uint32_t b = CLAMP(y + ((454 * cb) >> 8), 0, 255) >> 2;

    return (r << 12) | (g << 6) | b;
}

static bool overlay_is_keyed(W218xState *s, uint16_t graphic_pixel) {
    uint32_t key = s->mm[W218X_OV1_GRAPHIC_KEY / 4];
    uint16_t value = key & W218X_OV1_GRAPHIC_KEY_VALUE;
    uint16_t mask = key >> W218X_OV1_GRAPHIC_KEY_MASK_SHIFT;

    return !(s->overlay.control & W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN) || !((graphic_pixel ^ value) & mask);
}

void w218x_overlay_draw(
    W218xState *s,
    uint32_t line,
    uint32_t first_pixel,
    uint32_t count,
    const uint8_t *graphic,
    uint32_t *pixels
) {
    W218xOverlay *overlay = &s->overlay;

    if (!overlay->is_enabled || overlay->buffer >= BUFFER_COUNT)
        return;
    if (line < overlay->first_line || line >= overlay->end_line)
        return;

    uint32_t source_line =
        MIN(((line - overlay->first_line) * overlay->line_step) >> STEP_FRACTION_BITS, overlay->source_lines - 1);
    uint32_t chroma_line = overlay_get_format(s) == OVERLAY_FORMAT_YUV420 ? source_line / 2 : source_line;
    uint32_t chroma_width = DIV_ROUND_UP(overlay->source_width, 2);
    const uint8_t *y =
        overlay_get_plane_line(s, W218X_OV1_BUF0_Y_PNTR, source_line * overlay->y_pitch, overlay->source_width);
    const uint8_t *u = overlay_get_plane_line(s, W218X_OV1_BUF0_U_PNTR, chroma_line * overlay->u_pitch, chroma_width);
    const uint8_t *v = overlay_get_plane_line(s, W218X_OV1_BUF0_V_PNTR, chroma_line * overlay->v_pitch, chroma_width);
    if (!y || !u || !v)
        return;

    uint32_t start = MAX(first_pixel, overlay->first_pixel);
    uint32_t end = MIN(first_pixel + count, overlay->end_pixel);
    for (uint32_t x = start; x < end; x++) {
        if (!overlay_is_keyed(s, lduw_le_p(&graphic[(x - first_pixel) * GRAPHIC_PIXEL_BYTES])))
            continue;
        uint32_t source_pixel =
            MIN(((x - overlay->first_pixel) * overlay->pixel_step) >> STEP_FRACTION_BITS, overlay->source_width - 1);
        pixels[x - first_pixel] = yuv_to_rgb666(y[source_pixel], u[source_pixel / 2], v[source_pixel / 2]);
    }
}
