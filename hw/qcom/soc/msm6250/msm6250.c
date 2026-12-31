/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qobject/qlist.h"
#include "cpu.h"
#include "hw/core/base-soc.h"
#include "hw/core/bus-port.h"
#include "hw/core/clock.h"
#include "hw/core/hw-error.h"
#include "hw/core/memory-bus.h"
#include "hw/core/or-irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/split-irq.h"
#include "hw/core/sysbus.h"
#include "hw/qcom/adie.h"
#include "hw/qcom/gpio.h"
#include "system/address-spaces.h"
#include "system/cpu-timers.h"
#include "system/debug-channel.h"
#include "system/reset.h"
#include "target/arm/arm-powerctl.h"

#include "chip.h"

#define TYPE_MSM6250_SOC "msm6250"
#define TYPE_MSM6250_UNKNOWN "msm6250-unknown"
#define TYPE_BOOT_SEQUENCER "qcom-boot-sequencer"

#define MSM6250_TCXO_HZ 19200000
#define MSM6250_SLEEP_XTAL_HZ 32768

OBJECT_DECLARE_SIMPLE_TYPE(Msm6250Soc, MSM6250_SOC)
OBJECT_DECLARE_SIMPLE_TYPE(Msm6250Unknown, MSM6250_UNKNOWN)

struct Msm6250Soc {
    BaseSoc parent_obj;
    ARMCPU *cpu;
    DeviceState **modules;
    DeviceState *boot_sequencer;
    DeviceState *adie;
    Clock *tcxo;
    Clock *sleep_xtal;
    PinNetList *nets;
    MemoryRegion *sram;
    MemoryRegion *windows;
    bool stop_on_exception;
};

struct Msm6250Unknown {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
};

static const char *const MSM6250_UARTS[] = { "UART1", "UART2", "UART3", NULL };

static DeviceState *soc_get_device(Msm6250Soc *p, const char *name) {
    Object *dev = object_resolve_path_component(OBJECT(p), name);

    if (!dev)
        hw_error("Unknown SoC device: %s", name);
    return DEVICE(dev);
}

static DeviceState *soc_new_device(Msm6250Soc *p, const char *type, const char *name) {
    DeviceState *dev = qdev_new(type);

    object_property_add_child(OBJECT(p), name, OBJECT(dev));
    dev->id = g_strdup(name);
    return dev;
}

static void soc_set_cpu_run(void *opaque, int _n, int level) {
    Msm6250Soc *p = opaque;

    if (level)
        arm_set_cpu_on_and_reset(arm_cpu_mp_affinity(p->cpu));
}

static void soc_cpu_clock_update(void *opaque, ClockEvent _event) {
    cpu_clock_set_cpu_hz(clock_get_hz(opaque));
}

static void soc_init(Object *obj) {
    Msm6250Soc *p = MSM6250_SOC(obj);

    p->cpu = ARM_CPU(object_new(ARM_CPU_TYPE_NAME("arm926")));
    object_property_add_child(obj, "cpu", OBJECT(p->cpu));
    object_unref(OBJECT(p->cpu));

    p->modules = g_new0(DeviceState *, msm6250_chip.modules_count);
    for (size_t i = 0; i < msm6250_chip.modules_count; i++) {
        const Msm6250ChipModule *module = &msm6250_chip.modules[i];

        p->modules[i] = soc_new_device(p, module->type, module->name);
        if (module->id)
            qdev_prop_set_uint32(p->modules[i], "peripheral-id", module->id);
    }
    p->boot_sequencer = soc_new_device(p, TYPE_BOOT_SEQUENCER, "BOOT");
    p->adie = soc_new_device(p, TYPE_QCOM_ADIE, "ADIE");
    qdev_init_gpio_in_named(DEVICE(obj), soc_set_cpu_run, "CPU_RUN", 1);

    p->tcxo = clock_new(obj, "TCXO");
    clock_set_hz(p->tcxo, MSM6250_TCXO_HZ);
    p->sleep_xtal = clock_new(obj, "SLEEP_XTAL");
    clock_set_hz(p->sleep_xtal, MSM6250_SLEEP_XTAL_HZ);

    p->nets = pin_net_list_new(obj, "nets");
    for (size_t i = 0; i < msm6250_chip.dedicated_pins_count; i++)
        pin_net_list_get(p->nets, msm6250_chip.dedicated_pins[i].name);
    pin_net_list_get(p->nets, "BOOT_MODE");
    pin_net_tie(pin_net_list_get(p->nets, "RESOUT_N_EBI1"), true);
    for (size_t i = 0; i < msm6250_chip.gpios_count; i++)
        pin_net_list_get(p->nets, msm6250_chip.gpios[i].name);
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
    object_property_set_bool(cpu, "start-powered-off", true, &error_abort);
    return qdev_realize(DEVICE(p->cpu), NULL, errp);
}

