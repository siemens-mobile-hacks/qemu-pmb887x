/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "system/debug-channel.h"

#include "regs.h"
#include "hw/ifx/mmicif.h"
#include "hw/ifx/mod.h"

OBJECT_DECLARE_SIMPLE_TYPE(IfxMmicif, IFX_MMICIF)

#define MMICIF_HOST_INDEX_OFFSET 0x00020000
#define MMICIF_HOST_STATUS_OFFSET 0x000F0000
#define MMICIF_HOST_STATUS_READ_READY (1U << 7)
#define MMICIF_HOST_ADDRESS_MASK 0x00FFFFFF
#define MMICIF_EVENTS 0xFF
#define MMICIF_DMA_REQUESTS (MMICIF_DMAE_LSREQ | MMICIF_DMAE_SREQ | MMICIF_DMAE_LBREQ | MMICIF_DMAE_BREQ)
#define MMICIF_HOST_WRITE_CYCLE 3
#define MMICIF_HOST_READ_CYCLE 10

struct IfxMmicifBus {
    BusState parent_obj;
};

struct IfxMmicif {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion mmap;
    DebugChannel dbg;
    IfxMmicifBus *bus;
    uint32_t revision;
    IfxClc clc;
    uint32_t config;
    uint32_t fifoaddr;
    uint32_t buscon1;
    uint32_t tima1;
    uint32_t timb1;
    uint32_t timc1;
    uint32_t timd1;
    qemu_irq irq;
    IfxSrb srb;
    uint32_t host_address;
    uint32_t host_read_value;
    uint16_t host_status;
    uint8_t host_index;
    bool host_address_valid;
    bool host_read_value_valid;
    bool host_index_valid;
};

static DeviceState *mmicif_bus_get_device(IfxMmicifBus *bus) {
    BusChild *child = QTAILQ_FIRST(&BUS(bus)->children);
    return child ? child->child : NULL;
}

bool ifx_mmicif_bus_config_read(IfxMmicifBus *bus, uint8_t index, uint8_t *value) {
    DeviceState *dev = mmicif_bus_get_device(bus);
    if (!dev)
        return false;

    IfxMmicifDevice *device = IFX_MMICIF_DEVICE(dev);
    IfxMmicifDeviceClass *klass = IFX_MMICIF_DEVICE_GET_CLASS(device);
    return klass->config_read && klass->config_read(device, index, value);
}

bool ifx_mmicif_bus_config_write(IfxMmicifBus *bus, uint8_t index, uint8_t value) {
    DeviceState *dev = mmicif_bus_get_device(bus);
    if (!dev)
        return false;

    IfxMmicifDevice *device = IFX_MMICIF_DEVICE(dev);
    IfxMmicifDeviceClass *klass = IFX_MMICIF_DEVICE_GET_CLASS(device);
    return klass->config_write && klass->config_write(device, index, value);
}

bool ifx_mmicif_bus_read(IfxMmicifBus *bus, uint32_t address, uint32_t *value) {
    DeviceState *dev = mmicif_bus_get_device(bus);
    if (!dev)
        return false;

    IfxMmicifDevice *device = IFX_MMICIF_DEVICE(dev);
    IfxMmicifDeviceClass *klass = IFX_MMICIF_DEVICE_GET_CLASS(device);
    return klass->read && klass->read(device, address, value);
}

bool ifx_mmicif_bus_write(IfxMmicifBus *bus, uint32_t address, uint32_t value) {
    DeviceState *dev = mmicif_bus_get_device(bus);
    if (!dev)
        return false;

    IfxMmicifDevice *device = IFX_MMICIF_DEVICE(dev);
    IfxMmicifDeviceClass *klass = IFX_MMICIF_DEVICE_GET_CLASS(device);
    return klass->write && klass->write(device, address, value);
}

static bool mmicif_bus_check_address(BusState *bus, DeviceState *dev, Error **errp) {
    if (!QTAILQ_EMPTY(&bus->children)) {
        error_setg(errp, "MMICIF bus already has a device");
        return false;
    }
    return true;
}

static void mmicif_bus_class_init(ObjectClass *klass, const void *data) {
    BusClass *bc = BUS_CLASS(klass);
    bc->check_address = mmicif_bus_check_address;
}

static const TypeInfo mmicif_bus_info = {
    .name = TYPE_IFX_MMICIF_BUS,
    .parent = TYPE_BUS,
    .instance_size = sizeof(IfxMmicifBus),
    .class_init = mmicif_bus_class_init,
};

