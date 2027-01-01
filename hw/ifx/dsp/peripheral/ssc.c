/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/fifo32.h"
#include "hw/ssi/ssi.h"

#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define SSC_FIFO_SIZE       32
#define SSC_OPERATING_CONTROL_MASK  (TEAK_SSC_CON_EN | TEAK_SSC_CON_MS)
#define SSC_ERROR_MASK      (TEAK_SSC_CON_TE | TEAK_SSC_CON_RE | TEAK_SSC_CON_PE | TEAK_SSC_CON_BE)

typedef enum SscFifo SscFifo;
typedef enum SscIrq SscIrq;

enum SscFifo {
    SSC_FIFO_RX,
    SSC_FIFO_TX,
};

/* In the order of the interrupt sources. */
enum SscIrq {
    SSC_IRQ_RX,
    SSC_IRQ_TX,
    SSC_IRQ_ERR,
    SSC_IRQ_COUNT,
};

typedef struct IfxDspSsc IfxDspSsc;

struct IfxDspSsc {
    DspPeripheral peripheral;
    uint16_t control;
    uint16_t status;
    uint16_t receive_fifo_control;
    uint16_t transmit_fifo_control;
    uint16_t baud_rate;
    uint16_t fractional_divider;
    uint16_t transmit_data;
    uint16_t transfer_data;
    uint8_t bits;
    uint8_t bit_count;
    uint16_t mask;
    size_t transfer_cycles;
    size_t transfer_cycles_total;
    size_t start_cycles;
    bool transfer_active;
    Fifo32 receive_fifo;
    Fifo32 transmit_fifo;
    SSIBus *bus;
    qemu_irq irqs[SSC_IRQ_COUNT];
};

#define TYPE_IFX_DSP_SSC "ifx-dsp-ssc"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspSsc, IFX_DSP_SSC)

static bool ssc_running(const IfxDspSsc *p) {
    uint16_t required = TEAK_SSC_CON_EN | TEAK_SSC_CON_CLKON | TEAK_SSC_CON_MS;
    return (p->control & required) == required;
}

static size_t ssc_fifo_limit(const IfxDspSsc *p, SscFifo fifo) {
    uint16_t control = fifo == SSC_FIFO_RX ? p->receive_fifo_control : p->transmit_fifo_control;
    uint16_t enabled = fifo == SSC_FIFO_RX ? TEAK_SSC_RXFCON_EN : TEAK_SSC_TXFCON_EN;
    return (control & enabled) != 0 ? SSC_FIFO_SIZE : 1;
}

static void ssc_update_receive_request(IfxDspSsc *p) {
    size_t level = 1;

    if ((p->receive_fifo_control & TEAK_SSC_RXFCON_EN) != 0)
        level = (p->receive_fifo_control & TEAK_SSC_RXFCON_ITL) >> TEAK_SSC_RXFCON_ITL_SHIFT;
    if ((p->receive_fifo_control & TEAK_SSC_RXFCON_TMEN) != 0)
        level = 1;
    if (level == 0)
        level = 1;

    if (fifo32_num_used(&p->receive_fifo) >= level)
        qemu_irq_pulse(p->irqs[SSC_IRQ_RX]);
}

static void ssc_update_transmit_request(IfxDspSsc *p) {
    size_t level = 0;
    bool transparent;
    bool below_threshold;

    if ((p->transmit_fifo_control & TEAK_SSC_TXFCON_EN) != 0)
        level = (p->transmit_fifo_control & TEAK_SSC_TXFCON_ITL) >> TEAK_SSC_TXFCON_ITL_SHIFT;

    transparent = (p->transmit_fifo_control & TEAK_SSC_TXFCON_TMEN) != 0;
    below_threshold = fifo32_num_used(&p->transmit_fifo) <= level;
    if (transparent || below_threshold)
        qemu_irq_pulse(p->irqs[SSC_IRQ_TX]);
}

