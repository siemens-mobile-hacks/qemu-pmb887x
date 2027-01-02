/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/ifx/mod.h"
#include "regs.h"
#include "ssc-kernel.h"

#define TYPE_IFX_SSC_DIRECT "ifx-ssc-direct"
OBJECT_DECLARE_SIMPLE_TYPE(IfxSscDirect, IFX_SSC_DIRECT)

struct IfxSscDirect {
    IfxSscKernel parent_obj;
    Clock *clock;
    qemu_irq irqs[SSC_REQUESTS];
};

static uint32_t ssc_get_clock_hz(IfxSscKernel *p) {
    return clock_get_hz(container_of(p, IfxSscDirect, parent_obj)->clock);
}

static void ssc_raise_event(IfxSscKernel *p, enum SscEvent event) {
    qemu_irq_pulse(container_of(p, IfxSscDirect, parent_obj)->irqs[event]);
}

static void ssc_update_dma(IfxSscKernel *_p) {
}

static void ssc_update_clock(void *opaque, ClockEvent _event) {
    ifx_ssc_kernel_update(opaque);
}

static void ssc_reset_hold(Object *obj, ResetType _type) {
    ifx_ssc_kernel_reset(IFX_SSC_KERNEL(obj));
}

static void ssc_realize(DeviceState *dev, Error **_errp) {
    IfxSscKernel *p = IFX_SSC_KERNEL(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == SSC_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_ssc_debug_regs);
}

static void ssc_init(Object *obj) {
    IfxSscDirect *s = IFX_SSC_DIRECT(obj);

    s->clock = qdev_init_clock_in(DEVICE(obj), "clk", ssc_update_clock, s, ClockUpdate);
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
}

static void ssc_class_init(ObjectClass *klass, const void *_data) {
    IfxSscKernelClass *sc = IFX_SSC_KERNEL_CLASS(klass);

    sc->get_clock_hz = ssc_get_clock_hz;
    sc->raise_event = ssc_raise_event;
    sc->update_dma = ssc_update_dma;
    sc->read = ifx_ssc_kernel_read;
    sc->write = ifx_ssc_kernel_write;
    DEVICE_CLASS(klass)->realize = ssc_realize;
    RESETTABLE_CLASS(klass)->phases.hold = ssc_reset_hold;
}

static const TypeInfo ssc_types[] = {
    {
        .name = TYPE_IFX_SSC_DIRECT,
        .parent = TYPE_IFX_SSC_KERNEL,
        .instance_size = sizeof(IfxSscDirect),
        .instance_init = ssc_init,
        .class_init = ssc_class_init,
    },
};

DEFINE_TYPES(ssc_types)
