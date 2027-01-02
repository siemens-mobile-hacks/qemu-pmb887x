/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "chip.h"
#include "hw/core/hw-error.h"
#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/split-irq.h"
#include "hw/ifx16/mod.h"
#include "hw/ifx16/soc.h"
#include "qapi/error.h"
#include "qemu/units.h"
#include "system/address-spaces.h"
#include "system/cpu-timers.h"
#include "system/debug-channel.h"
#include "system/reset.h"
#include "system/runstate.h"

#define ADDRESS_SPACE_SIZE (16 * MiB)
#define SEGMENT_SIZE (64 * KiB)
/* SYSCON.ROMS1 moves this part of the internal memory from the segment 0 to the segment 1. */
#define ROM_BLOCK_SIZE (32 * KiB)
/* The boot ROM loads the code from the serial port to this address and starts it there. */
#define WAIT_FOR_SERIAL_BASE 0xFA00

/* The internal registers and the RAM win over the X-Bus, which wins over the memory. */
enum DataSpacePriority {
    DATA_SPACE_MEMORY,
    DATA_SPACE_XBUS,
    DATA_SPACE_UNKNOWN,
    DATA_SPACE_INTERNAL,
};

struct C166Soc {
    BaseSoc parent_obj;

    char *cpu_type;
    bool has_machine_memory;
    bool wait_for_serial;
    bool is_power_on_reset;
    bool is_waiting_for_serial;
    Clock *fcpu;
    C166CPU *cpu;
    PinNetList *nets;
    qemu_irq reset_request;

    /* The internal memory above the external bus. */
    MemoryRegion memory;
    MemoryRegion rom_block;
    MemoryRegion brom;
    MemoryRegion sram;
    MemoryRegion sram_in_rom_block;
    MemoryRegion sram_above_rom_block;
    MemoryRegion code_memory;
    MemoryRegion code_iram;
    MemoryRegion code_iram_mirror;
    /*
     * Without segmentation the code comes from the internal memory one segment higher and wraps at its end.
     * The place of the ROM block shows the external bus. ROMEN disables only the ROM.
     */
    MemoryRegion code_unsegmented;
    MemoryRegion code_brom;
    MemoryRegion code_rom_block_bus;
    MemoryRegion code_sram_in_rom_block;
    MemoryRegion code_sram_above_rom_block;
    MemoryRegion code_sram_wrapped;
    MemoryRegion *xbus_modules;
    MemoryRegion *constants;
    DebugChannel dbg;
};

struct C166SocClass {
    BaseSocClass parent_class;

    const C166Chip *chip;
};

static const char *const C166_UARTS[] = { "ASC0", "ASC1", NULL };

/* Waits for a start bit on the pin RXD of the ASC0. The reset starts the disabled watchdog again. */
static const uint8_t WAIT_FOR_SERIAL_CODE[] = {
    0xA5, 0x5A, 0xA5, 0xA5,     /* diswdt */
    0x8A, 0xE8, 0xFE, 0x30,     /* jb     P7.3, the same instruction */
    0xB7, 0x48, 0xB7, 0xB7,     /* srst */
};

MemoryRegion *c166_soc_get_internal(C166Soc *soc) {
    return &soc->cpu->internal;
}

static bool has_module(C166Soc *soc, const char *name) {
    return base_soc_find_module(BASE_SOC(soc), name) != NULL;
}

static DeviceState *soc_get_module(C166Soc *soc, const char *name) {
    DeviceState *dev = base_soc_find_module(BASE_SOC(soc), name);

    if (!dev)
        hw_error("Unknown SoC device: %s", name);
    return dev;
}

