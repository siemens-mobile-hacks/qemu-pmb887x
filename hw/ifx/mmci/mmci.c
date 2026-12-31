/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/amba/pl180-mci.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/sd/sd-slot.h"
#include "qapi/error.h"
#include "system/debug-channel.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_MMCI "ifx-mmci"
OBJECT_DECLARE_SIMPLE_TYPE(IfxMmci, IFX_MMCI)

#define MMCI_ID_BASE 0xF041C000

struct IfxMmci {
    SysBusDevice parent_obj;
    MemoryRegion window;
    MemoryRegion mmio;
    MemoryRegion kernel_mmio;
    MemoryRegion kernel_off_mmio;
    DebugChannel dbg;
    uint32_t module_id;
    DeviceState *kernel;
    qemu_irq kernel_reset;
    IfxClc clc;
    Clock *mclk;
    qemu_irq gpio_dat0;
    qemu_irq gpio_dat1;
    qemu_irq gpio_dat2;
    qemu_irq gpio_dat3;
    qemu_irq gpio_cmd;
    qemu_irq gpio_clk;
};

static uint64_t mmci_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxMmci *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case MMCI_CLC:
            value = ifx_clc_get(&p->clc);
            break;
        case MMCI_ID:
            value = p->module_id;
            break;
    }

    return value;
}

static void mmci_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxMmci *p = opaque;

    switch (haddr) {
        case MMCI_CLC:
            ifx_clc_set(&p->clc, value);
            break;
    }
}

static const MemoryRegionOps mmci_io_ops = {
    .read = mmci_io_read,
    .write = mmci_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static uint64_t mmci_kernel_off_read(void *_opaque, hwaddr _haddr, unsigned _size) {
    return 0;
}

static MemTxResult mmci_kernel_off_write(
    void *opaque,
    hwaddr haddr,
    uint64_t value,
    unsigned _size,
    MemTxAttrs _attrs
) {
    IfxMmci *p = opaque;

    DEBUG_GUEST_ERROR(&p->dbg, "write of kernel %03"PRIX64" = %08"PRIX64" without the module clock\n", haddr, value);
    return MEMTX_DECODE_ERROR;
}

static const MemoryRegionOps mmci_kernel_off_ops = {
    .read = mmci_kernel_off_read,
    .write_with_attrs = mmci_kernel_off_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void mmci_gpio_input(void *_opaque, int _id, int _level) {
}

/*
 * Measured on the phone with the OSC, CLK32K and PHASE4 sources: CLC.RMC 4 and 5 divide the module clock
 * of the PL180 by 4 and 5, every other value from 1 to 12 divides it by 8.
 */
static uint32_t mmci_get_mclk_divider(uint32_t rmc) {
    return rmc == 4 || rmc == 5 ? rmc : 8;
}

static void mmci_clock_changed(void *opaque) {
    IfxMmci *p = opaque;
    uint32_t mclk_hz = 0;
    if (ifx_clc_get_hz(&p->clc) != 0)
        mclk_hz = ifx_clc_get_input_hz(&p->clc) / mmci_get_mclk_divider(ifx_clc_get_rmc(&p->clc));
    clock_update_hz(p->mclk, mclk_hz);
}

static void mmci_reset(DeviceState *dev);

static void mmci_handle_reset(void *opaque, int _line, int level) {
    IfxMmci *p = opaque;

    if (level)
        mmci_reset(DEVICE(p));
    qemu_set_irq(p->kernel_reset, level);
}

static void mmci_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxMmci *p = IFX_MMCI(obj);

    ifx_clc_init(&p->clc, dev);
    p->kernel = qdev_new(TYPE_PL180_MCI);
    object_property_add_child(obj, "kernel", OBJECT(p->kernel));
    object_unref(OBJECT(p->kernel));
    p->kernel_reset = qdev_get_gpio_in_named(p->kernel, "MODULE_RESET", 0);
    p->mclk = clock_new(obj, "mclk");
    qdev_connect_clock_in(p->kernel, "MCLK", p->mclk);

    MemoryRegion *kernel_mmio = sysbus_mmio_get_region(SYS_BUS_DEVICE(p->kernel), 0);
    uint64_t kernel_size = memory_region_size(kernel_mmio);
    memory_region_init(&p->window, obj, "ifx-mmci-window", MMCI_KERNEL_BASE + MMCI_KERNEL_SIZE);
    memory_region_init_io(&p->mmio, obj, &mmci_io_ops, p, "ifx-mmci", MMCI_IO_SIZE);
    memory_region_add_subregion(&p->window, 0, &p->mmio);
    memory_region_init_alias(&p->kernel_mmio, obj, "ifx-mmci-kernel", kernel_mmio, 0, kernel_size);
    memory_region_add_subregion_overlap(&p->window, MMCI_KERNEL_BASE, &p->kernel_mmio, 1);
    memory_region_init_io(&p->kernel_off_mmio, obj, &mmci_kernel_off_ops, p, "ifx-mmci-kernel-off", kernel_size);
    memory_region_add_subregion(&p->window, MMCI_KERNEL_BASE, &p->kernel_off_mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->window);

    qdev_init_gpio_in_named(dev, mmci_gpio_input, "DAT0", 1);
    qdev_init_gpio_in_named(dev, mmci_gpio_input, "DAT1", 1);
    qdev_init_gpio_in_named(dev, mmci_gpio_input, "DAT2", 1);
    qdev_init_gpio_in_named(dev, mmci_gpio_input, "DAT3", 1);
    qdev_init_gpio_in_named(dev, mmci_gpio_input, "CMD", 1);
    qdev_init_gpio_in_named(dev, mmci_gpio_input, "CLK", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_dat0, "DAT0", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_dat1, "DAT1", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_dat2, "DAT2", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_dat3, "DAT3", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cmd, "CMD", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_clk, "CLK", 1);
    qdev_init_gpio_in_named(dev, mmci_handle_reset, "MODULE_RESET", 1);
}

static void mmci_reset(DeviceState *dev) {
    IfxMmci *p = IFX_MMCI(dev);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    mmci_clock_changed(p);
}

static void mmci_realize(DeviceState *dev, Error **errp) {
    static const char *const card_lines[SD_PINS] = { "CLK", "CMD", "DAT0", "DAT1", "DAT2", "DAT3" };
    IfxMmci *p = IFX_MMCI(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == MMCI_ID_BASE);
    if (!sysbus_realize(SYS_BUS_DEVICE(p->kernel), errp))
        return;

    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_mmci_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->kernel_off_mmio, MMCI_KERNEL_BASE);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    ifx_clc_gate_mmio(&p->clc, &p->kernel_mmio);
    pin_group_add_bus(dev, "CARD", &sd_pin_protocol, card_lines, qdev_get_child_bus(p->kernel, "CARD"));

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    ifx_clc_set_callback(&p->clc, mmci_clock_changed, p);
}

static const Property mmci_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxMmci, module_id, MMCI_ID_BASE),
};

static void mmci_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, mmci_properties);
    device_class_set_legacy_reset(dc, mmci_reset);
    dc->realize = mmci_realize;
}

static const TypeInfo mmci_info = {
    .name = TYPE_IFX_MMCI,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IfxMmci),
    .instance_init = mmci_init,
    .class_init = mmci_class_init,
};

static void mmci_register_types(void) {
    type_register_static(&mmci_info);
}

type_init(mmci_register_types)
