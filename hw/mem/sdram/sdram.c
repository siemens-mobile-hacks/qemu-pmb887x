/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/memory-bus.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qemu/module.h"

#define TYPE_SDRAM "sdram"
OBJECT_DECLARE_SIMPLE_TYPE(Sdram, SDRAM)

struct Sdram {
    SysBusDevice parent_obj;
    MemoryRegion ram;
    MemoryBusPort bus_port;
    uint32_t size;
};

static void sdram_realize(DeviceState *dev, Error **errp) {
    Sdram *s = SDRAM(dev);
    g_autofree char *name = qdev_get_human_name(dev);

    if (!memory_region_init_ram(&s->ram, OBJECT(dev), name, s->size, errp))
        return;
    memory_region_set_fetch_kind(&s->ram, MEMORY_FETCH_SDRAM);
}

static void sdram_init(Object *obj) {
    Sdram *s = SDRAM(obj);
    static const char *const data_lines[] = {
        "DQ0", "DQ1", "DQ2", "DQ3", "DQ4", "DQ5", "DQ6", "DQ7",
        "DQ8", "DQ9", "DQ10", "DQ11", "DQ12", "DQ13", "DQ14", "DQ15",
    };
    const MemoryBusPins pins = {
        .select = "CE",
        .write_enable = "WE",
        .data_lines = data_lines,
        .data_lines_count = ARRAY_SIZE(data_lines),
    };

    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->ram);
    memory_bus_port_init(&s->bus_port, DEVICE(obj), "BUS", &s->ram, &pins);
}

static const Property sdram_properties[] = {
    DEFINE_PROP_UINT32("size", Sdram, size, 0),
};

static void sdram_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, sdram_properties);
    dc->realize = sdram_realize;
}

static const TypeInfo sdram_info = {
    .name = TYPE_SDRAM,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Sdram),
    .instance_init = sdram_init,
    .class_init = sdram_class_init,
};

static void sdram_register_types(void) {
    type_register_static(&sdram_info);
}

type_init(sdram_register_types)
