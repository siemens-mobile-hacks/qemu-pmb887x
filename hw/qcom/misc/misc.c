/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_MISC "qcom-misc"
OBJECT_DECLARE_SIMPLE_TYPE(QcomMisc, QCOM_MISC)

/* The register has the layout of a JTAG ID, whose bit 0 is always 1. */
#define MISC_CHIP_ID \
    (MISC_HARDWARE_REVISION_NUMBER_PART_MSM6250 | MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER_QUALCOMM | 1)

struct QcomMisc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;

    uint32_t sbi_mode;
};

static uint64_t misc_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomMisc *p = opaque;

    switch (addr) {
        case MISC_SBI_MODE:
            return p->sbi_mode;
        case MISC_HARDWARE_REVISION_NUMBER:
            return MISC_CHIP_ID;
        default:
            return 0;
    }
}

static void misc_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomMisc *p = opaque;

    switch (addr) {
        case MISC_SBI_MODE:
            p->sbi_mode = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps misc_io_ops = {
    .read = misc_io_read,
    .write = misc_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void misc_init(Object *obj) {
    QcomMisc *p = QCOM_MISC(obj);

    memory_region_init_io(&p->mmio, obj, &misc_io_ops, p, TYPE_QCOM_MISC, MISC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
}

static void misc_realize(DeviceState *dev, Error **_errp) {
    QcomMisc *p = QCOM_MISC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_misc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void misc_reset(DeviceState *dev) {
    QcomMisc *p = QCOM_MISC(dev);

    p->sbi_mode = 0;
}

static void misc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = misc_realize;
    device_class_set_legacy_reset(dc, misc_reset);
}

static const TypeInfo misc_types[] = {
    {
        .name = TYPE_QCOM_MISC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomMisc),
        .instance_init = misc_init,
        .class_init = misc_class_init,
    },
};

DEFINE_TYPES(misc_types)
