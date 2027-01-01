/* SPDX-License-Identifier: GPL-2.0-or-later */
#define IFX_DIF_DUMP_BIT_MUX    0 // print bit mux config

#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/hw-error.h"
#include "hw/ssi/ssi.h"
#include "hw/ssi/ssi-port.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev-properties.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "qom/object.h"

#include "regs-v1.h"
#include "hw/ifx/mod.h"
#include "qemu/fifo32.h"
#include "hw/dma/dma-sink.h"

#define TYPE_IFX_DIF    "ifx-dif-v1"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDif, IFX_DIF)

#define DIF_ID_BASE 0xF043C000
#define DIF_CON_STATUS      (DIFv1_CON_EN | DIFv1_CON_MS)
#define TX_FIFO_SIZE        32
#define RX_FIFO_SIZE        4
#define DIF_OUTPUT_BITS     16
#define DIF_DMA_REQUESTS    (DIFv1_DMAE_TX | DIFv1_DMAE_RX)
#define PS_PER_S            1000000000000ULL

enum DIFIrqType {
    DIF_IRQ_TX,
    DIF_IRQ_RX,
    DIF_IRQ_ERR,
};

enum DIFFifoType {
    DIF_FIFO_RX,
    DIF_FIFO_TX
};

struct IfxDif {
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
    uint32_t unk[2];
    uint32_t lcd_unk64;
    uint32_t lcd_unk68;
    uint16_t tb;
    uint16_t rb;
    uint32_t rxfcon;
    uint32_t txfcon;
    uint32_t pbccon;
    uint32_t bcreg;
    uint32_t bcsel[2];
    uint32_t sync_config;
    uint32_t lcd_unk9c;
    uint32_t sync_count;

    Fifo32 tx_fifo_buffered;
    Fifo32 rx_fifo_buffered;

    Fifo32 tx_fifo_single;
    Fifo32 rx_fifo_single;

    Fifo32 *rx_fifo;
    Fifo32 *tx_fifo;
    QEMUTimer *transfer_timer;
    uint16_t tx_data;
    bool transfer_pending;
    int64_t transfer_end_ps;
    int64_t transfer_remaining_ps;

    uint32_t mask;
    uint32_t bits;
    uint32_t mux_select_mask;
    uint32_t mux_constant_bits;
    uint16_t mux_byte_bits[4][256];
    bool is_mux_identity;
    uint16_t pbc_word;
    bool is_pbc_word_valid;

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

    qemu_irq dmac_tx_breq;
    qemu_irq dmac_rx_breq;
    uint32_t dma_requests;
    uint32_t dma_software_requests;
    bool are_dma_requests_driven;
};

static void dif_reset_fifo(IfxDif *p, enum DIFFifoType fifo) {
    if (fifo == DIF_FIFO_RX) {
        fifo32_reset(p->rx_fifo);
    } else {
        fifo32_reset(p->tx_fifo);
    }
}

static void dif_set_fifo(IfxDif *p, enum DIFFifoType fifo, bool buffered) {
    if (fifo == DIF_FIFO_RX) {
        p->rx_fifo = buffered ? &p->rx_fifo_buffered : &p->rx_fifo_single;
    } else {
        p->tx_fifo = buffered ? &p->tx_fifo_buffered : &p->tx_fifo_single;
    }
    dif_reset_fifo(p, fifo);
}

static void dif_reset_bit_mapping(IfxDif *p) {
    memset(p->bmreg, 0, sizeof(p->bmreg));
    for (uint32_t bit = 0; bit < 32; bit++) {
        uint32_t reg_index = bit / 6;
        uint32_t shift = (bit % 6) * 5;

        if (shift >= 15)
            shift++;
        p->bmreg[reg_index] |= bit << shift;
    }
}

static bool dif_is_running(IfxDif *p) {
    return ifx_clc_get_hz(&p->clc) != 0 &&
        (p->con & DIFv1_CON_EN) != 0 &&
        (p->con & DIFv1_CON_MS) == DIFv1_CON_MS_MASTER;
}

static bool dif_is_tx_level_reached(IfxDif *p) {
    uint32_t tx_level = (p->txfcon & DIFv1_TXFCON_TXFITL) >> DIFv1_TXFCON_TXFITL_SHIFT;
    return fifo32_num_used(p->tx_fifo) <= tx_level;
}

