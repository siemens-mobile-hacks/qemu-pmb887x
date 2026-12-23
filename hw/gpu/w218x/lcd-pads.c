/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "hw/core/irq.h"

#include "regs.h"
#include "w218x.h"

/* Bits of LCD_PAD_OUT and LCD_PAD_IN. */
enum LcdPad {
    LCD_PAD_LCDD8 = 8,
    LCD_PAD_LCDD16 = 16,
    LCD_PAD_DCLK = 18,
    LCD_PAD_SS = 19,
    LCD_PAD_LS = 20,
    LCD_PAD_GS = 21,
    LCD_PAD_GCLK = 22,
};

/* Bits of LCD_PAD_IE, which orders the control pads differently. */
enum LcdPadInput {
    LCD_PAD_INPUT_LS = 18,
    LCD_PAD_INPUT_GS = 19,
    LCD_PAD_INPUT_SS = 20,
    LCD_PAD_INPUT_DCLK = 23,
    LCD_PAD_INPUT_GCLK = 24,
};

#define LCDD_PADS MAKE_64BIT_MASK(0, 18)
#define PANEL_DATA_PADS (0xFFu << LCD_PAD_LCDD8)
#define CLI_CONTROL_PADS (BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_LS) | BIT(LCD_PAD_GS))

static uint32_t lcd_pads_get_outputs(W218xState *s) {
    uint32_t genlcd1 = s->mm[W218X_GENLCD_CNTL1 / 4];
    uint32_t genlcd2 = s->mm[W218X_GENLCD_CNTL2 / 4];
    uint32_t outputs = s->mm[W218X_LCDD_CNTL2 / 4] & LCDD_PADS;

    outputs |= (genlcd1 & W218X_GENLCD_CNTL1_DCLK_OE) ? BIT(LCD_PAD_DCLK) : 0;
    outputs |= (genlcd1 & W218X_GENLCD_CNTL1_SS_OE) ? BIT(LCD_PAD_SS) : 0;
    outputs |= (genlcd1 & W218X_GENLCD_CNTL1_LS_OE) ? BIT(LCD_PAD_LS) : 0;
    outputs |= (genlcd1 & W218X_GENLCD_CNTL1_GS_OE) ? BIT(LCD_PAD_GS) : 0;
    outputs |= (genlcd2 & W218X_GENLCD_CNTL2_GCLK_OE) ? BIT(LCD_PAD_GCLK) : 0;
    return outputs;
}

static uint32_t lcd_pads_get_enabled_inputs(W218xState *s) {
    uint32_t enables = s->mm[W218X_LCD_PAD_IE / 4];
    uint32_t inputs = enables & LCDD_PADS;

    inputs |= (enables & BIT(LCD_PAD_INPUT_DCLK)) ? BIT(LCD_PAD_DCLK) : 0;
    inputs |= (enables & BIT(LCD_PAD_INPUT_SS)) ? BIT(LCD_PAD_SS) : 0;
    inputs |= (enables & BIT(LCD_PAD_INPUT_LS)) ? BIT(LCD_PAD_LS) : 0;
    inputs |= (enables & BIT(LCD_PAD_INPUT_GS)) ? BIT(LCD_PAD_GS) : 0;
    inputs |= (enables & BIT(LCD_PAD_INPUT_GCLK)) ? BIT(LCD_PAD_GCLK) : 0;
    return inputs;
}

static uint32_t lcd_pads_get_gpio_pads(W218xState *s) {
    bool is_gpio_only = (s->mm[W218X_LCD_PAD_OUT / 4] & W218X_LCD_PAD_OUT_GPIO_ALL) != 0;

    return is_gpio_only ? UINT32_MAX : s->mm[W218X_LCD_PAD_GPIO / 4];
}

static uint32_t lcd_pads_get_cli_idle_levels(W218xState *s) {
    uint32_t levels = BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_GS);

    if (s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_RESET_CLI)
        levels |= BIT(LCD_PAD_LCDD16);
    return levels;
}

static uint32_t lcd_pads_get_driven_levels(W218xState *s, uint32_t cli_levels) {
    uint32_t gpio_pads = lcd_pads_get_gpio_pads(s);

    return (s->mm[W218X_LCD_PAD_OUT / 4] & gpio_pads) | (cli_levels & ~gpio_pads);
}

