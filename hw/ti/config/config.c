/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/power/power-pin.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_CONFIG "ti-config"
OBJECT_DECLARE_SIMPLE_TYPE(TiConfig, TI_CONFIG)

#define CONFIG_UARTS 3
#define CONFIG_REGS_COUNT ((CONFIG_MOD_CONF_CTRL_0 / 4) + 1)
#define CONFIG_PAD_MUX_WIDTH 3
/* SPRU671 section 14.2: the registers from FUNC_MUX_CTRL_3 on act only in native mode. */
#define CONFIG_NATIVE_REGS_START CONFIG_FUNC_MUX_CTRL_3

struct TiConfig {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *uart_12m[CONFIG_UARTS];
    Clock *uart_48m;
    Clock *uart_ck[CONFIG_UARTS];
    qemu_irq uart_dpll_req[CONFIG_UARTS];
    qemu_irq mmc_dpll_req;
    qemu_irq usb_vbus;
    PowerInput dvdd2;
    bool is_gpio0_vbus;
    /* SPRS197D Table 3-38: every register resets to 0. */
    uint32_t regs[CONFIG_REGS_COUNT];

    /*
     * The pads of the multiplexed or pulled pins. A field is a bit index into the registers, -1 for none;
     * drive_modes are the multiplexer values that drive the pin, through a module output or low.
     */
    PinPad **pads;
    char **pad_names;
    uint32_t pad_names_count;
    int32_t *pad_mux;
    uint32_t pad_mux_count;
    int32_t *pad_pulldown;
    uint32_t pad_pulldown_count;
    uint32_t *pad_pull;
    uint32_t pad_pull_count;
    uint32_t *pad_drive_modes;
    uint32_t pad_drive_modes_count;
};

static const uint32_t config_uart_clock_modes[CONFIG_UARTS] = {
    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R,
    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R,
    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R,
};

static bool config_is_native(TiConfig *p) {
    uint32_t mode = p->regs[CONFIG_COMP_MODE_CTRL_0 / 4] & CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R;
    return mode == CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R_NATIVE_MODE;
}

/* The value of the register bits at bit index @bit; registers that need native mode read as reset. */
static uint32_t config_get_field(TiConfig *p, int bit, int width) {
    hwaddr offset = (bit / 32) * 4;

    if (offset >= CONFIG_NATIVE_REGS_START && !config_is_native(p))
        return 0;
    return extract32(p->regs[offset / 4], bit % 32, width);
}

static bool config_is_uart_48m(TiConfig *p, int uart) {
    return config_is_native(p) && (p->regs[CONFIG_MOD_CONF_CTRL_0 / 4] & config_uart_clock_modes[uart]);
}

/* SPRU671 Tables 95-98: a pulldown field enables the resistor of the pin at 0. */
static void config_update_pad(TiConfig *p, int pad) {
    int mode = p->pad_mux[pad] < 0 ? 0 : config_get_field(p, p->pad_mux[pad], CONFIG_PAD_MUX_WIDTH);
    bool is_pull_enabled = p->pad_pulldown[pad] < 0 || !config_get_field(p, p->pad_pulldown[pad], 1);
    PinPadSelection selection = {
        .input_alt = mode,
        .output_alt = mode,
        .output_enable = p->pad_drive_modes[pad] & BIT(mode),
        .pull = is_pull_enabled ? p->pad_pull[pad] : PIN_PAD_PULL_NONE,
    };

    pin_pad_select(p->pads[pad], &selection);
}

static void config_update_pads(TiConfig *p) {
    for (uint32_t i = 0; i < p->pad_names_count; i++)
        config_update_pad(p, i);
}

/* SPRU676 sections 2.1-2.3: CONF_MOD_UARTn_CLK_MODE_R selects the UART functional clock. */
static void config_update_uart_clocks(TiConfig *p) {
    for (int i = 0; i < CONFIG_UARTS; i++) {
        uint64_t hz = clock_get_hz(config_is_uart_48m(p, i) ? p->uart_48m : p->uart_12m[i]);

        if (clock_get_hz(p->uart_ck[i]) != hz)
            clock_update_hz(p->uart_ck[i], hz);
    }
}

