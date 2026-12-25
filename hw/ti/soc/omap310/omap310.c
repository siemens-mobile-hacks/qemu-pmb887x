/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "cpu.h"
#include "hw/core/base-soc.h"
#include "hw/core/hw-error.h"
#include "hw/core/memory-bus.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/split-irq.h"
#include "hw/core/sysbus.h"
#include "qobject/qlist.h"
#include "system/address-spaces.h"
#include "system/cpu-timers.h"
#include "system/debug-channel.h"
#include "system/reset.h"

#include "chip.h"

#define TYPE_OMAP310_SOC "omap310"
#define TYPE_OMAP310_UNKNOWN "omap310-unknown"
#define OMAP310_IH_LINES 32

OBJECT_DECLARE_SIMPLE_TYPE(Omap310Soc, OMAP310_SOC)
OBJECT_DECLARE_SIMPLE_TYPE(Omap310Unknown, OMAP310_UNKNOWN)

struct Omap310Soc {
    BaseSoc parent_obj;
    ARMCPU *cpu;
    DeviceState **modules;
    PinNetList *nets;
    MemoryRegion sram;
    bool stop_on_exception;
    bool wait_for_serial;
    bool is_power_on_reset;
};

static const char *const OMAP310_UARTS[] = { "UART1", "UART2", "UART3", NULL };

/* Sets up UART1 for 115200 baud, waits for the first received byte and jumps to the reset vector in flash. */
static const uint8_t WAIT_FOR_SERIAL_CODE[] = {
    0x54, 0x00, 0x9f, 0xe5,     /* ldr   r0, =0xFFFECE00 (CLKM) */
    0x08, 0x10, 0x90, 0xe5,     /* ldr   r1, [r0, #0x08] (ARM_IDLECT2) */
    0x02, 0x10, 0x81, 0xe3,     /* orr   r1, r1, #0x02 (EN_XORPCK) */
    0x08, 0x10, 0x80, 0xe5,     /* str   r1, [r0, #0x08] */
    0x01, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x01 (PER_EN) */
    0x14, 0x10, 0x80, 0xe5,     /* str   r1, [r0, #0x14] (ARM_RSTCT2) */
    0x40, 0x00, 0x9f, 0xe5,     /* ldr   r0, =0xFFFB0000 (UART1) */
    0x01, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x01 */
    0x4c, 0x10, 0xc0, 0xe5,     /* strb  r1, [r0, #0x4C] (OSC_12M_SEL) */
    0x80, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x80 (DIV_EN) */
    0x0c, 0x10, 0xc0, 0xe5,     /* strb  r1, [r0, #0x0C] (LCR) */
    0x01, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x01 */
    0x00, 0x10, 0xc0, 0xe5,     /* strb  r1, [r0, #0x00] (DLL) */
    0x00, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x00 */
    0x04, 0x10, 0xc0, 0xe5,     /* strb  r1, [r0, #0x04] (DLH) */
    0x03, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x03 (8 data bits) */
    0x0c, 0x10, 0xc0, 0xe5,     /* strb  r1, [r0, #0x0C] (LCR) */
    0x00, 0x10, 0xa0, 0xe3,     /* mov   r1, #0x00 (UART mode) */
    0x20, 0x10, 0xc0, 0xe5,     /* strb  r1, [r0, #0x20] (MDR1) */
    0x14, 0x10, 0xd0, 0xe5,     /* ldrb  r1, [r0, #0x14] (LSR) */
    0x01, 0x00, 0x11, 0xe3,     /* tst   r1, #0x01 (RX_FIFO_E) */
    0xfc, 0xff, 0xff, 0x0a,     /* beq   the ldrb above */
    0x00, 0xf0, 0xa0, 0xe3,     /* mov   pc, #0 */
    0x00, 0xce, 0xfe, 0xff,     /* .word 0xFFFECE00 */
    0x00, 0x00, 0xfb, 0xff,     /* .word 0xFFFB0000 */
};

