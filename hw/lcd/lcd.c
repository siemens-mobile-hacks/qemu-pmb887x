/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <math.h>
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qemu/error-report.h"
#include "hw/core/hw-error.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/ssi/ssi.h"
#include "qemu/atomic.h"
#include "system/debug-channel.h"
#include "hw/lcd/lcd.h"

#define LCD_CMD_MAX_PARAMS 256
#define LCD_RAM_QUEUE_SIZE (64 * 1024)
#define LCD_RAM_QUEUE_WAKE_BYTES (4 * 1024)
#define LCD_RAM_WRITER_POLL_US 1000
#define LCD_RAM_WRITER_IDLE_POLLS 50

static uint32_t lcd_read_from_fifo(LCDState *lcd, uint32_t width);
static void lcd_clear_fifo(LCDState *lcd);

static void lcd_invalidate_full(LCDState *lcd) {
    lcd->dirty.x1 = 0;
    lcd->dirty.y1 = 0;
    lcd->dirty.x2 = lcd->width - 1;
    lcd->dirty.y2 = lcd->height - 1;
}

static void lcd_update_source_surface(LCDState *lcd) {
    /* Reinterpreting 0x00RRGGBB as ABGR swaps red and blue without changing GRAM. */
    pixman_format_code_t format = lcd->output_bgr != lcd->bgr_filter ? PIXMAN_x8b8g8r8 : PIXMAN_x8r8g8b8;
    uint32_t *matrix = lcd->gram + lcd->gram_y * lcd->gram_width + lcd->gram_x;
    qemu_free_displaysurface(lcd->surface);
    lcd->surface = qemu_create_displaysurface_from(lcd->width, lcd->height, format,
        lcd->gram_width * 4, (uint8_t *) matrix);

    pixman_transform_t transform;
    pixman_transform_init_identity(&transform);
    pixman_fixed_t fw = pixman_int_to_fixed(surface_width(lcd->surface));
    pixman_fixed_t fh = pixman_int_to_fixed(surface_height(lcd->surface));

    if (lcd->flip_horizontal || lcd->flip_vertical) {
        if (lcd->rotation == 90 || lcd->rotation == 270) {
            const pixman_fixed_t sx = pixman_int_to_fixed(lcd->flip_vertical ? -1 : 1);
            const pixman_fixed_t sy = pixman_int_to_fixed(lcd->flip_horizontal ? -1 : 1);
            pixman_transform_scale(&transform, NULL, sx, sy);
            pixman_transform_translate(
                &transform,
                NULL,
                lcd->flip_vertical ? fh : 0,
                lcd->flip_horizontal ? fw : 0
            );
        } else {
            const pixman_fixed_t sx = pixman_int_to_fixed(lcd->flip_horizontal ? -1 : 1);
            const pixman_fixed_t sy = pixman_int_to_fixed(lcd->flip_vertical ? -1 : 1);
            pixman_transform_scale(&transform, NULL, sx, sy);
            pixman_transform_translate(
                &transform,
                NULL,
                lcd->flip_horizontal ? fw : 0,
                lcd->flip_vertical ? fh : 0
            );
        }
    }

    switch (lcd->rotation) {
        case 90:
            pixman_transform_rotate(&transform, NULL, 0, -pixman_fixed_1);
            pixman_transform_translate(&transform, NULL, 0, fh);
            break;
        case 180:
            pixman_transform_rotate(&transform, NULL, -pixman_fixed_1, 0);
            pixman_transform_translate(&transform, NULL, fw, fh);
            break;
        case 270:
            pixman_transform_rotate(&transform, NULL, 0, pixman_fixed_1);
            pixman_transform_translate(&transform, NULL, fw, 0);
            break;
    }
    pixman_image_set_transform(lcd->surface->image, &transform);
    pixman_image_set_filter(lcd->surface->image, PIXMAN_FILTER_NEAREST, NULL, 0);
}

void lcd_set_pixel_format(LCDState *lcd, LCDPixelFormat format) {
    const LCDFormat *info = lcd_format_get(format);
    if (!info)
        hw_error("Invalid LCD pixel format: %d\n", format);
    if (lcd->pixel_format == format)
        return;

    lcd->pixel_format = format;
    lcd->bpp = info->bits_per_pixel;
    lcd->byte_pp = info->bytes_per_pixel;
    lcd->decode_pixel = info->decode;
    lcd->encode_pixel = info->encode;
    lcd->tmp_pixel = 0;
    lcd->tmp_index = 0;
    DEBUG_LOG(&lcd->dbg, "pixel format: %d, bpp: %d [%dB]\n", format, lcd->bpp, lcd->byte_pp);
}

void lcd_set_output_bgr(LCDState *lcd, bool enabled) {
    if (lcd->output_bgr == enabled)
        return;

    lcd->output_bgr = enabled;
    if (lcd->gram) {
        lcd_update_source_surface(lcd);
        lcd_invalidate_full(lcd);
    }
}

