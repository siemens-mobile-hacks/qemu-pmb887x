/*
 * Display Interface
 * */
#define PMB887X_DIF_DUMP_BIT_MUX    0 // print bit mux config

#include "qemu/osdep.h"
#include "qemu/fifo32.h"
#include "hw/core/irq.h"
#include "hw/core/hw-error.h"
#include "hw/ssi/ssi.h"
#include "hw/ssi/ssi-port.h"
#include "hw/core/sysbus.h"
#include "qemu/module.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "qom/object.h"
#include "hw/core/qdev-properties.h"

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"
#include "hw/dma/dma-sink.h"
#include "hw/dma/dma-stream-reader.h"

#define TYPE_PMB887X_DIF    "pmb887x-dif-v2"
#define PMB887X_DIF(obj)    OBJECT_CHECK(pmb887x_dif_t, (obj), TYPE_PMB887X_DIF)

#define FIFO_IO_SIZE    0x3FFF
#define FIFO_SIZE       16
#define DIF_TX_ENTRY_MAX_BUS_WORDS  16
#define DIF_TX_PASS_MAX_FIFOS   4
#define DIF_TX_PASS_MAX_BUS_WORDS   (FIFO_SIZE * DIF_TX_ENTRY_MAX_BUS_WORDS * DIF_TX_PASS_MAX_FIFOS)
#define PS_PER_S        1000000000000ULL
#define DIF_PINS_POLARITY_MASK  ( \
    DIFv2_PERREG_CS1POL | DIFv2_PERREG_CS2POL | DIFv2_PERREG_CS3POL | \
    DIFv2_PERREG_CDPOL | DIFv2_PERREG_RDPOL | DIFv2_PERREG_WRPOL \
)
#define DIF_TX_DMA_REQUESTS ( \
    DIFv2_RIS_TXSREQ | DIFv2_RIS_TXBREQ | DIFv2_RIS_TXLSREQ | DIFv2_RIS_TXLBREQ \
)
#define DIF_RX_DMA_REQUESTS ( \
    DIFv2_RIS_RXSREQ | DIFv2_RIS_RXBREQ | DIFv2_RIS_RXLSREQ | DIFv2_RIS_RXLBREQ \
)
#define DIF_TX_VISIBLE_END_BURSTS   2
#define FIFO_ICR_MASK   ( \
    DIFv2_ICR_RXLSREQ | DIFv2_ICR_RXSREQ | \
    DIFv2_ICR_RXLBREQ | DIFv2_ICR_RXBREQ | \
    DIFv2_ICR_TXLSREQ | DIFv2_ICR_TXSREQ | \
    DIFv2_ICR_TXLBREQ | DIFv2_ICR_TXBREQ \
)

typedef struct pmb887x_dif_t pmb887x_dif_t;
typedef struct dif_tx_pass_t dif_tx_pass_t;

static void dif_start_rx(pmb887x_dif_t *p);
static void dif_start_tx(pmb887x_dif_t *p);
static void dif_kernel_reset(pmb887x_dif_t *p, uint32_t new_state);
static bool dif_is_running(pmb887x_dif_t *p);
static void dif_tx_from_fifo(pmb887x_dif_t *p);
static void dif_update_mux(pmb887x_dif_t *p);
static void dif_work(pmb887x_dif_t *p);
static uint16_t dif_bus_transfer(pmb887x_dif_t *p, uint16_t value);
static int64_t dif_tx_reserve_horizon(pmb887x_dif_t *p, int64_t wake_ns, uint32_t burst_stages);
static bool dif_tx_run_hidden_bursts(pmb887x_dif_t *p);

enum DIFIrqType {
    DIF_RX_SINGLE_IRQ = 0,
    DIF_RX_BURST_IRQ,
    DIF_TX_IRQ,
    DIF_ERROR_IRQ,
};

enum DIFWorkState {
    DIF_STATE_NONE,
    DIF_STATE_TX,
    DIF_STATE_RX,
};

struct pmb887x_dif_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;
    SSIBus *bus;

    qemu_irq irq[4];

    qemu_irq gpio_data[8];
    qemu_irq gpio_cs[3];
    qemu_irq gpio_cd;
    qemu_irq gpio_wr;
    qemu_irq gpio_rd;
    uint32_t pin_levels;
    bool are_pins_driven;

    QEMUTimer *rx_refill_timer;
    bool in_schedule;
    bool transfer_pending;
    bool has_schedule_time;
    int64_t schedule_time_ps;

    bool tx_fifo_req;
    bool rx_fifo_req;
    bool is_tx_started;
    uint32_t tx_words_remaining;
    uint32_t tx_words_preloaded;
    uint32_t rx_words_remaining;

    uint32_t rx_words_in_fifo;
    uint16_t pbc_word;
    bool is_pbc_word_valid;
    bool is_pbc_pair_completed;

    uint8_t bit_mux[32];
    uint8_t bit_invert[32];
    uint8_t bit_bcreg[32];
    uint8_t bit_bcsel[32];
    uint32_t mux_select_mask;
    uint32_t mux_constant_bits;
    uint32_t mux_byte_bits[4][256];
    bool is_mux_identity;
    bool is_mux_stale;

    uint32_t con;
    uint32_t perreg;
    uint32_t csreg;
    uint32_t lcdtim[2];
    uint32_t runctrl;
    uint32_t startlcdrd;
    uint32_t coeff[4];
    uint32_t pbccon;
    uint32_t bmreg[6];
    uint32_t bcsel[2];
    uint32_t bcreg;
    uint32_t invert_bit;
    uint32_t sync_config;
    uint32_t sync_count;
    uint32_t br;
    uint32_t fdiv;
    uint32_t debug;
    uint32_t rxfifo_cfg;
    uint32_t mrps_ctrl;
    uint32_t txfifo_cfg;
    uint32_t tps_ctrl;

    pmb887x_clc_reg_t clc;
    pmb887x_srb_reg_t srb;
    pmb887x_srb_ext_reg_t srb_err;

    Fifo32 tx_fifo;
    Fifo32 tx_csreg_fifo;
    /* Stages already sent to the device but still on the parallel bus, oldest first. */
    int64_t tx_bus_end_ps[FIFO_SIZE];
    uint32_t tx_bus_first;
    uint32_t tx_bus_count;
    uint32_t tx_bus_words;
    int64_t tx_bus_free_ps;
    int64_t tx_bus_stop_ps;
    int64_t rx_refill_remaining_ns;
    QEMUTimer *tx_bus_timer;
    DMAStreamReader tx_reader;
    Fifo32 rx_fifo;
    uint32_t tx_csreg;
    bool is_tx_csreg_active;

    uint32_t rx_packet_words;
    uint32_t rx_buffer;
    uint32_t rx_buffer_word_count;

    enum DIFWorkState state;

    int dmac_tx_clr;
    int dmac_rx_clr;

    qemu_irq dmac_tx_breq;
    qemu_irq dmac_tx_sreq;
    qemu_irq dmac_tx_lbreq;
    qemu_irq dmac_tx_lsreq;

    qemu_irq dmac_rx_breq;
    qemu_irq dmac_rx_sreq;
    qemu_irq dmac_rx_lbreq;
    qemu_irq dmac_rx_lsreq;
    uint32_t dma_requests;
    bool are_dma_requests_driven;
};

struct dif_tx_pass_t {
    uint32_t align;
    uint32_t lanes_per_entry;
    uint32_t word_bits;
    bool is_inband;
    bool is_serial;
    bool is_pbc_enabled;
    uint64_t bus_word_ps;
    uint32_t bsconf_word_count;
    bool is_color_converted;
    uint32_t parallel_word_count;
    uint32_t parallel_words[DIF_TX_PASS_MAX_BUS_WORDS];
};

static inline uint32_t dif_get_transfer_csreg(pmb887x_dif_t *p) {
    return p->is_tx_csreg_active ? p->tx_csreg : p->csreg;
}

static inline uint32_t dif_get_rx_align(pmb887x_dif_t *p) {
    return MIN(1 << ((p->rxfifo_cfg & DIFv2_RXFIFO_CFG_RXFA) >> DIFv2_RXFIFO_CFG_RXFA_SHIFT), 4);
}

static inline uint32_t dif_get_tx_align(pmb887x_dif_t *p) {
    return MIN(1 << ((p->txfifo_cfg & DIFv2_TXFIFO_CFG_TXFA) >> DIFv2_TXFIFO_CFG_TXFA_SHIFT), 4);
}

static inline uint32_t dif_get_rx_burst_size(pmb887x_dif_t *p) {
    uint32_t bs = 1 << ((p->rxfifo_cfg & DIFv2_RXFIFO_CFG_RXBS) >> DIFv2_RXFIFO_CFG_RXBS_SHIFT);
    return bs * (4 / dif_get_rx_align(p));
}

static inline uint32_t dif_get_tx_burst_size(pmb887x_dif_t *p) {
    uint32_t bs = 1 << ((p->txfifo_cfg & DIFv2_TXFIFO_CFG_TXBS) >> DIFv2_TXFIFO_CFG_TXBS_SHIFT);
    return bs * (4 / dif_get_tx_align(p));
}

static inline bool dif_is_serial(pmb887x_dif_t *p) {
    return (p->perreg & DIFv2_PERREG_DIFPERMODE) == DIFv2_PERREG_DIFPERMODE_SERIAL;
}

static inline uint32_t dif_get_bsconf_word_count(pmb887x_dif_t *p) {
    uint32_t csreg = dif_get_transfer_csreg(p);

    switch ((csreg & DIFv2_CSREG_BSCONF)) {
        case DIFv2_CSREG_BSCONF_OFF:
            return 0;
        case DIFv2_CSREG_BSCONF_1x8BIT:
            return 1;
        case DIFv2_CSREG_BSCONF_2x8BIT:
            return 2;
        case DIFv2_CSREG_BSCONF_3x8BIT:
            return 3;
        case DIFv2_CSREG_BSCONF_4x8BIT:
            return 4;
        case DIFv2_CSREG_BSCONF_1x9BIT:
        case DIFv2_CSREG_BSCONF_2x9BIT:
        case DIFv2_CSREG_BSCONF_3x9BIT:
            return dif_is_serial(p) ? 0 : 1;
    }
    g_assert_not_reached();
}

