/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "migration/vmstate.h"
#include "qemu/bswap.h"
#include "sfr-storage.h"

OBJECT_DECLARE_SIMPLE_TYPE(C166TestSfr, C166_TEST_SFR)

struct C166TestSfr {
    SysBusDevice parent_obj;

    MemoryRegion esfr;
    MemoryRegion sfr;
    uint8_t esfr_data[C166_TEST_SFR_SIZE];
    uint8_t sfr_data[C166_TEST_SFR_SIZE];
};

static uint64_t storage_read(void *opaque, hwaddr addr, unsigned size) {
    return ldn_le_p((uint8_t *) opaque + addr, size);
}

static void storage_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    stn_le_p((uint8_t *) opaque + addr, size, value);
}

static const MemoryRegionOps storage_ops = {
    .read = storage_read,
    .write = storage_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl.max_access_size = 2,
};

static void storage_reset_hold(Object *obj, ResetType _type) {
    C166TestSfr *s = C166_TEST_SFR(obj);

    memset(s->esfr_data, 0, sizeof(s->esfr_data));
    memset(s->sfr_data, 0, sizeof(s->sfr_data));
}

static void storage_init(Object *obj) {
    C166TestSfr *s = C166_TEST_SFR(obj);

    memory_region_init_io(&s->esfr, obj, &storage_ops, s->esfr_data, "c166-test-sfr.esfr", C166_TEST_SFR_SIZE);
    memory_region_init_io(&s->sfr, obj, &storage_ops, s->sfr_data, "c166-test-sfr.sfr", C166_TEST_SFR_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->esfr);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->sfr);
}

static const VMStateDescription vmstate_storage = {
    .name = TYPE_C166_TEST_SFR,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT8_ARRAY(esfr_data, C166TestSfr, C166_TEST_SFR_SIZE),
        VMSTATE_UINT8_ARRAY(sfr_data, C166TestSfr, C166_TEST_SFR_SIZE),
        VMSTATE_END_OF_LIST()
    }
};

static void storage_class_init(ObjectClass *oc, const void *_data) {
    RESETTABLE_CLASS(oc)->phases.hold = storage_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_storage;
}

static const TypeInfo storage_type = {
    .name = TYPE_C166_TEST_SFR,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(C166TestSfr),
    .instance_init = storage_init,
    .class_init = storage_class_init,
};

static void storage_register_types(void) {
    type_register_static(&storage_type);
}

type_init(storage_register_types)