static void mmicif_device_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->bus_type = TYPE_IFX_MMICIF_BUS;
}

static const TypeInfo mmicif_device_info = {
    .name = TYPE_IFX_MMICIF_DEVICE,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(IfxMmicifDevice),
    .class_size = sizeof(IfxMmicifDeviceClass),
    .class_init = mmicif_device_class_init,
    .abstract = true,
};

static uint64_t mmicif_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxMmicif *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case MMICIF_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case MMICIF_ID:
            value = 0xF053C000 | p->revision;
            break;

        case MMICIF_CONFIG:
            value = p->config;
            break;

        case MMICIF_FIFOADDR:
            value = p->fifoaddr;
            break;

        case MMICIF_BUSCON1:
            value = p->buscon1;
            break;

        case MMICIF_TIMA1:
            value = p->tima1;
            break;

        case MMICIF_TIMB1:
            value = p->timb1;
            break;

        case MMICIF_TIMC1:
            value = p->timc1;
            break;

        case MMICIF_TIMD1:
            value = p->timd1;
            break;

        case MMICIF_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case MMICIF_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case MMICIF_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        case MMICIF_ICR:
        case MMICIF_ISR:
            break;

        case MMICIF_DMAE:
            value = ifx_srb_get_dmae(&p->srb);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void mmicif_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxMmicif *p = opaque;

    switch (haddr) {
        case MMICIF_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case MMICIF_CONFIG:
            p->config = value;
            break;

        case MMICIF_FIFOADDR:
            p->fifoaddr = value;
            break;

        case MMICIF_BUSCON1:
            p->buscon1 = value;
            break;

        case MMICIF_TIMA1: {
            uint32_t old_cycle = p->tima1 & MMICIF_TIMA_CYCLE;
            uint32_t new_cycle = value & MMICIF_TIMA_CYCLE;
            p->tima1 = value;
            if (old_cycle != new_cycle) {
                p->host_address_valid = false;
                p->host_read_value_valid = false;
                p->host_status &= ~MMICIF_HOST_STATUS_READ_READY;
            }
            break;
        }

        case MMICIF_TIMB1:
            p->timb1 = value;
            break;

        case MMICIF_TIMC1:
            p->timc1 = value;
            break;

        case MMICIF_TIMD1:
            p->timd1 = value;
            break;

        case MMICIF_IMSC:
            ifx_srb_set_imsc(&p->srb, value & MMICIF_EVENTS);
            break;

        case MMICIF_ICR:
            ifx_srb_set_icr(&p->srb, value & MMICIF_EVENTS);
            break;

        case MMICIF_ISR:
            ifx_srb_set_isr(&p->srb, value & MMICIF_EVENTS);
            break;

        case MMICIF_DMAE:
            ifx_srb_set_dmae(&p->srb, value & MMICIF_DMA_REQUESTS);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps mmicif_io_ops = {
    .read = mmicif_io_read,
    .write = mmicif_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static uint64_t mmicif_mmap_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxMmicif *p = opaque;
    uint64_t value = UINT32_MAX;
    uint32_t cycle = p->tima1 & MMICIF_TIMA_CYCLE;

    if (haddr == MMICIF_HOST_STATUS_OFFSET) {
        value = p->host_status;
    } else if (p->host_index_valid) {
        uint8_t config_value;
        if (ifx_mmicif_bus_config_read(p->bus, p->host_index, &config_value))
            value = config_value;
        p->host_index_valid = false;
    } else if (p->host_address_valid && cycle == MMICIF_HOST_READ_CYCLE) {
        uint32_t endpoint_value;
        bool success;

        if (p->host_read_value_valid) {
            value = p->host_read_value;
            p->host_read_value_valid = false;
            success = true;
        } else {
            success = ifx_mmicif_bus_read(p->bus, p->host_address, &endpoint_value);
            if (success)
                value = endpoint_value;
        }
        if (success)
            p->host_address += sizeof(uint32_t);
    }

    return value;
}

static void mmicif_mmap_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxMmicif *p = opaque;
    uint32_t cycle = p->tima1 & MMICIF_TIMA_CYCLE;

    if (haddr == MMICIF_HOST_STATUS_OFFSET) {
        p->host_status = value & ~MMICIF_HOST_STATUS_READ_READY;
        p->host_address_valid = false;
        p->host_read_value_valid = false;
        p->host_index_valid = false;
        return;
    }

    if (haddr == MMICIF_HOST_INDEX_OFFSET) {
        p->host_index = value & 0x0F;
        p->host_index |= value >> 3 & 0x10;
        p->host_index_valid = p->host_index != 0;
        p->host_address_valid = false;
        p->host_read_value_valid = false;
        return;
    }

    if (p->host_index_valid) {
        ifx_mmicif_bus_config_write(p->bus, p->host_index, value);
        p->host_index_valid = false;
        return;
    }

    if (!p->host_address_valid) {
        p->host_address = value & MMICIF_HOST_ADDRESS_MASK;
        p->host_address_valid = true;
        p->host_read_value_valid = false;
        if (cycle == MMICIF_HOST_READ_CYCLE) {
            if (ifx_mmicif_bus_read(p->bus, p->host_address, &p->host_read_value)) {
                p->host_read_value_valid = true;
                p->host_status |= MMICIF_HOST_STATUS_READ_READY;
            }
        }
        return;
    }

    if (cycle == MMICIF_HOST_WRITE_CYCLE && ifx_mmicif_bus_write(p->bus, p->host_address, value))
        p->host_address += sizeof(uint32_t);
}

