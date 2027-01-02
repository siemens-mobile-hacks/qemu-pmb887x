/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitmap.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"

#include "cfg_regs.h"
#include "host_regs.h"
#include "regs.h"
#include "w218x.h"

#define DSP_BLOCK_STRIDE (W218X_DSP1_CTRL_UNK00 - W218X_DSP0_CTRL_UNK00)
#define MM_BASE_SHIFT 16
#define MM_COPY_BYTES 0x4000
#define MMREG_150_BLOCKING_BITS MAKE_64BIT_MASK(2, 3)
#define CHIP_ADDRESS_MASK 0xFFFFFF
#define HOST_HALFWORD_BITS 16
#define HOST_INDEX_ADDRESS 2
#define HOST_SIZE 4
#define HOST_INDEX4_SHIFT 4
#define WRAP_BLOCK_BYTES 0x1000
#define RECTANGLE_PITCH_UNIT 4
#define RECTANGLE_LENGTH_UNIT 2
#define MM_LATCH_FULL 3
#define DWORD_BYTES 4
#define MEMORY_READ_BROKEN (1U << W218X_CIF_PF_CNTL_CIF_SPARE_6_R_SHIFT)
/* The chip returns some constant word; its value was not recorded. */
#define BROKEN_MEMORY_WORD 0
/* Measured on a W2182: status reads advance a read, pauses do not. The few us after them are left out. */
#define READ_STATUS_POLLS 4
#define READ_SAMPLE_POLLS 2
#define WRITE_FIFO_EMPTY 3
/* Measured on a W2182 whose released high INT0B has no pull: it falls after 26 to 29 ms. */
#define INT0B_DISCHARGE_NS (26 * SCALE_MS)

/* Codes of the CIF_CNTL swap fields. */
enum Swap {
    SWAP_NONE,
    SWAP_DWORD,
    SWAP_HALFWORDS,
    SWAP_BYTES,
};

typedef struct DspLines DspLines;
typedef struct InterruptGroup InterruptGroup;
typedef struct MmResetValue MmResetValue;
typedef struct ChannelConfig ChannelConfig;

struct MmResetValue {
    uint16_t offset;
    uint32_t value;
};

/* Read on a W2182 after a soft reset; the registers that are not listed read 0. */
static const MmResetValue MM_RESET_VALUES[] = {
    { W218X_CHIP_ID, 0x574B1002 },
    { W218X_REVISION_ID, 0x00000010 },
    { W218X_WRAP_BUF_A, 0x01000000 },
    { W218X_WRAP_BUF_B, 0x01000000 },
    { W218X_WRAP_TOP_DIR, 0x00040000 },
    { W218X_WRAP_START_DIR, 0x0005FFFF },
    { W218X_CIF_CNTL, 0x31882900 },
    { W218X_CIF_IO, 0x80040930 },
    { W218X_CIF_READ_DBG, 0x00038220 },
    { W218X_CIF_WRITE_DBG, 0x00002380 },
    { W218X_QSPI_CONTROL_1, 0x00000A01 },
    { W218X_QSPI_CONTROL_2, 0x00000770 },
    { W218X_QSPI_STATUS, 0x00000A10 },
    { W218X_QSPI_DEBUG, 0x00000130 },
    { W218X_CIF_CNTL_DBG, 0x08000080 },
    { W218X_CIF_PF_CNTL, 0x00880000 },
    { W218X_MMREG_048, 0x00006680 },
    { W218X_MMREG_04C, 0x00FFFFFC },
    { W218X_MMREG_050, 0x00FFFFF0 },
    { W218X_PLL_REF_FB_DIV, 0x00500000 },
    { W218X_PLL_CNTL, 0x4B000403 },
    { W218X_PCLK_SCLK_CNTL, 0x00000200 },
    { W218X_CLK_TEST_CNTL, 0x00004000 },
    { W218X_PWRMGT_CNTL, 0x00000014 },
    { W218X_PWRMGT_CNTL_2, 0x00006028 },
    { W218X_CLK_TEST_STATUS, 0x00000011 },
    { W218X_PLL_32_REF_FB_DIV, 0x11000000 },
    { W218X_PLL_32_CNTL, 0x00004088 },
    { W218X_DYN_VOLT_CNTL, 0x02000000 },
    { W218X_PLL_32_I2S_REF_FB_DIV, 0x20000000 },
    { W218X_PLL_32_I2S_CNTL, 0x0010408B },
    { W218X_AUDIO_CLK_CNTL, 0x033183C8 },
    { W218X_RBBM_STATUS, 0x00000110 },
    { W218X_RBBM_CNTL, 0x00000003 },
    { W218X_MMREG_154, 0x00000800 },
    { W218X_MEM_CNTL, 0x00000343 },
    { W218X_MEM_ARB, 0x000001F7 },
    { W218X_MC_FB_LOCATION, 0x11FF1000 },
    { W218X_MEM_EXT_CNTL, 0x00040010 },
    { W218X_MC_EXT_MEM_LOCATION, 0x9FFF8000 },
    { W218X_MEM_EXT_TIMING_CNTL, 0x00143F7F },
    { W218X_MEM_SDRAM_MODE_REG, 0x00250000 },
    { W218X_MEM_IO_CNTL, 0x0FFF0000 },
    { W218X_MC_EXT_BLK_CNTL, 0x01080100 },
    { W218X_MC_BIST_CNTL, 0x0000A000 },
    { W218X_MC_STATUS, 0x00030000 },
    { W218X_MC_ENHIO_MEM_LOCATION, 0x203F2000 },
    { W218X_MC_DEBUG, 0x0000000F },
    { W218X_MMREG_1C8, 0x00001080 },
    { W218X_MMREG_1CC, 0x01000A1F },
    { W218X_MMREG_1F4, 0x0001FA00 },
    { W218X_MMREG_1F8, 0x0001FA00 },
    { W218X_GEN_INT_STATUS, 0x10000000 },
    { W218X_CP_STAT, 0x00000004 },
    { W218X_LCDD_CNTL1, 0x0000FFFF },
    { W218X_GENLCD_CNTL1, 0x00AAA002 },
    { W218X_GENLCD_CNTL2, 0x00000002 },
    { W218X_GENLCD_CNTL3, 0x000002AA },
    { W218X_GPIO_CNTL1, 0xFF00FF00 },
    { W218X_GPIO_CNTL3, 0x00FF00FF },
    { W218X_MMREG_478, 0x03FFFFFF },
    { W218X_MMREG_480, 0x000FFFFF },
    { W218X_MMREG_488, 0x0003FFFF },
    { W218X_GEN_STATUS, 0x00002800 },
    { W218X_DISP_CLK_CNTL, 0x003000F0 },
    { W218X_MMREG_5C4, 0x07E3FFFF },
    { W218X_MMREG_5C8, 0x07E3FFFF },
    { W218X_CLI_CNTL, 0x00000004 },
    { W218X_CLI_IO_CNTL1, 0x00000002 },
    { W218X_CLI_IO_CNTL2, 0x000002AA },
    { W218X_MMREG_774, 0x0001FFFF },
    { W218X_CLI_PORT_CNTL, 0x0200000C },
    { W218X_CLI_SIGNAL_ADJUST, 0x00001155 },
    { W218X_TFT_CLI_CNTL, 0x00000880 },
    { W218X_TFT_CLI_PORT_CNTL, 0x0200000C },
    { W218X_TFT_CLI_SIGNAL_ADJUST, 0x00001055 },
    { W218X_MMREG_7B0, 0x0001FFFF },
    { W218X_CLI_ACCESS_CNTL, 0x00080008 },
    { W218X_VIP_H_WINDOW, 0x00080000 },
    { W218X_VIP_FIFO_CNTL, 0x00000008 },
    { W218X_VIP_FIFO_STATUS, 0x00000200 },
    { W218X_CAMERA_CNTL, 0x00000020 },
    { W218X_FLASH_CNTL, 0x80000000 },
    { W218X_SD_IO_CNTL, 0x1685A168 },
    { W218X_SD_STATUS, 0x00008081 },
    { W218X_MMREG_914, 0x000920F0 },
    { W218X_IDCT_RUNS, 0x00442000 },
    { W218X_MMREG_C08, 0x00442000 },
    { W218X_JM_CONTROL, 0x00442000 },
    { W218X_MMREG_C18, 0x00442000 },
    { W218X_MMREG_C40, 0x00442000 },
    { W218X_MMREG_C48, 0x00442000 },
    { W218X_MMREG_C50, 0x00442000 },
    { W218X_MMREG_C58, 0x00442000 },
    { W218X_I2C_PAD, 0x00000583 },
    { W218X_TIMER_CNTL, 0x00000001 },
    { W218X_RTDMA_VIP_WATERMARK, 0x00000008 },
    { W218X_RTDMA_VIP_STA_ACK, 0x00000100 },
    { W218X_RTDMA_VP_WR_WATERMARK, 0x00000008 },
    { W218X_RTDMA_VP_WR_STA_ACK, 0x00000100 },
    { W218X_RTDMA_VP_RD_BUF, 0x00080000 },
    { W218X_RTDMA_VP_RD_BLOCK_SIZE, 0x000F000F },
    { W218X_RTDMA_VP_RD_WATERMARK, 0x00000008 },
    { W218X_RTDMA_VP_RD_STA_ACK, 0x00000100 },
    { W218X_MMREG_13F4, 0x00000004 },
    { W218X_I2S_FORMAT, 0x00010801 },
    { W218X_I2S_CLOCK, 0x00000180 },
    { W218X_PORT2_FORMAT, 0x00010400 },
    { W218X_PORT2_CLOCK, 0x00000080 },
    { W218X_SSI_CNTL, 0x00004064 },
    { W218X_AUDIO_RX_BUF_SIZE, 0x000003FF },
    { W218X_AUDIO_TX_BUF_SIZE, 0x000003FF },
    { W218X_AUDIO_PORT1_ROUTE, 0x00000021 },
    { W218X_AUDIO_PORT2_ROUTE, 0x00000010 },
    { W218X_AUDIO_PATH0_CNTL, 0x07800183 },
    { W218X_AUDIO_PATH1_CNTL, 0x07000183 },
    { W218X_AUDIO_PATH2_CNTL, 0x00000004 },
    { W218X_AUDIO_PATH3_CNTL, 0x00444183 },
    { W218X_AUDIO_PATH4_CNTL, 0x00444183 },
    { W218X_AUDIO_PATH5_CNTL, 0x00004183 },
    { W218X_MMREG_23E8, 0x00000003 },
    { W218X_WAIT_UNTIL, 0x000FC240 },
    { W218X_MMREG_240C, 0x00000110 },
};