static void ssc_reset_fifo(IfxDspSsc *p, SscFifo fifo) {
    if (fifo == SSC_FIFO_RX) {
        fifo32_reset(&p->receive_fifo);
    } else {
        fifo32_reset(&p->transmit_fifo);
    }
}

static void ssc_push_receive(IfxDspSsc *p, uint16_t value) {
    size_t limit = ssc_fifo_limit(p, SSC_FIFO_RX);

    if (fifo32_num_used(&p->receive_fifo) >= limit) {
        if ((p->control & TEAK_SSC_CON_REN) != 0) {
            p->status |= TEAK_SSC_CON_RE;
            qemu_irq_pulse(p->irqs[SSC_IRQ_ERR]);
        }
        fifo32_pop(&p->receive_fifo);
    }

    fifo32_push(&p->receive_fifo, value & p->mask);
    ssc_update_receive_request(p);
}

static uint16_t ssc_transfer(IfxDspSsc *p, uint16_t transmitted) {
    uint16_t received = 0;

    if ((p->control & TEAK_SSC_CON_LB) != 0)
        return transmitted;

    if ((p->control & TEAK_SSC_CON_HB) != 0) {
        for (int shift = p->bits - 8; shift >= 0; shift -= 8) {
            uint32_t byte = transmitted >> shift & UINT8_MAX;
            received |= (ssi_transfer(p->bus, byte) & UINT8_MAX) << shift;
        }
    } else {
        for (size_t shift = 0; shift < p->bits; shift += 8) {
            uint32_t byte = transmitted >> shift & UINT8_MAX;
            received |= (ssi_transfer(p->bus, byte) & UINT8_MAX) << shift;
        }
    }
    return received;
}

static void ssc_start_transfer(IfxDspSsc *p) {
    if (p->transfer_active || !ssc_running(p))
        return;
    if (fifo32_is_empty(&p->transmit_fifo))
        return;

    p->transfer_data = fifo32_pop(&p->transmit_fifo);
    p->transfer_cycles_total = p->bits * 2U * ((size_t) p->baud_rate + 1U);
    p->transfer_cycles = p->transfer_cycles_total;
    p->bit_count = 0;
    p->transfer_active = true;
    p->status |= TEAK_SSC_CON_BSY;

    ssc_update_transmit_request(p);
}

static void ssc_complete_transfer(IfxDspSsc *p) {
    uint16_t received = ssc_transfer(p, p->transfer_data);

    p->transfer_active = false;
    p->status &= (uint16_t) ~TEAK_SSC_CON_BSY;
    p->bit_count = 0;

    ssc_push_receive(p, received);
    ssc_update_transmit_request(p);
}

static uint16_t ssc_read_receive(IfxDspSsc *p) {
    uint16_t value;

    if (fifo32_is_empty(&p->receive_fifo)) {
        if ((p->control & TEAK_SSC_CON_REN) != 0) {
            p->status |= TEAK_SSC_CON_RE;
            qemu_irq_pulse(p->irqs[SSC_IRQ_ERR]);
        }
        return 0;
    }

    value = fifo32_pop(&p->receive_fifo);
    ssc_update_receive_request(p);
    return value;
}

static void ssc_write_transmit(IfxDspSsc *p, uint16_t value) {
    size_t limit = ssc_fifo_limit(p, SSC_FIFO_TX);
    bool idle = !p->transfer_active && fifo32_is_empty(&p->transmit_fifo);

    p->transmit_data = value & p->mask;

    if (fifo32_num_used(&p->transmit_fifo) >= limit) {
        if ((p->control & TEAK_SSC_CON_TEN) != 0) {
            p->status |= TEAK_SSC_CON_TE;
            qemu_irq_pulse(p->irqs[SSC_IRQ_ERR]);
        }
        fifo32_pop(&p->transmit_fifo);
    }

    fifo32_push(&p->transmit_fifo, p->transmit_data);

    if (idle)
        p->start_cycles = 2U * ((size_t) p->baud_rate + 1U);
}