static void soc_configure_gpio(Msm6250Soc *p, const char *name) {
    QList *pulls = qlist_new();

    for (size_t i = 0; i < msm6250_chip.gpios_count; i++)
        qlist_append_int(pulls, msm6250_chip.gpios[i].pull);
    qdev_prop_set_array(soc_get_device(p, name), "reset-pulls", pulls);
}

static void soc_connect_clocks(Msm6250Soc *p) {
    DeviceState *clk = soc_get_device(p, "CLK");
    Clock *cpu_clock = clock_new(OBJECT(clk), "cpu-clock");

    object_property_set_link(OBJECT(clk), "cpu", OBJECT(p->cpu), &error_abort);
    qdev_connect_clock_in(clk, "TCXO", p->tcxo);
    clock_set_callback(cpu_clock, soc_cpu_clock_update, cpu_clock, ClockUpdate);
    clock_set_source(cpu_clock, qdev_get_clock_out(clk, "MCLK"));
    qdev_connect_clock_in(soc_get_device(p, "EBI"), "HCLK", qdev_get_clock_out(clk, "HCLK"));
    qdev_connect_clock_in(soc_get_device(p, "NAND"), "HCLK", qdev_get_clock_out(clk, "HCLK"));
    for (size_t i = 0; MSM6250_UARTS[i]; i++) {
        DeviceState *uart = soc_get_device(p, MSM6250_UARTS[i]);

        qdev_connect_clock_in(uart, "TCXO", p->tcxo);
        qdev_connect_clock_in(uart, "UART_CLK", qdev_get_clock_out(clk, "UART_CLK"));
    }
    qdev_connect_clock_in(soc_get_device(p, "SBI"), "SBI_CLK", qdev_get_clock_out(clk, "SBI_CLK"));
    qdev_connect_clock_in(soc_get_device(p, "GSM_CORE"), "GSM_CLK", qdev_get_clock_out(clk, "GSM_CLK"));
    qdev_connect_clock_in(soc_get_device(p, "STMR"), "CHIPX8", qdev_get_clock_out(clk, "CHIPX8"));
    qdev_connect_clock_in(soc_get_device(p, "MDSP"), "MDSP_CLK", qdev_get_clock_out(clk, "MDSP_CLK"));
    qdev_connect_clock_in(soc_get_device(p, "ADSP"), "ADSP_CLK", qdev_get_clock_out(clk, "ADSP_CLK"));
    qdev_connect_clock_in(p->adie, "HKADC_CLK", qdev_get_clock_out(clk, "HKADC_CLK"));
    qdev_connect_clock_in(soc_get_device(p, "TIMETICK"), "SLEEP_XTAL", p->sleep_xtal);
    qdev_connect_clock_in(soc_get_device(p, "SLEEP"), "SLEEP_XTAL", p->sleep_xtal);
    qdev_connect_clock_in(soc_get_device(p, "SLEEP"), "GSM_CLK", qdev_get_clock_out(clk, "GSM_CLK"));
}

/* Modules that share a line of INTC reach it through an OR gate. */
static qemu_irq soc_get_irq_input(Msm6250Soc *p, size_t module_index, int irq) {
    DeviceState *intc = soc_get_device(p, "INTC");
    size_t users_count = 0;
    size_t user_index = 0;

    for (size_t i = 0; i < msm6250_chip.modules_count; i++) {
        const Msm6250ChipModule *module = &msm6250_chip.modules[i];

        for (size_t j = 0; j < module->irqs_count; j++) {
            if (module->irqs[j] != irq)
                continue;
            if (i < module_index)
                user_index++;
            users_count++;
        }
    }
    if (users_count == 1)
        return qdev_get_gpio_in(intc, irq);

    g_autofree char *name = g_strdup_printf("irq-or[%d]", irq);
    Object *gate = object_resolve_path_component(OBJECT(p), name);
    if (!gate) {
        gate = object_new(TYPE_OR_IRQ);
        object_property_add_child(OBJECT(p), name, gate);
        qdev_prop_set_uint16(DEVICE(gate), "num-lines", users_count);
        qdev_realize_and_unref(DEVICE(gate), NULL, &error_abort);
        qdev_connect_gpio_out(DEVICE(gate), 0, qdev_get_gpio_in(intc, irq));
    }
    return qdev_get_gpio_in(DEVICE(gate), user_index);
}

