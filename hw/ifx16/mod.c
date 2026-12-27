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

/* Counter */

static int64_t counter_overflow_time(const Ifx16Counter *counter) {
    uint64_t steps = counter->is_down ? counter->count + 1 : 0x10000 - counter->count;

    return counter->start + MAX(clock_ticks_to_ns(counter->clock, steps * counter->divider), 1);
}

static void counter_schedule(Ifx16Counter *counter) {
    if (counter->is_running && clock_is_enabled(counter->clock)) {
        timer_mod(counter->timer, counter_overflow_time(counter));
    } else {
        timer_del(counter->timer);
    }
}

static void counter_tick(void *opaque) {
    Ifx16Counter *counter = opaque;

    counter->start = counter_overflow_time(counter);
    counter->count = counter->is_down ? 0xFFFF : 0;
    counter_schedule(counter);
    counter->overflow(counter->opaque);
}

void ifx16_counter_init(Ifx16Counter *counter, const Clock *clock, Ifx16CounterOverflow *overflow, void *opaque) {
    counter->clock = clock;
    counter->overflow = overflow;
    counter->opaque = opaque;
    counter->divider = 1;
    counter->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, counter_tick, counter);
}

uint16_t ifx16_counter_get(const Ifx16Counter *counter) {
    if (!counter->is_running)
        return counter->count;

    int64_t elapsed = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - counter->start;
    uint32_t ticks = clock_ns_to_ticks(counter->clock, elapsed) / counter->divider;

    return counter->is_down ? counter->count - ticks : counter->count + ticks;
}

void ifx16_counter_set(Ifx16Counter *counter, uint16_t count) {
    counter->count = count;
    counter->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    counter_schedule(counter);
}

void ifx16_counter_reload(Ifx16Counter *counter, uint16_t count) {
    counter->count = count;
    counter_schedule(counter);
}

void ifx16_counter_clock_event(Ifx16Counter *counter, ClockEvent event) {
    if (event == ClockPreUpdate) {
        counter->count = ifx16_counter_get(counter);
        counter->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    } else {
        counter_schedule(counter);
    }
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

static int counter_post_load(void *opaque, int _version_id) {
    counter_schedule(opaque);
    return 0;
}

const VMStateDescription vmstate_ifx16_counter = {
    .name = "ifx16-counter",
    .version_id = 1,
    .minimum_version_id = 1,
    .post_load = counter_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(divider, Ifx16Counter),
        VMSTATE_UINT16(count, Ifx16Counter),
        VMSTATE_BOOL(is_running, Ifx16Counter),
        VMSTATE_BOOL(is_down, Ifx16Counter),
        VMSTATE_INT64(start, Ifx16Counter),
        VMSTATE_END_OF_LIST()
    }
};