struct Omap310Unknown {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
};

/* The realize position of a SoC device; the CPU is realized before all modules. */
static int soc_get_index(const char *name) {
    if (strcmp(name, "CPU") == 0)
        return -1;
    for (size_t i = 0; i < omap310_chip.modules_count; i++) {
        if (strcmp(omap310_chip.modules[i].name, name) == 0)
            return i;
    }
    hw_error("Unknown SoC device: %s", name);
}

static DeviceState *soc_get_device(Omap310Soc *p, const char *name) {
    int index = soc_get_index(name);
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

/* SPRS197D Table 3-73: lines 0-31 enter the level-1 handler, lines 32-63 the level-2 handler. */
static qemu_irq soc_get_irq(Omap310Soc *p, int irq) {
    DeviceState *ih = soc_get_device(p, irq < OMAP310_IH_LINES ? "IH1" : "IH2");
    return qdev_get_gpio_in(ih, irq % OMAP310_IH_LINES);
}

static void soc_cpu_clock_update(void *opaque, ClockEvent _event) {
    cpu_clock_set_cpu_hz(clock_get_hz(opaque));
}

static void soc_init(Object *obj) {
    Omap310Soc *p = OMAP310_SOC(obj);

    p->cpu = ARM_CPU(object_new(ARM_CPU_TYPE_NAME("ti925t")));
    object_property_add_child(obj, "cpu", OBJECT(p->cpu));
    object_unref(OBJECT(p->cpu));

    p->modules = g_new0(DeviceState *, omap310_chip.modules_count);
    for (size_t i = 0; i < omap310_chip.modules_count; i++) {
        const Omap310ChipModule *mod = &omap310_chip.modules[i];
        DeviceState *dev = qdev_new(mod->type);

        object_property_add_child(obj, mod->name, OBJECT(dev));
        dev->id = g_strdup(mod->name);
        p->modules[i] = dev;
    }
    for (size_t i = 0; i < omap310_chip.props_count; i++) {
        const Omap310ChipProp *prop = &omap310_chip.props[i];
        object_property_parse(OBJECT(soc_get_device(p, prop->module)), prop->name, prop->value, &error_abort);
    }

    p->is_power_on_reset = true;
    p->nets = pin_net_list_new(obj, "nets");
    for (size_t i = 0; i < omap310_chip.dedicated_pins_count; i++)
        pin_net_list_get(p->nets, omap310_chip.dedicated_pins[i].name);
    for (size_t i = 0; i < omap310_chip.pads_count; i++)
        pin_net_list_get(p->nets, omap310_chip.pads[i].name);
}

static bool soc_init_memory(Omap310Soc *p, Error **errp) {
    DeviceState *unknown = qdev_new(TYPE_OMAP310_UNKNOWN);
    unknown->id = g_strdup("UNKNOWN");
    object_property_add_child(OBJECT(p), "UNKNOWN", OBJECT(unknown));
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(unknown), errp))
        return false;
    MemoryRegion *unknown_mmio = sysbus_mmio_get_region(SYS_BUS_DEVICE(unknown), 0);
    memory_region_add_subregion_overlap(get_system_memory(), 0, unknown_mmio, -1000);

    if (!memory_region_init_ram(&p->sram, OBJECT(p), "IMIF", omap310_chip.sram_size, errp))
        return false;
    memory_region_add_subregion(get_system_memory(), omap310_chip.sram_base, &p->sram);
    return true;
}

static void soc_wire(Omap310Soc *p, const Omap310ChipWire *wire) {
    DeviceState *out = soc_get_device(p, wire->out_device);
    DeviceState *in = soc_get_device(p, wire->in_device);

    switch (wire->kind) {
        case OMAP310_CHIP_CONNECT:
            soc_connect_gpio_out(out, wire->out_line, wire->out_n, soc_get_gpio_in(in, wire->in_line, wire->in_n));
            break;
        case OMAP310_CHIP_CLOCK:
            qdev_connect_clock_in(in, wire->in_line, qdev_get_clock_out(out, wire->out_line));
            break;
        case OMAP310_CHIP_LINK:
            object_property_set_link(OBJECT(out), wire->out_line, OBJECT(in), &error_abort);
            break;
    }
}