static bool dif_is_rx_level_reached(IfxDif *p) {
    uint32_t rx_level = (p->rxfcon & DIFv1_RXFCON_RXFITL) >> DIFv1_RXFCON_RXFITL_SHIFT;
    return fifo32_num_used(p->rx_fifo) >= rx_level;
}

static bool dif_is_tx_transparent(IfxDif *p) {
    return (p->txfcon & DIFv1_TXFCON_TXFEN) != 0 && (p->txfcon & DIFv1_TXFCON_TXTMEN) != 0;
}

static bool dif_is_tx_request_active(IfxDif *p) {
    bool is_fifo_enabled = (p->txfcon & DIFv1_TXFCON_TXFEN) != 0;
    return !is_fifo_enabled || dif_is_tx_transparent(p) || dif_is_tx_level_reached(p);
}

static bool dif_is_rx_request_active(IfxDif *p) {
    bool is_fifo_enabled = (p->rxfcon & DIFv1_RXFCON_RXFEN) != 0;
    bool is_transparent = (p->rxfcon & DIFv1_RXFCON_RXTMEN) != 0;
    return !is_fifo_enabled || is_transparent || dif_is_rx_level_reached(p);
}

static void dif_update_dma(IfxDif *p) {
    uint32_t enabled = ifx_srb_get_dmae(&p->srb);
    if ((p->sync_config & DIFv1_SYNC_CONFIG_SYNCEN) != 0)
        enabled = 0;

    bool tx_request = (p->dma_software_requests & DIFv1_ISR_TX) != 0 || dif_is_tx_request_active(p);
    bool rx_request = (p->dma_software_requests & DIFv1_ISR_RX) != 0 || dif_is_rx_request_active(p);
    uint32_t requests = 0;
    if ((enabled & DIFv1_DMAE_TX) != 0 && !p->dmac_tx_clr && tx_request)
        requests |= DIFv1_DMAE_TX;
    if ((enabled & DIFv1_DMAE_RX) != 0 && !p->dmac_rx_clr && rx_request)
        requests |= DIFv1_DMAE_RX;

    uint32_t changed_requests = p->are_dma_requests_driven ? requests ^ p->dma_requests : DIF_DMA_REQUESTS;
    if (changed_requests == 0)
        return;

    p->dma_requests = requests;
    p->are_dma_requests_driven = true;
    if ((changed_requests & DIFv1_DMAE_TX) != 0)
        qemu_set_irq(p->dmac_tx_breq, (requests & DIFv1_DMAE_TX) != 0);
    if ((changed_requests & DIFv1_DMAE_RX) != 0)
        qemu_set_irq(p->dmac_rx_breq, (requests & DIFv1_DMAE_RX) != 0);
}

static void dif_raise_error(IfxDif *p, uint32_t flag) {
    p->status |= flag;
    ifx_srb_set_isr(&p->srb, DIFv1_ISR_ERR);
}

static void dif_receive_word(IfxDif *p, uint16_t value) {
    bool is_fifo_enabled = (p->rxfcon & DIFv1_RXFCON_RXFEN) != 0;
    bool is_transparent = is_fifo_enabled && (p->rxfcon & DIFv1_RXFCON_RXTMEN) != 0;
    bool is_first_word = fifo32_is_empty(p->rx_fifo);

    if (fifo32_is_full(p->rx_fifo)) {
        fifo32_replace_last(p->rx_fifo, value);
        if ((p->con & DIFv1_CON_REN)) {
            DEBUG_LOG(&p->dbg, "RX FIFO overflow\n");
            dif_raise_error(p, DIFv1_CON_RE);
        }
    } else {
        fifo32_push(p->rx_fifo, value);
    }

    bool is_requested = is_transparent ? is_first_word : !is_fifo_enabled || dif_is_rx_level_reached(p);
    if (is_requested)
        ifx_srb_set_isr(&p->srb, DIFv1_ISR_RX);
    dif_update_dma(p);
}

static uint16_t dif_mux(IfxDif *p, uint32_t value) {
    uint32_t selected = value;
    if (!p->is_mux_identity) {
        selected = (
            p->mux_byte_bits[0][value & 0xFF] |
            p->mux_byte_bits[1][(value >> 8) & 0xFF] |
            p->mux_byte_bits[2][(value >> 16) & 0xFF] |
            p->mux_byte_bits[3][value >> 24]
        );
    }
    return (selected & p->mux_select_mask) | p->mux_constant_bits;
}

