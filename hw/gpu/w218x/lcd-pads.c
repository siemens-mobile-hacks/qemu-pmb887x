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
    LCD_PAD_LCDD17 = 17,
    LCD_PAD_DCLK = 18,
    LCD_PAD_SS = 19,
    LCD_PAD_LS = 20,
    LCD_PAD_GS = 21,
    LCD_PAD_GCLK = 22,
    LCD_PAD_GOE = 23,
    LCD_PAD_FRAME = 25,
};

/* Bits of LCD_PAD_IE and MMREG_478, which order the control pads differently. */
enum LcdPadInput {
    LCD_PAD_INPUT_LS = 18,
    LCD_PAD_INPUT_GS = 19,
    LCD_PAD_INPUT_SS = 20,
    LCD_PAD_INPUT_GOE = 21,
    LCD_PAD_INPUT_DCLK = 23,
    LCD_PAD_INPUT_GCLK = 24,
    LCD_PAD_INPUT_FRAME = 25,
};

/* Codes of CLIBYP.CLIBYP_PIN. */
enum BypassPin {
    BYPASS_PIN_MR = 0,
    BYPASS_PIN_GPIO2 = 1,
    BYPASS_PIN_GPIO18 = 2,
    BYPASS_PIN_GPIO19 = 3,
};

typedef struct ControlPad ControlPad;

struct ControlPad {
    enum LcdPad pad;
    enum LcdPadInput input;
    uint16_t control;
    uint32_t output_enable;
    uint32_t pull_down;
};

#define LCDD_PADS MAKE_64BIT_MASK(0, 18)
#define PANEL_LOW_DATA_PADS 0xFFu
#define PANEL_DATA_PADS (0xFFu << LCD_PAD_LCDD8)
#define CLI_CONTROL_PADS (BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_LS) | BIT(LCD_PAD_GS))
#define OWNED_CONTROL_PADS \
    (BIT(LCD_PAD_LCDD16) | BIT(LCD_PAD_LCDD17) | BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_GS) | BIT(LCD_PAD_GCLK))
/* The codes of the CLI_PAD_OWNER fields that hold their pads high. */
#define CONTROL_HIGH_OWNERS (BIT(1) | BIT(2) | BIT(3) | BIT(5) | BIT(6) | BIT(7))
#define LS_HIGH_OWNERS (BIT(3) | BIT(5) | BIT(6) | BIT(7))
#define DATA_HIGH_OWNERS (BIT(5) | BIT(6) | BIT(7))
#define BYPASS_SECONDARY_GPIO0 0x20
#define BYPASS_SECONDARY_GPIOS 20

/* REV has no input, and its output reaches no other device, so the model does not have the pad. */
static const ControlPad CONTROL_PADS[] = {
    {
        LCD_PAD_DCLK, LCD_PAD_INPUT_DCLK,
        W218X_GENLCD_CNTL1, W218X_GENLCD_CNTL1_DCLK_OE, W218X_GENLCD_CNTL1_DCLK_PD,
    },
    {
        LCD_PAD_SS, LCD_PAD_INPUT_SS,
        W218X_GENLCD_CNTL1, W218X_GENLCD_CNTL1_SS_OE, W218X_GENLCD_CNTL1_SS_PD,
    },
    {
        LCD_PAD_LS, LCD_PAD_INPUT_LS,
        W218X_GENLCD_CNTL1, W218X_GENLCD_CNTL1_LS_OE, W218X_GENLCD_CNTL1_LS_PD,
    },
    {
        LCD_PAD_GS, LCD_PAD_INPUT_GS,
        W218X_GENLCD_CNTL1, W218X_GENLCD_CNTL1_GS_OE, W218X_GENLCD_CNTL1_GS_PD,
    },
    {
        LCD_PAD_GCLK, LCD_PAD_INPUT_GCLK,
        W218X_GENLCD_CNTL2, W218X_GENLCD_CNTL2_GCLK_OE, W218X_GENLCD_CNTL2_GCLK_PD,
    },
    {
        LCD_PAD_GOE, LCD_PAD_INPUT_GOE,
        W218X_GENLCD_CNTL1, W218X_GENLCD_CNTL1_GOE_OE, W218X_GENLCD_CNTL1_GOE_PD,
    },
    {
        LCD_PAD_FRAME, LCD_PAD_INPUT_FRAME,
        W218X_GENLCD_CNTL1, W218X_GENLCD_CNTL1_FRAME_OE, W218X_GENLCD_CNTL1_FRAME_PD,
    },
};

