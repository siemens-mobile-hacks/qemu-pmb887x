/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"
#include "hw/audio/i2s.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/dma/dma-stream-reader.h"
#include "hw/ssi/ssi-port.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_MCBSP "ti-mcbsp"
OBJECT_DECLARE_SIMPLE_TYPE(TiMcbsp, TI_MCBSP)

#define MCBSP_REGS (MCBSP_IO_SIZE / 2)
/* SPRU592E Figure 12-6: SRGR1.CLKGDV and SRGR2.CLKSM reset to 1. */
#define MCBSP_SRGR1_RESET 0x0001
#define MCBSP_SRGR2_RESET 0x2000
/* SPRU592E section 4.2: DRR, RBR and RSR hold three received words before one is lost. */
#define MCBSP_RX_WORDS 3
#define MCBSP_MAX_PHASES 2
#define MCBSP_NO_EVENT UINT64_MAX
#define MCBSP_I2S_WORDS 2
#define MCBSP_I2S_WORD_BITS 16
#define MCBSP_I2S_BATCH_FRAMES 64

enum McbspInterrupt {
    MCBSP_INTERRUPT_TX,
    MCBSP_INTERRUPT_RX,
    MCBSP_INTERRUPT_RX_OVERFLOW,
    MCBSP_INTERRUPTS,
};

enum McbspPin {
    MCBSP_PIN_CLKX,
    MCBSP_PIN_FSX,
    MCBSP_PIN_DX,
    MCBSP_PIN_CLKR,
    MCBSP_PIN_FSR,
    MCBSP_PIN_DR,
    MCBSP_PIN_CLKS,
    MCBSP_PINS,
};

static const char *const mcbsp_pin_names[MCBSP_PINS] = {
    [MCBSP_PIN_CLKX] = "CLKX",
    [MCBSP_PIN_FSX] = "FSX",
    [MCBSP_PIN_DX] = "DX",
    [MCBSP_PIN_CLKR] = "CLKR",
    [MCBSP_PIN_FSR] = "FSR",
    [MCBSP_PIN_DR] = "DR",
    [MCBSP_PIN_CLKS] = "CLKS",
};

typedef struct TiMcbspLine TiMcbspLine;

struct TiMcbspLine {
    TiMcbsp *mcbsp;
    enum McbspPin pin;
};

typedef struct McbspFormat McbspFormat;

/* The frame that XCR1 and XCR2, or RCR1 and RCR2 with the same layout, describe. */
struct McbspFormat {
    uint32_t words[MCBSP_MAX_PHASES];
    uint32_t word_bits[MCBSP_MAX_PHASES];
    uint32_t data_delay;
    bool is_sync_ignored;
};

typedef struct McbspShifter McbspShifter;

/* The transmitter or the receiver; its events are counted in CLKG cycles. */
struct McbspShifter {
    bool is_in_frame;
    uint32_t word;
    uint64_t word_end;
    bool is_framed_by_fsg;
    uint64_t next_frame;
};

struct TiMcbsp {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    Clock *clks;
    qemu_irq interrupts[MCBSP_INTERRUPTS];
    qemu_irq dma_tx;
    qemu_irq dma_rx;
    qemu_irq pins[MCBSP_PINS];
    TiMcbspLine inputs[MCBSP_PINS];

    uint16_t regs[MCBSP_REGS];
    uint8_t pin_levels;
    bool is_held_in_reset;

    QEMUTimer timer;
    uint64_t srg_hz;
    uint32_t srg_divider;
    int64_t epoch_ns;
    uint64_t epoch_cycle;

    McbspShifter tx;
    uint32_t xsr;
    bool is_xsr_waiting;
    bool is_dxr_loaded_in_reset;
    /* The last bits on DX; bit 0 ends at cycle dx_end. */
    uint64_t dx_bits;
    uint64_t dx_end;

    McbspShifter rx;
    uint32_t rx_words[MCBSP_RX_WORDS];
    uint32_t rx_count;

    I2STxBus *i2s;
    I2SFormat i2s_format;
    int16_t i2s_samples[MCBSP_I2S_BATCH_FRAMES * MCBSP_I2S_WORDS];
    uint32_t i2s_count;
    DMAStreamReader tx_reader;
    bool is_in_batch;

    SSIBus *spi;
    uint32_t spi_reply;
};

/* SPRU592E section 9.1: the transmitter pins are general-purpose I/O while XRST = 0 and XIOEN = 1. */
static bool mcbsp_is_tx_gpio(TiMcbsp *p) {
    return !(p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XRST) && (p->regs[MCBSP_PCR0 / 2] & MCBSP_PCR0_XIOEN);
}

/* SPRU592E section 9.1: the receiver pins are general-purpose I/O while RRST = 0 and RIOEN = 1. */
static bool mcbsp_is_rx_gpio(TiMcbsp *p) {
    return !(p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_RRST) && (p->regs[MCBSP_PCR0 / 2] & MCBSP_PCR0_RIOEN);
}

static int mcbsp_get_gpio_output(uint16_t pcr, uint16_t mode, uint16_t value) {
    if (!(pcr & mode))
        return PIN_NET_RELEASED;
    return !!(pcr & value);
}

