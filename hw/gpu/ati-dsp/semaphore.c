/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"

#include "modules.h"
#include "semaphore-regs.h"

/* A read takes the semaphore and returns its state before that. */
static uint64_t semaphore_read(void *opaque, hwaddr offset, unsigned _size) {
    AtiDspSemaphore *semaphore = opaque;

    return qatomic_xchg(&semaphore->locked[offset / 4], SEMAPHORE_SEMAPHORE_LOCKED);
}

static void semaphore_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    AtiDspSemaphore *semaphore = opaque;

    if (!(value & SEMAPHORE_SEMAPHORE_LOCKED))
        qatomic_store_release(&semaphore->locked[offset / 4], 0);
}

static const MemoryRegionOps semaphore_ops = {
    .read = semaphore_read,
    .write = semaphore_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void semaphore_reset_hold(Object *obj, ResetType _type) {
    AtiDspSemaphore *semaphore = ATI_DSP_SEMAPHORE(obj);

    memset(semaphore->locked, 0, sizeof(semaphore->locked));
}

static void semaphore_init(Object *obj) {
    AtiDspSemaphore *semaphore = ATI_DSP_SEMAPHORE(obj);

    memory_region_init_io(&semaphore->mmio, obj, &semaphore_ops, semaphore, "ati-dsp-semaphore", SEMAPHORE_IO_SIZE);
    memory_region_enable_lockless_io(&semaphore->mmio);
}

static void semaphore_realize(DeviceState *dev, Error **_errp) {
    AtiDspSemaphore *semaphore = ATI_DSP_SEMAPHORE(dev);

    debug_channel_init_device_regs(&semaphore->dbg, dev, &ati_dsp_semaphore_debug_regs);
    debug_channel_attach_mr(&semaphore->dbg, &semaphore->mmio, 0);
}

static void semaphore_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = semaphore_realize;
    dc->user_creatable = false;
    rc->phases.hold = semaphore_reset_hold;
}

static const TypeInfo semaphore_types[] = {
    {
        .name = TYPE_ATI_DSP_SEMAPHORE,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AtiDspSemaphore),
        .instance_init = semaphore_init,
        .class_init = semaphore_class_init,
    },
};

DEFINE_TYPES(semaphore_types)
