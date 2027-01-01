/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/ifx16/mod.h"
#include "hw/ifx16/pec.h"
#include "hw/core/qdev-clock.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"

typedef struct Ifx16Mapping {
    MemoryRegion region;
    Ifx16Module *module;
    const Ifx16ModuleClass *module_class;
    uint32_t offset;
    bool clears_other_byte;
} Ifx16Mapping;

static uint64_t module_read(void *opaque, hwaddr addr, unsigned size) {
    Ifx16Mapping *mapping = opaque;
    uint32_t value = mapping->module_class->read(mapping->module, mapping->offset + (addr & ~1));

    return extract32(value, (addr & 1) * 8, size * 8);
}

static void module_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    Ifx16Mapping *mapping = opaque;
    const Ifx16ModuleClass *mc = mapping->module_class;
    uint32_t offset = mapping->offset + (addr & ~1);

    if (size == 1) {
        uint32_t other_byte = mapping->clears_other_byte ? 0 : mc->read(mapping->module, offset);
        value = deposit32(other_byte, (addr & 1) * 8, 8, value);
    }
    mc->write(mapping->module, offset, value);
}

static const MemoryRegionOps module_ops = {
    .read = module_read,
    .write = module_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid.min_access_size = 1,
    .valid.max_access_size = 2,
    .impl.min_access_size = 1,
    .impl.max_access_size = 2,
};

static Ifx16Window module_get_register_window(Ifx16Module *module, uint32_t offset) {
    const DebugRegs *table = IFX16_MODULE_GET_CLASS(module)->regs;

    for (size_t i = 0; i < table->count; i++) {
        if (table->regs[i].offset == offset) {
            g_autofree char *name = g_ascii_strdown(table->regs[i].name, -1);
            return (Ifx16Window) { g_strdup_printf("%s.%s", object_get_typename(OBJECT(module)), name), 2 };
        }
    }
    g_assert_not_reached();
}

void ifx16_module_map(
    Ifx16Module *module,
    MemoryRegion *space,
    uint32_t offset,
    uint32_t addr,
    bool clears_other_byte
) {
    Ifx16ModuleClass *mc = IFX16_MODULE_GET_CLASS(module);
    Ifx16Window window = mc->get_window ? mc->get_window(offset) : module_get_register_window(module, offset);
    Ifx16Mapping *mapping = g_new0(Ifx16Mapping, 1);

    mapping->module = module;
    mapping->module_class = mc;
    mapping->offset = offset;
    mapping->clears_other_byte = clears_other_byte;
    memory_region_init_io(&mapping->region, OBJECT(module), &module_ops, mapping, window.name, window.size);
    debug_channel_attach_mr(&module->dbg, &mapping->region, offset);
    memory_region_add_subregion_overlap(space, addr, &mapping->region, IFX16_REGISTER_PRIORITY);
    g_free(window.name);
}

typedef struct Ifx16RegisterWindow {
    MemoryRegion region;
    MemoryRegion *registers;
    uint32_t offset;
    bool clears_other_byte;
} Ifx16RegisterWindow;

static MemTxResult window_read(void *opaque, hwaddr addr, uint64_t *value, unsigned size, MemTxAttrs attrs) {
    Ifx16RegisterWindow *window = opaque;
    uint64_t word = 0;
    MemTxResult result = memory_region_dispatch_read(window->registers, window->offset, &word, MO_LEUW, attrs);

    *value = extract64(word, addr * 8, size * 8);
    return result;
}

static MemTxResult window_write(void *opaque, hwaddr addr, uint64_t value, unsigned size, MemTxAttrs attrs) {
    Ifx16RegisterWindow *window = opaque;

    if (size == 1) {
        uint64_t word = 0;
        if (!window->clears_other_byte)
            memory_region_dispatch_read(window->registers, window->offset, &word, MO_LEUW, attrs);
        value = deposit64(word, addr * 8, 8, value);
    }
    return memory_region_dispatch_write(window->registers, window->offset, value, MO_LEUW, attrs);
}

static const MemoryRegionOps window_ops = {
    .read_with_attrs = window_read,
    .write_with_attrs = window_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid.min_access_size = 1,
    .valid.max_access_size = 2,
    .impl.min_access_size = 1,
    .impl.max_access_size = 2,
};

void ifx16_map_register(
    Object *owner,
    MemoryRegion *registers,
    MemoryRegion *space,
    uint32_t offset,
    uint32_t addr,
    bool clears_other_byte
) {
    Ifx16RegisterWindow *window = g_new0(Ifx16RegisterWindow, 1);

    window->registers = registers;
    window->offset = offset;
    window->clears_other_byte = clears_other_byte;
    memory_region_init_io(&window->region, owner, &window_ops, window, memory_region_name(registers), 2);
    /* The window has no state, and an access can run a DSP that reaches other registers of the owner. */
    window->region.disable_reentrancy_guard = true;
    memory_region_add_subregion_overlap(space, addr, &window->region, IFX16_REGISTER_PRIORITY);
}