/* SPRU592E Table 9-1: the output value of each general-purpose output pin and the bit that selects it. */
static void mcbsp_update_pins(TiMcbsp *p) {
    uint16_t pcr = p->regs[MCBSP_PCR0 / 2];
    int levels[MCBSP_PINS];

    for (int i = 0; i < MCBSP_PINS; i++)
        levels[i] = PIN_NET_RELEASED;
    if (mcbsp_is_tx_gpio(p)) {
        levels[MCBSP_PIN_CLKX] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_CLKXM, MCBSP_PCR0_CLKXP);
        levels[MCBSP_PIN_FSX] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_FSXM, MCBSP_PCR0_FSXP);
        levels[MCBSP_PIN_DX] = !!(pcr & MCBSP_PCR0_DXSTAT);
    }
    if (mcbsp_is_rx_gpio(p)) {
        levels[MCBSP_PIN_CLKR] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_CLKRM, MCBSP_PCR0_CLKRP);
        levels[MCBSP_PIN_FSR] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_FSRM, MCBSP_PCR0_FSRP);
    }
    for (int i = 0; i < MCBSP_PINS; i++)
        qemu_set_irq(p->pins[i], levels[i]);
}

static uint16_t mcbsp_read_pin_bit(TiMcbsp *p, uint16_t pcr, enum McbspPin pin, uint16_t bit) {
    return (pcr & ~bit) | (extract32(p->pin_levels, pin, 1) ? bit : 0);
}