static uint32_t lcd_pads_get_outputs(W218xState *s) {
    uint32_t outputs = s->mm[W218X_LCDD_CNTL2 / 4] & LCDD_PADS;

    for (size_t i = 0; i < ARRAY_SIZE(CONTROL_PADS); i++) {
        if (s->mm[CONTROL_PADS[i].control / 4] & CONTROL_PADS[i].output_enable)
            outputs |= BIT(CONTROL_PADS[i].pad);
    }
    return outputs;
}

static uint32_t lcd_pads_get_pull_downs(W218xState *s) {
    uint32_t pull_downs = s->mm[W218X_LCDD_CNTL1 / 4] & LCDD_PADS;

    for (size_t i = 0; i < ARRAY_SIZE(CONTROL_PADS); i++) {
        if (s->mm[CONTROL_PADS[i].control / 4] & CONTROL_PADS[i].pull_down)
            pull_downs |= BIT(CONTROL_PADS[i].pad);
    }
    return pull_downs;
}

static uint32_t lcd_pads_from_inputs(uint32_t inputs) {
    uint32_t pads = inputs & LCDD_PADS;

    for (size_t i = 0; i < ARRAY_SIZE(CONTROL_PADS); i++) {
        if (inputs & BIT(CONTROL_PADS[i].input))
            pads |= BIT(CONTROL_PADS[i].pad);
    }
    return pads;
}

static uint32_t lcd_pads_get_gpio_pads(W218xState *s) {
    bool is_gpio_only = (s->mm[W218X_LCD_PAD_OUT / 4] & W218X_LCD_PAD_OUT_GPIO_ALL) != 0;

    return is_gpio_only ? UINT32_MAX : s->mm[W218X_LCD_PAD_GPIO / 4];
}

static bool lcd_pads_are_cli_port(W218xState *s) {
    return (s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_EN_CLI) &&
        (s->mm[W218X_CLI_ACCESS_CNTL / 4] & W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT);
}

static bool lcd_pads_are_stream_port(W218xState *s) {
    return (s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_STREAM_EN) != 0;
}

/* The data pads of the idle CRTC are high. Measured on a W2182: with EN_CLI the first CLI port holds LCDD7:0 low. */
static uint32_t lcd_pads_get_crtc_levels(W218xState *s, const W218xCrtcSignals *signals) {
    bool has_cli = (s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_EN_CLI) != 0;
    uint32_t levels = has_cli ? (LCDD_PADS & ~PANEL_LOW_DATA_PADS) : LCDD_PADS;

    levels |= signals->dclk ? BIT(LCD_PAD_DCLK) : 0;
    levels |= signals->ss ? BIT(LCD_PAD_SS) : 0;
    levels |= signals->ls ? BIT(LCD_PAD_LS) : 0;
    levels |= signals->gs ? BIT(LCD_PAD_GS) : 0;
    levels |= signals->gclk ? BIT(LCD_PAD_GCLK) : 0;
    levels |= signals->goe ? BIT(LCD_PAD_GOE) : 0;
    levels |= signals->frame ? BIT(LCD_PAD_FRAME) : 0;
    return levels;
}

/* The levels of the block that drives the pads: CLI1, the TFT-CLI port or the CRTC. */
static uint32_t lcd_pads_get_port_levels(W218xState *s, const W218xCrtcSignals *signals) {
    bool is_cli_port = lcd_pads_are_cli_port(s);
    uint32_t levels = BIT(LCD_PAD_LCDD17) | BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_GS);

    if (!is_cli_port && !lcd_pads_are_stream_port(s))
        return lcd_pads_get_crtc_levels(s, signals);

    if (s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_RESET_CLI)
        levels |= BIT(LCD_PAD_LCDD16);
    if (!is_cli_port)
        levels |= BIT(LCD_PAD_SS) | BIT(LCD_PAD_GCLK);
    return levels;
}

static uint32_t lcd_pads_hold(uint32_t levels, uint32_t pads, uint32_t owner, uint32_t high_owners) {
    if (owner == 0)
        return levels;
    return (high_owners & BIT(owner)) ? (levels | pads) : (levels & ~pads);
}

static bool lcd_pads_have_owner(W218xState *s) {
    return (s->mm[W218X_CLI_PAD_OWNER / 4] & W218X_CLI_PAD_OWNER_ACTIVE) != 0;
}

