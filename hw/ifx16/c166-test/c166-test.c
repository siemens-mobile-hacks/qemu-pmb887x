/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "hw/core/boards.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/core/sysbus.h"
#include "hw/ifx16/soc.h"
#include "loader.h"
#include "qapi/error.h"
#include "qemu/units.h"
#include "sfr-storage.h"
#include "system/address-spaces.h"
#include "system/reset.h"
#include "system/system.h"

#define TYPE_C166_TEST_MACHINE MACHINE_TYPE_NAME("c166-test")
OBJECT_DECLARE_SIMPLE_TYPE(C166TestMachine, C166_TEST_MACHINE)

#define SFR_STORAGE_PRIORITY 1
#define INTERNAL_PRIORITY 2
#define FCPU_HZ (20 * 1000 * 1000)
/* With the smallest prescaler T3 counts instructions under -icount shift=0. */
#define FGPT_HZ 8000000000ULL
/* The tests print a lot, so the characters are far shorter than on a real line. */
#define FASC0_HZ 4000000000ULL
#define ASC0_CON 0x10
#define ASC0_CON_RUNNING 0x8011

typedef struct TestProfile {
    const char *name;
    const char *soc_type;
} TestProfile;

struct C166TestMachine {
    MachineState parent_obj;

    MemoryRegion code_space;
    C166Soc *soc;
    const TestProfile *profile;
    bool is_nmi_active;
};

static const TestProfile profiles[] = {
    { "pmb78xx", TYPE_PMB78XX_SOC },
    { "pmb7850", TYPE_PMB7850_SOC },
    { "pmb7860", TYPE_PMB7860_SOC },
    { "pmb7870", TYPE_PMB7870_SOC },
    { "pmb7880", TYPE_PMB7880_SOC },
};

static const char *soc_type(const C166TestMachine *machine, const char *cpu_type) {
    if (machine->profile)
        return machine->profile->soc_type;
    return g_str_equal(cpu_type, C166_CPU_TYPE_NAME("super10")) ? TYPE_SUPER10_SOC : TYPE_C167_SOC;
}

static void connect_clock(C166TestMachine *machine, const char *input, uint64_t period) {
    Clock *clock = clock_new(OBJECT(machine), input);

    clock_set(clock, period);
    qdev_connect_clock_in(DEVICE(machine->soc), input, clock);
}

static void connect_serial(DeviceState *soc) {
    DeviceState *asc0 = base_soc_find_module(BASE_SOC(soc), "ASC0");

    if (!serial_hd(0))
        return;

    DeviceState *bridge = qdev_new("uart-chardev");
    qdev_prop_set_chr(bridge, "chardev", serial_hd(0));
    qdev_realize_and_unref(bridge, qdev_get_child_bus(asc0, "UART"), &error_fatal);
}

static void create_soc(C166TestMachine *machine) {
    const char *cpu_type = MACHINE(machine)->cpu_type;
    DeviceState *soc = qdev_new(soc_type(machine, cpu_type));

    machine->soc = C166_SOC(soc);
    object_property_add_child(OBJECT(machine), "soc", OBJECT(soc));
    qdev_prop_set_string(soc, "cpu-type", cpu_type);
    qdev_prop_set_bit(soc, "machine-memory", true);
    connect_clock(machine, "FCPU", CLOCK_PERIOD_FROM_HZ(FCPU_HZ));
    connect_clock(machine, "FGPT", CLOCK_PERIOD_FROM_HZ(FGPT_HZ));
    connect_clock(machine, "FASC0", CLOCK_PERIOD_FROM_HZ(FASC0_HZ));
    qdev_realize_and_unref(soc, NULL, &error_fatal);
    connect_serial(soc);
    qemu_set_irq(qdev_get_gpio_in_named(soc, "NMI", 0), machine->is_nmi_active);
}

