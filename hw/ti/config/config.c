/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_CONFIG "ti-config"
OBJECT_DECLARE_SIMPLE_TYPE(TiConfig, TI_CONFIG)

#define CONFIG_UARTS 3
#define CONFIG_REGS_COUNT ((CONFIG_MOD_CONF_CTRL_0 / 4) + 1)

struct TiConfig {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *uart_12m[CONFIG_UARTS];
    Clock *uart_48m;
    Clock *uart_ck[CONFIG_UARTS];
    qemu_irq uart_dpll_req[CONFIG_UARTS];
    /* SPRS197D Table 3-38: every register resets to 0. */
    uint32_t regs[CONFIG_REGS_COUNT];
};

static const uint32_t config_uart_clock_modes[CONFIG_UARTS] = {
    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R,
    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R,
    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R,
};

static bool config_is_uart_48m(TiConfig *p, int uart) {
    return p->regs[CONFIG_MOD_CONF_CTRL_0 / 4] & config_uart_clock_modes[uart];
}

/* SPRU676 sections 2.1-2.3: CONF_MOD_UARTn_CLK_MODE_R selects the UART functional clock. */
static void config_update_uart_clocks(TiConfig *p) {
    for (int i = 0; i < CONFIG_UARTS; i++) {
        uint64_t hz = clock_get_hz(config_is_uart_48m(p, i) ? p->uart_48m : p->uart_12m[i]);

        if (clock_get_hz(p->uart_ck[i]) != hz)
            clock_update_hz(p->uart_ck[i], hz);
    }
}

/* A UART requests the 48-MHz clock from the ULPD while it selects that clock. */
static void config_update_uart_requests(TiConfig *p) {
    for (int i = 0; i < CONFIG_UARTS; i++)
        qemu_set_irq(p->uart_dpll_req[i], config_is_uart_48m(p, i));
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
        case CONFIG_FUNC_MUX_CTRL_0 ... CONFIG_FUNC_MUX_CTRL_D:
        case CONFIG_PULL_DWN_CTRL_0 ... CONFIG_GATE_INH_CTRL_0:
        case CONFIG_VOLTAGE_CTRL_0:
        case CONFIG_TEST_DBG_CTRL_0:
            p->regs[addr / 4] = value;
            break;
        case CONFIG_MOD_CONF_CTRL_0:
            p->regs[addr / 4] = value;
            config_update_uart_requests(p);
            config_update_uart_clocks(p);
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
}

static void config_realize(DeviceState *dev, Error **_errp) {
    TiConfig *p = TI_CONFIG(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_config_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

static void config_reset_hold(Object *obj, ResetType _type) {
    TiConfig *p = TI_CONFIG(obj);

    memset(p->regs, 0, sizeof(p->regs));
    config_update_uart_requests(p);
    config_update_uart_clocks(p);
}

static void config_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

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
