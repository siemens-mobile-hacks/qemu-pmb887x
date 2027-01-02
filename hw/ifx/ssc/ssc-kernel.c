/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/hw-error.h"
#include "hw/ssi/ssi.h"
#include "hw/ssi/ssi-port.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev-properties.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "qom/object.h"

#include "regs.h"
#include "hw/ifx/mod.h"
#include "qemu/fifo32.h"

#define TYPE_IFX_SSC    "ifx-ssc"
OBJECT_DECLARE_SIMPLE_TYPE(IfxSsc, IFX_SSC)

#define SSC_ID_BASE 0x4500
#define SSC_CON_STATUS      (SSC_CON_EN | SSC_CON_MS)
#define FIFO_SIZE           32
#define PS_PER_S            1000000000000ULL

enum SSCIrqType {
    SSC_IRQ_TX,
    SSC_IRQ_RX,
    SSC_IRQ_ERR,
};

enum SSCFifoType {
    SSC_FIFO_RX,
    SSC_FIFO_TX
};

struct IfxSsc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;

    qemu_irq irq[4];

    uint32_t pisel;
    uint32_t br;
    uint32_t con;
    uint32_t status;
    uint32_t bmreg[6];
    uint32_t unk[5];
    uint16_t tb;
    uint16_t rb;
    uint32_t rxfcon;
    uint32_t txfcon;
    uint32_t pbccon;
    uint32_t bcreg;
    uint32_t bcsel[2];

    Fifo32 tx_fifo_buffered;
    Fifo32 rx_fifo_buffered;

    Fifo32 tx_fifo_single;
    Fifo32 rx_fifo_single;

    Fifo32 *rx_fifo;
    Fifo32 *tx_fifo;
    QEMUTimer *transfer_timer;
    int64_t transfer_end_ps;
    int64_t transfer_remaining_ps;
    uint16_t tx_data;
    bool transfer_pending;

    uint32_t mask;
    uint32_t bits;

    IfxClc clc;
    IfxSrb srb;
    SSIBus *bus;

    qemu_irq gpio_sclk;
    qemu_irq gpio_mtsr;
    qemu_irq gpio_rs;
    qemu_irq gpio_cs;
    qemu_irq gpio_reset;

    int dmac_tx_clr;
    int dmac_rx_clr;
    uint32_t dma_software_requests;

    qemu_irq dmac_tx_breq;
    qemu_irq dmac_rx_breq;
};

static void ssc_reset_fifo(IfxSsc *p, enum SSCFifoType fifo) {
    if (fifo == SSC_FIFO_RX) {
        fifo32_reset(p->rx_fifo);
    } else {
        fifo32_reset(p->tx_fifo);
    }
}

static void ssc_set_fifo(IfxSsc *p, enum SSCFifoType fifo, bool buffered) {
    if (fifo == SSC_FIFO_RX) {
        p->rx_fifo = buffered ? &p->rx_fifo_buffered : &p->rx_fifo_single;
    } else {
        p->tx_fifo = buffered ? &p->tx_fifo_buffered : &p->tx_fifo_single;
    }
    ssc_reset_fifo(p, fifo);
}

static bool ssc_is_running(IfxSsc *p) {
    return ifx_clc_get_hz(&p->clc) != 0 &&
        (p->con & SSC_CON_EN) != 0 &&
        (p->con & SSC_CON_MS) == SSC_CON_MS_MASTER;
}

static bool ssc_is_tx_level_reached(IfxSsc *p) {
    uint32_t tx_level = (p->txfcon & SSC_TXFCON_TXFITL) >> SSC_TXFCON_TXFITL_SHIFT;
    return fifo32_num_used(p->tx_fifo) <= tx_level;
}

static bool ssc_is_rx_level_reached(IfxSsc *p) {
    uint32_t rx_level = (p->rxfcon & SSC_RXFCON_RXFITL) >> SSC_RXFCON_RXFITL_SHIFT;
    return fifo32_num_used(p->rx_fifo) >= rx_level;
}