/*
 * A UART requests the 48-MHz clock from the ULPD while it selects that clock; SPRU680 section 1.3:
 * CONF_MOD_MMC_SD_CLK_REQ_R requests it for the MMC/SD controller.
 */
static void config_update_dpll_requests(TiConfig *p) {
    uint32_t mod_conf = config_is_native(p) ? p->regs[CONFIG_MOD_CONF_CTRL_0 / 4] : 0;

    for (int i = 0; i < CONFIG_UARTS; i++)
        qemu_set_irq(p->uart_dpll_req[i], config_is_uart_48m(p, i));
    qemu_set_irq(p->mmc_dpll_req, mod_conf & CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MMC_SD_CLK_REQ_R);
}

/*
 * SPRU677 section 11.5 and Figure 35: VBUS_MODE selects VBUS_CTRL or the hardware detection, which
 * CONF_MOD_USB_W2FC_VBUS_MODE_R takes from GPIO0 or from the DVDD2 detection cell.
 */
static void config_update_usb_vbus(TiConfig *p) {
    uint32_t mux = p->regs[CONFIG_FUNC_MUX_CTRL_0 / 4];
    bool is_vbus;

    if (mux & CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE) {
        is_vbus = mux & CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL;
    } else if (config_is_native(p) &&
        (p->regs[CONFIG_MOD_CONF_CTRL_0 / 4] & CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R)) {
        is_vbus = power_input_is_on(&p->dvdd2);
    } else {
        is_vbus = p->is_gpio0_vbus;
    }
    qemu_set_irq(p->usb_vbus, is_vbus);
}

static uint64_t config_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiConfig *p = opaque;

    switch (addr) {
        case CONFIG_FUNC_MUX_CTRL_0 ... CONFIG_FUNC_MUX_CTRL_D:
        case CONFIG_PULL_DWN_CTRL_0 ... CONFIG_GATE_INH_CTRL_0:
        case CONFIG_VOLTAGE_CTRL_0:
        case CONFIG_TEST_DBG_CTRL_0:
        case CONFIG_MOD_CONF_CTRL_0:
            return p->regs[addr / 4];
        default:
            return 0;
    }
}

