/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#define TYPE_C166_UNKNOWN "c166-unknown"
OBJECT_DECLARE_SIMPLE_TYPE(C166Unknown, C166_UNKNOWN)

#define SFR_AREA_SIZE 0x200
#define SFR_AREA_COUNT 2

/* The addresses of the ESFR and SFR areas without a known register. */
struct C166Unknown {
    SysBusDevice parent_obj;

    MemoryRegion areas[SFR_AREA_COUNT];
    DebugChannel dbg;
};

static uint64_t unknown_read(void *_opaque, hwaddr _addr, unsigned _size) {
    return 0;
}

static void unknown_write(void *_opaque, hwaddr _addr, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps unknown_ops = {
    .read = unknown_read,
    .write = unknown_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid.min_access_size = 1,
    .valid.max_access_size = 2,
};

static void unknown_init(Object *obj) {
    static const char *const names[SFR_AREA_COUNT] = { "c166-unknown.esfr", "c166-unknown.sfr" };
    C166Unknown *p = C166_UNKNOWN(obj);

    for (int i = 0; i < SFR_AREA_COUNT; i++) {
        memory_region_init_io(&p->areas[i], obj, &unknown_ops, p, names[i], SFR_AREA_SIZE);
        sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->areas[i]);
    }
}

static void unknown_realize(DeviceState *dev, Error **_errp) {
    C166Unknown *p = C166_UNKNOWN(dev);

    debug_channel_init_device(&p->dbg, dev);
    for (int i = 0; i < SFR_AREA_COUNT; i++)
        debug_channel_attach_mr(&p->dbg, &p->areas[i], 0);
}

static void unknown_class_init(ObjectClass *oc, const void *_data) {
    DEVICE_CLASS(oc)->realize = unknown_realize;
}

static const TypeInfo unknown_type = {
    .name = TYPE_C166_UNKNOWN,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(C166Unknown),
    .instance_init = unknown_init,
    .class_init = unknown_class_init,
};

static void unknown_register_types(void) {
    type_register_static(&unknown_type);
}

type_init(unknown_register_types)
