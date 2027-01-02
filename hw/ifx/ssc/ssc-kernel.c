/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/ssi/ssi-port.h"
#include "regs.h"
#include "ssc-kernel.h"

#define SSC_CON_STATUS      (SSC_CON_EN | SSC_CON_MS)
#define SSC_CON_ERRORS      (SSC_CON_TE | SSC_CON_RE | SSC_CON_PE | SSC_CON_BE)
#define FIFO_SIZE           32
#define PS_PER_S            1000000000000ULL

enum SSCFifoType {
    SSC_FIFO_RX,
    SSC_FIFO_TX
};

static void ssc_reset_fifo(IfxSscKernel *p, enum SSCFifoType fifo) {
    if (fifo == SSC_FIFO_RX) {
        fifo32_reset(p->rx_fifo);
    } else {
        fifo32_reset(p->tx_fifo);
    }
}

static void ssc_set_fifo(IfxSscKernel *p, enum SSCFifoType fifo, bool buffered) {
    if (fifo == SSC_FIFO_RX) {
        p->rx_fifo = buffered ? &p->rx_fifo_buffered : &p->rx_fifo_single;
    } else {
        p->tx_fifo = buffered ? &p->tx_fifo_buffered : &p->tx_fifo_single;
    }
    ssc_reset_fifo(p, fifo);
}

static bool ssc_is_running(IfxSscKernel *p) {
    return p->klass->get_clock_hz(p) != 0 &&
        (p->con & SSC_CON_EN) != 0 &&
        (p->con & SSC_CON_MS) == SSC_CON_MS_MASTER;
}

static bool ssc_is_tx_level_reached(IfxSscKernel *p) {
    uint32_t tx_level = (p->txfcon & SSC_TXFCON_TXFITL) >> SSC_TXFCON_TXFITL_SHIFT;
    return fifo32_num_used(p->tx_fifo) <= tx_level;
}

static bool ssc_is_rx_level_reached(IfxSscKernel *p) {
    uint32_t rx_level = (p->rxfcon & SSC_RXFCON_RXFITL) >> SSC_RXFCON_RXFITL_SHIFT;
    return fifo32_num_used(p->rx_fifo) >= rx_level;
}

static bool ssc_is_tx_transparent(IfxSscKernel *p) {
    return (p->txfcon & SSC_TXFCON_TXFEN) != 0 && (p->txfcon & SSC_TXFCON_TXTMEN) != 0;
}

bool ifx_ssc_kernel_has_transmit_request(IfxSscKernel *p) {
    bool is_fifo_enabled = (p->txfcon & SSC_TXFCON_TXFEN) != 0;
    return !is_fifo_enabled || ssc_is_tx_transparent(p) || ssc_is_tx_level_reached(p);
}

bool ifx_ssc_kernel_has_receive_request(IfxSscKernel *p) {
    bool is_fifo_enabled = (p->rxfcon & SSC_RXFCON_RXFEN) != 0;
    bool is_transparent = (p->rxfcon & SSC_RXFCON_RXTMEN) != 0;
    return !is_fifo_enabled || is_transparent || ssc_is_rx_level_reached(p);
}

/* The enable bit of an error has the same position as its flag. */
static void ssc_raise_error(IfxSscKernel *p, uint32_t flag, const char *reason) {
    bool is_enabled = (p->con & flag) != 0;

    if (is_enabled || p->has_masked_error_flags)
        p->status |= flag;
    if (is_enabled) {
        DEBUG_LOG(&p->dbg, "%s\n", reason);
        p->klass->raise_event(p, SSC_EVENT_ERR);
    }
}

static void ssc_receive_word(IfxSscKernel *p, uint16_t value) {
    bool is_first_word = fifo32_is_empty(p->rx_fifo);

    if (fifo32_is_full(p->rx_fifo)) {
        fifo32_replace_last(p->rx_fifo, value);
        ssc_raise_error(p, SSC_CON_RE, "RX FIFO overflow");
    } else {
        fifo32_push(p->rx_fifo, value);
    }

    bool is_requested;
    if ((p->rxfcon & SSC_RXFCON_RXFEN) == 0) {
        is_requested = true;
    } else if ((p->rxfcon & SSC_RXFCON_RXTMEN) != 0) {
        is_requested = is_first_word;
    } else {
        is_requested = ssc_is_rx_level_reached(p);
    }
    if (is_requested)
        p->klass->raise_event(p, SSC_EVENT_RX);
    p->klass->update_dma(p);
}

