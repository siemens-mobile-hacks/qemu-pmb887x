/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/units.h"
#include "qapi/error.h"
#include "qobject/qlist.h"
#include "cpu.h"
#include "hw/core/base-soc.h"
#include "hw/core/hw-error.h"
#include "hw/core/irq.h"
#include "hw/core/loader.h"
#include "hw/core/memory-bus.h"
#include "hw/core/or-irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/split-irq.h"
#include "hw/core/sysbus.h"
#include "system/address-spaces.h"
#include "system/cpu-timers.h"
#include "system/reset.h"

#include "brom.h"
#include "chip.h"
#include "timings/bus.h"
#include "timings/memory.h"

/* ARM926EJ-S TRM 2.3.2: write-back with lockdown format C, Harvard, 8 KB DCache, 4-way, 8-word lines */
#define CTR_ICACHE_8K   0x1D112112
#define CTR_ICACHE_16K  0x1D112152
#define PMB887X_TCM_SIZE (8 * KiB)
#define ARM_RESET_VECTOR_BASE 0x00000000
#define WAIT_FOR_SERIAL_BASE 0x00082000

#define TYPE_PMB887X_SOC "pmb887x-soc"
#define TYPE_PMB8875_SOC "pmb8875"
#define TYPE_PMB8876_SOC "pmb8876"

OBJECT_DECLARE_TYPE(Pmb887xSoc, Pmb887xSocClass, PMB887X_SOC)

struct Pmb887xSocClass {
    BaseSocClass parent_class;
    const Pmb887xChip *chip;
};

struct Pmb887xSoc {
    BaseSoc parent_obj;
    const Pmb887xChip *chip;
    ARMCPU *cpu;
    DeviceState **modules;
    PinNetList *nets;
    MemoryRegion sram;
    MemoryRegion *sram_mirrors;
    MemoryRegion brom;
    MemoryRegion brom_mount;
    uint32_t revision;
    uint32_t uid[3];
    bool memory_timing;
    bool stop_on_exception;
    bool wait_for_serial;
    bool power_on_reset;
    qemu_irq reset_request;
};

static const char *const PMB887X_UARTS[] = { "USART0", "USART1", "USIF", NULL };

/* Selects the pin USART0_RXD, sets up USART0, waits for the first received byte and jumps to the BROM. */
static const uint8_t WAIT_FOR_SERIAL_CODE[] = {
    0xf4, 0x04, 0xa0, 0xe3, 0x03, 0x06, 0x80, 0xe3, 0x01, 0x10, 0xa0, 0xe3,
    0x4c, 0x10, 0x80, 0xe5,
    0xf1, 0x04, 0xa0, 0xe3, 0x42, 0x1f, 0xa0, 0xe3, 0x00, 0x10, 0x80, 0xe5,
    0x76, 0x1f, 0xa0, 0xe3, 0x18, 0x10, 0x80, 0xe5, 0x0c, 0x10, 0xa0, 0xe3,
    0x14, 0x10, 0x80, 0xe5, 0x22, 0x1b, 0xa0, 0xe3, 0x11, 0x10, 0x81, 0xe3,
    0x10, 0x10, 0x80, 0xe5, 0x20, 0x10, 0xa0, 0xe3, 0x50, 0x10, 0x80, 0xe5,
    0x04, 0x20, 0xa0, 0xe3, 0x64, 0x20, 0x80, 0xe5, 0x6c, 0x10, 0x90, 0xe5,
    0x02, 0x00, 0x11, 0xe1, 0xfc, 0xff, 0xff, 0x0a, 0x00, 0x00, 0xa0, 0xe3,
    0x10, 0xff, 0x2f, 0xe1
};

typedef struct Pmb887xInputNet Pmb887xInputNet;

struct Pmb887xInputNet {
    uint32_t pins;
    uint32_t connected;
    DeviceState *gate;
};

/* The realize position of a SoC device; the CPU is realized before all modules. */
static int soc_get_index(Pmb887xSoc *p, const char *name) {
    const Pmb887xChip *chip = p->chip;

    if (strcmp(name, "CPU") == 0)
        return -1;
    for (size_t i = 0; i < chip->modules_count; i++) {
        if (strcmp(chip->modules[i].name, name) == 0)
            return i;
    }
    hw_error("Unknown SoC device: %s", name);
}