/* Measured on a W2182: an owner code holds its pads at a fixed level, code 0 leaves them alone. */
static uint32_t lcd_pads_apply_owners(W218xState *s, uint32_t levels) {
    uint32_t owners = s->mm[W218X_CLI_PAD_OWNER / 4];
    uint32_t control = (owners & W218X_CLI_PAD_OWNER_CTRL_PADS) >> W218X_CLI_PAD_OWNER_CTRL_PADS_SHIFT;
    uint32_t low_data = (owners & W218X_CLI_PAD_OWNER_LCDD0_7) >> W218X_CLI_PAD_OWNER_LCDD0_7_SHIFT;
    uint32_t high_data = (owners & W218X_CLI_PAD_OWNER_LCDD8_15) >> W218X_CLI_PAD_OWNER_LCDD8_15_SHIFT;

    levels = lcd_pads_hold(levels, OWNED_CONTROL_PADS, control, CONTROL_HIGH_OWNERS);
    levels = lcd_pads_hold(levels, BIT(LCD_PAD_LS), control, LS_HIGH_OWNERS);
    levels = lcd_pads_hold(levels, PANEL_LOW_DATA_PADS, low_data, DATA_HIGH_OWNERS);
    return lcd_pads_hold(levels, PANEL_DATA_PADS, high_data, DATA_HIGH_OWNERS);
}

static uint32_t lcd_pads_get_driven_levels(W218xState *s, uint32_t port_levels) {
    uint32_t gpio_pads = lcd_pads_get_gpio_pads(s);
    uint32_t levels = (s->mm[W218X_LCD_PAD_OUT / 4] & gpio_pads) | (port_levels & ~gpio_pads);

    return lcd_pads_have_owner(s) ? lcd_pads_apply_owners(s, levels) : levels;
}

uint32_t w218x_lcd_pads_read(W218xState *s) {
    uint32_t outputs = lcd_pads_get_outputs(s);
    W218xCrtcSignals signals = w218x_crtc_get_signals(s);
    uint32_t port_levels = lcd_pads_get_port_levels(s, &signals);
    W218xBusSample sample;

    if (w218x_cli_sample_bus(s, &sample) || w218x_tft_cli_sample_bus(s, &sample)) {
        port_levels &= ~(CLI_CONTROL_PADS | PANEL_DATA_PADS);
        port_levels |= sample.is_image ? BIT(LCD_PAD_LS) : 0;
        port_levels |= sample.is_strobe_high ? BIT(LCD_PAD_GS) : 0;
        port_levels |= (uint32_t) sample.data << LCD_PAD_LCDD8;
    }

    uint32_t levels =
        (lcd_pads_get_driven_levels(s, port_levels) & outputs) | (s->lcd_pads.released_levels & ~outputs);
    return levels & lcd_pads_from_inputs(s->mm[W218X_LCD_PAD_IE / 4]);
}

static bool lcd_bypass_get_secondary_level(W218xState *s, uint32_t clibyp) {
    uint32_t pin = (clibyp & W218X_CLIBYP_CLIBYP_SEC_PIN) >> W218X_CLIBYP_CLIBYP_SEC_PIN_SHIFT;

    if ((clibyp & W218X_CLIBYP_CLIBYP_SEC_PIN) == W218X_CLIBYP_CLIBYP_SEC_PIN_AD2)
        return s->lcd_pads.ad2;
    if (pin >= BYPASS_SECONDARY_GPIO0 && pin < BYPASS_SECONDARY_GPIO0 + BYPASS_SECONDARY_GPIOS)
        return w218x_gpio_get_input(s, pin - BYPASS_SECONDARY_GPIO0);
    return false;
}

/* The board must pull MR down, so it has no line and reads low. */
static bool lcd_bypass_get_control_level(W218xState *s) {
    uint32_t clibyp = s->mm[W218X_CLIBYP / 4];

    if (clibyp & W218X_CLIBYP_CLIBYP_PIN_SELECT)
        return lcd_bypass_get_secondary_level(s, clibyp);

    switch ((clibyp & W218X_CLIBYP_CLIBYP_PIN) >> W218X_CLIBYP_CLIBYP_PIN_SHIFT) {
        case BYPASS_PIN_GPIO2:
            return w218x_gpio_get_input(s, 2);
        case BYPASS_PIN_GPIO18:
            return w218x_gpio_get_input(s, 18);
        case BYPASS_PIN_GPIO19:
            return w218x_gpio_get_input(s, 19);
        default:
            return false;
    }
}