static void ssc_transfer_word(IfxSscKernel *p) {
    uint16_t received = 0;
    if ((p->con & SSC_CON_LB)) {
        received = p->tx_data;
    } else {
        if ((p->con & SSC_CON_HB_MSB) != 0) {
            for (int shift = p->bits - 8; shift >= 0; shift -= 8)
                received |= (ssi_transfer(p->bus, (p->tx_data >> shift) & 0xFF) & 0xFF) << shift;
        } else {
            for (int shift = 0; shift < p->bits; shift += 8)
                received |= (ssi_transfer(p->bus, (p->tx_data >> shift) & 0xFF) & 0xFF) << shift;
        }
    }

    ssc_receive_word(p, received & p->mask);
}

static int64_t ssc_get_now_ps(void) {
    return qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) * 1000;
}

static uint64_t ssc_get_half_bit_ps(IfxSscKernel *p) {
    return ((p->br & SSC_BR_BR_VALUE) + 1) * PS_PER_S / p->klass->get_clock_hz(p);
}

static bool ssc_transfer_load(IfxSscKernel *p, int64_t start_ps) {
    if (p->transfer_pending || !ssc_is_running(p) || fifo32_is_empty(p->tx_fifo))
        return false;

    p->tx_data = fifo32_pop(p->tx_fifo);
    p->transfer_pending = true;
    p->transfer_end_ps = start_ps + p->bits * 2 * ssc_get_half_bit_ps(p);
    p->status |= SSC_CON_BSY;

    if (ifx_ssc_kernel_has_transmit_request(p))
        p->klass->raise_event(p, SSC_EVENT_TX);
    p->klass->update_dma(p);
    return true;
}

static void ssc_transfer_complete(void *opaque) {
    IfxSscKernel *p = opaque;
    int64_t now_ps = ssc_get_now_ps();

    while (p->transfer_pending && p->transfer_end_ps <= now_ps) {
        p->transfer_pending = false;
        ssc_transfer_word(p);
        ssc_transfer_load(p, p->transfer_end_ps);
    }

    if (p->transfer_pending) {
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
    } else {
        p->status &= ~SSC_CON_BSY;
    }
}

static void ssc_schedule_transfer(IfxSscKernel *p) {
    if (p->transfer_pending || !ssc_is_running(p))
        return;
    if (ssc_transfer_load(p, ssc_get_now_ps() + ssc_get_half_bit_ps(p)))
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
}

static void ssc_stop_transfer(IfxSscKernel *p) {
    timer_del(p->transfer_timer);
    p->transfer_pending = false;
    p->transfer_remaining_ps = 0;
    p->status &= ~SSC_CON_BSY;
    fifo32_reset(&p->tx_fifo_single);
}

static uint16_t ssc_read_fifo(IfxSscKernel *p) {
    bool is_fifo_enabled = (p->rxfcon & SSC_RXFCON_RXFEN) != 0;

    if (fifo32_is_empty(p->rx_fifo)) {
        if (is_fifo_enabled)
            ssc_raise_error(p, SSC_CON_RE, "RX FIFO underflow");
        return is_fifo_enabled ? 0 : p->rb;
    }

    p->rb = fifo32_pop(p->rx_fifo);
    if (is_fifo_enabled && (p->rxfcon & SSC_RXFCON_RXTMEN) && !fifo32_is_empty(p->rx_fifo))
        p->klass->raise_event(p, SSC_EVENT_RX);
    p->klass->update_dma(p);
    return p->rb;
}

static void ssc_write_error_flags(IfxSscKernel *p, uint32_t value) {
    static const struct SscFlagCommand {
        uint32_t clear;
        uint32_t set;
        uint32_t flag;
    } commands[] = {
        { SSC_WHBCON_CLRTE, SSC_WHBCON_SETTE, SSC_CON_TE },
        { SSC_WHBCON_CLRRE, SSC_WHBCON_SETRE, SSC_CON_RE },
        { SSC_WHBCON_CLRPE, SSC_WHBCON_SETPE, SSC_CON_PE },
        { SSC_WHBCON_CLRBE, SSC_WHBCON_SETBE, SSC_CON_BE },
    };

    for (int i = 0; i < ARRAY_SIZE(commands); i++) {
        bool is_clear = (value & commands[i].clear) != 0;
        bool is_set = (value & commands[i].set) != 0;
        if (is_clear && !is_set) {
            p->status &= ~commands[i].flag;
        } else if (is_set && !is_clear) {
            p->status |= commands[i].flag;
        }
    }
}

