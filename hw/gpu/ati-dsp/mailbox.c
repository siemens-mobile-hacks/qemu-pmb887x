/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"

#include "mailbox-regs.h"
#include "modules.h"

static uint64_t mailbox_read(void *opaque, hwaddr offset, unsigned _size) {
    AtiDspMailbox *mailbox = opaque;

    return qatomic_load_acquire(&mailbox->words[offset / 4]);
}

static void mailbox_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    AtiDspMailbox *mailbox = opaque;

    qatomic_store_release(&mailbox->words[offset / 4], (uint32_t) value);
}

static const MemoryRegionOps mailbox_ops = {
    .read = mailbox_read,
    .write = mailbox_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void mailbox_reset_hold(Object *obj, ResetType _type) {
    AtiDspMailbox *mailbox = ATI_DSP_MAILBOX(obj);

    memset(mailbox->words, 0, sizeof(mailbox->words));
}

static void mailbox_init(Object *obj) {
    AtiDspMailbox *mailbox = ATI_DSP_MAILBOX(obj);

    memory_region_init_io(&mailbox->mmio, obj, &mailbox_ops, mailbox, "ati-dsp-mailbox", MAILBOX_IO_SIZE);
    memory_region_enable_lockless_io(&mailbox->mmio);
}

static void mailbox_realize(DeviceState *dev, Error **_errp) {
    AtiDspMailbox *mailbox = ATI_DSP_MAILBOX(dev);

    debug_channel_init_device_regs(&mailbox->dbg, dev, &ati_dsp_mailbox_debug_regs);
    debug_channel_attach_mr(&mailbox->dbg, &mailbox->mmio, 0);
}

static void mailbox_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = mailbox_realize;
    dc->user_creatable = false;
    rc->phases.hold = mailbox_reset_hold;
}

static const TypeInfo mailbox_types[] = {
    {
        .name = TYPE_ATI_DSP_MAILBOX,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AtiDspMailbox),
        .instance_init = mailbox_init,
        .class_init = mailbox_class_init,
    },
};

DEFINE_TYPES(mailbox_types)
