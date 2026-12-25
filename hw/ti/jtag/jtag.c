/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_JTAG "ti-jtag"
OBJECT_DECLARE_SIMPLE_TYPE(TiJtag, TI_JTAG)

struct TiJtag {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    uint32_t omap32_id;
    uint32_t idcode;
};

static uint64_t jtag_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiJtag *p = opaque;

    switch (addr) {
        case JTAG_OMAP32_ID_0:
            return p->omap32_id;
        case JTAG_IDCODE:
            return p->idcode;
        default:
            return 0;
    }
}

static void jtag_io_write(void *_opaque, hwaddr _addr, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps jtag_io_ops = {
    .read = jtag_io_read,
    .write = jtag_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void jtag_init(Object *obj) {
    TiJtag *p = TI_JTAG(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &jtag_io_ops, p, TYPE_TI_JTAG, JTAG_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
}

static void jtag_realize(DeviceState *dev, Error **_errp) {
    TiJtag *p = TI_JTAG(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_jtag_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

static const Property jtag_properties[] = {
    DEFINE_PROP_UINT32("omap32-id", TiJtag, omap32_id, 0),
    DEFINE_PROP_UINT32("idcode", TiJtag, idcode, 0),
};

static void jtag_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, jtag_properties);
    dc->realize = jtag_realize;
}

static const TypeInfo jtag_types[] = {
    {
        .name = TYPE_TI_JTAG,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiJtag),
        .instance_init = jtag_init,
        .class_init = jtag_class_init,
    },
};

DEFINE_TYPES(jtag_types)