void lcd_set_transform(LCDState *lcd, bool flip_h_pins, bool flip_v_pins) {
    uint32_t new_rotation = lcd->default_rotation;
    bool new_flip_horizontal = lcd->default_flip_horizontal;
    bool new_flip_vertical = lcd->default_flip_vertical;

    if (flip_h_pins)
        new_flip_horizontal = !new_flip_horizontal;
    if (flip_v_pins)
        new_flip_vertical = !new_flip_vertical;

    bool is_identity = new_rotation == 180 && new_flip_horizontal && new_flip_vertical;
    if (is_identity) {
        new_rotation = 0;
        new_flip_horizontal = false;
        new_flip_vertical = false;
    }

    bool is_changed = (
        lcd->gram == NULL ||
        lcd->rotation != new_rotation ||
        lcd->flip_horizontal != new_flip_horizontal ||
        lcd->flip_vertical != new_flip_vertical
    );

    if (!is_changed)
        return;

    lcd->rotation = new_rotation;
    lcd->flip_horizontal = new_flip_horizontal;
    lcd->flip_vertical = new_flip_vertical;

    if (!lcd->gram)
        lcd->gram = g_new0(uint32_t, lcd->gram_width * lcd->gram_height);

    uint32_t output_width = lcd->rotation == 90 || lcd->rotation == 270 ? lcd->height : lcd->width;
    uint32_t output_height = lcd->rotation == 90 || lcd->rotation == 270 ? lcd->width : lcd->height;
    bool replace_output = !lcd->shadow_surface || surface_width(lcd->shadow_surface) != output_width ||
        surface_height(lcd->shadow_surface) != output_height;
    if (replace_output) {
        uint8_t *old_shadow_buffer = lcd->shadow_buffer;
        lcd->shadow_buffer = g_new0(uint8_t, output_width * output_height * 4);
        lcd->shadow_surface = qemu_create_displaysurface_from(output_width, output_height, PIXMAN_x8r8g8b8,
            output_width * 4, lcd->shadow_buffer);
        qemu_console_set_surface(lcd->console, lcd->shadow_surface);
        g_free(old_shadow_buffer);
    }

    lcd_update_source_surface(lcd);
    lcd_invalidate_full(lcd);

    DEBUG_LOG(&lcd->dbg, "transform: %d deg, flip_h=%d, flip_v=%d\n", lcd->rotation, lcd->flip_horizontal,
        lcd->flip_vertical);
}

void lcd_set_output(LCDState *lcd, LCDOutput output) {
    if (lcd->output == output)
        return;

    lcd->output = output;
    lcd_invalidate_full(lcd);
}

static void lcd_mark_dirty(LCDState *lcd, const LCDRect *gram_rect) {
    int x1 = MAX(gram_rect->x1 - (int) lcd->gram_x, 0);
    int y1 = MAX(gram_rect->y1 - (int) lcd->gram_y, 0);
    int x2 = MIN(gram_rect->x2 - (int) lcd->gram_x, (int) lcd->width - 1);
    int y2 = MIN(gram_rect->y2 - (int) lcd->gram_y, (int) lcd->height - 1);
    if (x1 > x2 || y1 > y2)
        return;

    lcd->dirty.x1 = MIN(lcd->dirty.x1, x1);
    lcd->dirty.y1 = MIN(lcd->dirty.y1, y1);
    lcd->dirty.x2 = MAX(lcd->dirty.x2, x2);
    lcd->dirty.y2 = MAX(lcd->dirty.y2, y2);
}

static inline bool lcd_incr_ac_x(const LCDState *lcd, int *x) {
    if (lcd->ac_x == LCD_AC_INC) {
        (*x)++;
        if (*x > lcd->window.x2) {
            *x = lcd->window.x1;
            return true;
        }
    } else {
        (*x)--;
        if (*x < lcd->window.x1) {
            *x = lcd->window.x2;
            return true;
        }
    }
    return false;
}

static inline bool lcd_incr_ac_y(const LCDState *lcd, int *y) {
    if (lcd->ac_y == LCD_AC_INC) {
        (*y)++;
        if (*y > lcd->window.y2) {
            *y = lcd->window.y1;
            return true;
        }
    } else {
        (*y)--;
        if (*y < lcd->window.y1) {
            *y = lcd->window.y2;
            return true;
        }
    }
    return false;
}

static inline void lcd_incr_px(const LCDState *lcd, int *x, int *y) {
    if (lcd->am == LCD_AM_VERTICAL) {
        if (lcd_incr_ac_y(lcd, y))
            lcd_incr_ac_x(lcd, x);
    } else {
        if (lcd_incr_ac_x(lcd, x))
            lcd_incr_ac_y(lcd, y);
    }
}

/* Writes the whole queued pixels that fit in the window row from x, which moves by step, and returns their count */
static uint32_t lcd_write_ram_row(LCDState *lcd, uint32_t tail, uint32_t head, int x, int y, int step) {
    uint32_t (*decode_pixel)(uint32_t) = lcd->decode_pixel;
    uint32_t byte_pp = lcd->byte_pp;
    int row_left = step > 0 ? lcd->window.x2 - x + 1 : x - lcd->window.x1 + 1;
    uint32_t count = MIN((uint32_t) MAX(row_left, 0), (head - tail) / byte_pp);
    uint32_t *dst = &lcd->gram[y * lcd->gram_width + x];

    if (lcd->pixel_format == LCD_PIXEL_FORMAT_RGB565) {
        for (uint32_t i = 0; i < count; i++, tail += 2) {
            uint32_t pixel = (lcd->ram_queue[tail % LCD_RAM_QUEUE_SIZE] << 8) |
                lcd->ram_queue[(tail + 1) % LCD_RAM_QUEUE_SIZE];
            dst[(int) i * step] = lcd_format_rgb565_decode(pixel);
        }
        return count;
    }

    for (uint32_t i = 0; i < count; i++) {
        uint32_t pixel = 0;
        for (uint32_t b = 0; b < byte_pp; b++)
            pixel = (pixel << 8) | lcd->ram_queue[tail++ % LCD_RAM_QUEUE_SIZE];
        dst[(int) i * step] = decode_pixel(pixel);
    }
    return count;
}