static const MemoryRegionOps mmicif_mmap_ops = {
    .read = mmicif_mmap_read,
    .write = mmicif_mmap_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static int mmicif_irq_router(void *_opaque, int _event_id) {
    return 0;
}

static void mmicif_init(Object *obj) {
    IfxMmicif *p = IFX_MMICIF(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    memory_region_init_io(&p->mmio, obj, &mmicif_io_ops, p, TYPE_IFX_MMICIF, MMICIF_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    memory_region_init_io(&p->mmap, obj, &mmicif_mmap_ops, p, "ifx-mmicif-mmap", MMICIF_MMAP_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmap);
    p->bus = IFX_MMICIF_BUS(qbus_new(TYPE_IFX_MMICIF_BUS, DEVICE(obj), TYPE_IFX_MMICIF));
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
}

static void mmicif_reset(DeviceState *dev) {
    IfxMmicif *p = IFX_MMICIF(dev);
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    p->config = 0;
    p->fifoaddr = 0;
    p->buscon1 = 0;
    p->tima1 = 0;
    p->timb1 = 0;
    p->timc1 = 0;
    p->timd1 = 0;
    ifx_srb_reset(&p->srb);
    p->host_address = 0;
    p->host_read_value = 0;
    p->host_status = 0;
    p->host_index = 0;
    p->host_address_valid = false;
    p->host_read_value_valid = false;
    p->host_index_valid = false;
}

static void mmicif_realize(DeviceState *dev, Error **errp) {
    IfxMmicif *p = IFX_MMICIF(dev);

    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_mmicif_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    debug_channel_attach_mr(&p->dbg, &p->mmap, MMICIF_MMAP_BASE);
    ifx_clc_guard_extra_mmio(&p->clc, &p->dbg, &p->mmap, IFX_CLC_ABORT_READ_WHEN_OFF);
    ifx_srb_init(&p->srb, &p->irq, 1);
    ifx_srb_set_irq_router(&p->srb, p, mmicif_irq_router);
}

static void mmicif_unrealize(DeviceState *dev) {
    IfxMmicif *p = IFX_MMICIF(dev);
    ifx_srb_destroy(&p->srb);
}

static const Property mmicif_properties[] = {
    DEFINE_PROP_UINT32("revision", IfxMmicif, revision, 0),
    DEFINE_PROP_LINK("bus", IfxMmicif, bus, TYPE_IFX_MMICIF_BUS, IfxMmicifBus *),
};

static void mmicif_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, mmicif_properties);
    device_class_set_legacy_reset(dc, mmicif_reset);
    dc->realize = mmicif_realize;
    dc->unrealize = mmicif_unrealize;
}

static const TypeInfo mmicif_info = {
    .name = TYPE_IFX_MMICIF,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IfxMmicif),
    .instance_init = mmicif_init,
    .class_init = mmicif_class_init,
};

static void mmicif_register_types(void) {
    type_register_static(&mmicif_bus_info);
    type_register_static(&mmicif_device_info);
    type_register_static(&mmicif_info);
}
type_init(mmicif_register_types)
