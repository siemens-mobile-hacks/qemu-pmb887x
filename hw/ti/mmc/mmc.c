/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/sd/sd.h"
#include "hw/sd/sd-slot.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_MMC "ti-mmc"
OBJECT_DECLARE_SIMPLE_TYPE(TiMmc, TI_MMC)

#define TYPE_TI_MMC_BUS "ti-mmc-bus"

/* SPRU680 section 1.7.8: the FIFO holds thirty-two 16-bit words. */
#define MMC_FIFO_WORDS 32
#define MMC_RESPONSE_WORDS 8
/* SPRU680 section 1.7.1: the initialization stream holds CMD high for 80 clocks. */
#define MMC_INIT_CYCLES 80
/* MMCA System Specification 3.31 section 4.12: frame lengths and the shortest card timings. */
#define MMC_COMMAND_BITS 48
#define MMC_SHORT_RESPONSE_BITS 48
#define MMC_LONG_RESPONSE_BITS 136
#define MMC_NCR_CYCLES 2
#define MMC_NAC_CYCLES 2
#define MMC_NWR_CYCLES 2
#define MMC_START_BIT_CYCLES 1
#define MMC_BLOCK_CRC_END_BITS 17
#define MMC_CRC_STATUS_CYCLES 8
/* SPRZ016F MMC_12: the 4-wire SD mode moves data no faster than the 1-wire mode, 8 clocks per byte. */
#define MMC_BYTE_CYCLES 8
#define MMC_WORD_BYTES 2
/* SPRU680 Table 15: DTO_PS_En multiplies the data time-out by 1024. */
#define MMC_DTO_PRESCALER 1024
/* SPRU680 Table 11: the card status bits of R1 and R6 responses that signal an error. */
#define MMC_R1_ERRORS (MAKE_64BIT_MASK(26, 6) | MAKE_64BIT_MASK(16, 9))
#define MMC_R1_ERROR_BIT3 BIT(3)
#define MMC_R6_ERRORS (MAKE_64BIT_MASK(13, 3) | BIT(3))
/* SPRU680 section 1.7.11: AF_Level resets to 0x1F. */
#define MMC_BUF_RESET MMC_BUF_AF_Level
/* SPRU680 section 1.7.4: an OCR with bit 31 low reports a card still powering up. */
#define MMC_OCR_POWER_UP_DONE BIT(31)

enum MmcResponse {
    MMC_RESPONSE_NONE,
    MMC_RESPONSE_R1,
    MMC_RESPONSE_R2,
    MMC_RESPONSE_R3,
    MMC_RESPONSE_R4,
    MMC_RESPONSE_R5,
    MMC_RESPONSE_R6,
};

enum MmcCommandState {
    MMC_CMD_IDLE,
    MMC_CMD_SEND,
    MMC_CMD_WAIT,
    MMC_CMD_RECEIVE,
};

enum MmcDataState {
    MMC_DATA_IDLE,
    MMC_DATA_WAIT_READ,
    MMC_DATA_READ,
    MMC_DATA_READ_CRC,
    MMC_DATA_WAIT_WRITE,
    MMC_DATA_WRITE,
    MMC_DATA_WRITE_CRC,
    MMC_DATA_BUSY,
};

struct TiMmc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    SDBus card_bus;
    qemu_irq irq;
    qemu_irq dma_tx;
    qemu_irq dma_rx;
    qemu_irq pins[SD_SIGNALS];
    bool is_held_in_reset;

    uint16_t cmd;
    uint32_t arg;
    uint16_t con;
    uint16_t stat;
    uint16_t ie;
    uint16_t cto;
    uint16_t dto;
    uint16_t blen;
    uint16_t nblk;
    uint16_t buf;
    uint16_t sdio;
    uint16_t rsp[MMC_RESPONSE_WORDS];
    uint32_t card_clock_hz;

    enum MmcCommandState cmd_state;
    QEMUTimer cmd_timer;
    int64_t cmd_start_ns;
    uint64_t cmd_cycles;
    bool is_cmd_timed;
    uint8_t card_response[16];
    size_t card_response_size;
    bool is_busy_response;

    enum MmcDataState data_state;
    QEMUTimer data_timer;
    int64_t data_start_ns;
    uint64_t data_cycles;
    bool is_data_timed;
    bool is_data_start_pending;
    bool is_data_read;
    bool is_rx_draining;
    uint16_t blen_left;
    uint16_t nblk_left;
    uint32_t words_unwritten;

    uint16_t fifo[MMC_FIFO_WORDS];
    uint32_t fifo_head;
    uint32_t fifo_count;
    uint16_t last_read;

    bool is_rx_masked;
    uint32_t rx_reads_left;
    bool is_tx_masked;
    uint32_t tx_writes_left;
};