static DeviceState *soc_get_device(Pmb887xSoc *p, const char *name) {
    int index = soc_get_index(p, name);
    return index < 0 ? DEVICE(p->cpu) : p->modules[index];
}

static qemu_irq soc_get_gpio_in(DeviceState *dev, const char *name, int n) {
    if (!qdev_has_gpio_in_named(dev, name, n))
        hw_error("GPIO input '%s[%d]' not found in '%s'", name, n, object_get_typename(OBJECT(dev)));
    return qdev_get_gpio_in_named(dev, name, n);
}

static void soc_connect_gpio_out(DeviceState *dev, const char *name, int n, qemu_irq input) {
    if (!qdev_has_gpio_out_named(dev, name, n))
        hw_error("GPIO output '%s[%d]' not found in '%s'", name, n, object_get_typename(OBJECT(dev)));
    split_irq_connect_gpio_out(dev, name, n, input);
}

static void soc_cpu_clock_update(void *opaque, ClockEvent _event) {
    cpu_clock_set_cpu_hz(clock_get_hz(opaque));
}

static void soc_cpu_reset(void *opaque) {
    Pmb887xSoc *p = opaque;
    CPUState *cpu = CPU(p->cpu);
    bool waits_for_serial = p->wait_for_serial && p->power_on_reset;

    cpu_reset(cpu);
    cpu_set_pc(cpu, waits_for_serial ? WAIT_FOR_SERIAL_BASE : ARM_RESET_VECTOR_BASE);
    p->power_on_reset = false;
}

static void soc_handle_reset_request(void *opaque, int _n, int level) {
    Pmb887xSoc *p = opaque;

    if (!level)
        p->power_on_reset = true;
    qemu_set_irq(p->reset_request, level);
}

static void soc_init(Object *obj) {
    Pmb887xSoc *p = PMB887X_SOC(obj);
    const Pmb887xChip *chip = PMB887X_SOC_GET_CLASS(obj)->chip;

    p->chip = chip;
    p->power_on_reset = true;
    p->revision = chip->default_revision;
    memcpy(p->uid, chip->default_uid, sizeof(p->uid));

    p->cpu = ARM_CPU(object_new(ARM_CPU_TYPE_NAME("arm926")));
    object_property_add_child(obj, "cpu", OBJECT(p->cpu));
    object_unref(OBJECT(p->cpu));

    p->modules = g_new0(DeviceState *, chip->modules_count);
    for (size_t i = 0; i < chip->modules_count; i++) {
        const Pmb887xChipModule *mod = &chip->modules[i];
        DeviceState *dev;

        if (mod->wrapper[0]) {
            dev = DEVICE(object_resolve_path_component(OBJECT(soc_get_device(p, mod->wrapper)), "kernel"));
            object_property_add_const_link(obj, mod->name, OBJECT(dev));
        } else {
            dev = qdev_new(mod->type);
            object_property_add_child(obj, mod->name, OBJECT(dev));
        }
        dev->id = g_strdup(mod->name);
        if (mod->id != 0 && object_property_find(OBJECT(dev), "module-id"))
            qdev_prop_set_uint32(dev, "module-id", mod->id);
        if (object_property_find(OBJECT(dev), "peripheral-id"))
            qdev_prop_set_uint32(dev, "peripheral-id", mod->id);
        p->modules[i] = dev;
    }
    for (size_t i = 0; i < chip->properties_count; i++) {
        const Pmb887xChipProperty *property = &chip->properties[i];
        Object *module = OBJECT(soc_get_device(p, property->module));

        object_property_parse(module, property->name, property->value, &error_abort);
    }
    qdev_init_gpio_out_named(DEVICE(obj), &p->reset_request, "RESET_REQUEST", 1);
    qdev_connect_gpio_out_named(soc_get_device(p, "SCU"), "RESET_REQUEST", 0,
        qemu_allocate_irq(soc_handle_reset_request, p, 0));

    p->nets = pin_net_list_new(obj, "nets");
    for (size_t i = 0; i < chip->pads_count; i++) {
        g_autofree char *name = g_strdup_printf("PIN%zu", i);
        pin_net_list_add_name(p->nets, pin_net_list_get(p->nets, name), chip->pads[i].name, &error_abort);
    }
    for (size_t i = 0; i < chip->dedicated_pins_count; i++)
        pin_net_list_get(p->nets, chip->dedicated_pins[i].name);
}

