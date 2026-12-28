/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Epson S1D19000 series TFT controller, after the S1D19122 */
#include "qemu/osdep.h"
#include "hw/lcd/lcd.h"

#include "regs.h"

#define TYPE_S1D19XXX "s1d19xxx"
OBJECT_DECLARE_SIMPLE_TYPE(S1d19xxx, S1D19XXX)

#define S1D19XXX_WIDTH 240
#define S1D19XXX_HEIGHT 320
#define S1D19XXX_DUMMY_READ_BYTES 2
#define S1D19XXX_OSCILLATOR_FREQ 1000000
#define S1D19XXX_MIN_LINE_CLOCKS 33

#define S1D19XXX_DISCTL_PARAMS 19

typedef struct S1d19xxxRange S1d19xxxRange;

struct S1d19xxxRange {
    uint16_t start;
    uint16_t end;
};

struct S1d19xxx {
    LCDState parent_obj;
    S1d19xxxRange columns;
    S1d19xxxRange pages;
    uint8_t madctl;
    uint32_t line_clocks;
    uint32_t frame_lines;
    uint32_t display_lines;
    bool is_oscillator_running;
    bool is_tearing_output_enabled;
};

static const LCDGeometry S1D19XXX_GEOMETRY = {
    .width = S1D19XXX_WIDTH,
    .height = S1D19XXX_HEIGHT,
};

static const char *const S1D19XXX_DATA_LINES[] = {
    "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10", "D11", "D12", "D13", "D14", "D15",
};

static S1d19xxxRange s1d19xxx_get_axis_range(S1d19xxxRange addresses, uint16_t size, bool is_mirrored) {
    S1d19xxxRange range = {
        .start = MIN(addresses.start, size - 1),
        .end = MIN(addresses.end, size - 1),
    };

    if (!is_mirrored)
        return range;
    return (S1d19xxxRange) { size - 1 - range.end, size - 1 - range.start };
}

static void s1d19xxx_start_ram_access(LCDState *lcd) {
    S1d19xxx *p = S1D19XXX(lcd);
    bool is_vertical = p->madctl & S1D19XXX_MADCTL_VERTICAL;
    bool is_right_to_left = p->madctl & S1D19XXX_MADCTL_RIGHT_TO_LEFT;
    bool is_bottom_to_top = p->madctl & S1D19XXX_MADCTL_BOTTOM_TO_TOP;
    S1d19xxxRange x = s1d19xxx_get_axis_range(is_vertical ? p->pages : p->columns, S1D19XXX_WIDTH, is_right_to_left);
    S1d19xxxRange y = s1d19xxx_get_axis_range(is_vertical ? p->columns : p->pages, S1D19XXX_HEIGHT, is_bottom_to_top);

    lcd_set_addr_mode(
        lcd,
        is_vertical ? LCD_AM_VERTICAL : LCD_AM_HORIZONTAL,
        is_right_to_left ? LCD_AC_DEC : LCD_AC_INC,
        is_bottom_to_top ? LCD_AC_DEC : LCD_AC_INC
    );
    lcd_set_window_x1(lcd, x.start);
    lcd_set_window_x2(lcd, x.end);
    lcd_set_window_y1(lcd, y.start);
    lcd_set_window_y2(lcd, y.end);
    lcd_set_x(lcd, is_right_to_left ? x.end : x.start);
    lcd_set_y(lcd, is_bottom_to_top ? y.end : y.start);
    lcd_set_ram_mode(lcd, true);
}

static void s1d19xxx_set_madctl(LCDState *lcd, uint8_t madctl) {
    S1D19XXX(lcd)->madctl = madctl;
    lcd_set_output_bgr(lcd, madctl & S1D19XXX_MADCTL_BGR);
    lcd_set_transform(lcd, false, madctl & S1D19XXX_MADCTL_B0);
}

static void s1d19xxx_set_colmod(LCDState *lcd, uint8_t colmod) {
    switch (colmod & S1D19XXX_COLMOD_FORMAT) {
        case S1D19XXX_COLMOD_FORMAT_444:
            DEBUG_UNIMP(&lcd->dbg, "4096 color mode\n");
            break;
        case S1D19XXX_COLMOD_FORMAT_565:
            lcd_set_pixel_format(lcd, LCD_PIXEL_FORMAT_RGB565);
            break;
        case S1D19XXX_COLMOD_FORMAT_666:
            lcd_set_pixel_format(lcd, LCD_PIXEL_FORMAT_RGB666_6_6_6);
            break;
        case S1D19XXX_COLMOD_FORMAT_888:
            lcd_set_pixel_format(lcd, LCD_PIXEL_FORMAT_RGB888);
            break;
        default:
            DEBUG_GUEST_ERROR(&lcd->dbg, "invalid color mode: %02X\n", colmod);
            break;
    }
}

static void s1d19xxx_update_frame_sync(LCDState *lcd) {
    S1d19xxx *p = S1D19XXX(lcd);
    bool is_running = p->is_oscillator_running && p->is_tearing_output_enabled;

    if (!is_running) {
        lcd_set_frame_sync(lcd, 0, 0);
        return;
    }

    if (p->line_clocks < S1D19XXX_MIN_LINE_CLOCKS || p->frame_lines <= p->display_lines + 1) {
        DEBUG_GUEST_ERROR(&lcd->dbg, "invalid frame: %u clocks per line, %u lines, %u visible\n", p->line_clocks,
            p->frame_lines, p->display_lines);
        lcd_set_frame_sync(lcd, 0, 0);
        return;
    }

    int64_t line_ns = muldiv64(p->line_clocks, NANOSECONDS_PER_SECOND, S1D19XXX_OSCILLATOR_FREQ);
    uint32_t sync_lines = p->frame_lines - p->display_lines - 1;
    lcd_set_frame_sync(lcd, line_ns * p->frame_lines, line_ns * sync_lines);
}

