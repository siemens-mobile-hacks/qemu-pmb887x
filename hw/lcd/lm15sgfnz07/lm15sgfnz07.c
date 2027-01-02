/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "hw/lcd/lcd.h"
#include "regs.h"

#define TYPE_LM15SGFNZ07 "lm15sgfnz07"
OBJECT_DECLARE_SIMPLE_TYPE(LM15SGFNZ07State, LM15SGFNZ07)

#define BYTES_PER_PIXEL 2

/* Measured on the module: the RAM has 104 columns, the glass shows the columns 0-100 from right to left. */
static const LCDGeometry LM15SGFNZ07_GEOMETRY = {
    .width = 101,
    .height = 80,
    .gram_width = 104,
    .gram_height = 80,
};

struct LM15SGFNZ07State {
    LCDState parent;
    uint8_t bank;
    uint8_t x_address;
    uint8_t y_address;
    uint8_t window_end_x;
    uint8_t window_end_y;
    uint8_t display_control_1;
    uint8_t display_control_2;
    uint8_t increment_control;
    uint8_t power_control;
};

static uint32_t lm15sgfnz07_get_column(LCDState *lcd, uint8_t x_address) {
    uint32_t last_column = lcd->gram_width - 1;
    uint32_t column = MIN(x_address / BYTES_PER_PIXEL, last_column);
    return (LM15SGFNZ07(lcd)->display_control_2 & LM15SGFNZ07_DISPLAY_CONTROL_2_REF) ? last_column - column : column;
}

static void lm15sgfnz07_update_window(LCDState *lcd) {
    LM15SGFNZ07State *s = LM15SGFNZ07(lcd);
    bool is_window = s->increment_control & LM15SGFNZ07_INCREMENT_CONTROL_WIN;
    uint32_t start_column = lm15sgfnz07_get_column(lcd, is_window ? s->x_address : 0);
    uint32_t end_column = lm15sgfnz07_get_column(lcd, is_window ? s->window_end_x : UINT8_MAX);

    lcd_set_window_x1(lcd, MIN(start_column, end_column));
    lcd_set_window_x2(lcd, MAX(start_column, end_column));
    lcd_set_window_y1(lcd, is_window ? s->y_address : 0);
    lcd_set_window_y2(lcd, is_window ? s->window_end_y : UINT8_MAX);
}

static void lm15sgfnz07_set_x_address(LCDState *lcd, uint8_t x_address) {
    LM15SGFNZ07(lcd)->x_address = x_address;
    lm15sgfnz07_update_window(lcd);
    lcd_set_x(lcd, lm15sgfnz07_get_column(lcd, x_address));
}

static void lm15sgfnz07_set_y_address(LCDState *lcd, uint8_t y_address) {
    LM15SGFNZ07(lcd)->y_address = y_address;
    lm15sgfnz07_update_window(lcd);
    lcd_set_y(lcd, y_address);
}

static void lm15sgfnz07_update_output(LCDState *lcd) {
    LM15SGFNZ07State *s = LM15SGFNZ07(lcd);
    uint8_t power = s->power_control &
        (LM15SGFNZ07_POWER_CONTROL_AMPON | LM15SGFNZ07_POWER_CONTROL_HALT | LM15SGFNZ07_POWER_CONTROL_DCON);
    bool is_powered = power == (LM15SGFNZ07_POWER_CONTROL_AMPON | LM15SGFNZ07_POWER_CONTROL_DCON);

    if (!is_powered || !(s->display_control_1 & LM15SGFNZ07_DISPLAY_CONTROL_1_ON_OFF)) {
        lcd_set_output(lcd, LCD_OUTPUT_OFF);
    } else if (s->display_control_1 & LM15SGFNZ07_DISPLAY_CONTROL_1_ALLON) {
        lcd_set_output(lcd, LCD_OUTPUT_WHITE);
    } else {
        lcd_set_output(lcd, LCD_OUTPUT_PICTURE);
    }
}

static void lm15sgfnz07_set_display_control_2(LCDState *lcd, uint8_t value) {
    LM15SGFNZ07State *s = LM15SGFNZ07(lcd);
    bool is_reversed = value & LM15SGFNZ07_DISPLAY_CONTROL_2_REF;
    bool is_swapped = value & LM15SGFNZ07_DISPLAY_CONTROL_2_SWAP;

    if ((s->display_control_2 ^ value) & LM15SGFNZ07_DISPLAY_CONTROL_2_REF)
        lcd_set_x(lcd, lcd->gram_width - 1 - lcd->buffer_x);
    s->display_control_2 = value;

    lm15sgfnz07_update_window(lcd);
    lcd_set_addr_mode(lcd, LCD_AM_HORIZONTAL, is_reversed ? LCD_AC_DEC : LCD_AC_INC, LCD_AC_INC);
    lcd_set_output_bgr(lcd, is_reversed == is_swapped);
}

