/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/ifx/mod.h"
#include "qapi/error.h"
#include "regs.h"
#include "usart-kernel.h"

#define TYPE_IFX_USART "ifx-usart"
OBJECT_DECLARE_SIMPLE_TYPE(IfxUsart, IFX_USART)

struct IfxUsart {
    IfxUsartKernel parent_obj;
    IfxClc clc;
    IfxSrb srb;
    qemu_irq irqs[USART_EVENTS];

    uint32_t dma_control;
    bool is_dma_tx_cleared;
    bool is_dma_rx_cleared;
    qemu_irq dma_tx_request;
    qemu_irq dma_rx_request;
};

static uint32_t usart_get_clock_hz(IfxUsartKernel *p) {
    return ifx_clc_get_hz(&container_of(p, IfxUsart, parent_obj)->clc);
}

static void usart_raise_event(IfxUsartKernel *p, enum UsartEvent event) {
    IfxUsart *s = container_of(p, IfxUsart, parent_obj);

    if (ifx_clc_is_enabled(&s->clc))
        ifx_srb_set_isr(&s->srb, BIT(event));
}

static void usart_update_dma(IfxUsartKernel *p) {
    IfxUsart *s = container_of(p, IfxUsart, parent_obj);
    bool has_tx_request = (s->dma_control & USART_DMAE_TX) && fifo32_is_empty(p->tx_fifo);
    bool has_rx_request = (s->dma_control & USART_DMAE_RX) && ifx_usart_kernel_has_receive_level(p);

    qemu_set_irq(s->dma_tx_request, has_tx_request && !s->is_dma_tx_cleared);
    qemu_set_irq(s->dma_rx_request, has_rx_request && !s->is_dma_rx_cleared);
}

static uint32_t usart_read(IfxUsartKernel *p, uint32_t offset) {
    IfxUsart *s = container_of(p, IfxUsart, parent_obj);

    switch (offset) {
        case USART_CLC:
            return ifx_clc_get(&s->clc);
        case USART_IMSC:
            return ifx_srb_get_imsc(&s->srb);
        case USART_RIS:
            return ifx_srb_get_ris(&s->srb);
        case USART_MIS:
            return ifx_srb_get_mis(&s->srb);
        case USART_ICR:
        case USART_ISR:
            return 0;
        case USART_DMAE:
            return s->dma_control;
        default:
            return ifx_usart_kernel_read(p, offset);
    }
}

static void usart_write(IfxUsartKernel *p, uint32_t offset, uint32_t value) {
    IfxUsart *s = container_of(p, IfxUsart, parent_obj);

    switch (offset) {
        case USART_CLC:
            ifx_clc_set(&s->clc, value);
            break;
        case USART_IMSC:
            ifx_srb_set_imsc(&s->srb, value);
            break;
        case USART_ICR:
            ifx_srb_set_icr(&s->srb, value);
            if (value & USART_ICR_ABDET) {
                p->autobaud_pending = false;
                uart_bus_accept_input(&p->uart);
            }
            break;
        case USART_ISR:
            ifx_srb_set_isr(&s->srb, value);
            break;
        case USART_DMAE:
            s->dma_control = value;
            usart_update_dma(p);
            break;
        default:
            ifx_usart_kernel_write(p, offset, value);
            break;
    }
}

static void usart_handle_dma_tx_clear(void *opaque, int _n, int level) {
    IFX_USART(opaque)->is_dma_tx_cleared = level;
    usart_update_dma(opaque);
}

static void usart_handle_dma_rx_clear(void *opaque, int _n, int level) {
    IFX_USART(opaque)->is_dma_rx_cleared = level;
    usart_update_dma(opaque);
}

static void usart_update_clock(void *opaque) {
    ifx_usart_kernel_update(opaque);
}

static void usart_reset(DeviceState *dev) {
    IfxUsart *s = IFX_USART(dev);

    ifx_clc_set(&s->clc, MOD_CLC_DISR);
    ifx_srb_reset(&s->srb);
    s->dma_control = 0;
    s->is_dma_tx_cleared = false;
    s->is_dma_rx_cleared = false;
    ifx_usart_kernel_reset(IFX_USART_KERNEL(dev));
    usart_update_dma(IFX_USART_KERNEL(dev));
}

static void usart_handle_reset(void *opaque, int _n, int level) {
    if (level)
        usart_reset(opaque);
}

static void usart_realize(DeviceState *dev, Error **errp) {
    IfxUsart *s = IFX_USART(dev);
    IfxUsartKernel *p = IFX_USART_KERNEL(dev);

    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++) {
        if (!s->irqs[i]) {
            error_setg(errp, "%s: IRQ %d is not connected", object_get_typename(OBJECT(dev)), i);
            return;
        }
    }

    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_usart_debug_regs);
    ifx_clc_guard_mmio(&s->clc, &p->dbg, &p->mmio, USART_CLC);
    ifx_clc_set_callback(&s->clc, usart_update_clock, p);
    ifx_srb_init(&s->srb, s->irqs, ARRAY_SIZE(s->irqs));
}

static void usart_unrealize(DeviceState *dev) {
    ifx_srb_destroy(&IFX_USART(dev)->srb);
}

static void usart_init(Object *obj) {
    IfxUsart *s = IFX_USART(obj);
    DeviceState *dev = DEVICE(obj);

    ifx_clc_init(&s->clc, dev);
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
    qdev_init_gpio_in_named(dev, usart_handle_dma_tx_clear, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &s->dma_tx_request, "DMAC_TX_BREQ", 1);
    qdev_init_gpio_in_named(dev, usart_handle_dma_rx_clear, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &s->dma_rx_request, "DMAC_RX_BREQ", 1);
    qdev_init_gpio_in_named(dev, usart_handle_reset, "MODULE_RESET", 1);
}

static void usart_class_init(ObjectClass *klass, const void *_data) {
    IfxUsartKernelClass *uc = IFX_USART_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    uc->get_clock_hz = usart_get_clock_hz;
    uc->raise_event = usart_raise_event;
    uc->update_dma = usart_update_dma;
    uc->read = usart_read;
    uc->write = usart_write;
    dc->realize = usart_realize;
    dc->unrealize = usart_unrealize;
    device_class_set_legacy_reset(dc, usart_reset);
}

static const TypeInfo usart_types[] = {
    {
        .name = TYPE_IFX_USART,
        .parent = TYPE_IFX_USART_KERNEL,
        .instance_size = sizeof(IfxUsart),
        .instance_init = usart_init,
        .class_init = usart_class_init,
    },
};

DEFINE_TYPES(usart_types)
