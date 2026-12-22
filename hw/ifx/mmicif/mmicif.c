/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/static-memory-bus.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "system/debug-channel.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_MMICIF "ifx-mmicif"
OBJECT_DECLARE_SIMPLE_TYPE(IfxMmicif, IFX_MMICIF)

#define MMICIF_MMAP_A17 BIT(17)
#define MMICIF_HOST_HALFWORD_BITS 16
#define MMICIF_EVENTS 0xFF
#define MMICIF_DMA_REQUESTS (MMICIF_DMAE_LSREQ | MMICIF_DMAE_SREQ | MMICIF_DMAE_LBREQ | MMICIF_DMAE_BREQ)

struct IfxMmicif {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion mmap;
    DebugChannel dbg;
    StaticMemoryBus *host_bus;
    qemu_irq data_out[STATIC_MEMORY_DATA_LINES];
    qemu_irq address_out;
    qemu_irq address_strobe_out;
    qemu_irq cs_out[2];
    qemu_irq wr_out;
    qemu_irq rd_out;
    qemu_irq burst_clock_out;
    qemu_irq aux_out;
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

        case MMICIF_TIMA1:
            p->tima1 = value;
            break;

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
    bool a17 = haddr & MMICIF_MMAP_A17;
    uint32_t value = static_memory_bus_read(p->host_bus, a17);

    switch (size) {
        case 1:
            return extract32(value, (haddr & 1) * 8, 8);
        case 2:
            return value;
        default:
            return value | ((uint32_t) static_memory_bus_read(p->host_bus, a17) << MMICIF_HOST_HALFWORD_BITS);
    }
}

static void mmicif_mmap_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxMmicif *p = opaque;
    bool a17 = haddr & MMICIF_MMAP_A17;

    switch (size) {
        case 1:
            static_memory_bus_write(p->host_bus, a17, (value & 0xFF) << ((haddr & 1) * 8));
            break;
        case 2:
            static_memory_bus_write(p->host_bus, a17, value);
            break;
        default:
            static_memory_bus_write(p->host_bus, a17, value);
            static_memory_bus_write(p->host_bus, a17, value >> MMICIF_HOST_HALFWORD_BITS);
            break;
    }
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

static void mmicif_handle_pin(void *_opaque, int _n, int _level) {
}

/* The mapped window belongs to timing set 1, whose chip select is CS1. */
static void mmicif_init_pins(IfxMmicif *p, DeviceState *dev) {
    static const char *const data_lines[STATIC_MEMORY_DATA_LINES] = {
        "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10", "D11", "D12", "D13", "D14", "D15",
    };
    const char *roles[STATIC_MEMORY_PINS] = {
        [STATIC_MEMORY_SIGNAL_CS] = "CS1",
        [STATIC_MEMORY_SIGNAL_WR] = "WR",
        [STATIC_MEMORY_SIGNAL_RD] = "RD",
        [STATIC_MEMORY_SIGNAL_WAIT] = "WAIT",
        [STATIC_MEMORY_SIGNAL_ADDRESS] = "A17",
    };

    for (int i = 0; i < STATIC_MEMORY_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, mmicif_handle_pin, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_out[i], data_lines[i], 1);
        roles[STATIC_MEMORY_SIGNAL_D0 + i] = data_lines[i];
    }
    qdev_init_gpio_in_named(dev, mmicif_handle_pin, "WAIT", 1);
    qdev_init_gpio_out_named(dev, &p->address_out, "A17", 1);
    qdev_init_gpio_out_named(dev, &p->address_strobe_out, "ADV", 1);
    qdev_init_gpio_out_named(dev, &p->cs_out[0], "CS0", 1);
    qdev_init_gpio_out_named(dev, &p->cs_out[1], "CS1", 1);
    qdev_init_gpio_out_named(dev, &p->wr_out, "WR", 1);
    qdev_init_gpio_out_named(dev, &p->rd_out, "RD", 1);
    qdev_init_gpio_out_named(dev, &p->burst_clock_out, "CLK", 1);
    qdev_init_gpio_out_named(dev, &p->aux_out, "AUX", 1);
    pin_group_add_bus(dev, "HOST", &static_memory_pin_protocol, roles, BUS(p->host_bus));
}

static void mmicif_init(Object *obj) {
    IfxMmicif *p = IFX_MMICIF(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    memory_region_init_io(&p->mmio, obj, &mmicif_io_ops, p, TYPE_IFX_MMICIF, MMICIF_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    memory_region_init_io(&p->mmap, obj, &mmicif_mmap_ops, p, "ifx-mmicif-mmap", MMICIF_MMAP_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmap);
    p->host_bus = static_memory_bus_new(DEVICE(obj), "HOST");
    mmicif_init_pins(p, DEVICE(obj));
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
    qemu_irq_raise(p->address_strobe_out);
    qemu_irq_raise(p->cs_out[0]);
    qemu_irq_raise(p->cs_out[1]);
    qemu_irq_raise(p->wr_out);
    qemu_irq_raise(p->rd_out);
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
    type_register_static(&mmicif_info);
}
type_init(mmicif_register_types)
