/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/ifx/mod.h"
#include "regs.h"
#include "ssc-kernel.h"

#define TYPE_IFX_SSC "ifx-ssc"
OBJECT_DECLARE_SIMPLE_TYPE(IfxSsc, IFX_SSC)

struct IfxSsc {
    IfxSscKernel parent_obj;
    IfxClc clc;
    IfxSrb srb;
    qemu_irq irqs[SSC_REQUESTS];

    uint32_t dma_software_requests;
    bool is_dma_tx_cleared;
    bool is_dma_rx_cleared;
    qemu_irq dma_tx_request;
    qemu_irq dma_rx_request;
};

static uint32_t ssc_get_clock_hz(IfxSscKernel *p) {
    return ifx_clc_get_hz(&container_of(p, IfxSsc, parent_obj)->clc);
}

static void ssc_raise_event(IfxSscKernel *p, enum SscEvent event) {
    ifx_srb_set_isr(&container_of(p, IfxSsc, parent_obj)->srb, BIT(event));
}

static void ssc_update_dma(IfxSscKernel *p) {
    IfxSsc *s = container_of(p, IfxSsc, parent_obj);
    uint32_t enabled = ifx_srb_get_dmae(&s->srb);
    bool has_tx_request = (s->dma_software_requests & SSC_ISR_TX) != 0 || ifx_ssc_kernel_has_transmit_request(p);
    bool has_rx_request = (s->dma_software_requests & SSC_ISR_RX) != 0 || ifx_ssc_kernel_has_receive_request(p);

    qemu_set_irq(s->dma_tx_request, (enabled & SSC_DMAE_TX) != 0 && !s->is_dma_tx_cleared && has_tx_request);
    qemu_set_irq(s->dma_rx_request, (enabled & SSC_DMAE_RX) != 0 && !s->is_dma_rx_cleared && has_rx_request);
}

static bool ssc_read(IfxSscKernel *p, uint32_t offset, uint32_t *value) {
    IfxSsc *s = container_of(p, IfxSsc, parent_obj);

    switch (offset) {
        case SSC_CLC:
            *value = ifx_clc_get(&s->clc);
            return true;
        case SSC_IMSC:
            *value = ifx_srb_get_imsc(&s->srb);
            return true;
        case SSC_RIS:
            *value = ifx_srb_get_ris(&s->srb);
            return true;
        case SSC_MIS:
            *value = ifx_srb_get_mis(&s->srb);
            return true;
        case SSC_ICR:
        case SSC_ISR:
            *value = 0;
            return true;
        case SSC_DMAE:
            *value = ifx_srb_get_dmae(&s->srb);
            return true;
        default:
            return ifx_ssc_kernel_read(p, offset, value);
    }
}

static bool ssc_write(IfxSscKernel *p, uint32_t offset, uint32_t value) {
    IfxSsc *s = container_of(p, IfxSsc, parent_obj);

    switch (offset) {
        case SSC_CLC:
            ifx_clc_set(&s->clc, value);
            return true;
        case SSC_IMSC:
            ifx_srb_set_imsc(&s->srb, value);
            return true;
        case SSC_ICR:
            ifx_srb_set_icr(&s->srb, value);
            return true;
        case SSC_ISR:
            ifx_srb_set_isr(&s->srb, value);
            s->dma_software_requests |= value & ifx_srb_get_dmae(&s->srb);
            ssc_update_dma(p);
            return true;
        case SSC_DMAE:
            ifx_srb_set_dmae(&s->srb, value);
            s->dma_software_requests &= value;
            ssc_update_dma(p);
            return true;
        default:
            return ifx_ssc_kernel_write(p, offset, value);
    }
}

static void ssc_handle_dma_tx_clear(void *opaque, int _n, int level) {
    IfxSsc *s = opaque;

    s->is_dma_tx_cleared = level;
    if (level)
        s->dma_software_requests &= ~SSC_ISR_TX;
    ssc_update_dma(opaque);
}

static void ssc_handle_dma_rx_clear(void *opaque, int _n, int level) {
    IfxSsc *s = opaque;

    s->is_dma_rx_cleared = level;
    if (level)
        s->dma_software_requests &= ~SSC_ISR_RX;
    ssc_update_dma(opaque);
}

static void ssc_update_clock(void *opaque) {
    ifx_ssc_kernel_update(opaque);
}

static void ssc_reset(DeviceState *dev) {
    IfxSsc *s = IFX_SSC(dev);

    ifx_clc_set(&s->clc, MOD_CLC_DISR);
    ifx_srb_reset(&s->srb);
    s->dma_software_requests = 0;
    s->is_dma_tx_cleared = false;
    s->is_dma_rx_cleared = false;
    ifx_ssc_kernel_reset(IFX_SSC_KERNEL(dev));
    ssc_update_dma(IFX_SSC_KERNEL(dev));
}

static void ssc_handle_reset(void *opaque, int _n, int level) {
    if (level)
        ssc_reset(opaque);
}

static void ssc_realize(DeviceState *dev, Error **_errp) {
    IfxSsc *s = IFX_SSC(dev);
    IfxSscKernel *p = IFX_SSC_KERNEL(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == SSC_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_ssc_debug_regs);
    ifx_clc_guard_mmio(&s->clc, &p->dbg, &p->mmio, SSC_CLC);
    ifx_clc_set_callback(&s->clc, ssc_update_clock, p);
    ifx_srb_init(&s->srb, s->irqs, ARRAY_SIZE(s->irqs));
}

static void ssc_unrealize(DeviceState *dev) {
    ifx_srb_destroy(&IFX_SSC(dev)->srb);
}

static void ssc_init(Object *obj) {
    IfxSsc *s = IFX_SSC(obj);
    DeviceState *dev = DEVICE(obj);

    ifx_clc_init(&s->clc, dev);
    for (int i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
    qdev_init_gpio_in_named(dev, ssc_handle_dma_tx_clear, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &s->dma_tx_request, "DMAC_TX_BREQ", 1);
    qdev_init_gpio_in_named(dev, ssc_handle_dma_rx_clear, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &s->dma_rx_request, "DMAC_RX_BREQ", 1);
    qdev_init_gpio_in_named(dev, ssc_handle_reset, "MODULE_RESET", 1);
}

static void ssc_class_init(ObjectClass *klass, const void *_data) {
    IfxSscKernelClass *sc = IFX_SSC_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    sc->get_clock_hz = ssc_get_clock_hz;
    sc->raise_event = ssc_raise_event;
    sc->update_dma = ssc_update_dma;
    sc->read = ssc_read;
    sc->write = ssc_write;
    dc->realize = ssc_realize;
    dc->unrealize = ssc_unrealize;
    device_class_set_legacy_reset(dc, ssc_reset);
}

static const TypeInfo ssc_types[] = {
    {
        .name = TYPE_IFX_SSC,
        .parent = TYPE_IFX_SSC_KERNEL,
        .instance_size = sizeof(IfxSsc),
        .instance_init = ssc_init,
        .class_init = ssc_class_init,
    },
};

DEFINE_TYPES(ssc_types)