static inline uint32_t dif_get_word_bits(pmb887x_dif_t *p) {
    return ((p->con & DIFv2_CON_BM) >> DIFv2_CON_BM_SHIFT) + 1;
}

static inline uint32_t dif_get_tx_word_bits(pmb887x_dif_t *p) {
    if (!dif_is_serial(p))
        return 8;

    return MIN(dif_get_word_bits(p), dif_get_tx_align(p) * 8);
}

/* dif_get_word_bits() reaches 32 (CON.BM is 5 bits), where "1 << bits" would be UB. */
static inline uint32_t dif_get_word_mask(uint32_t word_bits) {
    return word_bits >= 32 ? 0xFFFFFFFFU : (1U << word_bits) - 1;
}

static inline bool dif_is_pbc_enabled(pmb887x_dif_t *p) {
    return (p->pbccon & DIFv2_PBCCON_PBBCONV_MODE) != 0;
}

static int64_t dif_get_now_ps(pmb887x_dif_t *p) {
    if (p->in_schedule && p->has_schedule_time)
        return p->schedule_time_ps;

    int64_t now_ps = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) * 1000;
    if (p->in_schedule) {
        p->schedule_time_ps = now_ps;
        p->has_schedule_time = true;
    }
    return now_ps;
}

/* bsp dif-v2-timings: a parallel bus word takes ((ACCESSCYCLE - 1) mod 32) + 2 module clock cycles. */
static uint64_t dif_get_bus_word_ps(pmb887x_dif_t *p) {
    uint32_t hz = pmb887x_clc_get_hz(&p->clc);
    if (dif_is_serial(p) || hz == 0)
        return 0;

    uint32_t access_cycle = (p->lcdtim[0] & DIFv2_LCDTIM1_ACCESSCYCLE) >> DIFv2_LCDTIM1_ACCESSCYCLE_SHIFT;
    uint32_t cycles = ((access_cycle - 1) & 0x1F) + 2;
    return cycles * PS_PER_S / hz;
}

static void dif_retire_tx_bus(pmb887x_dif_t *p) {
    int64_t now_ps = dif_get_now_ps(p);
    while (p->tx_bus_count != 0 && p->tx_bus_end_ps[p->tx_bus_first] <= now_ps) {
        p->tx_bus_first = (p->tx_bus_first + 1) % FIFO_SIZE;
        p->tx_bus_count--;
    }
}

static void dif_reset_tx_bus(pmb887x_dif_t *p) {
    timer_del(p->tx_bus_timer);
    p->tx_bus_first = 0;
    p->tx_bus_count = 0;
    p->tx_bus_words = 0;
    p->tx_bus_free_ps = 0;
    p->tx_bus_stop_ps = 0;
}

static uint32_t dif_get_tx_fifo_level(pmb887x_dif_t *p) {
    return fifo32_num_used(&p->tx_fifo) + p->tx_bus_count;
}

static bool dif_has_tx_fifo_free(pmb887x_dif_t *p, uint32_t stages) {
    if (FIFO_SIZE - dif_get_tx_fifo_level(p) >= stages)
        return true;

    dif_retire_tx_bus(p);
    return FIFO_SIZE - dif_get_tx_fifo_level(p) >= stages;
}

static void dif_occupy_tx_bus(pmb887x_dif_t *p, uint64_t word_ps) {
    uint32_t words = p->tx_bus_words;
    p->tx_bus_words = 0;
    if (word_ps == 0 || words == 0)
        return;

    g_assert(p->tx_bus_count < FIFO_SIZE);
    int64_t end_ps = MAX(p->tx_bus_free_ps, dif_get_now_ps(p)) + words * word_ps;
    p->tx_bus_end_ps[(p->tx_bus_first + p->tx_bus_count) % FIFO_SIZE] = end_ps;
    p->tx_bus_count++;
    p->tx_bus_free_ps = end_ps;
}

static void dif_wake_on_tx_fifo_free(pmb887x_dif_t *p, uint32_t stages) {
    uint32_t retiring_stages = stages - (FIFO_SIZE - dif_get_tx_fifo_level(p));
    if (p->tx_bus_count < retiring_stages)
        return;

    int64_t end_ps = p->tx_bus_end_ps[(p->tx_bus_first + retiring_stages - 1) % FIFO_SIZE];
    int64_t wake_ns = DIV_ROUND_UP(end_ps, 1000);
    timer_mod_deferred_ns(p->tx_bus_timer, wake_ns, dif_tx_reserve_horizon(p, wake_ns, stages));
}

static uint32_t dif_get_pin_levels(pmb887x_dif_t *p) {
    uint32_t csreg = dif_get_transfer_csreg(p);
    uint32_t active_pins = (
        ((csreg & DIFv2_CSREG_CS1) ? DIFv2_PERREG_CS1POL : 0) |
        ((csreg & DIFv2_CSREG_CS2) ? DIFv2_PERREG_CS2POL : 0) |
        ((csreg & DIFv2_CSREG_CS3) ? DIFv2_PERREG_CS3POL : 0) |
        ((csreg & DIFv2_CSREG_CD) ? DIFv2_PERREG_CDPOL : 0) |
        (p->state == DIF_STATE_RX ? DIFv2_PERREG_RDPOL : DIFv2_PERREG_WRPOL)
    );
    return ~(active_pins ^ p->perreg) & DIF_PINS_POLARITY_MASK;
}

static void dif_update_gpio_state(pmb887x_dif_t *p) {
    uint32_t pin_levels = dif_get_pin_levels(p);
    uint32_t changed_pins = p->are_pins_driven ? pin_levels ^ p->pin_levels : DIF_PINS_POLARITY_MASK;
    if (changed_pins == 0)
        return;

    struct {
        uint32_t polarity;
        qemu_irq pin;
        const char *name;
    } pins[] = {
        { DIFv2_PERREG_CS1POL, p->gpio_cs[0], "CS1" },
        { DIFv2_PERREG_CS2POL, p->gpio_cs[1], "CS2" },
        { DIFv2_PERREG_CS3POL, p->gpio_cs[2], "CS3" },
        { DIFv2_PERREG_CDPOL, p->gpio_cd, "CD" },
        { DIFv2_PERREG_RDPOL, p->gpio_rd, "RD" },
        { DIFv2_PERREG_WRPOL, p->gpio_wr, "WR" },
    };
    p->pin_levels = pin_levels;
    p->are_pins_driven = true;
    for (int i = 0; i < ARRAY_SIZE(pins); i++) {
        if ((changed_pins & pins[i].polarity) == 0)
            continue;

        bool level = (pin_levels & pins[i].polarity) != 0;
        DEBUG_LOG(&p->dbg, "%s set %s\n", pins[i].name, level ? "HIGH" : "LOW");
        qemu_set_irq(pins[i].pin, level);
    }
}

static void dif_schedule(pmb887x_dif_t *p) {
    p->transfer_pending = true;
    if (p->in_schedule)
        return;

    p->in_schedule = true;
    p->has_schedule_time = false;
    while (p->transfer_pending) {
        p->transfer_pending = false;
        dif_work(p);
        if (pmb887x_srb_get_ris(&p->srb) != 0)
            break;
    }
    p->in_schedule = false;
}

static void dif_trigger_dma(pmb887x_dif_t *p) {
    uint32_t requests = pmb887x_srb_get_ris_dma(&p->srb) & (DIF_TX_DMA_REQUESTS | DIF_RX_DMA_REQUESTS);
    if (p->dmac_tx_clr)
        requests &= ~DIF_TX_DMA_REQUESTS;
    if (p->dmac_rx_clr)
        requests &= ~DIF_RX_DMA_REQUESTS;

    uint32_t changed_requests = p->are_dma_requests_driven ? requests ^ p->dma_requests :
        DIF_TX_DMA_REQUESTS | DIF_RX_DMA_REQUESTS;
    if (changed_requests == 0)
        return;

    struct {
        uint32_t request;
        qemu_irq line;
    } lines[] = {
        { DIFv2_RIS_TXSREQ, p->dmac_tx_sreq },
        { DIFv2_RIS_TXBREQ, p->dmac_tx_breq },
        { DIFv2_RIS_TXLSREQ, p->dmac_tx_lsreq },
        { DIFv2_RIS_TXLBREQ, p->dmac_tx_lbreq },
        { DIFv2_RIS_RXSREQ, p->dmac_rx_sreq },
        { DIFv2_RIS_RXBREQ, p->dmac_rx_breq },
        { DIFv2_RIS_RXLSREQ, p->dmac_rx_lsreq },
        { DIFv2_RIS_RXLBREQ, p->dmac_rx_lbreq },
    };
    p->dma_requests = requests;
    p->are_dma_requests_driven = true;
    for (int i = 0; i < ARRAY_SIZE(lines); i++) {
        if ((changed_requests & lines[i].request) != 0)
            qemu_set_irq(lines[i].line, (requests & lines[i].request) != 0);
    }
}