static void lm15sgfnz07_reset(LCDState *lcd) {
    LM15SGFNZ07State *s = LM15SGFNZ07(lcd);

    s->bank = 0;
    s->window_end_x = 0;
    s->window_end_y = 0;
    s->display_control_1 = 0;
    s->increment_control = 0;
    s->power_control = 0;

    lcd_set_pixel_format(lcd, LCD_PIXEL_FORMAT_RGB444_4_8);
    lcd_set_transform(lcd, true, false);
    lm15sgfnz07_set_display_control_2(lcd, 0);
    lm15sgfnz07_set_x_address(lcd, 0);
    lm15sgfnz07_set_y_address(lcd, 0);
    lm15sgfnz07_update_output(lcd);
}

static int lm15sgfnz07_on_cmd(LCDState *lcd, uint32_t cmd) {
    LM15SGFNZ07State *s = LM15SGFNZ07(lcd);
    uint32_t address = cmd >> 4;
    uint8_t value = cmd & 0xF;
    uint32_t reg = address == LM15SGFNZ07_RE_REGISTER ? address : (s->bank << 4) | address;

    DEBUG_IO_WRITE(&lcd->dbg, reg, 1, value);

    switch (reg) {
        case LM15SGFNZ07_RE_REGISTER:
            s->bank = value & LM15SGFNZ07_RE_REGISTER_RE;
            break;
        case LM15SGFNZ07_X_ADDRESS_LOWER:
            lm15sgfnz07_set_x_address(lcd, deposit32(s->x_address, 0, 4, value));
            break;
        case LM15SGFNZ07_X_ADDRESS_UPPER:
            lm15sgfnz07_set_x_address(lcd, deposit32(s->x_address, 4, 4, value));
            break;
        case LM15SGFNZ07_Y_ADDRESS_LOWER:
            lm15sgfnz07_set_y_address(lcd, deposit32(s->y_address, 0, 4, value));
            break;
        case LM15SGFNZ07_Y_ADDRESS_UPPER:
            lm15sgfnz07_set_y_address(lcd, deposit32(s->y_address, 4, 4, value));
            break;
        case LM15SGFNZ07_WINDOW_END_X_LOWER:
            s->window_end_x = deposit32(s->window_end_x, 0, 4, value);
            lm15sgfnz07_update_window(lcd);
            break;
        case LM15SGFNZ07_WINDOW_END_X_UPPER:
            s->window_end_x = deposit32(s->window_end_x, 4, 4, value);
            lm15sgfnz07_update_window(lcd);
            break;
        case LM15SGFNZ07_WINDOW_END_Y_LOWER:
            s->window_end_y = deposit32(s->window_end_y, 0, 4, value);
            lm15sgfnz07_update_window(lcd);
            break;
        case LM15SGFNZ07_WINDOW_END_Y_UPPER:
            s->window_end_y = deposit32(s->window_end_y, 4, 4, value);
            lm15sgfnz07_update_window(lcd);
            break;
        case LM15SGFNZ07_INCREMENT_CONTROL:
            s->increment_control = value;
            lm15sgfnz07_update_window(lcd);
            break;
        case LM15SGFNZ07_DISPLAY_CONTROL_1:
            s->display_control_1 = value;
            lm15sgfnz07_update_output(lcd);
            break;
        case LM15SGFNZ07_DISPLAY_CONTROL_2:
            lm15sgfnz07_set_display_control_2(lcd, value);
            break;
        case LM15SGFNZ07_POWER_CONTROL:
            if (value & LM15SGFNZ07_POWER_CONTROL_ACL) {
                lm15sgfnz07_reset(lcd);
            } else {
                s->power_control = value;
                lm15sgfnz07_update_output(lcd);
            }
            break;
    }
    return 0;
}

static void lm15sgfnz07_class_init(ObjectClass *oc, const void *_data) {
    LCDClass *k = LCD_CLASS(oc);

    k->geometry = &LM15SGFNZ07_GEOMETRY;
    k->debug_regs = &lm15sgfnz07_debug_regs;
    k->cmd_width = 1;
    k->param_width = 1;
    k->cd_polarity = true;
    k->direct_data_write = true;
    k->on_cmd = lm15sgfnz07_on_cmd;
    k->reset = lm15sgfnz07_reset;
}

static const TypeInfo lm15sgfnz07_info = {
    .name           = TYPE_LM15SGFNZ07,
    .parent         = TYPE_LCD,
    .instance_size  = sizeof(LM15SGFNZ07State),
    .class_init     = lm15sgfnz07_class_init,
};

static void lm15sgfnz07_register_types(void) {
    type_register_static(&lm15sgfnz07_info);
}
type_init(lm15sgfnz07_register_types)