static void s1d19xxx_reset(LCDState *lcd) {
    S1d19xxx *p = S1D19XXX(lcd);

    p->columns = (S1d19xxxRange) { 0, S1D19XXX_WIDTH - 1 };
    p->pages = (S1d19xxxRange) { 0, S1D19XXX_HEIGHT - 1 };
    p->line_clocks = 0;
    p->frame_lines = 0;
    p->display_lines = 0;
    p->is_oscillator_running = false;
    p->is_tearing_output_enabled = false;
    s1d19xxx_set_madctl(lcd, 0);
    s1d19xxx_set_colmod(lcd, S1D19XXX_COLMOD_FORMAT_888);
    s1d19xxx_update_frame_sync(lcd);
}

static int s1d19xxx_on_cmd(LCDState *lcd, uint32_t cmd) {
    S1d19xxx *p = S1D19XXX(lcd);

    DEBUG_IO_WRITE(&lcd->dbg, cmd, 1, 0);

    switch (cmd) {
        case S1D19XXX_SWRESET:
            s1d19xxx_reset(lcd);
            return 0;
        case S1D19XXX_SLPIN:
        case S1D19XXX_SLPOUT:
            p->is_oscillator_running = cmd == S1D19XXX_SLPOUT;
            s1d19xxx_update_frame_sync(lcd);
            return 0;
        case S1D19XXX_TEOFF:
            p->is_tearing_output_enabled = false;
            s1d19xxx_update_frame_sync(lcd);
            return 0;
        case S1D19XXX_RAMWR:
            s1d19xxx_start_ram_access(lcd);
            return 0;
        case S1D19XXX_RAMRD:
            s1d19xxx_start_ram_access(lcd);
            lcd->gram_read_dummy_bytes = S1D19XXX_DUMMY_READ_BYTES;
            return 0;
        case S1D19XXX_TEON:
        case S1D19XXX_MADCTL:
        case S1D19XXX_COLMOD:
            return 1;
        case S1D19XXX_DISCTL:
            return S1D19XXX_DISCTL_PARAMS;
        case S1D19XXX_CASET:
        case S1D19XXX_PASET:
            return 4;
        default:
            return -1;
    }
}

static S1d19xxxRange s1d19xxx_decode_range(const uint32_t *params) {
    return (S1d19xxxRange) {
        .start = ((params[0] & 1) << 8) | params[1],
        .end = ((params[2] & 1) << 8) | params[3],
    };
}

static void s1d19xxx_on_cmd_with_params(LCDState *lcd, uint32_t cmd, const uint32_t *params, uint32_t _params_n) {
    S1d19xxx *p = S1D19XXX(lcd);

    switch (cmd) {
        case S1D19XXX_CASET:
            p->columns = s1d19xxx_decode_range(params);
            break;
        case S1D19XXX_PASET:
            p->pages = s1d19xxx_decode_range(params);
            break;
        case S1D19XXX_TEON:
            if (params[0] & S1D19XXX_TEON_MODE)
                DEBUG_UNIMP(&lcd->dbg, "line pulses on the tearing-effect output\n");
            p->is_tearing_output_enabled = true;
            s1d19xxx_update_frame_sync(lcd);
            break;
        case S1D19XXX_DISCTL:
            p->line_clocks = params[0];
            p->frame_lines = (params[1] << 8) | params[2];
            p->display_lines = (params[3] << 8) | params[4];
            s1d19xxx_update_frame_sync(lcd);
            break;
        case S1D19XXX_MADCTL:
            s1d19xxx_set_madctl(lcd, params[0]);
            break;
        case S1D19XXX_COLMOD:
            s1d19xxx_set_colmod(lcd, params[0]);
            break;
    }
}

static void s1d19xxx_init(Object *obj) {
    lcd_init_frame_sync(LCD(obj), "TE");
}

static void s1d19xxx_realize(LCDState *lcd, Error **_errp) {
    s1d19xxx_reset(lcd);
}

static void s1d19xxx_class_init(ObjectClass *klass, const void *_data) {
    LCDClass *lc = LCD_CLASS(klass);

    lc->geometry = &S1D19XXX_GEOMETRY;
    lc->debug_regs = &s1d19xxx_debug_regs;
    lc->data_lines = S1D19XXX_DATA_LINES;
    lc->data_lines_count = ARRAY_SIZE(S1D19XXX_DATA_LINES);
    lc->cmd_width = 1;
    lc->param_width = 1;
    lc->on_cmd = s1d19xxx_on_cmd;
    lc->on_cmd_with_params = s1d19xxx_on_cmd_with_params;
    lc->reset = s1d19xxx_reset;
    lc->realize = s1d19xxx_realize;
}

static const TypeInfo s1d19xxx_types[] = {
    {
        .name = TYPE_S1D19XXX,
        .parent = TYPE_LCD,
        .instance_size = sizeof(S1d19xxx),
        .instance_init = s1d19xxx_init,
        .class_init = s1d19xxx_class_init,
    },
};

DEFINE_TYPES(s1d19xxx_types)