static const uint8_t CFG_RESET_VALUES[W218X_CFG_COUNT] = {
    [W218X_CFG_REG_BASE] = 0x01,
    [W218X_CFG_INTF_CNTL] = W218X_CFG_INTF_CNTL_AD_INC_A | W218X_CFG_INTF_CNTL_AD_INC_B,
    [W218X_CFG_CPU_DEFAULTS] = W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_A | W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_B,
    [W218X_CFG_BUS_CNTL] = W218X_CFG_BUS_CNTL_DIS_WAITB | W218X_CFG_BUS_CNTL_PACK_QSPI,
};

/* Index values of a channel, its bits in INTF_CNTL, CPU_DEFAULTS and BUS_CNTL, and its wrap window register. */
struct ChannelConfig {
    uint8_t address_index;
    uint8_t data_index;
    uint8_t increment;
    uint8_t ring;
    uint8_t ready;
    uint8_t index_advance;
    uint8_t sustain;
    uint8_t address_modes;
    uint16_t wrap_buf;
};

static const ChannelConfig CHANNEL_CONFIGS[W218X_CHANNELS] = {
    [W218X_CHANNEL_A] = {
        .address_index = W218X_CFG_IND_ADDR_A_0,
        .data_index = W218X_CFG_IND_DATA_A_0,
        .increment = W218X_CFG_INTF_CNTL_AD_INC_A,
        .ring = W218X_CFG_INTF_CNTL_RING_BUF_A,
        .ready = W218X_CFG_INTF_CNTL_RD_DATA_RDY_A,
        .index_advance = W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_A,
        .sustain = W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_A,
        .address_modes = W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_A | W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS,
        .wrap_buf = W218X_WRAP_BUF_A,
    },
    [W218X_CHANNEL_B] = {
        .address_index = W218X_CFG_IND_ADDR_B_0,
        .data_index = W218X_CFG_IND_DATA_B_0,
        .increment = W218X_CFG_INTF_CNTL_AD_INC_B,
        .ring = W218X_CFG_INTF_CNTL_RING_BUF_B,
        .ready = W218X_CFG_INTF_CNTL_RD_DATA_RDY_B,
        .index_advance = W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_B,
        .sustain = W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_B,
        .address_modes = W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_B,
        .wrap_buf = W218X_WRAP_BUF_B,
    },
};

/* The bits of a media DSP in the registers of the chip. */
struct DspLines {
    uint32_t reset;
    uint32_t interrupt_status;
};

static const DspLines DSP_LINES[W218X_DSPS] = {
    { W218X_RBBM_SOFT_RESET_DSP0, W218X_GEN_INT_STATUS_DSP0_INT_STAT },
    { W218X_RBBM_SOFT_RESET_DSP1, W218X_GEN_INT_STATUS_DSP1_INT_STAT },
};

/* A bit of DSP_INT_MASK keeps these interrupts off MM_INT0. */
struct InterruptGroup {
    uint32_t mask;
    uint32_t status;
};

static const InterruptGroup INTERRUPT_GROUPS[] = {
    {
        W218X_DSP_INT_MASK_CRTC_INT_MASK,
        W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT | W218X_GEN_INT_STATUS_CRTC_VLINE_STAT |
            W218X_GEN_INT_STATUS_CRTC_HWINT1_STAT | W218X_GEN_INT_STATUS_CRTC_HWINT2_STAT |
            W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT | W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT,
    },
    { W218X_DSP_INT_MASK_SD_INT_MASK, W218X_GEN_INT_STATUS_SD_INT },
    { W218X_DSP_INT_MASK_PM4_IDLE_INT_MASK, W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT },
    { W218X_DSP_INT_MASK_DMA_INT_MASK, W218X_GEN_INT_STATUS_DMA_STAT },
    { W218X_DSP_INT_MASK_I2C_INT_MASK, W218X_GEN_INT_STATUS_I2C_DATA_STAT },
    { W218X_DSP_INT_MASK_RB_WATERMARK_INT_MASK, W218X_GEN_INT_STATUS_RB_WATERMARK_STAT },
    { W218X_DSP_INT_MASK_RTDMA_INT_MASK, W218X_GEN_INT_STATUS_JPEG_STAT },
    { W218X_DSP_INT_MASK_DSP0_INT_MASK, W218X_GEN_INT_STATUS_DSP0_INT_STAT },
    { W218X_DSP_INT_MASK_DSP1_INT_MASK, W218X_GEN_INT_STATUS_DSP1_INT_STAT },
    { W218X_DSP_INT_MASK_GUI_IDLE_INT_MASK, W218X_GEN_INT_STATUS_GUI_IDLE_STAT },
};

static AtiDsp *w218x_find_dsp(W218xState *s, uint32_t offset, uint32_t *block_offset) {
    for (int i = 0; i < W218X_DSPS; i++) {
        *block_offset = offset - (W218X_DSP0_CTRL_UNK00 + i * DSP_BLOCK_STRIDE);
        if (*block_offset < ATI_DSP_BLOCK_SIZE)
            return s->dsps[i];
    }
    return NULL;
}

/* Measured on a W2182: the last semaphore state of a DSP block shows up in the registers outside that block. */
static uint32_t w218x_get_semaphore_read_bus(W218xState *s, const AtiDsp *accessed) {
    uint32_t value = 0;

    for (int i = 0; i < W218X_DSPS; i++) {
        if (s->dsps[i] != accessed)
            value |= ati_dsp_get_read_bus(s->dsps[i]);
    }
    return value;
}

static uint32_t w218x_mm_read_register(W218xState *s, uint32_t offset) {
    uint32_t value = 0;

    switch (offset) {
        case W218X_CLK_TEST_CNTL:
            value = w218x_clock_test_read(s);
            break;

        case W218X_CLK_TEST_STATUS:
            value = w218x_clock_test_read_status(s);
            break;

        case W218X_GEN_INT_STATUS:
            w218x_display_sync(s);
            value = s->mm[offset / 4];
            if (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_GO)
                value |= W218X_GEN_INT_STATUS_I2C_BUSY;
            break;

        case W218X_GRAPHIC_DB_BUF_CNTL:
        case W218X_OV1_DB_BUF_CNTL:
            w218x_display_sync(s);
            value = s->mm[offset / 4];
            break;

        case W218X_MC_STATUS:
            value = s->mm[offset / 4] | w218x_dma_get_busy_memory(s);
            break;

        case W218X_DMA_TABLE_ADDR ... W218X_DMA_STALL_CNTL:
            value = w218x_dma_read(s, offset);
            break;

        case W218X_CP_CSQ_CNTL:
            value = w218x_cp_read_queue_control(s);
            break;

        case W218X_CP_CSQ_STAT:
            value = w218x_cp_read_queue_positions(s);
            break;

        case W218X_GEN_STATUS:
            value = w218x_display_read_status(s);
            break;

        case W218X_DISP_CLK_CNTL:
            value = w218x_display_read_clock_control(s);
            break;

        case W218X_RBBM_STATUS:
            w218x_image_path_sync(s);
            value = w218x_engine_read_status(s);
            break;

        case W218X_CP_STAT:
            value = w218x_cp_read_status(s);
            break;

        case W218X_CP_ME_CNTL:
            value = w218x_cp_read_control(s);
            break;

        case W218X_CP_ME_RAM_DATAH:
        case W218X_CP_ME_RAM_DATAL:
            value = w218x_cp_read_ram(s, offset);
            break;

        case W218X_MMREG_884:
            value = w218x_vip_read_table(s);
            break;

        case W218X_TIMER_COUNT:
            value = w218x_timer_get_count(s, w218x_clock_get_reference_ticks(s));
            break;

        case W218X_TIMER_PERIOD:
            value = w218x_timer_get_phase(s);
            break;

        case W218X_GPIO_CNTL2:
            value = w218x_gpio_read(s, W218X_GPIO_GROUP_0);
            break;

        case W218X_GPIO_CNTL4:
            value = w218x_gpio_read(s, W218X_GPIO_GROUP_16);
            break;

        case W218X_GPIO_CNTL7:
            value = w218x_gpio_read(s, W218X_GPIO_GROUP_20);
            break;

        case W218X_GPIO_CNTL8:
            value = w218x_gpio_read(s, W218X_GPIO_GROUP_36);
            break;

        case W218X_GPIOC_CNTL2:
            value = w218x_gpio_read(s, W218X_GPIO_GROUP_C);
            break;

        case W218X_I2C_DATA:
            value = w218x_i2c_read_data(s);
            break;

        case W218X_I2C_PAD:
            value = w218x_i2c_read_pad(s);
            break;

        case W218X_LCD_PAD_IN:
            value = w218x_lcd_pads_read(s);
            break;

        case W218X_RTDMA_VP_WR_DONE_FIFO:
            w218x_image_path_sync(s);
            value = w218x_rtdma_pop_done(s);
            break;

        case W218X_IDCT_PERF:
            value = w218x_idct_read_counter(s);
            break;

        case W218X_JM_JPEG_CNT:
        case W218X_RTDMA_VP_WR_STA_ACK:
        case W218X_RTDMA_VP_RD_STA_ACK:
        case W218X_RTDMA_VP_WR_BUF_STATUS:
        case W218X_RTDMA_VP_WR_DONE_COUNT:
            w218x_image_path_sync(s);
            value = s->mm[offset / 4];
            break;

        case W218X_SD_STATUS:
            value = w218x_sd_read_status(s);
            break;

        case W218X_AUDIO_STATUS:
        case W218X_AUDIO_RX_DONE_FIFO ... W218X_AUDIO_RX_CNTL:
        case W218X_AUDIO_TX_BUF_ADDR ... W218X_AUDIO_TX_TIME:
            value = w218x_audio_read(s, offset);
            break;

        default:
            if (test_bit(offset / 4, s->mm_known))
                value = s->mm[offset / 4];
            break;
    }
    return value;
}

uint32_t w218x_mm_read(W218xState *s, uint32_t offset) {
    uint32_t block_offset;
    AtiDsp *dsp = w218x_find_dsp(s, offset, &block_offset);
    uint32_t value = dsp ? ati_dsp_read(dsp, block_offset) : w218x_mm_read_register(s, offset);

    value |= w218x_get_semaphore_read_bus(s, dsp);
    DEBUG_IO_READ(&s->dbg, offset, 4, value);
    return value;
}

static uint32_t w218x_get_masked_interrupts(W218xState *s) {
    uint32_t masked = 0;

    for (size_t i = 0; i < ARRAY_SIZE(INTERRUPT_GROUPS); i++) {
        if (s->mm[W218X_DSP_INT_MASK / 4] & INTERRUPT_GROUPS[i].mask)
            masked |= INTERRUPT_GROUPS[i].status;
    }
    return masked;
}