/* Clocks and links are made before the device they feed realizes, GPIO wires once both ends are realized. */
static bool soc_wire_is_due(const Omap310ChipWire *wire, int index, bool realized) {
    int out = soc_get_index(wire->out_device);
    int in = soc_get_index(wire->in_device);

    switch (wire->kind) {
        case OMAP310_CHIP_CLOCK:
            return !realized && in == index;
        case OMAP310_CHIP_LINK:
            return !realized && out == index;
        case OMAP310_CHIP_CONNECT:
            return realized && MAX(out, in) == index;
    }
    g_assert_not_reached();
}

static void soc_wire_due(Omap310Soc *p, int index, bool realized) {
    for (size_t i = 0; i < omap310_chip.wires_count; i++) {
        if (soc_wire_is_due(&omap310_chip.wires[i], index, realized))
            soc_wire(p, &omap310_chip.wires[i]);
    }
}

static int soc_get_config_bit(int offset, int bit) {
    return offset < 0 ? -1 : offset * 8 + bit;
}

/* A pad drives its pin in the multiplexer values that drive low and in those of a module output. */
static uint32_t soc_get_pad_drive_modes(const Omap310ChipPad *pad) {
    uint32_t modes = pad->low_modes;

    for (size_t i = 0; i < pad->functions_count; i++) {
        if (pad->functions[i].directions & PIN_PAD_OUTPUT)
            modes |= BIT(pad->functions[i].mode);
    }
    return modes;
}

static void soc_configure_config(DeviceState *config) {
    QList *names = qlist_new();
    QList *mux = qlist_new();
    QList *pulldown = qlist_new();
    QList *pull = qlist_new();
    QList *drive_modes = qlist_new();

    for (size_t i = 0; i < omap310_chip.pads_count; i++) {
        const Omap310ChipPad *pad = &omap310_chip.pads[i];

        qlist_append_str(names, pad->name);
        qlist_append_int(mux, soc_get_config_bit(pad->mux_offset, pad->mux_shift));
        qlist_append_int(pulldown, soc_get_config_bit(pad->pulldown_offset, pad->pulldown_bit));
        qlist_append_int(pull, pad->pull);
        qlist_append_int(drive_modes, soc_get_pad_drive_modes(pad));
    }
    qdev_prop_set_array(config, "pad-names", names);
    qdev_prop_set_array(config, "pad-mux", mux);
    qdev_prop_set_array(config, "pad-pulldown", pulldown);
    qdev_prop_set_array(config, "pad-pull", pull);
    qdev_prop_set_array(config, "pad-drive-modes", drive_modes);
}

static void soc_prepare_module(Omap310Soc *p, size_t index) {
    const Omap310ChipModule *mod = &omap310_chip.modules[index];
    SysBusDevice *sbd = SYS_BUS_DEVICE(p->modules[index]);

    sysbus_mmio_map(sbd, 0, mod->base);
    for (size_t i = 0; i < omap310_chip.mmio_count; i++) {
        if (strcmp(omap310_chip.mmio[i].module, mod->name) == 0)
            sysbus_mmio_map(sbd, omap310_chip.mmio[i].index, omap310_chip.mmio[i].addr);
    }
    if (mod->clock[0])
        qdev_connect_clock_in(DEVICE(sbd), "clk", qdev_get_clock_out(soc_get_device(p, "CLKM"), mod->clock));
    for (size_t i = 0; i < mod->irqs_count; i++)
        sysbus_connect_irq(sbd, i, soc_get_irq(p, mod->irqs[i]));
    if (strcmp(mod->name, "CONFIG") == 0) {
        soc_configure_config(DEVICE(sbd));
    } else if (strcmp(mod->name, "DMA") == 0) {
        object_property_set_link(OBJECT(sbd), "downstream", OBJECT(get_system_memory()), &error_abort);
    }
    soc_wire_due(p, index, false);
}