static bool soc_map_memory(C166Soc *soc, Error **errp) {
    MemoryRegion *system = get_system_memory();
    DeviceState *unknown = qdev_new("c166-unknown");

    unknown->id = g_strdup("UNKNOWN");
    object_property_add_child(OBJECT(soc), "UNKNOWN", OBJECT(unknown));
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(unknown), errp))
        return false;
    sysbus_mmio_map_overlap(SYS_BUS_DEVICE(unknown), 0, C166_ESFR_BASE, DATA_SPACE_UNKNOWN);
    sysbus_mmio_map_overlap(SYS_BUS_DEVICE(unknown), 1, C166_SFR_BASE, DATA_SPACE_UNKNOWN);

    MemoryRegion *xbus = sysbus_mmio_get_region(SYS_BUS_DEVICE(soc_get_module(soc, "XBUS")), 0);

    memory_region_init_alias(&soc->code_memory, OBJECT(soc), "c166-soc.code", &soc->memory, 0, ADDRESS_SPACE_SIZE);
    memory_region_init_alias(&soc->code_iram, OBJECT(soc), "c166-soc.code-iram", &soc->cpu->iram, 0,
        memory_region_size(&soc->cpu->iram));

    memory_region_add_subregion_overlap(system, 0, &soc->memory, DATA_SPACE_MEMORY);
    memory_region_add_subregion_overlap(system, 0, xbus, DATA_SPACE_XBUS);
    memory_region_add_subregion_overlap(system, 0, &soc->cpu->internal, DATA_SPACE_INTERNAL);
    memory_region_add_subregion(system, C166_CODE_SPACE_BASE, &soc->code_memory);
    memory_region_add_subregion_overlap(system, C166_CODE_SPACE_BASE + C166_IRAM_BASE, &soc->code_iram, 1);
    if (soc->cpu->env.model->mirrors_iram) {
        memory_region_init_alias(&soc->code_iram_mirror, OBJECT(soc), "c166-soc.code-iram-mirror",
            &soc->cpu->iram_mirror, 0, C166_IRAM_MIRROR_SIZE);
        memory_region_add_subregion_overlap(system, C166_CODE_SPACE_BASE + C166_IRAM_MIRROR_BASE,
            &soc->code_iram_mirror, 1);
    }
    return true;
}

static void soc_enable_internal_memory(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;

    memory_region_transaction_begin();
    memory_region_set_enabled(&soc->rom_block, level);
    memory_region_set_enabled(&soc->code_brom, level);
    memory_region_set_enabled(&soc->sram_above_rom_block, level);
    memory_region_transaction_commit();
}

static void soc_select_rom_segment(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;
    uint32_t base = C166_SOC_GET_CLASS(soc)->chip->brom_base;

    memory_region_set_address(&soc->rom_block, level ? base + SEGMENT_SIZE : base);
}

static void soc_disable_segmentation(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;

    memory_region_set_enabled(&soc->code_unsegmented, level);
}

static void map_unsegmented_sram(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;
    MemoryRegion *code = &soc->code_unsegmented;
    uint32_t rom_block_end = chip->brom_base + SEGMENT_SIZE + ROM_BLOCK_SIZE;
    uint32_t last_segment = chip->sram_base + chip->sram_size - SEGMENT_SIZE;
    uint32_t sram_in_segment = chip->sram_base % SEGMENT_SIZE;
    uint32_t above_offset = rom_block_end + SEGMENT_SIZE - chip->sram_base;

    memory_region_init_alias(&soc->code_sram_in_rom_block, OBJECT(soc), "c166-soc.code-sram-in-rom-block", &soc->sram,
        0, ROM_BLOCK_SIZE - sram_in_segment);
    memory_region_init_alias(&soc->code_sram_above_rom_block, OBJECT(soc), "c166-soc.code-sram-above-rom-block",
        &soc->sram, above_offset, chip->sram_size - above_offset);
    memory_region_init_alias(&soc->code_sram_wrapped, OBJECT(soc), "c166-soc.code-sram-wrapped", &soc->sram, 0,
        SEGMENT_SIZE - sram_in_segment);
    memory_region_add_subregion(code, chip->sram_base - SEGMENT_SIZE, &soc->code_sram_in_rom_block);
    memory_region_add_subregion(code, rom_block_end, &soc->code_sram_above_rom_block);
    memory_region_add_subregion(code, last_segment + sram_in_segment, &soc->code_sram_wrapped);
}