/* Measured on a W2182: BAM 1 stays, and the read that BAM 2 fetched ahead is never reported as ready. */
static void w218x_reset_access_modes(W218xState *s) {
    s->cfg[W218X_CFG_INTF_CNTL] &= ~(W218X_CFG_INTF_CNTL_RING_BUF_A | W218X_CFG_INTF_CNTL_RING_BUF_B);
    s->cfg[W218X_CFG_BUS_CNTL] &= ~(W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS |
        W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_A | W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_B);
    s->started_address_modes = 0;
    s->bam_rings = 0;
    s->rectangle.is_enabled = false;
    if (s->bam == W218X_HOST_INDEX_BAM_PREFETCH) {
        for (int i = 0; i < W218X_CHANNELS; i++)
            s->read_buffers[i].is_unread = false;
        s->is_fetch_blocked = true;
    }
    if (s->bam != W218X_HOST_INDEX_BAM_BYTE && s->bam != W218X_HOST_INDEX_BAM_WORD)
        s->bam = W218X_HOST_INDEX_BAM_DWORD;
}

static void w218x_handle_pending_interrupts(W218xState *s, uint32_t pending) {
    uint32_t raised = pending & ~s->pending_interrupts;

    s->pending_interrupts = pending;
    if (raised && (s->mm[W218X_CIF_CNTL_DBG / 4] & W218X_CIF_CNTL_DBG_EN_INT_TO_RST_INDIRECT_MODES))
        w218x_reset_access_modes(s);
}

void w218x_irq_update(W218xState *s) {
    uint32_t cif_cntl = s->mm[W218X_CIF_CNTL / 4];
    uint32_t status = s->mm[W218X_GEN_INT_STATUS / 4] & ~w218x_get_masked_interrupts(s);
    uint32_t pending = status & s->mm[W218X_GEN_INT_CNTL / 4];
    bool is_active_high = cif_cntl & W218X_CIF_CNTL_INTERRUPT_ACTIVE_HIGH;
    bool is_always_driven = s->mm[W218X_CIF_WRITE_DBG / 4] & W218X_CIF_WRITE_DBG_INT0_ALWAYS_DRIVEN;
    int level = PIN_NET_LEAK_LOW;

    w218x_handle_pending_interrupts(s, pending);
    if ((pending || is_always_driven) && (cif_cntl & W218X_CIF_CNTL_INTB_OE)) {
        level = (pending != 0) == is_active_high ? PIN_NET_HIGH : PIN_NET_LOW;
    } else if (is_active_high && (s->mm[W218X_CIF_IO / 4] & W218X_CIF_IO_EN_INTB_PD)) {
        level = PIN_NET_WEAK_LOW;
    } else if (s->int0b_level == PIN_NET_HIGH) {
        level = PIN_NET_RELEASED;
        timer_mod(&s->int0b_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + INT0B_DISCHARGE_NS);
    } else if (timer_pending(&s->int0b_timer)) {
        level = PIN_NET_RELEASED;
    }
    if (level != PIN_NET_RELEASED)
        timer_del(&s->int0b_timer);
    s->int0b_level = level;
    qemu_set_irq(s->int0b_out, level);
}

/* Measured on a W2182: no source of GEN_INT_STATUS reaches INT1B, so the pin is always idle. */
static void w218x_update_int1b(W218xState *s) {
    uint32_t control = s->mm[W218X_CIF_CNTL_DBG / 4];
    bool is_active_high = control & W218X_CIF_CNTL_DBG_INT1_ACTIVE_HIGH;
    bool is_always_driven = s->mm[W218X_CIF_WRITE_DBG / 4] & W218X_CIF_WRITE_DBG_INT1_ALWAYS_DRIVEN;
    int level = PIN_NET_RELEASED;

    if (is_always_driven && (control & W218X_CIF_CNTL_DBG_INT1_OE)) {
        level = is_active_high ? PIN_NET_LOW : PIN_NET_HIGH;
    } else if (is_active_high && (control & W218X_CIF_CNTL_DBG_EN_INT1_PD)) {
        level = PIN_NET_WEAK_LOW;
    }
    qemu_set_irq(s->int1b_out, level);
}

static void w218x_handle_dsp_interrupt(void *opaque, int dsp, int level) {
    W218xState *s = W218X(opaque);

    if (!level)
        return;
    w218x_display_sync(s);
    s->mm[W218X_GEN_INT_STATUS / 4] |= DSP_LINES[dsp].interrupt_status;
    w218x_irq_update(s);
}

/* The core stops before this returns, and other vCPUs may use the device meanwhile. */
static void w218x_dsp_set_reset(W218xState *s, int dsp, bool is_in_reset) {
    if (is_in_reset == s->dsp_in_reset[dsp])
        return;
    s->dsp_in_reset[dsp] = is_in_reset;
    qemu_set_irq(qdev_get_gpio_in_named(DEVICE(s->dsps[dsp]), "RESET", 0), is_in_reset);
}

static void w218x_dsp_update_reset(W218xState *s) {
    for (int i = 0; i < W218X_DSPS; i++)
        w218x_dsp_set_reset(s, i, (s->mm[W218X_RBBM_SOFT_RESET / 4] & DSP_LINES[i].reset) != 0);
}

/*
 * Measured on a W2182: SOFT_RESET_HI silences the chip after a SOFT_RESET_CP without a 2D operation in between, and
 * together with SOFT_RESET_CP after an earlier SOFT_RESET_HI.
 */
static void w218x_handle_host_reset(W218xState *s, bool has_cp) {
    if (s->has_cp_reset || (has_cp && s->has_host_reset))
        s->is_silent = true;
    s->has_host_reset = true;
}

static void w218x_write_soft_reset(W218xState *s, uint32_t value) {
    uint32_t set = value & ~s->held_resets;
    bool has_cp = (set & W218X_RBBM_SOFT_RESET_SOFT_RESET_CP) != 0;

    s->held_resets = value;
    if (set & W218X_RBBM_SOFT_RESET_SOFT_RESET_HI)
        w218x_handle_host_reset(s, has_cp);
    if (has_cp) {
        s->has_cp_reset = true;
        w218x_cp_reset(s);
        w218x_engine_update(s);
    }
    if (set & W218X_RBBM_SOFT_RESET_SOFT_RESET_E2) {
        w218x_2d_reset(s);
        w218x_command_fifo_advance(s);
        w218x_engine_update(s);
    }
    if (value & W218X_RBBM_SOFT_RESET_VIP)
        w218x_vip_reset(s);
    if (value & W218X_RBBM_SOFT_RESET_JPEG)
        w218x_image_path_reset(s);
    if (value & W218X_RBBM_SOFT_RESET_SOFT_RESET_SD)
        w218x_sd_reset_core(s);
    w218x_display_update(s);
    w218x_audio_update(s);
    w218x_dsp_update_reset(s);
}

static void w218x_handle_int0b_discharged(void *opaque) {
    w218x_irq_update(opaque);
}

/*
 * Measured on a W2182: these writes of the host and the second one of the memory DMA block the host. The registers
 * repeat, but only RBBM_CNTL itself takes ones.
 */
bool w218x_is_blocking_write(uint32_t offset, uint32_t value, bool is_host) {
    switch (offset % MM_COPY_BYTES) {
        case W218X_MMREG_150:
            return is_host && (value & MMREG_150_BLOCKING_BITS);
        case W218X_RBBM_CNTL:
            return offset != W218X_RBBM_CNTL && value;
        default:
            return false;
    }
}