static bool mmc_is_powered(TiMmc *p) {
    uint16_t mode = p->con & MMC_CON_Mode;
    return (p->con & MMC_CON_Power_up) && mode == MMC_CON_Mode_MMC_SD;
}

static int64_t mmc_cycles_to_ns(TiMmc *p, uint64_t cycles) {
    return muldiv64(cycles, NANOSECONDS_PER_SECOND, p->card_clock_hz);
}

static bool mmc_is_bus_width_matched(TiMmc *p) {
    return sdbus_can_transfer_on(&p->card_bus, (p->con & MMC_CON_DW) ? 0b1111 : 0b0001);
}

static bool mmc_is_card_dat0_low(TiMmc *p) {
    return !(sdbus_get_dat_lines(&p->card_bus) & BIT(0));
}

static void mmc_update_irq(TiMmc *p) {
    qemu_set_irq(p->irq, (p->stat & p->ie) != 0);
}

static void mmc_fifo_reset(TiMmc *p) {
    p->fifo_head = 0;
    p->fifo_count = 0;
}

static void mmc_fifo_push(TiMmc *p, uint16_t word) {
    p->fifo[(p->fifo_head + p->fifo_count) % MMC_FIFO_WORDS] = word;
    p->fifo_count++;
}

static uint16_t mmc_fifo_pop(TiMmc *p) {
    uint16_t word = p->fifo[p->fifo_head];
    p->fifo_head = (p->fifo_head + 1) % MMC_FIFO_WORDS;
    p->fifo_count--;
    return word;
}

static uint32_t mmc_get_af_level(TiMmc *p) {
    return (p->buf & MMC_BUF_AF_Level) >> MMC_BUF_AF_Level_SHIFT;
}

static uint32_t mmc_get_ae_level(TiMmc *p) {
    return (p->buf & MMC_BUF_AE_Level) >> MMC_BUF_AE_Level_SHIFT;
}

/*
 * SPRU680 sections 1.9.1 and 1.10.1: the receive FIFO asks for n = AF_Level + 1 reads once it holds n words, then
 * masks the condition until n words are read. Without DMA the end of the data also asks for the last words.
 */
static void mmc_update_rx_request(TiMmc *p) {
    bool is_dma = p->buf & MMC_BUF_RX_DMA_En;
    uint32_t words = mmc_get_af_level(p) + 1;
    bool is_last = !is_dma && p->data_state == MMC_DATA_IDLE && p->fifo_count;

    if (!p->is_data_read || p->is_rx_masked || (p->fifo_count < words && !is_last))
        return;
    p->is_rx_masked = true;
    p->rx_reads_left = words;
    if (is_dma) {
        qemu_irq_raise(p->dma_rx);
    } else {
        p->stat |= MMC_STAT_A_Full;
    }
}

/*
 * SPRU680 sections 1.7.4 and 1.9.2: during a block write the transmit FIFO asks for AE_Level + 1 writes once it
 * holds AE_Level words or less, then masks the condition until they are written.
 */
static void mmc_update_tx_request(TiMmc *p) {
    bool is_writing = !p->is_data_read && p->data_state != MMC_DATA_IDLE;

    if (!is_writing || p->is_tx_masked || !p->words_unwritten || p->fifo_count > mmc_get_ae_level(p))
        return;
    p->is_tx_masked = true;
    p->tx_writes_left = mmc_get_ae_level(p) + 1;
    if (p->buf & MMC_BUF_TX_DMA_En) {
        qemu_irq_raise(p->dma_tx);
    } else {
        p->stat |= MMC_STAT_A_Empty;
    }
}

static void mmc_update(TiMmc *p) {
    mmc_update_rx_request(p);
    mmc_update_tx_request(p);
    mmc_update_irq(p);
}

static void mmc_cmd_arm(TiMmc *p) {
    if (!p->card_clock_hz) {
        timer_del(&p->cmd_timer);
        return;
    }
    timer_mod_ns(&p->cmd_timer, p->cmd_start_ns + mmc_cycles_to_ns(p, p->cmd_cycles));
}

static void mmc_cmd_schedule(TiMmc *p, enum MmcCommandState state, int64_t start_ns, uint64_t cycles) {
    p->cmd_state = state;
    p->is_cmd_timed = true;
    p->cmd_start_ns = start_ns;
    p->cmd_cycles = cycles;
    mmc_cmd_arm(p);
}

static void mmc_cmd_stop(TiMmc *p) {
    timer_del(&p->cmd_timer);
    p->is_cmd_timed = false;
    p->cmd_state = MMC_CMD_IDLE;
}

