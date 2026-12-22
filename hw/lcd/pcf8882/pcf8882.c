/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Philips PCF8882 (TFT, 132x176) */
#include "qemu/osdep.h"
#include "qapi/error.h"

#include "hw/core/qdev-properties.h"
#include "hw/lcd/lcd.h"
#include "regs.h"

#define TYPE_PCF8882 "pcf8882"
OBJECT_DECLARE_SIMPLE_TYPE(PCF8882State, PCF8882)

#define PCF8882_REGISTER_COUNT 0x100
#define PCF8882_MAX_PARAMS 4
#define PCF8882_READ_COMPONENTS 3

static const LCDGeometry PCF8882_GEOMETRY = {
    .width = 132,
    .height = 176,
};

struct PCF8882State {
    LCDState parent;
    uint8_t registers[PCF8882_REGISTER_COUNT][PCF8882_MAX_PARAMS];
    uint32_t id;
    bool has_vertical_write;
    bool is_awake;
    bool is_display_on;
    uint8_t read_command;
    uint32_t read_index;
    uint32_t read_pixel;
};

/* MX and MY mirror the addresses, so a window counts down from its mirrored start. */
static void pcf8882_update_window(LCDState *lcd) {
    PCF8882State *p = PCF8882(lcd);
    uint8_t madctl = p->registers[PCF8882_MADCTL][0];
    uint32_t x_last = lcd->gram_width - 1;
    uint32_t y_last = lcd->gram_height - 1;
    uint32_t x_start = MIN(p->registers[PCF8882_CASET][0], x_last);
    uint32_t x_end = MIN(p->registers[PCF8882_CASET][1], x_last);
    uint32_t y_start = MIN(p->registers[PCF8882_PASET][0], y_last);
    uint32_t y_end = MIN(p->registers[PCF8882_PASET][1], y_last);

    if (madctl & PCF8882_MADCTL_MX) {
        lcd_set_window_x1(lcd, x_last - x_end);
        lcd_set_window_x2(lcd, x_last - x_start);
        lcd_set_x(lcd, x_last - x_start);
    } else {
        lcd_set_window_x1(lcd, x_start);
        lcd_set_window_x2(lcd, x_end);
        lcd_set_x(lcd, x_start);
    }

    if (madctl & PCF8882_MADCTL_MY) {
        lcd_set_window_y1(lcd, y_last - y_end);
        lcd_set_window_y2(lcd, y_last - y_start);
        lcd_set_y(lcd, y_last - y_start);
    } else {
        lcd_set_window_y1(lcd, y_start);
        lcd_set_window_y2(lcd, y_end);
        lcd_set_y(lcd, y_start);
    }
}

static void pcf8882_update_state(LCDState *lcd) {
    PCF8882State *p = PCF8882(lcd);
    uint8_t madctl = p->registers[PCF8882_MADCTL][0];
    uint8_t colmod = p->registers[PCF8882_COLMOD][0] & PCF8882_COLMOD_P;
    bool is_vertical = p->has_vertical_write && (madctl & PCF8882_MADCTL_V);
    LCDPixelFormat pixel_format;

    switch (colmod) {
        case PCF8882_COLMOD_P_PIXEL_16_BIT:
            pixel_format = LCD_PIXEL_FORMAT_RGB565;
            break;
        case PCF8882_COLMOD_P_PIXEL_18_BIT:
            pixel_format = LCD_PIXEL_FORMAT_RGB666_X6_X6_X6;
            break;
        default:
            DEBUG_GUEST_ERROR(&lcd->dbg, "invalid color mode: %02X, using RGB565\n", colmod);
            pixel_format = LCD_PIXEL_FORMAT_RGB565;
            break;
    }

    lcd_set_addr_mode(
        lcd,
        is_vertical ? LCD_AM_VERTICAL : LCD_AM_HORIZONTAL,
        madctl & PCF8882_MADCTL_MX ? LCD_AC_DEC : LCD_AC_INC,
        madctl & PCF8882_MADCTL_MY ? LCD_AC_DEC : LCD_AC_INC
    );
    lcd_set_pixel_format(lcd, pixel_format);
    lcd_set_output_bgr(lcd, (madctl & PCF8882_MADCTL_RGB) != 0);
    lcd_set_transform(lcd, false, false);
    pcf8882_update_window(lcd);
}

/* RAMRD sends one dummy byte, then 6-bit red, green and blue in D5..D0 of a byte each. */
static uint8_t pcf8882_read_ram(PCF8882State *p) {
    if (p->read_index == 0)
        return 0;

    uint32_t component = (p->read_index - 1) % PCF8882_READ_COMPONENTS;
    if (component == 0)
        p->read_pixel = lcd_read_gram_pixel(LCD(p));
    uint8_t value = extract32(p->read_pixel, (PCF8882_READ_COMPONENTS - 1 - component) * 8, 8);
    return value >> 2;
}

static uint32_t pcf8882_get_status(PCF8882State *p) {
    uint32_t pixel_format = p->registers[PCF8882_COLMOD][0] & PCF8882_COLMOD_P;
    uint32_t status = pixel_format << PCF8882_RDDST_PIXEL_FORMAT_SHIFT;

    status |= p->is_awake ? PCF8882_RDDST_SLEEP_OUT : 0;
    status |= p->is_display_on ? PCF8882_RDDST_DISPLAY_ON : 0;
    return status;
}