/* The first halfword cycle already changes the register; the effects follow the complete register. */
void w218x_mm_write(W218xState *s, uint32_t offset, uint32_t value, bool is_complete) {
    uint32_t block_offset;
    AtiDsp *dsp = w218x_find_dsp(s, offset, &block_offset);

    if (is_complete)
        DEBUG_IO_WRITE(&s->dbg, offset, 4, value);
    if (dsp) {
        if (is_complete)
            ati_dsp_write(dsp, block_offset, value);
        return;
    }
    if (!test_bit(offset / 4, s->mm_known))
        return;

    switch (offset) {
        case W218X_CHIP_ID:
        case W218X_REVISION_ID:
        case W218X_MC_STATUS:
        case W218X_CP_RB_RPTR:
        case W218X_DMA_ACT_DSCRPTR:
        case W218X_RTDMA_VIP_DONE_COUNT:
        case W218X_RTDMA_VIP_DONE_FIFO:
        case W218X_RTDMA_VP_WR_DONE_COUNT:
        case W218X_RTDMA_VP_WR_DONE_FIFO:
        case W218X_MMREG_884:
        case W218X_MMREG_888:
        case W218X_MMREG_1E4:
        case W218X_MMREG_1E8:
        case W218X_MMREG_1F0:
            return;

        case W218X_GEN_INT_STATUS:
            w218x_display_sync(s);
            s->mm[offset / 4] &= ~value;
            w218x_sd_update_interrupt(s);
            w218x_engine_update(s);
            w218x_display_update(s);
            return;

        case W218X_CLK_TEST_CNTL:
            if (is_complete)
                w218x_clock_test_write(s, value);
            return;

        case W218X_GRAPHIC_DB_BUF_CNTL:
        case W218X_OV1_DB_BUF_CNTL:
            w218x_display_sync(s);
            w218x_display_write_latch(s, offset, value);
            w218x_display_update(s);
            return;

        case W218X_TFT_CLI_FRAME_START:
            if (is_complete && (value & W218X_TFT_CLI_FRAME_START_START))
                w218x_display_trigger_frame(s);
            return;

        case W218X_CP_RB_WPTR:
            if (w218x_cp_ignores_write_pointer(s))
                return;
            break;

        case W218X_CP_IB_BUFSZ:
            if (is_complete)
                w218x_cp_start_indirect(s, value);
            return;

        case W218X_DMA_TABLE_ADDR:
            if (is_complete)
                w218x_dma_queue_table(s, value);
            return;

        case W218X_IDCT_RUNS:
            if (is_complete)
                w218x_idct_write_runs(s, value);
            return;

        case W218X_IDCT_LEVELS:
            if (is_complete)
                w218x_idct_write_levels(s, value);
            return;

        case W218X_IDCT_CONTROL:
            if (is_complete)
                w218x_idct_write_control(s, value);
            return;

        case W218X_IDCT_PERF:
            if (is_complete)
                w218x_idct_write_counter(s, value);
            return;

        case W218X_DMA_STATUS:
            if (is_complete)
                w218x_dma_write_status(s, value);
            return;

        case W218X_I2C_CNTL_0:
            if (is_complete)
                w218x_i2c_write_control(s, value);
            return;

        case W218X_I2C_DATA:
            if (is_complete)
                w218x_i2c_write_data(s, value);
            return;

        case W218X_VIP_CAPTURE_CNTL:
            if (is_complete)
                w218x_vip_write_capture_control(s, value);
            return;

        case W218X_VIP_FIFO_STATUS:
            s->mm[offset / 4] &= ~(value & W218X_VIP_FIFO_STATUS_OVERFLOW);
            return;

        case W218X_MMREG_878:
            if (is_complete)
                w218x_vip_write_table_control(s, value);
            return;

        case W218X_FLASH_START:
            if (is_complete)
                w218x_flash_write_start(s, value);
            return;

        case W218X_RTDMA_VIP_STA_ACK:
            w218x_rtdma_acknowledge(s, W218X_RTDMA_VIP, value);
            return;

        case W218X_RTDMA_VP_WR_STA_ACK:
            w218x_image_path_sync(s);
            w218x_rtdma_acknowledge(s, W218X_RTDMA_VP_WR, value);
            return;

        case W218X_RTDMA_VP_RD_STA_ACK:
            w218x_image_path_sync(s);
            w218x_rtdma_acknowledge(s, W218X_RTDMA_VP_RD, value);
            return;

        case W218X_RTDMA_VIP_BUF_STATUS:
            if (is_complete)
                w218x_rtdma_release_buffers(s, W218X_RTDMA_VIP, value);
            return;

        case W218X_RTDMA_VP_WR_BUF_STATUS:
            if (is_complete) {
                w218x_image_path_sync(s);
                w218x_rtdma_release_buffers(s, W218X_RTDMA_VP_WR, value);
            }
            return;

        case W218X_AUDIO_STATUS:
        case W218X_AUDIO_RX_DONE_FIFO ... W218X_AUDIO_RX_CNTL:
        case W218X_AUDIO_TX_BUF_ADDR ... W218X_AUDIO_TX_TIME:
            if (is_complete)
                w218x_audio_write(s, offset, value);
            return;

        case W218X_JM_CONTROL:
        case W218X_JM_QTABLE:
        case W218X_RTDMA_CNTL:
        case W218X_RTDMA_VP_WR_BUF:
        case W218X_RTDMA_VP_WR_BUF_PITCH:
        case W218X_RTDMA_VP_WR_INT_CNTRL:
        case W218X_RTDMA_VP_RD_BUF_PITCH:
        case W218X_RTDMA_VP_RD_INT_CNTRL:
            w218x_image_path_sync(s);
            break;

        case W218X_RBBM_SOFT_RESET:
            w218x_image_path_sync(s);
            w218x_audio_sync(s);
            w218x_display_sync(s);
            break;

        case W218X_PLL_32_I2S_REF_FB_DIV:
        case W218X_PLL_32_I2S_CNTL:
        case W218X_I2S_DAC_CNTL:
        case W218X_AUDIO_CLK_CNTL:
        case W218X_AUDIO_ENABLE:
        case W218X_I2S_FORMAT:
        case W218X_I2S_CLOCK:
        case W218X_PORT2_FORMAT:
        case W218X_PORT2_CLOCK:
        case W218X_SSI_CNTL:
        case W218X_AUDIO_RX_BUF_SIZE:
        case W218X_AUDIO_RX_BUF_ADDR:
        case W218X_AUDIO_TX_BUF_SIZE:
        case W218X_AUDIO_ROUTE_CNTL:
        case W218X_AUDIO_PORT_FLAGS:
            w218x_audio_sync(s);
            break;

        case W218X_TIMER_COUNT:
        case W218X_TIMER_PERIOD:
        case W218X_TIMER_CNTL:
            w218x_audio_sync(s);
            w218x_timer_sync(s);
            break;

        case W218X_PLL_32_REF_FB_DIV:
        case W218X_PLL_32_CNTL:
            w218x_audio_sync(s);
            w218x_clock_sync_reference(s);
            w218x_image_path_sync(s);
            w218x_display_sync(s);
            break;

        case W218X_PLL_REF_FB_DIV:
        case W218X_PLL_CNTL:
        case W218X_PWRMGT_CNTL_2:
        case W218X_SCLK_CNTL:
            w218x_image_path_sync(s);
            w218x_display_sync(s);
            break;

        case W218X_PCLK_SCLK_CNTL:
        case W218X_CRTC_TOTAL:
        case W218X_ACTIVE_V_DISP:
        case W218X_DISP_INT_CNTL:
        case W218X_DISP_CLK_CNTL:
        case W218X_LCD_BACKGROUND_COLOR:
        case W218X_GRAPHIC_CNTL ... W218X_GRAPHIC_BUF_SELECT:
        case W218X_GRAPHIC_PITCH ... W218X_GRAPHIC_V_DISP:
        case W218X_CURSOR1_CNTL ... W218X_GAMMA_SLOPE_BLUE:
        case W218X_DISP_DEBUG:
        case W218X_TFT_CLI_CNTL:
        case W218X_OV1_VIDEO_CNTL ... W218X_OV1_BUF_SELECT:
        case W218X_OV1_BUF_SOURCE ... W218X_OV1_VIDEO_KEY:
            w218x_display_sync(s);
            break;
    }

    s->mm[offset / 4] = value;
    if (!is_complete)
        return;

    if (w218x_2d_has_register(offset)) {
        w218x_2d_handle_write(s, offset, value);
        return;
    }

    switch (offset) {
        case W218X_CIF_CNTL:
            s->active_cif_cntl = value;
            w218x_irq_update(s);
            break;

        case W218X_CIF_IO:
            w218x_irq_update(s);
            break;

        case W218X_GEN_INT_CNTL:
            w218x_irq_update(s);
            w218x_display_update(s);
            break;

        case W218X_RBBM_SOFT_RESET:
            w218x_write_soft_reset(s, value);
            break;

        case W218X_STRAPS:
            s->mm[offset / 4] &= ~W218X_STRAPS_UNK28;
            if (value & W218X_STRAPS_UNK28) {
                s->is_silent = true;
                s->is_silent_until_resetb = true;
            }
            break;

        case W218X_DSP_INT_MASK:
            w218x_irq_update(s);
            break;

        case W218X_PLL_32_I2S_REF_FB_DIV:
        case W218X_PLL_32_I2S_CNTL:
        case W218X_I2S_DAC_CNTL:
        case W218X_AUDIO_CLK_CNTL:
        case W218X_AUDIO_ENABLE:
        case W218X_I2S_FORMAT:
        case W218X_PORT2_FORMAT:
        case W218X_SSI_CNTL:
        case W218X_AUDIO_RX_BUF_SIZE:
        case W218X_TIMER_COUNT:
        case W218X_TIMER_PERIOD:
        case W218X_TIMER_CNTL:
            w218x_audio_update(s);
            break;

        case W218X_AUDIO_ROUTE_CNTL:
            if (value & W218X_AUDIO_ROUTE_CNTL_ROUTE_EN)
                w218x_audio_route_apply(s);
            w218x_audio_update(s);
            break;

        case W218X_RTDMA_VIP_BUF:
            w218x_rtdma_release_all(s, W218X_RTDMA_VIP);
            break;

        case W218X_RTDMA_VP_WR_BUF:
            w218x_rtdma_release_all(s, W218X_RTDMA_VP_WR);
            break;

        case W218X_JM_CONTROL:
            if (value & W218X_JM_CONTROL_JM_SOFT_RESET)
                w218x_image_path_reset_codec(s);
            break;

        case W218X_JM_QTABLE:
            w218x_jpeg_write_table(s, value);
            break;

        case W218X_LCD_BACKGROUND_COLOR:
        case W218X_CURSOR1_CNTL ... W218X_CURSOR2_XY_OFFSET:
        case W218X_GAMMA_CNTL ... W218X_GAMMA_SLOPE_BLUE:
        case W218X_OV1_VIDEO_CNTL ... W218X_OV1_V_PITCH:
        case W218X_OV1_ROTATE ... W218X_OV1_VIDEO_KEY:
            w218x_layers_handle_write(s, offset);
            break;

        case W218X_RTDMA_CNTL:
            s->mm[offset / 4] &= ~W218X_RTDMA_CNTL_START;
            if (value & W218X_RTDMA_CNTL_START)
                w218x_image_path_start(s);
            break;

        case W218X_CIF_WRITE_DBG:
            w218x_irq_update(s);
            w218x_update_int1b(s);
            break;

        case W218X_CIF_CNTL_DBG:
            w218x_cp_update_write_counter(s);
            w218x_update_int1b(s);
            break;

        case W218X_CP_RB_BASE:
            w218x_cp_restart_ring(s);
            break;

        case W218X_CP_RB_CNTL:
        case W218X_CP_RB_WPTR:
            w218x_cp_kick(s);
            break;

        case W218X_CP_RB_RPTR_WR:
            w218x_cp_write_start_pointer(s, value);
            break;

        case W218X_CP_ME_CNTL:
            w218x_cp_write_control(s, value);
            break;

        case W218X_DMA_STALL_CNTL:
            w218x_engine_kick(s);
            break;

        case W218X_SCRATCH_REG0 ... W218X_SCRATCH_REG5:
            w218x_cp_copy_scratch(s, offset);
            break;

        case W218X_CP_CSQ_CNTL:
            w218x_cp_update_queue(s);
            break;

        case W218X_CP_ME_RAM_RADDR:
            s->cp.ram_read_address = value;
            break;

        case W218X_CP_ME_RAM_DATAL:
            w218x_cp_write_ram(s, value);
            break;

        case W218X_WAIT_UNTIL:
            w218x_command_fifo_wait(s, value);
            break;

        case W218X_CLI_OFFSET:
            s->mm[offset / 4] &= ~W218X_CLI_OFFSET_TRIGGER_CLI;
            if (value & W218X_CLI_OFFSET_TRIGGER_CLI)
                w218x_cli_trigger(s);
            break;

        case W218X_CLI_CNTL:
            w218x_cli_update(s);
            w218x_gpio_update(s);
            break;

        case W218X_FLASH_CNTL:
            w218x_flash_update(s);
            break;

        case W218X_VIP_PORT_CONF:
            w218x_vip_handle_port_write(s);
            break;

        case W218X_SD_STATUS:
            w218x_sd_write_status(s, value);
            break;

        case W218X_MMREG_914:
            w218x_sd_update_pins(s);
            break;

        case W218X_GPIO_DATA:
        case W218X_GPIO_DATA2:
        case W218X_GPIO_DATA3:
        case W218X_GPIO_DATA4:
        case W218X_GPIOC_DATA:
        case W218X_GPIO_CNTL1:
        case W218X_GPIO_CNTL3:
        case W218X_GPIO_CNTL5:
        case W218X_GPIO_CNTL6:
        case W218X_GPIOC_CNTL1:
        case W218X_GPIO_FUNC1:
        case W218X_GPIO_FUNC2:
        case W218X_MMREG_47C:
        case W218X_MMREG_480:
        case W218X_MMREG_484:
        case W218X_MMREG_488:
        case W218X_MMREG_4A4:
        case W218X_GENLCD_CNTL3:
        case W218X_CRTC_PS1_ACTIVE:
        case W218X_CRTC_CV4_START:
        case W218X_HW_INT:
        case W218X_PWM_CNTL:
        case W218X_PWM_CNTL2:
        case W218X_PWM_CNTL3:
        case W218X_PWM_CNTL4:
        case W218X_PWM_PERIOD_HI:
            w218x_gpio_update(s);
            break;

        case W218X_MMREG_468:
            w218x_crtc_write_serial_port(s, value);
            w218x_gpio_update(s);
            break;

        case W218X_REFRESH_CNTL:
            w218x_crtc_write_refresh_control(s);
            break;

        case W218X_PLL_32_REF_FB_DIV:
        case W218X_PLL_32_CNTL:
        case W218X_PLL_REF_FB_DIV:
        case W218X_PLL_CNTL:
        case W218X_SCLK_CNTL:
        case W218X_PWRMGT_CNTL:
        case W218X_PWRMGT_CNTL_2:
            w218x_clock_handle_pll2_write(s);
            w218x_power_handle_write(s, offset);
            w218x_clock_update(s);
            break;

        case W218X_VCLK_CNTL:
            w218x_clock_update_camera(s);
            break;

        case W218X_CAMERA_CNTL:
            w218x_clock_update_camera(s);
            w218x_i2c_update(s);
            break;

        case W218X_I2C_PAD:
            w218x_i2c_update(s);
            break;

        case W218X_MMREG_1D4:
        case W218X_MMREG_1D8:
        case W218X_MMREG_1DC:
        case W218X_MMREG_1E0:
        case W218X_MMREG_1EC:
            w218x_memory_update_counter(s, offset);
            break;

        case W218X_MEM_CNTL:
        case W218X_MC_FB_LOCATION:
        case W218X_MEM_EXT_CNTL:
        case W218X_MC_EXT_MEM_LOCATION:
        case W218X_MEM_SDRAM_MODE_REG:
        case W218X_MC_EXT_BLK_CNTL:
            w218x_memory_update(s);
            break;

        case W218X_PCLK_SCLK_CNTL:
        case W218X_CRTC_TOTAL:
        case W218X_ACTIVE_V_DISP:
        case W218X_DISP_INT_CNTL:
        case W218X_DISP_CLK_CNTL:
        case W218X_GRAPHIC_CNTL:
            w218x_display_update(s);
            break;

        case W218X_TFT_CLI_CNTL:
            w218x_display_update(s);
            w218x_lcd_pads_update(s);
            break;

        case W218X_HOST_IF_CNTL:
        case W218X_LCDD_CNTL1:
        case W218X_LCDD_CNTL2:
        case W218X_GENLCD_CNTL1:
        case W218X_GENLCD_CNTL2:
        case W218X_LCD_PAD_OUT:
        case W218X_LCD_PAD_GPIO:
        case W218X_CLIBYP:
        case W218X_CLI_ACCESS_CNTL:
        case W218X_CLI_PAD_OWNER:
        case W218X_CRTC_DCLK:
        case W218X_CRTC_SS:
        case W218X_MMREG_478:
            w218x_lcd_pads_update(s);
            break;
    }
}