static void mmc_data_arm(TiMmc *p) {
    if (!p->card_clock_hz) {
        timer_del(&p->data_timer);
        return;
    }
    timer_mod_ns(&p->data_timer, p->data_start_ns + mmc_cycles_to_ns(p, p->data_cycles));
}

static void mmc_data_schedule(TiMmc *p, enum MmcDataState state, int64_t start_ns, uint64_t cycles) {
    p->data_state = state;
    p->is_data_timed = true;
    p->data_start_ns = start_ns;
    p->data_cycles = cycles;
    mmc_data_arm(p);
}

/* SPRU680 sections 1.9.1 and 1.9.2: a full receive FIFO or an empty transmit FIFO stops MMC_CLK. */
static void mmc_data_pause(TiMmc *p, enum MmcDataState state) {
    timer_del(&p->data_timer);
    p->is_data_timed = false;
    p->data_state = state;
}

static void mmc_data_stop(TiMmc *p) {
    mmc_data_pause(p, MMC_DATA_IDLE);
    p->is_data_start_pending = false;
    qemu_irq_lower(p->dma_rx);
    qemu_irq_lower(p->dma_tx);
}

/* SPRU680 section 1.7.7: DTO clocks, x1024 with DTO_PS_En; 0 disables the time-out. */
static uint64_t mmc_get_data_timeout_cycles(TiMmc *p) {
    uint64_t cycles = p->dto;
    return (p->sdio & MMC_SDIO_DTO_PS_En) ? cycles * MMC_DTO_PRESCALER : cycles;
}

static void mmc_read_wait(TiMmc *p, int64_t now_ns) {
    p->is_data_start_pending = p->cmd_state != MMC_CMD_RECEIVE && sdbus_data_ready(&p->card_bus);
    if (p->is_data_start_pending) {
        mmc_data_schedule(p, MMC_DATA_WAIT_READ, now_ns, MMC_NAC_CYCLES);
    } else if (mmc_get_data_timeout_cycles(p)) {
        mmc_data_schedule(p, MMC_DATA_WAIT_READ, now_ns, mmc_get_data_timeout_cycles(p));
    } else {
        mmc_data_pause(p, MMC_DATA_WAIT_READ);
    }
}

static void mmc_write_wait(TiMmc *p, int64_t now_ns) {
    p->is_data_start_pending = p->cmd_state == MMC_CMD_IDLE && p->fifo_count;
    if (p->is_data_start_pending) {
        mmc_data_schedule(p, MMC_DATA_WAIT_WRITE, now_ns, MMC_NWR_CYCLES);
    } else {
        mmc_data_pause(p, MMC_DATA_WAIT_WRITE);
    }
}

static void mmc_handle_card_change(TiMmc *p, int64_t now_ns) {
    bool is_waiting_read = p->data_state == MMC_DATA_WAIT_READ && !p->is_data_start_pending;

    if (is_waiting_read && p->cmd_state != MMC_CMD_RECEIVE && sdbus_data_ready(&p->card_bus)) {
        p->is_data_start_pending = true;
        mmc_data_schedule(p, MMC_DATA_WAIT_READ, now_ns, MMC_NAC_CYCLES);
    } else if (p->data_state == MMC_DATA_WAIT_WRITE && !p->is_data_start_pending) {
        mmc_write_wait(p, now_ns);
    } else if (p->data_state == MMC_DATA_BUSY && !mmc_is_card_dat0_low(p)) {
        mmc_data_schedule(p, MMC_DATA_BUSY, now_ns, 0);
    } else if (p->is_busy_response && p->cmd_state == MMC_CMD_IDLE && !mmc_is_card_dat0_low(p)) {
        p->is_busy_response = false;
        p->stat |= MMC_STAT_EOF_Busy;
    }
}

