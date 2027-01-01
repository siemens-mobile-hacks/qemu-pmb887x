/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_TIMETICK "qcom-timetick"
OBJECT_DECLARE_SIMPLE_TYPE(QcomTimetick, QCOM_TIMETICK)

struct QcomTimetick {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    Clock *sleep_xtal;
};

static uint16_t timetick_read(QcomTimetick *p, hwaddr reg) {
    uint64_t count = clock_ns_to_ticks(p->sleep_xtal, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    switch (reg) {
        case TIMETICK_COUNT_LO:
            return extract64(count, 0, 16);
        case TIMETICK_COUNT_MID:
            return extract64(count, 16, 16);
        case TIMETICK_COUNT_HI:
            return extract64(count, 32, 8);
        default:
            return 0;
    }
}

static uint64_t timetick_io_read(void *opaque, hwaddr addr, unsigned _size) {
    return timetick_read(opaque, addr & ~1) >> ((addr & 1) * 8);
}

static void timetick_io_write(void *_opaque, hwaddr _addr, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps timetick_io_ops = {
    .read = timetick_io_read,
    .write = timetick_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
    .impl = {
        .min_access_size = 1,
        .max_access_size = 2,
    },
};

static void timetick_init(Object *obj) {
    QcomTimetick *p = QCOM_TIMETICK(obj);

    memory_region_init_io(&p->mmio, obj, &timetick_io_ops, p, TYPE_QCOM_TIMETICK, TIMETICK_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->sleep_xtal = qdev_init_clock_in(DEVICE(obj), "SLEEP_XTAL", NULL, NULL, 0);
}

static void timetick_realize(DeviceState *dev, Error **_errp) {
    QcomTimetick *p = QCOM_TIMETICK(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_timetick_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void timetick_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->realize = timetick_realize;
}

static const TypeInfo timetick_types[] = {
    {
        .name = TYPE_QCOM_TIMETICK,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomTimetick),
        .instance_init = timetick_init,
        .class_init = timetick_class_init,
    },
};

DEFINE_TYPES(timetick_types)
