/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_AFC    "ifx-afc"
OBJECT_DECLARE_SIMPLE_TYPE(IfxAfc, IFX_AFC)

#define AFC_ID_BASE 0xF004C000

struct IfxAfc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    IfxClc clc;
    uint32_t module_id;
    uint32_t afcval;
};

static uint64_t afc_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxAfc *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case AFC_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case AFC_ID:
            value = p->module_id;
            break;

        case AFC_AFCVAL:
            value = p->afcval;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void afc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxAfc *p = opaque;

    switch (haddr) {
        case AFC_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case AFC_AFCVAL:
            p->afcval = value & (AFC_AFCVAL_AFC | AFC_AFCVAL_ENAFC);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps afc_io_ops = {
    .read = afc_io_read,
    .write = afc_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void afc_init(Object *obj) {
    IfxAfc *p = IFX_AFC(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));

    memory_region_init_io(&p->mmio, obj, &afc_io_ops, p, TYPE_IFX_AFC, AFC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
}

static void afc_reset(DeviceState *dev) {
    IfxAfc *p = IFX_AFC(dev);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    p->afcval = 0;
}

static void afc_realize(DeviceState *dev, Error **errp) {
    IfxAfc *p = IFX_AFC(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == AFC_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_afc_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
}

static const Property afc_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxAfc, module_id, AFC_ID_BASE),
};

static void afc_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, afc_properties);
    device_class_set_legacy_reset(dc, afc_reset);
    dc->realize = afc_realize;
}

static const TypeInfo afc_info = {
    .name = TYPE_IFX_AFC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IfxAfc),
    .instance_init = afc_init,
    .class_init = afc_class_init,
};

static void afc_register_types(void) {
    type_register_static(&afc_info);
}
type_init(afc_register_types)