static bool soc_realize_cpu(Pmb887xSoc *p, Error **errp) {
    Object *cpu = OBJECT(p->cpu);

    if (object_property_find(cpu, "has_el3"))
        object_property_set_bool(cpu, "has_el3", false, &error_abort);
    if (object_property_find(cpu, "vfp"))
        object_property_set_bool(cpu, "vfp", false, &error_abort);
    p->cpu->ctr = p->chip->icache_kb == 16 ? CTR_ICACHE_16K : CTR_ICACHE_8K;
    object_property_set_bool(cpu, "stop-on-exception", p->stop_on_exception, &error_abort);
    object_property_set_bool(cpu, "jazelle", p->chip->has_jazelle, &error_abort);
    object_property_set_bool(cpu, "move", p->chip->has_move, &error_abort);
    object_property_set_uint(cpu, "itcm-size", PMB887X_TCM_SIZE, &error_abort);
    object_property_set_uint(cpu, "dtcm-size", PMB887X_TCM_SIZE, &error_abort);
    return qdev_realize(DEVICE(cpu), NULL, errp);
}

static bool soc_init_memory(Pmb887xSoc *p, Error **errp) {
    const Pmb887xChip *chip = p->chip;
    MemoryRegion *sysmem = get_system_memory();

    DeviceState *unknown_io = qdev_new("pmb887x-unknown");
    unknown_io->id = g_strdup("UNKNOWN");
    object_property_add_child(OBJECT(p), "UNKNOWN", OBJECT(unknown_io));
    sysbus_mmio_map(SYS_BUS_DEVICE(unknown_io), 0, 0);
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(unknown_io), errp))
        return false;

    if (!memory_region_init_ram(&p->sram, OBJECT(p), "SRAM", chip->sram_size, errp))
        return false;
    memory_region_set_fetch_kind(&p->sram, MEMORY_FETCH_SRAM);
    memory_region_add_subregion_overlap(sysmem, chip->sram_base, &p->sram, 1);

    uint32_t mirrors = (chip->sram_mirrors_end - chip->sram_mirrors_start) / chip->sram_mirrors_step;
    p->sram_mirrors = g_new0(MemoryRegion, mirrors);
    for (uint32_t i = 0; i < mirrors; i++) {
        uint32_t addr = chip->sram_mirrors_start + i * chip->sram_mirrors_step;
        g_autofree char *name = g_strdup_printf("SRAM_MIRROR_%X", addr / chip->sram_mirrors_step);
        memory_region_init_alias(&p->sram_mirrors[i], OBJECT(p), name, &p->sram, 0, chip->sram_size);
        memory_region_add_subregion_overlap(sysmem, addr, &p->sram_mirrors[i], 1);
    }

    size_t brom_size;
    const uint8_t *brom_data = pmb887x_brom_find(chip, p->revision, &brom_size);
    if (!memory_region_init_rom(&p->brom, OBJECT(p), "BROM", brom_size, errp))
        return false;
    memory_region_add_subregion_overlap(sysmem, chip->brom_base, &p->brom, 1);

    memory_region_init_alias(&p->brom_mount, OBJECT(p), "BROM_MOUNT", &p->brom, 0, brom_size);
    memory_region_add_subregion_overlap(sysmem, ARM_RESET_VECTOR_BASE, &p->brom_mount, 1);

    rom_add_blob_fixed("BROM", brom_data, brom_size, chip->brom_base);
    if (p->wait_for_serial)
        rom_add_blob_fixed("WAIT_FOR_SERIAL", WAIT_FOR_SERIAL_CODE, sizeof(WAIT_FOR_SERIAL_CODE), WAIT_FOR_SERIAL_BASE);
    return true;
}

static void soc_wire_module(Pmb887xSoc *p, const Pmb887xChipModule *mod, DeviceState *dev) {
    SysBusDevice *sbd = SYS_BUS_DEVICE(dev);

    if (!mod->wrapper[0])
        sysbus_mmio_map(sbd, 0, mod->base);
    if (mod->bus[0])
        pmb887x_bus_add_region(mod->bus, sysbus_mmio_get_region(sbd, 0));
    if (mod->clock[0])
        qdev_connect_clock_in(dev, "clk", qdev_get_clock_out(soc_get_device(p, "CGU"), mod->clock));

    DeviceState *vic = soc_get_device(p, "VIC");
    for (size_t i = 0; i < mod->irqs_count; i++)
        sysbus_connect_irq(sbd, i, qdev_get_gpio_in(vic, mod->irqs[i]));
}