static void mmc_handle_card_ready(DeviceState *dev) {
    TiMmc *p = TI_MMC(dev);

    mmc_handle_card_change(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    mmc_update(p);
}

static uint32_t mmc_get_bus_clock_hz(DeviceState *dev) {
    return TI_MMC(dev)->card_clock_hz;
}

static enum MmcResponse mmc_get_response(TiMmc *p) {
    return (p->cmd & MMC_CMD_Response) >> MMC_CMD_Response_SHIFT;
}

/* SPRU680 Table 11: R1 and R6 responses report card status errors; the others do not. */
static bool mmc_has_card_error(TiMmc *p) {
    uint32_t status = ldl_be_p(p->card_response);

    switch (mmc_get_response(p)) {
        case MMC_RESPONSE_R1:
            return status & (MMC_R1_ERRORS | ((p->sdio & MMC_SDIO_CER1_3_En) ? MMC_R1_ERROR_BIT3 : 0));
        case MMC_RESPONSE_R6:
            return status & MMC_R6_ERRORS;
        default:
            return false;
    }
}

/* SPRU680 section 1.7.16: MMC_RSP[k] holds response bits 16k+15 to 16k, R1-R6 content in MMC_RSP6 and MMC_RSP7. */
static void mmc_store_response(TiMmc *p) {
    bool is_long = mmc_get_response(p) == MMC_RESPONSE_R2;
    size_t words = is_long ? MMC_RESPONSE_WORDS : 2;
    size_t first = MMC_RESPONSE_WORDS - words;

    for (size_t i = 0; i < words; i++)
        p->rsp[MMC_RESPONSE_WORDS - 1 - i] = lduw_be_p(&p->card_response[i * 2]);
    if (is_long)
        p->rsp[first] &= ~1;
}

/*
 * SPRU680 section 1.7.4: the end of a response sets End_of_Cmd or reports why it cannot. A busy OCR still ends the
 * command: the SX1 kernel waits for CMD1 with End_of_Cmd enabled and OCR_busy masked.
 */
static void mmc_finish_response(TiMmc *p, int64_t now_ns) {
    enum MmcResponse response = mmc_get_response(p);
    size_t expected_size = response == MMC_RESPONSE_R2 ? 16 : 4;
    bool is_crc_checked = response != MMC_RESPONSE_R3;

    p->cmd_state = MMC_CMD_IDLE;
    mmc_store_response(p);
    if (is_crc_checked && (p->card_response_size != expected_size || !sdbus_get_response_has_crc(&p->card_bus))) {
        p->stat |= MMC_STAT_Cmd_CRC;
    } else if (mmc_has_card_error(p)) {
        p->stat |= MMC_STAT_Card_Err;
    } else {
        p->stat |= MMC_STAT_End_of_Cmd;
    }
    if (response == MMC_RESPONSE_R3 && !(ldl_be_p(p->card_response) & MMC_OCR_POWER_UP_DONE))
        p->stat |= MMC_STAT_OCR_busy;

    p->is_busy_response = (p->cmd & MMC_CMD_Busy) && mmc_is_card_dat0_low(p);
    if (p->is_busy_response)
        p->stat |= MMC_STAT_Card_Busy;
    mmc_handle_card_change(p, now_ns);
}

static void mmc_finish_send(TiMmc *p, int64_t now_ns) {
    SDRequest request = {
        .cmd = (p->cmd & MMC_CMD_Cmd_Index) >> MMC_CMD_Cmd_Index_SHIFT,
        .arg = p->arg,
    };
    p->card_response_size = sdbus_do_command(&p->card_bus, &request, p->card_response, sizeof(p->card_response));

    if (mmc_get_response(p) == MMC_RESPONSE_NONE) {
        p->cmd_state = MMC_CMD_IDLE;
        p->stat |= MMC_STAT_End_of_Cmd;
        mmc_handle_card_change(p, now_ns);
        return;
    }
    if (!p->card_response_size) {
        uint64_t cto = (p->cto & MMC_CTO_CTO) >> MMC_CTO_CTO_SHIFT;
        if (cto) {
            mmc_cmd_schedule(p, MMC_CMD_WAIT, now_ns, cto);
        } else {
            p->cmd_state = MMC_CMD_WAIT;
            p->is_cmd_timed = false;
        }
        return;
    }

    bool is_long = mmc_get_response(p) == MMC_RESPONSE_R2;
    uint64_t response_bits = is_long ? MMC_LONG_RESPONSE_BITS : MMC_SHORT_RESPONSE_BITS;
    mmc_cmd_schedule(p, MMC_CMD_RECEIVE, now_ns, MMC_NCR_CYCLES + response_bits);
}

static void mmc_handle_cmd_timer(void *opaque) {
    TiMmc *p = opaque;
    int64_t event_ns = p->cmd_start_ns + mmc_cycles_to_ns(p, p->cmd_cycles);

    p->is_cmd_timed = false;
    switch (p->cmd_state) {
        case MMC_CMD_SEND:
            mmc_finish_send(p, event_ns);
            break;
        case MMC_CMD_WAIT:
            p->stat |= MMC_STAT_Cmd_timeout;
            break;
        case MMC_CMD_RECEIVE:
            mmc_finish_response(p, event_ns);
            break;
        default:
            g_assert_not_reached();
    }
    mmc_update(p);
}

static uint16_t mmc_get_block_bytes(TiMmc *p) {
    return ((p->blen & MMC_BLEN_BLEN) >> MMC_BLEN_BLEN_SHIFT) + 1;
}

/*
 * SPRU680 section 1.7.1: a write sends the command; an adtc command also resets the FIFO and starts the data
 * transfer that MMC_BLEN and MMC_NBLK describe. A write also clears MMC_RSP[7:0].
 */
static void mmc_write_cmd(TiMmc *p, uint16_t value) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    bool is_init = value & MMC_CMD_Init;
    uint32_t type = value & MMC_CMD_Type;

    if (!mmc_is_powered(p))
        return;
    p->cmd = value;
    memset(p->rsp, 0, sizeof(p->rsp));
    p->is_busy_response = false;
    mmc_cmd_schedule(p, MMC_CMD_SEND, now_ns, (is_init ? MMC_INIT_CYCLES : 0) + MMC_COMMAND_BITS);
    if (type != MMC_CMD_Type_ADTC)
        return;

    mmc_data_stop(p);
    mmc_fifo_reset(p);
    p->is_rx_draining = false;
    p->is_data_read = (value & MMC_CMD_DDir) == MMC_CMD_DDir_READ;
    p->blen_left = mmc_get_block_bytes(p);
    p->nblk_left = (p->nblk & MMC_NBLK_NBLK) >> MMC_NBLK_NBLK_SHIFT;
    p->words_unwritten = DIV_ROUND_UP(p->blen_left, MMC_WORD_BYTES) * (p->nblk_left + 1);
    p->is_rx_masked = false;
    p->is_tx_masked = false;
    if (p->is_data_read) {
        mmc_read_wait(p, now_ns);
    } else {
        mmc_write_wait(p, now_ns);
    }
}

