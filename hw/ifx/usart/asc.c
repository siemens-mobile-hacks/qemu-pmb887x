/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/ifx/mod.h"
#include "regs.h"
#include "usart-kernel.h"

#define TYPE_IFX_ASC "ifx-asc"
OBJECT_DECLARE_SIMPLE_TYPE(IfxAsc, IFX_ASC)

/* The last request, AS, has no event in the model. */
#define ASC_REQUESTS (USART_EVENTS + 1)

struct IfxAsc {
    IfxUsartKernel parent_obj;
    Clock *clock;
    qemu_irq irqs[ASC_REQUESTS];
};

static uint32_t asc_get_clock_hz(IfxUsartKernel *p) {
    return clock_get_hz(container_of(p, IfxAsc, parent_obj)->clock);
}

static void asc_raise_event(IfxUsartKernel *p, enum UsartEvent event) {
    qemu_irq_pulse(container_of(p, IfxAsc, parent_obj)->irqs[event]);
}

static void asc_update_dma(IfxUsartKernel *_p) {
}

static void asc_update_clock(void *opaque, ClockEvent _event) {
    ifx_usart_kernel_update(opaque);
}

static void asc_select_txd(void *opaque, int _n, int level) {
    IFX_USART_KERNEL(opaque)->is_txd_selected = level != 0;
}

static int asc_get_output_level(PinLevelSource *source, const char *line, int _n, int64_t now_ns) {
    return g_str_equal(line, "TXD") ? ifx_usart_kernel_get_txd_level(IFX_USART_KERNEL(source), now_ns) : -1;
}

static int asc_get_input_level(PinLevelSource *source, const char *line, int _n, int64_t now_ns) {
    return g_str_equal(line, "RXD") ? ifx_usart_kernel_get_rxd_level(IFX_USART_KERNEL(source), now_ns) : -1;
}

static void asc_reset_hold(Object *obj, ResetType _type) {
    ifx_usart_kernel_reset(IFX_USART_KERNEL(obj));
}

static void asc_realize(DeviceState *dev, Error **_errp) {
    IfxUsartKernel *p = IFX_USART_KERNEL(dev);

    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_usart_debug_regs);
}

static void asc_init(Object *obj) {
    IfxAsc *s = IFX_ASC(obj);
    DeviceState *dev = DEVICE(obj);

    s->clock = qdev_init_clock_in(dev, "clk", asc_update_clock, s, ClockUpdate);
    qdev_init_gpio_in_named(dev, asc_select_txd, "TXD_EN", 1);
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
}

static void asc_class_init(ObjectClass *klass, const void *_data) {
    IfxUsartKernelClass *uc = IFX_USART_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    uc->get_clock_hz = asc_get_clock_hz;
    uc->raise_event = asc_raise_event;
    uc->update_dma = asc_update_dma;
    uc->read = ifx_usart_kernel_read;
    uc->write = ifx_usart_kernel_write;
    PIN_LEVEL_SOURCE_CLASS(klass)->get_level = asc_get_output_level;
    PIN_LEVEL_SOURCE_CLASS(klass)->get_input_level = asc_get_input_level;
    RESETTABLE_CLASS(klass)->phases.hold = asc_reset_hold;
    dc->realize = asc_realize;
    dc->vmsd = &vmstate_ifx_usart_kernel;
}

static const TypeInfo asc_types[] = {
    {
        .name = TYPE_IFX_ASC,
        .parent = TYPE_IFX_USART_KERNEL,
        .instance_size = sizeof(IfxAsc),
        .instance_init = asc_init,
        .class_init = asc_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_PIN_LEVEL_SOURCE },
            { }
        },
    },
};

DEFINE_TYPES(asc_types)
