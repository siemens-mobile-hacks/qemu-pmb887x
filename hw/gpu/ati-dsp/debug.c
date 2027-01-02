/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"

#include "debug-regs.h"
#include "modules.h"

/* Read on a W2182 from a core that waits at the reset vector; the fields of a running core are not modelled. */
#define UNK00_IDLE_VALUE 0x108
#define UNK34_CONSTANT_BITS (1u << DEBUG_UNK34_UNK0_SHIFT)
#define UNK3C_RESET_VALUE 0xFF000010

/* Measured on a W2182: the instruction that a core in reset shows. */
static const uint32_t RESET_INSTRUCTIONS[] = { 0xA6DE28, 0x122C68 };

static uint32_t debug_get_pc(AtiDspDebug *debug) {
    if (qatomic_read(&debug->is_in_reset))
        return 0;
    return debug->cpu->cc->get_pc(debug->cpu);
}

static uint32_t debug_get_fetch_address(AtiDspDebug *debug) {
    if (qatomic_read(&debug->is_in_reset))
        return 0;
    return ati_dsp_pmb_get_chip_address(debug->pmb, debug_get_pc(debug));
}

static uint32_t debug_get_instruction(AtiDspDebug *debug) {
    if (qatomic_read(&debug->is_in_reset))
        return RESET_INSTRUCTIONS[debug->index];

    uint32_t address = debug_get_fetch_address(debug);
    uint32_t instruction = address_space_ldl_le(debug->chip_as, address, MEMTXATTRS_UNSPECIFIED, NULL);

    return (instruction & DEBUG_UNK20_INST) | DEBUG_UNK20_STATE_RUN;
}

static uint32_t debug_count_read(AtiDspDebug *debug) {
    uint32_t count = qatomic_fetch_inc(&debug->read_count);
    return UNK34_CONSTANT_BITS | ((count << DEBUG_UNK34_READ_COUNT_SHIFT) & DEBUG_UNK34_READ_COUNT);
}

/*
 * The PC is exact while the core is frozen. The model has no pipeline, so both stages show the same one. The last
 * transfer on the bus is always the fetch from there, data accesses are not shown.
 */
static uint64_t debug_read(void *opaque, hwaddr offset, unsigned _size) {
    AtiDspDebug *debug = opaque;

    switch (offset) {
        case DEBUG_UNK00:
            return UNK00_IDLE_VALUE;
        case DEBUG_PC_FETCH:
        case DEBUG_PC_EXECUTE:
        case DEBUG_BUS_ADDR:
            return debug_get_pc(debug);
        case DEBUG_FETCH_ADDR:
            return debug_get_fetch_address(debug);
        case DEBUG_UNK20:
            return debug_get_instruction(debug);
        case DEBUG_UNK34:
            return debug_count_read(debug);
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
    debug->read_count = 0;
}

static void debug_init(Object *obj) {
    AtiDspDebug *debug = ATI_DSP_DEBUG(obj);

    qdev_init_gpio_in_named(DEVICE(obj), debug_handle_reset_line, "RESET", 1);
    memory_region_init_io(&debug->mmio, obj, &debug_ops, debug, "ati-dsp-debug", DEBUG_IO_SIZE);
    memory_region_enable_lockless_io(&debug->mmio);
}

static void debug_realize(DeviceState *dev, Error **errp) {
    AtiDspDebug *debug = ATI_DSP_DEBUG(dev);

    if (debug->index >= ARRAY_SIZE(RESET_INSTRUCTIONS)) {
        error_setg(errp, "index %u is out of range", debug->index);
        return;
    }
    debug_channel_init_device_regs(&debug->dbg, dev, &ati_dsp_debug_debug_regs);
    debug_channel_attach_mr(&debug->dbg, &debug->mmio, 0);
}

static const Property debug_properties[] = {
    DEFINE_PROP_UINT8("index", AtiDspDebug, index, 0),
    DEFINE_PROP_LINK("cpu", AtiDspDebug, cpu, TYPE_CPU, CPUState *),
    DEFINE_PROP_LINK("pmb", AtiDspDebug, pmb, TYPE_ATI_DSP_PMB, AtiDspPmb *),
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