static void mmc_finish_write(TiMmc *p) {
    p->stat |= MMC_STAT_Block_RS;
    mmc_data_stop(p);
}

/* SPRU680 section 1.7.4: with DMA a read ends once the last byte is received and the FIFO is empty. */
static void mmc_finish_read(TiMmc *p) {
    bool is_dma = p->buf & MMC_BUF_RX_DMA_En;

    mmc_data_stop(p);
    p->is_rx_draining = is_dma && p->fifo_count;
    if (!p->is_rx_draining)
        p->stat |= MMC_STAT_Block_RS;
}

static void mmc_read_word(TiMmc *p, int64_t now_ns) {
    uint32_t bytes = MIN(MMC_WORD_BYTES, p->blen_left);
    uint16_t word = 0;

    for (uint32_t i = 0; i < bytes; i++)
        word |= sdbus_read_byte(&p->card_bus) << (i * 8);
    p->blen_left -= bytes;
    mmc_fifo_push(p, word);

    if (p->blen_left) {
        if (p->fifo_count == MMC_FIFO_WORDS) {
            mmc_data_pause(p, MMC_DATA_READ);
        } else {
            mmc_data_schedule(p, MMC_DATA_READ, now_ns, MIN(MMC_WORD_BYTES, p->blen_left) * MMC_BYTE_CYCLES);
        }
    } else {
        mmc_data_schedule(p, MMC_DATA_READ_CRC, now_ns, MMC_BLOCK_CRC_END_BITS);
    }
}

static void mmc_read_block_end(TiMmc *p, int64_t now_ns) {
    if (!mmc_is_bus_width_matched(p)) {
        p->stat |= MMC_STAT_Data_CRC;
        mmc_data_stop(p);
        return;
    }
    if (!p->nblk_left) {
        mmc_finish_read(p);
        return;
    }
    p->nblk_left--;
    p->blen_left = mmc_get_block_bytes(p);
    mmc_read_wait(p, now_ns);
}

static void mmc_write_word(TiMmc *p, int64_t now_ns) {
    uint32_t bytes = MIN(MMC_WORD_BYTES, p->blen_left);
    uint16_t word = mmc_fifo_pop(p);

    if (mmc_is_bus_width_matched(p)) {
        for (uint32_t i = 0; i < bytes; i++)
            sdbus_write_byte(&p->card_bus, word >> (i * 8));
    }
    p->blen_left -= bytes;
    if (p->blen_left) {
        mmc_data_schedule(p, MMC_DATA_WRITE, now_ns, MIN(MMC_WORD_BYTES, p->blen_left) * MMC_BYTE_CYCLES);
    } else {
        mmc_data_schedule(p, MMC_DATA_WRITE_CRC, now_ns, MMC_BLOCK_CRC_END_BITS + MMC_CRC_STATUS_CYCLES);
    }
}

static void mmc_write_next_block(TiMmc *p, int64_t now_ns) {
    if (!p->nblk_left) {
        mmc_finish_write(p);
        return;
    }
    p->nblk_left--;
    p->blen_left = mmc_get_block_bytes(p);
    mmc_write_wait(p, now_ns);
}

