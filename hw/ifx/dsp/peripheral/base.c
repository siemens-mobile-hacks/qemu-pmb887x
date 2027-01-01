/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"

#include "hw/ifx/dsp/peripheral/internal.h"

#define DSP_WORD_BITS   16

static void dsp_peripheral_debug_print(const DebugChannel *ch, const DebugIoAccess *io, GString *out) {
    if (ch->io_format_opaque) {
        debug_regs_format.print(ch, io, out);
    } else {
        debug_io_print_access(ch->name, io, 4, out);
    }
    g_string_append_printf(out, " (PC: %05" PRIX64 ")", io->pc);
}

static const DebugIoFormat dsp_peripheral_debug_format = {
    .print = dsp_peripheral_debug_print,
};

void dsp_peripheral_debug_io(DspPeripheral *peripheral, uint16_t offset, uint16_t value, bool is_write) {
    DEBUG_IO_ACCESS(&peripheral->dbg, peripheral->config->base + offset, offset, sizeof(value), value, is_write, false,
        *peripheral->time->core_pc, 0);
}

size_t dsp_peripheral_take_cycles(DspPeripheral *peripheral) {
    int64_t elapsed_ns = dsp_time_get_ns(peripheral->time) - peripheral->base_ns;

    /* Both positions are rounded down to a nanosecond, which is less than a cycle. */
    uint64_t cycles = clock_ns_to_ticks(peripheral->clock, elapsed_ns + 1);
    uint64_t taken_cycles = peripheral->taken_cycles;

    peripheral->taken_cycles = cycles;
    return cycles - taken_cycles;
}

void dsp_peripheral_set_timer(QEMUTimer *timer, int64_t expire_ns) {
    if (!timer_pending(timer) || timer_expire_time_ns(timer) != expire_ns)
        timer_mod_ns(timer, expire_ns);
}

static void dsp_peripheral_arm(DspPeripheral *peripheral, QEMUTimer *timer, size_t cycles) {
    if (cycles == SIZE_MAX || !clock_is_enabled(peripheral->clock)) {
        if (timer_pending(timer))
            timer_del(timer);
        return;
    }

    int64_t expire_ns = peripheral->base_ns +
        clock_ticks_to_ns(peripheral->clock, peripheral->taken_cycles + MAX(cycles, 1));

    dsp_peripheral_set_timer(timer, expire_ns);
}

void dsp_peripheral_arm_event(DspPeripheral *peripheral, size_t cycles) {
    dsp_peripheral_arm(peripheral, peripheral->event_timer, cycles);
}

void dsp_peripheral_arm_background(DspPeripheral *peripheral, size_t cycles) {
    dsp_peripheral_arm(peripheral, peripheral->background_timer, cycles);
}

static void dsp_peripheral_set_base(DspPeripheral *peripheral) {
    peripheral->base_ns = dsp_time_get_ns(peripheral->time);
    peripheral->taken_cycles = 0;
}

static void dsp_peripheral_position_changed(Notifier *notifier, void *_data) {
    DspPeripheral *peripheral = container_of(notifier, DspPeripheral, position_notifier);

    dsp_peripheral_set_base(peripheral);
    if (peripheral->class->update != NULL)
        peripheral->class->update(peripheral);
}

static void dsp_peripheral_report_busy(Notifier *notifier, void *data) {
    DspPeripheral *peripheral = container_of(notifier, DspPeripheral, busy_notifier);
    bool *busy = data;

    *busy = *busy || peripheral->class->is_active(peripheral);
}

static void dsp_peripheral_timer(void *opaque) {
    DspPeripheral *peripheral = opaque;
    peripheral->class->update(peripheral);
}

static void dsp_peripheral_clock_update(void *opaque, ClockEvent event) {
    DspPeripheral *peripheral = opaque;
    const DspPeripheralClass *class = peripheral->class;

    if (event == ClockPreUpdate) {
        if (class->update != NULL)
            class->update(peripheral);
        return;
    }

    dsp_peripheral_set_base(peripheral);
    peripheral->clock_hz = clock_get_hz(peripheral->clock);
    peripheral->ms_clock_hz = clock_get_hz(peripheral->ms_clock);
    if (class->clock_changed != NULL)
        class->clock_changed(peripheral);
    if (class->update != NULL)
        class->update(peripheral);
}

static void dsp_peripheral_narrow_ram_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    DspPeripheral *peripheral = opaque;
    peripheral->ram[address / sizeof(uint16_t)] = extract64(value, 0, peripheral->config->ram_bits);
}