static bool mm_latch_starts(const W218xMmLatch *latch, uint32_t offset, uint32_t half) {
    return !latch->halves || latch->offset != offset || (latch->halves & BIT(half));
}

static void w218x_mm_write_half(W218xState *s, uint32_t address, uint16_t value) {
    W218xMmLatch *latch = &s->write_latch;
    uint32_t offset = address & (W218X_MM_SIZE - 4);
    uint32_t half = extract32(address, 1, 1);

    if (mm_latch_starts(latch, offset, half))
        *latch = (W218xMmLatch) { .offset = offset };
    latch->value = deposit32(latch->value, half * HOST_HALFWORD_BITS, HOST_HALFWORD_BITS, value);
    latch->halves |= BIT(half);
    w218x_command_fifo_write_host(s, offset, latch->value, half == 1 || latch->halves == MM_LATCH_FULL);
}

static bool w218x_is_mm(W218xState *s, uint32_t address) {
    return address >> MM_BASE_SHIFT == s->cfg[W218X_CFG_REG_BASE];
}

static enum Swap w218x_get_swap(W218xState *s, uint32_t address) {
    if (w218x_is_mm(s, address))
        return (s->active_cif_cntl & W218X_CIF_CNTL_SWAP_REG) >> W218X_CIF_CNTL_SWAP_REG_SHIFT;
    return (s->active_cif_cntl & W218X_CIF_CNTL_SWAP_FBUF_1) >> W218X_CIF_CNTL_SWAP_FBUF_1_SHIFT;
}

static uint32_t swap_halfword_address(enum Swap swap, uint32_t address) {
    return swap == SWAP_DWORD || swap == SWAP_HALFWORDS ? address ^ 2 : address;
}

static uint16_t swap_halfword(enum Swap swap, uint16_t value) {
    return swap == SWAP_DWORD || swap == SWAP_BYTES ? bswap16(value) : value;
}

static uint32_t swap_dword(enum Swap swap, uint32_t value) {
    switch (swap) {
        case SWAP_NONE:
            return value;
        case SWAP_DWORD:
            return bswap32(value);
        case SWAP_HALFWORDS:
            return ror32(value, HOST_HALFWORD_BITS);
        case SWAP_BYTES:
            return ror32(bswap32(value), HOST_HALFWORD_BITS);
    }
    g_assert_not_reached();
}

static void w218x_write_half(W218xState *s, uint32_t address, uint16_t value) {
    enum Swap swap = w218x_get_swap(s, address);

    address = swap_halfword_address(swap, address & ~1);
    value = swap_halfword(swap, value);
    uint8_t *memory = w218x_get_memory(s, address, 2);
    if (w218x_is_mm(s, address)) {
        w218x_mm_write_half(s, address, value);
    } else if (memory) {
        /* A program that is loaded again stays translated. */
        if (lduw_le_p(memory) != value) {
            stw_le_p(memory, value);
            w218x_memory_written(s, memory, 2);
        }
    } else if (w218x_sd_has_address(s, address)) {
        w218x_sd_write(s, address, value, 2);
    } else {
        DEBUG_GUEST_ERROR(&s->dbg, "write to unmapped address %06X = %04X\n", address, value);
    }
}

static uint32_t w218x_read_memory_dword(W218xState *s, uint32_t address) {
    if (s->mm[W218X_CIF_PF_CNTL / 4] & MEMORY_READ_BROKEN)
        return BROKEN_MEMORY_WORD;

    const uint8_t *memory = w218x_get_memory(s, address, DWORD_BYTES);
    if (memory)
        return ldl_le_p(memory);
    if (w218x_sd_has_address(s, address))
        return w218x_sd_read(s, address);

    uint32_t value = ldl_le_p(w218x_get_unmapped_memory(s, address));
    DEBUG_GUEST_ERROR(&s->dbg, "read from unmapped address %06X = %08X\n", address, value);
    return value;
}

static uint32_t w218x_read_dword(W218xState *s, uint32_t address) {
    uint32_t value = w218x_is_mm(s, address) ? w218x_mm_read(s, address & (W218X_MM_SIZE - DWORD_BYTES))
                                             : w218x_read_memory_dword(s, address);

    return swap_dword(w218x_get_swap(s, address), value);
}

static void w218x_write_byte(W218xState *s, uint32_t address, uint8_t value) {
    enum Swap swap = w218x_get_swap(s, address);
    bool is_byte_swapped = swap == SWAP_DWORD || swap == SWAP_BYTES;

    address = swap_halfword_address(swap, address) ^ (is_byte_swapped ? 1 : 0);
    uint8_t *memory = w218x_get_memory(s, address, 1);
    if (w218x_is_mm(s, address)) {
        s->write_latch.halves = 0;
        w218x_command_fifo_write_host(s, address & (W218X_MM_SIZE - 4), (uint32_t) value << ((address & 3) * 8), true);
    } else if (memory) {
        *memory = value;
        w218x_memory_written(s, memory, 1);
    } else if (w218x_sd_has_address(s, address)) {
        w218x_sd_write(s, address, value, 1);
    } else {
        DEBUG_GUEST_ERROR(&s->dbg, "write to unmapped address %06X = %02X\n", address, value);
    }
}

static uint32_t w218x_rectangle_advance(W218xRectangle *rectangle, uint32_t address) {
    if (address - rectangle->row_address < rectangle->length_bytes)
        return address;
    rectangle->row_address += rectangle->pitch_bytes;
    return rectangle->row_address;
}

static uint32_t wrap_buf_get_size(uint32_t wrap_buf) {
    return WRAP_BLOCK_BYTES << ((wrap_buf & W218X_WRAP_BUF_A_BLOCK_SIZE_A) >> W218X_WRAP_BUF_A_BLOCK_SIZE_A_SHIFT);
}

static uint32_t w218x_wrap_address(uint32_t wrap_buf, uint32_t previous, uint32_t address) {
    uint32_t size = wrap_buf_get_size(wrap_buf);
    uint32_t end = (wrap_buf & W218X_WRAP_BUF_A_OFFSET_ADDR_A) + size;

    return previous < end && address >= end ? address - size : address;
}

static bool w218x_channel_is_advancing(W218xState *s, enum W218xChannelId id) {
    const ChannelConfig *config = &CHANNEL_CONFIGS[id];

    return (s->cfg[W218X_CFG_INTF_CNTL] & config->increment) && !(s->cfg[W218X_CFG_BUS_CNTL] & config->sustain);
}

static void w218x_channel_advance(W218xState *s, enum W218xChannelId id, uint32_t step) {
    const ChannelConfig *config = &CHANNEL_CONFIGS[id];

    if (!w218x_channel_is_advancing(s, id))
        return;

    uint32_t previous = s->channel_address[id];
    uint32_t address = previous + step;

    if (id == W218X_CHANNEL_A && s->rectangle.is_enabled) {
        address = w218x_rectangle_advance(&s->rectangle, address);
    } else if (s->cfg[W218X_CFG_INTF_CNTL] & config->ring) {
        address = w218x_wrap_address(s->mm[config->wrap_buf / 4], previous, address);
    }
    s->channel_address[id] = address & CHIP_ADDRESS_MASK;
}

/* An address mode of BUS_CNTL lasts from the first address write after it is set to the second one. */
static void w218x_channel_update_address_modes(W218xState *s, enum W218xChannelId id) {
    const ChannelConfig *config = &CHANNEL_CONFIGS[id];
    uint8_t modes = s->cfg[W218X_CFG_BUS_CNTL] & config->address_modes;
    uint8_t ended = modes & s->started_address_modes;

    s->cfg[W218X_CFG_BUS_CNTL] &= ~ended;
    s->started_address_modes = (s->started_address_modes | modes) & ~ended;
    if (ended & W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS)
        s->rectangle.is_enabled = false;
    s->cfg[W218X_CFG_INTF_CNTL] &= ~(s->bam_rings & config->ring);
    s->bam_rings &= ~config->ring;
}