/* SPRU680 section 1.7.4: Card_Busy and EOF_Busy follow DAT0 during the programming phase after a block. */
static void mmc_write_block_end(TiMmc *p, int64_t now_ns) {
    if (!mmc_is_bus_width_matched(p)) {
        p->stat |= MMC_STAT_Data_CRC;
        mmc_data_stop(p);
        return;
    }
    if (!mmc_is_card_dat0_low(p)) {
        mmc_write_next_block(p, now_ns);
        return;
    }
    p->stat |= MMC_STAT_Card_Busy;
    uint64_t timeout = mmc_get_data_timeout_cycles(p);
    if (timeout) {
        mmc_data_schedule(p, MMC_DATA_BUSY, now_ns, timeout);
    } else {
        mmc_data_pause(p, MMC_DATA_BUSY);
    }
}

static void mmc_write_busy_end(TiMmc *p, int64_t now_ns) {
    if (mmc_is_card_dat0_low(p)) {
        p->stat |= MMC_STAT_Data_timeout;
        mmc_data_stop(p);
        return;
    }
    p->stat |= MMC_STAT_EOF_Busy;
    mmc_write_next_block(p, now_ns);
}

static void mmc_data_event(TiMmc *p, int64_t event_ns) {
    p->is_data_timed = false;
    switch (p->data_state) {
        case MMC_DATA_WAIT_READ:
            if (!p->is_data_start_pending) {
                p->stat |= MMC_STAT_Data_timeout;
                mmc_data_stop(p);
                break;
            }
            p->is_data_start_pending = false;
            mmc_data_schedule(p, MMC_DATA_READ, event_ns,
                MMC_START_BIT_CYCLES + MIN(MMC_WORD_BYTES, p->blen_left) * MMC_BYTE_CYCLES);
            break;
        case MMC_DATA_READ:
            mmc_read_word(p, event_ns);
            break;
        case MMC_DATA_READ_CRC:
            mmc_read_block_end(p, event_ns);
            break;
        case MMC_DATA_WAIT_WRITE:
            p->is_data_start_pending = false;
            mmc_data_schedule(p, MMC_DATA_WRITE, event_ns, MMC_START_BIT_CYCLES);
            break;
        case MMC_DATA_WRITE:
            if (!p->fifo_count) {
                mmc_data_pause(p, MMC_DATA_WRITE);
                break;
            }
            mmc_write_word(p, event_ns);
            break;
        case MMC_DATA_WRITE_CRC:
            mmc_write_block_end(p, event_ns);
            break;
        case MMC_DATA_BUSY:
            mmc_write_busy_end(p, event_ns);
            break;
        default:
            g_assert_not_reached();
    }
}

/* The data words whose time has come move in one pass, each at its own time. */
static void mmc_handle_data_timer(void *opaque) {
    TiMmc *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    do {
        mmc_data_event(p, p->data_start_ns + mmc_cycles_to_ns(p, p->data_cycles));
        mmc_update(p);
    } while (timer_pending(&p->data_timer) && timer_expire_time_ns(&p->data_timer) <= now_ns);
}

static void mmc_resume_data(TiMmc *p, int64_t now_ns) {
    if (p->is_data_timed)
        return;
    if (p->data_state == MMC_DATA_READ && p->fifo_count < MMC_FIFO_WORDS) {
        mmc_data_schedule(p, MMC_DATA_READ, now_ns, MIN(MMC_WORD_BYTES, p->blen_left) * MMC_BYTE_CYCLES);
    } else if (p->data_state == MMC_DATA_WRITE && p->fifo_count) {
        mmc_data_schedule(p, MMC_DATA_WRITE, now_ns, 0);
    }
}

/*
 * SPRU680 section 1.7.8: a read from an empty FIFO returns the previous data. A read ends the DMA request it
 * answers and counts towards the n reads of the receive threshold.
 */
static uint16_t mmc_read_data(TiMmc *p) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!mmc_is_powered(p) || !p->fifo_count)
        return p->last_read;
    p->last_read = mmc_fifo_pop(p);
    qemu_irq_lower(p->dma_rx);
    if (p->is_rx_masked && !--p->rx_reads_left)
        p->is_rx_masked = false;
    mmc_resume_data(p, now_ns);
    if (p->is_rx_draining && !p->fifo_count) {
        p->is_rx_draining = false;
        p->stat |= MMC_STAT_Block_RS;
    }
    return p->last_read;
}

