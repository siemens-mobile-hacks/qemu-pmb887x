/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "capcom-kernel.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/ifx/mod.h"
#include "regs.h"

#define TYPE_IFX_CAPCOM_DIRECT "ifx-capcom-direct"
OBJECT_DECLARE_SIMPLE_TYPE(IfxCapcomDirect, IFX_CAPCOM_DIRECT)

struct IfxCapcomDirect {
    IfxCapcomKernel parent_obj;
    Clock *clock;
    qemu_irq irqs[CAPCOM_EVENTS];
};

static uint32_t capcom_get_clock_hz(IfxCapcomKernel *p) {
    return clock_get_hz(container_of(p, IfxCapcomDirect, parent_obj)->clock);
}

static void capcom_raise_event(IfxCapcomKernel *p, enum CapcomEvent event) {
    qemu_irq_pulse(container_of(p, IfxCapcomDirect, parent_obj)->irqs[event]);
}

static bool capcom_is_event_pending(IfxCapcomKernel *_p, enum CapcomEvent _event) {
    return false;
}

static void capcom_update_clock(void *opaque, ClockEvent _event) {
    ifx_capcom_kernel_update(opaque);
}

static void capcom_reset_hold(Object *obj, ResetType _type) {
    ifx_capcom_kernel_reset(IFX_CAPCOM_KERNEL(obj));
}

static void capcom_realize(DeviceState *dev, Error **_errp) {
    IfxCapcomKernel *p = IFX_CAPCOM_KERNEL(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == CAPCOM_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_capcom_debug_regs);
}

static void capcom_init(Object *obj) {
    IfxCapcomDirect *s = IFX_CAPCOM_DIRECT(obj);

    s->clock = qdev_init_clock_in(DEVICE(obj), "clk", capcom_update_clock, s, ClockUpdate);
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
}

static void capcom_class_init(ObjectClass *klass, const void *_data) {
    IfxCapcomKernelClass *cc = IFX_CAPCOM_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    cc->get_clock_hz = capcom_get_clock_hz;
    cc->raise_event = capcom_raise_event;
    cc->is_event_pending = capcom_is_event_pending;
    cc->read = ifx_capcom_kernel_read;
    cc->write = ifx_capcom_kernel_write;
    RESETTABLE_CLASS(klass)->phases.hold = capcom_reset_hold;
    dc->realize = capcom_realize;
    dc->vmsd = &vmstate_ifx_capcom_kernel;
}

static const TypeInfo capcom_types[] = {
    {
        .name = TYPE_IFX_CAPCOM_DIRECT,
        .parent = TYPE_IFX_CAPCOM_KERNEL,
        .instance_size = sizeof(IfxCapcomDirect),
        .instance_init = capcom_init,
        .class_init = capcom_class_init,
    },
};

DEFINE_TYPES(capcom_types)