/* SPRU592E Table 9-1: the input value of each general-purpose input pin and the bit it is read from. */
static uint16_t mcbsp_read_pcr(TiMcbsp *p) {
    uint16_t pcr = p->regs[MCBSP_PCR0 / 2];
    bool is_tx_gpio = mcbsp_is_tx_gpio(p);
    bool is_rx_gpio = mcbsp_is_rx_gpio(p);

    if (is_tx_gpio && !(pcr & MCBSP_PCR0_CLKXM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_CLKX, MCBSP_PCR0_CLKXP);
    if (is_tx_gpio && !(pcr & MCBSP_PCR0_FSXM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_FSX, MCBSP_PCR0_FSXP);
    if (is_rx_gpio && !(pcr & MCBSP_PCR0_CLKRM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_CLKR, MCBSP_PCR0_CLKRP);
    if (is_rx_gpio && !(pcr & MCBSP_PCR0_FSRM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_FSR, MCBSP_PCR0_FSRP);
    if (is_rx_gpio)
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_DR, MCBSP_PCR0_DRSTAT);
    if (is_tx_gpio && is_rx_gpio)
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_CLKS, MCBSP_PCR0_CLKSSTAT);
    return pcr;
}

static McbspFormat mcbsp_get_format(uint16_t control1, uint16_t control2) {
    /* SPRU592E Table 12-5: codes 6 and 7 are reserved. */
    static const uint8_t WORD_BITS[] = { 8, 12, 16, 20, 24, 32, 32, 32 };

    return (McbspFormat) {
        .words = {
            ((control1 & MCBSP_XCR1_XFRLEN1) >> MCBSP_XCR1_XFRLEN1_SHIFT) + 1,
            (control2 & MCBSP_XCR2_XPHASE) ? ((control2 & MCBSP_XCR2_XFRLEN2) >> MCBSP_XCR2_XFRLEN2_SHIFT) + 1 : 0,
        },
        .word_bits = {
            WORD_BITS[(control1 & MCBSP_XCR1_XWDLEN1) >> MCBSP_XCR1_XWDLEN1_SHIFT],
            WORD_BITS[(control2 & MCBSP_XCR2_XWDLEN2) >> MCBSP_XCR2_XWDLEN2_SHIFT],
        },
        .data_delay = control2 & MCBSP_XCR2_XDATDLY,
        .is_sync_ignored = control2 & MCBSP_XCR2_XFIG,
    };
}

static McbspFormat mcbsp_get_tx_format(TiMcbsp *p) {
    return mcbsp_get_format(p->regs[MCBSP_XCR1 / 2], p->regs[MCBSP_XCR2 / 2]);
}

static McbspFormat mcbsp_get_rx_format(TiMcbsp *p) {
    return mcbsp_get_format(p->regs[MCBSP_RCR1 / 2], p->regs[MCBSP_RCR2 / 2]);
}

static uint32_t mcbsp_get_word_bits(const McbspFormat *format, uint32_t word) {
    return format->word_bits[word < format->words[0] ? 0 : 1];
}

static bool mcbsp_is_last_word(const McbspFormat *format, uint32_t word) {
    return word + 1 >= format->words[0] + format->words[1];
}

static bool mcbsp_is_tx_running(TiMcbsp *p) {
    return p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XRST;
}

static bool mcbsp_is_rx_running(TiMcbsp *p) {
    return p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_RRST;
}

/* SPRU592E Tables 8-18 and 8-21: FSX and CLKX come from the port itself; nothing on the pins clocks the port. */
static bool mcbsp_is_tx_master(TiMcbsp *p) {
    uint16_t internal = MCBSP_PCR0_FSXM | MCBSP_PCR0_CLKXM;
    return (p->regs[MCBSP_PCR0 / 2] & internal) == internal;
}

static bool mcbsp_is_fsg_running(TiMcbsp *p) {
    uint16_t enables = MCBSP_SPCR2_GRST | MCBSP_SPCR2_FRST;
    return (p->regs[MCBSP_SPCR2 / 2] & enables) == enables;
}

static bool mcbsp_is_tx_framed_by_fsg(TiMcbsp *p) {
    return mcbsp_is_tx_master(p) && (p->regs[MCBSP_SRGR2 / 2] & MCBSP_SRGR2_FSGM);
}

/* SPRU592E section 7.5: digital loopback runs the receiver from DX, FSX and CLKX. */
static bool mcbsp_is_loopback(TiMcbsp *p) {
    return p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_DLB;
}

static bool mcbsp_is_clock_stop(TiMcbsp *p) {
    uint16_t mode = p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_CLKSTP;
    return mode == MCBSP_SPCR1_CLKSTP_NO_DELAY || mode == MCBSP_SPCR1_CLKSTP_HALF_CYCLE_DELAY;
}

/* SPRU592E sections 6.2 and 7.5: the clock stop mode and digital loopback run the receiver from FSX and CLKX. */
static bool mcbsp_is_rx_framed_by_tx(TiMcbsp *p) {
    return mcbsp_is_loopback(p) || mcbsp_is_clock_stop(p);
}

/* SPRU592E section 6.6: in the clock stop mode a port that drives CLKX is the SPI master. */
static bool mcbsp_has_spi_slave(TiMcbsp *p) {
    return mcbsp_is_clock_stop(p) && mcbsp_is_tx_master(p) && !QTAILQ_EMPTY(&BUS(p->spi)->children);
}

static bool mcbsp_is_rx_framed_by_fsg(TiMcbsp *p) {
    uint16_t internal = MCBSP_PCR0_FSRM | MCBSP_PCR0_CLKRM;

    if (mcbsp_is_rx_framed_by_tx(p))
        return mcbsp_is_tx_framed_by_fsg(p);
    return (p->regs[MCBSP_PCR0 / 2] & internal) == internal;
}

static uint32_t mcbsp_get_frame_period(TiMcbsp *p) {
    return (p->regs[MCBSP_SRGR2 / 2] & MCBSP_SRGR2_FPER) + 1;
}

static int64_t mcbsp_cycle_to_ns(TiMcbsp *p, uint64_t cycle) {
    uint64_t input_cycles = (cycle - p->epoch_cycle) * p->srg_divider;
    return p->epoch_ns + muldiv64_round_up(input_cycles, NANOSECONDS_PER_SECOND, p->srg_hz);
}

static uint64_t mcbsp_get_cycle(TiMcbsp *p) {
    if (!p->srg_hz)
        return p->epoch_cycle;
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->epoch_ns;
    return p->epoch_cycle + muldiv64(elapsed_ns, p->srg_hz, NANOSECONDS_PER_SECOND) / p->srg_divider;
}

static uint64_t mcbsp_get_next_event(TiMcbsp *p) {
    uint64_t cycle = MIN(p->tx.next_frame, p->rx.next_frame);

    if (p->tx.is_in_frame)
        cycle = MIN(cycle, p->tx.word_end);
    if (p->rx.is_in_frame)
        cycle = MIN(cycle, p->rx.word_end);
    return cycle;
}

/*
 * An I2S master whose words come from a DMA stream runs unseen by the CPU until the stream ends: neither the words nor
 * their requests interrupt it.
 */
static bool mcbsp_is_i2s_hidden(TiMcbsp *p) {
    uint32_t frame_bits = MCBSP_I2S_WORDS * MCBSP_I2S_WORD_BITS;

    if (p->mmio.ops != p->tipb.ops)
        return false;
    if (!p->i2s_format.sample_rate_hz || mcbsp_get_frame_period(p) < frame_bits)
        return false;
    if ((p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XINTM) != MCBSP_SPCR2_XINTM_XSYNCERR)
        return false;
    return !mcbsp_is_rx_running(p) &&
        (p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_RINTM) != MCBSP_SPCR1_RINTM_NEW_FRAME;
}

static int64_t mcbsp_reserve_horizon(TiMcbsp *p, int64_t wake_ns) {
    if (!mcbsp_is_i2s_hidden(p))
        return wake_ns;

    uint64_t word_input_cycles = (uint64_t) MCBSP_I2S_WORD_BITS * p->srg_divider;
    uint64_t word_ps = word_input_cycles * NANOSECONDS_PER_SECOND * 1000 / p->srg_hz;
    return dma_stream_reader_reserve_horizon(&p->tx_reader, wake_ns, sizeof(uint16_t), word_ps,
        DMA_STREAM_READER_MAX_BURSTS);
}

static void mcbsp_arm(TiMcbsp *p) {
    uint64_t cycle = mcbsp_get_next_event(p);

    if (cycle == MCBSP_NO_EVENT || !p->srg_hz) {
        timer_del(&p->timer);
        return;
    }
    int64_t wake_ns = mcbsp_cycle_to_ns(p, cycle);
    timer_mod_deferred_ns(&p->timer, wake_ns, mcbsp_reserve_horizon(p, wake_ns));
}

static void mcbsp_interrupt_tx(TiMcbsp *p, uint16_t mode) {
    if ((p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XINTM) == mode)
        qemu_irq_pulse(p->interrupts[MCBSP_INTERRUPT_TX]);
}

static void mcbsp_interrupt_rx(TiMcbsp *p, uint16_t mode) {
    if ((p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_RINTM) == mode)
        qemu_irq_pulse(p->interrupts[MCBSP_INTERRUPT_RX]);
}

/* SPRU592E Table 2-2: XRDY requests the next word from the DMA controller, RRDY offers it a received one. */
static void mcbsp_set_xrdy(TiMcbsp *p, bool is_ready) {
    p->regs[MCBSP_SPCR2 / 2] &= ~MCBSP_SPCR2_XRDY;
    if (is_ready) {
        p->regs[MCBSP_SPCR2 / 2] |= MCBSP_SPCR2_XRDY;
        mcbsp_interrupt_tx(p, MCBSP_SPCR2_XINTM_XRDY);
    }
    if (!p->is_in_batch)
        qemu_set_irq(p->dma_tx, is_ready);
}

static void mcbsp_set_rrdy(TiMcbsp *p, bool is_ready) {
    p->regs[MCBSP_SPCR1 / 2] &= ~MCBSP_SPCR1_RRDY;
    if (is_ready) {
        p->regs[MCBSP_SPCR1 / 2] |= MCBSP_SPCR1_RRDY;
        mcbsp_interrupt_rx(p, MCBSP_SPCR1_RINTM_RRDY);
    }
    qemu_set_irq(p->dma_rx, is_ready);
}

/* SPRU592E section 2.6: with FSGM = 0 the copy makes the port send a frame. */
static void mcbsp_load_xsr(TiMcbsp *p, uint64_t cycle) {
    p->xsr = (p->regs[MCBSP_DXR2 / 2] << 16) | p->regs[MCBSP_DXR1 / 2];
    p->is_xsr_waiting = true;
    p->regs[MCBSP_SPCR2 / 2] |= MCBSP_SPCR2_XEMPTY;
    if (mcbsp_is_tx_master(p) && !mcbsp_is_tx_framed_by_fsg(p) && !p->tx.is_in_frame) {
        p->tx.next_frame = cycle + 1 + mcbsp_get_tx_format(p).data_delay;
        if (mcbsp_is_rx_framed_by_tx(p))
            p->rx.next_frame = cycle + 1 + mcbsp_get_rx_format(p).data_delay;
    }
    mcbsp_set_xrdy(p, true);
}

static void mcbsp_write_dxr1(TiMcbsp *p, uint16_t value) {
    p->regs[MCBSP_DXR1 / 2] = value;
    if (!mcbsp_is_tx_running(p)) {
        p->is_dxr_loaded_in_reset = true;
        return;
    }
    mcbsp_set_xrdy(p, false);
    if (!p->is_xsr_waiting && !p->tx.is_in_frame) {
        mcbsp_load_xsr(p, mcbsp_get_cycle(p));
        mcbsp_arm(p);
    }
}

/* The bits that DX carried up to a cycle, the last one in bit 0. */
static uint64_t mcbsp_get_dx_bits(TiMcbsp *p, uint64_t cycle) {
    uint64_t distance = cycle > p->dx_end ? cycle - p->dx_end : p->dx_end - cycle;

    if (distance >= 64)
        return 0;
    return cycle > p->dx_end ? p->dx_bits << distance : p->dx_bits >> distance;
}

/* SPRU592E section 4.5: without a new word in DXR the transmitter repeats the old one. */
static void mcbsp_start_tx_word(TiMcbsp *p, const McbspFormat *format, uint64_t cycle) {
    uint32_t bits = mcbsp_get_word_bits(format, p->tx.word);

    p->is_xsr_waiting = false;
    p->tx.word_end = cycle + bits;
    p->dx_bits = (mcbsp_get_dx_bits(p, cycle) << bits) | extract32(p->xsr, 0, bits);
    p->dx_end = p->tx.word_end;
}

static void mcbsp_flush_i2s(TiMcbsp *p) {
    if (p->i2s_count >= MCBSP_I2S_WORDS)
        i2s_tx_write(p->i2s, p->i2s_samples, p->i2s_count / MCBSP_I2S_WORDS);
    p->i2s_count = 0;
}

/* Every sample pair starts with the first word of a frame, also when the port joins the bus inside a frame. */
static void mcbsp_send_i2s_word(TiMcbsp *p) {
    if (!p->i2s_format.sample_rate_hz || p->i2s_count % MCBSP_I2S_WORDS != p->tx.word)
        return;
    p->i2s_samples[p->i2s_count++] = p->xsr;
    if (p->i2s_count == ARRAY_SIZE(p->i2s_samples))
        mcbsp_flush_i2s(p);
}

/* The port is an I2S master while it sends frames of two 16-bit words at the rate of the sample rate generator. */
static void mcbsp_update_i2s(TiMcbsp *p) {
    McbspFormat tx = mcbsp_get_tx_format(p);
    bool is_stereo = tx.words[0] == MCBSP_I2S_WORDS && !tx.words[1] && tx.word_bits[0] == MCBSP_I2S_WORD_BITS;
    bool is_active = mcbsp_is_tx_running(p) && p->srg_hz && p->tx.is_framed_by_fsg;
    I2SFormat format = { 0 };

    if (is_active && is_stereo) {
        uint64_t frame_cycles = (uint64_t) p->srg_divider * mcbsp_get_frame_period(p);

        format = (I2SFormat) {
            .sample_rate_hz = (p->srg_hz + frame_cycles / 2) / frame_cycles,
            .channels = MCBSP_I2S_WORDS,
            .data_delay = tx.data_delay,
        };
    }
    if (i2s_format_is_equal(&p->i2s_format, &format))
        return;
    mcbsp_flush_i2s(p);
    p->i2s_format = format;
    i2s_tx_configure(p->i2s, &format);
}

static void mcbsp_finish_tx_word(TiMcbsp *p, uint64_t cycle) {
    McbspFormat format = mcbsp_get_tx_format(p);
    bool is_frame_end = mcbsp_is_last_word(&format, p->tx.word);

    mcbsp_send_i2s_word(p);
    if (mcbsp_has_spi_slave(p))
        p->spi_reply = ssi_transfer(p->spi, extract32(p->xsr, 0, mcbsp_get_word_bits(&format, p->tx.word)));
    p->tx.is_in_frame = !is_frame_end;
    p->tx.word++;
    if (p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XRDY) {
        p->regs[MCBSP_SPCR2 / 2] &= ~MCBSP_SPCR2_XEMPTY;
    } else {
        mcbsp_load_xsr(p, cycle);
    }
    if (!is_frame_end)
        mcbsp_start_tx_word(p, &format, cycle);
}

/* SPRU592E Table 7-16 and Table 7-17 */
static uint32_t mcbsp_justify(TiMcbsp *p, uint32_t value, uint32_t bits) {
    uint32_t register_bits = bits > 16 ? 32 : 16;

    switch (p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_RJUST) {
        case MCBSP_SPCR1_RJUST_RIGHT_SIGN:
            return sextract32(value, 0, bits);
        case MCBSP_SPCR1_RJUST_LEFT_ZERO:
            return value << (register_bits - bits);
        default:
            return value;
    }
}

/* SPRU592E section 4.2: a word that finds DRR, RBR and RSR full replaces the one in RSR. */
static void mcbsp_receive_word(TiMcbsp *p, uint32_t value) {
    if (p->rx_count == MCBSP_RX_WORDS) {
        p->rx_words[MCBSP_RX_WORDS - 1] = value;
        return;
    }
    p->rx_words[p->rx_count++] = value;
    if (p->rx_count == 1)
        mcbsp_set_rrdy(p, true);
    if (p->rx_count == MCBSP_RX_WORDS) {
        p->regs[MCBSP_SPCR1 / 2] |= MCBSP_SPCR1_RFULL;
        qemu_irq_pulse(p->interrupts[MCBSP_INTERRUPT_RX_OVERFLOW]);
    }
}

static uint16_t mcbsp_read_drr1(TiMcbsp *p) {
    uint16_t value = p->rx_words[0];

    if (!p->rx_count)
        return value;
    p->rx_count--;
    p->regs[MCBSP_SPCR1 / 2] &= ~MCBSP_SPCR1_RFULL;
    mcbsp_set_rrdy(p, false);
    if (p->rx_count) {
        memmove(&p->rx_words[0], &p->rx_words[1], p->rx_count * sizeof(p->rx_words[0]));
        mcbsp_set_rrdy(p, true);
    }
    return value;
}

static void mcbsp_finish_rx_word(TiMcbsp *p, uint64_t cycle) {
    McbspFormat format = mcbsp_get_rx_format(p);
    uint32_t bits = mcbsp_get_word_bits(&format, p->rx.word);
    uint64_t line = extract32(p->pin_levels, MCBSP_PIN_DR, 1) ? UINT64_MAX : 0;

    if (mcbsp_is_loopback(p)) {
        line = mcbsp_get_dx_bits(p, cycle);
    } else if (mcbsp_has_spi_slave(p)) {
        line = p->spi_reply;
    }
    if (mcbsp_is_last_word(&format, p->rx.word)) {
        p->rx.is_in_frame = false;
    } else {
        p->rx.word++;
        p->rx.word_end = cycle + mcbsp_get_word_bits(&format, p->rx.word);
    }
    mcbsp_receive_word(p, mcbsp_justify(p, extract64(line, 0, bits), bits));
}

/* SPRU592E section 4.3: a frame sync inside a frame is an error that starts the frame again, unless RFIG = 1. */
static void mcbsp_start_rx_frame(TiMcbsp *p, uint64_t cycle) {
    McbspFormat format = mcbsp_get_rx_format(p);

    mcbsp_interrupt_rx(p, MCBSP_SPCR1_RINTM_NEW_FRAME);
    if (!mcbsp_is_rx_running(p) || (p->rx.is_in_frame && format.is_sync_ignored))
        return;
    if (p->rx.is_in_frame) {
        p->regs[MCBSP_SPCR1 / 2] |= MCBSP_SPCR1_RSYNCERR;
        mcbsp_interrupt_rx(p, MCBSP_SPCR1_RINTM_RSYNCERR);
    }
    p->rx.is_in_frame = true;
    p->rx.word = 0;
    p->rx.word_end = cycle + mcbsp_get_word_bits(&format, 0);
}

/* SPRU592E section 4.6: the same for the transmitter, which sends the interrupted word again. */
static void mcbsp_start_tx_frame(TiMcbsp *p, uint64_t cycle) {
    McbspFormat format = mcbsp_get_tx_format(p);

    mcbsp_interrupt_tx(p, MCBSP_SPCR2_XINTM_NEW_FRAME);
    if (!mcbsp_is_tx_running(p) || (p->tx.is_in_frame && format.is_sync_ignored))
        return;
    if (p->tx.is_in_frame) {
        p->regs[MCBSP_SPCR2 / 2] |= MCBSP_SPCR2_XSYNCERR;
        mcbsp_interrupt_tx(p, MCBSP_SPCR2_XINTM_XSYNCERR);
    }
    p->tx.is_in_frame = true;
    p->tx.word = 0;
    mcbsp_start_tx_word(p, &format, cycle);
}

/* The words that end at a cycle leave the shifters before the frame that starts at it. */
static void mcbsp_handle_event(TiMcbsp *p, uint64_t cycle) {
    if (p->tx.is_in_frame && p->tx.word_end == cycle)
        mcbsp_finish_tx_word(p, cycle);
    if (p->rx.is_in_frame && p->rx.word_end == cycle)
        mcbsp_finish_rx_word(p, cycle);
    if (p->tx.next_frame == cycle) {
        p->tx.next_frame = p->tx.is_framed_by_fsg ? cycle + mcbsp_get_frame_period(p) : MCBSP_NO_EVENT;
        mcbsp_start_tx_frame(p, cycle);
    }
    if (p->rx.next_frame == cycle) {
        p->rx.next_frame = p->rx.is_framed_by_fsg ? cycle + mcbsp_get_frame_period(p) : MCBSP_NO_EVENT;
        mcbsp_start_rx_frame(p, cycle);
    }
}

static void mcbsp_trace_dma_write(TiMcbsp *p, uint16_t value) {
    DEBUG_IO_ACCESS(&p->dbg, memory_region_to_absolute_addr(&p->mmio, MCBSP_DXR1), MCBSP_DXR1, sizeof(value), value,
        true, false, 0, 0);
}

static void mcbsp_take_stream_word(TiMcbsp *p) {
    uint8_t data[sizeof(uint16_t)];

    p->tx_reader.stream->read_bursts(p->tx_reader.stream, data, 1);
    mcbsp_trace_dma_write(p, lduw_le_p(data));
    mcbsp_write_dxr1(p, lduw_le_p(data));
}

/*
 * Runs the events before the end of the timer pass in one go. A request is served in place when the event after it is
 * in the pass too: the DMA controller answers before that. The event that hands samples to the I2S bus waits for its
 * own guest time.
 */
static bool mcbsp_run_batch(TiMcbsp *p, uint64_t cycle) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t end_ns = MIN(qemu_clock_get_batch_end_ns(), mcbsp_reserve_horizon(p, now_ns));
    bool is_dxr_full = !(p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XRDY);
    uint32_t frame_period = mcbsp_get_frame_period(p);

    if (end_ns <= now_ns || !is_dxr_full)
        return false;

    uint64_t end_cycle = cycle + muldiv64(end_ns - now_ns, p->srg_hz, NANOSECONDS_PER_SECOND) / p->srg_divider;
    bool has_run = false;
    p->is_in_batch = true;
    while (cycle + frame_period <= end_cycle && p->i2s_count + 1 < ARRAY_SIZE(p->i2s_samples)) {
        mcbsp_handle_event(p, cycle);
        if (p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XRDY)
            mcbsp_take_stream_word(p);
        cycle = mcbsp_get_next_event(p);
        has_run = true;
    }
    p->is_in_batch = false;
    return has_run;
}

static void mcbsp_handle_timer(void *opaque) {
    TiMcbsp *p = opaque;
    uint64_t cycle = mcbsp_get_next_event(p);

    if (!mcbsp_run_batch(p, cycle))
        mcbsp_handle_event(p, cycle);
    mcbsp_arm(p);
}

/* SPRU592E section 3.5: SCLKME = 1 takes the clock from the CLKR or CLKX pin, which nothing drives. */
static uint64_t mcbsp_get_srg_input_hz(TiMcbsp *p) {
    if (!(p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_GRST) || (p->regs[MCBSP_PCR0 / 2] & MCBSP_PCR0_SCLKME))
        return 0;
    return clock_get_hz((p->regs[MCBSP_SRGR2 / 2] & MCBSP_SRGR2_CLKSM) ? p->clk : p->clks);
}

static void mcbsp_update_srg_clock(TiMcbsp *p) {
    uint64_t hz = mcbsp_get_srg_input_hz(p);
    uint32_t divider = (p->regs[MCBSP_SRGR1 / 2] & MCBSP_SRGR1_CLKGDV) + 1;

    if (p->srg_hz == hz && p->srg_divider == divider)
        return;
    /* An event that is due but not handled yet stays ahead of the new epoch. */
    p->epoch_cycle = MIN(mcbsp_get_cycle(p), mcbsp_get_next_event(p));
    p->epoch_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->srg_hz = hz;
    p->srg_divider = divider;
    DEBUG_LOG(&p->dbg, "CLKG %"PRIu64" / %u Hz\n", hz, divider);
}

/* SPRU592E section 3.5: the first FSG pulse comes FPER + 1 cycles after FRST = 1. */
static void mcbsp_set_framed_by_fsg(TiMcbsp *p, McbspShifter *shifter, bool is_framed, uint32_t data_delay) {
    if (shifter->is_framed_by_fsg == is_framed)
        return;
    shifter->is_framed_by_fsg = is_framed;
    shifter->next_frame = MCBSP_NO_EVENT;
    if (is_framed)
        shifter->next_frame = mcbsp_get_cycle(p) + mcbsp_get_frame_period(p) + data_delay;
}

static void mcbsp_update_fsg(TiMcbsp *p) {
    bool is_running = mcbsp_is_fsg_running(p);

    mcbsp_set_framed_by_fsg(p, &p->tx, is_running && mcbsp_is_tx_framed_by_fsg(p),
        mcbsp_get_tx_format(p).data_delay);
    mcbsp_set_framed_by_fsg(p, &p->rx, is_running && mcbsp_is_rx_framed_by_fsg(p),
        mcbsp_get_rx_format(p).data_delay);
}

static void mcbsp_update_serial(TiMcbsp *p) {
    mcbsp_update_srg_clock(p);
    mcbsp_update_fsg(p);
    mcbsp_update_i2s(p);
    mcbsp_arm(p);
}

static void mcbsp_handle_clock(void *opaque, ClockEvent _event) {
    qemu_clock_revoke_deferred_cb(NULL);
    mcbsp_update_serial(opaque);
}

static void mcbsp_stop_tx(TiMcbsp *p) {
    p->tx.is_in_frame = false;
    if (!p->tx.is_framed_by_fsg)
        p->tx.next_frame = MCBSP_NO_EVENT;
    if (!p->rx.is_framed_by_fsg)
        p->rx.next_frame = MCBSP_NO_EVENT;
    p->is_xsr_waiting = false;
    p->xsr = 0;
    p->regs[MCBSP_SPCR2 / 2] &= ~(MCBSP_SPCR2_XEMPTY | MCBSP_SPCR2_XSYNCERR);
    dma_stream_reader_reset(&p->tx_reader);
    mcbsp_set_xrdy(p, false);
}

static void mcbsp_stop_rx(TiMcbsp *p) {
    p->rx.is_in_frame = false;
    p->rx_count = 0;
    p->regs[MCBSP_SPCR1 / 2] &= ~(MCBSP_SPCR1_RFULL | MCBSP_SPCR1_RSYNCERR);
    mcbsp_set_rrdy(p, false);
}

/*
 * SPRU592E section 4.5: the transmitter leaves its reset ready and empty. The document does not tell what becomes of a
 * word that DXR1 got in the reset. The Symbian sound driver of the Siemens SX1 needs it to be sent first: a DMA request
 * left from the previous stream (SPRZ016F SYS_DMA_2) writes one before XRST. Not measured.
 */
static void mcbsp_start_tx(TiMcbsp *p) {
    if (p->is_dxr_loaded_in_reset) {
        p->is_dxr_loaded_in_reset = false;
        mcbsp_load_xsr(p, mcbsp_get_cycle(p));
    } else {
        mcbsp_set_xrdy(p, true);
    }
}

static void mcbsp_write_spcr2(TiMcbsp *p, uint16_t value) {
    uint16_t status = MCBSP_SPCR2_XRDY | MCBSP_SPCR2_XEMPTY;
    uint16_t old = p->regs[MCBSP_SPCR2 / 2];

    p->regs[MCBSP_SPCR2 / 2] = (value & ~status) | (old & status);
    if ((old ^ value) & MCBSP_SPCR2_XRST) {
        if (value & MCBSP_SPCR2_XRST) {
            mcbsp_start_tx(p);
        } else {
            mcbsp_stop_tx(p);
        }
    }
    mcbsp_update_pins(p);
    mcbsp_update_serial(p);
}

static void mcbsp_write_spcr1(TiMcbsp *p, uint16_t value) {
    uint16_t status = MCBSP_SPCR1_RRDY | MCBSP_SPCR1_RFULL;
    uint16_t old = p->regs[MCBSP_SPCR1 / 2];

    p->regs[MCBSP_SPCR1 / 2] = (value & ~status) | (old & status);
    if (!(value & MCBSP_SPCR1_RRST))
        mcbsp_stop_rx(p);
    mcbsp_update_pins(p);
    mcbsp_update_serial(p);
}

static uint64_t mcbsp_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiMcbsp *p = opaque;

    switch (addr) {
        case MCBSP_DRR2:
            return p->rx_words[0] >> 16;
        case MCBSP_DRR1:
            return mcbsp_read_drr1(p);
        case MCBSP_PCR0:
            return mcbsp_read_pcr(p);
        default:
            return p->regs[addr / 2];
    }
}