static bool soc_create_sram(C166Soc *soc, Error **errp) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;
    uint32_t rom_block_base = chip->brom_base + SEGMENT_SIZE;
    uint32_t rom_block_end = rom_block_base + ROM_BLOCK_SIZE;
    uint32_t moved_size = rom_block_end - chip->sram_base;

    if (!memory_region_init_ram(&soc->sram, OBJECT(soc), "SRAM", chip->sram_size, errp))
        return false;
    memory_region_init_alias(&soc->sram_in_rom_block, OBJECT(soc), "c166-soc.sram-in-rom-block", &soc->sram, 0,
        moved_size);
    memory_region_init_alias(&soc->sram_above_rom_block, OBJECT(soc), "c166-soc.sram-above-rom-block", &soc->sram,
        moved_size, chip->sram_size - moved_size);
    memory_region_add_subregion(&soc->rom_block, chip->sram_base - rom_block_base, &soc->sram_in_rom_block);
    memory_region_add_subregion_overlap(&soc->memory, rom_block_end, &soc->sram_above_rom_block, 1);
    map_unsegmented_sram(soc);
    object_property_set_link(OBJECT(soc->cpu), "local-memory", OBJECT(&soc->sram), &error_abort);
    return true;
}

static bool soc_create_memory(C166Soc *soc, Error **errp) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;
    DeviceState *cpu = DEVICE(soc->cpu);
    MemoryRegion *bus = NULL;

    memory_region_init(&soc->memory, OBJECT(soc), "c166-soc.memory", ADDRESS_SPACE_SIZE);
    if (has_module(soc, "EBU")) {
        bus = sysbus_mmio_get_region(SYS_BUS_DEVICE(soc_get_module(soc, "EBU")), 0);
        memory_region_add_subregion(&soc->memory, 0, bus);
    }
    if (!chip->brom)
        return true;

    if (!memory_region_init_rom(&soc->brom, OBJECT(soc), "BROM", chip->brom_size, errp))
        return false;
    memcpy(memory_region_get_ram_ptr(&soc->brom), chip->brom, chip->brom_size);
    memory_region_init(&soc->rom_block, OBJECT(soc), "c166-soc.rom-block", ROM_BLOCK_SIZE);
    memory_region_add_subregion(&soc->rom_block, 0, &soc->brom);
    memory_region_add_subregion_overlap(&soc->memory, chip->brom_base, &soc->rom_block, 1);

    memory_region_init(&soc->code_unsegmented, OBJECT(soc), "c166-soc.code-unsegmented", ADDRESS_SPACE_SIZE);
    memory_region_set_enabled(&soc->code_unsegmented, false);
    memory_region_init_alias(&soc->code_brom, OBJECT(soc), "c166-soc.code-brom", &soc->brom, 0, chip->brom_size);
    memory_region_add_subregion(&soc->code_unsegmented, chip->brom_base, &soc->code_brom);
    memory_region_add_subregion_overlap(get_system_memory(), C166_CODE_SPACE_BASE, &soc->code_unsegmented, 1);
    if (bus) {
        uint32_t rom_block_base = chip->brom_base + SEGMENT_SIZE;

        memory_region_init_alias(&soc->code_rom_block_bus, OBJECT(soc), "c166-soc.code-rom-block-bus", bus,
            rom_block_base, ROM_BLOCK_SIZE);
        memory_region_add_subregion(&soc->code_unsegmented, rom_block_base, &soc->code_rom_block_bus);
    }
    if (chip->sram_size && !soc_create_sram(soc, errp))
        return false;
    qdev_connect_gpio_out_named(cpu, "ROMEN", 0, qemu_allocate_irq(soc_enable_internal_memory, soc, 0));
    qdev_connect_gpio_out_named(cpu, "ROMS1", 0, qemu_allocate_irq(soc_select_rom_segment, soc, 0));
    qdev_connect_gpio_out_named(cpu, "SGTDIS", 0, qemu_allocate_irq(soc_disable_segmentation, soc, 0));
    return true;
}