static void dif_tx_fifo_req(pmb887x_dif_t *p) {
    if (p->tx_fifo_req)
        return;

    uint32_t burst_req_size = dif_get_tx_burst_size(p);
    uint32_t single_req_size = 4 / dif_get_tx_align(p);
    uint32_t burst_req_count = burst_req_size / single_req_size;

    if (p->state == DIF_STATE_NONE) {
        if (!dif_is_running(p) || dif_is_serial(p))
            return;
        if ((p->txfifo_cfg & DIFv2_TXFIFO_CFG_TXFC) != 0)
            return;
        if (!dif_has_tx_fifo_free(p, burst_req_count)) {
            dif_wake_on_tx_fifo_free(p, burst_req_count);
            return;
        }
        pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_TXBREQ);
        p->tx_fifo_req = true;
        return;
    }

    if (p->state != DIF_STATE_TX)
        return;

    uint32_t tx_words_remaining = p->tx_words_remaining - MIN(p->tx_words_remaining,
        fifo32_num_used(&p->tx_fifo) * single_req_size);
    uint32_t pending_req_count = DIV_ROUND_UP(tx_words_remaining, single_req_size);

    if (tx_words_remaining == 0)
        return;

    bool is_flow_controlled = (p->txfifo_cfg & DIFv2_TXFIFO_CFG_TXFC) != 0;
    uint32_t required_free = (!is_flow_controlled || tx_words_remaining >= burst_req_size) ? burst_req_count : 1;
    if (!dif_has_tx_fifo_free(p, required_free)) {
        dif_wake_on_tx_fifo_free(p, required_free);
        return;
    }

    if (is_flow_controlled) {
        if (tx_words_remaining > burst_req_size) {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_TXBREQ);
        } else if (pending_req_count == burst_req_count) {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_TXLBREQ);
        } else if (tx_words_remaining > single_req_size) {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_TXSREQ);
        } else {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_TXLSREQ);
        }
    } else {
        pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_TXBREQ);
    }
    p->tx_fifo_req = true;
}

static void dif_rx_fifo_req(pmb887x_dif_t *p) {
    if (p->state != DIF_STATE_TX && p->state != DIF_STATE_RX)
        return;
    if (p->rx_fifo_req)
        return;
    if (p->rx_words_in_fifo == 0)
        return;

    uint32_t burst_req_size = dif_get_rx_burst_size(p);
    uint32_t single_req_size = 4 / dif_get_rx_align(p);
    uint32_t pending_req_count = DIV_ROUND_UP(p->rx_words_in_fifo, single_req_size);
    uint32_t burst_req_count = burst_req_size / single_req_size;
    bool is_packet_complete = (
        (p->state == DIF_STATE_RX && p->rx_words_remaining == 0) ||
        (p->state == DIF_STATE_TX && p->tx_words_remaining == 0)
    );

    if ((p->rxfifo_cfg & DIFv2_RXFIFO_CFG_RXFC) != 0) {
        if (!is_packet_complete) {
            if (p->rx_words_in_fifo < burst_req_size)
                return;
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_RXBREQ);
        } else if (pending_req_count == burst_req_count) {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_RXLBREQ);
        } else if (p->rx_words_in_fifo > single_req_size) {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_RXSREQ);
        } else {
            pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_RXLSREQ);
        }
    } else if (p->rx_words_in_fifo >= burst_req_size) {
        pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_RXBREQ);
    } else {
        pmb887x_srb_set_isr(&p->srb, DIFv2_ISR_RXSREQ);
    }
    p->rx_fifo_req = true;
}

static void dif_fifo_req(pmb887x_dif_t *p) {
    dif_tx_fifo_req(p);
    dif_rx_fifo_req(p);
}

static void dif_fifo_clr_req(pmb887x_dif_t *p, uint32_t mask) {
    if ((mask & (DIFv2_ICR_TXLSREQ | DIFv2_ICR_TXSREQ | DIFv2_ICR_TXLBREQ | DIFv2_ICR_TXBREQ)) != 0)
        p->tx_fifo_req = false;
    if ((mask & (DIFv2_ICR_RXLSREQ | DIFv2_ICR_RXSREQ | DIFv2_ICR_RXLBREQ | DIFv2_ICR_RXBREQ)) != 0)
        p->rx_fifo_req = false;
}

static void dif_kernel_reset_state(pmb887x_dif_t *p, uint32_t new_state) {
    p->state = new_state;
    p->tx_words_remaining = 0;
    p->rx_words_remaining = 0;
    p->tx_fifo_req = false;
    p->rx_fifo_req = false;
    p->is_tx_started = false;
    dif_update_gpio_state(p);
}

static void dif_kernel_reset(pmb887x_dif_t *p, uint32_t new_state) {
    dif_kernel_reset_state(p, new_state);
    dif_schedule(p);
}

static void dif_reset_rx_fifo(pmb887x_dif_t *p) {
    fifo32_reset(&p->rx_fifo);
    p->rx_words_in_fifo = 0;
    p->rx_buffer = 0;
    p->rx_buffer_word_count = 0;
}

static inline uint32_t dif_mux(pmb887x_dif_t *p, uint32_t value) {
    if (p->is_mux_stale)
        dif_update_mux(p);

    bool is_mux_bypassed = p->is_mux_identity || (dif_get_transfer_csreg(p) & DIFv2_CSREG_CD) != 0;
    uint32_t selected = value;
    if (!is_mux_bypassed) {
        selected = (
            p->mux_byte_bits[0][value & 0xFF] |
            p->mux_byte_bits[1][(value >> 8) & 0xFF] |
            p->mux_byte_bits[2][(value >> 16) & 0xFF] |
            p->mux_byte_bits[3][value >> 24]
        );
    }
    return ((selected & p->mux_select_mask) | p->mux_constant_bits) ^ p->invert_bit;
}

static uint32_t dif_convert_color(pmb887x_dif_t *p, uint32_t value) {
    int32_t input[3] = {
        value & 0xFF,
        (value >> 8) & 0xFF,
        (value >> 16) & 0xFF,
    };
    uint32_t output = value & 0xFF000000;

    for (uint32_t row = 0; row < 3; row++) {
        int32_t result = 0;

        for (uint32_t column = 0; column < 3; column++) {
            int32_t coefficient = sextract32(p->coeff[row], column * 10, 10);
            int32_t offset = sextract32(p->coeff[3], column * 10, 10);

            result += coefficient * (input[column] - offset);
        }
        result >>= 7;
        if (result < 0) {
            result = 0;
        } else if (result > 0xFF) {
            result = 0xFF;
        }
        output |= result << (row * 8);
    }

    return output;
}

static void dif_rx_from_bus(pmb887x_dif_t *p);

static void dif_tx_fifo_push(pmb887x_dif_t *p, uint32_t value) {
    fifo32_push(&p->tx_fifo, value);
    fifo32_push(&p->tx_csreg_fifo, p->csreg);
}

static void dif_fifo_write(pmb887x_dif_t *p, uint32_t value) {
    if (!dif_has_tx_fifo_free(p, 1)) {
        DEBUG_LOG(&p->dbg, "TX FIFO overflow!\n");
        pmb887x_srb_ext_set_isr(&p->srb_err, DIFv2_ERRIRQSS_TXFOFL);
        dif_kernel_reset(p, DIF_STATE_NONE);
        return;
    }

    DEBUG_LOG(&p->dbg, "TXD %08X csreg=%02X run=%d state=%d fifo=%d\n", value, p->csreg, dif_is_running(p),
        p->state, fifo32_num_used(&p->tx_fifo));

    dif_tx_fifo_push(p, value);
    dif_schedule(p);
}

static bool dif_can_write_tx_block(pmb887x_dif_t *p, uint32_t count) {
    if (dif_is_serial(p))
        return false;
    if (!p->tx_fifo_req)
        return false;
    if (p->rx_words_in_fifo != 0)
        return false;
    if (!dif_has_tx_fifo_free(p, count))
        return false;
    if (p->state == DIF_STATE_NONE)
        return true;
    if (p->state != DIF_STATE_TX)
        return false;

    uint32_t words_per_entry = 4 / dif_get_tx_align(p);
    uint32_t queued_words = fifo32_num_used(&p->tx_fifo) * words_per_entry;
    return p->tx_words_remaining > queued_words + (count - 1) * words_per_entry;
}

static void dif_tx_trace_block(pmb887x_dif_t *p, hwaddr addr, const uint8_t *data, uint32_t count, bool is_increment) {
    for (uint32_t i = 0; i < count; i++) {
        hwaddr word_addr = is_increment ? addr + i * sizeof(uint32_t) : addr;
        uint32_t value = ldl_le_p(data + i * sizeof(uint32_t));
        DEBUG_IO_ACCESS(&p->dbg, memory_region_to_absolute_addr(&p->mmio, word_addr), word_addr, sizeof(uint32_t), value,
            true, false, 0, 0);
    }
}

static void dif_tx_push_words(pmb887x_dif_t *p, const uint8_t *data, uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        dif_tx_fifo_push(p, ldl_le_p(data + i * sizeof(uint32_t)));
}

static void dif_tx_push_block(pmb887x_dif_t *p, hwaddr addr, const uint8_t *data, uint32_t count, bool is_increment) {
    dif_tx_trace_block(p, addr, data, count, is_increment);
    dif_tx_push_words(p, data, count);
}

static bool dif_dma_write_block(
    DMASink *sink,
    MemoryRegion *mr,
    hwaddr addr,
    const uint8_t *data,
    uint32_t width,
    uint32_t count,
    bool is_increment,
    DMAStream *stream
) {
    pmb887x_dif_t *p = PMB887X_DIF(sink);
    if (mr != &p->mmio)
        return false;
    if (width != sizeof(uint32_t))
        return false;

    hwaddr last_addr = is_increment ? addr + (count - 1) * width : addr;
    if (addr < DIFv2_TXD || last_addr > DIFv2_TXD + FIFO_IO_SIZE)
        return false;
    if (!dif_can_write_tx_block(p, count))
        return false;

    dif_tx_push_block(p, addr, data, count, is_increment);
    dma_stream_reader_set_stream(&p->tx_reader, stream);
    dif_schedule(p);
    return true;
}

static void dif_fifo_read(pmb887x_dif_t *p, uint64_t *value) {
    /* The read pops the RX FIFO and may reset the kernel, so it changes the state like a write */
    qemu_clock_revoke_deferred();
    if (fifo32_is_empty(&p->rx_fifo)) {
        DEBUG_LOG(&p->dbg, "RX FIFO underflow!\n");
        pmb887x_srb_ext_set_isr(&p->srb_err, DIFv2_ERRIRQSS_RXFUFL);
        dif_kernel_reset(p, DIF_STATE_NONE);
        return;
    }

    *value = fifo32_pop(&p->rx_fifo);
    p->rx_words_in_fifo -= MIN(p->rx_words_in_fifo, 4 / dif_get_rx_align(p));

    bool needs_refill = p->rx_words_remaining != 0 || p->rx_words_in_fifo == 0;
    if (needs_refill && !timer_pending(p->rx_refill_timer)) {
        uint64_t stage_ps = (4 / dif_get_rx_align(p)) * dif_get_bus_word_ps(p);

        timer_mod(p->rx_refill_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + DIV_ROUND_UP(stage_ps, 1000));
    }
}