static void soc_wire(Pmb887xSoc *p, const Pmb887xChipWire *wire) {
    DeviceState *out = soc_get_device(p, wire->out_device);
    DeviceState *in = soc_get_device(p, wire->in_device);

    switch (wire->kind) {
        case PMB887X_CHIP_CONNECT:
            soc_connect_gpio_out(out, wire->out_line, wire->out_n, soc_get_gpio_in(in, wire->in_line, wire->in_n));
            break;
        case PMB887X_CHIP_CLOCK:
            qdev_connect_clock_in(in, wire->in_line, qdev_get_clock_out(out, wire->out_line));
            break;
        case PMB887X_CHIP_LINK:
            object_property_set_link(OBJECT(out), wire->out_line, OBJECT(in), &error_abort);
            break;
    }
}

static void soc_configure_vic(Pmb887xSoc *p, DeviceState *vic) {
    const Pmb887xChip *chip = p->chip;
    QList *names = qlist_new();

    for (size_t i = 0; i < chip->irq_names_count; i++)
        qlist_append_str(names, chip->irq_names[i]);
    qdev_prop_set_array(vic, "irq-names", names);
    sysbus_connect_irq(SYS_BUS_DEVICE(vic), 0, qdev_get_gpio_in(DEVICE(p->cpu), ARM_CPU_IRQ));
    sysbus_connect_irq(SYS_BUS_DEVICE(vic), 1, qdev_get_gpio_in(DEVICE(p->cpu), ARM_CPU_FIQ));
}

static void soc_configure_gpio(Pmb887xSoc *p, DeviceState *gpio) {
    const Pmb887xChip *chip = p->chip;
    QList *names = qlist_new();
    QList *reset = qlist_new();

    for (size_t i = 0; i < chip->pads_count; i++) {
        g_autofree char *pad_name = g_strdup_printf("PIN%zu", i);
        const char *label = pin_net_get_label(pin_net_list_find(p->nets, pad_name));
        qlist_append_str(names, strcmp(label, pad_name) ? label : "");
        qlist_append_int(reset, chip->pads[i].reset);
    }
    qdev_prop_set_array(gpio, "pin-names", names);
    qdev_prop_set_array(gpio, "pin-reset", reset);
}

static void soc_configure_scu(Pmb887xSoc *p, DeviceState *scu) {
    Object *obj = OBJECT(scu);

    object_property_set_uint(obj, "chip-id", p->chip->chip_id | p->revision, &error_abort);
    object_property_set_uint(obj, "cpu-uid0", p->uid[0], &error_abort);
    object_property_set_uint(obj, "cpu-uid1", p->uid[1], &error_abort);
    object_property_set_uint(obj, "cpu-uid2", p->uid[2], &error_abort);
    object_property_set_bool(obj, "stop-on-watchdog", p->stop_on_exception, &error_abort);
    object_property_set_link(obj, "brom-mount", OBJECT(&p->brom_mount), &error_abort);
}

static void soc_attach_pads(Pmb887xSoc *p, DeviceState *gpio) {
    for (size_t i = 0; i < p->chip->pads_count; i++) {
        g_autofree char *pad_name = g_strdup_printf("pad[%zu]", i);
        g_autofree char *net_name = g_strdup_printf("PIN%zu", i);
        PinPad *pad = PIN_PAD(object_resolve_path_component(OBJECT(gpio), pad_name));
        pin_pad_attach(pad, pin_net_list_find(p->nets, net_name), &error_fatal);
    }
}

static void soc_start_cpu_clock(DeviceState *cgu) {
    Clock *cpu_clock = clock_new(OBJECT(cgu), "cpu-clock");

    clock_set_callback(cpu_clock, soc_cpu_clock_update, cpu_clock, ClockUpdate);
    clock_set_source(cpu_clock, qdev_get_clock_out(cgu, "CPU"));
    soc_cpu_clock_update(cpu_clock, ClockUpdate);
}