static bool dif_convert_word(IfxDif *p, uint16_t value, uint16_t *output) {
    if ((p->pbccon & DIFv1_PBCCON_PBBCONV_MODE) == 0) {
        *output = (dif_mux(p, value) & p->mask);
        return true;
    }

    if (!p->is_pbc_word_valid) {
        p->pbc_word = value;
        p->is_pbc_word_valid = true;
        return false;
    }

    uint32_t input = (p->pbc_word | ((uint32_t) value << 16));
    *output = (dif_mux(p, input) & p->mask);
    p->is_pbc_word_valid = false;
    return true;
}

static void dif_transfer_word(IfxDif *p) {
    uint16_t transmitted;
    if (dif_convert_word(p, p->tx_data, &transmitted)) {
        uint16_t received = 0;
        if ((p->con & DIFv1_CON_LB)) {
            received = transmitted;
        } else {
            uint32_t shifts[2];
            uint32_t bytes[2];
            uint32_t replies[2];
            size_t count = 0;

            if ((p->con & DIFv1_CON_HB_MSB) != 0) {
                for (int shift = p->bits - 8; shift >= 0; shift -= 8)
                    shifts[count++] = shift;
            } else {
                for (int shift = 0; shift < p->bits; shift += 8)
                    shifts[count++] = shift;
            }
            for (size_t i = 0; i < count; i++)
                bytes[i] = (transmitted >> shifts[i]) & 0xFF;
            ssi_transfer_block(p->bus, bytes, replies, count);
            for (size_t i = 0; i < count; i++)
                received |= (replies[i] & 0xFF) << shifts[i];
        }

        dif_receive_word(p, received & p->mask);
    }
}

static int64_t dif_get_now_ps(void) {
    return qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) * 1000;
}

static uint64_t dif_get_word_ps(IfxDif *p) {
    uint64_t cycles = (uint64_t) p->bits * 2 * ((p->br & DIFv1_BR_BR_VALUE) + 1);
    return cycles * PS_PER_S / ifx_clc_get_hz(&p->clc);
}

static bool dif_transfer_load(IfxDif *p, int64_t start_ps) {
    if (p->transfer_pending || !dif_is_running(p) || fifo32_is_empty(p->tx_fifo))
        return false;

    p->tx_data = fifo32_pop(p->tx_fifo);
    p->transfer_pending = true;
    p->transfer_end_ps = start_ps + dif_get_word_ps(p);
    p->status |= DIFv1_CON_BSY;

    if (dif_is_tx_request_active(p))
        ifx_srb_set_isr(&p->srb, DIFv1_ISR_TX);
    dif_update_dma(p);
    return true;
}

static void dif_transfer_complete(void *opaque) {
    IfxDif *p = opaque;
    int64_t now_ps = dif_get_now_ps();

    while (p->transfer_pending && p->transfer_end_ps <= now_ps) {
        p->transfer_pending = false;
        dif_transfer_word(p);
        dif_transfer_load(p, p->transfer_end_ps);
    }

    if (p->transfer_pending) {
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
    } else {
        p->status &= ~DIFv1_CON_BSY;
    }
}

static void dif_schedule_transfer(IfxDif *p) {
    if (dif_transfer_load(p, dif_get_now_ps()))
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
}

static void dif_stop_transfer(IfxDif *p) {
    /*
     * The hardware keeps the queued words and sends nothing until a flush. Firmware that disables DIF right
     * after a DMA block gets here before the FIFO drains, so keeping the words would block its display.
     */
    if (p->transfer_pending)
        fifo32_reset(p->tx_fifo);

    timer_del(p->transfer_timer);
    p->transfer_pending = false;
    p->transfer_remaining_ps = 0;
    p->status &= ~DIFv1_CON_BSY;
}