static bool dif_is_running(pmb887x_dif_t *p) {
    return pmb887x_clc_get_hz(&p->clc) != 0 && p->runctrl;
}

static void dif_start_tx(pmb887x_dif_t *p) {
    if (!dif_is_running(p) || p->state != DIF_STATE_NONE)
        return;

    uint32_t tx_word_count = p->tps_ctrl;
    p->tps_ctrl = 0;
    uint32_t preloaded_words = MIN(tx_word_count, p->tx_words_preloaded);
    p->tx_words_preloaded -= preloaded_words;
    tx_word_count -= preloaded_words;

    if (!tx_word_count)
        return;

    DEBUG_LOG(&p->dbg, "new transfer: tx=%d\n", tx_word_count);
    dif_kernel_reset_state(p, DIF_STATE_TX);
    p->tx_words_remaining = tx_word_count;
    p->is_tx_started = preloaded_words != 0;
    p->rx_packet_words = 0;
    p->rx_buffer = 0;
    p->rx_buffer_word_count = 0;
    p->is_pbc_pair_completed = false;
    dif_fifo_req(p);
    dif_schedule(p);
}

static void dif_start_rx(pmb887x_dif_t *p) {
    if (!dif_is_running(p) || p->state != DIF_STATE_NONE)
        return;

    uint32_t rx_word_count = 0;
    if ((p->startlcdrd & DIFv2_STARTLCDRD_STARTREAD) != 0) {
        rx_word_count = ((p->startlcdrd & DIFv2_STARTLCDRD_READBYTES) >> DIFv2_STARTLCDRD_READBYTES_SHIFT) + 1;
    } else if (p->mrps_ctrl > 0) {
        rx_word_count = p->mrps_ctrl;
        p->mrps_ctrl = 0;
    }

    if (!rx_word_count)
        return;

    DEBUG_LOG(&p->dbg, "new transfer: rx=%d\n", rx_word_count);
    dif_kernel_reset_state(p, DIF_STATE_RX);
    p->rx_words_remaining = rx_word_count;
    p->rx_packet_words = rx_word_count;
    p->rx_buffer = 0;
    p->rx_buffer_word_count = 0;
    dif_rx_from_bus(p);
    dif_fifo_req(p);
}

static bool dif_push_rx_word(pmb887x_dif_t *p, uint16_t value) {
    uint32_t align = dif_get_rx_align(p);

    p->rx_buffer |= ((uint32_t) value << (p->rx_buffer_word_count * align * 8));
    p->rx_buffer_word_count++;

    if (p->rx_buffer_word_count == 4 / align) {
        uint32_t received_words = p->rx_buffer_word_count;

        if (fifo32_is_full(&p->rx_fifo)) {
            DEBUG_LOG(&p->dbg, "RX FIFO overflow!\n");
            pmb887x_srb_ext_set_isr(&p->srb_err, DIFv2_ERRIRQSS_RXFOFL);
            dif_kernel_reset(p, DIF_STATE_NONE);
            return false;
        }

        if (p->state == DIF_STATE_RX) {
            p->rx_words_remaining -= received_words;
        } else {
            p->rx_packet_words += received_words;
        }
        p->rx_words_in_fifo += received_words;
        fifo32_push(&p->rx_fifo, p->rx_buffer);
        p->rx_buffer = 0;
        p->rx_buffer_word_count = 0;
    }

    return true;
}

static bool dif_flush_rx_buffer(pmb887x_dif_t *p) {
    if (p->rx_buffer_word_count != 0) {
        uint32_t received_words = p->rx_buffer_word_count;

        if (fifo32_is_full(&p->rx_fifo)) {
            DEBUG_LOG(&p->dbg, "RX FIFO overflow!\n");
            pmb887x_srb_ext_set_isr(&p->srb_err, DIFv2_ERRIRQSS_RXFOFL);
            dif_kernel_reset(p, DIF_STATE_NONE);
            return false;
        }

        if (p->state == DIF_STATE_RX) {
            p->rx_words_remaining -= received_words;
        } else {
            p->rx_packet_words += received_words;
        }
        p->rx_words_in_fifo += received_words;
        fifo32_push(&p->rx_fifo, p->rx_buffer);
        p->rx_buffer = 0;
        p->rx_buffer_word_count = 0;
    }

    return true;
}

static void dif_rx_from_bus(pmb887x_dif_t *p) {
    if (p->state != DIF_STATE_RX || (p->startlcdrd & DIFv2_STARTLCDRD_STARTREAD) == 0)
        return;

    uint32_t words_per_stage = 4 / dif_get_rx_align(p);
    uint32_t words_to_receive = MIN(p->rx_words_remaining, dif_get_rx_burst_size(p));
    while (words_to_receive != 0 && !fifo32_is_full(&p->rx_fifo)) {
        uint32_t word_count = MIN(words_per_stage, p->rx_words_remaining);
        word_count = MIN(word_count, words_to_receive);

        for (uint32_t i = 0; i < word_count; i++) {
            if (!dif_push_rx_word(p, dif_bus_transfer(p, 0)))
                return;
        }
        if (word_count != words_per_stage)
            dif_flush_rx_buffer(p);
        dif_rx_fifo_req(p);
        if (p->rx_fifo_req)
            return;
        words_to_receive -= word_count;
    }
}

static uint16_t dif_bus_transfer(pmb887x_dif_t *p, uint16_t value) {
    if (dif_is_serial(p) && (p->con & DIFv2_CON_LB) != 0)
        return value;

    return ssi_transfer(p->bus, value);
}

static bool dif_send_word(pmb887x_dif_t *p, uint16_t value) {
    DEBUG_LOG(&p->dbg, "BUS %03X cd=%d\n", value, (dif_get_transfer_csreg(p) & DIFv2_CSREG_CD) != 0);

    uint16_t received = dif_bus_transfer(p, value);
    p->tx_bus_words++;
    if (dif_is_serial(p))
        return dif_push_rx_word(p, received);

    return true;
}

static void dif_send_parallel_words(pmb887x_dif_t *p, const uint32_t *words, uint32_t count) {
    DEBUG_LOG(&p->dbg, "BUS %u words cd=%d\n", count, (dif_get_transfer_csreg(p) & DIFv2_CSREG_CD) != 0);

    ssi_transfer_block(p->bus, words, NULL, count);
}

static bool dif_convert_word(pmb887x_dif_t *p, uint16_t value, uint32_t *output) {
    if (!dif_is_pbc_enabled(p)) {
        uint32_t word_mask = dif_get_word_mask(dif_get_tx_word_bits(p));

        *output = dif_mux(p, value & word_mask);
        return true;
    }

    if (!p->is_pbc_word_valid) {
        p->pbc_word = value;
        p->is_pbc_word_valid = true;
        return false;
    }

    uint32_t input = (p->pbc_word | ((uint32_t) value << 16));

    *output = dif_mux(p, input);
    p->is_pbc_word_valid = false;
    p->is_pbc_pair_completed = true;
    return true;
}

static bool dif_is_pbc_selection_valid(pmb887x_dif_t *p) {
    uint32_t word_bits = dif_get_tx_word_bits(p);

    for (uint32_t output_bit = 0; output_bit < word_bits; output_bit++) {
        uint32_t bcsel = (p->bcsel[output_bit / 16] >> ((output_bit % 16) * 2)) & 3;
        if (bcsel > 1)
            return false;
    }

    return true;
}