static void soc_start_cpu_clock(DeviceState *clkm) {
    Clock *cpu_clock = clock_new(OBJECT(clkm), "cpu-clock");

    clock_set_callback(cpu_clock, soc_cpu_clock_update, cpu_clock, ClockUpdate);
    clock_set_source(cpu_clock, qdev_get_clock_out(clkm, "ARM_CK"));
    soc_cpu_clock_update(cpu_clock, ClockUpdate);
}

/* SPRU678A section 3.4.3: the MPU takes an interrupt of the level-1 handler once CLKM restarts its clock. */
static void soc_start_module(Omap310Soc *p, const char *name, DeviceState *dev) {
    DeviceState *clkm = soc_get_device(p, "CLKM");

    if (strcmp(name, "CLKM") == 0) {
        soc_start_cpu_clock(dev);
        qdev_connect_gpio_out_named(dev, "MPU", 0, qdev_get_gpio_in(DEVICE(p->cpu), ARM_CPU_IRQ));
        qdev_connect_gpio_out_named(dev, "MPU", 1, qdev_get_gpio_in(DEVICE(p->cpu), ARM_CPU_FIQ));
    } else if (strcmp(name, "IH1") == 0) {
        sysbus_connect_irq(SYS_BUS_DEVICE(dev), 0, qdev_get_gpio_in_named(clkm, "INTH", 0));
        sysbus_connect_irq(SYS_BUS_DEVICE(dev), 1, qdev_get_gpio_in_named(clkm, "INTH", 1));
    }
}

static bool soc_realize_module(Omap310Soc *p, size_t index, Error **errp) {
    soc_prepare_module(p, index);
    if (!sysbus_realize_and_unref(SYS_BUS_DEVICE(p->modules[index]), errp))
        return false;
    soc_start_module(p, omap310_chip.modules[index].name, p->modules[index]);
    soc_wire_due(p, index, true);
    return true;
}

static void soc_connect_pads(Omap310Soc *p) {
    DeviceState *config = soc_get_device(p, "CONFIG");

    for (size_t i = 0; i < omap310_chip.pads_count; i++) {
        const Omap310ChipPad *chip_pad = &omap310_chip.pads[i];
        PinPad *pad = PIN_PAD(object_resolve_path_component(OBJECT(config), chip_pad->name));

        for (size_t j = 0; j < chip_pad->functions_count; j++) {
            const Omap310ChipPadFunction *fn = &chip_pad->functions[j];
            pin_pad_add_function(pad, fn->mode, soc_get_device(p, fn->module), fn->line, 0, fn->directions,
                fn->idle_level, &error_fatal);
        }
        pin_net_attach(pin_net_list_find(p->nets, chip_pad->name), DEVICE(pad), PIN_PAD_LINE, 0, &error_fatal);
    }
}

static void soc_count_net_member(PinNet *_net, DeviceState *_dev, const char *_line, int _n, void *opaque) {
    (*(unsigned *) opaque)++;
}

static DeviceState *soc_find_dedicated_pin(BaseSoc *soc, const char *name, const char **line) {
    Omap310Soc *p = OMAP310_SOC(soc);

    for (size_t i = 0; i < omap310_chip.dedicated_pins_count; i++) {
        const Omap310ChipDedicatedPin *pin = &omap310_chip.dedicated_pins[i];

        if (strcmp(pin->name, name) == 0) {
            *line = pin->line;
            return soc_get_device(p, pin->module);
        }
    }
    return NULL;
}