static void soc_configure_module(Pmb887xSoc *p, const char *name, DeviceState *dev) {
    if (strcmp(name, "VIC") == 0) {
        soc_configure_vic(p, dev);
    } else if (strcmp(name, "GPIO") == 0) {
        soc_configure_gpio(p, dev);
    } else if (strcmp(name, "SCU") == 0) {
        soc_configure_scu(p, dev);
    } else if (strcmp(name, "DSP") == 0) {
        qdev_prop_set_uint16(dev, "hardware-version", p->chip->dsp_hardware_version);
        qdev_prop_set_uint16(dev, "default-rom-version", p->chip->dsp_rom_version);
    } else if (strcmp(name, "DMAC") == 0) {
        object_property_set_link(OBJECT(dev), "downstream", OBJECT(get_system_memory()), &error_abort);
    }
}

static void soc_start_module(Pmb887xSoc *p, const char *name, DeviceState *dev) {
    if (strcmp(name, "CGU") == 0) {
        soc_start_cpu_clock(dev);
        if (p->memory_timing)
            pmb887x_bus_init(dev);
    } else if (strcmp(name, "GPIO") == 0) {
        soc_attach_pads(p, dev);
    }
}

/* Clocks and links are made before the device they feed realizes, GPIO wires once both ends are realized. */
static bool soc_wire_is_due(Pmb887xSoc *p, const Pmb887xChipWire *wire, int index, bool realized) {
    int out = soc_get_index(p, wire->out_device);
    int in = soc_get_index(p, wire->in_device);

    switch (wire->kind) {
        case PMB887X_CHIP_CLOCK:
            return !realized && in == index;
        case PMB887X_CHIP_LINK:
            return !realized && out == index;
        case PMB887X_CHIP_CONNECT:
            return realized && MAX(out, in) == index;
    }
    g_assert_not_reached();
}

static void soc_wire_due(Pmb887xSoc *p, int index, bool realized) {
    const Pmb887xChip *chip = p->chip;

    for (size_t i = 0; i < chip->wires_count; i++) {
        if (soc_wire_is_due(p, &chip->wires[i], index, realized))
            soc_wire(p, &chip->wires[i]);
    }
}

static void soc_prepare_module(Pmb887xSoc *p, size_t index) {
    const Pmb887xChip *chip = p->chip;
    const Pmb887xChipModule *mod = &chip->modules[index];
    DeviceState *dev = p->modules[index];

    soc_wire_module(p, mod, dev);
    for (size_t i = 0; i < chip->mmio_count; i++) {
        if (strcmp(chip->mmio[i].module, mod->name) == 0)
            sysbus_mmio_map(SYS_BUS_DEVICE(dev), chip->mmio[i].index, chip->mmio[i].addr);
    }
    soc_configure_module(p, mod->name, dev);
    soc_wire_due(p, index, false);
}

/* A wrapper realizes the kernels that follow it in the module table. */
static bool soc_realize_module(Pmb887xSoc *p, size_t index, Error **errp) {
    const Pmb887xChip *chip = p->chip;
    const char *name = chip->modules[index].name;
    size_t end = index + 1;

    while (end < chip->modules_count && strcmp(chip->modules[end].wrapper, name) == 0)
        end++;

    for (size_t i = index; i < end; i++)
        soc_prepare_module(p, i);
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(p->modules[index]), errp))
        return false;
    for (size_t i = index; i < end; i++) {
        soc_start_module(p, chip->modules[i].name, p->modules[i]);
        soc_wire_due(p, i, true);
    }
    return true;
}

static int soc_idle_level(enum Pmb887xGpioPull pull) {
    switch (pull) {
        case PMB887X_GPIO_PULL_UP:
            return 1;
        case PMB887X_GPIO_PULL_DOWN:
            return 0;
        case PMB887X_GPIO_PULL_NONE:
            return -1;
    }
    g_assert_not_reached();
}

static PinPad *soc_get_pad(DeviceState *gpio, int pin) {
    g_autofree char *name = g_strdup_printf("pad[%d]", pin);
    return PIN_PAD(object_resolve_path_component(OBJECT(gpio), name));
}

static DeviceState *soc_new_input_gate(qemu_irq output, uint32_t lines, enum Pmb887xGpioPull pull) {
    DeviceState *gate = qdev_new(pull == PMB887X_GPIO_PULL_DOWN ? TYPE_OR_IRQ : "wired-and");

    object_property_set_uint(OBJECT(gate), "num-lines", lines, &error_fatal);
    qdev_realize_and_unref(gate, NULL, &error_fatal);
    qdev_connect_gpio_out(gate, 0, output);
    return gate;
}

