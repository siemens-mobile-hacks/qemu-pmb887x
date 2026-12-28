/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_INTC "qcom-intc"
OBJECT_DECLARE_SIMPLE_TYPE(QcomIntc, QCOM_INTC)

#define INTC_SOURCES 41
#define INTC_PRIORITY_IDLE (-1)

struct QcomIntc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq irq;

    uint64_t levels;
    uint64_t pending;
    uint64_t mask;
    uint8_t priority[INTC_SOURCES];
    uint8_t priorities_in_service;
    int last_source;
};

static int intc_get_priority_in_service(QcomIntc *p) {
    return p->priorities_in_service ? 31 - clz32(p->priorities_in_service) : INTC_PRIORITY_IDLE;
}

/* Sources of the same priority take turns. */
static int intc_find_source(QcomIntc *p) {
    uint64_t active = p->pending & p->mask;
    int highest_priority = intc_get_priority_in_service(p);
    int found = INTC_IRQ_VEC_INDEX_RD_INDEX_NONE;

    if (!active)
        return found;
    for (int i = 1; i <= INTC_SOURCES; i++) {
        int source = (p->last_source + i) % INTC_SOURCES;

        if (extract64(active, source, 1) && p->priority[source] > highest_priority) {
            highest_priority = p->priority[source];
            found = source;
        }
    }
    return found;
}

static void intc_update(QcomIntc *p) {
    qemu_set_irq(p->irq, intc_find_source(p) != INTC_IRQ_VEC_INDEX_RD_INDEX_NONE);
}

static int intc_begin_service(QcomIntc *p) {
    int source = intc_find_source(p);

    if (source != INTC_IRQ_VEC_INDEX_RD_INDEX_NONE) {
        p->priorities_in_service |= BIT(p->priority[source]);
        p->last_source = source;
    }
    intc_update(p);
    return source;
}

static void intc_end_service(QcomIntc *p) {
    if (p->priorities_in_service)
        p->priorities_in_service &= ~BIT(intc_get_priority_in_service(p));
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
        case INTC_IRQ_VEC_INDEX_RD:
            return intc_begin_service(p);
        case INTC_IRQ_VEC_INDEX_PEND_RD:
            intc_end_service(p);
            return intc_begin_service(p);
        case INTC_IRQ_PRIORITY0 ... INTC_IRQ_PRIORITY40:
            return p->priority[(addr - INTC_IRQ_PRIORITY0) / 4];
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
        case INTC_IRQ_PRIORITY0 ... INTC_IRQ_PRIORITY40:
            p->priority[(addr - INTC_IRQ_PRIORITY0) / 4] = value & INTC_IRQ_PRIORITY_PRIORITY;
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
    memset(p->priority, 0, sizeof(p->priority));
    p->priorities_in_service = 0;
    p->last_source = INTC_SOURCES - 1;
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