static bool soc_realize_modules(Msm6250Soc *p, Error **errp) {
    DeviceState *intc = soc_get_device(p, "INTC");
    DeviceState *mdsp = soc_get_device(p, "MDSP");
    DeviceState *adsp = soc_get_device(p, "ADSP");
    DeviceState *gsm_core = soc_get_device(p, "GSM_CORE");
    BusState *sbi_bus = qdev_get_child_bus(soc_get_device(p, "SBI"), "SBI");

    soc_connect_clocks(p);
    object_property_set_link(OBJECT(soc_get_device(p, "STMR")), "gsm-core", OBJECT(gsm_core), &error_abort);
    object_property_set_link(OBJECT(mdsp), "sbi", OBJECT(sbi_bus), &error_abort);
    qdev_bus_port_bind(p->adie, "SBI", sbi_bus, &error_abort);
    object_property_set_link(OBJECT(adsp), "adie", OBJECT(p->adie), &error_abort);
    object_property_set_link(OBJECT(adsp), "gsm-core", OBJECT(gsm_core), &error_abort);
    object_property_set_link(OBJECT(mdsp), "stmr", OBJECT(soc_get_device(p, "STMR")), &error_abort);
    object_property_set_link(OBJECT(mdsp), "gsm-core", OBJECT(gsm_core), &error_abort);
    qdev_connect_gpio_out_named(gsm_core, "PP_FRAME", 0, qdev_get_gpio_in_named(mdsp, "GSM_FRAME", 0));
    qdev_connect_gpio_out_named(gsm_core, "VFR", 0, qdev_get_gpio_in_named(adsp, "VFR", 0));
    object_property_set_link(OBJECT(soc_get_device(p, "SLEEP")), "gsm-core", OBJECT(gsm_core), &error_abort);
    qdev_connect_gpio_out_named(gsm_core, "ASLEEP", 0,
        qdev_get_gpio_in_named(soc_get_device(p, "SLEEP"), "GSM_ASLEEP", 0));
    soc_configure_gpio(p, "GPIO1");
    soc_configure_gpio(p, "GPIO2");
    qdev_prop_set_bit(soc_get_device(p, "UART2"), "has-usim", true);
    qdev_prop_set_bit(soc_get_device(p, "UART3"), "has-usim", true);
    qdev_prop_set_bit(soc_get_device(p, "SLEEP"), "stop-on-watchdog", p->stop_on_exception);
    for (size_t i = 0; i < msm6250_chip.modules_count; i++) {
        const Msm6250ChipModule *module = &msm6250_chip.modules[i];
        SysBusDevice *sbd = SYS_BUS_DEVICE(p->modules[i]);

        if (!sysbus_realize_and_unref(sbd, errp))
            return false;
        sysbus_mmio_map(sbd, 0, module->base);
        for (size_t j = 0; j < module->irqs_count; j++)
            sysbus_connect_irq(sbd, j, soc_get_irq_input(p, i, module->irqs[j]));
    }
    sysbus_connect_irq(SYS_BUS_DEVICE(intc), 0, qdev_get_gpio_in(DEVICE(p->cpu), ARM_CPU_IRQ));
    return sysbus_realize_and_unref(SYS_BUS_DEVICE(p->adie), errp);
}

static void soc_map_windows(Msm6250Soc *p) {
    p->windows = g_new0(MemoryRegion, msm6250_chip.windows_count);
    for (size_t i = 0; i < msm6250_chip.windows_count; i++) {
        const Msm6250ChipWindow *window = &msm6250_chip.windows[i];
        SysBusDevice *sbd = SYS_BUS_DEVICE(soc_get_device(p, window->module));
        MemoryRegion *mr = sysbus_mmio_get_region(sbd, window->region);

        if (memory_region_size(mr) == window->size) {
            sysbus_mmio_map(sbd, window->region, window->base);
            continue;
        }

        g_autofree char *name = g_strdup_printf("WINDOW%zu", i);

        memory_region_init_alias(&p->windows[i], OBJECT(p), name, mr, 0, window->size);
        memory_region_add_subregion(get_system_memory(), window->base, &p->windows[i]);
    }
}

