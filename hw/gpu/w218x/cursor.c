/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define CURSOR_REGISTERS (W218X_CURSOR2_CNTL - W218X_CURSOR1_CNTL)
#define CURSOR_XY_REGISTERS (W218X_CURSOR2_XY_OFFSET - W218X_CURSOR1_XY_OFFSET)
#define CURSOR_WIDTH 32
#define PIXEL_BITS 2
#define PIXELS_PER_BYTE 4
#define LINE_BYTES (CURSOR_WIDTH / PIXELS_PER_BYTE)

enum CursorPixel {
    CURSOR_COLOR0,
    CURSOR_COLOR1,
    CURSOR_TRANSPARENT,
    CURSOR_INVERT,
};

static W218xColor cursor_read_color(W218xState *s, uint32_t offset) {
    return w218x_color_from_register(w218x_layers_get_register(s, offset));
}

void w218x_cursor_update_colors(W218xState *s) {
    for (uint32_t i = 0; i < W218X_CURSORS; i++) {
        s->layers.cursors[i].colors[0] = cursor_read_color(s, W218X_CURSOR1_COLOR0 + i * CURSOR_REGISTERS);
        s->layers.cursors[i].colors[1] = cursor_read_color(s, W218X_CURSOR1_COLOR1 + i * CURSOR_REGISTERS);
    }
}

static W218xCursor cursor_read_config(W218xState *s, uint32_t index) {
    uint32_t registers = index * CURSOR_REGISTERS;
    uint32_t control = w218x_layers_get_register(s, W218X_CURSOR1_CNTL + registers);
    uint32_t image_position = w218x_layers_get_register(s, W218X_CURSOR1_XY_OFFSET + index * CURSOR_XY_REGISTERS);
    W218xCursor cursor = {
        .is_enabled = (control & W218X_CURSOR1_CNTL_ENABLE) != 0,
        .window = w218x_layers_get_window(s, W218X_CURSOR1_H_POS + registers, W218X_CURSOR1_V_POS + registers),
        .address = QEMU_ALIGN_DOWN(w218x_layers_get_register(s, W218X_CURSOR1_OFFSET + registers), 4),
        .image_x = (image_position & W218X_CURSOR1_XY_OFFSET_X) >> W218X_CURSOR1_XY_OFFSET_X_SHIFT,
        .image_y = (image_position & W218X_CURSOR1_XY_OFFSET_Y) >> W218X_CURSOR1_XY_OFFSET_Y_SHIFT,
    };

    if (control & W218X_CURSOR1_CNTL_EARLY_LINE)
        cursor.window.top--;
    return cursor;
}

void w218x_cursor_begin_frame(W218xState *s) {
    for (uint32_t i = 0; i < W218X_CURSORS; i++)
        s->layers.cursors[i] = cursor_read_config(s, i);
    w218x_cursor_update_colors(s);
}

static W218xColor cursor_apply_pixel(const W218xCursor *cursor, enum CursorPixel pixel, W218xColor below) {
    switch (pixel) {
        case CURSOR_TRANSPARENT:
            return below;
        case CURSOR_INVERT:
            return (W218xColor) { ~below.red, ~below.green, ~below.blue };
        default:
            return cursor->colors[pixel];
    }
}

/* Measured on a W2182: a wide window repeats the image line, a tall one reads on in the memory. */
static void cursor_draw_line(W218xState *s, const W218xCursor *cursor, int line, W218xColor *colors, int count) {
    const W218xWindow *window = &cursor->window;

    if (!cursor->is_enabled || line < window->top || line >= window->bottom)
        return;

    uint32_t image_line = line - window->top + cursor->image_y;
    const uint8_t *image = w218x_get_memory(s, cursor->address + image_line * LINE_BYTES, LINE_BYTES);
    if (!image)
        return;
    for (int x = window->left; x < MIN(window->right, count); x++) {
        uint32_t column = (x - window->left + cursor->image_x) % CURSOR_WIDTH;
        uint32_t shift = (PIXELS_PER_BYTE - 1 - column % PIXELS_PER_BYTE) * PIXEL_BITS;
        enum CursorPixel pixel = extract32(image[column / PIXELS_PER_BYTE], shift, PIXEL_BITS);
        colors[x] = cursor_apply_pixel(cursor, pixel, colors[x]);
    }
}

void w218x_cursor_draw(W218xState *s, int line, W218xColor *colors, int count) {
    for (uint32_t i = 0; i < W218X_CURSORS; i++)
        cursor_draw_line(s, &s->layers.cursors[i], line, colors, count);
}