static void mcbsp_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiMcbsp *p = opaque;

    if (p->is_held_in_reset)
        return;
    switch (addr) {
        case MCBSP_DRR2:
        case MCBSP_DRR1:
            break;
        case MCBSP_DXR1:
            mcbsp_write_dxr1(p, value);
            break;
        case MCBSP_SPCR2:
            mcbsp_write_spcr2(p, value);
            break;
        case MCBSP_SPCR1:
            mcbsp_write_spcr1(p, value);
            break;
        case MCBSP_PCR0:
            p->regs[addr / 2] = value;
            mcbsp_update_pins(p);
            mcbsp_update_serial(p);
            break;
        case MCBSP_XCR2:
        case MCBSP_XCR1:
        case MCBSP_SRGR2:
        case MCBSP_SRGR1:
            p->regs[addr / 2] = value;
            mcbsp_update_serial(p);
            break;
        default:
            p->regs[addr / 2] = value;
            break;
    }
}

static const MemoryRegionOps mcbsp_io_ops = {
    .read = mcbsp_io_read,
    .write = mcbsp_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static bool mcbsp_dma_write_block(
    DMASink *sink,
    MemoryRegion *mr,
    hwaddr addr,
    const uint8_t *data,
    uint32_t width,
    uint32_t count,
    bool _is_increment,
    DMAStream *stream
) {
    TiMcbsp *p = TI_MCBSP(sink);

    if (mr != &p->mmio || mr->ops != p->tipb.ops || p->is_held_in_reset)
        return false;
    if (addr != MCBSP_DXR1 || width != sizeof(uint16_t) || count != 1)
        return false;

    mcbsp_trace_dma_write(p, lduw_le_p(data));
    dma_stream_reader_set_stream(&p->tx_reader, stream);
    mcbsp_write_dxr1(p, lduw_le_p(data));
    return true;
}

static void mcbsp_handle_pin(void *opaque, int _n, int level) {
    TiMcbspLine *line = opaque;
    TiMcbsp *p = line->mcbsp;

    p->pin_levels = deposit32(p->pin_levels, line->pin, 1, level == 1);
}

/* SPRU592E Figure 12-6 and chapter 12: every other register resets to 0. */
static void mcbsp_reset(TiMcbsp *p) {
    memset(p->regs, 0, sizeof(p->regs));
    p->regs[MCBSP_SRGR1 / 2] = MCBSP_SRGR1_RESET;
    p->regs[MCBSP_SRGR2 / 2] = MCBSP_SRGR2_RESET;
    memset(p->rx_words, 0, sizeof(p->rx_words));
    p->tx.is_framed_by_fsg = false;
    p->rx.is_framed_by_fsg = false;
    p->tx.next_frame = MCBSP_NO_EVENT;
    p->rx.next_frame = MCBSP_NO_EVENT;
    p->is_dxr_loaded_in_reset = false;
    mcbsp_stop_tx(p);
    mcbsp_stop_rx(p);
    mcbsp_update_pins(p);
    mcbsp_update_serial(p);
}

/* SPRU678A Tables 14 and 22: MPUPER_nRST or DSPPER_nRST resets the module. */
static void mcbsp_handle_nreset(void *opaque, int _n, int level) {
    TiMcbsp *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        mcbsp_reset(p);
}

static void mcbsp_init(Object *obj) {
    TiMcbsp *p = TI_MCBSP(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &mcbsp_io_ops, p, TYPE_TI_MCBSP, MCBSP_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    p->clk = qdev_init_clock_in(dev, "clk", mcbsp_handle_clock, p, ClockUpdate);
    p->clks = qdev_init_clock_in(dev, "CLKS", mcbsp_handle_clock, p, ClockUpdate);
    timer_init_ns(&p->timer, QEMU_CLOCK_VIRTUAL, mcbsp_handle_timer, p);
    dma_stream_reader_init(&p->tx_reader, &p->mmio, MCBSP_DXR1, MCBSP_DXR1 + 1, sizeof(uint16_t));
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < MCBSP_INTERRUPTS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->interrupts[i]);
    for (int i = 0; i < MCBSP_PINS; i++) {
        p->inputs[i] = (TiMcbspLine) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, mcbsp_handle_pin, &p->inputs[i], mcbsp_pin_names[i], 1);
        qdev_init_gpio_out_named(dev, &p->pins[i], mcbsp_pin_names[i], 1);
    }
    qdev_init_gpio_in_named(dev, mcbsp_handle_nreset, "NRESET", 1);
    qdev_init_gpio_out_named(dev, &p->dma_tx, "DMA_TX", 1);
    qdev_init_gpio_out_named(dev, &p->dma_rx, "DMA_RX", 1);

    const char *i2s_lines[I2S_PINS] = { [I2S_PIN_DATA_OUT] = "DX" };
    p->i2s = i2s_tx_bus_init(dev, "I2S_TX");
    pin_group_add_bus(dev, "I2S_TX", &i2s_pin_protocol, i2s_lines, BUS(p->i2s));

    const char *spi_lines[SSI_SERIAL_PINS] = {
        [SSI_SERIAL_PIN_SCLK] = "CLKX",
        [SSI_SERIAL_PIN_MTSR] = "DX",
        [SSI_SERIAL_PIN_MRST] = "DR",
    };
    p->spi = ssi_create_bus(dev, "SPI");
    pin_group_add_bus(dev, "SPI", &ssi_serial_pin_protocol, spi_lines, BUS(p->spi));
}

static void mcbsp_realize(DeviceState *dev, Error **_errp) {
    TiMcbsp *p = TI_MCBSP(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_mcbsp_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void mcbsp_reset_hold(Object *obj, ResetType _type) {
    mcbsp_reset(TI_MCBSP(obj));
}

static void mcbsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = mcbsp_realize;
    RESETTABLE_CLASS(klass)->phases.hold = mcbsp_reset_hold;
    DMA_SINK_CLASS(klass)->write_block = mcbsp_dma_write_block;
}

static const TypeInfo mcbsp_types[] = {
    {
        .name = TYPE_TI_MCBSP,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiMcbsp),
        .instance_init = mcbsp_init,
        .class_init = mcbsp_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_DMA_SINK },
            { },
        },
    },
};

DEFINE_TYPES(mcbsp_types)