static void lcd_write_ram_bytes(LCDState *lcd, uint32_t tail, uint32_t head) {
    uint32_t (*decode_pixel)(uint32_t) = lcd->decode_pixel;
    bool row_order = lcd->am == LCD_AM_HORIZONTAL;
    int step = lcd->ac_x == LCD_AC_INC ? 1 : -1;
    uint32_t pixel = lcd->tmp_pixel;
    uint32_t pixel_bytes = lcd->tmp_index;
    int x = lcd->buffer_x;
    int y = lcd->buffer_y;
    LCDRect written = { x, y, x, y };
    bool has_written = false;

    while (tail != head) {
        if (row_order && pixel_bytes == 0) {
            uint32_t count = lcd_write_ram_row(lcd, tail, head, x, y, step);

            if (count) {
                int last_x = x + ((int) count - 1) * step;

                tail += count * lcd->byte_pp;
                written.x1 = MIN(written.x1, MIN(x, last_x));
                written.y1 = MIN(written.y1, y);
                written.x2 = MAX(written.x2, MAX(x, last_x));
                written.y2 = MAX(written.y2, y);
                has_written = true;
                x = last_x;
                lcd_incr_px(lcd, &x, &y);
                continue;
            }
        }

        pixel = (pixel << 8) | lcd->ram_queue[tail++ % LCD_RAM_QUEUE_SIZE];
        pixel_bytes++;
        if (pixel_bytes < lcd->byte_pp)
            continue;

        lcd->gram[y * lcd->gram_width + x] = decode_pixel(pixel);
        written.x1 = MIN(written.x1, x);
        written.y1 = MIN(written.y1, y);
        written.x2 = MAX(written.x2, x);
        written.y2 = MAX(written.y2, y);
        has_written = true;
        pixel = 0;
        pixel_bytes = 0;
        lcd_incr_px(lcd, &x, &y);
    }

    lcd->tmp_pixel = pixel;
    lcd->tmp_index = pixel_bytes;
    lcd->buffer_x = x;
    lcd->buffer_y = y;
    if (has_written)
        lcd_mark_dirty(lcd, &written);
}

/* Called with ram_queue_lock held. */
static void lcd_write_queued_ram_bytes(LCDState *lcd) {
    uint32_t head = qatomic_load_acquire(&lcd->ram_queue_head);
    uint32_t tail = lcd->ram_queue_tail;

    if (tail != head)
        lcd->write_ram_bytes(lcd, tail, head);
    qatomic_store_release(&lcd->ram_queue_tail, head);
}

/*
 * WASM PORT FAST PATH (removable): waking the writer cost the producer ~2 %
 * of the vCPU on the stopwatch (Atomics.notify, one per 4 KB), about as much
 * as writing the bytes itself.  So the writer only sleeps on the event when
 * the queue stays empty for LCD_RAM_WRITER_IDLE_POLLS polls; while it polls,
 * the event is not waited on and setting it wakes nobody.
 */
static void *lcd_ram_writer_run(void *opaque) {
    LCDState *lcd = opaque;
    unsigned idle_polls = LCD_RAM_WRITER_IDLE_POLLS;

    while (true) {
        if (idle_polls >= LCD_RAM_WRITER_IDLE_POLLS) {
            qemu_event_wait(&lcd->ram_queue_ready);
            qemu_event_reset(&lcd->ram_queue_ready);
            idle_polls = 0;
        } else {
            g_usleep(LCD_RAM_WRITER_POLL_US);
        }
        if (qatomic_load_acquire(&lcd->ram_queue_head) == qatomic_read(&lcd->ram_queue_tail)) {
            idle_polls++;
            continue;
        }
        idle_polls = 0;
        qemu_mutex_lock(&lcd->ram_queue_lock);
        lcd_write_queued_ram_bytes(lcd);
        qemu_mutex_unlock(&lcd->ram_queue_lock);
    }
    return NULL;
}

/*
 * WASM PORT FAST PATH (removable): writes what the writer has not taken yet
 * here instead of waking it and waiting: a drain at a CD edge usually finds
 * it asleep below the wake threshold.
 */
static void lcd_drain_ram_queue(LCDState *lcd) {
    if (qatomic_load_acquire(&lcd->ram_queue_tail) == lcd->ram_queue_head)
        return;

    qemu_mutex_lock(&lcd->ram_queue_lock);
    lcd_write_queued_ram_bytes(lcd);
    qemu_mutex_unlock(&lcd->ram_queue_lock);
}

static bool lcd_is_writing_ram(LCDState *lcd) {
    return !lcd->reset_active && !lcd->read_active && lcd->wr_state == LCD_WR_STATE_RAM && !lcd->cd && lcd->gram;
}

static void lcd_queue_ram_bytes(LCDState *lcd, const uint32_t *values, size_t count) {
    uint32_t head = lcd->ram_queue_head;
    if (head - qatomic_load_acquire(&lcd->ram_queue_tail) > LCD_RAM_QUEUE_SIZE - count)
        lcd_drain_ram_queue(lcd);

    for (size_t i = 0; i < count; i++)
        lcd->ram_queue[(head + i) % LCD_RAM_QUEUE_SIZE] = values[i];
    qatomic_store_release(&lcd->ram_queue_head, head + count);
    if ((head + count) / LCD_RAM_QUEUE_WAKE_BYTES != head / LCD_RAM_QUEUE_WAKE_BYTES)
        qemu_event_set(&lcd->ram_queue_ready);
}