static void ssc_advance(IfxDspSsc *p, size_t cycles) {
    while (cycles != 0 && ssc_running(p)) {
        if (!p->transfer_active && p->start_cycles != 0) {
            if (cycles < p->start_cycles) {
                p->start_cycles -= cycles;
                return;
            }
            cycles -= p->start_cycles;
            p->start_cycles = 0;
        }

        ssc_start_transfer(p);

        if (!p->transfer_active)
            return;

        if (cycles < p->transfer_cycles) {
            p->transfer_cycles -= cycles;
            p->bit_count = (p->transfer_cycles_total - p->transfer_cycles) /
                (2U * ((size_t) p->baud_rate + 1U));
            return;
        }

        cycles -= p->transfer_cycles;
        ssc_complete_transfer(p);
    }
}

static size_t ssc_get_cycles_until_event(const IfxDspSsc *p) {
    if (!ssc_running(p))
        return SIZE_MAX;
    if (p->transfer_active)
        return p->transfer_cycles;
    return fifo32_is_empty(&p->transmit_fifo) ? SIZE_MAX : p->start_cycles;
}

static void ssc_update(DspPeripheral *peripheral) {
    IfxDspSsc *p = container_of(peripheral, IfxDspSsc, peripheral);

    ssc_advance(p, dsp_peripheral_take_cycles(peripheral));
    dsp_peripheral_arm_event(peripheral, ssc_get_cycles_until_event(p));
}

static bool ssc_is_active(DspPeripheral *peripheral) {
    return ssc_get_cycles_until_event(container_of(peripheral, IfxDspSsc, peripheral)) != SIZE_MAX;
}