uint32_t w218x_lcd_pads_read(W218xState *s) {
    uint32_t outputs = lcd_pads_get_outputs(s);
    uint32_t external = (uint32_t) s->lcd_pads.panel_data << LCD_PAD_LCDD8;

    external |= s->lcd_pads.dclk_in ? BIT(LCD_PAD_DCLK) : 0;

    uint32_t cli_levels = lcd_pads_get_cli_idle_levels(s);
    uint8_t data;
    bool strobe;
    if (w218x_tft_cli_sample_bus(s, &data, &strobe)) {
        cli_levels &= ~CLI_CONTROL_PADS;
        cli_levels |= BIT(LCD_PAD_LS) | (strobe ? BIT(LCD_PAD_GS) : 0) | ((uint32_t) data << LCD_PAD_LCDD8);
    }

    uint32_t levels = (lcd_pads_get_driven_levels(s, cli_levels) & outputs) | (external & ~outputs);
    return levels & lcd_pads_get_enabled_inputs(s);
}

bool w218x_lcd_is_bypassed(W218xState *s) {
    uint32_t clibyp = s->mm[W218X_CLIBYP / 4];
    bool active_level = (clibyp & W218X_CLIBYP_CLIBYP_PIN_POL) != 0;
    bool is_ad2_selected = (clibyp & W218X_CLIBYP_CLIBYP_PIN_SELECT) &&
        (clibyp & W218X_CLIBYP_CLIBYP_SEC_PIN) == W218X_CLIBYP_CLIBYP_SEC_PIN_AD2;

    if (!(clibyp & W218X_CLIBYP_CLIBYP_ENABLE) || !is_ad2_selected)
        return false;
    if (!(s->mm[W218X_HOST_IF_CNTL / 4] & W218X_HOST_IF_CNTL_DIF_BYPASS_DISCONNECT))
        return false;
    return s->lcd_pads.ad2 == active_level;
}

static void lcd_pad_drive(qemu_irq pad, uint32_t levels, uint32_t outputs, enum LcdPad bit) {
    qemu_set_irq(pad, (outputs & BIT(bit)) ? extract32(levels, bit, 1) : PIN_NET_RELEASED);
}

void w218x_lcd_pads_update(W218xState *s) {
    W218xLcdPads *pads = &s->lcd_pads;
    uint32_t outputs = lcd_pads_get_outputs(s);
    uint32_t levels = lcd_pads_get_driven_levels(s, lcd_pads_get_cli_idle_levels(s));

    if (w218x_lcd_is_bypassed(s)) {
        outputs |= BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_LS);
        levels = deposit32(levels, LCD_PAD_DCLK, 1, pads->ad20);
        levels = deposit32(levels, LCD_PAD_LS, 1, pads->ad0);
    }

    uint32_t driven = levels & outputs;
    uint32_t rising = driven & ~pads->levels;
    uint32_t falling = pads->levels & ~levels & outputs;
    bool is_selected = (outputs & BIT(LCD_PAD_DCLK)) && !(levels & BIT(LCD_PAD_DCLK));

    pads->levels = driven;
    lcd_pad_drive(pads->lcdd16_out, levels, outputs, LCD_PAD_LCDD16);
    lcd_pad_drive(pads->dclk_out, levels, outputs, LCD_PAD_DCLK);
    lcd_pad_drive(pads->ls_out, levels, outputs, LCD_PAD_LS);
    lcd_pad_drive(pads->gclk_out, levels, outputs, LCD_PAD_GCLK);
    lcd_pad_drive(pads->gs_out, levels, outputs, LCD_PAD_GS);

    if (is_selected && (rising & BIT(LCD_PAD_GS)))
        ssi_transfer(pads->cli_bus, (driven & PANEL_DATA_PADS) >> LCD_PAD_LCDD8);
    if (is_selected && (falling & BIT(LCD_PAD_GCLK)))
        pads->panel_data = ssi_transfer(pads->cli_bus, 0);
}

/*
 * The panel select follows TFT_CLI_CNTL.CHIP_SELECT; only DCLK is modelled as a select pad.
 * The CLI core holds GCLK, the panel read strobe, low. Measured: panels take command bytes in this state.
 */
