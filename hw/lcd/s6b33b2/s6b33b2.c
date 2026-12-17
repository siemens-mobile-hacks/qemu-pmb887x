/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/log.h"
#include "hw/lcd/lcd.h"
#include "regs.h"

#define TYPE_S6B33B2 "s6b33b2"
OBJECT_DECLARE_SIMPLE_TYPE(S6B33B2State, S6B33B2)

#define S6B33B2_ADDRESSING_MODE_RESET \
    (S6B33B2_ADDRESSING_MODE_DSG | S6B33B2_ADDRESSING_MODE_SGF | S6B33B2_ADDRESSING_MODE_SGP_PIXEL_2 | \
    S6B33B2_ADDRESSING_MODE_SGM)

static const LCDGeometry S6B33B2_GEOMETRY = {
    .width = 132,
    .height = 162,
    .gram_width = 132,
    .gram_height = 162,
};

struct S6B33B2State {
    LCDState parent;
    uint8_t driver_output_mode;
    uint8_t addressing_mode;
    uint8_t entry_mode;
};

static void s6b33b2_update_state(LCDState *lcd) {
    S6B33B2State *s = S6B33B2(lcd);
    uint32_t gsm = (s->addressing_mode & S6B33B2_ADDRESSING_MODE_GSM) >> S6B33B2_ADDRESSING_MODE_GSM_SHIFT;
    bool is_x_counter = s->entry_mode & S6B33B2_ENTRY_MODE_X_Y;

    if (gsm != 0)
        qemu_log_mask(LOG_UNIMP, "s6b33b2: gray scale mode %u is not implemented\n", gsm);
    if (s->entry_mode & S6B33B2_ENTRY_MODE_MDI)
        qemu_log_mask(LOG_UNIMP, "s6b33b2: memory data inversion is not implemented\n");

    lcd_set_addr_mode(lcd, is_x_counter ? LCD_AM_VERTICAL : LCD_AM_HORIZONTAL, LCD_AC_INC, LCD_AC_INC);
    lcd_set_pixel_format(lcd, LCD_PIXEL_FORMAT_RGB565);
    lcd_set_output_bgr(lcd, s->driver_output_mode & S6B33B2_DRIVER_OUTPUT_MODE_SWP);
    lcd_set_transform(lcd, s->driver_output_mode & S6B33B2_DRIVER_OUTPUT_MODE_SDIR, false);
}

static int s6b33b2_on_cmd(LCDState *_lcd, uint32_t cmd) {
    switch (cmd) {
        case S6B33B2_OSCILLATION_MODE:
        case S6B33B2_DRIVER_OUTPUT_MODE:
        case S6B33B2_DCDC_SELECT:
        case S6B33B2_BIAS:
        case S6B33B2_DCDC_CLOCK_DIVISION:
        case S6B33B2_DCDC_AMP_ONOFF:
        case S6B33B2_TEMPERATURE_COMPENSATION:
        case S6B33B2_CONTRAST_CONTROL_1:
        case S6B33B2_CONTRAST_CONTROL_2:
        case S6B33B2_ADDRESSING_MODE:
        case S6B33B2_ROW_VECTOR_MODE:
        case S6B33B2_N_BLOCK_INVERSION:
        case S6B33B2_FRAME_FREQUENCY:
        case S6B33B2_ENTRY_MODE:
        case S6B33B2_RAM_SKIP_AREA:
        case S6B33B2_SPECIFIED_DISPLAY_PATTERN:
        case S6B33B2_PARTIAL_DISPLAY_MODE:
        case S6B33B2_PARTIAL_DISPLAY_START_LINE:
        case S6B33B2_PARTIAL_DISPLAY_END_LINE:
        case S6B33B2_SCROLL_START_LINE:
        case S6B33B2_OFFSET_VOLUME:
        case S6B33B2_TEST_MODE_1:
        case S6B33B2_TEST_MODE_2:
        case S6B33B2_TEST_MODE_3:
        case S6B33B2_TEST_MODE_4:
        case S6B33B2_TEST_MODE_5:
        case S6B33B2_TEST_MODE_6:
            return 1;
        case S6B33B2_X_ADDRESS_AREA:
        case S6B33B2_Y_ADDRESS_AREA:
        case S6B33B2_SET_DISPLAY_DATA_LENGTH:
            return 2;
        case S6B33B2_AREA_SCROLL_MODE:
            return 4;
        default:
            return 0;
    }
}

static void s6b33b2_on_cmd_with_params(LCDState *lcd, uint32_t cmd, const uint32_t *params, uint32_t params_n) {
    S6B33B2State *s = S6B33B2(lcd);
    uint32_t value = 0;

    for (uint32_t i = 0; i < params_n; i++)
        value = (value << 8) | params[i];
    DEBUG_IO_WRITE(&lcd->dbg, cmd, params_n, value);

    /* The chip's X address runs along the COM lines (the core's y), its Y address along the SEG columns. */
    switch (cmd) {
        case S6B33B2_DRIVER_OUTPUT_MODE:
            s->driver_output_mode = params[0];
            s6b33b2_update_state(lcd);
            break;
        case S6B33B2_ADDRESSING_MODE:
            s->addressing_mode = params[0];
            s6b33b2_update_state(lcd);
            break;
        case S6B33B2_ENTRY_MODE:
            s->entry_mode = params[0];
            s6b33b2_update_state(lcd);
            break;
        case S6B33B2_X_ADDRESS_AREA:
            lcd_set_window_y1(lcd, params[0]);
            lcd_set_window_y2(lcd, params[1]);
            lcd_set_y(lcd, params[0]);
            break;
        case S6B33B2_Y_ADDRESS_AREA:
            lcd_set_window_x1(lcd, params[0]);
            lcd_set_window_x2(lcd, params[1]);
            lcd_set_x(lcd, params[0]);
            break;
        case S6B33B2_RAM_SKIP_AREA:
            if (params[0] & S6B33B2_RAM_SKIP_AREA_RSK)
                qemu_log_mask(LOG_UNIMP, "s6b33b2: RAM skip area is not implemented\n");
            break;
    }
}

static void s6b33b2_reset(LCDState *lcd) {
    S6B33B2State *s = S6B33B2(lcd);

    s->driver_output_mode = 0;
    s->addressing_mode = S6B33B2_ADDRESSING_MODE_RESET;
    s->entry_mode = 0;
    s6b33b2_update_state(lcd);

    lcd_set_window_x1(lcd, 0);
    lcd_set_window_x2(lcd, lcd->gram_width - 1);
    lcd_set_window_y1(lcd, 0);
    lcd_set_window_y2(lcd, lcd->gram_height - 1);
    lcd_set_x(lcd, 0);
    lcd_set_y(lcd, 0);
}

static void s6b33b2_class_init(ObjectClass *oc, const void *_data) {
    LCDClass *k = LCD_CLASS(oc);

    k->geometry = &S6B33B2_GEOMETRY;
    k->debug_regs = &s6b33b2_debug_regs;
    k->cmd_width = 1;
    k->param_width = 1;
    k->direct_data_write = true;
    k->on_cmd = s6b33b2_on_cmd;
    k->on_cmd_with_params = s6b33b2_on_cmd_with_params;
    k->reset = s6b33b2_reset;
}

static const TypeInfo s6b33b2_info = {
    .name = TYPE_S6B33B2,
    .parent = TYPE_LCD,
    .instance_size = sizeof(S6B33B2State),
    .class_init = s6b33b2_class_init,
};

static void s6b33b2_register_types(void) {
    type_register_static(&s6b33b2_info);
}

type_init(s6b33b2_register_types)
