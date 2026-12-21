/*
 * SSC (SPI)
 * */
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

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"
#include "qemu/fifo32.h"

#define TYPE_PMB887X_SSC    "pmb887x-ssc"
OBJECT_DECLARE_SIMPLE_TYPE(pmb887x_ssc_t, PMB887X_SSC);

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

struct pmb887x_ssc_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    qemu_irq irq[4];

    uint32_t pisel;
    uint32_t br;
    uint32_t con;
    uint32_t status;
    uint32_t bmreg[6];
    uint32_t unk[5];
    uint16_t tb;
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

    pmb887x_clc_reg_t clc;
    pmb887x_srb_reg_t srb;
    SSIBus *bus;

    qemu_irq gpio_sclk;
    qemu_irq gpio_mtsr;
    qemu_irq gpio_rs;
    qemu_irq gpio_cs;
    qemu_irq gpio_reset;

    int dmac_tx_clr;
    int dmac_rx_clr;

    qemu_irq dmac_tx_breq;
    qemu_irq dmac_rx_breq;
};

static void ssc_reset_fifo(pmb887x_ssc_t *p, enum SSCFifoType fifo) {
    if (fifo == SSC_FIFO_RX) {
        fifo32_reset(p->rx_fifo);
    } else {
        fifo32_reset(p->tx_fifo);
    }
}

static void ssc_set_fifo(pmb887x_ssc_t *p, enum SSCFifoType fifo, bool buffered) {
    if (fifo == SSC_FIFO_RX) {
        p->rx_fifo = buffered ? &p->rx_fifo_buffered : &p->rx_fifo_single;
    } else {
        p->tx_fifo = buffered ? &p->tx_fifo_buffered : &p->tx_fifo_single;
    }
    ssc_reset_fifo(p, fifo);
}

static void ssc_trigger_dma(pmb887x_ssc_t *p) {
    uint32_t ris = pmb887x_srb_get_ris_dma(&p->srb);
    if (p->dmac_tx_clr) {
        qemu_set_irq(p->dmac_tx_breq, 0);
    } else {
        qemu_set_irq(p->dmac_tx_breq, (ris & SSC_RIS_TX) != 0);
    }

    if (p->dmac_rx_clr) {
        qemu_set_irq(p->dmac_rx_breq, 0);
    } else {
        qemu_set_irq(p->dmac_rx_breq, (ris & SSC_RIS_RX) != 0);
    }
}

static bool ssc_is_running(pmb887x_ssc_t *p) {
    return pmb887x_clc_get_hz(&p->clc) != 0 &&
        (p->con & SSC_CON_EN) != 0 &&
        (p->con & SSC_CON_MS) == SSC_CON_MS_MASTER;
}

static void ssc_update_tx_request(pmb887x_ssc_t *p) {
    if ((p->txfcon & SSC_TXFCON_TXTMEN)) {
        pmb887x_srb_set_isr(&p->srb, SSC_ISR_TX);
        return;
    }

    uint32_t tx_level = (p->txfcon & SSC_TXFCON_TXFEN) ?
        (p->txfcon & SSC_TXFCON_TXFITL) >> SSC_TXFCON_TXFITL_SHIFT :
        1;
    if (fifo32_num_used(p->tx_fifo) <= tx_level) {
        pmb887x_srb_set_isr(&p->srb, SSC_ISR_TX);
    } else {
        pmb887x_srb_set_icr(&p->srb, SSC_ICR_TX);
    }
}

static void ssc_update_rx_request(pmb887x_ssc_t *p) {
    uint32_t rx_level = (p->rxfcon & SSC_RXFCON_RXFEN) ?
        (p->rxfcon & SSC_RXFCON_RXFITL) >> SSC_RXFCON_RXFITL_SHIFT :
        1;
    bool request = (p->rxfcon & SSC_RXFCON_RXTMEN) ?
        !fifo32_is_empty(p->rx_fifo) :
        fifo32_num_used(p->rx_fifo) >= rx_level;

    if (request) {
        pmb887x_srb_set_isr(&p->srb, SSC_ISR_RX);
    } else {
        pmb887x_srb_set_icr(&p->srb, SSC_ICR_RX);
    }
}

static void ssc_transfer_word(pmb887x_ssc_t *p) {
    p->status &= ~(SSC_CON_TE | SSC_CON_RE);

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

    if (fifo32_is_full(p->rx_fifo)) {
        if ((p->con & SSC_CON_REN)) {
            DEBUG_LOG(&p->dbg, "RX FIFO overflow\n");
            p->status |= SSC_CON_RE;
            pmb887x_srb_set_isr(&p->srb, SSC_ISR_ERR);
        }
        fifo32_pop(p->rx_fifo); // overwrite last fifo stage
    }
    fifo32_push(p->rx_fifo, received & p->mask);
    ssc_update_rx_request(p);
}

static int64_t ssc_get_now_ps(void) {
    return qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) * 1000;
}