/* A read of a ROM device goes directly to its memory. */
static const MemoryRegionOps dsp_peripheral_narrow_ram_ops = {
    .write = dsp_peripheral_narrow_ram_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void dsp_peripheral_init_ram(DspPeripheral *peripheral) {
    const IfxDspPeripheralConfig *config = peripheral->config;
    g_autofree char *name = g_strdup_printf("ifx-dsp-%s-ram", config->name);
    uint64_t size = config->ram_size * sizeof(uint16_t);

    if (config->ram_bits == DSP_WORD_BITS) {
        memory_region_init_ram(&peripheral->ram_region, OBJECT(peripheral), name, size, &error_abort);
    } else {
        memory_region_init_rom_device(&peripheral->ram_region, OBJECT(peripheral), &dsp_peripheral_narrow_ram_ops,
            peripheral, name, size, &error_abort);
    }
    peripheral->ram = memory_region_get_ram_ptr(&peripheral->ram_region);
}

static void dsp_peripheral_init(Object *obj) {
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(obj);
    unsigned int events = ClockPreUpdate | ClockUpdate;

    peripheral->class = IFX_DSP_PERIPHERAL_GET_CLASS(obj);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &peripheral->mmio);
    peripheral->clock = qdev_init_clock_in(DEVICE(obj), "CLK", dsp_peripheral_clock_update, peripheral, events);
    peripheral->ms_clock = qdev_init_clock_in(DEVICE(obj), "MS_CLK", dsp_peripheral_clock_update, peripheral, events);
}

static void dsp_peripheral_realize(DeviceState *dev, Error **_errp) {
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dev);
    const DspPeripheralClass *class = peripheral->class;
    const IfxDspPeripheralConfig *config = peripheral->config;

    memory_region_init_io(&peripheral->mmio, OBJECT(dev), class->mmio_ops, peripheral, config->name,
        config->size * sizeof(uint16_t));
    if (class->external_ops != NULL)
        memory_region_init_io(&peripheral->external, OBJECT(dev), class->external_ops, peripheral, "external",
            class->external_count * sizeof(uint16_t));
    if (config->ram_size != 0)
        dsp_peripheral_init_ram(peripheral);
    debug_channel_init_child(&peripheral->dbg, peripheral->parent_dbg, config->name);
    peripheral->dbg.io_format = &dsp_peripheral_debug_format;
    peripheral->dbg.io_format_opaque = config->regs;
    peripheral->event_timer = timer_new_full(&peripheral->time->events.group, QEMU_CLOCK_VIRTUAL, SCALE_NS, 0,
        dsp_peripheral_timer, peripheral);
    peripheral->background_timer = timer_new_full(&peripheral->time->background.group, QEMU_CLOCK_VIRTUAL, SCALE_NS, 0,
        dsp_peripheral_timer, peripheral);
    peripheral->position_notifier.notify = dsp_peripheral_position_changed;
    notifier_list_add(&peripheral->time->position_notifiers, &peripheral->position_notifier);
    if (class->is_active != NULL) {
        peripheral->busy_notifier.notify = dsp_peripheral_report_busy;
        notifier_list_add(&peripheral->time->busy_notifiers, &peripheral->busy_notifier);
    }
    if (class->realize != NULL)
        class->realize(peripheral);
}

static void dsp_peripheral_unrealize(DeviceState *dev) {
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dev);

    if (peripheral->class->unrealize != NULL)
        peripheral->class->unrealize(peripheral);
    notifier_remove(&peripheral->position_notifier);
    if (peripheral->class->is_active != NULL)
        notifier_remove(&peripheral->busy_notifier);
    timer_free(peripheral->event_timer);
    timer_free(peripheral->background_timer);
    debug_channel_cleanup(&peripheral->dbg);
}

static const Property dsp_peripheral_properties[] = {
    DEFINE_PROP_LINK("time", DspPeripheral, time, TYPE_IFX_DSP_TIME, DspTime *),
};

static void dsp_peripheral_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = dsp_peripheral_realize;
    dc->unrealize = dsp_peripheral_unrealize;
    dc->user_creatable = false;
    device_class_set_props(dc, dsp_peripheral_properties);
}

static const TypeInfo dsp_peripheral_info = {
    .name = TYPE_IFX_DSP_PERIPHERAL,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(DspPeripheral),
    .instance_init = dsp_peripheral_init,
    .class_size = sizeof(DspPeripheralClass),
    .class_init = dsp_peripheral_class_init,
    .abstract = true,
};

static void dsp_peripheral_register_types(void) {
    type_register_static(&dsp_peripheral_info);
}
type_init(dsp_peripheral_register_types)