static uint64_t ssc_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspSsc *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    ssc_update(&p->peripheral);
    switch (offset) {
        case TEAK_SSC_CON:
            if ((p->control & TEAK_SSC_CON_EN) != 0) {
                value = p->control & SSC_OPERATING_CONTROL_MASK;
                value |= p->status | p->bit_count;
            } else {
                value = p->control;
            }
            break;

        case TEAK_SSC_WHBCON:
            value = 0;
            break;

        case TEAK_SSC_TXB:
            value = p->transmit_data;
            break;

        case TEAK_SSC_RXB:
            value = ssc_read_receive(p);
            break;

        case TEAK_SSC_RXFCON:
            value = p->receive_fifo_control;
            break;

        case TEAK_SSC_TXFCON:
            value = p->transmit_fifo_control;
            break;

        case TEAK_SSC_FSTAT:
            value = 0;
            if ((p->receive_fifo_control & TEAK_SSC_RXFCON_EN) != 0)
                value |= fifo32_num_used(&p->receive_fifo) << TEAK_SSC_FSTAT_RXFFL_SHIFT;
            if ((p->transmit_fifo_control & TEAK_SSC_TXFCON_EN) != 0)
                value |= fifo32_num_used(&p->transmit_fifo) << TEAK_SSC_FSTAT_TXFFL_SHIFT;
            break;

        case TEAK_SSC_BR:
            value = p->baud_rate;
            break;

        case TEAK_SSC_FDV:
            value = p->fractional_divider;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void ssc_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspSsc *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    ssc_update(&p->peripheral);
    switch (offset) {
        case TEAK_SSC_CON:
            p->control = value;
            p->bits = (value & TEAK_SSC_CON_BM) + 1;
            p->mask = p->bits == 16 ? UINT16_MAX : BIT(p->bits) - 1;

            if ((value & TEAK_SSC_CON_EN) == 0) {
                p->transfer_active = false;
                p->start_cycles = 0;
                p->status = 0;
                p->bit_count = 0;
            }
            break;

        case TEAK_SSC_WHBCON: {
            uint16_t set_errors = value >> 4 & SSC_ERROR_MASK;

            p->status &= (uint16_t) ~(value & SSC_ERROR_MASK);
            p->status |= set_errors;

            if (set_errors != 0)
                qemu_irq_pulse(p->irqs[SSC_IRQ_ERR]);
            break;
        }

        case TEAK_SSC_TXB:
            ssc_write_transmit(p, value);
            break;

        case TEAK_SSC_RXFCON:
            if ((value & TEAK_SSC_RXFCON_EN) != (p->receive_fifo_control & TEAK_SSC_RXFCON_EN))
                ssc_reset_fifo(p, SSC_FIFO_RX);

            if ((value & TEAK_SSC_RXFCON_FLU) != 0) {
                ssc_reset_fifo(p, SSC_FIFO_RX);
                value &= (uint16_t) ~TEAK_SSC_RXFCON_FLU;
            }

            p->receive_fifo_control = value;
            ssc_update_receive_request(p);
            break;

        case TEAK_SSC_TXFCON:
            if ((value & TEAK_SSC_TXFCON_EN) != (p->transmit_fifo_control & TEAK_SSC_TXFCON_EN))
                ssc_reset_fifo(p, SSC_FIFO_TX);

            if ((value & TEAK_SSC_TXFCON_FLU) != 0) {
                ssc_reset_fifo(p, SSC_FIFO_TX);
                value &= (uint16_t) ~TEAK_SSC_TXFCON_FLU;
            }

            p->transmit_fifo_control = value;
            ssc_update_transmit_request(p);
            break;

        case TEAK_SSC_BR:
            p->baud_rate = value;
            break;

        case TEAK_SSC_FDV:
            p->fractional_divider = value & TEAK_SSC_FDV_VALUE;
            break;
    }

    dsp_peripheral_arm_event(&p->peripheral, ssc_get_cycles_until_event(p));
    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps ssc_mmio_ops = {
    .read = ssc_read,
    .write = ssc_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static const Property ssc_properties[] = {
    DEFINE_PROP_LINK("bus", IfxDspSsc, bus, TYPE_SSI_BUS, SSIBus *),
};

static void ssc_reset(DeviceState *dev) {
    IfxDspSsc *p = IFX_DSP_SSC(dev);

    p->control = 0;
    p->status = 0;
    p->receive_fifo_control = 0x0100;
    p->transmit_fifo_control = 0x0100;
    p->baud_rate = 0;
    p->fractional_divider = 0;
    p->transmit_data = 0;
    p->transfer_data = 0;
    p->bits = 0;
    p->bit_count = 0;
    p->mask = 0;
    p->transfer_cycles = 0;
    p->transfer_cycles_total = 0;
    p->start_cycles = 0;
    p->transfer_active = false;
    fifo32_reset(&p->receive_fifo);
    fifo32_reset(&p->transmit_fifo);
}

static void ssc_finalize(Object *obj) {
    IfxDspSsc *p = IFX_DSP_SSC(obj);

    fifo32_destroy(&p->receive_fifo);
    fifo32_destroy(&p->transmit_fifo);
}

static void ssc_init(Object *obj) {
    IfxDspSsc *p = IFX_DSP_SSC(obj);

    fifo32_create(&p->receive_fifo, SSC_FIFO_SIZE);
    fifo32_create(&p->transmit_fifo, SSC_FIFO_SIZE);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[SSC_IRQ_RX], "RX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[SSC_IRQ_TX], "TX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[SSC_IRQ_ERR], "ERR", 1);
}

static void ssc_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &ssc_mmio_ops;
    class->update = ssc_update;
    class->is_active = ssc_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), ssc_reset);
    device_class_set_props(DEVICE_CLASS(klass), ssc_properties);
}

static const TypeInfo ssc_info = {
    .name = TYPE_IFX_DSP_SSC,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspSsc),
    .instance_init = ssc_init,
    .instance_finalize = ssc_finalize,
    .class_init = ssc_class_init,
};

static void ssc_register_types(void) {
    type_register_static(&ssc_info);
}
type_init(ssc_register_types)