static void ifx16_module_init(Object *obj) {
    debug_channel_init_device_regs(&IFX16_MODULE(obj)->dbg, DEVICE(obj), IFX16_MODULE_GET_CLASS(obj)->regs);
}

static const TypeInfo ifx16_types[] = {
    {
        .name = TYPE_IFX16_MODULE,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(Ifx16Module),
        .instance_init = ifx16_module_init,
        .class_size = sizeof(Ifx16ModuleClass),
        .abstract = true,
    },
    {
        .name = TYPE_IFX16_PEC_UNIT,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(Ifx16PecUnitClass),
    },
};

DEFINE_TYPES(ifx16_types)

/* Prescaler */

static uint64_t prescaler_get_cycles(const Ifx16Prescaler *prescaler) {
    int64_t elapsed = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - prescaler->start;

    return prescaler->start_cycles + clock_ns_to_ticks(prescaler->clock, elapsed);
}

/* The first nanosecond at which the prescaler has counted the cycles, or its start if they are over by then. */
static int64_t prescaler_cycles_to_time(const Ifx16Prescaler *prescaler, uint64_t cycles) {
    if (cycles <= prescaler->start_cycles)
        return prescaler->start;

    uint64_t elapsed_cycles = cycles - prescaler->start_cycles;
    uint64_t elapsed = clock_ticks_to_ns(prescaler->clock, elapsed_cycles);

    if (clock_ns_to_ticks(prescaler->clock, elapsed) < elapsed_cycles)
        elapsed++;
    return prescaler->start + elapsed;
}

void ifx16_prescaler_reset(Ifx16Prescaler *prescaler) {
    prescaler->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    prescaler->start_cycles = 0;
}

void ifx16_prescaler_rebase(Ifx16Prescaler *prescaler) {
    prescaler->start_cycles = prescaler_get_cycles(prescaler);
    prescaler->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

const VMStateDescription vmstate_ifx16_prescaler = {
    .name = "ifx16-prescaler",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_INT64(start, Ifx16Prescaler),
        VMSTATE_UINT64(start_cycles, Ifx16Prescaler),
        VMSTATE_END_OF_LIST()
    }
};

/* Counter */

static uint64_t counter_overflow_pulse(const Ifx16Counter *counter) {
    return counter->start_pulse + (counter->is_down ? counter->count + 1 : 0x10000 - counter->count);
}

void ifx16_counter_schedule(Ifx16Counter *counter) {
    if (counter->is_running && clock_is_enabled(counter->prescaler->clock)) {
        uint64_t cycles = counter_overflow_pulse(counter) * counter->divider;
        timer_mod(counter->timer, prescaler_cycles_to_time(counter->prescaler, cycles));
    } else {
        timer_del(counter->timer);
    }
}

static void counter_tick(void *opaque) {
    Ifx16Counter *counter = opaque;

    counter->start_pulse = counter_overflow_pulse(counter);
    counter->count = counter->is_down ? 0xFFFF : 0;
    ifx16_counter_schedule(counter);
    counter->overflow(counter->opaque);
}

void ifx16_counter_init(
    Ifx16Counter *counter,
    const Ifx16Prescaler *prescaler,
    Ifx16CounterOverflow *overflow,
    void *opaque
) {
    counter->prescaler = prescaler;
    counter->overflow = overflow;
    counter->opaque = opaque;
    counter->divider = 1;
    counter->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, counter_tick, counter);
}

uint16_t ifx16_counter_get(const Ifx16Counter *counter) {
    if (!counter->is_running)
        return counter->count;

    uint32_t pulses = prescaler_get_cycles(counter->prescaler) / counter->divider - counter->start_pulse;

    return counter->is_down ? counter->count - pulses : counter->count + pulses;
}

void ifx16_counter_set(Ifx16Counter *counter, uint16_t count) {
    counter->count = count;
    counter->start_pulse = prescaler_get_cycles(counter->prescaler) / counter->divider;
    ifx16_counter_schedule(counter);
}

void ifx16_counter_reload(Ifx16Counter *counter, uint16_t count) {
    counter->count = count;
    ifx16_counter_schedule(counter);
}

void ifx16_counter_configure(Ifx16Counter *counter, uint32_t divider, bool is_running, bool is_down) {
    if (counter->divider == divider && counter->is_running == is_running && counter->is_down == is_down)
        return;

    uint16_t count = ifx16_counter_get(counter);
    counter->divider = divider;
    counter->is_running = is_running;
    counter->is_down = is_down;
    ifx16_counter_set(counter, count);
}

const VMStateDescription vmstate_ifx16_counter = {
    .name = "ifx16-counter",
    .version_id = 2,
    .minimum_version_id = 2,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(divider, Ifx16Counter),
        VMSTATE_UINT16(count, Ifx16Counter),
        VMSTATE_BOOL(is_running, Ifx16Counter),
        VMSTATE_BOOL(is_down, Ifx16Counter),
        VMSTATE_UINT64(start_pulse, Ifx16Counter),
        VMSTATE_TIMER_PTR(timer, Ifx16Counter),
        VMSTATE_END_OF_LIST()
    }
};