static void ssc_write_fifo(IfxSscKernel *p) {
    bool is_fifo_enabled = (p->txfcon & SSC_TXFCON_TXFEN) != 0;
    bool is_first_word = fifo32_is_empty(p->tx_fifo);

    if (!is_fifo_enabled && !ssc_is_running(p))
        return;

    if (fifo32_is_full(p->tx_fifo)) {
        fifo32_replace_last(p->tx_fifo, p->tb);
        if (is_fifo_enabled)
            ssc_raise_error(p, SSC_CON_TE, "TX FIFO overflow");
        return;
    }

    fifo32_push(p->tx_fifo, p->tb);
    if (ssc_is_tx_transparent(p))
        p->klass->raise_event(p, SSC_EVENT_TX);
    p->klass->update_dma(p);
    if (is_first_word)
        ssc_schedule_transfer(p);
}

static void ssc_update_state(IfxSscKernel *p) {
    uint32_t bits = ((p->con & SSC_CON_BM) >> SSC_CON_BM_SHIFT) + 1;
    p->bits = bits;
    p->mask = (1 << bits) - 1;

    if (!ssc_is_running(p))
        ssc_stop_transfer(p);
}

bool ifx_ssc_kernel_read(IfxSscKernel *p, uint32_t offset, uint32_t *value) {
    switch (offset) {
        case SSC_PISEL:
            *value = p->pisel;
            return true;
        case SSC_ID:
            *value = p->module_id;
            return true;
        case SSC_CON:
            *value = (p->con & SSC_CON_EN) ? p->status | (p->con & SSC_CON_STATUS) : p->con;
            return true;
        case SSC_BR:
            *value = p->br;
            return true;
        case SSC_TB:
            *value = p->tb;
            return true;
        case SSC_RB:
            *value = ssc_read_fifo(p);
            return true;
        case SSC_RXFCON:
            *value = p->rxfcon;
            return true;
        case SSC_TXFCON:
            *value = p->txfcon;
            return true;
        case SSC_FSTAT:
            *value = 0;
            if ((p->txfcon & SSC_TXFCON_TXFEN))
                *value |= fifo32_num_used(p->tx_fifo) << SSC_FSTAT_TXFFL_SHIFT;
            if ((p->rxfcon & SSC_RXFCON_RXFEN))
                *value |= fifo32_num_used(p->rx_fifo) << SSC_FSTAT_RXFFL_SHIFT;
            return true;
        case SSC_WHBCON:
            *value = 0;
            return true;
        default:
            *value = 0;
            return false;
    }
}

static uint64_t ssc_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    IfxSscKernel *p = opaque;
    uint32_t byte = haddr & 3;
    uint32_t value;

    if (!p->klass->read(p, haddr - byte, &value))
        DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
    return value >> (byte * 8);
}

bool ifx_ssc_kernel_write(IfxSscKernel *p, uint32_t offset, uint32_t value) {
    switch (offset) {
        case SSC_PISEL:
            p->pisel = value;
            return true;

        case SSC_CON:
            if ((p->con & SSC_CON_EN) == 0) {
                p->con = value;
            } else {
                p->con = (p->con & ~SSC_CON_STATUS) | (value & SSC_CON_STATUS);
                if (!p->has_whb)
                    p->status = (p->status & ~SSC_CON_ERRORS) | (value & SSC_CON_ERRORS);
            }
            ssc_update_state(p);
            return true;

        case SSC_BR:
            p->br = value & SSC_BR_BR_VALUE;
            return true;

        case SSC_TB:
            p->tb = value & p->mask;
            ssc_write_fifo(p);
            return true;

        case SSC_WHBCON:
            ssc_write_error_flags(p, value);
            return true;

        case SSC_RXFCON:
            if ((value & SSC_RXFCON_RXFEN) != (p->rxfcon & SSC_RXFCON_RXFEN))
                ssc_set_fifo(p, SSC_FIFO_RX, (value & SSC_RXFCON_RXFEN) != 0);

            if ((value & SSC_RXFCON_RXFLU)) {
                ssc_reset_fifo(p, SSC_FIFO_RX);
                value &= ~SSC_RXFCON_RXFLU;
            }

            p->rxfcon = value;
            p->klass->update_dma(p);
            return true;

        case SSC_TXFCON: {
            bool was_enabled = (p->txfcon & SSC_TXFCON_TXFEN) != 0;
            bool was_transparent = ssc_is_tx_transparent(p);
            bool is_flushed = (value & SSC_TXFCON_TXFLU) != 0;

            if ((value & SSC_TXFCON_TXFEN) != (p->txfcon & SSC_TXFCON_TXFEN))
                ssc_set_fifo(p, SSC_FIFO_TX, (value & SSC_TXFCON_TXFEN) != 0);

            if (is_flushed) {
                ssc_reset_fifo(p, SSC_FIFO_TX);
                value &= ~SSC_TXFCON_TXFLU;
            }

            p->txfcon = value;
            if ((was_transparent && is_flushed) || (!was_enabled && ssc_is_tx_transparent(p)))
                p->klass->raise_event(p, SSC_EVENT_TX);
            p->klass->update_dma(p);
            return true;
        }

        default:
            return false;
    }
}