/* WASM PORT FAST PATH (removable): a byte run from ssi_transfer_bytes() */
static void lcd_queue_ram_byte_run(LCDState *lcd, const uint8_t *bytes, size_t count) {
    uint32_t head = lcd->ram_queue_head;
    if (head - qatomic_load_acquire(&lcd->ram_queue_tail) > LCD_RAM_QUEUE_SIZE - count)
        lcd_drain_ram_queue(lcd);

    uint32_t pos = head % LCD_RAM_QUEUE_SIZE;
    size_t first = MIN(count, LCD_RAM_QUEUE_SIZE - pos);
    memcpy(lcd->ram_queue + pos, bytes, first);
    memcpy(lcd->ram_queue, bytes + first, count - first);
    qatomic_store_release(&lcd->ram_queue_head, head + count);
    if ((head + count) / LCD_RAM_QUEUE_WAKE_BYTES != head / LCD_RAM_QUEUE_WAKE_BYTES)
        qemu_event_set(&lcd->ram_queue_ready);
}

static void lcd_handle_command(LCDState *lcd, uint8_t value) {
    if (lcd->wr_state != LCD_WR_STATE_CMD) {
        if (lcd->wr_state == LCD_WR_STATE_PARAM)
            DEBUG_LOG(&lcd->dbg, "CMD %04X ignored, too few params.\n", lcd->current_cmd);
        lcd_clear_fifo(lcd);
        lcd->wr_state = LCD_WR_STATE_CMD;
    }

    fifo8_push(&lcd->fifo, value);

    if (fifo8_num_used(&lcd->fifo) >= lcd->k->cmd_width) {
        uint32_t cmd = lcd_read_from_fifo(lcd, lcd->k->cmd_width);
        lcd->wr_state = LCD_WR_STATE_PARAM;
        lcd->current_cmd = cmd;
        lcd->current_cmd_params = lcd->k->on_cmd(lcd, cmd);

        if (lcd->current_cmd_params < 0) {
            lcd->wr_state = LCD_WR_STATE_IGNORE;
        } else {
            g_assert(lcd->current_cmd_params <= LCD_CMD_MAX_PARAMS);
            if (lcd->current_cmd_params == 0 && lcd->wr_state == LCD_WR_STATE_PARAM)
                lcd->wr_state = LCD_WR_STATE_NONE;
        }
    }
}

static void lcd_handle_param(LCDState *lcd, uint8_t value) {
    if (lcd->wr_state == LCD_WR_STATE_CMD) {
        lcd_clear_fifo(lcd);
        lcd->wr_state = LCD_WR_STATE_NONE;
    } else if (lcd->wr_state == LCD_WR_STATE_NONE) {
        DEBUG_LOG(&lcd->dbg, "Unexpected PARAM: %02X (command=%02X)\n", value, lcd->current_cmd);
    } else if (lcd->wr_state == LCD_WR_STATE_PARAM) {
        fifo8_push(&lcd->fifo, value);

        if (fifo8_num_used(&lcd->fifo) >= (lcd->k->param_width * lcd->current_cmd_params)) {
            uint32_t tmp_params[LCD_CMD_MAX_PARAMS];
            uint32_t tmp_params_n = 0;
            while (fifo8_num_used(&lcd->fifo) >= lcd->k->param_width)
                tmp_params[tmp_params_n++] = lcd_read_from_fifo(lcd, lcd->k->param_width);

            lcd->k->on_cmd_with_params(lcd, lcd->current_cmd, tmp_params, tmp_params_n);

            lcd->current_cmd = 0;
            lcd->current_cmd_params = 0;
            lcd->wr_state = LCD_WR_STATE_NONE;
        }
    }
}

static const char *lcd_wr_state_name(LCDWriteState state) {
    switch (state) {
        case LCD_WR_STATE_NONE:     return "NONE";
        case LCD_WR_STATE_CMD:      return "CMD";
        case LCD_WR_STATE_PARAM:    return "PARAM";
        case LCD_WR_STATE_RAM:      return "RAM";
        case LCD_WR_STATE_IGNORE:   return "IGNORE";
    }
    return "?";
}

static void lcd_write_control_byte(LCDState *lcd, uint8_t value) {
    DEBUG_LOG(&lcd->dbg, "WR %02X cd=%d [%s] fifo=%d\n", value, lcd->cd, lcd_wr_state_name(lcd->wr_state),
        fifo8_num_used(&lcd->fifo));

    if (lcd->k->direct_data_write) {
        if (lcd->wr_state == LCD_WR_STATE_NONE || lcd->wr_state == LCD_WR_STATE_CMD) {
            lcd_handle_command(lcd, value);
        } else if (lcd->wr_state == LCD_WR_STATE_PARAM) {
            lcd_handle_param(lcd, value);
        }
    } else {
        if (lcd->cd) {
            lcd_handle_command(lcd, value);
        } else {
            lcd_handle_param(lcd, value);
        }
    }
}

