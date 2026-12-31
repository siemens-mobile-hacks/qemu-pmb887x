/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/memory-bus.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/power/power-pin.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qemu/units.h"

#define TYPE_PSRAM "psram"
OBJECT_DECLARE_SIMPLE_TYPE(Psram, PSRAM)

#define PSRAM_ADDRESS_LINES 24
#define PSRAM_MAX_SIZE ((uint32_t) sizeof(uint16_t) << PSRAM_ADDRESS_LINES)

/*
 * An asynchronous 16-bit RAM with byte enables. The contents survive a loss of
 * power, unlike in a real chip.
 */
struct Psram {
    SysBusDevice parent_obj;
    MemoryRegion ram;
    MemoryBusPort bus_port;
    PowerInput vcc;
    uint32_t size;
};

static void psram_handle_byte_enable(void *_opaque, int _n, int _level) {
}

static void psram_init_bus_port(Psram *s) {
    static const char *const data_lines[] = {
        "DQ0", "DQ1", "DQ2", "DQ3", "DQ4", "DQ5", "DQ6", "DQ7",
        "DQ8", "DQ9", "DQ10", "DQ11", "DQ12", "DQ13", "DQ14", "DQ15",
    };
    static const char *const address_lines[PSRAM_ADDRESS_LINES] = {
        "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7",
        "A8", "A9", "A10", "A11", "A12", "A13", "A14", "A15",
        "A16", "A17", "A18", "A19", "A20", "A21", "A22", "A23",
    };
    const MemoryBusPins pins = {
        .select = "CE",
        .write_enable = "WE",
        .output_enable = "OE",
        .data_lines = data_lines,
        .data_lines_count = ARRAY_SIZE(data_lines),
        .address_lines = address_lines,
        .address_lines_count = ctz32(s->size / sizeof(uint16_t)),
    };

    memory_bus_port_init(&s->bus_port, DEVICE(s), "BUS", &s->ram, &pins);
}

static const PowerInputSpec psram_vcc = {
    .name = "VCC",
};

static void psram_handle_vcc(PowerInput *input) {
    memory_region_set_enabled(&PSRAM(input->dev)->ram, power_input_is_on(input));
}

static void psram_realize(DeviceState *dev, Error **errp) {
    Psram *s = PSRAM(dev);
    g_autofree char *name = qdev_get_human_name(dev);

    if (!is_power_of_2(s->size) || s->size < 4 * KiB || s->size > PSRAM_MAX_SIZE) {
        error_setg(errp, "PSRAM size must be a power of two from 4 KiB to 32 MiB");
        return;
    }
    if (!memory_region_init_ram(&s->ram, OBJECT(dev), name, s->size, errp))
        return;
    memory_region_set_enabled(&s->ram, false);
    psram_init_bus_port(s);
}

static void psram_init(Object *obj) {
    Psram *s = PSRAM(obj);

    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->ram);
    power_input_init(&s->vcc, DEVICE(obj), &psram_vcc, psram_handle_vcc);
    qdev_init_gpio_in_named(DEVICE(obj), psram_handle_byte_enable, "LB", 1);
    qdev_init_gpio_in_named(DEVICE(obj), psram_handle_byte_enable, "UB", 1);
}

static const Property psram_properties[] = {
    DEFINE_PROP_UINT32("size", Psram, size, 0),
};

static void psram_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, psram_properties);
    dc->realize = psram_realize;
}

static const TypeInfo psram_info = {
    .name = TYPE_PSRAM,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Psram),
    .instance_init = psram_init,
    .class_init = psram_class_init,
};

static void psram_register_types(void) {
    type_register_static(&psram_info);
}

type_init(psram_register_types)