static void ssc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxSscKernel *p = opaque;
    uint32_t byte = haddr & 3;
    hwaddr reg = haddr - byte;

    if (size < sizeof(uint32_t) && reg != SSC_RB) {
        uint32_t current;
        p->klass->read(p, reg, &current);
        value = deposit32(current, byte * 8, size * 8, value);
    }
    if (!p->klass->write(p, reg, value))
        DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", reg, value);
}

static const MemoryRegionOps io_ops = {
    .read           = ssc_io_read,
    .write          = ssc_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void ssc_handle_gpio_input(void *opaque, int id, int level) {
    // nothing
}

void ifx_ssc_kernel_update(IfxSscKernel *p) {
    if (p->klass->get_clock_hz(p) == 0) {
        if (timer_pending(p->transfer_timer)) {
            p->transfer_remaining_ps = MAX(1, p->transfer_end_ps - ssc_get_now_ps());
            timer_del(p->transfer_timer);
        }
    } else if (p->transfer_remaining_ps != 0) {
        p->transfer_end_ps = ssc_get_now_ps() + p->transfer_remaining_ps;
        p->transfer_remaining_ps = 0;
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
    }
}

static void ssc_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxSscKernel *p = IFX_SSC_KERNEL(obj);

    p->klass = IFX_SSC_KERNEL_GET_CLASS(obj);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_IFX_SSC_KERNEL, SSC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->bus = ssi_create_bus(dev, "ifx-ssc");
    static const char *const ssi_lines[SSI_SERIAL_PINS] = {
        [SSI_SERIAL_PIN_SCLK] = "SCLK",
        [SSI_SERIAL_PIN_MTSR] = "MTSR",
        [SSI_SERIAL_PIN_MRST] = "MRST",
    };
    pin_group_add_bus(dev, "SSI", &ssi_serial_pin_protocol, ssi_lines, BUS(p->bus));

    qdev_init_gpio_in_named(dev, ssc_handle_gpio_input, "MRST", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_sclk, "SCLK", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_mtsr, "MTSR", 1);

    fifo32_create(&p->tx_fifo_buffered, FIFO_SIZE);
    fifo32_create(&p->rx_fifo_buffered, FIFO_SIZE);
    fifo32_create(&p->tx_fifo_single, 1);
    fifo32_create(&p->rx_fifo_single, 1);
    p->tx_fifo = &p->tx_fifo_single;
    p->rx_fifo = &p->rx_fifo_single;
    p->transfer_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ssc_transfer_complete, p);
}

static void ssc_finalize(Object *obj) {
    IfxSscKernel *p = IFX_SSC_KERNEL(obj);

    timer_free(p->transfer_timer);
    fifo32_destroy(&p->tx_fifo_buffered);
    fifo32_destroy(&p->rx_fifo_buffered);
    fifo32_destroy(&p->tx_fifo_single);
    fifo32_destroy(&p->rx_fifo_single);
}

void ifx_ssc_kernel_reset(IfxSscKernel *p) {
    ssc_stop_transfer(p);

    p->pisel = 0;
    p->br = 0;
    p->con = 0;
    p->status = 0;
    p->tb = 0;
    p->rb = 0;
    p->rxfcon = 1 << SSC_RXFCON_RXFITL_SHIFT;
    p->txfcon = 1 << SSC_TXFCON_TXFITL_SHIFT;
    p->tx_data = 0;

    ssc_set_fifo(p, SSC_FIFO_RX, false);
    ssc_set_fifo(p, SSC_FIFO_TX, false);

    ssc_update_state(p);
}

static const Property ssc_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxSscKernel, module_id, SSC_ID_BASE),
    DEFINE_PROP_BOOL("whb", IfxSscKernel, has_whb, false),
    DEFINE_PROP_BOOL("masked-error-flags", IfxSscKernel, has_masked_error_flags, false),
};

static void ssc_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), ssc_properties);
}

static const TypeInfo ssc_types[] = {
    {
        .name = TYPE_IFX_SSC_KERNEL,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(IfxSscKernel),
        .instance_init = ssc_init,
        .instance_finalize = ssc_finalize,
        .class_size = sizeof(IfxSscKernelClass),
        .abstract = true,
        .class_init = ssc_class_init,
    },
};

DEFINE_TYPES(ssc_types)