static void soc_create_modules(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->modules_count; i++) {
        const C166ChipModule *module = &chip->modules[i];
        DeviceState *dev = qdev_new(module->type);

        object_property_add_child(OBJECT(soc), module->name, OBJECT(dev));
        object_unref(OBJECT(dev));
        dev->id = g_strdup(module->name);
        if (module->id != 0 && object_property_find(OBJECT(dev), "module-id"))
            qdev_prop_set_uint32(dev, "module-id", module->id);
        if (object_property_find(OBJECT(dev), "module-width"))
            qdev_prop_set_uint32(dev, "module-width", module->width);
        if (object_property_find(OBJECT(dev), "hardware-version")) {
            qdev_prop_set_uint16(dev, "hardware-version", chip->dsp_hardware_version);
            qdev_prop_set_uint16(dev, "default-rom-version", chip->dsp_rom_version);
        }
    }
    for (size_t i = 0; i < chip->properties_count; i++) {
        const IfxProperty *property = &chip->properties[i];
        Object *module = OBJECT(soc_get_module(soc, property->device));

        object_property_parse(module, property->name, property->value, &error_abort);
    }
}

static Clock *soc_get_clock(C166Soc *soc, const char *name) {
    if (has_module(soc, "CGU"))
        return qdev_get_clock_out(soc_get_module(soc, "CGU"), name);
    return qdev_get_clock_in(DEVICE(soc), name);
}

static void soc_update_cpu_clock(void *opaque, ClockEvent _event) {
    C166Soc *soc = opaque;

    if (clock_is_enabled(soc->fcpu))
        cpu_clock_set_cpu_hz(clock_get_hz(soc->fcpu));
}

static void soc_connect_clocks(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->modules_count; i++) {
        const C166ChipModule *module = &chip->modules[i];

        if (module->clock[0])
            qdev_connect_clock_in(soc_get_module(soc, module->name), "clk", soc_get_clock(soc, module->clock));
    }

    soc->fcpu = clock_new(OBJECT(soc), "cpu-clock");
    clock_set_callback(soc->fcpu, soc_update_cpu_clock, soc, ClockUpdate);
    clock_set_source(soc->fcpu, soc_get_clock(soc, "FCPU"));
    soc_update_cpu_clock(soc, ClockUpdate);
}

static DeviceState *soc_get_wire_device(C166Soc *soc, const char *name) {
    return strcmp(name, "CPU") == 0 ? DEVICE(soc->cpu) : soc_get_module(soc, name);
}

static void soc_connect_wires(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->wires_count; i++) {
        const IfxWire *wire = &chip->wires[i];

        ifx_wiring_connect(wire, soc_get_wire_device(soc, wire->out_device), soc_get_wire_device(soc, wire->in_device));
    }
}

static PinPad *soc_get_pad(C166Soc *soc, const char *name) {
    return PIN_PAD(object_resolve_path_component(OBJECT(soc_get_module(soc, "PORT")), name));
}

static void soc_connect_pads(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->gpios_count; i++) {
        const C166ChipGpioFunction *fn = &chip->gpios[i];

        pin_pad_add_function(soc_get_pad(soc, fn->pad), fn->function, soc_get_module(soc, fn->module), fn->line, 0,
            fn->directions, fn->idle_level, &error_fatal);
    }
    for (size_t i = 0; i < chip->pads_count; i++) {
        const char *name = chip->pads[i].name;

        pin_pad_attach(soc_get_pad(soc, name), pin_net_list_find(soc->nets, name), &error_fatal);
    }
}

static void soc_count_net_member(PinNet *_net, DeviceState *_dev, const char *_line, int _n, void *opaque) {
    (*(unsigned *) opaque)++;
}

static void soc_attach_dedicated_pins(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->dedicated_pins_count; i++) {
        const C166ChipDedicatedPin *pin = &chip->dedicated_pins[i];
        PinNet *net = pin_net_list_find(soc->nets, pin->name);
        unsigned members = 0;

        pin_net_foreach_member(net, soc_count_net_member, &members);
        if (members)
            pin_net_attach(net, soc_get_module(soc, pin->module), pin->line, 0, &error_fatal);
    }
}

static DeviceState *soc_find_dedicated_pin(BaseSoc *base, const char *name, const char **line) {
    C166Soc *soc = C166_SOC(base);
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->dedicated_pins_count; i++) {
        const C166ChipDedicatedPin *pin = &chip->dedicated_pins[i];

        if (strcmp(pin->name, name) == 0) {
            *line = pin->line;
            return soc_get_module(soc, pin->module);
        }
    }
    return NULL;
}