static uint32_t lcd_read_from_fifo(LCDState *lcd, uint32_t width) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < width; i++)
        value |= fifo8_pop(&lcd->fifo) << ((width - i - 1) * 8);
    return value;
}

static void lcd_clear_fifo(LCDState *lcd) {
    if (fifo8_num_used(&lcd->fifo) > 0) {
        g_autoptr(GString) buffer = g_string_new("");
        while (fifo8_num_used(&lcd->fifo) > 0) {
            uint8_t byte = fifo8_pop(&lcd->fifo);
            g_string_append_printf(buffer, " %02X", byte);
        }
        DEBUG_LOG(&lcd->dbg, "Ignored bytes:%s\n", buffer->str);
    }
}

static void lcd_reset_internal_state(LCDState *lcd) {
    fifo8_reset(&lcd->fifo);
    lcd->tmp_pixel = 0;
    lcd->tmp_index = 0;
    lcd->gram_read_dummy_bytes = 0;
    lcd->wr_state = LCD_WR_STATE_NONE;
    lcd->current_cmd = 0;
    lcd->current_cmd_params = 0;

    if (lcd->k->reset)
        lcd->k->reset(lcd);
}

static inline void lcd_transform_rect(LCDState *lcd, LCDRect *r) {
    uint32_t rect_w = r->x2 - r->x1 + 1;
    uint32_t rect_h = r->y2 - r->y1 + 1;
    uint32_t x = r->x1;
    uint32_t y = r->y1;

    if (lcd->flip_horizontal)
        x = lcd->width - x - rect_w;
    if (lcd->flip_vertical)
        y = lcd->height - y - rect_h;

    uint32_t out_x = x;
    uint32_t out_y = y;
    uint32_t out_w = rect_w;
    uint32_t out_h = rect_h;
    switch (lcd->rotation) {
        case 90:
            out_x = lcd->height - y - rect_h;
            out_y = x;
            out_w = rect_h;
            out_h = rect_w;
            break;
        case 180:
            out_x = lcd->width - x - rect_w;
            out_y = lcd->height - y - rect_h;
            break;
        case 270:
            out_x = y;
            out_y = lcd->width - x - rect_w;
            out_w = rect_h;
            out_h = rect_w;
            break;
    }

    r->x1 = out_x;
    r->y1 = out_y;
    r->x2 = out_x + out_w - 1;
    r->y2 = out_y + out_h - 1;
}

static inline LCDRect lcd_get_dirty_region(LCDState *lcd) {
    LCDRect dirty_reset = {
        .x1 = lcd->width  - 1,
        .y1 = lcd->height - 1,
        .x2 = 0,
        .y2 = 0
    };
    LCDRect dirty = lcd->dirty;
    lcd->dirty = dirty_reset;
    return dirty;
}

static void lcd_fill_shadow_surface(LCDState *lcd, const LCDRect *rect) {
    uint16_t level = lcd->output == LCD_OUTPUT_WHITE ? UINT16_MAX : 0;
    pixman_color_t color = { level, level, level, UINT16_MAX };
    pixman_rectangle16_t area = { rect->x1, rect->y1, rect->x2 - rect->x1 + 1, rect->y2 - rect->y1 + 1 };

    pixman_image_fill_rectangles(PIXMAN_OP_SRC, lcd->shadow_surface->image, &color, 1, &area);
}

static bool lcd_update_display(void *opaque) {
    LCDState *lcd = opaque;
    lcd_drain_ram_queue(lcd);

    if (!lcd->surface)
        return true;

    LCDRect dirty = lcd_get_dirty_region(lcd);
    if (dirty.x1 > dirty.x2 || dirty.y1 > dirty.y2)
        return true;

    lcd_transform_rect(lcd, &dirty);
    if (lcd->output != LCD_OUTPUT_PICTURE) {
        lcd_fill_shadow_surface(lcd, &dirty);
    } else {
        pixman_image_composite32(
            PIXMAN_OP_SRC,
            lcd->surface->image, /* src */
            NULL /* mask */,
            lcd->shadow_surface->image, /* dest */
            dirty.x1, dirty.y1, /* src_x, src_y */
            0, 0, /* mask_x, mask_y */
            dirty.x1, dirty.y1, /* dest_x, dest_y */
            dirty.x2 - dirty.x1 + 1, /* width */
            dirty.y2 - dirty.y1 + 1 /* height */
        );
    }

    qemu_console_update(lcd->console, dirty.x1, dirty.y1, dirty.x2 - dirty.x1 + 1, dirty.y2 - dirty.y1 + 1);
    return true;
}

static void lcd_invalidate_display(void *opaque) {
    lcd_drain_ram_queue(opaque);
    lcd_invalidate_full(opaque);
}

void lcd_set_addr_mode(LCDState *lcd, LCDAddressMode am, LCDCounterDirection ac_x, LCDCounterDirection ac_y) {
    DEBUG_LOG(&lcd->dbg, "[addr] am=%s, ac_x=%s, ac_y=%s [%d x %d]\n",
        (am == LCD_AM_VERTICAL ? "vert" : "horiz"),
        (ac_x == LCD_AC_INC ? "inc" : "dec"),
        (ac_y == LCD_AC_INC ? "inc" : "dec"),
        lcd->width,
        lcd->height
    );

    lcd->am = am;
    lcd->ac_x = ac_x;
    lcd->ac_y = ac_y;
}

