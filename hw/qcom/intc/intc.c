/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_INTC "qcom-intc"
OBJECT_DECLARE_SIMPLE_TYPE(QcomIntc, QCOM_INTC)

#define INTC_SOURCES 41

struct QcomIntc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq irq;

    uint64_t levels;
    uint64_t pending;
    uint64_t mask;
};

static void intc_update(QcomIntc *p) {
    qemu_set_irq(p->irq, (p->pending & p->mask) != 0);
}

static void intc_handle_source(void *opaque, int source, int level) {
    QcomIntc *p = opaque;
    bool was_asserted = extract64(p->levels, source, 1);

    p->levels = deposit64(p->levels, source, 1, level);
    if (level && !was_asserted)
        p->pending |= BIT_ULL(source);
    intc_update(p);
}

static uint64_t intc_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomIntc *p = opaque;

    switch (addr) {
        case INTC_IRQ_STATUS_0:
            return extract64(p->pending, 0, 32);
        case INTC_IRQ_STATUS_1:
            return extract64(p->pending, 32, 32);
        case INTC_IRQ_MASK_0:
            return extract64(p->mask, 0, 32);
        case INTC_IRQ_MASK_1:
            return extract64(p->mask, 32, 32);
        default:
            return 0;
    }
}

static void intc_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomIntc *p = opaque;

    switch (addr) {
        case INTC_IRQ_CLEAR_0:
            p->pending &= ~value;
            break;
        case INTC_IRQ_CLEAR_1:
            p->pending &= ~(value << 32);
            break;
        case INTC_IRQ_MASK_0:
            p->mask = deposit64(p->mask, 0, 32, value);
            break;
        case INTC_IRQ_MASK_1:
            p->mask = deposit64(p->mask, 32, 32, value);
            break;
        default:
            break;
    }
    intc_update(p);
}

static const MemoryRegionOps intc_io_ops = {
    .read = intc_io_read,
    .write = intc_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void intc_init(Object *obj) {
    QcomIntc *p = QCOM_INTC(obj);

    memory_region_init_io(&p->mmio, obj, &intc_io_ops, p, TYPE_QCOM_INTC, INTC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    qdev_init_gpio_in(DEVICE(obj), intc_handle_source, INTC_SOURCES);
}

static void intc_realize(DeviceState *dev, Error **_errp) {
    QcomIntc *p = QCOM_INTC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_intc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void intc_reset(DeviceState *dev) {
    QcomIntc *p = QCOM_INTC(dev);

    p->pending = 0;
    p->mask = 0;
    intc_update(p);
}

static void intc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = intc_realize;
    device_class_set_legacy_reset(dc, intc_reset);
}

static const TypeInfo intc_types[] = {
    {
        .name = TYPE_QCOM_INTC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomIntc),
        .instance_init = intc_init,
        .class_init = intc_class_init,
    },
};

DEFINE_TYPES(intc_types)
