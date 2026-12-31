/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "capcom-kernel.h"
#include "hw/core/clock.h"
#include "hw/ifx/mod.h"
#include "qapi/error.h"
#include "regs.h"

#define TYPE_IFX_CAPCOM "ifx-capcom"
OBJECT_DECLARE_SIMPLE_TYPE(IfxCapcom, IFX_CAPCOM)

struct IfxCapcom {
    IfxCapcomKernel parent_obj;
    IfxClc clc;
    IfxSrc src[CAPCOM_EVENTS];
    qemu_irq irqs[CAPCOM_EVENTS];
};

static uint32_t capcom_get_clock_hz(IfxCapcomKernel *p) {
    return ifx_clc_get_hz(&container_of(p, IfxCapcom, parent_obj)->clc);
}

static void capcom_raise_event(IfxCapcomKernel *p, enum CapcomEvent event) {
    ifx_src_update(&container_of(p, IfxCapcom, parent_obj)->src[event], 0, MOD_SRC_SETR);
}

static bool capcom_is_event_pending(IfxCapcomKernel *p, enum CapcomEvent event) {
    return container_of(p, IfxCapcom, parent_obj)->src[event].value & MOD_SRC_SRR;
}

static uint32_t capcom_read(IfxCapcomKernel *p, uint32_t offset) {
    IfxCapcom *s = container_of(p, IfxCapcom, parent_obj);

    switch (offset) {
        case CAPCOM_CLC:
            return ifx_clc_get(&s->clc);
        case CAPCOM_CC7_SRC ... CAPCOM_T0_SRC:
            return ifx_src_get(&s->src[(CAPCOM_T0_SRC - offset) / 4]);
        default:
            return ifx_capcom_kernel_read(p, offset);
    }
}

static void capcom_write(IfxCapcomKernel *p, uint32_t offset, uint32_t value) {
    IfxCapcom *s = container_of(p, IfxCapcom, parent_obj);

    switch (offset) {
        case CAPCOM_CLC:
            ifx_clc_set(&s->clc, value);
            break;
        case CAPCOM_CC7_SRC ... CAPCOM_T0_SRC:
            ifx_src_set(&s->src[(CAPCOM_T0_SRC - offset) / 4], value);
            break;
        default:
            ifx_capcom_kernel_write(p, offset, value);
            break;
    }
}

static void capcom_update_clock(void *opaque) {
    ifx_capcom_kernel_update(opaque);
}

static void capcom_reset(DeviceState *dev) {
    IfxCapcom *s = IFX_CAPCOM(dev);

    ifx_clc_set(&s->clc, MOD_CLC_DISR);
    ifx_capcom_kernel_reset(IFX_CAPCOM_KERNEL(dev));
    for (int i = 0; i < ARRAY_SIZE(s->src); i++)
        ifx_src_reset(&s->src[i]);
}

static void capcom_realize(DeviceState *dev, Error **errp) {
    IfxCapcom *s = IFX_CAPCOM(dev);
    IfxCapcomKernel *p = IFX_CAPCOM_KERNEL(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == CAPCOM_ID_BASE);
    if (!clock_has_source(s->clc.clock)) {
        error_setg(errp, "CAPCOM 'clk' input is not connected");
        return;
    }
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++) {
        if (!s->irqs[i]) {
            error_setg(errp, "CAPCOM IRQ %d is not connected", i);
            return;
        }
    }

    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_capcom_debug_regs);
    ifx_clc_guard_mmio(&s->clc, &p->dbg, &p->mmio, CAPCOM_CLC);
    ifx_clc_set_callback(&s->clc, capcom_update_clock, p);
    for (int i = 0; i < ARRAY_SIZE(s->src); i++)
        ifx_src_init(&s->src[i], s->irqs[i]);
}

static void capcom_init(Object *obj) {
    IfxCapcom *s = IFX_CAPCOM(obj);

    ifx_clc_init(&s->clc, DEVICE(obj));
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
}

static void capcom_class_init(ObjectClass *klass, const void *_data) {
    IfxCapcomKernelClass *cc = IFX_CAPCOM_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    cc->get_clock_hz = capcom_get_clock_hz;
    cc->raise_event = capcom_raise_event;
    cc->is_event_pending = capcom_is_event_pending;
    cc->read = capcom_read;
    cc->write = capcom_write;
    dc->realize = capcom_realize;
    device_class_set_legacy_reset(dc, capcom_reset);
}

static const TypeInfo capcom_types[] = {
    {
        .name = TYPE_IFX_CAPCOM,
        .parent = TYPE_IFX_CAPCOM_KERNEL,
        .instance_size = sizeof(IfxCapcom),
        .instance_init = capcom_init,
        .class_init = capcom_class_init,
    },
};

DEFINE_TYPES(capcom_types)