static uint16_t dif_read_fifo(IfxDif *p) {
    bool is_fifo_enabled = (p->rxfcon & DIFv1_RXFCON_RXFEN) != 0;

    if (fifo32_is_empty(p->rx_fifo)) {
        if (is_fifo_enabled && (p->con & DIFv1_CON_REN)) {
            DEBUG_LOG(&p->dbg, "RX FIFO underflow\n");
            dif_raise_error(p, DIFv1_CON_RE);
        }
        return is_fifo_enabled ? 0 : p->rb;
    }

    p->rb = fifo32_pop(p->rx_fifo);
    if (is_fifo_enabled && (p->rxfcon & DIFv1_RXFCON_RXTMEN) && !fifo32_is_empty(p->rx_fifo))
        ifx_srb_set_isr(&p->srb, DIFv1_ISR_RX);
    dif_update_dma(p);
    return p->rb;
}

static void dif_write_error_flags(IfxDif *p, uint32_t value) {
    static const struct DifFlagCommand {
        uint32_t clear;
        uint32_t set;
        uint32_t flag;
    } commands[] = {
        { DIFv1_WHBCON_CLRTE, DIFv1_WHBCON_SETTE, DIFv1_CON_TE },
        { DIFv1_WHBCON_CLRRE, DIFv1_WHBCON_SETRE, DIFv1_CON_RE },
        { DIFv1_WHBCON_CLRPE, DIFv1_WHBCON_SETPE, DIFv1_CON_PE },
        { DIFv1_WHBCON_CLRBE, DIFv1_WHBCON_SETBE, DIFv1_CON_BE },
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

static void dif_write_tb(IfxDif *p, uint16_t value) {
    bool is_fifo_enabled = (p->txfcon & DIFv1_TXFCON_TXFEN) != 0;
    bool is_first_word = fifo32_is_empty(p->tx_fifo);

    p->tb = value & p->mask;
    if ((p->sync_config & DIFv1_SYNC_CONFIG_SYNCEN) != 0)
        return;
    if (!is_fifo_enabled && !dif_is_running(p))
        return;

    if (fifo32_is_full(p->tx_fifo)) {
        fifo32_replace_last(p->tx_fifo, p->tb);
        if (is_fifo_enabled && (p->con & DIFv1_CON_TEN)) {
            DEBUG_LOG(&p->dbg, "TX FIFO overflow\n");
            dif_raise_error(p, DIFv1_CON_TE);
        }
        return;
    }

    fifo32_push(p->tx_fifo, p->tb);
    if (dif_is_tx_transparent(p))
        ifx_srb_set_isr(&p->srb, DIFv1_ISR_TX);
    dif_update_dma(p);
    if (is_first_word)
        dif_schedule_transfer(p);
}

static bool dif_dma_write_block(
    DMASink *sink,
    MemoryRegion *mr,
    hwaddr addr,
    const uint8_t *data,
    uint32_t width,
    uint32_t count,
    bool is_increment,
    DMAStream *_stream
) {
    IfxDif *p = IFX_DIF(sink);
    if (mr != &p->mmio)
        return false;
    if (addr != DIFv1_TB)
        return false;
    if (is_increment && count > 1)
        return false;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t value = ldn_le_p(data + i * width, width);
        DEBUG_IO_ACCESS(&p->dbg, memory_region_to_absolute_addr(mr, addr), addr, width, value, true, false, 0, 0);
        dif_write_tb(p, value);
    }
    return true;
}

static void dif_update_state(IfxDif *p) {
    uint32_t bits = ((p->con & DIFv1_CON_BM) >> DIFv1_CON_BM_SHIFT) + 1;
    p->bits = bits;
    p->mask = (1 << bits) - 1;

    if (!dif_is_running(p)) {
        dif_stop_transfer(p);
        dif_update_dma(p);
    }
}

static int dif_get_unk_index_from_reg(uint32_t reg) {
    switch (reg) {
        case DIFv1_UNK1:        return 0;
        case DIFv1_UNK2:        return 1;
        default:                abort();
    };
}

static void dif_dump_bit_mux(IfxDif *p) {
    #if IFX_DIF_DUMP_BIT_MUX
    g_autoptr(GString) mux_str = g_string_new("");
    g_autoptr(GString) bcsel_str = g_string_new("");
    g_autoptr(GString) bc_str = g_string_new("");

    for (uint32_t i = 0; i < 32; i++) {
        // DIF_BMREGx
        uint32_t bm_reg_index = i / 6;
        uint32_t bm_shift = i * 5 - (bm_reg_index * (5 * 6));
        if (bm_shift >= 15)
            bm_shift++;
        uint32_t mux = (p->bmreg[bm_reg_index] >> bm_shift) & 0x1F;
        g_string_append_printf(mux_str, " %3d", mux);

        // DIF_BCSELx
        uint32_t bcsel_reg_index = i / 16;
        uint32_t bcsel_shift = i * 2 - (bcsel_reg_index * 32);
        uint32_t bcsel = (p->bcsel[bcsel_reg_index] >> bcsel_shift) & 3;
        g_string_append_printf(bcsel_str, " %3d", bcsel);

        // DIF_BCREG
        g_string_append_printf(bc_str, " %3d", p->bcreg & (1 << i) ? 1 : 0);
    }

    DEBUG_LOG(&p->dbg,
        "BMREGx = { %08X, %08X, %08X, %08X, %08X, %08X }\n",
        p->bmreg[0], p->bmreg[1], p->bmreg[2],
        p->bmreg[3], p->bmreg[4], p->bmreg[5]
    );
    DEBUG_LOG(&p->dbg,
        "BCSELx = { %08X, %08X }, BCREG = %08X\n",
        p->bcsel[0], p->bcsel[1], p->bcreg
    );
    DEBUG_LOG(&p->dbg, "   MUX: %s\n", mux_str->str);
    DEBUG_LOG(&p->dbg, " BCSEL: %s\n", bcsel_str->str);
    DEBUG_LOG(&p->dbg, "    BC: %s\n", bc_str->str);
    #endif
}

static void dif_update_mux(IfxDif *p) {
    uint16_t input_bit_outputs[32] = { 0 };

    p->mux_select_mask = 0;
    p->mux_constant_bits = 0;
    p->is_mux_identity = true;
    for (uint32_t output_bit = 0; output_bit < DIF_OUTPUT_BITS; output_bit++) {
        uint32_t bmreg_shift = (output_bit % 6) * 5;
        if (bmreg_shift >= 15)
            bmreg_shift++;
        uint32_t mux = (p->bmreg[output_bit / 6] >> bmreg_shift) & 0x1F;
        uint32_t bcsel = (p->bcsel[output_bit / 16] >> ((output_bit % 16) * 2)) & 3;

        input_bit_outputs[mux] |= 1U << output_bit;
        if (bcsel == 0) {
            p->mux_select_mask |= 1U << output_bit;
            if (mux != output_bit)
                p->is_mux_identity = false;
        } else if (bcsel == 1) {
            p->mux_constant_bits |= p->bcreg & (1U << output_bit);
        }
    }

    for (uint32_t lane = 0; lane < 4; lane++) {
        uint16_t *outputs = p->mux_byte_bits[lane];
        outputs[0] = 0;
        for (uint32_t byte = 1; byte < 256; byte++) {
            uint32_t lowest_bit = ctz32(byte);
            outputs[byte] = outputs[byte & (byte - 1)] | input_bit_outputs[lane * 8 + lowest_bit];
        }
    }

    dif_dump_bit_mux(p);
}

static bool dif_read_register(IfxDif *p, hwaddr haddr, uint32_t *result) {
    uint32_t value = 0;

    switch (haddr) {
        case DIFv1_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case DIFv1_PISEL:
            value = p->pisel;
            break;

        case DIFv1_ID:
            value = p->module_id;
            break;

        case DIFv1_CON:
            value = (p->con & DIFv1_CON_EN) ? p->status | (p->con & DIF_CON_STATUS) : p->con;
            break;

        case DIFv1_BR:
            value = p->br;
            break;

        case DIFv1_TB:
            value = p->tb;
            break;

        case DIFv1_RB:
            value = dif_read_fifo(p);
            break;

        case DIFv1_RXFCON:
            value = p->rxfcon;
            break;

        case DIFv1_TXFCON:
            value = p->txfcon;
            break;

        case DIFv1_FSTAT:
            if ((p->txfcon & DIFv1_TXFCON_TXFEN))
                value |= fifo32_num_used(p->tx_fifo) << DIFv1_FSTAT_TXFFL_SHIFT;
            if ((p->rxfcon & DIFv1_RXFCON_RXFEN))
                value |= fifo32_num_used(p->rx_fifo) << DIFv1_FSTAT_RXFFL_SHIFT;
            break;

        case DIFv1_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case DIFv1_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case DIFv1_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        case DIFv1_WHBCON:
        case DIFv1_ICR:
        case DIFv1_ISR:
            value = 0;
            break;

        case DIFv1_DMAE:
            value = ifx_srb_get_dmae(&p->srb);
            break;

        case DIFv1_UNK1:
        case DIFv1_UNK2:
            value = p->unk[dif_get_unk_index_from_reg(haddr)];
            break;

        case DIFv1_LCD_UNK64:
            value = p->lcd_unk64;
            break;

        case DIFv1_LCD_UNK68:
            value = p->lcd_unk68;
            break;

        case DIFv1_PBCCON:
            value = p->pbccon;
            break;

        case DIFv1_BCSEL0:
        case DIFv1_BCSEL1:
            value = p->bcsel[(haddr - DIFv1_BCSEL0) / 4];
            break;

        case DIFv1_BMREG0:
        case DIFv1_BMREG1:
        case DIFv1_BMREG2:
        case DIFv1_BMREG3:
        case DIFv1_BMREG4:
        case DIFv1_BMREG5:
            value = p->bmreg[(haddr - DIFv1_BMREG0) / 4];
            break;

        case DIFv1_BCREG:
            value = p->bcreg;
            break;

        case DIFv1_SYNC_CONFIG:
            value = p->sync_config;
            break;

        case DIFv1_LCD_UNK9C:
            value = p->lcd_unk9c;
            break;

        case DIFv1_SYNC_COUNT:
            value = p->sync_count;
            break;

        default:
            *result = 0;
            return false;
    }

    *result = value;
    return true;
}

static uint64_t dif_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    IfxDif *p = opaque;
    uint32_t byte = haddr & 3;
    uint32_t value;

    if (!dif_read_register(p, haddr - byte, &value))
        DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
    return value >> (byte * 8);
}

