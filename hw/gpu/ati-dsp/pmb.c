/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/main-loop.h"
#include "hw/core/irq.h"

#include "modules.h"
#include "pmb-regs.h"

#define WINDOW_REGISTERS_SIZE (PMB_CACHE_OFFSET1 - PMB_CACHE_OFFSET0)
#define WINDOW_REGISTERS_END (PMB_CACHE_OFFSET0 + ATI_DSP_WINDOWS * WINDOW_REGISTERS_SIZE)
#define ACCESS_DELAY_MASK (PMB_ACCESS_DELAY_DELAY0 | PMB_ACCESS_DELAY_UNK10 | PMB_ACCESS_DELAY_DELAY1)

/* Addresses on the bus of the core */
#define BUS_UNCACHED BIT(31)
#define BUS_NONCACHE1_BASE 0xC0000000

enum AtiDspWindow ati_dsp_pmb_get_window(uint32_t bus_address) {
    if (!(bus_address & BUS_UNCACHED))
        return ATI_DSP_WINDOW_CACHE0 + extract32(bus_address, ATI_DSP_WINDOW_SHIFT, 2);
    return bus_address >= BUS_NONCACHE1_BASE ? ATI_DSP_WINDOW_NONCACHE1 : ATI_DSP_WINDOW_NONCACHE0;
}

uint32_t ati_dsp_pmb_get_base(AtiDspPmb *pmb, enum AtiDspWindow window) {
    return qatomic_read(&pmb->offsets[window]);
}

uint32_t ati_dsp_pmb_get_chip_address(AtiDspPmb *pmb, uint32_t bus_address) {
    uint32_t base = ati_dsp_pmb_get_base(pmb, ati_dsp_pmb_get_window(bus_address));
    return (base + bus_address) % ATI_DSP_CHIP_MEMORY_SIZE;
}

static uint64_t pmb_read(void *opaque, hwaddr offset, unsigned _size) {
    AtiDspPmb *pmb = opaque;

    switch (offset) {
        case PMB_CACHE_OFFSET0 ... WINDOW_REGISTERS_END - 1: {
            uint32_t window = offset / WINDOW_REGISTERS_SIZE;
            const uint32_t *bounds = offset % WINDOW_REGISTERS_SIZE ? pmb->sizes : pmb->offsets;

            return qatomic_read(&bounds[window]);
        }

        case PMB_ACCESS_DELAY:
            return qatomic_read(&pmb->access_delay);
    }
    return 0;
}

static void pmb_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    AtiDspPmb *pmb = opaque;

    BQL_LOCK_GUARD();

    switch (offset) {
        case PMB_CACHE_OFFSET0 ... WINDOW_REGISTERS_END - 1: {
            uint32_t window = offset / WINDOW_REGISTERS_SIZE;

            if (offset % WINDOW_REGISTERS_SIZE) {
                qatomic_set(&pmb->sizes[window], value & PMB_CACHE_SIZE0_SIZE);
            } else {
                qatomic_set(&pmb->offsets[window], value & PMB_CACHE_OFFSET0_ADDR);
                qemu_irq_pulse(pmb->update_out);
            }
            break;
        }

        case PMB_ACCESS_DELAY:
            qatomic_set(&pmb->access_delay, value & ACCESS_DELAY_MASK);
            break;
    }
}

static const MemoryRegionOps pmb_ops = {
    .read = pmb_read,
    .write = pmb_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void pmb_reset_hold(Object *obj, ResetType _type) {
    AtiDspPmb *pmb = ATI_DSP_PMB(obj);

    memset(pmb->offsets, 0, sizeof(pmb->offsets));
    memset(pmb->sizes, 0, sizeof(pmb->sizes));
    pmb->access_delay = 0;
    qemu_irq_pulse(pmb->update_out);
}

static void pmb_init(Object *obj) {
    AtiDspPmb *pmb = ATI_DSP_PMB(obj);

    qdev_init_gpio_out_named(DEVICE(obj), &pmb->update_out, "UPDATE", 1);
    memory_region_init_io(&pmb->mmio, obj, &pmb_ops, pmb, "ati-dsp-pmb", PMB_IO_SIZE);
    memory_region_enable_lockless_io(&pmb->mmio);
}

static void pmb_realize(DeviceState *dev, Error **_errp) {
    AtiDspPmb *pmb = ATI_DSP_PMB(dev);

    debug_channel_init_device_regs(&pmb->dbg, dev, &ati_dsp_pmb_debug_regs);
    debug_channel_attach_mr(&pmb->dbg, &pmb->mmio, 0);
}

static void pmb_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = pmb_realize;
    dc->user_creatable = false;
    rc->phases.hold = pmb_reset_hold;
}

static const TypeInfo pmb_types[] = {
    {
        .name = TYPE_ATI_DSP_PMB,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AtiDspPmb),
        .instance_init = pmb_init,
        .class_init = pmb_class_init,
    },
};

DEFINE_TYPES(pmb_types)