static const uint32_t DIF_INBAND_FORMATS[] = {
    [DIFv2_CSREG_BSCONF_OFF >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_OFF,
    [DIFv2_CSREG_BSCONF_1x8BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_1x8BIT,
    [DIFv2_CSREG_BSCONF_1x9BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_1x9BIT,
    [DIFv2_CSREG_BSCONF_2x8BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_2x8BIT,
    [DIFv2_CSREG_BSCONF_2x9BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_2x9BIT,
    [DIFv2_CSREG_BSCONF_3x8BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_3x8BIT,
    [DIFv2_CSREG_BSCONF_3x9BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_3x9BIT,
    [DIFv2_CSREG_BSCONF_4x8BIT >> DIFv2_CSREG_BSCONF_SHIFT] = DIFv2_TXD_INBAND_FORMAT_4x8BIT,
};

static uint32_t dif_csreg_to_txd_control(uint32_t csreg) {
    uint32_t bsconf_index = (csreg & DIFv2_CSREG_BSCONF) >> DIFv2_CSREG_BSCONF_SHIFT;

    return (
        ((csreg & DIFv2_CSREG_CS1) ? DIFv2_TXD_INBAND_CS1 : 0) |
        ((csreg & DIFv2_CSREG_CS2) ? DIFv2_TXD_INBAND_CS2 : 0) |
        ((csreg & DIFv2_CSREG_CD) ? DIFv2_TXD_INBAND_CD : 0) |
        ((csreg & DIFv2_CSREG_CS3) ? DIFv2_TXD_INBAND_CS3 : 0) |
        DIF_INBAND_FORMATS[bsconf_index] |
        ((csreg & DIFv2_CSREG_GRACMD) ? DIFv2_TXD_INBAND_GRACMD : 0)
    );
}

static uint32_t dif_txd_control_to_csreg(uint32_t txd) {
    uint32_t bsconf = DIFv2_CSREG_BSCONF_OFF;

    for (uint32_t i = 0; i < ARRAY_SIZE(DIF_INBAND_FORMATS); i++) {
        if (DIF_INBAND_FORMATS[i] == (txd & DIFv2_TXD_INBAND_FORMAT))
            bsconf = i << DIFv2_CSREG_BSCONF_SHIFT;
    }

    return (
        ((txd & DIFv2_TXD_INBAND_CS1) ? DIFv2_CSREG_CS1 : 0) |
        ((txd & DIFv2_TXD_INBAND_CS2) ? DIFv2_CSREG_CS2 : 0) |
        ((txd & DIFv2_TXD_INBAND_CD) ? DIFv2_CSREG_CD : 0) |
        ((txd & DIFv2_TXD_INBAND_CS3) ? DIFv2_CSREG_CS3 : 0) |
        bsconf |
        ((txd & DIFv2_TXD_INBAND_GRACMD) ? DIFv2_CSREG_GRACMD : 0)
    );
}

static uint32_t dif_get_tx_lane(uint32_t value, uint32_t align, uint32_t lane) {
    uint32_t lane_bits = align * 8;

    return (value >> (lane * lane_bits)) & dif_get_word_mask(lane_bits);
}

static void dif_tx_pass_init(pmb887x_dif_t *p, dif_tx_pass_t *pass) {
    pass->align = dif_get_tx_align(p);
    pass->lanes_per_entry = 4 / pass->align;
    pass->word_bits = dif_get_tx_word_bits(p);
    pass->is_inband = (p->perreg & DIFv2_PERREG_INBAND) != 0;
    pass->is_serial = dif_is_serial(p);
    pass->is_pbc_enabled = dif_is_pbc_enabled(p);
    pass->bus_word_ps = dif_get_bus_word_ps(p);
    pass->bsconf_word_count = 0;
    pass->is_color_converted = false;
    pass->parallel_word_count = 0;
}

static bool dif_tx_pass_send_entry(pmb887x_dif_t *p, dif_tx_pass_t *pass, uint32_t value, uint32_t tx_csreg) {
    if (pass->is_inband) {
        uint32_t inband_csreg = dif_txd_control_to_csreg(value);

        value = (value & ~DIFv2_TXD_BYTE3) | dif_csreg_to_txd_control(tx_csreg);
        tx_csreg = inband_csreg;
    }
    if (pass->parallel_word_count != 0 && tx_csreg != p->tx_csreg) {
        dif_send_parallel_words(p, pass->parallel_words, pass->parallel_word_count);
        pass->parallel_word_count = 0;
    }
    bool is_csreg_changed = !p->is_tx_csreg_active || tx_csreg != p->tx_csreg;
    p->tx_csreg = tx_csreg;
    p->is_tx_csreg_active = true;
    if (is_csreg_changed) {
        dif_update_gpio_state(p);
        pass->bsconf_word_count = dif_get_bsconf_word_count(p);
        pass->is_color_converted = (tx_csreg & DIFv2_CSREG_GRACMD) != 0;
    }
    uint32_t words_in_fifo_reg = MIN(pass->lanes_per_entry, p->tx_words_remaining);
    bool is_direct_write = p->state == DIF_STATE_NONE;

    if (p->state == DIF_STATE_TX)
        p->is_tx_started = true;
    p->tx_words_remaining -= words_in_fifo_reg;
    if (words_in_fifo_reg == 0 && (pass->bsconf_word_count == 0 || is_direct_write))
        words_in_fifo_reg = pass->lanes_per_entry; // Direct TXD writes do not require TPS_CTRL.
    if (p->state == DIF_STATE_NONE)
        p->tx_words_preloaded += pass->bsconf_word_count != 0 ? 1 : words_in_fifo_reg;

    if (pass->bsconf_word_count != 0) {
        bool has_bus_words = false;

        for (uint32_t lane = 0; lane < pass->lanes_per_entry; lane++) {
            uint32_t lane_value = dif_get_tx_lane(value, pass->align, lane);

            if (pass->is_color_converted)
                lane_value = dif_convert_color(p, lane_value);
            if (pass->is_pbc_enabled) {
                uint32_t converted;

                if (!dif_convert_word(p, lane_value, &converted))
                    continue;
                lane_value = converted;
            } else {
                lane_value = dif_mux(p, lane_value);
            }

            has_bus_words = true;
            if (!pass->is_serial) {
                for (uint32_t i = 0; i < pass->bsconf_word_count; i++)
                    pass->parallel_words[pass->parallel_word_count++] = (lane_value >> (8 * i)) & 0xFF;
                p->tx_bus_words += pass->bsconf_word_count;
                continue;
            }
            for (uint32_t i = 0; i < pass->bsconf_word_count; i++)
                if (!dif_send_word(p, (lane_value >> (8 * i)) & 0xFF))
                    return false;
        }
        if (!has_bus_words)
            return true;
    } else {
        if (pass->parallel_word_count != 0) {
            dif_send_parallel_words(p, pass->parallel_words, pass->parallel_word_count);
            pass->parallel_word_count = 0;
        }
        for (uint32_t lane = 0; lane < words_in_fifo_reg; lane++) {
            uint32_t lane_value = dif_get_tx_lane(value, pass->align, lane);
            uint32_t converted;

            if (pass->is_color_converted)
                lane_value = dif_convert_color(p, lane_value);
            uint16_t word = lane_value & dif_get_word_mask(pass->word_bits);

            if (dif_convert_word(p, word, &converted) && !dif_send_word(p, converted))
                return false;
        }
    }
    dif_occupy_tx_bus(p, pass->bus_word_ps);
    if (p->tx_words_remaining != 0) {
        if (p->rx_words_in_fifo != 0)
            dif_rx_fifo_req(p);
        if (p->rx_fifo_req)
            return false;
    }
    return true;
}

static bool dif_tx_pass_is_plain(pmb887x_dif_t *p, dif_tx_pass_t *pass) {
    bool is_plain_pass = !pass->is_inband && !pass->is_serial && !pass->is_pbc_enabled && pass->bsconf_word_count != 0;
    bool is_same_csreg = p->is_tx_csreg_active && p->tx_csreg == p->csreg;
    bool is_rx_idle = p->rx_words_in_fifo == 0 && !p->rx_fifo_req;

    return is_plain_pass && is_same_csreg && is_rx_idle && p->state == DIF_STATE_TX;
}

static void dif_tx_pass_send_plain_entry(pmb887x_dif_t *p, dif_tx_pass_t *pass, uint32_t value) {
    p->tx_words_remaining -= MIN(pass->lanes_per_entry, p->tx_words_remaining);
    for (uint32_t lane = 0; lane < pass->lanes_per_entry; lane++) {
        uint32_t lane_value = dif_get_tx_lane(value, pass->align, lane);

        if (pass->is_color_converted)
            lane_value = dif_convert_color(p, lane_value);
        lane_value = dif_mux(p, lane_value);
        for (uint32_t i = 0; i < pass->bsconf_word_count; i++)
            pass->parallel_words[pass->parallel_word_count++] = (lane_value >> (8 * i)) & 0xFF;
    }
    p->tx_bus_words += pass->lanes_per_entry * pass->bsconf_word_count;
    dif_occupy_tx_bus(p, pass->bus_word_ps);
}

static void dif_tx_pass_flush(pmb887x_dif_t *p, dif_tx_pass_t *pass) {
    if (pass->parallel_word_count != 0)
        dif_send_parallel_words(p, pass->parallel_words, pass->parallel_word_count);
    pass->parallel_word_count = 0;
}

static void dif_tx_pass_finish(pmb887x_dif_t *p, dif_tx_pass_t *pass) {
    dif_tx_pass_flush(p, pass);
    p->is_tx_csreg_active = false;
    dif_update_gpio_state(p);
}

static void dif_tx_from_fifo(pmb887x_dif_t *p) {
    if (p->state != DIF_STATE_TX && p->state != DIF_STATE_NONE)
        return;

    QEMU_UNINITIALIZED dif_tx_pass_t pass;
    bool is_drained = true;

    dif_tx_pass_init(p, &pass);
    while (fifo32_num_used(&p->tx_fifo) > 0) {
        uint32_t value = fifo32_pop(&p->tx_fifo);
        uint32_t tx_csreg = fifo32_pop(&p->tx_csreg_fifo);

        if (!dif_tx_pass_send_entry(p, &pass, value, tx_csreg)) {
            is_drained = false;
            break;
        }
    }
    if (is_drained && p->tx_words_remaining == 0 && pass.is_serial)
        dif_flush_rx_buffer(p);
    dif_tx_pass_finish(p, &pass);
}

static bool dif_tx_send_block(pmb887x_dif_t *p, dif_tx_pass_t *pass, const uint8_t *data, uint32_t count) {
    uint32_t sent = 0;

    while (sent < count && !dif_tx_pass_is_plain(p, pass)) {
        uint32_t value = ldl_le_p(data + sent * sizeof(uint32_t));

        sent++;
        if (!dif_tx_pass_send_entry(p, pass, value, p->csreg)) {
            dif_tx_push_words(p, data + sent * sizeof(uint32_t), count - sent);
            return false;
        }
    }
    for (; sent < count; sent++)
        dif_tx_pass_send_plain_entry(p, pass, ldl_le_p(data + sent * sizeof(uint32_t)));
    return true;
}

static void dif_work(pmb887x_dif_t *p) {
    if (pmb887x_clc_get_hz(&p->clc) == 0)
        return;

    if (p->state == DIF_STATE_NONE) {
        if (p->tps_ctrl > 0) {
            dif_start_tx(p);
        } else if (p->mrps_ctrl > 0) {
            dif_start_rx(p);
        } else if (dif_is_running(p) && !dif_is_serial(p)) {
            if (!fifo32_is_empty(&p->tx_fifo))
                dif_tx_from_fifo(p);
            dif_tx_fifo_req(p);
        }
    } else if (p->state == DIF_STATE_TX) {
        if (!fifo32_is_empty(&p->tx_fifo))
            dif_tx_from_fifo(p);

        if (p->tx_words_remaining == 0) {
            DEBUG_LOG(&p->dbg, "transfer done\n");
            if (dif_is_serial(p)) {
                p->state = DIF_STATE_RX;
                bool is_phase_error = (
                    !dif_is_pbc_enabled(p) ||
                    (p->is_pbc_pair_completed && dif_is_pbc_selection_valid(p))
                );
                if (is_phase_error)
                    pmb887x_srb_ext_set_isr(&p->srb_err, DIFv2_ERRIRQSS_PHASE);
                dif_fifo_req(p);
                if (p->rx_words_remaining == 0 && p->rx_words_in_fifo == 0) {
                    p->state = DIF_STATE_NONE;
                    dif_update_gpio_state(p);
                }
            } else {
                dif_kernel_reset(p, DIF_STATE_NONE);
            }
        } else {
            dif_fifo_req(p);
        }
    } else if (p->state == DIF_STATE_RX) {
        dif_rx_from_bus(p);
        dif_fifo_req(p);
        if (p->rx_words_remaining == 0 && p->rx_words_in_fifo == 0) {
            DEBUG_LOG(&p->dbg, "transfer done\n");
            dif_kernel_reset(p, DIF_STATE_NONE);
        }
    }
}

static void dif_rx_refill(void *opaque) {
    dif_schedule(opaque);
}

static void dif_tx_bus_wake(void *opaque) {
    pmb887x_dif_t *p = opaque;

    if (!dif_tx_run_hidden_bursts(p))
        dif_schedule(p);
}

static uint32_t dif_tx_count_hidden_bursts(pmb887x_dif_t *p, uint32_t burst_stages) {
    bool is_streaming = p->state == DIF_STATE_TX || (p->state == DIF_STATE_NONE && dif_is_running(p));
    bool is_rx_idle = p->rx_words_in_fifo == 0 && !p->rx_fifo_req;
    bool is_plain_tx = !dif_is_serial(p) && !dif_is_pbc_enabled(p) && !(p->perreg & DIFv2_PERREG_INBAND);
    /*
     * The stream serves each burst request in the pass of the wake that raised it, so a TX interrupt the
     * request raises is cleared at the same guest time, as it is without deferring.
     */
    bool is_dma_only = (pmb887x_srb_get_dmae(&p->srb) & DIFv2_ISR_TXBREQ) != 0;

    if (!is_streaming)
        return 0;
    if (!is_rx_idle)
        return 0;
    if (!is_plain_tx)
        return 0;
    if (!is_dma_only)
        return 0;
    if (p->state != DIF_STATE_TX)
        return DMA_STREAM_READER_MAX_BURSTS;

    uint32_t words_per_entry = 4 / dif_get_tx_align(p);
    uint32_t queued_words = fifo32_num_used(&p->tx_fifo) * words_per_entry;
    uint32_t burst_words = burst_stages * words_per_entry;
    uint32_t tx_bursts = (p->tx_words_remaining - MIN(p->tx_words_remaining, queued_words)) / burst_words;
    if (tx_bursts <= DIF_TX_VISIBLE_END_BURSTS)
        return 0;
    return MIN(DMA_STREAM_READER_MAX_BURSTS, tx_bursts - DIF_TX_VISIBLE_END_BURSTS);
}

static int64_t dif_tx_reserve_horizon(pmb887x_dif_t *p, int64_t wake_ns, uint32_t burst_stages) {
    uint32_t bus_words_per_entry = (4 / dif_get_tx_align(p)) * MAX(dif_get_bsconf_word_count(p), 1);
    uint64_t burst_ps = (uint64_t) burst_stages * bus_words_per_entry * dif_get_bus_word_ps(p);
    uint32_t bursts = dif_tx_count_hidden_bursts(p, burst_stages);
    return dma_stream_reader_reserve_horizon(&p->tx_reader, wake_ns, burst_stages * sizeof(uint32_t), burst_ps, bursts);
}

static int64_t dif_tx_get_burst_wake_ns(pmb887x_dif_t *p, uint32_t burst_stages) {
    uint32_t retiring_stages = burst_stages - (FIFO_SIZE - dif_get_tx_fifo_level(p));
    if (p->tx_bus_count < retiring_stages)
        return -1;

    return DIV_ROUND_UP(p->tx_bus_end_ps[(p->tx_bus_first + retiring_stages - 1) % FIFO_SIZE], 1000);
}

/*
 * Runs the bursts the TX stream feeds the bus with up to the batch end of the timer pass, each at its own guest
 * time, as their bus wakes would run them one by one.
 */
static bool dif_tx_run_hidden_bursts(pmb887x_dif_t *p) {
    uint32_t burst_stages = dif_get_tx_burst_size(p) / (4 / dif_get_tx_align(p));
    int64_t wake_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t end_ns = MIN(qemu_clock_get_batch_end_ns(), dif_tx_reserve_horizon(p, wake_ns, burst_stages));
    DMAStream *stream = p->tx_reader.stream;
    DMAStreamState state;

    if (wake_ns >= end_ns || p->tx_fifo_req || p->in_schedule)
        return false;
    if (!stream->get_state(stream, &state))
        return false;

    QEMU_UNINITIALIZED uint8_t data[FIFO_SIZE * sizeof(uint32_t)];
    QEMU_UNINITIALIZED dif_tx_pass_t pass;
    hwaddr addr = state.dest_addr - memory_region_to_absolute_addr(&p->mmio, 0);
    uint32_t bursts = 0;
    dif_tx_pass_init(p, &pass);
    p->in_schedule = true;
    while (wake_ns >= 0 && wake_ns <= end_ns && dif_tx_count_hidden_bursts(p, burst_stages) != 0) {
        p->schedule_time_ps = wake_ns * 1000;
        p->has_schedule_time = true;
        if (!dif_has_tx_fifo_free(p, burst_stages)) {
            wake_ns = dif_tx_get_burst_wake_ns(p, burst_stages);
            continue;
        }

        stream->read_bursts(stream, data, 1);
        dif_tx_trace_block(p, addr, data, burst_stages, state.is_dest_increment);
        if (fifo32_is_empty(&p->tx_fifo)) {
            if (DIF_TX_PASS_MAX_BUS_WORDS - pass.parallel_word_count < burst_stages * DIF_TX_ENTRY_MAX_BUS_WORDS)
                dif_tx_pass_flush(p, &pass);
            if (!dif_tx_send_block(p, &pass, data, burst_stages))
                dif_tx_pass_finish(p, &pass);
        } else {
            dif_tx_pass_finish(p, &pass);
            dif_tx_push_words(p, data, burst_stages);
            dif_tx_from_fifo(p);
        }
        if (state.is_dest_increment)
            addr += burst_stages * sizeof(uint32_t);
        bursts++;
    }
    dif_tx_pass_finish(p, &pass);
    p->in_schedule = false;
    p->has_schedule_time = false;
    if (bursts == 0)
        return false;

    if (p->transfer_pending || wake_ns < 0)
        dif_schedule(p);
    else
        timer_mod_deferred_ns(p->tx_bus_timer, wake_ns, dif_tx_reserve_horizon(p, wake_ns, burst_stages));
    return true;
}

static void dif_update_mux(pmb887x_dif_t *p) {
    p->is_mux_stale = false;
    p->mux_select_mask = 0;
    p->mux_constant_bits = 0;
    p->is_mux_identity = true;

    for (uint32_t i = 0; i < 32; i++) {
        // DIF_BMREGx
        uint32_t bm_reg_index = i / 6;
        uint32_t bm_shift = i * 5 - (bm_reg_index * (5 * 6));
        if (bm_shift >= 15)
            bm_shift++;
        p->bit_mux[i] = (p->bmreg[bm_reg_index] >> bm_shift) & 0x1F;

        // DIF_BCSELx
        uint32_t bcsel_reg_index = i / 16;
        uint32_t bcsel_shift = i * 2 - (bcsel_reg_index * 32);
        p->bit_bcsel[i] = (p->bcsel[bcsel_reg_index] >> bcsel_shift) & 3;

        // DIF_BCREG
        p->bit_bcreg[i] = p->bcreg & (1 << i) ? 1 : 0;

        // DIF_INVERT_BIT
        p->bit_invert[i] = p->invert_bit & (1 << i) ? 1 : 0;

        if (p->bit_bcsel[i] == 0) {
            p->mux_select_mask |= 1U << i;
            if (p->bit_mux[i] != i)
                p->is_mux_identity = false;
        } else if (p->bit_bcsel[i] == 1) {
            p->mux_constant_bits |= (uint32_t) p->bit_bcreg[i] << i;
        }
    }

    uint32_t input_bit_outputs[32] = { 0 };
    for (uint32_t output_bit = 0; output_bit < 32; output_bit++)
        input_bit_outputs[p->bit_mux[output_bit]] |= 1U << output_bit;

    for (uint32_t lane = 0; lane < 4; lane++) {
        uint32_t *outputs = p->mux_byte_bits[lane];
        outputs[0] = 0;
        for (uint32_t byte = 1; byte < 256; byte++) {
            uint32_t lowest_bit = ctz32(byte);
            outputs[byte] = outputs[byte & (byte - 1)] | input_bit_outputs[lane * 8 + lowest_bit];
        }
    }

#if PMB887X_DIF_DUMP_BIT_MUX
    g_autoptr(GString) mux_str = g_string_new("");
    g_autoptr(GString) bcsel_str = g_string_new("");
    g_autoptr(GString) bc_str = g_string_new("");
    g_autoptr(GString) invert_str = g_string_new("");

    for (uint32_t i = 0; i < 32; i++) {
        g_string_append_printf(mux_str, " %3d", p->bit_mux[i]);
        g_string_append_printf(bcsel_str, " %3d", p->bit_bcsel[i]);
        g_string_append_printf(bc_str, " %3d", p->bit_bcreg[i]);
        g_string_append_printf(invert_str, " %3d", p->bit_invert[i]);
    }

    DEBUG_LOG(&p->dbg,
        "BMREGx = { %08X, %08X, %08X, %08X, %08X, %08X }\n",
        p->bmreg[0], p->bmreg[1], p->bmreg[2],
        p->bmreg[3],p->bmreg[4], p->bmreg[5]
    );
    DEBUG_LOG(&p->dbg,
        "BCSELx = { %08X, %08X }, BCREG = %08X, INVERT_BIT = %08X\n",
         p->bcsel[0], p->bcsel[1], p->bcreg, p->invert_bit
    );
    DEBUG_LOG(&p->dbg, "   MUX: %s\n", mux_str->str);
    DEBUG_LOG(&p->dbg, " BCSEL: %s\n", bcsel_str->str);
    DEBUG_LOG(&p->dbg, "    BC: %s\n", bc_str->str);
    DEBUG_LOG(&p->dbg, "INVERT: %s\n", invert_str->str);
#endif
}

static uint64_t dif_io_read(void *opaque, hwaddr haddr, unsigned size) {
    pmb887x_dif_t *p = opaque;

    uint64_t value = 0;
    switch (haddr) {
        case DIFv2_CLC:
            value = pmb887x_clc_get(&p->clc);
            break;

        case DIFv2_ID:
            value = 0xF043C000 | p->revision;
            break;

        case DIFv2_RUNCTRL:
            value = p->runctrl;
            break;

        case DIFv2_CON:
            value = p->con;
            break;

        case DIFv2_PERREG:
            value = p->perreg;
            break;

        case DIFv2_CSREG:
            value = p->csreg;
            break;

        case DIFv2_LCDTIM1:
        case DIFv2_LCDTIM2:
            value = p->lcdtim[(haddr - DIFv2_LCDTIM1) / 4];
            break;

        case DIFv2_STARTLCDRD:
            value = p->startlcdrd;
            break;

        case DIFv2_STAT:
            dif_retire_tx_bus(p);
            if (dif_is_running(p)) {
                bool is_busy = (
                    (p->state == DIF_STATE_TX && p->is_tx_started) ||
                    (p->state == DIF_STATE_RX && (p->startlcdrd & DIFv2_STARTLCDRD_STARTREAD) != 0) ||
                    dif_get_tx_fifo_level(p) > 0
                );
                value |= is_busy ? DIFv2_STAT_BSY : 0;
            }
            break;

        case DIFv2_COEFF_REG1:
        case DIFv2_COEFF_REG2:
        case DIFv2_COEFF_REG3:
        case DIFv2_OFFSET:
            value = p->coeff[(haddr - DIFv2_COEFF_REG1) / 4];
            break;

        case DIFv2_BMREG0:
        case DIFv2_BMREG1:
        case DIFv2_BMREG2:
        case DIFv2_BMREG3:
        case DIFv2_BMREG4:
        case DIFv2_BMREG5:
            value = p->bmreg[(haddr - DIFv2_BMREG0) / 4];
            break;

        case DIFv2_PBCCON:
            value = p->pbccon;
            break;

        case DIFv2_BCSEL0:
        case DIFv2_BCSEL1:
            value = p->bcsel[(haddr - DIFv2_BCSEL0) / 4];
            break;

        case DIFv2_BCREG:
            value = p->bcreg;
            break;

        case DIFv2_INVERT_BIT:
            value = p->invert_bit;
            break;

        case DIFv2_SYNC_CONFIG:
            value = p->sync_config;
            break;

        case DIFv2_SYNC_COUNT:
            value = p->sync_count;
            break;

        case DIFv2_BR:
            value = p->br;
            break;

        case DIFv2_FDIV:
            value = p->fdiv;
            break;

        case DIFv2_DEBUG:
            value = p->debug;
            break;

        case DIFv2_RXFIFO_CFG:
            value = p->rxfifo_cfg;
            break;

        case DIFv2_MRPS_CTRL:
            value = p->mrps_ctrl;
            break;

        case DIFv2_RPS_STAT:
            value = p->rx_packet_words;
            break;

        case DIFv2_RXFFS_STAT:
            value = fifo32_num_used(&p->rx_fifo);
            break;

        case DIFv2_TXFIFO_CFG:
            value = p->txfifo_cfg;
            break;

        case DIFv2_TPS_CTRL:
            value = p->tps_ctrl;
            break;

        case DIFv2_TXFFS_STAT:
            dif_retire_tx_bus(p);
            value = dif_get_tx_fifo_level(p);
            break;

        case DIFv2_ERRIRQSM:
            value = pmb887x_srb_ext_get_imsc(&p->srb_err);
            break;

        case DIFv2_ERRIRQSS:
            value = pmb887x_srb_ext_get_mis(&p->srb_err);
            break;

        case DIFv2_ERRIRQSC:
            value = 0;
            break;

        case DIFv2_RIS:
            value = pmb887x_srb_get_ris(&p->srb);
            break;

        case DIFv2_IMSC:
            value = pmb887x_srb_get_imsc(&p->srb);
            break;

        case DIFv2_MIS:
            value = pmb887x_srb_get_mis(&p->srb);
            break;

        case DIFv2_ICR:
        case DIFv2_ISR:
            value = 0;
            break;

        case DIFv2_DMAE:
            value = pmb887x_srb_get_dmae(&p->srb);
            break;

        case DIFv2_TXD ... (DIFv2_TXD + FIFO_IO_SIZE):
            value = 0;
            break;

        case DIFv2_RXD ... (DIFv2_RXD + FIFO_IO_SIZE):
            dif_fifo_read(p, &value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void dif_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    pmb887x_dif_t *p = opaque;

    switch (haddr) {
        case DIFv2_CLC:
            pmb887x_clc_set(&p->clc, value);
            break;

        case DIFv2_RUNCTRL:
            p->runctrl = value;
            if (!p->runctrl) {
                p->is_pbc_word_valid = false;
                p->tx_words_preloaded = 0;
            }
            if (!p->runctrl && (p->state == DIF_STATE_RX || p->state == DIF_STATE_TX)) {
                dif_kernel_reset(p, DIF_STATE_NONE);
                fifo32_reset(&p->tx_fifo);
                fifo32_reset(&p->tx_csreg_fifo);
                dif_reset_tx_bus(p);
                dif_reset_rx_fifo(p);
            }
            /* Without this a byte queued while stopped stays in the FIFO until the next
             * TXD write, and a RUNCTRL=0 during an RX transaction discards it above. */
            if (dif_is_running(p))
                dif_schedule(p);
            break;

        case DIFv2_CON:
            p->con = value;
            break;

        case DIFv2_PERREG:
            p->perreg = value;
            dif_update_gpio_state(p);
            break;

        case DIFv2_CSREG:
            p->csreg = value;
            dif_update_gpio_state(p);
            break;

        case DIFv2_LCDTIM1:
        case DIFv2_LCDTIM2:
            p->lcdtim[(haddr - DIFv2_LCDTIM1) / 4] = value;
            break;

        case DIFv2_STARTLCDRD: {
            bool is_read_stopped = (
                (p->startlcdrd & DIFv2_STARTLCDRD_STARTREAD) != 0 &&
                (value & DIFv2_STARTLCDRD_STARTREAD) == 0
            );
            p->startlcdrd = dif_is_running(p) ? value : (value & ~DIFv2_STARTLCDRD_STARTREAD);
            if (is_read_stopped && p->state == DIF_STATE_RX) {
                dif_kernel_reset(p, DIF_STATE_NONE);
                dif_reset_rx_fifo(p);
            } else if ((p->startlcdrd & DIFv2_STARTLCDRD_STARTREAD) != 0) {
                dif_start_rx(p);
            }
            break;
        }

        case DIFv2_COEFF_REG1:
        case DIFv2_COEFF_REG2:
        case DIFv2_COEFF_REG3:
        case DIFv2_OFFSET:
            p->coeff[(haddr - DIFv2_COEFF_REG1) / 4] = value;
            break;

        case DIFv2_BMREG0:
        case DIFv2_BMREG1:
        case DIFv2_BMREG2:
        case DIFv2_BMREG3:
        case DIFv2_BMREG4:
        case DIFv2_BMREG5:
            p->bmreg[(haddr - DIFv2_BMREG0) / 4] = value;
            p->is_mux_stale = true;
            break;

        case DIFv2_PBCCON:
            p->pbccon = value;
            break;

        case DIFv2_BCSEL0:
        case DIFv2_BCSEL1:
            p->bcsel[(haddr - DIFv2_BCSEL0) / 4] = value;
            p->is_mux_stale = true;
            break;

        case DIFv2_BCREG:
            p->bcreg = value;
            p->is_mux_stale = true;
            break;

        case DIFv2_INVERT_BIT:
            p->invert_bit = value;
            p->is_mux_stale = true;
            break;

        case DIFv2_SYNC_CONFIG:
            p->sync_config = value;
            break;

        case DIFv2_SYNC_COUNT:
            p->sync_count = value;
            break;

        case DIFv2_BR:
            p->br = value;
            break;

        case DIFv2_FDIV:
            p->fdiv = value;
            break;

        case DIFv2_DEBUG:
            p->debug = value;
            break;

        case DIFv2_RXFIFO_CFG:
            p->rxfifo_cfg = value;
            break;

        case DIFv2_MRPS_CTRL:
            p->mrps_ctrl = value;
            dif_start_rx(p);
            break;

        case DIFv2_TXFIFO_CFG:
            p->txfifo_cfg = value;
            break;

        case DIFv2_TPS_CTRL:
            p->tps_ctrl = value;
            dif_start_tx(p);
            break;

        case DIFv2_ERRIRQSM:
            pmb887x_srb_ext_set_imsc(&p->srb_err, value);
            break;

        case DIFv2_ERRIRQSC:
            pmb887x_srb_ext_set_icr(&p->srb_err, value);
            break;

        case DIFv2_IMSC:
            pmb887x_srb_set_imsc(&p->srb, value);
            break;

        case DIFv2_ICR:
            pmb887x_srb_set_icr(&p->srb, value);
            break;

        case DIFv2_ISR:
            pmb887x_srb_set_isr(&p->srb, value);
            break;

        case DIFv2_DMAE:
            pmb887x_srb_set_dmae(&p->srb, value);
            dif_trigger_dma(p);
            break;

        case DIFv2_TXD ... (DIFv2_TXD + FIFO_IO_SIZE):
            dif_fifo_write(p, value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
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

static void dif_handle_gpio_data_input(void *opaque, int id, int level) {
    // nothing
}

static void dif_handle_dmac_tx_clr(void *opaque, int id, int level) {
    pmb887x_dif_t *p = opaque;
    p->dmac_tx_clr = level;
    if (level == 1)
        pmb887x_srb_set_icr(&p->srb, DIFv2_ICR_TXSREQ | DIFv2_ICR_TXBREQ | DIFv2_ICR_TXLSREQ | DIFv2_ICR_TXLBREQ);
    dif_trigger_dma(p);
}

static void dif_handle_dmac_rx_clr(void *opaque, int id, int level) {
    pmb887x_dif_t *p = opaque;
    p->dmac_rx_clr = level;
    if (level == 1)
        pmb887x_srb_set_icr(&p->srb, DIFv2_ICR_RXSREQ | DIFv2_ICR_RXBREQ | DIFv2_ICR_RXLSREQ | DIFv2_ICR_RXLBREQ);
    dif_trigger_dma(p);
}

static int dif_irq_router(void *opaque, int event_id) {
    switch ((1 << event_id)) {
        case DIFv2_ISR_RXLSREQ:
        case DIFv2_ISR_RXSREQ:
        case DIFv2_ISR_RXLBREQ:
            return DIF_RX_SINGLE_IRQ;
        case DIFv2_ISR_RXBREQ:
            return DIF_RX_BURST_IRQ;
        case DIFv2_ISR_TXLSREQ:
        case DIFv2_ISR_TXSREQ:
        case DIFv2_ISR_TXLBREQ:
        case DIFv2_ISR_TXBREQ:
            return DIF_TX_IRQ;
        case DIFv2_ISR_ERR:
            return DIF_ERROR_IRQ;
        default:
            hw_error("Unknown event id: %d\n", event_id);
    }
    return 0;
}

static void dif_event_handler(void *opaque, uint32_t events, int level) {
    pmb887x_dif_t *p = opaque;
    if (level == 0 && (events & FIFO_ICR_MASK) != 0) {
        dif_fifo_clr_req(p, events);
        dif_schedule(p);
    }
    if ((events & pmb887x_srb_get_dmae(&p->srb)) != 0)
        dif_trigger_dma(p);
}

static void dif_reset(DeviceState *dev);

static void dif_handle_reset(void *opaque, int _line, int level) {
    if (level)
        dif_reset(DEVICE(opaque));
}

static void dif_stop_clock(pmb887x_dif_t *p) {
    if (p->tx_bus_stop_ps != 0)
        return;

    dif_retire_tx_bus(p);
    p->tx_bus_stop_ps = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) * 1000;
    timer_del(p->tx_bus_timer);
    pmb887x_clc_pause_timer(p->rx_refill_timer, &p->rx_refill_remaining_ns);
}

static void dif_start_clock(pmb887x_dif_t *p) {
    if (p->tx_bus_stop_ps != 0) {
        int64_t stopped_ps = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) * 1000 - p->tx_bus_stop_ps;
        for (uint32_t i = 0; i < p->tx_bus_count; i++)
            p->tx_bus_end_ps[(p->tx_bus_first + i) % FIFO_SIZE] += stopped_ps;
        p->tx_bus_free_ps += stopped_ps;
        p->tx_bus_stop_ps = 0;
    }
    pmb887x_clc_resume_timer(p->rx_refill_timer, &p->rx_refill_remaining_ns);
    if (dif_is_running(p))
        dif_schedule(p);
}

static void dif_clock_changed(void *opaque) {
    pmb887x_dif_t *p = opaque;

    if (pmb887x_clc_get_hz(&p->clc) == 0) {
        dif_stop_clock(p);
    } else {
        dif_start_clock(p);
    }
}

static void dif_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    pmb887x_dif_t *p = PMB887X_DIF(obj);
    pmb887x_clc_init(&p->clc, dev);
    pmb887x_clc_set_callback(&p->clc, dif_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-dif-v2", DIFv2_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->bus = ssi_create_bus(DEVICE(obj), TYPE_PMB887X_DIF);
    static const char *const ssi_lines[SSI_PARALLEL_PINS] = {
        [SSI_PARALLEL_PIN_WR] = "WR",
        [SSI_PARALLEL_PIN_RD] = "RD",
    };
    pin_group_add_bus(DEVICE(obj), "SSI", &ssi_parallel_pin_protocol, ssi_lines, BUS(p->bus));

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    // DMAC
    qdev_init_gpio_in_named(dev, dif_handle_dmac_tx_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_sreq, "DMAC_TX_SREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_breq, "DMAC_TX_BREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_lsreq, "DMAC_TX_LSREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_lbreq, "DMAC_TX_LBREQ", 1);

    qdev_init_gpio_in_named(dev, dif_handle_dmac_rx_clr, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_sreq, "DMAC_RX_SREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_breq, "DMAC_RX_BREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_lsreq, "DMAC_RX_LSREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_lbreq, "DMAC_RX_LBREQ", 1);

    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D0", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D1", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D2", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D3", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D4", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D5", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D6", 1);
    qdev_init_gpio_in_named(dev, dif_handle_gpio_data_input, "D7", 1);

    qdev_init_gpio_out_named(dev, &p->gpio_data[0], "D0", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[1], "D1", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[2], "D2", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[3], "D3", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[4], "D4", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[5], "D5", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[6], "D6", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_data[7], "D7", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cd, "CD", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_wr, "WR", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_rd, "RD", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cs[0], "CS1", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cs[1], "CS2", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_cs[2], "CS3", 1);
    qdev_init_gpio_in_named(dev, dif_handle_reset, "MODULE_RESET", 1);
}

static void dif_realize(DeviceState *dev, Error **errp) {
    pmb887x_dif_t *p = PMB887X_DIF(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_difv2_regs);
    pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    pmb887x_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));
    pmb887x_srb_set_irq_router(&p->srb, p, dif_irq_router);
    pmb887x_srb_set_event_handler(&p->srb, p, dif_event_handler);
    pmb887x_srb_ext_init(&p->srb_err, &p->srb, DIFv2_ISR_ERR);

    dif_update_gpio_state(p);

    fifo32_create(&p->tx_fifo, FIFO_SIZE);
    fifo32_create(&p->tx_csreg_fifo, FIFO_SIZE);
    fifo32_create(&p->rx_fifo, FIFO_SIZE);
    for (uint32_t i = 0; i < ARRAY_SIZE(p->bit_mux); i++) {
        uint32_t reg_index = i / 6;
        uint32_t shift = (i % 6) * 5;
        if (shift >= 15)
            shift++;
        p->bmreg[reg_index] |= (i << shift);
    }
    dif_update_mux(p);

    p->rx_refill_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, dif_rx_refill, p);
    p->tx_bus_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, dif_tx_bus_wake, p);
    dma_stream_reader_init(&p->tx_reader, &p->mmio, DIFv2_TXD, DIFv2_TXD + FIFO_IO_SIZE, sizeof(uint32_t));
}

static void dif_unrealize(DeviceState *dev) {
    pmb887x_dif_t *p = PMB887X_DIF(dev);

    timer_free(p->rx_refill_timer);
    timer_free(p->tx_bus_timer);
    dma_stream_reader_reset(&p->tx_reader);
}

static void dif_reset(DeviceState *dev) {
    pmb887x_dif_t *p = PMB887X_DIF(dev);

    timer_del(p->rx_refill_timer);
    p->rx_refill_remaining_ns = 0;
    dma_stream_reader_reset(&p->tx_reader);

    pmb887x_clc_set(&p->clc, MOD_CLC_DISR);
    pmb887x_srb_reset(&p->srb);
    pmb887x_srb_ext_reset(&p->srb_err);
    pmb887x_srb_ext_set_imsc(&p->srb_err, DIFv2_ERRIRQSM_RXFUFL | DIFv2_ERRIRQSM_RXFOFL |
        DIFv2_ERRIRQSM_TXFOFL | DIFv2_ERRIRQSM_PHASE);
    fifo32_reset(&p->tx_fifo);
    fifo32_reset(&p->tx_csreg_fifo);
    fifo32_reset(&p->rx_fifo);
    dif_reset_tx_bus(p);

    p->in_schedule = false;
    p->transfer_pending = false;
    p->tx_words_preloaded = 0;
    p->tx_csreg = 0;
    p->is_tx_csreg_active = false;
    p->rx_words_in_fifo = 0;
    p->pbc_word = 0;
    p->is_pbc_word_valid = false;
    p->is_pbc_pair_completed = false;

    p->con = 0;
    p->perreg = 0;
    p->csreg = 0;
    memset(p->lcdtim, 0, sizeof(p->lcdtim));
    p->runctrl = 0;
    p->startlcdrd = 0;
    memset(p->coeff, 0, sizeof(p->coeff));
    p->pbccon = 0;
    memset(p->bmreg, 0, sizeof(p->bmreg));
    memset(p->bcsel, 0, sizeof(p->bcsel));
    p->bcreg = 0;
    p->invert_bit = 0;
    p->sync_config = 0;
    p->sync_count = 0;
    p->br = 0;
    p->fdiv = 0;
    p->debug = 0;
    p->rxfifo_cfg = DIFv2_RXFIFO_CFG_RXBS_4_WORD;
    p->mrps_ctrl = 0;
    p->txfifo_cfg = DIFv2_TXFIFO_CFG_TXBS_8_WORD;
    p->tps_ctrl = 0;
    p->rx_packet_words = 0;
    p->rx_buffer = 0;
    p->rx_buffer_word_count = 0;
    p->dmac_tx_clr = 0;
    p->dmac_rx_clr = 0;

    for (uint32_t i = 0; i < ARRAY_SIZE(p->bit_mux); i++) {
        uint32_t reg_index = i / 6;
        uint32_t shift = (i % 6) * 5;
        if (shift >= 15)
            shift++;
        p->bmreg[reg_index] |= (i << shift);
    }
    dif_update_mux(p);

    p->state = DIF_STATE_NONE;
    p->tx_words_remaining = 0;
    p->rx_words_remaining = 0;
    p->tx_fifo_req = false;
    p->rx_fifo_req = false;
    p->is_tx_started = false;

    p->are_pins_driven = false;
    dif_update_gpio_state(p);
    p->are_dma_requests_driven = false;
    dif_trigger_dma(p);
}

static const Property dif_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_dif_t, revision, 0),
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
    .name           = TYPE_PMB887X_DIF,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_dif_t),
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