static void soc_attach_dedicated_pins(Omap310Soc *p) {
    for (size_t i = 0; i < omap310_chip.dedicated_pins_count; i++) {
        const Omap310ChipDedicatedPin *pin = &omap310_chip.dedicated_pins[i];
        PinNet *net = pin_net_list_find(p->nets, pin->name);
        unsigned members = 0;

        if (pin->pull != OMAP310_PULL_NONE)
            pin_net_pull(net, pin->pull == OMAP310_PULL_PULLUP);
        pin_net_foreach_member(net, soc_count_net_member, &members);
        if (members || pin->pull != OMAP310_PULL_NONE)
            pin_net_attach(net, soc_get_device(p, pin->module), pin->line, 0, &error_fatal);
    }
}

/* The code waiting for the serial port runs from the internal SRAM, whose content is undefined at power-on. */
static void soc_cpu_reset(void *opaque) {
    Omap310Soc *p = opaque;
    CPUState *cpu = CPU(p->cpu);
    bool waits_for_serial = p->wait_for_serial && p->is_power_on_reset;

    cpu_reset(cpu);
    if (waits_for_serial) {
        address_space_write(&address_space_memory, omap310_chip.sram_base, MEMTXATTRS_UNSPECIFIED,
            WAIT_FOR_SERIAL_CODE, sizeof(WAIT_FOR_SERIAL_CODE));
        cpu_set_pc(cpu, omap310_chip.sram_base);
    }
    p->is_power_on_reset = false;
}

static void soc_realize(DeviceState *dev, Error **errp) {
    Omap310Soc *p = OMAP310_SOC(dev);

    object_property_set_bool(OBJECT(p->cpu), "stop-on-exception", p->stop_on_exception, &error_abort);
    if (!qdev_realize(DEVICE(p->cpu), NULL, errp))
        return;
    if (!soc_init_memory(p, errp))
        return;

    for (size_t i = 0; i < omap310_chip.modules_count; i++) {
        if (!soc_realize_module(p, i, errp))
            return;
    }

    soc_connect_pads(p);
    soc_attach_dedicated_pins(p);
    if (!pin_net_list_realize(p->nets, errp) || !pin_groups_resolve(p->nets, errp))
        return;
    DeviceState *tc = soc_get_device(p, "TC");
    if (!memory_bus_resolve(MEMORY_BUS(qdev_get_child_bus(tc, "EMIFS")), p->nets, errp))
        return;
    if (!memory_bus_resolve(MEMORY_BUS(qdev_get_child_bus(tc, "EMIFF")), p->nets, errp))
        return;
    qemu_register_reset(soc_cpu_reset, p);
}

static const Property soc_properties[] = {
    DEFINE_PROP_BOOL("stop-on-exception", Omap310Soc, stop_on_exception, false),
    DEFINE_PROP_BOOL("wait-for-serial", Omap310Soc, wait_for_serial, false),
};

static void soc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    BaseSocClass *sc = BASE_SOC_CLASS(klass);

    device_class_set_props(dc, soc_properties);
    dc->realize = soc_realize;
    sc->uarts = OMAP310_UARTS;
    sc->find_dedicated_pin = soc_find_dedicated_pin;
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
    Omap310Unknown *p = OMAP310_UNKNOWN(obj);

    memory_region_init_io(&p->mmio, obj, &unknown_io_ops, p, TYPE_OMAP310_UNKNOWN, 0x100000000);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
}

static void unknown_realize(DeviceState *dev, Error **_errp) {
    Omap310Unknown *p = OMAP310_UNKNOWN(dev);

    debug_channel_init_device(&p->dbg, dev);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void unknown_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->realize = unknown_realize;
}

static const TypeInfo soc_types[] = {
    {
        .name = TYPE_OMAP310_SOC,
        .parent = TYPE_BASE_SOC,
        .instance_size = sizeof(Omap310Soc),
        .instance_init = soc_init,
        .class_init = soc_class_init,
    },
    {
        .name = TYPE_OMAP310_UNKNOWN,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(Omap310Unknown),
        .instance_init = unknown_init,
        .class_init = unknown_class_init,
    },
};

DEFINE_TYPES(soc_types)