static void dif_write_register(IfxDif *p, hwaddr haddr, uint32_t value) {
    switch (haddr) {
        case DIFv1_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case DIFv1_PISEL:
            p->pisel = value;
            break;

        case DIFv1_CON:
            p->con = (p->con & DIFv1_CON_EN) ? ((p->con & ~DIF_CON_STATUS) | (value & DIF_CON_STATUS)) : value;
            dif_update_state(p);
            break;

        case DIFv1_BR:
            p->br = value & DIFv1_BR_BR_VALUE;
            break;

        case DIFv1_TB:
            dif_write_tb(p, value);
            break;

        case DIFv1_WHBCON:
            dif_write_error_flags(p, value);
            break;

        case DIFv1_RXFCON:
            if ((value & DIFv1_RXFCON_RXFEN) != (p->rxfcon & DIFv1_RXFCON_RXFEN))
                dif_set_fifo(p, DIF_FIFO_RX, (value & DIFv1_RXFCON_RXFEN) != 0);

            if ((value & DIFv1_RXFCON_RXFLU)) {
                dif_reset_fifo(p, DIF_FIFO_RX);
                value &= ~DIFv1_RXFCON_RXFLU;
            }

            p->rxfcon = value;
            dif_update_dma(p);
            break;

        case DIFv1_TXFCON: {
            bool was_enabled = (p->txfcon & DIFv1_TXFCON_TXFEN) != 0;
            bool was_transparent = dif_is_tx_transparent(p);
            bool is_flushed = (value & DIFv1_TXFCON_TXFLU) != 0;

            if ((value & DIFv1_TXFCON_TXFEN) != (p->txfcon & DIFv1_TXFCON_TXFEN))
                dif_set_fifo(p, DIF_FIFO_TX, (value & DIFv1_TXFCON_TXFEN) != 0);

            if (is_flushed) {
                dif_reset_fifo(p, DIF_FIFO_TX);
                value &= ~DIFv1_TXFCON_TXFLU;
            }

            p->txfcon = value;
            if ((was_transparent && is_flushed) || (!was_enabled && dif_is_tx_transparent(p)))
                ifx_srb_set_isr(&p->srb, DIFv1_ISR_TX);
            dif_update_dma(p);
            break;
        }

        case DIFv1_IMSC:
            ifx_srb_set_imsc(&p->srb, value);
            break;

        case DIFv1_ICR:
            ifx_srb_set_icr(&p->srb, value);
            break;

        case DIFv1_ISR:
            ifx_srb_set_isr(&p->srb, value);
            p->dma_software_requests |= value & ifx_srb_get_dmae(&p->srb);
            dif_update_dma(p);
            break;

        case DIFv1_DMAE:
            ifx_srb_set_dmae(&p->srb, value);
            p->dma_software_requests &= value;
            dif_update_dma(p);
            break;

        case DIFv1_UNK1:
        case DIFv1_UNK2:
            p->unk[dif_get_unk_index_from_reg(haddr)] = value;
            break;

        case DIFv1_LCD_UNK64:
            p->lcd_unk64 = value;
            break;

        case DIFv1_LCD_UNK68:
            p->lcd_unk68 = value;
            break;

        case DIFv1_PBCCON:
            p->pbccon = value;
            p->pbc_word = 0;
            p->is_pbc_word_valid = false;
            break;

        case DIFv1_BCSEL0:
        case DIFv1_BCSEL1:
            p->bcsel[(haddr - DIFv1_BCSEL0) / 4] = value;
            dif_update_mux(p);
            break;

        case DIFv1_BMREG0:
        case DIFv1_BMREG1:
        case DIFv1_BMREG2:
        case DIFv1_BMREG3:
        case DIFv1_BMREG4:
        case DIFv1_BMREG5:
            p->bmreg[(haddr - DIFv1_BMREG0) / 4] = value;
            dif_update_mux(p);
            break;

        case DIFv1_BCREG:
            p->bcreg = value;
            dif_update_mux(p);
            break;

        case DIFv1_SYNC_CONFIG:
            p->sync_config = value;
            if ((p->sync_config & DIFv1_SYNC_CONFIG_SYNCEN) != 0)
                ifx_srb_set_icr(&p->srb, (DIFv1_ICR_TX | DIFv1_ICR_RX));
            dif_update_dma(p);
            break;

        case DIFv1_LCD_UNK9C:
            p->lcd_unk9c = value;
            break;

        case DIFv1_SYNC_COUNT:
            p->sync_count = value;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX32"\n", haddr, value);
            break;
    }
}

