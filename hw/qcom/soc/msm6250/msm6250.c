/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "cpu.h"
#include "hw/core/base-soc.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "system/address-spaces.h"
#include "system/cpu-timers.h"
#include "system/debug-channel.h"
#include "system/reset.h"

#include "chip.h"

#define TYPE_MSM6250_SOC "msm6250"
#define TYPE_MSM6250_UNKNOWN "msm6250-unknown"

#define MSM6250_TCXO_HZ 19200000
#define MSM6250_GPIO_COUNT 99

OBJECT_DECLARE_SIMPLE_TYPE(Msm6250Soc, MSM6250_SOC)
OBJECT_DECLARE_SIMPLE_TYPE(Msm6250Unknown, MSM6250_UNKNOWN)

struct Msm6250Soc {
    BaseSoc parent_obj;
    ARMCPU *cpu;
    PinNetList *nets;
    MemoryRegion *sram;
    bool stop_on_exception;
};

struct Msm6250Unknown {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
};

static const char *const MSM6250_UARTS[] = { "UART1", "UART2", "UART3", NULL };

static void soc_init(Object *obj) {
    Msm6250Soc *p = MSM6250_SOC(obj);

    p->cpu = ARM_CPU(object_new(ARM_CPU_TYPE_NAME("arm926")));
    object_property_add_child(obj, "cpu", OBJECT(p->cpu));
    object_unref(OBJECT(p->cpu));

    p->nets = pin_net_list_new(obj, "nets");
    for (int i = 0; i < MSM6250_GPIO_COUNT; i++) {
        g_autofree char *name = g_strdup_printf("GPIO%d", i);
        pin_net_list_get(p->nets, name);
    }
}

static bool soc_init_memory(Msm6250Soc *p, Error **errp) {
    DeviceState *unknown = qdev_new(TYPE_MSM6250_UNKNOWN);
    unknown->id = g_strdup("UNKNOWN");
    object_property_add_child(OBJECT(p), "UNKNOWN", OBJECT(unknown));
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(unknown), errp))
        return false;
    MemoryRegion *unknown_mmio = sysbus_mmio_get_region(SYS_BUS_DEVICE(unknown), 0);
    memory_region_add_subregion_overlap(get_system_memory(), 0, unknown_mmio, -1000);

    p->sram = g_new0(MemoryRegion, msm6250_chip.sram_count);
    for (size_t i = 0; i < msm6250_chip.sram_count; i++) {
        const Msm6250ChipSram *sram = &msm6250_chip.sram[i];
        g_autofree char *name = g_strdup_printf("SRAM%zu", i);

        if (!memory_region_init_ram(&p->sram[i], OBJECT(p), name, sram->size, errp))
            return false;
        memory_region_add_subregion(get_system_memory(), sram->base, &p->sram[i]);
    }
    return true;
}

static void soc_cpu_reset(void *opaque) {
    Msm6250Soc *p = opaque;
    cpu_reset(CPU(p->cpu));
}

static bool soc_realize_cpu(Msm6250Soc *p, Error **errp) {
    Object *cpu = OBJECT(p->cpu);

    object_property_set_bool(cpu, "stop-on-exception", p->stop_on_exception, &error_abort);
    object_property_set_bool(cpu, "reset-hivecs", true, &error_abort);
    /*
     * With BOOT_MODE high the boot sequencer holds the ARM in reset until it has copied the boot code from the NAND
     * flash to the SRAM at 0xFFFF0000. The sequencer is not modelled, so nothing releases the ARM.
     */
    object_property_set_bool(cpu, "start-powered-off", true, &error_abort);
    if (!qdev_realize(DEVICE(p->cpu), NULL, errp))
        return false;
    cpu_clock_set_cpu_hz(MSM6250_TCXO_HZ);
    return true;
}

static void soc_realize(DeviceState *dev, Error **errp) {
    Msm6250Soc *p = MSM6250_SOC(dev);

    if (!soc_realize_cpu(p, errp))
        return;
    if (!soc_init_memory(p, errp))
        return;
    if (!pin_net_list_realize(p->nets, errp) || !pin_groups_resolve(p->nets, errp))
        return;
    qemu_register_reset(soc_cpu_reset, p);
}

static const Property soc_properties[] = {
    DEFINE_PROP_BOOL("stop-on-exception", Msm6250Soc, stop_on_exception, false),
};

static void soc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    BaseSocClass *sc = BASE_SOC_CLASS(klass);

    device_class_set_props(dc, soc_properties);
    dc->realize = soc_realize;
    sc->uarts = MSM6250_UARTS;
}

static uint64_t unknown_io_read(void *_opaque, hwaddr _addr, unsigned _size) {
    return 0;
}

static void unknown_io_write(void *_opaque, hwaddr _addr, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps unknown_io_ops = {
    .read = unknown_io_read,
    .write = unknown_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void unknown_init(Object *obj) {
    Msm6250Unknown *p = MSM6250_UNKNOWN(obj);

    memory_region_init_io(&p->mmio, obj, &unknown_io_ops, p, TYPE_MSM6250_UNKNOWN, 0x100000000);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
}

static void unknown_realize(DeviceState *dev, Error **_errp) {
    Msm6250Unknown *p = MSM6250_UNKNOWN(dev);

    debug_channel_init_device(&p->dbg, dev);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void unknown_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->realize = unknown_realize;
}

static const TypeInfo soc_types[] = {
    {
        .name = TYPE_MSM6250_SOC,
        .parent = TYPE_BASE_SOC,
        .instance_size = sizeof(Msm6250Soc),
        .instance_init = soc_init,
        .class_init = soc_class_init,
    },
    {
        .name = TYPE_MSM6250_UNKNOWN,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(Msm6250Unknown),
        .instance_init = unknown_init,
        .class_init = unknown_class_init,
    },
};

DEFINE_TYPES(soc_types)