static bool ssc_is_tx_transparent(IfxSsc *p) {
    return (p->txfcon & SSC_TXFCON_TXFEN) != 0 && (p->txfcon & SSC_TXFCON_TXTMEN) != 0;
}

static bool ssc_is_tx_request_active(IfxSsc *p) {
    bool is_fifo_enabled = (p->txfcon & SSC_TXFCON_TXFEN) != 0;
    return !is_fifo_enabled || ssc_is_tx_transparent(p) || ssc_is_tx_level_reached(p);
}

static bool ssc_is_rx_request_active(IfxSsc *p) {
    bool is_fifo_enabled = (p->rxfcon & SSC_RXFCON_RXFEN) != 0;
    bool is_transparent = (p->rxfcon & SSC_RXFCON_RXTMEN) != 0;
    return !is_fifo_enabled || is_transparent || ssc_is_rx_level_reached(p);
}

static void ssc_update_dma(IfxSsc *p) {
    uint32_t enabled = ifx_srb_get_dmae(&p->srb);
    bool tx_request = (p->dma_software_requests & SSC_ISR_TX) != 0 || ssc_is_tx_request_active(p);
    bool rx_request = (p->dma_software_requests & SSC_ISR_RX) != 0 || ssc_is_rx_request_active(p);

    qemu_set_irq(p->dmac_tx_breq, (enabled & SSC_DMAE_TX) != 0 && !p->dmac_tx_clr && tx_request);
    qemu_set_irq(p->dmac_rx_breq, (enabled & SSC_DMAE_RX) != 0 && !p->dmac_rx_clr && rx_request);
}

static void ssc_raise_error(IfxSsc *p, uint32_t flag) {
    p->status |= flag;
    ifx_srb_set_isr(&p->srb, SSC_ISR_ERR);
}