static void dif_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    uint32_t byte = haddr & 3;
    hwaddr reg = haddr - byte;

    if (size < sizeof(uint32_t) && reg != DIFv1_RB) {
        uint32_t current;
        dif_read_register(opaque, reg, &current);
        value = deposit32(current, byte * 8, size * 8, value);
    }
    dif_write_register(opaque, reg, value);
}

static const MemoryRegionOps io_ops = {
    .read           = dif_io_read,
    .write          = dif_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void dif_handle_gpio_input(void *opaque, int id, int level) {
    // nothing
}

static void dif_handle_dmac_tx_clr(void *opaque, int id, int level) {
    IfxDif *p = opaque;
    p->dmac_tx_clr = level;
    if (level)
        p->dma_software_requests &= ~DIFv1_ISR_TX;
    dif_update_dma(p);
}

static void dif_handle_dmac_rx_clr(void *opaque, int id, int level) {
    IfxDif *p = opaque;
    p->dmac_rx_clr = level;
    if (level)
        p->dma_software_requests &= ~DIFv1_ISR_RX;
    dif_update_dma(p);
}

static void dif_reset(DeviceState *dev);

static void dif_handle_reset(void *opaque, int _line, int level) {
    if (level)
        dif_reset(DEVICE(opaque));
}

static void dif_clock_changed(void *opaque) {
    IfxDif *p = opaque;

    if (ifx_clc_get_hz(&p->clc) == 0) {
        if (timer_pending(p->transfer_timer)) {
            p->transfer_remaining_ps = MAX(1, p->transfer_end_ps - dif_get_now_ps());
            timer_del(p->transfer_timer);
        }
    } else if (p->transfer_remaining_ps != 0) {
        p->transfer_end_ps = dif_get_now_ps() + p->transfer_remaining_ps;
        p->transfer_remaining_ps = 0;
        timer_mod(p->transfer_timer, DIV_ROUND_UP(p->transfer_end_ps, 1000));
    }
}

static void dif_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxDif *p = IFX_DIF(obj);
    ifx_clc_init(&p->clc, dev);
    ifx_clc_set_callback(&p->clc, dif_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_IFX_DIF, DIFv1_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->bus = ssi_create_bus(DEVICE(obj), TYPE_IFX_DIF);
    static const char *const ssi_lines[SSI_SERIAL_PINS] = {
        [SSI_SERIAL_PIN_SCLK] = "SCLK",
        [SSI_SERIAL_PIN_MTSR] = "MTSR",
        [SSI_SERIAL_PIN_MRST] = "MRST",
    };
    pin_group_add_bus(DEVICE(obj), "SSI", &ssi_serial_pin_protocol, ssi_lines, BUS(p->bus));

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    // DMAC
    qdev_init_gpio_in_named(dev, dif_handle_dmac_tx_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_breq, "DMAC_TX_BREQ", 1);

    qdev_init_gpio_in_named(dev, dif_handle_dmac_rx_clr, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_breq, "DMAC_RX_BREQ", 1);

    qdev_init_gpio_in_named(dev, dif_handle_gpio_input, "MRST", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_sclk, "SCLK", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_mtsr, "MTSR", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_rs, "RS", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cs, "CS", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_reset, "RESET", 1);
    qdev_init_gpio_in_named(dev, dif_handle_reset, "MODULE_RESET", 1);
}

static void dif_realize(DeviceState *dev, Error **errp) {
    IfxDif *p = IFX_DIF(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == DIF_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_difv1_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    ifx_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));

    fifo32_create(&p->tx_fifo_buffered, TX_FIFO_SIZE);
    fifo32_create(&p->rx_fifo_buffered, RX_FIFO_SIZE);

    fifo32_create(&p->tx_fifo_single, 1);
    fifo32_create(&p->rx_fifo_single, 1);
    p->transfer_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, dif_transfer_complete, p);

    dif_set_fifo(p, DIF_FIFO_RX, false);
    dif_set_fifo(p, DIF_FIFO_TX, false);

    dif_update_state(p);
}