static void map_memory(C166TestMachine *machine) {
    MemoryRegion *system = get_system_memory();
    MemoryRegion *ram = MACHINE(machine)->ram;
    uint64_t ram_size = memory_region_size(ram);
    DeviceState *storage = sysbus_create_simple(TYPE_C166_TEST_SFR, -1, NULL);

    memory_region_add_subregion(system, 0, ram);
    memory_region_init_alias(&machine->code_space, OBJECT(machine), "c166-test.code", ram, 0, ram_size);
    memory_region_add_subregion(system, C166_CODE_SPACE_BASE, &machine->code_space);
    memory_region_add_subregion_overlap(system, 0, c166_soc_get_internal(machine->soc), INTERNAL_PRIORITY);
    sysbus_mmio_map_overlap(SYS_BUS_DEVICE(storage), 0, C166_ESFR_BASE, SFR_STORAGE_PRIORITY);
    sysbus_mmio_map_overlap(SYS_BUS_DEVICE(storage), 1, C166_SFR_BASE, SFR_STORAGE_PRIORITY);
}

static void c166_test_init(MachineState *ms) {
    C166TestMachine *machine = C166_TEST_MACHINE(ms);

    create_soc(machine);
    map_memory(machine);
    if (ms->kernel_filename)
        c166_test_load_image(ms->kernel_filename, ms->ram, &error_fatal);
}

/*
 * The programs only write characters, so the transmitter has to run after a reset. The chips without a boot ROM do
 * not show the control register to the programs, which expect plain storage at its address.
 */
static void c166_test_reset(MachineState *ms, ResetType type) {
    C166TestMachine *machine = C166_TEST_MACHINE(ms);

    qemu_devices_reset(type);
    if (!machine->profile || g_str_equal(machine->profile->soc_type, TYPE_PMB78XX_SOC)) {
        DeviceState *asc0 = base_soc_find_module(BASE_SOC(machine->soc), "ASC0");
        MemoryRegion *registers = sysbus_mmio_get_region(SYS_BUS_DEVICE(asc0), 0);

        memory_region_dispatch_write(registers, ASC0_CON, ASC0_CON_RUNNING, MO_LEUW, MEMTXATTRS_UNSPECIFIED);
    }
}

static char *get_peripheral_profile(Object *obj, Error **_errp) {
    const TestProfile *profile = C166_TEST_MACHINE(obj)->profile;

    return g_strdup(profile ? profile->name : "c167");
}

static void set_peripheral_profile(Object *obj, const char *value, Error **errp) {
    C166TestMachine *machine = C166_TEST_MACHINE(obj);

    if (g_str_equal(value, "c167")) {
        machine->profile = NULL;
        return;
    }
    for (size_t i = 0; i < ARRAY_SIZE(profiles); i++) {
        if (g_str_equal(value, profiles[i].name)) {
            machine->profile = &profiles[i];
            return;
        }
    }
    error_setg(errp, "peripheral-profile must be 'c167', 'pmb78xx', 'pmb7850', 'pmb7860', 'pmb7870' or 'pmb7880'");
}

static bool get_nmi_active(Object *obj, Error **_errp) {
    return C166_TEST_MACHINE(obj)->is_nmi_active;
}

static void set_nmi_active(Object *obj, bool value, Error **_errp) {
    C166TestMachine *machine = C166_TEST_MACHINE(obj);

    machine->is_nmi_active = value;
    if (machine->soc)
        qemu_set_irq(qdev_get_gpio_in_named(DEVICE(machine->soc), "NMI", 0), value);
}

static void c166_test_class_init(ObjectClass *oc, const void *_data) {
    MachineClass *mc = MACHINE_CLASS(oc);

    mc->desc = "C166 instruction set test machine";
    mc->init = c166_test_init;
    mc->reset = c166_test_reset;
    mc->max_cpus = 1;
    mc->default_cpu_type = C166_CPU_TYPE_NAME("c167");
    mc->default_ram_size = 16 * MiB;
    mc->default_ram_id = "c166-test.ram";
    object_class_property_add_str(oc, "peripheral-profile", get_peripheral_profile, set_peripheral_profile);
    object_class_property_set_description(oc, "peripheral-profile",
        "Register map of the peripherals: c167, pmb78xx, pmb7850, pmb7860, pmb7870 or pmb7880");
    object_class_property_add_bool(oc, "nmi-active", get_nmi_active, set_nmi_active);
    object_class_property_set_description(oc, "nmi-active", "Level of the NMI pin");
}

static const TypeInfo c166_test_type = {
    .name = TYPE_C166_TEST_MACHINE,
    .parent = TYPE_MACHINE,
    .instance_size = sizeof(C166TestMachine),
    .class_init = c166_test_class_init,
};

static void c166_test_register_types(void) {
    type_register_static(&c166_test_type);
}

type_init(c166_test_register_types)