/* Several pads that drive one module input meet in an OR when the input is pulled down, else in a wired AND. */
static void soc_add_input_function(
    DeviceState *gpio,
    DeviceState *dev,
    GHashTable *nets,
    const Pmb887xChipGpioFunction *fn
) {
    Pmb887xInputNet *net = g_hash_table_lookup(nets, fn->line);
    PinPad *pad = soc_get_pad(gpio, fn->pin);
    int idle_level = soc_idle_level(fn->pull);

    if (!net || net->pins == 1) {
        pin_pad_add_function(pad, fn->alt + 1, dev, fn->line, 0, PIN_PAD_INPUT, idle_level, &error_fatal);
        return;
    }

    if (!net->gate)
        net->gate = soc_new_input_gate(soc_get_gpio_in(dev, fn->line, 0), net->pins, fn->pull);
    pin_pad_add_function(pad, fn->alt + 1, net->gate, NULL, net->connected++,
        PIN_PAD_INPUT, idle_level, &error_fatal);
}

static void soc_add_gpio_functions(DeviceState *gpio, DeviceState *dev, const Pmb887xChipModule *mod) {
    g_autoptr(GHashTable) nets = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, g_free);

    for (size_t i = 0; i < mod->gpios_count; i++) {
        const Pmb887xChipGpioFunction *fn = &mod->gpios[i];
        bool is_pulled_input = (fn->directions & PMB887X_GPIO_DIR_IN) && fn->pull != PMB887X_GPIO_PULL_NONE;
        if (!is_pulled_input)
            continue;

        Pmb887xInputNet *net = g_hash_table_lookup(nets, fn->line);
        if (!net) {
            net = g_new0(Pmb887xInputNet, 1);
            g_hash_table_insert(nets, (gpointer) fn->line, net);
        }
        net->pins++;
    }

    for (size_t i = 0; i < mod->gpios_count; i++) {
        const Pmb887xChipGpioFunction *fn = &mod->gpios[i];

        if (fn->directions & PMB887X_GPIO_DIR_OUT) {
            pin_pad_add_function(soc_get_pad(gpio, fn->pin), fn->alt + 1, dev, fn->line, 0,
                PIN_PAD_OUTPUT, soc_idle_level(PMB887X_GPIO_PULL_NONE), &error_fatal);
        }
        if (fn->directions & PMB887X_GPIO_DIR_IN)
            soc_add_input_function(gpio, dev, nets, fn);
    }
}

static void soc_connect_dma(DeviceState *dmac, DeviceState *dev, const Pmb887xChipModule *mod) {
    static const char *const module_signals[] = { "SREQ", "LSREQ", "BREQ", "LBREQ" };
    static const char *const dmac_signals[] = { "CLR", "TC" };

    for (size_t i = 0; i < mod->dma_count; i++) {
        const Pmb887xChipDma *dma = &mod->dma[i];

        for (size_t j = 0; j < ARRAY_SIZE(module_signals); j++) {
            g_autofree char *module_out = g_strdup_printf("DMAC_%s_%s", dma->channel, module_signals[j]);
            g_autofree char *dmac_in = g_strdup_printf("SEL%d_%s", dma->sel, module_signals[j]);
            if (qdev_has_gpio_out_named(dev, module_out, 0))
                qdev_connect_gpio_out_named(dev, module_out, 0, qdev_get_gpio_in_named(dmac, dmac_in, dma->request));
        }

        for (size_t j = 0; j < ARRAY_SIZE(dmac_signals); j++) {
            g_autofree char *module_in = g_strdup_printf("DMAC_%s_%s", dma->channel, dmac_signals[j]);
            g_autofree char *dmac_out = g_strdup_printf("SEL%d_%s", dma->sel, dmac_signals[j]);
            if (qdev_has_gpio_in_named(dev, module_in, 0))
                qdev_connect_gpio_out_named(dmac, dmac_out, dma->request, qdev_get_gpio_in_named(dev, module_in, 0));
        }
    }
}

static void soc_count_net_member(PinNet *_net, DeviceState *_dev, const char *_line, int _n, void *opaque) {
    (*(unsigned *) opaque)++;
}