static void ssc_receive_word(IfxSsc *p, uint16_t value) {
    bool is_first_word = fifo32_is_empty(p->rx_fifo);

    if (fifo32_is_full(p->rx_fifo)) {
        fifo32_replace_last(p->rx_fifo, value);
        if ((p->con & SSC_CON_REN)) {
            DEBUG_LOG(&p->dbg, "RX FIFO overflow\n");
            ssc_raise_error(p, SSC_CON_RE);
        }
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
        ifx_srb_set_isr(&p->srb, SSC_ISR_RX);
    ssc_update_dma(p);
}

static void ssc_transfer_word(IfxSsc *p) {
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

static uint64_t ssc_get_half_bit_ps(IfxSsc *p) {
    return ((p->br & SSC_BR_BR_VALUE) + 1) * PS_PER_S / ifx_clc_get_hz(&p->clc);
}

static bool ssc_transfer_load(IfxSsc *p, int64_t start_ps) {
    if (p->transfer_pending || !ssc_is_running(p) || fifo32_is_empty(p->tx_fifo))
        return false;

    p->tx_data = fifo32_pop(p->tx_fifo);
    p->transfer_pending = true;
    p->transfer_end_ps = start_ps + p->bits * 2 * ssc_get_half_bit_ps(p);
    p->status |= SSC_CON_BSY;

    if (ssc_is_tx_request_active(p))
        ifx_srb_set_isr(&p->srb, SSC_ISR_TX);
    ssc_update_dma(p);
    return true;
}

static void ssc_transfer_complete(void *opaque) {
    IfxSsc *p = opaque;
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

static void ssc_schedule_transfer(IfxSsc *p) {
    if (p->transfer_pending || !ssc_is_running(p))
        return;
    if (ssc_transfer_load(p, ssc_get_now_ps() + ssc_get_half_bit_ps(p)))
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
}

static void ssc_stop_transfer(IfxSsc *p) {
    timer_del(p->transfer_timer);
    p->transfer_pending = false;
    p->transfer_remaining_ps = 0;
    p->status &= ~SSC_CON_BSY;
    fifo32_reset(&p->tx_fifo_single);
}

static uint16_t ssc_read_fifo(IfxSsc *p) {
    bool is_fifo_enabled = (p->rxfcon & SSC_RXFCON_RXFEN) != 0;

    if (fifo32_is_empty(p->rx_fifo)) {
        if (is_fifo_enabled && (p->con & SSC_CON_REN)) {
            DEBUG_LOG(&p->dbg, "RX FIFO underflow\n");
            ssc_raise_error(p, SSC_CON_RE);
        }
        return is_fifo_enabled ? 0 : p->rb;
    }

    p->rb = fifo32_pop(p->rx_fifo);
    if (is_fifo_enabled && (p->rxfcon & SSC_RXFCON_RXTMEN) && !fifo32_is_empty(p->rx_fifo))
        ifx_srb_set_isr(&p->srb, SSC_ISR_RX);
    ssc_update_dma(p);
    return p->rb;
}

static void ssc_write_error_flags(IfxSsc *p, uint32_t value) {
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

static void ssc_write_fifo(IfxSsc *p) {
    bool is_fifo_enabled = (p->txfcon & SSC_TXFCON_TXFEN) != 0;
    bool is_first_word = fifo32_is_empty(p->tx_fifo);

    if (!is_fifo_enabled && !ssc_is_running(p))
        return;

    if (fifo32_is_full(p->tx_fifo)) {
        fifo32_replace_last(p->tx_fifo, p->tb);
        if (is_fifo_enabled && (p->con & SSC_CON_TEN)) {
            DEBUG_LOG(&p->dbg, "TX FIFO overflow\n");
            ssc_raise_error(p, SSC_CON_TE);
        }
        return;
    }

    fifo32_push(p->tx_fifo, p->tb);
    if (ssc_is_tx_transparent(p))
        ifx_srb_set_isr(&p->srb, SSC_ISR_TX);
    ssc_update_dma(p);
    if (is_first_word)
        ssc_schedule_transfer(p);
}

static void ssc_update_state(IfxSsc *p) {
    uint32_t bits = ((p->con & SSC_CON_BM) >> SSC_CON_BM_SHIFT) + 1;
    p->bits = bits;
    p->mask = (1 << bits) - 1;

    if (!ssc_is_running(p))
        ssc_stop_transfer(p);
}

static bool ssc_read_register(IfxSsc *p, hwaddr haddr, uint32_t *result) {
    uint32_t value = 0;

    switch (haddr) {
        case SSC_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case SSC_PISEL:
            value = p->pisel;
            break;

        case SSC_ID:
            value = p->module_id;
            break;

        case SSC_CON:
            value = (p->con & SSC_CON_EN) ? p->status | (p->con & SSC_CON_STATUS) : p->con;
            break;

        case SSC_BR:
            value = p->br;
            break;

        case SSC_TB:
            value = p->tb;
            break;

        case SSC_RB:
            value = ssc_read_fifo(p);
            break;

        case SSC_RXFCON:
            value = p->rxfcon;
            break;

        case SSC_TXFCON:
            value = p->txfcon;
            break;

        case SSC_FSTAT:
            if ((p->txfcon & SSC_TXFCON_TXFEN))
                value |= fifo32_num_used(p->tx_fifo) << SSC_FSTAT_TXFFL_SHIFT;
            if ((p->rxfcon & SSC_RXFCON_RXFEN))
                value |= fifo32_num_used(p->rx_fifo) << SSC_FSTAT_RXFFL_SHIFT;
            break;

        case SSC_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case SSC_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case SSC_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        case SSC_WHBCON:
        case SSC_ICR:
        case SSC_ISR:
            value = 0;
            break;

        case SSC_DMAE:
            value = ifx_srb_get_dmae(&p->srb);
            break;

        default:
            *result = 0;
            return false;
    }

    *result = value;
    return true;
}

static uint64_t ssc_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    IfxSsc *p = opaque;
    uint32_t byte = haddr & 3;
    uint32_t value;

    if (!ssc_read_register(p, haddr - byte, &value))
        DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
    return value >> (byte * 8);
}

static void ssc_write_register(IfxSsc *p, hwaddr haddr, uint32_t value) {
    switch (haddr) {
        case SSC_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case SSC_PISEL:
            p->pisel = value;
            break;

        case SSC_CON:
            p->con = (p->con & SSC_CON_EN) ? ((p->con & ~SSC_CON_STATUS) | (value & SSC_CON_STATUS)) : value;
            ssc_update_state(p);
            break;

        case SSC_BR:
            p->br = value & SSC_BR_BR_VALUE;
            break;

        case SSC_TB:
            p->tb = value & p->mask;
            ssc_write_fifo(p);
            break;

        case SSC_WHBCON:
            ssc_write_error_flags(p, value);
            break;

        case SSC_RXFCON:
            if ((value & SSC_RXFCON_RXFEN) != (p->rxfcon & SSC_RXFCON_RXFEN))
                ssc_set_fifo(p, SSC_FIFO_RX, (value & SSC_RXFCON_RXFEN) != 0);

            if ((value & SSC_RXFCON_RXFLU)) {
                ssc_reset_fifo(p, SSC_FIFO_RX);
                value &= ~SSC_RXFCON_RXFLU;
            }

            p->rxfcon = value;
            ssc_update_dma(p);
            break;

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
                ifx_srb_set_isr(&p->srb, SSC_ISR_TX);
            ssc_update_dma(p);
            break;
        }

        case SSC_IMSC:
            ifx_srb_set_imsc(&p->srb, value);
            break;

        case SSC_ICR:
            ifx_srb_set_icr(&p->srb, value);
            break;

        case SSC_ISR:
            ifx_srb_set_isr(&p->srb, value);
            p->dma_software_requests |= value & ifx_srb_get_dmae(&p->srb);
            ssc_update_dma(p);
            break;

        case SSC_DMAE:
            ifx_srb_set_dmae(&p->srb, value);
            p->dma_software_requests &= value;
            ssc_update_dma(p);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX32"\n", haddr, value);
            break;
    }
}

static void ssc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    uint32_t byte = haddr & 3;
    hwaddr reg = haddr - byte;

    if (size < sizeof(uint32_t) && reg != SSC_RB) {
        uint32_t current;
        ssc_read_register(opaque, reg, &current);
        value = deposit32(current, byte * 8, size * 8, value);
    }
    ssc_write_register(opaque, reg, value);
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

static void ssc_handle_dmac_tx_clr(void *opaque, int id, int level) {
    IfxSsc *p = opaque;
    p->dmac_tx_clr = level;
    if (level)
        p->dma_software_requests &= ~SSC_ISR_TX;
    ssc_update_dma(p);
}

static void ssc_handle_dmac_rx_clr(void *opaque, int id, int level) {
    IfxSsc *p = opaque;
    p->dmac_rx_clr = level;
    if (level)
        p->dma_software_requests &= ~SSC_ISR_RX;
    ssc_update_dma(p);
}

static void ssc_reset(DeviceState *dev);

static void ssc_handle_reset(void *opaque, int _line, int level) {
    if (level)
        ssc_reset(DEVICE(opaque));
}

static void ssc_clock_changed(void *opaque) {
    IfxSsc *p = opaque;

    if (ifx_clc_get_hz(&p->clc) == 0) {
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
    IfxSsc *p = IFX_SSC(obj);
    ifx_clc_init(&p->clc, dev);
    ifx_clc_set_callback(&p->clc, ssc_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_IFX_SSC, SSC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->bus = ssi_create_bus(DEVICE(obj), TYPE_IFX_SSC);
    static const char *const ssi_lines[SSI_SERIAL_PINS] = {
        [SSI_SERIAL_PIN_SCLK] = "SCLK",
        [SSI_SERIAL_PIN_MTSR] = "MTSR",
        [SSI_SERIAL_PIN_MRST] = "MRST",
    };
    pin_group_add_bus(DEVICE(obj), "SSI", &ssi_serial_pin_protocol, ssi_lines, BUS(p->bus));

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    // DMAC
    qdev_init_gpio_in_named(dev, ssc_handle_dmac_tx_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_breq, "DMAC_TX_BREQ", 1);

    qdev_init_gpio_in_named(dev, ssc_handle_dmac_rx_clr, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_breq, "DMAC_RX_BREQ", 1);

    qdev_init_gpio_in_named(dev, ssc_handle_gpio_input, "MRST", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_sclk, "SCLK", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_mtsr, "MTSR", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_rs, "RS", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cs, "CS", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_reset, "RESET", 1);
    qdev_init_gpio_in_named(dev, ssc_handle_reset, "MODULE_RESET", 1);
}

static void ssc_realize(DeviceState *dev, Error **errp) {
    IfxSsc *p = IFX_SSC(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == SSC_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_ssc_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    ifx_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));

    fifo32_create(&p->tx_fifo_buffered, FIFO_SIZE);
    fifo32_create(&p->rx_fifo_buffered, FIFO_SIZE);

    fifo32_create(&p->tx_fifo_single, 1);
    fifo32_create(&p->rx_fifo_single, 1);
    p->transfer_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ssc_transfer_complete, p);

    ssc_set_fifo(p, SSC_FIFO_RX, false);
    ssc_set_fifo(p, SSC_FIFO_TX, false);

    ssc_update_state(p);
}

static void ssc_unrealize(DeviceState *dev) {
    IfxSsc *p = IFX_SSC(dev);

    timer_free(p->transfer_timer);
}

static void ssc_reset(DeviceState *dev) {
    IfxSsc *p = IFX_SSC(dev);

    ssc_stop_transfer(p);
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    ifx_srb_reset(&p->srb);

    p->pisel = 0;
    p->br = 0;
    p->con = 0;
    p->status = 0;
    memset(p->bmreg, 0, sizeof(p->bmreg));
    memset(p->unk, 0, sizeof(p->unk));
    p->tb = 0;
    p->rb = 0;
    p->rxfcon = 1 << SSC_RXFCON_RXFITL_SHIFT;
    p->txfcon = 1 << SSC_TXFCON_TXFITL_SHIFT;
    p->pbccon = 0;
    p->bcreg = 0;
    memset(p->bcsel, 0, sizeof(p->bcsel));
    p->mask = 0;
    p->bits = 0;
    p->tx_data = 0;
    p->transfer_pending = false;
    p->dmac_tx_clr = 0;
    p->dmac_rx_clr = 0;
    p->dma_software_requests = 0;

    qemu_set_irq(p->dmac_tx_breq, 0);
    qemu_set_irq(p->dmac_rx_breq, 0);

    ssc_set_fifo(p, SSC_FIFO_RX, false);
    ssc_set_fifo(p, SSC_FIFO_TX, false);

    ssc_update_state(p);
}

static const Property ssc_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxSsc, module_id, SSC_ID_BASE),
};

static void ssc_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, ssc_properties);
    device_class_set_legacy_reset(dc, ssc_reset);
    dc->realize = ssc_realize;
    dc->unrealize = ssc_unrealize;
}

static const TypeInfo ssc_info = {
    .name           = TYPE_IFX_SSC,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(IfxSsc),
    .instance_init  = ssc_init,
    .class_init     = ssc_class_init,
};

static void ssc_register_types(void) {
    type_register_static(&ssc_info);
}
type_init(ssc_register_types)