static bool soc_resolve_nets(C166Soc *soc, Error **errp) {
    soc_connect_pads(soc);
    soc_attach_dedicated_pins(soc);
    if (!pin_net_list_realize(soc->nets, errp) || !pin_groups_resolve(soc->nets, errp))
        return false;
    if (!has_module(soc, "EBU"))
        return true;
    return memory_bus_resolve(MEMORY_BUS(qdev_get_child_bus(soc_get_module(soc, "EBU"), "EBU")), soc->nets, errp);
}

static void soc_create_xbus_modules(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    soc->xbus_modules = g_new0(MemoryRegion, chip->xbus_windows_count);
    for (size_t i = 0; i < chip->xbus_windows_count; i++) {
        const C166ChipXbusWindow *window = &chip->xbus_windows[i];
        MemoryRegion *modules = &soc->xbus_modules[i];
        g_autofree char *name = g_strdup_printf("window%d", window->window);

        memory_region_init(modules, OBJECT(soc), "c166-soc.xbus-modules", window->size);
        object_property_set_link(OBJECT(soc_get_module(soc, "XBUS")), name, OBJECT(modules), &error_abort);
    }
}

/* Finds the space where the register at the address lies, and its address there. */
static MemoryRegion *soc_find_register_space(C166Soc *soc, uint32_t *address) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    for (size_t i = 0; i < chip->xbus_windows_count; i++) {
        const C166ChipXbusWindow *window = &chip->xbus_windows[i];

        if (*address >= window->address && *address - window->address < window->size) {
            *address -= window->address;
            return &soc->xbus_modules[i];
        }
    }
    return &soc->cpu->internal;
}

static void soc_map_xbus_ram(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;
    uint32_t address = chip->xbus_ram_base;
    MemoryRegion *space = soc_find_register_space(soc, &address);
    MemoryRegion *ram = sysbus_mmio_get_region(SYS_BUS_DEVICE(soc_get_module(soc, chip->xbus_ram_module)), 1);

    memory_region_add_subregion(space, address, ram);
    object_property_set_link(OBJECT(soc->cpu), "xbus-ram", OBJECT(ram), &error_abort);
}

static uint64_t constant_read(void *opaque, hwaddr _offset, unsigned _size) {
    const C166ChipConstant *constant = opaque;

    return constant->value;
}