static DeviceState *soc_find_dedicated_pin(BaseSoc *soc, const char *name, const char **line) {
    Pmb887xSoc *p = PMB887X_SOC(soc);
    const Pmb887xChip *chip = p->chip;

    for (size_t i = 0; i < chip->dedicated_pins_count; i++) {
        const Pmb887xChipDedicatedPin *pin = &chip->dedicated_pins[i];

        if (strcmp(pin->name, name) == 0) {
            *line = pin->line;
            return soc_get_device(p, pin->module);
        }
    }
    return NULL;
}

static void soc_attach_dedicated_pins(Pmb887xSoc *p) {
    const Pmb887xChip *chip = p->chip;

    for (size_t i = 0; i < chip->dedicated_pins_count; i++) {
        const Pmb887xChipDedicatedPin *pin = &chip->dedicated_pins[i];
        PinNet *net = pin_net_list_find(p->nets, pin->name);
        unsigned members = 0;

        pin_net_foreach_member(net, soc_count_net_member, &members);
        if (members)
            pin_net_attach(net, soc_get_device(p, pin->module), pin->line, 0, &error_fatal);
    }
}

static void soc_realize(DeviceState *dev, Error **errp) {
    Pmb887xSoc *p = PMB887X_SOC(dev);
    const Pmb887xChip *chip = p->chip;

    if (!soc_realize_cpu(p, errp))
        return;
    if (!soc_init_memory(p, errp))
        return;

    for (size_t i = 0; i < chip->modules_count; i++) {
        if (!chip->modules[i].wrapper[0] && !soc_realize_module(p, i, errp))
            return;
    }

    DeviceState *gpio = soc_get_device(p, "GPIO");
    DeviceState *dmac = soc_get_device(p, "DMAC");
    for (size_t i = 0; i < chip->modules_count; i++) {
        soc_add_gpio_functions(gpio, p->modules[i], &chip->modules[i]);
        soc_connect_dma(dmac, p->modules[i], &chip->modules[i]);
    }
    soc_attach_dedicated_pins(p);
    if (!pin_net_list_realize(p->nets, errp) || !pin_groups_resolve(p->nets, errp))
        return;
    if (!memory_bus_resolve(MEMORY_BUS(qdev_get_child_bus(soc_get_device(p, "EBU"), "EBU")), p->nets, errp))
        return;

    if (p->memory_timing)
        pmb887x_memory_timing_init(CPU(p->cpu), soc_get_device(p, "CGU"), soc_get_device(p, "SCU"));
    qemu_register_reset(soc_cpu_reset, p);
}

static const Property soc_properties[] = {
    DEFINE_PROP_UINT32("revision", Pmb887xSoc, revision, 0),
    DEFINE_PROP_UINT32("uid0", Pmb887xSoc, uid[0], 0),
    DEFINE_PROP_UINT32("uid1", Pmb887xSoc, uid[1], 0),
    DEFINE_PROP_UINT32("uid2", Pmb887xSoc, uid[2], 0),
    DEFINE_PROP_BOOL("memory-timing", Pmb887xSoc, memory_timing, false),
    DEFINE_PROP_BOOL("stop-on-exception", Pmb887xSoc, stop_on_exception, false),
    DEFINE_PROP_BOOL("wait-for-serial", Pmb887xSoc, wait_for_serial, false),
};

static void soc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    BaseSocClass *sc = BASE_SOC_CLASS(klass);

    device_class_set_props(dc, soc_properties);
    dc->realize = soc_realize;
    sc->uarts = PMB887X_UARTS;
    sc->find_dedicated_pin = soc_find_dedicated_pin;
}

static void soc_chip_class_init(ObjectClass *klass, const void *data) {
    PMB887X_SOC_CLASS(klass)->chip = data;
}

static const TypeInfo soc_types[] = {
    {
        .name = TYPE_PMB887X_SOC,
        .parent = TYPE_BASE_SOC,
        .instance_size = sizeof(Pmb887xSoc),
        .instance_init = soc_init,
        .class_size = sizeof(Pmb887xSocClass),
        .class_init = soc_class_init,
        .abstract = true,
    },
    {
        .name = TYPE_PMB8875_SOC,
        .parent = TYPE_PMB887X_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb8875_chip,
    },
    {
        .name = TYPE_PMB8876_SOC,
        .parent = TYPE_PMB887X_SOC,
        .class_init = soc_chip_class_init,
        .class_data = &pmb8876_chip,
    },
};

DEFINE_TYPES(soc_types)