void lcd_set_ram_mode(LCDState *lcd, bool flag) {
    DEBUG_LOG(&lcd->dbg, "write mode: %s\n", flag ? "ram" : "cmd");
    lcd->wr_state = flag ? LCD_WR_STATE_RAM : LCD_WR_STATE_NONE;
    lcd->tmp_pixel = 0;
    lcd->tmp_index = 0;
    lcd->gram_read_dummy_bytes = flag ? lcd->k->gram_read_dummy_pixels * lcd->byte_pp : 0;
    lcd_clear_fifo(lcd);
}

/* Return the GRAM pixel at the cursor as 0x00RRGGBB and advance the cursor. */
uint32_t lcd_read_gram_pixel(LCDState *lcd) {
    uint32_t pixel = lcd->gram[lcd->buffer_y * lcd->gram_width + lcd->buffer_x];

    lcd_incr_px(lcd, &lcd->buffer_x, &lcd->buffer_y);
    return pixel;
}

static uint32_t lcd_transfer_byte(LCDState *lcd, uint32_t data) {
    if (lcd_is_writing_ram(lcd)) {
        lcd_queue_ram_bytes(lcd, &data, 1);
        return 0;
    }

    lcd_drain_ram_queue(lcd);
    if (lcd->reset_active)
        return 0;

    if (lcd->read_active) {
        if (lcd->wr_state == LCD_WR_STATE_RAM && !lcd->cd) {
            if (lcd->gram_read_dummy_bytes != 0) {
                lcd->gram_read_dummy_bytes--;
                return 0;
            }
            if (!lcd->gram)
                return 0;

            uint32_t index = lcd->buffer_y * lcd->gram_width + lcd->buffer_x;
            if (lcd->tmp_index == 0)
                lcd->tmp_pixel = lcd->encode_pixel(lcd->gram[index]);
            uint32_t shift = (lcd->byte_pp - lcd->tmp_index - 1) * 8;
            uint32_t value = (lcd->tmp_pixel >> shift) & 0xFF;

            lcd->tmp_index++;
            if (lcd->tmp_index == lcd->byte_pp) {
                lcd->tmp_pixel = 0;
                lcd->tmp_index = 0;
                lcd_incr_px(lcd, &lcd->buffer_x, &lcd->buffer_y);
            }
            return value;
        }
        if (lcd->k->on_read)
            return lcd->k->on_read(lcd, lcd->tmp_index++);
        return 0;
    }

    if (lcd->wr_state == LCD_WR_STATE_RAM && lcd->cd)
        lcd_set_ram_mode(lcd, false);
    if (lcd->wr_state != LCD_WR_STATE_RAM)
        lcd_write_control_byte(lcd, data);

    return 0;
}

/* A 16-bit bus carries commands, parameters and register values on D7..0 and pixels on D15..0. */
static uint32_t lcd_transfer_word(LCDState *lcd, uint32_t data) {
    bool is_ram_selected = lcd->wr_state == LCD_WR_STATE_RAM && !lcd->cd;

    if (lcd->k->data_lines_count <= 8 || !is_ram_selected)
        return lcd_transfer_byte(lcd, data);

    uint32_t high = lcd_transfer_byte(lcd, data >> 8);
    return (high << 8) | lcd_transfer_byte(lcd, data);
}

static void lcd_schedule_frame_sync(LCDState *lcd) {
    lcd->frame_sync_deadline += lcd->frame_sync_level ? lcd->frame_sync_ns : lcd->frame_ns - lcd->frame_sync_ns;
    timer_mod(&lcd->frame_sync_timer, lcd->frame_sync_deadline);
}

static void lcd_toggle_frame_sync(void *opaque) {
    LCDState *lcd = opaque;

    lcd->frame_sync_level = !lcd->frame_sync_level;
    qemu_set_irq(lcd->frame_sync_line, lcd->frame_sync_level);
    lcd_schedule_frame_sync(lcd);
}

void lcd_init_frame_sync(LCDState *lcd, const char *line) {
    qdev_init_gpio_out_named(DEVICE(lcd), &lcd->frame_sync_line, line, 1);
    timer_init_ns(&lcd->frame_sync_timer, QEMU_CLOCK_VIRTUAL, lcd_toggle_frame_sync, lcd);
}

void lcd_set_frame_sync(LCDState *lcd, int64_t frame_ns, int64_t sync_ns) {
    if (!lcd->frame_sync_line || (lcd->frame_ns == frame_ns && lcd->frame_sync_ns == sync_ns))
        return;

    lcd->frame_ns = frame_ns;
    lcd->frame_sync_ns = sync_ns;
    lcd->frame_sync_level = false;
    qemu_irq_lower(lcd->frame_sync_line);
    timer_del(&lcd->frame_sync_timer);
    if (!frame_ns)
        return;

    lcd->frame_sync_deadline = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    lcd_schedule_frame_sync(lcd);
}

static uint32_t lcd_transfer(SSITarget *target, uint32_t data) {
    LCDState *lcd = LCD(OBJECT(target));
    return lcd->selected ? lcd_transfer_word(lcd, data) : 0;
}

static void lcd_transfer_block(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count) {
    LCDState *lcd = LCD(OBJECT(target));
    if (!lcd->selected) {
        if (rx)
            memset(rx, 0, count * sizeof(*rx));
        return;
    }
    if (lcd->k->data_lines_count <= 8 && lcd_is_writing_ram(lcd) && count <= LCD_RAM_QUEUE_SIZE) {
        lcd_queue_ram_bytes(lcd, tx, count);
        if (rx)
            memset(rx, 0, count * sizeof(*rx));
        return;
    }

    for (size_t i = 0; i < count; i++) {
        uint32_t reply = lcd_transfer_word(lcd, tx[i]);
        if (rx)
            rx[i] = reply;
    }
}