static void constant_write(void *_opaque, hwaddr _offset, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps constant_ops = {
    .read = constant_read,
    .write = constant_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl.min_access_size = 2,
    .impl.max_access_size = 2,
};

static void soc_create_constants(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    debug_channel_init_device(&soc->dbg, DEVICE(soc));
    soc->constants = g_new0(MemoryRegion, chip->constants_count);
    for (size_t i = 0; i < chip->constants_count; i++) {
        const C166ChipConstant *constant = &chip->constants[i];
        uint32_t address = constant->address;
        MemoryRegion *space = soc_find_register_space(soc, &address);

        memory_region_init_io(&soc->constants[i], OBJECT(soc), &constant_ops, (void *) constant, constant->name, 2);
        /* An access to another register can run a DSP that reads this one. */
        soc->constants[i].disable_reentrancy_guard = true;
        debug_channel_attach_mr(&soc->dbg, &soc->constants[i], constant->address);
        memory_region_add_subregion_overlap(space, address, &soc->constants[i], IFX16_REGISTER_PRIORITY + 1);
    }
}

/* The software reset of the waiting code must leave no trace, so the watchdog does not see it. */
static void soc_handle_software_reset(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;

    if (!soc->is_waiting_for_serial) {
        qemu_set_irq(qdev_get_gpio_in_named(soc_get_module(soc, "WDT"), "SRST", 0), level);
    } else if (level) {
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
    }
}

static void soc_start_waiting_for_serial(void *opaque) {
    C166Soc *soc = opaque;

    soc->is_waiting_for_serial = soc->is_power_on_reset;
    soc->is_power_on_reset = false;
    if (!soc->is_waiting_for_serial)
        return;

    address_space_write(&address_space_memory, WAIT_FOR_SERIAL_BASE, MEMTXATTRS_UNSPECIFIED, WAIT_FOR_SERIAL_CODE,
        sizeof(WAIT_FOR_SERIAL_CODE));
    cpu_set_pc(CPU(soc->cpu), WAIT_FOR_SERIAL_BASE);
}

static void soc_connect_core(C166Soc *soc) {
    DeviceState *cpu = DEVICE(soc->cpu);
    DeviceState *itc = soc_get_module(soc, "ITC");
    DeviceState *pec = soc_get_module(soc, "PEC");
    DeviceState *wdt = soc_get_module(soc, "WDT");
    static const char *const watchdog_signals[] = { "SRVWDT", "DISWDT", "EINIT" };

    object_property_set_link(OBJECT(cpu), "irq-controller", OBJECT(itc), &error_abort);
    object_property_set_link(OBJECT(itc), "cpu", OBJECT(cpu), &error_abort);
    object_property_set_link(OBJECT(itc), "pec", OBJECT(pec), &error_abort);
    object_property_set_link(OBJECT(pec), "cpu", OBJECT(cpu), &error_abort);
    qdev_connect_gpio_out_named(pec, "UPDATE", 0, qdev_get_gpio_in_named(itc, "PEC", 0));

    for (size_t i = 0; i < ARRAY_SIZE(watchdog_signals); i++) {
        const char *signal = watchdog_signals[i];
        qdev_connect_gpio_out_named(cpu, signal, 0, qdev_get_gpio_in_named(wdt, signal, 0));
    }
    qdev_connect_gpio_out_named(cpu, "SRST", 0, qemu_allocate_irq(soc_handle_software_reset, soc, 0));
    if (has_module(soc, "SCU"))
        split_irq_connect_gpio_out(cpu, "EINIT", 0, qdev_get_gpio_in_named(soc_get_module(soc, "SCU"), "EINIT", 0));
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

static void soc_map_module_memory(
    C166Soc *soc,
    DeviceState *dev,
    MemoryRegion *space,
    const C166ChipMmio *mmio,
    uint32_t address
) {
    MemoryRegion *memory = g_new0(MemoryRegion, 1);

    memory_region_init_alias(memory, OBJECT(soc), "c166-soc.module-memory",
        sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 0), mmio->offset, mmio->size);
    memory_region_add_subregion_overlap(space, address, memory, IFX16_REGISTER_PRIORITY);
}

static bool soc_realize_modules(C166Soc *soc, Error **errp) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;
    DeviceState *itc = soc_get_module(soc, "ITC");

    for (size_t i = 0; i < chip->modules_count; i++) {
        const C166ChipModule *module = &chip->modules[i];
        DeviceState *dev = soc_get_module(soc, module->name);
        bool is_ifx16 = object_dynamic_cast(OBJECT(dev), TYPE_IFX16_MODULE) != NULL;

        if (!sysbus_realize(SYS_BUS_DEVICE(dev), errp))
            return false;
        for (size_t j = 0; j < module->mmio_count; j++) {
            uint32_t address = module->mmio[j].addr;
            MemoryRegion *space = soc_find_register_space(soc, &address);
            bool is_sfr = space == &soc->cpu->internal;
            bool clears_other_byte = is_sfr && soc->cpu->env.model->clears_sfr_byte;

            if (is_ifx16) {
                ifx16_module_map(IFX16_MODULE(dev), space, module->mmio[j].offset, address, clears_other_byte);
            } else if (module->mmio[j].size) {
                soc_map_module_memory(soc, dev, space, &module->mmio[j], address);
            } else {
                ifx16_map_register(OBJECT(soc), sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 0), space,
                    module->mmio[j].offset, address, clears_other_byte);
            }
        }
        for (size_t j = 0; j < module->irqs_count; j++) {
            split_irq_connect_gpio_out(dev, is_ifx16 ? "irq" : SYSBUS_DEVICE_GPIO_IRQ, j,
                qdev_get_gpio_in_named(itc, "irq", module->irqs[j]));
        }
    }
    return true;
}