static uint64_t ssc_get_half_bit_ps(pmb887x_ssc_t *p) {
    return ((p->br & SSC_BR_BR_VALUE) + 1) * PS_PER_S / pmb887x_clc_get_hz(&p->clc);
}

static bool ssc_transfer_load(pmb887x_ssc_t *p, int64_t start_ps) {
    if (p->transfer_pending || !ssc_is_running(p) || fifo32_is_empty(p->tx_fifo))
        return false;

    p->tx_data = fifo32_pop(p->tx_fifo);
    p->transfer_pending = true;
    p->transfer_end_ps = start_ps + p->bits * 2 * ssc_get_half_bit_ps(p);
    p->status |= SSC_CON_BSY;
    ssc_update_tx_request(p);
    return true;
}

static void ssc_transfer_complete(void *opaque) {
    pmb887x_ssc_t *p = opaque;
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

static void ssc_schedule_transfer(pmb887x_ssc_t *p) {
    if (p->transfer_pending || !ssc_is_running(p))
        return;
    if (ssc_transfer_load(p, ssc_get_now_ps() + ssc_get_half_bit_ps(p)))
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
}

static void ssc_stop_transfer(pmb887x_ssc_t *p) {
    timer_del(p->transfer_timer);
    p->transfer_pending = false;
    p->transfer_remaining_ps = 0;
    p->status &= ~SSC_CON_BSY;
}

static void ssc_update_transfer(pmb887x_ssc_t *p) {
    if (ssc_is_running(p)) {
        ssc_schedule_transfer(p);
    } else {
        ssc_stop_transfer(p);
    }
}

static uint16_t ssc_read_fifo(pmb887x_ssc_t *p) {
    if (fifo32_is_empty(p->rx_fifo)) {
        if ((p->con & SSC_CON_REN)) {
            DEBUG_LOG(&p->dbg, "RX FIFO underflow\n");
            p->status |= SSC_CON_RE;
            pmb887x_srb_set_isr(&p->srb, SSC_ISR_ERR);
        }
        return 0;
    }
    uint16_t value = fifo32_pop(p->rx_fifo);
    ssc_update_rx_request(p);
    return value;
}

static void ssc_write_fifo(pmb887x_ssc_t *p, uint16_t value) {
    if (fifo32_is_full(p->tx_fifo)) {
        if ((p->con & SSC_CON_TEN)) {
            DEBUG_LOG(&p->dbg, "TX FIFO underflow\n");
            p->status |= SSC_CON_TE;
            pmb887x_srb_set_isr(&p->srb, SSC_ISR_ERR);
        }
        fifo32_pop(p->tx_fifo); // overwrite last fifo stage
    }
    fifo32_push(p->tx_fifo, p->tb & p->mask);
    ssc_update_tx_request(p);
    ssc_schedule_transfer(p);
}

static void ssc_update_state(pmb887x_ssc_t *p) {
    uint32_t bits = ((p->con & SSC_CON_BM) >> SSC_CON_BM_SHIFT) + 1;
    p->bits = bits;
    p->mask = (1 << bits) - 1;

    ssc_update_transfer(p);
}

static uint64_t ssc_io_read(void *opaque, hwaddr haddr, unsigned size) {
    pmb887x_ssc_t *p = opaque;

    uint64_t value = 0;

    switch (haddr) {
        case SSC_CLC:
            value = pmb887x_clc_get(&p->clc);
            break;

        case SSC_PISEL:
            value = p->pisel;
            break;

        case SSC_ID:
            value = 0x00004500 | p->revision;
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
            value = pmb887x_srb_get_imsc(&p->srb);
            break;

        case SSC_RIS:
            value = pmb887x_srb_get_ris(&p->srb);
            break;

        case SSC_MIS:
            value = pmb887x_srb_get_mis(&p->srb);
            break;

        case SSC_ICR:
        case SSC_ISR:
            value = 0;
            break;

        case SSC_DMAE:
            value = pmb887x_srb_get_dmae(&p->srb);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void ssc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    pmb887x_ssc_t *p = opaque;

    switch (haddr) {
        case SSC_CLC:
            pmb887x_clc_set(&p->clc, value);
            break;

        case SSC_PISEL:
            p->pisel = value;
            break;

        case SSC_CON:
            p->con = (p->con & SSC_CON_EN) ? ((p->con & ~SSC_CON_STATUS) | (value & SSC_CON_STATUS)) : value;
            ssc_update_state(p);
            break;

        case SSC_BR:
            p->br = value;
            break;

        case SSC_TB:
            p->tb = value & p->mask;
            ssc_write_fifo(p, value);
            break;

        case SSC_RXFCON:
            if ((value & SSC_RXFCON_RXFEN) != (p->rxfcon & SSC_RXFCON_RXFEN))
                ssc_set_fifo(p, SSC_FIFO_RX, (value & SSC_RXFCON_RXFEN) != 0);

            if ((value & SSC_RXFCON_RXFLU)) {
                ssc_reset_fifo(p, SSC_FIFO_RX);
                value &= ~SSC_RXFCON_RXFLU;
            }

            p->rxfcon = value;
            ssc_update_rx_request(p);
            break;

        case SSC_TXFCON: {
            if ((value & SSC_TXFCON_TXFEN) != (p->txfcon & SSC_TXFCON_TXFEN))
                ssc_set_fifo(p, SSC_FIFO_TX, (value & SSC_TXFCON_TXFEN) != 0);

            if ((value & SSC_TXFCON_TXFLU)) {
                ssc_reset_fifo(p, SSC_FIFO_TX);
                value &= ~SSC_TXFCON_TXFLU;
            }

            p->txfcon = value;
            ssc_update_tx_request(p);
            break;
        }

        case SSC_IMSC:
            pmb887x_srb_set_imsc(&p->srb, value);
            break;

        case SSC_ICR:
            pmb887x_srb_set_icr(&p->srb, value);
            if ((value & SSC_ICR_RX) && (p->rxfcon & SSC_RXFCON_RXFEN))
                ssc_update_rx_request(p);
            break;

        case SSC_ISR:
            pmb887x_srb_set_isr(&p->srb, value);
            break;

        case SSC_DMAE:
            pmb887x_srb_set_dmae(&p->srb, value);
            ssc_trigger_dma(p);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static void ssc_event_handler(void *opaque, uint32_t _events, int _level) {
    pmb887x_ssc_t *p = opaque;
    ssc_trigger_dma(p);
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
    pmb887x_ssc_t *p = opaque;
    p->dmac_tx_clr = level;
    ssc_trigger_dma(p);
}

static void ssc_handle_dmac_rx_clr(void *opaque, int id, int level) {
    pmb887x_ssc_t *p = opaque;
    p->dmac_rx_clr = level;
    ssc_trigger_dma(p);
}

static void ssc_reset(DeviceState *dev);

static void ssc_handle_reset(void *opaque, int _line, int level) {
    if (level)
        ssc_reset(DEVICE(opaque));
}

static void ssc_clock_changed(void *opaque) {
    pmb887x_ssc_t *p = opaque;

    if (pmb887x_clc_get_hz(&p->clc) == 0) {
        if (timer_pending(p->transfer_timer)) {
            p->transfer_remaining_ps = MAX(1, p->transfer_end_ps - ssc_get_now_ps());
            timer_del(p->transfer_timer);
        }
    } else if (p->transfer_remaining_ps != 0) {
        p->transfer_end_ps = ssc_get_now_ps() + p->transfer_remaining_ps;
        p->transfer_remaining_ps = 0;
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
    } else {
        ssc_update_transfer(p);
    }
}

static void ssc_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    pmb887x_ssc_t *p = PMB887X_SSC(obj);
    pmb887x_clc_init(&p->clc, dev);
    pmb887x_clc_set_callback(&p->clc, ssc_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_PMB887X_SSC, SSC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->bus = ssi_create_bus(DEVICE(obj), TYPE_PMB887X_SSC);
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
    pmb887x_ssc_t *p = PMB887X_SSC(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_ssc_regs);
    pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    pmb887x_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));
    pmb887x_srb_set_event_handler(&p->srb, dev, ssc_event_handler);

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
    pmb887x_ssc_t *p = PMB887X_SSC(dev);

    timer_free(p->transfer_timer);
}

static void ssc_reset(DeviceState *dev) {
    pmb887x_ssc_t *p = PMB887X_SSC(dev);

    ssc_stop_transfer(p);
    pmb887x_clc_set(&p->clc, MOD_CLC_DISR);
    pmb887x_srb_reset(&p->srb);

    p->pisel = 0;
    p->br = 0;
    p->con = 0;
    p->status = 0;
    memset(p->bmreg, 0, sizeof(p->bmreg));
    memset(p->unk, 0, sizeof(p->unk));
    p->tb = 0;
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

    qemu_set_irq(p->dmac_tx_breq, 0);
    qemu_set_irq(p->dmac_rx_breq, 0);

    ssc_set_fifo(p, SSC_FIFO_RX, false);
    ssc_set_fifo(p, SSC_FIFO_TX, false);

    ssc_update_state(p);
}

static const Property ssc_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_ssc_t, revision, 0),
};

static void ssc_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, ssc_properties);
    device_class_set_legacy_reset(dc, ssc_reset);
    dc->realize = ssc_realize;
    dc->unrealize = ssc_unrealize;
}

static const TypeInfo ssc_info = {
    .name           = TYPE_PMB887X_SSC,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_ssc_t),
    .instance_init  = ssc_init,
    .class_init     = ssc_class_init,
};

static void ssc_register_types(void) {
    type_register_static(&ssc_info);
}
type_init(ssc_register_types)