static void dif_unrealize(DeviceState *dev) {
    IfxDif *p = IFX_DIF(dev);

    timer_free(p->transfer_timer);
}

static void dif_reset(DeviceState *dev) {
    IfxDif *p = IFX_DIF(dev);

    dif_stop_transfer(p);
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    ifx_srb_reset(&p->srb);

    p->pisel = 0;
    p->br = 0;
    p->con = 0;
    p->status = 0;
    dif_reset_bit_mapping(p);
    memset(p->unk, 0, sizeof(p->unk));
    p->lcd_unk64 = 0;
    p->lcd_unk68 = 0;
    p->tb = 0;
    p->rb = 0;
    p->rxfcon = 1 << DIFv1_RXFCON_RXFITL_SHIFT;
    p->txfcon = 1 << DIFv1_TXFCON_TXFITL_SHIFT;
    p->pbccon = 0;
    p->bcreg = 0;
    memset(p->bcsel, 0, sizeof(p->bcsel));
    p->sync_config = 0;
    p->lcd_unk9c = 0;
    p->sync_count = 0;
    p->mask = 0;
    p->bits = 0;
    p->tx_data = 0;
    p->transfer_pending = false;
    p->pbc_word = 0;
    p->is_pbc_word_valid = false;
    p->dmac_tx_clr = 0;
    p->dmac_rx_clr = 0;
    p->dma_software_requests = 0;
    dif_update_mux(p);

    p->are_dma_requests_driven = false;
    dif_update_dma(p);

    dif_set_fifo(p, DIF_FIFO_RX, false);
    dif_set_fifo(p, DIF_FIFO_TX, false);

    dif_update_state(p);
}

static const Property dif_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxDif, module_id, DIF_ID_BASE),
};

static void dif_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, dif_properties);
    device_class_set_legacy_reset(dc, dif_reset);
    dc->realize = dif_realize;
    dc->unrealize = dif_unrealize;

    DMASinkClass *dma_sink = DMA_SINK_CLASS(klass);
    dma_sink->write_block = dif_dma_write_block;
}

static const TypeInfo dif_info = {
    .name           = TYPE_IFX_DIF,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(IfxDif),
    .instance_init  = dif_init,
    .class_init     = dif_class_init,
    .interfaces     = (const InterfaceInfo[]) {
        { TYPE_DMA_SINK },
        { }
    },
};

static void dif_register_types(void) {
    type_register_static(&dif_info);
}
type_init(dif_register_types)