/* SPRU680 section 1.7.8: a write to a full FIFO is ignored. */
static void mmc_write_data(TiMmc *p, uint16_t value) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!mmc_is_powered(p) || p->fifo_count == MMC_FIFO_WORDS || p->is_data_read)
        return;
    mmc_fifo_push(p, value);
    qemu_irq_lower(p->dma_tx);
    if (p->words_unwritten)
        p->words_unwritten--;
    if (p->is_tx_masked && !--p->tx_writes_left)
        p->is_tx_masked = false;
    if (p->data_state == MMC_DATA_WAIT_WRITE && !p->is_data_start_pending)
        mmc_write_wait(p, now_ns);
    mmc_resume_data(p, now_ns);
}

/* SPRU680 section 1.7.3: Power_up = 0 holds the core in a pseudo-reset state. */
static void mmc_pseudo_reset(TiMmc *p) {
    mmc_cmd_stop(p);
    mmc_data_stop(p);
    mmc_fifo_reset(p);
    p->stat = 0;
    p->is_busy_response = false;
    p->is_rx_draining = false;
}

static uint32_t mmc_get_card_clock_hz(TiMmc *p) {
    uint32_t div = (p->con & MMC_CON_Clk_div) >> MMC_CON_Clk_div_SHIFT;

    if (!mmc_is_powered(p) || !div)
        return 0;
    return clock_get_hz(p->clk) / div;
}

/* Restarts a timed phase at @now_ns with the clocks it still has to run at the old card clock. */
static void mmc_rebase_phase(TiMmc *p, int64_t *start_ns, uint64_t *cycles, int64_t now_ns) {
    if (p->card_clock_hz) {
        uint64_t elapsed = muldiv64(now_ns - *start_ns, p->card_clock_hz, NANOSECONDS_PER_SECOND);
        *cycles -= MIN(elapsed, *cycles);
    }
    *start_ns = now_ns;
}

static void mmc_update_card_clock(TiMmc *p) {
    uint32_t hz = mmc_get_card_clock_hz(p);
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (hz == p->card_clock_hz)
        return;
    mmc_rebase_phase(p, &p->cmd_start_ns, &p->cmd_cycles, now_ns);
    mmc_rebase_phase(p, &p->data_start_ns, &p->data_cycles, now_ns);
    p->card_clock_hz = hz;
    if (p->is_cmd_timed)
        mmc_cmd_arm(p);
    if (p->is_data_timed)
        mmc_data_arm(p);
}

static void mmc_write_con(TiMmc *p, uint16_t value) {
    bool was_powered = mmc_is_powered(p);

    p->con = value;
    if (was_powered && !mmc_is_powered(p))
        mmc_pseudo_reset(p);
    mmc_update_card_clock(p);
}

/*
 * SPRU680 section 1.7.4: writing 1 clears a status bit. Clearing Cmd_timeout or Data_timeout stops the clock and
 * returns the controller to idle.
 */
static void mmc_write_stat(TiMmc *p, uint16_t value) {
    p->stat &= ~value;
    if (value & MMC_STAT_Cmd_timeout)
        mmc_cmd_stop(p);
    if (value & MMC_STAT_Data_timeout)
        mmc_data_stop(p);
}

static uint64_t mmc_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiMmc *p = opaque;
    uint64_t value;

    switch (addr) {
        case MMC_CMD:
            return p->cmd;
        case MMC_ARGL:
            return extract32(p->arg, 0, 16);
        case MMC_ARGH:
            return extract32(p->arg, 16, 16);
        case MMC_CON:
            return p->con;
        case MMC_STAT:
            return p->stat;
        case MMC_IE:
            return p->ie;
        case MMC_CTO:
            return p->cto;
        case MMC_DTO:
            return p->dto;
        case MMC_DATA:
            value = mmc_read_data(p);
            mmc_update(p);
            return value;
        case MMC_BLEN:
            return p->data_state == MMC_DATA_IDLE ? p->blen : p->blen_left - 1;
        case MMC_NBLK:
            return p->data_state == MMC_DATA_IDLE ? p->nblk : p->nblk_left;
        case MMC_BUF:
            return p->buf;
        case MMC_SDIO:
            return p->sdio;
        case MMC_RSP0 ... MMC_RSP7:
            return p->rsp[(addr - MMC_RSP0) / 4];
        default:
            return 0;
    }
}

