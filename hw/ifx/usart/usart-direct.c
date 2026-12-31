/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/ifx/mod.h"
#include "regs.h"
#include "usart-kernel.h"

#define TYPE_IFX_USART_DIRECT "ifx-usart-direct"
OBJECT_DECLARE_SIMPLE_TYPE(IfxUsartDirect, IFX_USART_DIRECT)

/* The last request, AS, has no event in the model. */
#define USART_REQUESTS (USART_EVENTS + 1)

struct IfxUsartDirect {
    IfxUsartKernel parent_obj;
    Clock *clock;
    qemu_irq irqs[USART_REQUESTS];
};

static uint32_t usart_get_clock_hz(IfxUsartKernel *p) {
    return clock_get_hz(container_of(p, IfxUsartDirect, parent_obj)->clock);
}

static void usart_raise_event(IfxUsartKernel *p, enum UsartEvent event) {
    qemu_irq_pulse(container_of(p, IfxUsartDirect, parent_obj)->irqs[event]);
}

static void usart_update_dma(IfxUsartKernel *_p) {
}

static void usart_update_clock(void *opaque, ClockEvent _event) {
    ifx_usart_kernel_update(opaque);
}

static void usart_select_txd(void *opaque, int _n, int level) {
    IFX_USART_KERNEL(opaque)->is_txd_selected = level != 0;
}

static int usart_get_output_level(PinLevelSource *source, const char *line, int _n, int64_t now_ns) {
    return g_str_equal(line, "TXD") ? ifx_usart_kernel_get_txd_level(IFX_USART_KERNEL(source), now_ns) : -1;
}

static int usart_get_input_level(PinLevelSource *source, const char *line, int _n, int64_t now_ns) {
    return g_str_equal(line, "RXD") ? ifx_usart_kernel_get_rxd_level(IFX_USART_KERNEL(source), now_ns) : -1;
}

static void usart_reset_hold(Object *obj, ResetType _type) {
    ifx_usart_kernel_reset(IFX_USART_KERNEL(obj));
}

static void usart_realize(DeviceState *dev, Error **_errp) {
    IfxUsartKernel *p = IFX_USART_KERNEL(dev);

    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_usart_debug_regs);
}

static void usart_init(Object *obj) {
    IfxUsartDirect *s = IFX_USART_DIRECT(obj);
    DeviceState *dev = DEVICE(obj);

    s->clock = qdev_init_clock_in(dev, "clk", usart_update_clock, s, ClockUpdate);
    qdev_init_gpio_in_named(dev, usart_select_txd, "TXD_EN", 1);
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
}

static void usart_class_init(ObjectClass *klass, const void *_data) {
    IfxUsartKernelClass *uc = IFX_USART_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    uc->get_clock_hz = usart_get_clock_hz;
    uc->raise_event = usart_raise_event;
    uc->update_dma = usart_update_dma;
    uc->read = ifx_usart_kernel_read;
    uc->write = ifx_usart_kernel_write;
    PIN_LEVEL_SOURCE_CLASS(klass)->get_level = usart_get_output_level;
    PIN_LEVEL_SOURCE_CLASS(klass)->get_input_level = usart_get_input_level;
    RESETTABLE_CLASS(klass)->phases.hold = usart_reset_hold;
    dc->realize = usart_realize;
    dc->vmsd = &vmstate_ifx_usart_kernel;
}

static const TypeInfo usart_types[] = {
    {
        .name = TYPE_IFX_USART_DIRECT,
        .parent = TYPE_IFX_USART_KERNEL,
        .instance_size = sizeof(IfxUsartDirect),
        .instance_init = usart_init,
        .class_init = usart_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_PIN_LEVEL_SOURCE },
            { }
        },
    },
};

DEFINE_TYPES(usart_types)