static void soc_realize(DeviceState *dev, Error **errp) {
    C166Soc *soc = C166_SOC(dev);

    if (!soc->cpu_type) {
        error_setg(errp, "property 'cpu-type' must be set");
        return;
    }
    if (soc->wait_for_serial && !C166_SOC_GET_CLASS(soc)->chip->brom) {
        error_setg(errp, "'wait-for-serial' needs a chip with a boot ROM");
        return;
    }

    Object *cpu = object_new(soc->cpu_type);
    object_property_add_child(OBJECT(soc), "cpu", cpu);
    object_unref(cpu);
    soc->cpu = C166_CPU(cpu);

    soc_connect_core(soc);
    soc_connect_power_down(soc);
    soc_connect_wires(soc);
    soc_connect_clocks(soc);
    soc_create_xbus_modules(soc);
    if (!soc_create_memory(soc, errp))
        return;
    if (C166_SOC_GET_CLASS(soc)->chip->xbus_ram_module)
        soc_map_xbus_ram(soc);
    if (!qdev_realize(DEVICE(cpu), NULL, errp))
        return;

    qemu_register_resettable(cpu);
    if (soc->wait_for_serial)
        qemu_register_reset(soc_start_waiting_for_serial, soc);
    soc_create_constants(soc);
    if (!soc_realize_modules(soc, errp) || !soc_resolve_nets(soc, errp))
        return;
    if (!soc->has_machine_memory)
        soc_map_memory(soc, errp);
}

static void soc_set_nmi(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;

    qemu_set_irq(qdev_get_gpio_in_named(DEVICE(soc->cpu), "NMI", 0), level);
}

static void soc_handle_reset_request(void *opaque, int _n, int level) {
    C166Soc *soc = opaque;

    if (!level)
        soc->is_power_on_reset = true;
    qemu_set_irq(soc->reset_request, level);
}

static void soc_init_nets(C166Soc *soc) {
    const C166Chip *chip = C166_SOC_GET_CLASS(soc)->chip;

    soc->nets = pin_net_list_new(OBJECT(soc), "nets");
    for (size_t i = 0; i < chip->pads_count; i++)
        pin_net_list_get(soc->nets, chip->pads[i].name);
    for (size_t i = 0; i < chip->dedicated_pins_count; i++)
        pin_net_list_get(soc->nets, chip->dedicated_pins[i].name);
}

static void soc_init(Object *obj) {
    static const char *const clocks[] = { "FCPU", "FGPT", "FASC0" };
    C166Soc *soc = C166_SOC(obj);
    DeviceState *dev = DEVICE(obj);
    const char *cpu_model = C166_SOC_GET_CLASS(soc)->chip->cpu_model;

    soc->is_power_on_reset = true;
    if (cpu_model)
        soc->cpu_type = g_strdup_printf(C166_CPU_TYPE_NAME("%s"), cpu_model);
    for (size_t i = 0; i < ARRAY_SIZE(clocks); i++)
        qdev_init_clock_in(dev, clocks[i], NULL, NULL, 0);
    qdev_init_gpio_in_named(dev, soc_set_nmi, "NMI", 1);
    qdev_init_gpio_out_named(dev, &soc->reset_request, "RESET_REQUEST", 1);
    soc_create_modules(soc);
    soc_init_nets(soc);
    if (has_module(soc, "SCU")) {
        qdev_connect_gpio_out_named(soc_get_module(soc, "SCU"), "RESET_REQUEST", 0,
            qemu_allocate_irq(soc_handle_reset_request, soc, 0));
    }
}

static const Property soc_properties[] = {
    DEFINE_PROP_STRING("cpu-type", C166Soc, cpu_type),
    DEFINE_PROP_BOOL("machine-memory", C166Soc, has_machine_memory, false),
    DEFINE_PROP_BOOL("wait-for-serial", C166Soc, wait_for_serial, false),
};

static void soc_class_init(ObjectClass *oc, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(oc);

    dc->realize = soc_realize;
    BASE_SOC_CLASS(oc)->uarts = C166_UARTS;
    BASE_SOC_CLASS(oc)->find_dedicated_pin = soc_find_dedicated_pin;
    device_class_set_props(dc, soc_properties);
}

static void soc_chip_class_init(ObjectClass *oc, const void *data) {
    C166_SOC_CLASS(oc)->chip = data;
}

static const TypeInfo soc_types[] = {
    {
        .name = TYPE_C166_SOC,
        .parent = TYPE_BASE_SOC,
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