/* WASM PORT FAST PATH (removable) */
static void lcd_transfer_bytes(SSITarget *target, const uint8_t *tx, size_t count) {
    LCDState *lcd = LCD(OBJECT(target));
    if (!lcd->selected)
        return;
    if (lcd_is_writing_ram(lcd) && count <= LCD_RAM_QUEUE_SIZE) {
        lcd_queue_ram_byte_run(lcd, tx, count);
        return;
    }

    for (size_t i = 0; i < count; i++)
        lcd_transfer_byte(lcd, tx[i]);
}

static const GraphicHwOps lcd_gfx_ops = {
    .invalidate = lcd_invalidate_display,
    .gfx_update = lcd_update_display
};

static const Property lcd_props[] = {
    DEFINE_PROP_UINT32("width", LCDState, width, 240),
    DEFINE_PROP_UINT32("height", LCDState, height, 320),
    DEFINE_PROP_UINT32("gram-width", LCDState, gram_width, 0),
    DEFINE_PROP_UINT32("gram-height", LCDState, gram_height, 0),
    DEFINE_PROP_UINT32("gram-x", LCDState, gram_x, 0),
    DEFINE_PROP_UINT32("gram-y", LCDState, gram_y, 0),
    DEFINE_PROP_UINT32("rotation", LCDState, default_rotation, 0),
    DEFINE_PROP_BOOL("flip-horizontal", LCDState, default_flip_horizontal, false),
    DEFINE_PROP_BOOL("flip-vertical", LCDState, default_flip_vertical, false),
    DEFINE_PROP_BOOL("bgr-filter", LCDState, bgr_filter, false),
};

static void lcd_handle_rd(void *opaque, int _n, int level) {
    LCDState *lcd = LCD(opaque);
    bool read_active = level == 0;
    lcd_drain_ram_queue(lcd);

    if (read_active && !lcd->read_active) {
        lcd->tmp_pixel = 0;
        lcd->tmp_index = 0;
    }
    lcd->read_active = read_active;
}

static void lcd_handle_wr(void *_opaque, int _n, int _level) {
}

static void lcd_handle_data_line(void *_opaque, int _n, int _level) {
}

static void lcd_handle_cd(void *opaque, int _n, int level) {
    LCDState *lcd = LCD(opaque);
    bool old_cd = lcd->cd;
    bool new_cd = lcd->k->cd_polarity ? level == 1 : level == 0;
    if (old_cd == new_cd)
        return;

    lcd_drain_ram_queue(lcd);
    DEBUG_LOG(&lcd->dbg, "CD %d -> %d [%s] fifo=%d\n", old_cd, new_cd, lcd_wr_state_name(lcd->wr_state),
        fifo8_num_used(&lcd->fifo));
    lcd_set_cd(lcd, new_cd);

    if (lcd->reset_active)
        return;

    if (lcd->k->direct_data_write)
        lcd_set_ram_mode(lcd, !lcd->cd);
}

static void lcd_update_reset(LCDState *lcd) {
    bool reset_active = lcd->is_reset_low || !power_input_is_on(&lcd->vddio) || !power_input_is_on(&lcd->vci);

    lcd_drain_ram_queue(lcd);
    if (reset_active && !lcd->reset_active)
        lcd_reset_internal_state(lcd);
    lcd->reset_active = reset_active;
    DEBUG_LOG(&lcd->dbg, "reset: %s\n", reset_active ? "active" : "released");
}

static void lcd_handle_reset(void *opaque, int _n, int level) {
    LCDState *lcd = LCD(opaque);

    lcd->is_reset_low = level == 0;
    lcd_update_reset(lcd);
}

/*
 * The operating range of the SSD1286 (tables of section 13) and the lowest absolute maximum of the panel controllers
 * with a public datasheet (S6B33B2).
 */
static const PowerInputSpec lcd_vddio = {
    .name = "VDDIO",
    .min_mv = 1650,
    .max_mv = 3600,
    .absolute_max_mv = 4000,
};

static const PowerInputSpec lcd_vci = {
    .name = "VCI",
    .min_mv = 2400,
    .max_mv = 3600,
    .absolute_max_mv = 4000,
};

static void lcd_handle_supply(PowerInput *input) {
    LCDState *lcd = LCD(input->dev);

    lcd_update_reset(lcd);
    if (!power_input_is_on(input) && lcd->gram) {
        memset(lcd->gram, 0, lcd->gram_width * lcd->gram_height * sizeof(lcd->gram[0]));
        lcd_invalidate_full(lcd);
    }
}

static void lcd_handle_cs(void *opaque, int _n, int level) {
    LCD(opaque)->selected = level == 0;
}