void w218x_lcd_pads_send(W218xState *s, bool is_command, const uint32_t *bytes, size_t count) {
    uint32_t cli_pads = lcd_pads_get_outputs(s) & ~lcd_pads_get_gpio_pads(s);
    uint32_t chip_select = s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_CHIP_SELECT;

    if ((cli_pads & CLI_CONTROL_PADS) != CLI_CONTROL_PADS || chip_select != W218X_TFT_CLI_CNTL_CHIP_SELECT_DCLK)
        return;
    if (w218x_lcd_is_bypassed(s))
        return;

    if (is_command)
        qemu_set_irq(s->lcd_pads.gclk_out, 1);
    qemu_set_irq(s->lcd_pads.ls_out, !is_command);
    qemu_set_irq(s->lcd_pads.dclk_out, 0);
    ssi_transfer_block(s->lcd_pads.cli_bus, bytes, NULL, count);
    w218x_lcd_pads_update(s);
}

static bool lcd_bypass_is_selected(W218xState *s) {
    return w218x_lcd_is_bypassed(s) && !s->lcd_pads.ad20;
}

uint32_t w218x_lcd_bypass_transfer(SSITarget *target, uint32_t data) {
    W218xState *s = W218X(target);

    if (lcd_bypass_is_selected(s))
        ssi_transfer(s->lcd_pads.cli_bus, data);
    return 0;
}

void w218x_lcd_bypass_transfer_block(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count) {
    W218xState *s = W218X(target);

    if (lcd_bypass_is_selected(s))
        ssi_transfer_block(s->lcd_pads.cli_bus, tx, NULL, count);
    if (rx)
        memset(rx, 0, count * sizeof(*rx));
}

static void lcd_pads_handle_dclk(void *opaque, int _n, int level) {
    W218X(opaque)->lcd_pads.dclk_in = level != 0;
}

static void lcd_pads_handle_ad0(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->lcd_pads.ad0 = level != 0;
    if (w218x_lcd_is_bypassed(s))
        w218x_lcd_pads_update(s);
}

static void lcd_pads_handle_ad2(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->lcd_pads.ad2 = level != 0;
    w218x_lcd_pads_update(s);
}

static void lcd_pads_handle_ad20(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->lcd_pads.ad20 = level != 0;
    if (w218x_lcd_is_bypassed(s))
        w218x_lcd_pads_update(s);
}

void w218x_lcd_pads_init(W218xState *s) {
    static const char *const host_lines[SSI_PARALLEL_PINS] = {
        [SSI_PARALLEL_PIN_TARGET_WR] = "WEB",
    };
    static const char *const cli_lines[SSI_PARALLEL_PINS] = {
        [SSI_PARALLEL_PIN_WR] = "GS",
        [SSI_PARALLEL_PIN_RD] = "GCLK",
    };
    W218xLcdPads *pads = &s->lcd_pads;
    DeviceState *dev = DEVICE(s);

    qdev_init_gpio_in_named(dev, lcd_pads_handle_ad0, "AD0", 1);
    qdev_init_gpio_in_named(dev, lcd_pads_handle_ad2, "AD2", 1);
    qdev_init_gpio_in_named(dev, lcd_pads_handle_ad20, "AD20", 1);
    ssi_target_port_init(&pads->host_port, dev, "BYPASS", SSI_TARGET(s));
    pin_group_add_port(dev, "BYPASS", &ssi_parallel_pin_protocol, host_lines, "BYPASS");

    qdev_init_gpio_in_named(dev, lcd_pads_handle_dclk, "DCLK", 1);
    qdev_init_gpio_out_named(dev, &pads->dclk_out, "DCLK", 1);
    qdev_init_gpio_out_named(dev, &pads->ls_out, "LS", 1);
    qdev_init_gpio_out_named(dev, &pads->gs_out, "GS", 1);
    qdev_init_gpio_out_named(dev, &pads->gclk_out, "GCLK", 1);
    qdev_init_gpio_out_named(dev, &pads->lcdd16_out, "LCDD16", 1);
    pads->cli_bus = ssi_create_bus(dev, "CLI");
    pin_group_add_bus(dev, "CLI", &ssi_parallel_pin_protocol, cli_lines, BUS(pads->cli_bus));
}