/* RDDST sends one dummy byte, then the status from bits 31..24 on. */
static uint8_t pcf8882_read_status(PCF8882State *p) {
    if (p->read_index == 0 || p->read_index > sizeof(uint32_t))
        return 0;
    return extract32(pcf8882_get_status(p), (sizeof(uint32_t) - p->read_index) * 8, 8);
}

static uint32_t pcf8882_on_read(LCDState *lcd, uint32_t _index) {
    PCF8882State *p = PCF8882(lcd);
    uint8_t value = 0;

    switch (p->read_command) {
        case PCF8882_RAMRD:
            value = pcf8882_read_ram(p);
            break;
        case PCF8882_RDDST:
            value = pcf8882_read_status(p);
            break;
        case PCF8882_RDID1:
            value = extract32(p->id, 16, 8);
            break;
        case PCF8882_RDID2:
            value = extract32(p->id, 8, 8);
            break;
        case PCF8882_RDID3:
            value = extract32(p->id, 0, 8);
            break;
    }
    p->read_index++;
    return value;
}

static int pcf8882_on_cmd(LCDState *lcd, uint32_t command) {
    PCF8882State *p = PCF8882(lcd);
    int params_n;

    p->read_command = command;
    p->read_index = 0;
    switch (command) {
        case PCF8882_RAMWR:
            pcf8882_update_window(lcd);
            lcd_set_ram_mode(lcd, true);
            params_n = 0;
            break;

        case PCF8882_RAMRD:
            pcf8882_update_window(lcd);
            params_n = 0;
            break;

        case PCF8882_GAMSET:
        case PCF8882_MADCTL:
        case PCF8882_COLMOD:
            params_n = 1;
            break;

        case PCF8882_CASET:
        case PCF8882_PASET:
        case PCF8882_PTLAR:
            params_n = 2;
            break;

        case PCF8882_VSCRDEF:
            params_n = 3;
            break;

        case PCF8882_SEP:
            params_n = 1;
            break;

        case PCF8882_SLPIN:
        case PCF8882_SLPOUT:
            p->is_awake = command == PCF8882_SLPOUT;
            params_n = 0;
            break;

        case PCF8882_DISPOFF:
        case PCF8882_DISPON:
            p->is_display_on = command == PCF8882_DISPON;
            params_n = 0;
            break;

        default:
            params_n = 0;
            break;
    }

    if (params_n == 0 && command != PCF8882_RAMWR)
        DEBUG_IO_WRITE(&lcd->dbg, command, 1, 0);
    return params_n;
}

static void pcf8882_on_cmd_with_params(LCDState *lcd, uint32_t command, const uint32_t *params, uint32_t params_n) {
    PCF8882State *p = PCF8882(lcd);
    uint32_t value = 0;

    g_assert(command < PCF8882_REGISTER_COUNT);
    g_assert(params_n <= PCF8882_MAX_PARAMS);

    for (uint32_t i = 0; i < params_n; i++)
        value = value << 8 | params[i];
    DEBUG_IO_WRITE(&lcd->dbg, command, params_n, value);

    for (uint32_t i = 0; i < params_n; i++)
        p->registers[command][i] = params[i];

    switch (command) {
        case PCF8882_MADCTL:
        case PCF8882_COLMOD:
            pcf8882_update_state(lcd);
            break;
        case PCF8882_CASET:
        case PCF8882_PASET:
            pcf8882_update_window(lcd);
            break;
    }
}

static void pcf8882_reset(LCDState *lcd) {
    PCF8882State *p = PCF8882(lcd);

    memset(p->registers, 0, sizeof(p->registers));
    p->read_command = PCF8882_NOP;
    p->read_index = 0;
    p->is_awake = false;
    p->is_display_on = false;
    p->registers[PCF8882_COLMOD][0] = PCF8882_COLMOD_P_PIXEL_18_BIT;
    p->registers[PCF8882_CASET][1] = lcd->gram_width - 1;
    p->registers[PCF8882_PASET][1] = lcd->gram_height - 1;
    pcf8882_update_state(lcd);
}

static void pcf8882_realize(LCDState *lcd, Error **_errp) {
    pcf8882_reset(lcd);
}

static const Property pcf8882_props[] = {
    DEFINE_PROP_UINT32("id", PCF8882State, id, 0),
    DEFINE_PROP_BOOL("has-vertical-write", PCF8882State, has_vertical_write, true),
};

static void pcf8882_class_init(ObjectClass *oc, const void *_data) {
    LCDClass *k = LCD_CLASS(oc);

    device_class_set_props(DEVICE_CLASS(oc), pcf8882_props);
    k->geometry = &PCF8882_GEOMETRY;
    k->debug_regs = &pcf8882_debug_regs;
    k->cmd_width = 1;
    k->param_width = 1;
    k->on_cmd = pcf8882_on_cmd;
    k->on_cmd_with_params = pcf8882_on_cmd_with_params;
    k->on_read = pcf8882_on_read;
    k->reset = pcf8882_reset;
    k->realize = pcf8882_realize;
}

static const TypeInfo pcf8882_info = {
    .name = TYPE_PCF8882,
    .parent = TYPE_LCD,
    .instance_size = sizeof(PCF8882State),
    .class_init = pcf8882_class_init,
};

static void pcf8882_register_types(void) {
    type_register_static(&pcf8882_info);
}
type_init(pcf8882_register_types)