static void mmc_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiMmc *p = opaque;

    if (p->is_held_in_reset)
        return;
    switch (addr) {
        case MMC_CMD:
            mmc_write_cmd(p, value);
            break;
        case MMC_ARGL:
            p->arg = deposit32(p->arg, 0, 16, value);
            break;
        case MMC_ARGH:
            p->arg = deposit32(p->arg, 16, 16, value);
            break;
        case MMC_CON:
            mmc_write_con(p, value);
            break;
        case MMC_STAT:
            mmc_write_stat(p, value);
            break;
        case MMC_IE:
            p->ie = value;
            break;
        case MMC_CTO:
            p->cto = value;
            break;
        case MMC_DTO:
            p->dto = value;
            break;
        case MMC_DATA:
            mmc_write_data(p, value);
            break;
        case MMC_BLEN:
            p->blen = value;
            break;
        case MMC_NBLK:
            p->nblk = value;
            break;
        case MMC_BUF:
            p->buf = value;
            break;
        case MMC_SDIO:
            p->sdio = value;
            break;
        default:
            return;
    }
    mmc_update(p);
}

static const MemoryRegionOps mmc_io_ops = {
    .read = mmc_io_read,
    .write = mmc_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void mmc_handle_clock(void *opaque, ClockEvent _event) {
    mmc_update_card_clock(opaque);
}

/* SPRU680 sections 1.7.1-1.7.16: every register resets to 0 except MMC_BUF.AF_Level (0x1F). */
static void mmc_reset(TiMmc *p) {
    mmc_pseudo_reset(p);
    p->cmd = 0;
    p->arg = 0;
    p->con = 0;
    p->ie = 0;
    p->cto = 0;
    p->dto = 0;
    p->blen = 0;
    p->nblk = 0;
    p->buf = MMC_BUF_RESET;
    p->sdio = 0;
    p->last_read = 0;
    memset(p->rsp, 0, sizeof(p->rsp));
    mmc_update_card_clock(p);
    mmc_update_irq(p);
}

/* SPRU680 section 1.3: MPU_PER_RST resets the controller. */
static void mmc_handle_nreset(void *opaque, int _n, int level) {
    TiMmc *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        mmc_reset(p);
}

/* The card signals travel as SD bus transactions; the pin lines only route the card bus through the pads. */
static void mmc_handle_card_pin(void *_opaque, int _n, int _level) {
}

static const char *const mmc_card_lines[SD_PINS] = { "CLK", "CMD", "DAT0", "DAT1", "DAT2", "DAT3" };

static void mmc_init(Object *obj) {
    TiMmc *p = TI_MMC(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &mmc_io_ops, p, TYPE_TI_MMC, MMC_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    ti_tipb_port_add_clock(&p->tipb, dev, "PERCLK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(dev, "clk", mmc_handle_clock, p, ClockUpdate);
    qdev_init_gpio_out_named(dev, &p->dma_tx, "DMA_TX", 1);
    qdev_init_gpio_out_named(dev, &p->dma_rx, "DMA_RX", 1);
    qdev_init_gpio_in_named(dev, mmc_handle_nreset, "NRESET", 1);
    for (int i = 0; i < SD_SIGNALS; i++) {
        qdev_init_gpio_out_named(dev, &p->pins[i], mmc_card_lines[i], 1);
        if (i != SD_SIGNAL_CLK)
            qdev_init_gpio_in_named(dev, mmc_handle_card_pin, mmc_card_lines[i], 1);
    }
    qbus_init(&p->card_bus, sizeof(p->card_bus), TYPE_TI_MMC_BUS, dev, "CARD");
    timer_init_ns(&p->cmd_timer, QEMU_CLOCK_VIRTUAL, mmc_handle_cmd_timer, p);
    timer_init_ns(&p->data_timer, QEMU_CLOCK_VIRTUAL, mmc_handle_data_timer, p);
}

static void mmc_realize(DeviceState *dev, Error **_errp) {
    TiMmc *p = TI_MMC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_mmc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
    pin_group_add_bus(dev, "CARD", &sd_pin_protocol, mmc_card_lines, BUS(&p->card_bus));
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void mmc_reset_hold(Object *obj, ResetType _type) {
    mmc_reset(TI_MMC(obj));
}

static void mmc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = mmc_realize;
    RESETTABLE_CLASS(klass)->phases.hold = mmc_reset_hold;
}

static void mmc_bus_class_init(ObjectClass *klass, const void *_data) {
    SDBusClass *sbc = SD_BUS_CLASS(klass);

    sbc->card_ready = mmc_handle_card_ready;
    sbc->get_clock_hz = mmc_get_bus_clock_hz;
}

static const TypeInfo mmc_types[] = {
    {
        .name = TYPE_TI_MMC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiMmc),
        .instance_init = mmc_init,
        .class_init = mmc_class_init,
    },
    {
        .name = TYPE_TI_MMC_BUS,
        .parent = TYPE_SD_BUS,
        .instance_size = sizeof(SDBus),
        .class_init = mmc_bus_class_init,
    },
};

DEFINE_TYPES(mmc_types)