static bool soc_resolve_memory_bus(Msm6250Soc *p, const char *module, const char *bus, Error **errp) {
    return memory_bus_resolve(MEMORY_BUS(qdev_get_child_bus(soc_get_device(p, module), bus)), p->nets, errp);
}

static bool soc_realize_boot_sequencer(Msm6250Soc *p, Error **errp) {
    DeviceState *boot = p->boot_sequencer;
    DeviceState *nand = soc_get_device(p, "NAND");
    DeviceState *sleep = soc_get_device(p, "SLEEP");

    qdev_connect_clock_in(boot, "TCXO", p->tcxo);
    qdev_prop_set_uint32(boot, "nand-base", SYS_BUS_DEVICE(nand)->mmio[0].addr);
    qdev_prop_set_uint32(boot, "sram-base", msm6250_chip.sram[0].base);
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(boot), errp))
        return false;
    split_irq_connect_gpio_out(nand, SYSBUS_DEVICE_GPIO_IRQ, 0, qdev_get_gpio_in_named(boot, "NAND_DONE", 0));
    qdev_connect_gpio_out_named(boot, "CPU_RUN", 0, qdev_get_gpio_in_named(DEVICE(p), "CPU_RUN", 0));
    split_irq_connect_gpio_out(boot, "CPU_RUN", 0, qdev_get_gpio_in_named(sleep, "CPU_RUN", 0));
    return true;
}

static DeviceState *soc_get_pad(Msm6250Soc *p, size_t pin) {
    g_autofree char *name = g_strdup_printf("pad[%zu]", pin);
    Object *pad = object_resolve_path_component(OBJECT(soc_get_device(p, "GPIO1")), name);

    return DEVICE(pad ?: object_resolve_path_component(OBJECT(soc_get_device(p, "GPIO2")), name));
}

static void soc_count_net_member(PinNet *_net, DeviceState *_dev, const char *_line, int _n, void *opaque) {
    (*(unsigned *) opaque)++;
}

static bool soc_connect_pins(Msm6250Soc *p, Error **errp) {
    for (size_t i = 0; i < msm6250_chip.pin_functions_count; i++) {
        const Msm6250ChipPinFunction *function = &msm6250_chip.pin_functions[i];

        if (!pin_pad_add_function(PIN_PAD(soc_get_pad(p, function->gpio)), QCOM_GPIO_FUNCTION_ALT0,
                soc_get_device(p, function->module), function->line, 0, function->directions, -1, errp))
            return false;
    }
    for (size_t i = 0; i < msm6250_chip.gpios_count; i++) {
        PinNet *net = pin_net_list_find(p->nets, msm6250_chip.gpios[i].name);

        if (!pin_pad_attach(PIN_PAD(soc_get_pad(p, i)), net, errp))
            return false;
    }
    for (size_t i = 0; i < msm6250_chip.dedicated_pins_count; i++) {
        const Msm6250ChipDedicatedPin *pin = &msm6250_chip.dedicated_pins[i];
        PinNet *net = pin_net_list_find(p->nets, pin->name);
        unsigned members = 0;

        pin_net_foreach_member(net, soc_count_net_member, &members);
        if (members && !pin_net_attach(net, soc_get_device(p, pin->module), pin->line, 0, errp))
            return false;
    }
    if (!pin_net_attach(pin_net_list_find(p->nets, "BOOT_MODE"), p->boot_sequencer, "BOOT_MODE", 0, errp))
        return false;
    if (!pin_net_list_realize(p->nets, errp) || !pin_groups_resolve(p->nets, errp))
        return false;
    return soc_resolve_memory_bus(p, "NAND", "FLASH", errp) && soc_resolve_memory_bus(p, "MPMC", "MEMORY", errp);
}

static void soc_realize(DeviceState *dev, Error **errp) {
    Msm6250Soc *p = MSM6250_SOC(dev);

    if (!soc_realize_cpu(p, errp))
        return;
    if (!soc_init_memory(p, errp))
        return;
    if (!soc_realize_modules(p, errp))
        return;
    soc_map_windows(p);
    if (!soc_realize_boot_sequencer(p, errp) || !soc_connect_pins(p, errp))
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