bool w218x_lcd_is_bypassed(W218xState *s) {
    uint32_t clibyp = s->mm[W218X_CLIBYP / 4];
    bool active_level = (clibyp & W218X_CLIBYP_CLIBYP_PIN_POL) != 0;

    if (!(clibyp & W218X_CLIBYP_CLIBYP_ENABLE))
        return false;
    if (!(s->mm[W218X_HOST_IF_CNTL / 4] & W218X_HOST_IF_CNTL_DIF_BYPASS_DISCONNECT))
        return false;
    return lcd_bypass_get_control_level(s) == active_level;
}

/* The pads modelled here are the second port; the first one has no lines. */
static bool lcd_pads_are_bypassed(W218xState *s) {
    return (s->mm[W218X_CLIBYP / 4] & W218X_CLIBYP_CLIBYP_CLI_PORT_SELECT) && w218x_lcd_is_bypassed(s);
}

/* A clear bit turns the pull-up on. */
static uint32_t lcd_pads_get_pull_ups(W218xState *s) {
    return lcd_pads_from_inputs(~s->mm[W218X_MMREG_478 / 4]);
}

static uint32_t lcd_pads_get_pulled_low(W218xState *s) {
    return lcd_pads_get_pull_downs(s) & ~lcd_pads_get_pull_ups(s);
}

static uint32_t lcd_pads_get_pulled_high(W218xState *s) {
    return lcd_pads_get_pull_ups(s) & ~lcd_pads_get_pull_downs(s);
}

/* A released pad keeps its level without a pull resistor or with both. The net of a connected DCLK does it itself. */
static void lcd_pads_update_released_levels(W218xState *s, uint32_t levels, uint32_t outputs) {
    W218xLcdPads *pads = &s->lcd_pads;
    uint32_t own_pads = pads->dclk_out ? ~BIT(LCD_PAD_DCLK) : UINT32_MAX;
    uint32_t held = (pads->released_levels | lcd_pads_get_pulled_high(s)) & ~lcd_pads_get_pulled_low(s);
    uint32_t kept = (levels & outputs) | (held & ~outputs);

    pads->released_levels = (pads->released_levels & ~own_pads) | (kept & own_pads);
}

static void lcd_pad_drive(W218xState *s, qemu_irq line, uint32_t levels, uint32_t outputs, enum LcdPad pad) {
    int level = PIN_NET_RELEASED;

    if (outputs & BIT(pad)) {
        level = extract32(levels, pad, 1);
    } else if (lcd_pads_get_pulled_low(s) & BIT(pad)) {
        level = PIN_NET_WEAK_LOW;
    } else if (lcd_pads_get_pulled_high(s) & BIT(pad)) {
        level = PIN_NET_WEAK_HIGH;
    }
    qemu_set_irq(line, level);
}

static void lcd_pads_read_panel(W218xState *s) {
    uint32_t data = ssi_transfer(s->lcd_pads.cli_bus, 0) & 0xFF;

    s->lcd_pads.released_levels = (s->lcd_pads.released_levels & ~PANEL_DATA_PADS) | (data << LCD_PAD_LCDD8);
}