/* Measured on a W2182: BAM 3 sets its bit, and the data stay consecutive; on channel B it sets nothing. */
static void w218x_channel_start_bam(W218xState *s, enum W218xChannelId id) {
    const ChannelConfig *config = &CHANNEL_CONFIGS[id];
    uint8_t address_mode = 0;

    if (s->bam == W218X_HOST_INDEX_BAM_WRAP) {
        s->bam_rings |= config->ring & ~s->cfg[W218X_CFG_INTF_CNTL];
        s->cfg[W218X_CFG_INTF_CNTL] |= config->ring;
    } else if (s->bam == W218X_HOST_INDEX_BAM_SUSTAIN) {
        address_mode = config->sustain;
    } else if (s->bam == W218X_HOST_INDEX_BAM_RECTANGLE) {
        address_mode = config->address_modes & W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS;
    }
    s->cfg[W218X_CFG_BUS_CNTL] |= address_mode;
    s->started_address_modes |= address_mode;
}

static void w218x_channel_write_address(W218xState *s, enum W218xChannelId id, uint16_t value) {
    const ChannelConfig *config = &CHANNEL_CONFIGS[id];
    bool is_first = s->index == config->address_index;
    bool is_high_first = (s->cfg[W218X_CFG_CPU_DEFAULTS] & W218X_CFG_CPU_DEFAULTS_PACK_WR_DATA) != 0;

    if (is_first == is_high_first) {
        s->channel_address[id] = deposit32(s->channel_address[id], 16, 8, value);
    } else {
        s->channel_address[id] = deposit32(s->channel_address[id], 0, 16, value);
    }
    if (is_first) {
        s->index = config->address_index + 2;
        return;
    }

    w218x_channel_update_address_modes(s, id);
    w218x_channel_start_bam(s, id);
    if (id == W218X_CHANNEL_A)
        s->rectangle.row_address = s->channel_address[id];
    s->index = (s->cfg[W218X_CFG_CPU_DEFAULTS] & config->index_advance) ? config->data_index : config->address_index;
    s->write_latch.halves = 0;
    s->read_buffers[id].is_open = false;
    s->read_buffers[id].is_high_half = false;
    s->read_polls_left = READ_STATUS_POLLS;
}

/* Measured on a W2182: the window ends before the dword of WRAP_TOP_DIR. */
static uint32_t w218x_map_wrap_window(W218xState *s, enum W218xChannelId id, uint32_t address) {
    const ChannelConfig *config = &CHANNEL_CONFIGS[id];

    if (w218x_is_mm(s, address) || (s->cfg[W218X_CFG_INTF_CNTL] & config->ring))
        return address;

    uint32_t start = (s->mm[W218X_WRAP_START_DIR / 4] & W218X_WRAP_START_DIR_START_ADDR) << 1;
    uint32_t end = (s->mm[W218X_WRAP_TOP_DIR / 4] & W218X_WRAP_TOP_DIR_TOP_ADDR) << 1;
    if (address < (start & ~3) || address >= (end & ~3))
        return address;

    uint32_t wrap_buf = s->mm[config->wrap_buf / 4];
    return (wrap_buf & W218X_WRAP_BUF_A_OFFSET_ADDR_A) + (address & (wrap_buf_get_size(wrap_buf) - 1));
}

static bool w218x_is_high_half_first(W218xState *s, uint8_t order_mask) {
    return s->bam == W218X_HOST_INDEX_BAM_DWORD && (s->cfg[W218X_CFG_CPU_DEFAULTS] & order_mask);
}

/*
 * Measured on a W2182: an access that needs a block held in reset is never answered, and neither is any later one.
 * The write that releases the reset passes.
 */
static void w218x_check_held_blocks(W218xState *s, uint32_t address, bool is_write) {
    bool is_mm = w218x_is_mm(s, address);
    bool is_reset_register = is_mm && (address & (W218X_MM_SIZE - DWORD_BYTES)) == W218X_RBBM_SOFT_RESET;

    if (!is_mm && (s->held_resets & W218X_RBBM_SOFT_RESET_SOFT_RESET_MC))
        s->is_silent = true;
    if (is_mm && is_write && !is_reset_register && (s->held_resets & W218X_RBBM_SOFT_RESET_SOFT_RESET_CP))
        s->is_silent = true;
}

static void w218x_rectangle_set_param(W218xRectangle *rectangle, uint16_t value) {
    rectangle->is_param_expected = false;
    rectangle->pitch_bytes = extract32(value, 0, 8) * RECTANGLE_PITCH_UNIT;
    rectangle->length_bytes = extract32(value, 8, 8) * RECTANGLE_LENGTH_UNIT;
}

/* The last byte of a dword completes it. */
static void w218x_count_write(W218xState *s, uint32_t address, uint32_t bytes) {
    if ((address + bytes) % DWORD_BYTES != 0)
        return;
    if (s->cp.is_counting_host_writes)
        w218x_cp_count_host_write(s, address);
    if (s->is_counting_accesses)
        w218x_memory_count_access(s, address, true);
}

static void w218x_channel_write_data(W218xState *s, enum W218xChannelId id, uint16_t value) {
    if (id == W218X_CHANNEL_A && s->rectangle.is_param_expected) {
        w218x_rectangle_set_param(&s->rectangle, value);
        return;
    }

    uint32_t address = w218x_map_wrap_window(s, id, s->channel_address[id]);
    w218x_check_held_blocks(s, address, true);
    if (s->is_silent)
        return;

    bool is_byte_selected =
        s->bam == W218X_HOST_INDEX_BAM_DWORD && (s->cfg[W218X_CFG_BUS_CNTL] & W218X_CFG_BUS_CNTL_SEL_BE);

    if (s->bam == W218X_HOST_INDEX_BAM_BYTE || is_byte_selected) {
        w218x_write_byte(s, address, value >> ((address & 1) * 8));
        w218x_count_write(s, address, 1);
        w218x_channel_advance(s, id, 1);
        return;
    }

    bool is_high_half_first = w218x_is_high_half_first(s, W218X_CFG_CPU_DEFAULTS_PACK_WR_DATA);
    w218x_write_half(s, is_high_half_first ? address ^ 2 : address, value);
    w218x_count_write(s, address, 2);
    w218x_channel_advance(s, id, 2);
}

/*
 * Measured on a W2182: with this bit a read of channel A that puts another dword into the slot of the last one is never
 * answered, and neither is any later read of the channel. Writes go on.
 */
static bool w218x_channel_is_invalidated(W218xState *s, enum W218xChannelId id, uint32_t dword_address) {
    const W218xReadBuffer *buffer = &s->read_buffers[id];
    uint32_t debug = s->mm[W218X_CIF_READ_DBG / 4];

    return id == W218X_CHANNEL_A && (debug & W218X_CIF_READ_DBG_EN_INVALIDATE_BY_DW_ADDR_CHANGED) &&
        buffer->unread_slot == extract32(dword_address, 2, 1) && buffer->dword_address != dword_address;
}

/* A dword whose second half is not read yet stays in the buffer: reading a register twice has side effects. */
static bool w218x_channel_sample(W218xState *s, enum W218xChannelId id) {
    W218xReadBuffer *buffer = &s->read_buffers[id];
    uint32_t dword_address = s->channel_address[id] & ~(DWORD_BYTES - 1);
    uint32_t address = w218x_map_wrap_window(s, id, dword_address);
    uint32_t slot = extract32(dword_address, 2, 1);

    w218x_check_held_blocks(s, address, false);
    if (w218x_channel_is_invalidated(s, id, dword_address))
        buffer->is_hung = true;
    if (s->is_silent || buffer->is_hung)
        return false;
    if (!buffer->is_open || buffer->dword_address != dword_address) {
        buffer->dwords[slot] = w218x_read_dword(s, address);
        if (s->is_counting_accesses)
            w218x_memory_count_access(s, address, false);
    }
    buffer->dword_address = dword_address;
    buffer->unread_slot = slot;
    buffer->is_open = true;
    return true;
}

static void w218x_channel_fetch(W218xState *s, enum W218xChannelId id) {
    s->read_buffers[id].is_unread = w218x_channel_sample(s, id);
}

/* With WAITb the bus waits for the dword. A prefetch does not work for registers. */
static bool w218x_channel_needs_no_poll(W218xState *s, enum W218xChannelId id) {
    bool is_waitb_used = !(s->cfg[W218X_CFG_BUS_CNTL] & W218X_CFG_BUS_CNTL_DIS_WAITB);
    bool is_prefetching = (s->cfg[W218X_CFG_STATUS] & W218X_CFG_STATUS_EN_PRE_FETCH) ||
        (id == W218X_CHANNEL_A && s->bam == W218X_HOST_INDEX_BAM_PREFETCH);

    return is_waitb_used || (is_prefetching && !w218x_is_mm(s, s->channel_address[id]));
}

/* Measured on a W2182: the window returns the last dword of the slot if the addressed one was not fetched. */
static uint16_t w218x_channel_read_data(W218xState *s, enum W218xChannelId id) {
    W218xReadBuffer *buffer = &s->read_buffers[id];
    uint32_t address = s->channel_address[id];
    uint32_t slot = extract32(address, 2, 1);
    bool is_byte = s->bam == W218X_HOST_INDEX_BAM_BYTE;
    bool is_advancing = w218x_channel_is_advancing(s, id);
    bool is_high_half = is_advancing ? extract32(address, 1, 1) : buffer->is_high_half;
    bool is_low_byte = is_byte && is_advancing && !(address & 1);
    bool is_last_cycle = is_high_half && !is_low_byte;
    uint32_t half = is_high_half ^ w218x_is_high_half_first(s, W218X_CFG_CPU_DEFAULTS_UNPACK_RD_DATA);

    if (!buffer->is_unread && w218x_channel_needs_no_poll(s, id))
        w218x_channel_fetch(s, id);
    if (is_last_cycle)
        buffer->is_open = false;
    buffer->is_unread = false;
    buffer->is_high_half = !buffer->is_high_half;
    s->is_fetch_blocked = false;
    s->read_polls_left = READ_STATUS_POLLS;
    w218x_channel_advance(s, id, is_byte ? 1 : 2);
    return extract32(buffer->dwords[slot], half * HOST_HALFWORD_BITS, HOST_HALFWORD_BITS);
}