static void lcd_init(Object *obj) {
    LCDState *lcd = LCD(obj);
    LCDClass *k = LCD_GET_CLASS(obj);
    const LCDGeometry *geometry = k->geometry;
    if (geometry) {
        lcd->width = geometry->width;
        lcd->height = geometry->height;
        lcd->gram_width = geometry->gram_width;
        lcd->gram_height = geometry->gram_height;
        lcd->gram_x = geometry->gram_x;
        lcd->gram_y = geometry->gram_y;
    }

    lcd->selected = true;
    lcd->reset_active = true;

    DeviceState *dev = DEVICE(obj);
    qdev_init_gpio_in_named(dev, lcd_handle_rd, "RD", 1);
    qdev_init_gpio_in_named(dev, lcd_handle_wr, "WR", 1);
    qdev_init_gpio_in_named(dev, lcd_handle_cd, "CD", 1);
    power_input_init(&lcd->vddio, dev, &lcd_vddio, lcd_handle_supply);
    power_input_init(&lcd->vci, dev, &lcd_vci, lcd_handle_supply);
    qdev_init_gpio_in_named(dev, lcd_handle_reset, "RESET", 1);
    qdev_init_gpio_in_named(dev, lcd_handle_cs, "CS", 1);

    const char *parallel_lines[SSI_PARALLEL_PINS] = {
        [SSI_PARALLEL_PIN_TARGET_WR] = "WR",
        [SSI_PARALLEL_PIN_TARGET_RD] = "RD",
    };
    for (int i = 0; i < k->data_lines_count; i++) {
        qdev_init_gpio_in_named(dev, lcd_handle_data_line, k->data_lines[i], 1);
        parallel_lines[SSI_PARALLEL_PIN_TARGET_D0 + i] = k->data_lines[i];
    }
    ssi_target_port_init(&lcd->ssi_port, dev, "SSI", SSI_TARGET(obj));
    ssi_target_port_add_serial_pins(&lcd->ssi_port, "SCLK", "SDI", "SDO");
    pin_group_add_port(dev, "SSI-parallel", &ssi_parallel_pin_protocol, parallel_lines, "SSI");
}

static void lcd_realize(DeviceState *d, Error **errp) {
    LCDState *lcd = LCD(d);
    lcd->k = LCD_GET_CLASS(d);
    if (lcd->k->debug_regs) {
        debug_channel_init_device_regs(&lcd->dbg, DEVICE(d), lcd->k->debug_regs);
    } else {
        debug_channel_init_device(&lcd->dbg, DEVICE(d));
    }
    lcd->read_active = false;

    if (lcd->gram_width == 0)
        lcd->gram_width = lcd->width;
    if (lcd->gram_height == 0)
        lcd->gram_height = lcd->height;
    if (lcd->gram_x + lcd->width > lcd->gram_width || lcd->gram_y + lcd->height > lcd->gram_height) {
        error_setg(errp, "LCD matrix %ux%u at %u,%u does not fit %ux%u GRAM", lcd->width, lcd->height,
            lcd->gram_x, lcd->gram_y, lcd->gram_width, lcd->gram_height);
        return;
    }

    fifo8_create(&lcd->fifo, LCD_CMD_MAX_PARAMS);

    lcd->ram_queue = g_new(uint8_t, LCD_RAM_QUEUE_SIZE);
    lcd->write_ram_bytes = lcd_write_ram_bytes;
    qemu_mutex_init(&lcd->ram_queue_lock);
    qemu_event_init(&lcd->ram_queue_ready, false);
    qemu_thread_create(&lcd->ram_writer, "lcd-ram-writer", lcd_ram_writer_run, lcd, QEMU_THREAD_DETACHED);

    lcd->console = qemu_graphic_console_create(DEVICE(d), 0, &lcd_gfx_ops, lcd);

    lcd->rotation = lcd->default_rotation;
    lcd->flip_horizontal = lcd->default_flip_horizontal;
    lcd->flip_vertical = lcd->default_flip_vertical;

    if (lcd->rotation != 0 && lcd->rotation != 90 && lcd->rotation != 180 && lcd->rotation != 270) {
        error_setg(errp, "Invalid LCD rotation: %d", lcd->rotation);
        return;
    }

    lcd->dirty.x1 = lcd->width - 1;
    lcd->dirty.y1 = lcd->height - 1;
    lcd->dirty.x2 = 0;
    lcd->dirty.y2 = 0;

    lcd_set_window_x1(lcd, 0);
    lcd_set_window_y1(lcd, 0);
    lcd_set_window_x2(lcd, lcd->gram_width - 1);
    lcd_set_window_y2(lcd, lcd->gram_height - 1);

    if (lcd->k->realize)
        lcd->k->realize(lcd, errp);
}

static void lcd_reset(DeviceState *dev) {
    LCDState *lcd = LCD(dev);
    lcd_drain_ram_queue(lcd);
    lcd_reset_internal_state(lcd);
}

static void lcd_class_init(ObjectClass *klass, const void *data) {
    SSITargetClass *k = SSI_TARGET_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, lcd_props);
    device_class_set_legacy_reset(dc, lcd_reset);
    dc->realize = lcd_realize;
    k->transfer = lcd_transfer;
    k->transfer_block = lcd_transfer_block;
    k->transfer_bytes = lcd_transfer_bytes;
}

static const TypeInfo lcd_type_info = {
    .name           = TYPE_LCD,
    .parent         = TYPE_DEVICE,
    .instance_init  = lcd_init,
    .instance_size  = sizeof(LCDState),
    .abstract       = true,
    .class_size     = sizeof(LCDClass),
    .class_init     = lcd_class_init,
    .interfaces     = (const InterfaceInfo[]) {
        { TYPE_SSI_TARGET },
        { NULL },
    },
};

static void lcd_register_types(void) {
    type_register_static(&lcd_type_info);
}

type_init(lcd_register_types)