void w218x_lcd_pads_update(W218xState *s) {
    W218xLcdPads *pads = &s->lcd_pads;
    W218xCrtcSignals signals = w218x_crtc_get_idle_signals(s);
    uint32_t outputs = lcd_pads_get_outputs(s);
    uint32_t levels = lcd_pads_get_driven_levels(s, lcd_pads_get_port_levels(s, &signals));

    if (lcd_pads_are_bypassed(s)) {
        outputs |= BIT(LCD_PAD_DCLK) | BIT(LCD_PAD_LS);
        levels = deposit32(levels, LCD_PAD_DCLK, 1, pads->ad20);
        levels = deposit32(levels, LCD_PAD_LS, 1, pads->ad0);
    }

    uint32_t driven = levels & outputs;
    uint32_t rising = driven & ~pads->levels;
    uint32_t falling = pads->levels & ~levels & outputs;
    bool is_selected = (outputs & BIT(LCD_PAD_DCLK)) && !(levels & BIT(LCD_PAD_DCLK));

    pads->levels = driven;
    lcd_pads_update_released_levels(s, levels, outputs);
    lcd_pad_drive(s, pads->lcdd16_out, levels, outputs, LCD_PAD_LCDD16);
    lcd_pad_drive(s, pads->dclk_out, levels, outputs, LCD_PAD_DCLK);
    lcd_pad_drive(s, pads->ls_out, levels, outputs, LCD_PAD_LS);
    lcd_pad_drive(s, pads->gclk_out, levels, outputs, LCD_PAD_GCLK);
    lcd_pad_drive(s, pads->gs_out, levels, outputs, LCD_PAD_GS);

    if (is_selected && (rising & BIT(LCD_PAD_GS)))
        ssi_transfer(pads->cli_bus, (driven & PANEL_DATA_PADS) >> LCD_PAD_LCDD8);
    if (is_selected && (falling & BIT(LCD_PAD_GCLK)))
        lcd_pads_read_panel(s);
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
    if (lcd_pads_have_owner(s) || lcd_pads_are_bypassed(s))
        return;

    if (is_command)
        qemu_set_irq(s->lcd_pads.gclk_out, 1);
    qemu_set_irq(s->lcd_pads.ls_out, !is_command);
    qemu_set_irq(s->lcd_pads.dclk_out, 0);
    ssi_transfer_block(s->lcd_pads.cli_bus, bytes, NULL, count);
    w218x_lcd_pads_update(s);
}

static bool lcd_bypass_is_selected(W218xState *s) {
    return lcd_pads_are_bypassed(s) && !s->lcd_pads.ad20;
}

/* DIF is on DQ15:8; without DATA_BYTE_SWAP the panel gets DQ7:0 with every strobe. */
static bool lcd_bypass_passes_dif(W218xState *s) {
    return (s->mm[W218X_CLIBYP / 4] & W218X_CLIBYP_CLIBYP_DATA_BYTE_SWAP) != 0;
}

uint32_t w218x_lcd_bypass_transfer(SSITarget *target, uint32_t data) {
    W218xState *s = W218X(target);

    if (lcd_bypass_is_selected(s))
        ssi_transfer(s->lcd_pads.cli_bus, lcd_bypass_passes_dif(s) ? data : s->lcd_pads.host_low_data);
    return 0;
}

void w218x_lcd_bypass_transfer_block(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count) {
    W218xState *s = W218X(target);

    if (lcd_bypass_is_selected(s)) {
        if (lcd_bypass_passes_dif(s)) {
            ssi_transfer_block(s->lcd_pads.cli_bus, tx, NULL, count);
        } else {
            for (size_t i = 0; i < count; i++)
                ssi_transfer(s->lcd_pads.cli_bus, s->lcd_pads.host_low_data);
        }
    }
    if (rx)
        memset(rx, 0, count * sizeof(*rx));
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): D9. As in the word block handler,
 * the host's byte lane reaches the panel only with DATA_BYTE_SWAP. */
void w218x_lcd_bypass_transfer_bytes(SSITarget *target, const uint8_t *tx, size_t count) {
    W218xState *s = W218X(target);

    if (!lcd_bypass_is_selected(s))
        return;
    if (lcd_bypass_passes_dif(s)) {
        ssi_transfer_bytes(s->lcd_pads.cli_bus, tx, count);
    } else {
        for (size_t i = 0; i < count; i++)
            ssi_transfer(s->lcd_pads.cli_bus, s->lcd_pads.host_low_data);
    }
}
#endif

static void lcd_pads_handle_host_line(void *opaque, int _n, int level) {
    W218xBypassLine *line = opaque;
    W218xLcdPads *pads = &line->owner->lcd_pads;

    pads->host_low_data = deposit32(pads->host_low_data, line->index, 1, level != 0);
}

static void lcd_pads_handle_dclk(void *opaque, int _n, int level) {
    W218xLcdPads *pads = &W218X(opaque)->lcd_pads;

    pads->released_levels = deposit32(pads->released_levels, LCD_PAD_DCLK, 1, level != 0);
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

    for (int i = 0; i < W218X_PANEL_DATA_LINES; i++) {
        W218xBypassLine *line = &pads->host_lines[i];
        g_autofree char *name = g_strdup_printf("DQ%d", i);

        *line = (W218xBypassLine) { .owner = s, .index = i };
        qdev_init_gpio_in_named_with_opaque(dev, lcd_pads_handle_host_line, line, name, 1);
    }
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
