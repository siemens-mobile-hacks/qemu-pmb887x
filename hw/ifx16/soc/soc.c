/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "chip.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/split-irq.h"
#include "hw/ifx16/mod.h"
#include "hw/ifx16/soc.h"
#include "qapi/error.h"
#include "system/reset.h"

struct C166Soc {
    SysBusDevice parent_obj;

    char *cpu_type;
    Clock *fcpu;
    Clock *fgpt;
    C166CPU *cpu;
};

struct C166SocClass {
    SysBusDeviceClass parent_class;

    const C166Chip *chip;
};

MemoryRegion *c166_soc_get_internal(C166Soc *soc) {
    return &soc->cpu->internal;
}

static DeviceState *soc_get_module(C166Soc *soc, const char *name) {
    return DEVICE(object_resolve_path_component(OBJECT(soc), name));
}

static void soc_create_modules(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->modules_count; i++) {
        const C166ChipModule *module = &chip->modules[i];
        DeviceState *dev = qdev_new(module->type);

        object_property_add_child(OBJECT(soc), module->name, OBJECT(dev));
        object_unref(OBJECT(dev));
        if (module->clock[0])
            qdev_connect_clock_in(dev, "clk", qdev_get_clock_in(DEVICE(soc), module->clock));
    }
}

static void soc_connect_core(C166Soc *soc) {
    DeviceState *cpu = DEVICE(soc->cpu);
    DeviceState *itc = soc_get_module(soc, "ITC");
    DeviceState *pec = soc_get_module(soc, "PEC");
    DeviceState *wdt = soc_get_module(soc, "WDT");
    static const char *const watchdog_signals[] = { "SRST", "SRVWDT", "DISWDT", "EINIT" };

    object_property_set_link(OBJECT(cpu), "irq-controller", OBJECT(itc), &error_abort);
    object_property_set_link(OBJECT(itc), "cpu", OBJECT(cpu), &error_abort);
    object_property_set_link(OBJECT(itc), "pec", OBJECT(pec), &error_abort);
    qdev_connect_gpio_out_named(pec, "UPDATE", 0, qdev_get_gpio_in_named(itc, "PEC", 0));

    for (size_t i = 0; i < ARRAY_SIZE(watchdog_signals); i++) {
        const char *signal = watchdog_signals[i];
        qdev_connect_gpio_out_named(cpu, signal, 0, qdev_get_gpio_in_named(wdt, signal, 0));
    }
}

static void soc_connect_power_down(C166Soc *soc) {
    qemu_irq stop[] = {
        qdev_get_gpio_in_named(soc_get_module(soc, "WDT"), "STOP", 0),
        qdev_get_gpio_in_named(soc_get_module(soc, "GPT"), "STOP", 0),
    };
    DeviceState *splitter = qdev_new(TYPE_SPLIT_IRQ);

    object_property_add_child(OBJECT(soc), "power-down", OBJECT(splitter));
    qdev_prop_set_uint16(splitter, "num-lines", ARRAY_SIZE(stop));
    qdev_realize_and_unref(splitter, NULL, &error_abort);
    for (size_t i = 0; i < ARRAY_SIZE(stop); i++)
        qdev_connect_gpio_out(splitter, i, stop[i]);
    qdev_connect_gpio_out_named(DEVICE(soc->cpu), "PWRDN", 0, qdev_get_gpio_in(splitter, 0));
}

static void soc_realize_modules(C166Soc *soc, Error **errp) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;
    DeviceState *itc = soc_get_module(soc, "ITC");

    for (size_t i = 0; i < chip->modules_count; i++) {
        const C166ChipModule *module = &chip->modules[i];
        DeviceState *dev = soc_get_module(soc, module->name);

        if (!sysbus_realize(SYS_BUS_DEVICE(dev), errp))
            return;
        for (size_t j = 0; j < module->mmio_count; j++) {
            ifx16_module_map(IFX16_MODULE(dev), &soc->cpu->internal, module->mmio[j].offset, module->mmio[j].addr);
        }
        for (size_t j = 0; j < module->irqs_count; j++)
            qdev_connect_gpio_out_named(dev, "irq", j, qdev_get_gpio_in_named(itc, "irq", module->irqs[j]));
    }
}

static void soc_realize(DeviceState *dev, Error **errp) {
    C166Soc *soc = C166_SOC(dev);
    Object *cpu = object_new(soc->cpu_type);

    object_property_add_child(OBJECT(soc), "cpu", cpu);
    object_unref(cpu);
    soc->cpu = C166_CPU(cpu);

    soc_connect_core(soc);
    soc_connect_power_down(soc);

    if (qdev_realize(DEVICE(cpu), NULL, errp)) {
        qemu_register_resettable(cpu);
        soc_realize_modules(soc, errp);
    }
}

static void soc_set_nmi(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;

    qemu_set_irq(qdev_get_gpio_in_named(DEVICE(soc->cpu), "NMI", 0), level);
}

static void soc_init(Object *obj) {
    C166Soc *soc = C166_SOC(obj);
    DeviceState *dev = DEVICE(obj);

    soc->fcpu = qdev_init_clock_in(dev, "FCPU", NULL, NULL, 0);
    soc->fgpt = qdev_init_clock_in(dev, "FGPT", NULL, NULL, 0);
    qdev_init_gpio_in_named(dev, soc_set_nmi, "NMI", 1);
    soc_create_modules(soc);
}

static const Property soc_properties[] = {
    DEFINE_PROP_STRING("cpu-type", C166Soc, cpu_type),
};

static void soc_class_init(ObjectClass *oc, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(oc);

    dc->realize = soc_realize;
    dc->user_creatable = false;
    device_class_set_props(dc, soc_properties);
}

static void soc_chip_class_init(ObjectClass *oc, const void *data) {
    C166_SOC_CLASS(oc)->chip = data;
}

static const TypeInfo soc_types[] = {
    {
        .name = TYPE_C166_SOC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(C166Soc),
        .instance_init = soc_init,
        .class_size = sizeof(C166SocClass),
        .class_init = soc_class_init,
        .abstract = true,
    },
    {
        .name = TYPE_C167_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &c167_chip,
    },
    {
        .name = TYPE_PMB7850_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb7850_chip,
    },
    {
        .name = TYPE_PMB7860_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb7860_chip,
    },
    {
        .name = TYPE_PMB7870_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb7870_chip,
    },
    {
        .name = TYPE_PMB7880_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb7880_chip,
    },
    {
        .name = TYPE_PMB78XX_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb78xx_chip,
    },
    {
        .name = TYPE_SUPER10_SOC,
        .parent = TYPE_C166_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &super10_chip,
    },
};

DEFINE_TYPES(soc_types)