static void config_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiConfig *p = opaque;

    switch (addr) {
        case CONFIG_COMP_MODE_CTRL_0:
            p->regs[addr / 4] = value;
            config_update_pads(p);
            config_update_dpll_requests(p);
            config_update_uart_clocks(p);
            config_update_usb_vbus(p);
            break;
        case CONFIG_FUNC_MUX_CTRL_0:
            p->regs[addr / 4] = value;
            config_update_pads(p);
            config_update_usb_vbus(p);
            break;
        case CONFIG_FUNC_MUX_CTRL_1 ... CONFIG_FUNC_MUX_CTRL_2:
        case CONFIG_FUNC_MUX_CTRL_3 ... CONFIG_FUNC_MUX_CTRL_D:
        case CONFIG_PULL_DWN_CTRL_0 ... CONFIG_PULL_DWN_CTRL_3:
            p->regs[addr / 4] = value;
            config_update_pads(p);
            break;
        case CONFIG_GATE_INH_CTRL_0:
        case CONFIG_VOLTAGE_CTRL_0:
        case CONFIG_TEST_DBG_CTRL_0:
            p->regs[addr / 4] = value;
            break;
        case CONFIG_MOD_CONF_CTRL_0:
            p->regs[addr / 4] = value;
            config_update_dpll_requests(p);
            config_update_uart_clocks(p);
            config_update_usb_vbus(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps config_io_ops = {
    .read = config_io_read,
    .write = config_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void config_uart_clock_update(void *opaque, ClockEvent _event) {
    config_update_uart_clocks(opaque);
}

/* SPRS197D sections 5.1 and 5.2. */
static const PowerInputSpec config_dvdd2 = {
    .name = "DVDD2",
    .min_mv = 3000,
    .max_mv = 3600,
    .absolute_max_mv = 4000,
};

static void config_handle_dvdd2(PowerInput *input) {
    config_update_usb_vbus(container_of(input, TiConfig, dvdd2));
}

static void config_set_gpio0_vbus(void *opaque, int _n, int level) {
    TiConfig *p = opaque;

    p->is_gpio0_vbus = level;
    config_update_usb_vbus(p);
}

static void config_init(Object *obj) {
    TiConfig *p = TI_CONFIG(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &config_io_ops, p, TYPE_TI_CONFIG, CONFIG_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < CONFIG_UARTS; i++) {
        g_autofree char *input = g_strdup_printf("UART%d_12M", i + 1);
        g_autofree char *output = g_strdup_printf("UART%d_CK", i + 1);

        p->uart_12m[i] = qdev_init_clock_in(dev, input, config_uart_clock_update, p, ClockUpdate);
        p->uart_ck[i] = qdev_init_clock_out(dev, output);
    }
    p->uart_48m = qdev_init_clock_in(dev, "UART_48M", config_uart_clock_update, p, ClockUpdate);
    qdev_init_gpio_out_named(dev, p->uart_dpll_req, "UART_DPLL_REQ", CONFIG_UARTS);
    qdev_init_gpio_out_named(dev, &p->mmc_dpll_req, "MMC_DPLL_REQ", 1);
    qdev_init_gpio_out_named(dev, &p->usb_vbus, "USB_VBUS", 1);
    power_input_init(&p->dvdd2, dev, &config_dvdd2, config_handle_dvdd2);
    qdev_init_gpio_in_named(dev, config_set_gpio0_vbus, "GPIO0_VBUS", 1);
}

static void config_realize(DeviceState *dev, Error **errp) {
    TiConfig *p = TI_CONFIG(dev);
    uint32_t pads = p->pad_names_count;

    if (p->pad_mux_count != pads || p->pad_pulldown_count != pads || p->pad_pull_count != pads ||
        p->pad_drive_modes_count != pads) {
        error_setg(errp, "the pad properties of %s describe different pad counts", TYPE_TI_CONFIG);
        return;
    }
    p->pads = g_new(PinPad *, pads);
    for (uint32_t i = 0; i < pads; i++)
        p->pads[i] = pin_pad_new(OBJECT(dev), p->pad_names[i]);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_config_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

static void config_reset_hold(Object *obj, ResetType _type) {
    TiConfig *p = TI_CONFIG(obj);

    memset(p->regs, 0, sizeof(p->regs));
    config_update_pads(p);
    config_update_dpll_requests(p);
    config_update_uart_clocks(p);
    config_update_usb_vbus(p);
}

static const Property config_properties[] = {
    DEFINE_PROP_ARRAY("pad-names", TiConfig, pad_names_count, pad_names, qdev_prop_string, char *),
    DEFINE_PROP_ARRAY("pad-mux", TiConfig, pad_mux_count, pad_mux, qdev_prop_int32, int32_t),
    DEFINE_PROP_ARRAY("pad-pulldown", TiConfig, pad_pulldown_count, pad_pulldown, qdev_prop_int32, int32_t),
    DEFINE_PROP_ARRAY("pad-pull", TiConfig, pad_pull_count, pad_pull, qdev_prop_uint32, uint32_t),
    DEFINE_PROP_ARRAY("pad-drive-modes", TiConfig, pad_drive_modes_count, pad_drive_modes, qdev_prop_uint32, uint32_t),
};

static void config_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, config_properties);
    dc->realize = config_realize;
    RESETTABLE_CLASS(klass)->phases.hold = config_reset_hold;
}

static const TypeInfo config_types[] = {
    {
        .name = TYPE_TI_CONFIG,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiConfig),
        .instance_init = config_init,
        .class_init = config_class_init,
    },
};

DEFINE_TYPES(config_types)
