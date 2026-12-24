/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "hw/core/qdev-properties.h"

#include "debug-regs.h"
#include "modules.h"

/* Read on a W2182 from a core that waits at the reset vector; the values of a running core are not modelled. */
#define UNK00_IDLE_VALUE 0x108
#define UNK3C_RESET_VALUE 0xFF000010

static uint32_t debug_get_pc(AtiDspDebug *debug) {
    if (qatomic_read(&debug->is_in_reset))
        return 0;
    return debug->cpu->cc->get_pc(debug->cpu);
}

/* The PC is exact while the core is frozen. The model has no pipeline, so both stages show the same one. */
static uint64_t debug_read(void *opaque, hwaddr offset, unsigned _size) {
    AtiDspDebug *debug = opaque;

    switch (offset) {
        case DEBUG_UNK00:
            return UNK00_IDLE_VALUE;
        case DEBUG_PC_FETCH:
        case DEBUG_PC_EXECUTE:
            return debug_get_pc(debug);
        case DEBUG_UNK3C:
            return qatomic_read(&debug->unk3c);
    }
    return 0;
}

static void debug_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    AtiDspDebug *debug = opaque;

    if (offset == DEBUG_UNK3C)
        qatomic_set(&debug->unk3c, (uint32_t) value);
}

static void debug_handle_reset_line(void *opaque, int _line, int level) {
    AtiDspDebug *debug = ATI_DSP_DEBUG(opaque);

    qatomic_set(&debug->is_in_reset, level != 0);
}

static const MemoryRegionOps debug_ops = {
    .read = debug_read,
    .write = debug_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void debug_reset_hold(Object *obj, ResetType _type) {
    AtiDspDebug *debug = ATI_DSP_DEBUG(obj);

    debug->unk3c = UNK3C_RESET_VALUE;
}

static void debug_init(Object *obj) {
    AtiDspDebug *debug = ATI_DSP_DEBUG(obj);

    qdev_init_gpio_in_named(DEVICE(obj), debug_handle_reset_line, "RESET", 1);
    memory_region_init_io(&debug->mmio, obj, &debug_ops, debug, "ati-dsp-debug", DEBUG_IO_SIZE);
    memory_region_enable_lockless_io(&debug->mmio);
}

static void debug_realize(DeviceState *dev, Error **_errp) {
    AtiDspDebug *debug = ATI_DSP_DEBUG(dev);

    debug_channel_init_device_regs(&debug->dbg, dev, &ati_dsp_debug_debug_regs);
    debug_channel_attach_mr(&debug->dbg, &debug->mmio, 0);
}

static const Property debug_properties[] = {
    DEFINE_PROP_LINK("cpu", AtiDspDebug, cpu, TYPE_CPU, CPUState *),
};

static void debug_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = debug_realize;
    dc->user_creatable = false;
    rc->phases.hold = debug_reset_hold;
    device_class_set_props(dc, debug_properties);
}

static const TypeInfo debug_types[] = {
    {
        .name = TYPE_ATI_DSP_DEBUG,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AtiDspDebug),
        .instance_init = debug_init,
        .class_init = debug_class_init,
    },
};

DEFINE_TYPES(debug_types)
