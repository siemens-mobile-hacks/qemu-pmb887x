/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define FIRST_REGISTER W218X_GRAPHIC_CNTL
#define WHITE ((W218xColor) { 0xFF, 0xFF, 0xFF })
/* Measured on a W2182: the codes 0 and 7 of GRAPHIC_CNTL.FORMAT show white. */
#define FORMAT_WHITE 7
/* Measured on a W2182: the bytes of the graphics that the bits of DISP_DEBUG lose. */
#define LAYERS_LATE_BYTES 248
#define GRAPHIC_SKIP_BYTES 204
#define GRAPHIC_SKIP_WORD_BYTES 4
#define GRAPHIC_SKIP_LATE_BYTES 8388

QEMU_BUILD_BUG_ON((W218X_OV1_VIDEO_KEY - FIRST_REGISTER) / 4 + 1 != W218X_LAYER_REGISTERS);

typedef struct LatchGroup LatchGroup;

/* The registers from first to last that wait for a request of the latch register @latch while the bit @group is set. */
struct LatchGroup {
    uint16_t latch;
    uint16_t group;
    uint16_t first;
    uint16_t last;
};

#define GRAPHIC_GROUP(name, first, last) \
    { W218X_GRAPHIC_DB_BUF_CNTL, W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_##name, W218X_##first, W218X_##last }
#define OVERLAY_GROUP(name, first, last) \
    { W218X_OV1_DB_BUF_CNTL, W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_##name, W218X_##first, W218X_##last }

/* Measured on a W2182: the other registers of the layers have no copy. */
static const LatchGroup LATCH_GROUPS[] = {
    GRAPHIC_GROUP(CNTL, GRAPHIC_CNTL, GRAPHIC_CNTL),
    GRAPHIC_GROUP(ROTATE, GRAPHIC_ROTATE, GRAPHIC_ROTATE),
    GRAPHIC_GROUP(OFFSET, GRAPHIC_OFFSET, GRAPHIC_BUF2_OFFSET),
    GRAPHIC_GROUP(PITCH, GRAPHIC_PITCH, GRAPHIC_PITCH),
    GRAPHIC_GROUP(WINDOW, GRAPHIC_H_DISP, GRAPHIC_V_DISP),
    GRAPHIC_GROUP(CURSOR1, CURSOR1_CNTL, CURSOR1_CNTL),
    GRAPHIC_GROUP(CURSOR1, CURSOR1_H_POS, CURSOR1_V_POS),
    GRAPHIC_GROUP(CURSOR1, CURSOR1_XY_OFFSET, CURSOR1_XY_OFFSET),
    GRAPHIC_GROUP(CURSOR2, CURSOR2_CNTL, CURSOR2_CNTL),
    GRAPHIC_GROUP(CURSOR2, CURSOR2_H_POS, CURSOR2_V_POS),
    GRAPHIC_GROUP(CURSOR2, CURSOR2_XY_OFFSET, CURSOR2_XY_OFFSET),
    OVERLAY_GROUP(CNTL, OV1_VIDEO_CNTL, OV1_VIDEO_CNTL),
    OVERLAY_GROUP(WINDOW, OV1_H_WINDOW, OV1_V_WINDOW),
    OVERLAY_GROUP(PITCH, OV1_Y_PITCH, OV1_V_PITCH),
    OVERLAY_GROUP(PNTR, OV1_BUF0_Y_PNTR, OV1_BUF2_V_PNTR),
    OVERLAY_GROUP(SOURCE, OV1_BUF_SOURCE, OV1_BUF_SOURCE),
    OVERLAY_GROUP(ROTATE, OV1_ROTATE, OV1_ROTATE),
    OVERLAY_GROUP(SCALE, OV1_SCALE_CNTL, OV1_SRC_HEIGHT),
    OVERLAY_GROUP(KEY, OV1_GRAPHIC_KEY, OV1_VIDEO_KEY),
    OVERLAY_GROUP(BLEND, OV1_BLEND_CNTL, OV1_BLEND_CNTL),
};

uint32_t w218x_layers_get_register(W218xState *s, uint32_t offset) {
    return s->layers.registers[(offset - FIRST_REGISTER) / 4];
}

/* All windows of the layers have the layout of GRAPHIC_H_DISP and GRAPHIC_V_DISP. */
W218xWindow w218x_layers_get_window(W218xState *s, uint32_t horizontal_offset, uint32_t vertical_offset) {
    uint32_t horizontal = w218x_layers_get_register(s, horizontal_offset);
    uint32_t vertical = w218x_layers_get_register(s, vertical_offset);

    return (W218xWindow) {
        .left = horizontal & W218X_GRAPHIC_H_DISP_GRAPHIC_H_START,
        .right = (horizontal & W218X_GRAPHIC_H_DISP_GRAPHIC_H_END) >> W218X_GRAPHIC_H_DISP_GRAPHIC_H_END_SHIFT,
        .top = vertical & W218X_GRAPHIC_V_DISP_GRAPHIC_V_START,
        .bottom = (vertical & W218X_GRAPHIC_V_DISP_GRAPHIC_V_END) >> W218X_GRAPHIC_V_DISP_GRAPHIC_V_END_SHIFT,
    };
}

W218xColor w218x_color_from_register(uint32_t value) {
    return (W218xColor) { extract32(value, 0, 8), extract32(value, 8, 8), extract32(value, 16, 8) };
}

/*
 * OV1_DB_BUF_CNTL has the layout of GRAPHIC_DB_BUF_CNTL. Measured on a W2182: a selected group shows its copy, also
 * without EN_DB_BUF as long as a request is pending.
 */
static bool layers_is_group_held(W218xState *s, const LatchGroup *group) {
    uint32_t latch = s->mm[group->latch / 4];
    uint32_t active = W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF | W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;

    return (latch & active) && (latch & group->group);
}

/* Measured on a W2182: a requested frame copies the registers of all groups. */
static void layers_update_registers(W218xState *s) {
    W218xLayers *layers = &s->layers;

    memcpy(layers->registers, &s->mm[FIRST_REGISTER / 4], sizeof(layers->registers));
    for (size_t i = 0; i < ARRAY_SIZE(LATCH_GROUPS); i++) {
        const LatchGroup *group = &LATCH_GROUPS[i];
        uint32_t latch = s->mm[group->latch / 4];
        uint32_t index = (group->first - FIRST_REGISTER) / 4;
        size_t size = group->last - group->first + sizeof(uint32_t);

        if ((latch & W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF) && (latch & W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE))
            memcpy(&layers->latched[index], &layers->registers[index], size);
        if (layers_is_group_held(s, group))
            memcpy(&layers->registers[index], &layers->latched[index], size);
    }
}

static bool layers_is_register_held(W218xState *s, uint32_t offset) {
    for (size_t i = 0; i < ARRAY_SIZE(LATCH_GROUPS); i++) {
        const LatchGroup *group = &LATCH_GROUPS[i];
        if (offset >= group->first && offset <= group->last)
            return layers_is_group_held(s, group);
    }
    return false;
}

static uint32_t graphic_get_address(W218xState *s) {
    uint32_t offset = W218X_GRAPHIC_OFFSET;

    switch (s->mm[W218X_GRAPHIC_BUF_SELECT / 4] & W218X_GRAPHIC_BUF_SELECT_BUF) {
        case 1:
            offset = W218X_GRAPHIC_BUF1_OFFSET;
            break;
        case 2:
            offset = W218X_GRAPHIC_BUF2_OFFSET;
            break;
    }
    return QEMU_ALIGN_DOWN(w218x_layers_get_register(s, offset) & W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET, 4);
}

static uint32_t graphic_get_skipped_bytes(uint32_t debug) {
    bool is_late = (debug & W218X_DISP_DEBUG_LAYERS_LATE) != 0;
    uint32_t bytes = is_late ? LAYERS_LATE_BYTES : 0;

    if (debug & W218X_DISP_DEBUG_GRAPHIC_SKIP)
        return is_late ? GRAPHIC_SKIP_LATE_BYTES : GRAPHIC_SKIP_BYTES;
    if (debug & W218X_DISP_DEBUG_GRAPHIC_SKIP_WORD)
        bytes += GRAPHIC_SKIP_WORD_BYTES;
    return bytes;
}

static void graphic_begin_frame(W218xState *s) {
    uint32_t control = w218x_layers_get_register(s, W218X_GRAPHIC_CNTL);
    uint32_t pitch = w218x_layers_get_register(s, W218X_GRAPHIC_PITCH) & W218X_GRAPHIC_PITCH_GRAPHIC_PITCH;
    uint32_t debug = s->mm[W218X_DISP_DEBUG / 4];
    W218xGraphic *graphic = &s->layers.graphic;

    *graphic = (W218xGraphic) {
        .is_enabled = (control & W218X_GRAPHIC_CNTL_EN_GRAPHIC) != 0,
        .window = w218x_layers_get_window(s, W218X_GRAPHIC_H_DISP, W218X_GRAPHIC_V_DISP),
        .loses_first_line = (debug & W218X_DISP_DEBUG_LAYERS_LATE) && !(debug & W218X_DISP_DEBUG_GRAPHIC_SKIP),
        .surface = {
            .format = (control & W218X_GRAPHIC_CNTL_FORMAT) >> W218X_GRAPHIC_CNTL_FORMAT_SHIFT,
            .swaps_red_blue = (control & W218X_GRAPHIC_CNTL_SWAP_RED_BLUE) != 0,
            .swaps_bytes = (control & W218X_GRAPHIC_CNTL_SWAP_BYTES) != 0,
            .rotate = w218x_layers_get_register(s, W218X_GRAPHIC_ROTATE) &
                (W218X_GRAPHIC_ROTATE_ROTATE | W218X_GRAPHIC_ROTATE_MIRROR_HORZ | W218X_GRAPHIC_ROTATE_MIRROR_VERT),
            .pointers = { graphic_get_address(s) },
            .pitches = { QEMU_ALIGN_DOWN(pitch, 4) },
            .line_bytes = ((control & W218X_GRAPHIC_CNTL_LINE_WORDS) >> W218X_GRAPHIC_CNTL_LINE_WORDS_SHIFT) * 4,
            .skipped_bytes = graphic_get_skipped_bytes(debug),
        },
    };

    const W218xWindow *window = &graphic->window;
    graphic->surface.lines = MAX(window->bottom - window->top, 0);
    graphic->surface.step_bytes =
        w218x_surface_get_line_bytes(&graphic->surface, MAX(window->right - window->left, 0));
    if (w218x_surface_is_yuv(&graphic->surface) && graphic->surface.format > FORMAT_WHITE)
        DEBUG_UNIMP(&s->dbg, "graphic format %u\n", graphic->surface.format);
}

static void layers_update_background(W218xState *s) {
    s->layers.background = w218x_color_from_register(s->mm[W218X_LCD_BACKGROUND_COLOR / 4]);
    if (s->layers.gamma_control & W218X_GAMMA_CNTL_GRAPHIC_EN)
        w218x_gamma_correct(s, &s->layers.background, 1);
}

void w218x_layers_begin_frame(W218xState *s) {
    layers_update_registers(s);
    w218x_gamma_update(s);
    layers_update_background(s);
    graphic_begin_frame(s);
    w218x_overlay_begin_frame(s);
    w218x_cursor_begin_frame(s);
}

/* Measured on a W2182: these registers change the rest of the current frame, the others wait for the next one. */
void w218x_layers_handle_write(W218xState *s, uint32_t offset) {
    switch (offset) {
        case W218X_LCD_BACKGROUND_COLOR:
            layers_update_background(s);
            break;

        case W218X_GAMMA_CNTL ... W218X_GAMMA_SLOPE_BLUE:
            w218x_gamma_update(s);
            layers_update_background(s);
            break;

        case W218X_CURSOR1_COLOR0 ... W218X_CURSOR1_COLOR1:
        case W218X_CURSOR2_COLOR0 ... W218X_CURSOR2_COLOR1:
            s->layers.registers[(offset - FIRST_REGISTER) / 4] = s->mm[offset / 4];
            w218x_cursor_update_colors(s);
            break;

        case W218X_OV1_VIDEO_CNTL ... W218X_OV1_V_PITCH:
        case W218X_OV1_ROTATE ... W218X_OV1_VIDEO_KEY:
            if (layers_is_register_held(s, offset))
                break;
            s->layers.registers[(offset - FIRST_REGISTER) / 4] = s->mm[offset / 4];
            w218x_overlay_update_frame(s);
            break;
    }
}

static bool graphic_has_line(const W218xGraphic *graphic, int line) {
    return graphic->is_enabled && line >= graphic->window.top && line < graphic->window.bottom;
}

static void graphic_draw(W218xState *s, int line, W218xColor *colors, uint16_t *keys, int count) {
    const W218xGraphic *graphic = &s->layers.graphic;
    const W218xWindow *window = &graphic->window;
    int end = MIN(window->right, count);

    if (!graphic_has_line(graphic, line) || window->left >= end)
        return;

    W218xColor *out = &colors[window->left];
    uint32_t pixels = end - window->left;
    if (line == window->top && graphic->loses_first_line) {
        memset(out, 0, pixels * sizeof(*out));
        return;
    }
    if (w218x_surface_is_yuv(&graphic->surface)) {
        for (uint32_t i = 0; i < pixels; i++)
            out[i] = WHITE;
        return;
    }
    w218x_surface_read_line(s, &graphic->surface, line - window->top, pixels, out, &keys[window->left]);
    if (s->layers.gamma_control & W218X_GAMMA_CNTL_GRAPHIC_EN)
        w218x_gamma_correct(s, out, pixels);
}

void w218x_layers_draw_line(W218xState *s, int line, W218xColor *colors, int count) {
    g_autofree uint16_t *keys = g_new0(uint16_t, count);

    for (int i = 0; i < count; i++)
        colors[i] = s->layers.background;
    graphic_draw(s, line, colors, keys, count);
    w218x_overlay_draw(s, line, colors, keys, count);
    w218x_cursor_draw(s, line, colors, count);
}

void w218x_layers_reset(W218xState *s) {
    s->layers = (W218xLayers) { };
}