static void w218x_reset_registers(W218xState *s) {
    for (int i = 0; i < W218X_DSPS; i++)
        w218x_dsp_set_reset(s, i, true);
    memset(s->mm, 0, sizeof(s->mm));
    for (size_t i = 0; i < ARRAY_SIZE(MM_RESET_VALUES); i++)
        s->mm[MM_RESET_VALUES[i].offset / 4] = MM_RESET_VALUES[i].value;
    s->active_cif_cntl = s->mm[W218X_CIF_CNTL / 4];
    memcpy(s->cfg, CFG_RESET_VALUES, sizeof(s->cfg));
    memset(s->channel_address, 0, sizeof(s->channel_address));
    s->started_address_modes = 0;
    s->bam_rings = 0;
    s->rectangle = (W218xRectangle) { };
    s->scratch_high_half = false;
    w218x_power_reset(s);
    s->reference_base_ns = w218x_clock_get_ns(s);
    s->reference_base_ticks = 0;
    s->timer_base_tick = 0;
    s->timer_stopped_phase = 0;
    s->is_pll2_running = false;
    s->is_counting_accesses = false;
    s->index = 0;
    s->bam = W218X_HOST_INDEX_BAM_DWORD;
    s->read_polls_left = READ_STATUS_POLLS;
    s->is_status_read_last = false;
    s->is_fetch_blocked = false;
    s->is_silent = s->is_silent_until_resetb;
    s->has_cp_reset = false;
    s->has_host_reset = false;
    s->held_resets = 0;
    s->write_latch.halves = 0;
    memset(s->read_buffers, 0, sizeof(s->read_buffers));
    timer_del(&s->cli.timer);
    w218x_engine_reset(s);
    w218x_i2c_reset(s);
    s->vip.is_started = false;
    s->panel = (W218xPanel) { };
    w218x_vip_reset(s);
    w218x_flash_reset(s);
    w218x_image_path_reset(s);
    s->idct = (W218xIdct) { };
    w218x_audio_reset(s);
    w218x_sd_reset(s);
    w218x_layers_reset(s);
    w218x_clock_update(s);
    w218x_irq_update(s);
    w218x_update_int1b(s);
    w218x_memory_update(s);
    for (int i = 0; i < W218X_DSPS; i++)
        device_cold_reset(DEVICE(s->dsps[i]));
    w218x_dsp_update_reset(s);
}

static uint16_t w218x_scratch_read(W218xState *s) {
    uint32_t scratch = s->mm[W218X_SCRATCH_REG0 / 4];
    uint32_t half = s->scratch_high_half;

    if (!(s->cfg[W218X_CFG_CPU_DEFAULTS] & W218X_CFG_CPU_DEFAULTS_ACCESS_SCRATCH_REG))
        return extract32(scratch, 0, 8);
    s->scratch_high_half = !s->scratch_high_half;
    return extract32(scratch, half * HOST_HALFWORD_BITS, HOST_HALFWORD_BITS);
}

static uint8_t w218x_read_interface_control(W218xState *s) {
    uint8_t value = s->cfg[W218X_CFG_INTF_CNTL];

    for (int i = 0; i < W218X_CHANNELS; i++) {
        uint8_t ready = CHANNEL_CONFIGS[i].ready;
        value = s->read_buffers[i].is_unread ? (value | ready) : (value & ~ready);
    }
    return value;
}

static uint8_t w218x_cfg_read(W218xState *s) {
    switch (s->index) {
        case W218X_CFG_INTF_CNTL:
            return w218x_read_interface_control(s);
        case W218X_CFG_STATUS:
            return s->cfg[W218X_CFG_STATUS] | WRITE_FIFO_EMPTY | W218X_CFG_STATUS_FBUF_WR_PIPE_EMP |
                (w218x_power_get_reported_mode(s) << W218X_CFG_STATUS_SYSTEM_PWM_MODE_SHIFT);
        case W218X_CFG_BUS_CNTL:
            if (s->cfg[W218X_CFG_CPU_DEFAULTS] & W218X_CFG_CPU_DEFAULTS_UPDATE_RECTANGLE_PARAM)
                return s->cfg[W218X_CFG_BUS_CNTL] | W218X_CFG_BUS_CNTL_UPDATE_RECTANGLE_PARAM_W;
            return s->cfg[W218X_CFG_BUS_CNTL];
        case W218X_CFG_PM4_RPTR:
            return s->mm[W218X_CP_RB_RPTR / 4] & W218X_CFG_PM4_RPTR_PM4_RPTR;
        default:
            return s->cfg[s->index];
    }
}

static void w218x_cfg_write(W218xState *s, uint8_t value) {
    DEBUG_LOG(&s->dbg, "config %02X = %02X\n", s->index, value);

    switch (s->index) {
        case W218X_CFG_STATUS:
            if (value & W218X_CFG_STATUS_SOFT_RESET)
                w218x_reset_registers(s);
            s->index = W218X_CFG_STATUS;
            s->cfg[W218X_CFG_STATUS] = value & (W218X_CFG_STATUS_SOFT_RESET | W218X_CFG_STATUS_EN_PRE_FETCH);
            break;

        case W218X_CFG_REG_BASE:
            s->cfg[s->index] = value;
            break;

        case W218X_CFG_INTF_CNTL:
            s->cfg[s->index] = value;
            s->bam_rings = 0;
            break;

        case W218X_CFG_CPU_DEFAULTS:
            /* Measured on a W2182: UPDATE_RECTANGLE_PARAM stays set; the W2250 TRM clears it after the parameters. */
            s->cfg[s->index] = value | (s->cfg[s->index] & W218X_CFG_CPU_DEFAULTS_UPDATE_RECTANGLE_PARAM);
            break;

        case W218X_CFG_BUS_CNTL:
            s->cfg[s->index] = value & ~W218X_CFG_BUS_CNTL_UPDATE_RECTANGLE_PARAM_W;
            s->rectangle.is_param_expected = (value & W218X_CFG_BUS_CNTL_UPDATE_RECTANGLE_PARAM_W) != 0;
            s->rectangle.is_enabled = (value & W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS) != 0;
            s->started_address_modes = 0;
            break;

        default:
            DEBUG_GUEST_ERROR(&s->dbg, "config write ignored: %02X = %02X\n", s->index, value);
            break;
    }
}

/*
 * Measured on a W2182: only polling the status port starts a fetch, and none starts before a fetched dword is read.
 * The second poll samples the dword, a later one reports it.
 * That dword is reported to its own channel for an address of the same slot, and to the other channel always.
 */
static bool w218x_poll_read_ready(W218xState *s) {
    for (int i = 0; i < W218X_CHANNELS; i++) {
        const W218xReadBuffer *buffer = &s->read_buffers[i];

        if (buffer->is_unread) {
            bool is_selected = s->index == CHANNEL_CONFIGS[i].data_index;
            return !is_selected || buffer->unread_slot == extract32(s->channel_address[i], 2, 1);
        }
    }
    if (s->is_silent || s->is_fetch_blocked)
        return false;

    for (int i = 0; i < W218X_CHANNELS; i++) {
        if (s->index != CHANNEL_CONFIGS[i].data_index)
            continue;
        if (w218x_is_mm(s, s->channel_address[i]) && (w218x_command_fifo_holds_host(s) || w218x_dma_holds_host(s)))
            return false;
        if (s->read_polls_left) {
            s->read_polls_left--;
            if (READ_STATUS_POLLS - s->read_polls_left == READ_SAMPLE_POLLS)
                w218x_channel_sample(s, i);
            return false;
        }
        w218x_channel_fetch(s, i);
        return s->read_buffers[i].is_unread;
    }
    return false;
}

/* Measured on a W2182: BAM 7 reads back as 0. */
static uint16_t w218x_host_read_status(W218xState *s) {
    uint16_t status = s->index & W218X_HOST_INDEX_INDEX;

    if (s->bam != W218X_HOST_INDEX_BAM_WORD)
        status |= s->bam;
    if (w218x_poll_read_ready(s))
        status |= W218X_HOST_INDEX_INDEX4_RD_DATA_RDY;
    return status;
}

/* Measured on a W2182: a configuration read right after a status read blocks the fetch of the next indirect read. */
static uint16_t w218x_host_read_cfg(W218xState *s, bool is_after_status_read) {
    if (is_after_status_read)
        s->is_fetch_blocked = true;
    return s->index == W218X_CFG_SCRATCH ? w218x_scratch_read(s) : w218x_cfg_read(s);
}

static void w218x_log_missing_supply(W218xState *s, const PowerInput *input) {
    PinNet *net = pin_supply_get_net(input->supply);

    if (!power_input_is_on(input)) {
        DEBUG_LOG(&s->dbg, "host access without power: %s = %u mV, net '%s'\n", input->spec->name,
            pin_supply_get(input->supply), net ? pin_net_get_label(net) : "none");
    }
}

static bool w218x_is_host_connected(W218xState *s) {
    if (!s->is_powered) {
        w218x_log_missing_supply(s, &s->vddc);
        w218x_log_missing_supply(s, &s->vddr1);
        return false;
    }
    return !s->reset_active && !w218x_lcd_is_bypassed(s);
}

static uint64_t w218x_host_read(void *opaque, hwaddr addr, unsigned _size) {
    W218xState *s = opaque;

    if (!w218x_is_host_connected(s))
        return UINT16_MAX;
    w218x_engine_sync(s);
    w218x_power_handle_host_access(s, addr == HOST_INDEX_ADDRESS);

    bool is_after_status_read = s->is_status_read_last;
    s->is_status_read_last = addr == HOST_INDEX_ADDRESS;
    if (addr == HOST_INDEX_ADDRESS)
        return w218x_host_read_status(s);

    switch (s->index) {
        case W218X_CFG_IND_DATA_A_0:
            return w218x_channel_read_data(s, W218X_CHANNEL_A);
        case W218X_CFG_IND_DATA_B_0:
            return w218x_channel_read_data(s, W218X_CHANNEL_B);
        default:
            return w218x_host_read_cfg(s, is_after_status_read);
    }
}

static void w218x_host_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    W218xState *s = opaque;

    if (!w218x_is_host_connected(s))
        return;
    w218x_engine_sync(s);
    w218x_power_handle_host_access(s, false);
    if (addr == HOST_INDEX_ADDRESS) {
        s->index = value & W218X_HOST_INDEX_INDEX;
        s->index |= (value & W218X_HOST_INDEX_INDEX4_RD_DATA_RDY) ? BIT(HOST_INDEX4_SHIFT) : 0;
        s->bam = value & W218X_HOST_INDEX_BAM;
        s->scratch_high_half = false;
        return;
    }

    s->is_status_read_last = false;
    switch (s->index) {
        case W218X_CFG_IND_ADDR_A_0:
        case W218X_CFG_IND_ADDR_A_2:
            w218x_channel_write_address(s, W218X_CHANNEL_A, value);
            break;
        case W218X_CFG_IND_ADDR_B_0:
        case W218X_CFG_IND_ADDR_B_2:
            w218x_channel_write_address(s, W218X_CHANNEL_B, value);
            break;
        case W218X_CFG_IND_DATA_A_0:
            w218x_channel_write_data(s, W218X_CHANNEL_A, value);
            break;
        case W218X_CFG_IND_DATA_B_0:
            w218x_channel_write_data(s, W218X_CHANNEL_B, value);
            break;
        default:
            w218x_cfg_write(s, value);
            break;
    }
}

static const MemoryRegionOps w218x_host_ops = {
    .read = w218x_host_read,
    .write = w218x_host_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void w218x_handle_resetb(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->reset_active = level == 0;
    if (!s->reset_active)
        return;
    s->is_silent_until_resetb = false;
    w218x_reset_registers(s);
}

static void w218x_reset(DeviceState *dev) {
    W218xState *s = W218X(dev);

    memset(s->cp.ram_lo, 0, sizeof(s->cp.ram_lo));
    memset(s->cp.ram_hi, 0, sizeof(s->cp.ram_hi));
    s->cp.regs = (W218xCpRegs) { };
    s->is_silent_until_resetb = false;
    w218x_sd_power_on(s);
    w218x_reset_registers(s);
    w218x_memory_clear(s);
    qemu_set_irq(s->waitb_out, PIN_NET_RELEASED);
}

/* W2282 Technical Reference Manual, tables 5.5 and 5.7. */
static const PowerInputSpec w218x_vddc = {
    .name = "VDDC",
    .min_mv = 1080,
    .max_mv = 1650,
    .absolute_max_mv = 1650,
};

static const PowerInputSpec w218x_vddr1 = {
    .name = "VDDR1",
    .min_mv = 1350,
    .max_mv = 3600,
    .absolute_max_mv = 3600,
};

static const PowerInputSpec w218x_i_vdd = {
    .name = "I_VDD",
    .min_mv = 1700,
    .max_mv = 1950,
    .absolute_max_mv = 1950,
};

static void w218x_handle_supply(PowerInput *input) {
    W218xState *s = W218X(input->dev);
    bool was_powered = s->is_powered;

    s->is_powered = power_input_is_on(&s->vddc) && power_input_is_on(&s->vddr1);
    if (was_powered && !s->is_powered)
        w218x_reset(input->dev);
}

static void w218x_handle_sdram_supply(PowerInput *input) {
    W218xState *s = W218X(input->dev);

    w218x_memory_update(s);
    if (!power_input_is_on(input))
        w218x_sdram_clear(s);
}

/*
 * A DSP polls this count in a loop. Work that is due may change it. Other registers change in groups, so their reads
 * need the BQL.
 */
static bool w218x_can_read_without_bql(W218xState *s, uint32_t reg) {
    return reg == W218X_RTDMA_VP_WR_DONE_COUNT && !qatomic_read(&s->engine.has_work) && !w218x_image_path_is_due(s);
}

static uint32_t w218x_read_without_bql(W218xState *s, uint32_t reg) {
    uint32_t value = qatomic_read(&s->mm[reg / 4]) | w218x_get_semaphore_read_bus(s, NULL);

    DEBUG_IO_READ(&s->dbg, reg, 4, value);
    return value;
}

/* Measured on a W2182: CHIP_ID reads 0 on the bus of the media DSPs. */
static uint32_t w218x_read_with_bql(W218xState *s, uint32_t reg) {
    BQL_LOCK_GUARD();
    w218x_engine_sync(s);
    return reg == W218X_CHIP_ID ? 0 : w218x_mm_read(s, reg);
}

/* The MM registers on the bus of the media DSPs */
static uint64_t w218x_dsp_registers_read(void *opaque, hwaddr offset, unsigned size) {
    W218xState *s = opaque;
    uint32_t reg = offset & ~3;
    uint32_t value = w218x_can_read_without_bql(s, reg) ? w218x_read_without_bql(s, reg) : w218x_read_with_bql(s, reg);

    return extract32(value, (offset & 3) * 8, size * 8);
}

/* Measured on a W2182: outside of the DSP blocks a narrow store repeats its value over the whole register. */
static uint32_t w218x_widen_dsp_store(W218xState *s, uint32_t offset, uint32_t value, unsigned size) {
    uint32_t block_offset;
    AtiDsp *dsp = w218x_find_dsp(s, offset, &block_offset);

    if (dsp)
        return ati_dsp_widen_store(dsp, block_offset, value, size);
    return value * (UINT32_MAX / MAKE_64BIT_MASK(0, size * 8));
}

static void w218x_dsp_registers_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    W218xState *s = opaque;

    BQL_LOCK_GUARD();
    w218x_engine_sync(s);
    w218x_mm_write(s, offset & ~3, w218x_widen_dsp_store(s, offset, value, size), true);
}

static const MemoryRegionOps w218x_dsp_registers_ops = {
    .read = w218x_dsp_registers_read,
    .write = w218x_dsp_registers_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};

static bool w218x_realize_dsps(W218xState *s, Error **errp) {
    for (int i = 0; i < W218X_DSPS; i++) {
        DeviceState *dsp = DEVICE(s->dsps[i]);

        qdev_prop_set_uint8(dsp, "index", i);
        object_property_set_link(OBJECT(dsp), "memory", OBJECT(&s->memory), &error_abort);
        object_property_set_link(OBJECT(dsp), "registers", OBJECT(&s->dsp_registers), &error_abort);
        qdev_connect_clock_in(dsp, "SCLK", s->sclk);
        if (!qdev_realize(dsp, NULL, errp))
            return false;
        qdev_connect_gpio_out_named(dsp, "INT", 0, qdev_get_gpio_in_named(DEVICE(s), "DSP_INT", i));
    }
    return true;
}

static void w218x_realize(DeviceState *dev, Error **errp) {
    W218xState *s = W218X(dev);

    s->mm_known = bitmap_new(W218X_MM_COUNT);
    for (size_t i = 0; i < w218x_debug_regs.count; i++)
        set_bit(w218x_debug_regs.regs[i].offset / 4, s->mm_known);
    debug_channel_init_device_regs(&s->dbg, dev, &w218x_debug_regs);
    w218x_sd_realize(s);
    if (w218x_memory_realize(s, errp))
        w218x_realize_dsps(s, errp);
}

static void w218x_unrealize(DeviceState *dev) {
    W218xState *s = W218X(dev);

    timer_del(&s->int0b_timer);
    timer_del(&s->engine.timer);
    timer_del(&s->cli.timer);
    timer_del(&s->i2c.timer);
    timer_del(&s->scan.timer);
    timer_del(&s->vip.line_timer);
    timer_del(&s->flash.edge_timer);
    timer_del(&s->image_path.timer);
    timer_del(&s->gpio.pwm_timer);
    timer_del(&s->audio.timer);
    timer_del(&s->power.timer);
    w218x_sd_unrealize(s);
    g_free(s->mm_known);
    debug_channel_cleanup(&s->dbg);
}

static void w218x_init_host(W218xState *s, DeviceState *dev) {
    static const char *const data_lines[] = {
        "DQ0", "DQ1", "DQ2", "DQ3", "DQ4", "DQ5", "DQ6", "DQ7",
        "DQ8", "DQ9", "DQ10", "DQ11", "DQ12", "DQ13", "DQ14", "DQ15",
    };
    static const char *const address_lines[] = { "AD0" };
    const MemoryBusPins pins = {
        .select = "CSB",
        .write_enable = "WEB",
        .output_enable = "OEB",
        .wait = "WAITB",
        .data_lines = data_lines,
        .data_lines_count = ARRAY_SIZE(data_lines),
        .address_lines = address_lines,
        .address_lines_count = ARRAY_SIZE(address_lines),
    };

    qdev_init_gpio_out_named(dev, &s->waitb_out, "WAITB", 1);
    memory_region_init_io(&s->host, OBJECT(dev), &w218x_host_ops, s, "w218x-host", HOST_SIZE);
    memory_bus_port_init(&s->host_port, dev, "HOST", &s->host, &pins);
}

static void w218x_init(Object *obj) {
    W218xState *s = W218X(obj);
    DeviceState *dev = DEVICE(obj);

    power_input_init(&s->vddc, dev, &w218x_vddc, w218x_handle_supply);
    power_input_init(&s->vddr1, dev, &w218x_vddr1, w218x_handle_supply);
    power_input_init(&s->i_vdd, dev, &w218x_i_vdd, w218x_handle_sdram_supply);
    qdev_init_gpio_in_named(dev, w218x_handle_resetb, "RESETB", 1);
    qdev_init_gpio_out_named(dev, &s->int0b_out, "INT0B", 1);
    qdev_init_gpio_out_named(dev, &s->int1b_out, "INT1B", 1);
    timer_init_ns(&s->int0b_timer, QEMU_CLOCK_VIRTUAL, w218x_handle_int0b_discharged, s);
    w218x_lcd_pads_init(s);
    w218x_init_host(s, dev);
    w218x_gpio_init(s);
    w218x_power_init(s);
    w218x_display_init(s);
    w218x_cli_init(s);
    w218x_i2c_init(s);
    w218x_vip_init(s);
    w218x_flash_init(s);
    w218x_image_path_init(s);
    w218x_audio_init(s);
    w218x_sd_init(s);
    s->vip0clko = qdev_init_clock_out(dev, "VIP0CLKO");
    s->sclk = qdev_init_clock_out(dev, "SCLK");
    w218x_memory_init(s);
    memory_region_init_io(&s->dsp_registers, obj, &w218x_dsp_registers_ops, s, "w218x-dsp-registers", W218X_MM_SIZE);
    memory_region_enable_lockless_io(&s->dsp_registers);
    for (int i = 0; i < W218X_DSPS; i++) {
        char *name = g_strdup_printf("DSP%d", i);

        s->dsps[i] = ATI_DSP(object_new(TYPE_ATI_DSP));
        DEVICE(s->dsps[i])->id = name;
        object_property_add_child(obj, name, OBJECT(s->dsps[i]));
        object_unref(OBJECT(s->dsps[i]));
    }
    qdev_init_gpio_in_named(dev, w218x_handle_dsp_interrupt, "DSP_INT", W218X_DSPS);
    w218x_engine_init(s);
}

static void w218x_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    SSITargetClass *tc = SSI_TARGET_CLASS(klass);

    dc->realize = w218x_realize;
    dc->unrealize = w218x_unrealize;
    device_class_set_legacy_reset(dc, w218x_reset);
    tc->transfer = w218x_lcd_bypass_transfer;
    tc->transfer_block = w218x_lcd_bypass_transfer_block;
    PIN_LEVEL_SOURCE_CLASS(klass)->get_level = w218x_gpio_get_waveform_level;
    w218x_audio_route_class_init(klass);
}

static const TypeInfo w218x_types[] = {
    {
        .name = TYPE_W218X,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(W218xState),
        .instance_init = w218x_init,
        .class_init = w218x_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_SSI_TARGET },
            { TYPE_I2S_SINK },
            { TYPE_I2S_SOURCE },
            { TYPE_PIN_LEVEL_SOURCE },
            { }
        },
    },
};

DEFINE_TYPES(w218x_types)
