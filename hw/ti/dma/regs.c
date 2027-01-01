#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue dma_dma_csdp_data_type_values[] = {
    {"S8",  DMA_CSDP_DATA_TYPE_S8},
    {"S16", DMA_CSDP_DATA_TYPE_S16},
    {"S32", DMA_CSDP_DATA_TYPE_S32},
};

static const DebugRegValue dma_dma_csdp_src_values[] = {
    {"EMIFF",       DMA_CSDP_SRC_EMIFF},
    {"EMIFS",       DMA_CSDP_SRC_EMIFS},
    {"IMIF",        DMA_CSDP_SRC_IMIF},
    {"TIPB",        DMA_CSDP_SRC_TIPB},
    {"LOCAL",       DMA_CSDP_SRC_LOCAL},
    {"TIPB_MPUI",   DMA_CSDP_SRC_TIPB_MPUI},
};

static const DebugRegValue dma_dma_csdp_src_burst_en_values[] = {
    {"SINGLE",  DMA_CSDP_SRC_BURST_EN_SINGLE},
    {"BURST_4", DMA_CSDP_SRC_BURST_EN_BURST_4},
};

static const DebugRegValue dma_dma_csdp_dst_values[] = {
    {"EMIFF",       DMA_CSDP_DST_EMIFF},
    {"EMIFS",       DMA_CSDP_DST_EMIFS},
    {"IMIF",        DMA_CSDP_DST_IMIF},
    {"TIPB",        DMA_CSDP_DST_TIPB},
    {"LOCAL",       DMA_CSDP_DST_LOCAL},
    {"TIPB_MPUI",   DMA_CSDP_DST_TIPB_MPUI},
};

static const DebugRegValue dma_dma_csdp_dst_burst_en_values[] = {
    {"SINGLE",  DMA_CSDP_DST_BURST_EN_SINGLE},
    {"BURST_4", DMA_CSDP_DST_BURST_EN_BURST_4},
};

static const DebugRegField dma_csdp_fields[] = {
    {"DATA_TYPE",       DMA_CSDP_DATA_TYPE,     DMA_CSDP_DATA_TYPE_SHIFT,       dma_dma_csdp_data_type_values,      ARRAY_SIZE(dma_dma_csdp_data_type_values)},
    {"SRC",             DMA_CSDP_SRC,           DMA_CSDP_SRC_SHIFT,             dma_dma_csdp_src_values,            ARRAY_SIZE(dma_dma_csdp_src_values)},
    {"SRC_PACK",        DMA_CSDP_SRC_PACK,      DMA_CSDP_SRC_PACK_SHIFT,        NULL,                               0},
    {"SRC_BURST_EN",    DMA_CSDP_SRC_BURST_EN,  DMA_CSDP_SRC_BURST_EN_SHIFT,    dma_dma_csdp_src_burst_en_values,   ARRAY_SIZE(dma_dma_csdp_src_burst_en_values)},
    {"DST",             DMA_CSDP_DST,           DMA_CSDP_DST_SHIFT,             dma_dma_csdp_dst_values,            ARRAY_SIZE(dma_dma_csdp_dst_values)},
    {"DST_PACK",        DMA_CSDP_DST_PACK,      DMA_CSDP_DST_PACK_SHIFT,        NULL,                               0},
    {"DST_BURST_EN",    DMA_CSDP_DST_BURST_EN,  DMA_CSDP_DST_BURST_EN_SHIFT,    dma_dma_csdp_dst_burst_en_values,   ARRAY_SIZE(dma_dma_csdp_dst_burst_en_values)},
};

static const DebugRegValue dma_dma_ccr_sync_values[] = {
    {"NONE",            DMA_CCR_SYNC_NONE},
    {"MCSI1_TX",        DMA_CCR_SYNC_MCSI1_TX},
    {"MCSI1_RX",        DMA_CCR_SYNC_MCSI1_RX},
    {"I2C_RX",          DMA_CCR_SYNC_I2C_RX},
    {"I2C_TX",          DMA_CCR_SYNC_I2C_TX},
    {"EXT_DMA_REQ0",    DMA_CCR_SYNC_EXT_DMA_REQ0},
    {"EXT_DMA_REQ1",    DMA_CCR_SYNC_EXT_DMA_REQ1},
    {"MICROWIRE_TX",    DMA_CCR_SYNC_MICROWIRE_TX},
    {"MCBSP1_TX",       DMA_CCR_SYNC_MCBSP1_TX},
    {"MCBSP1_RX",       DMA_CCR_SYNC_MCBSP1_RX},
    {"MCBSP3_TX",       DMA_CCR_SYNC_MCBSP3_TX},
    {"MCBSP3_RX",       DMA_CCR_SYNC_MCBSP3_RX},
    {"UART1_TX",        DMA_CCR_SYNC_UART1_TX},
    {"UART1_RX",        DMA_CCR_SYNC_UART1_RX},
    {"UART2_TX",        DMA_CCR_SYNC_UART2_TX},
    {"UART2_RX",        DMA_CCR_SYNC_UART2_RX},
    {"MCBSP2_TX",       DMA_CCR_SYNC_MCBSP2_TX},
    {"MCBSP2_RX",       DMA_CCR_SYNC_MCBSP2_RX},
    {"UART3_TX",        DMA_CCR_SYNC_UART3_TX},
    {"UART3_RX",        DMA_CCR_SYNC_UART3_RX},
    {"CAMERA_RX",       DMA_CCR_SYNC_CAMERA_RX},
    {"MMC_TX",          DMA_CCR_SYNC_MMC_TX},
    {"MMC_RX",          DMA_CCR_SYNC_MMC_RX},
    {"USB_FUNC_RX0",    DMA_CCR_SYNC_USB_FUNC_RX0},
    {"USB_FUNC_RX1",    DMA_CCR_SYNC_USB_FUNC_RX1},
    {"USB_FUNC_RX2",    DMA_CCR_SYNC_USB_FUNC_RX2},
    {"USB_FUNC_TX0",    DMA_CCR_SYNC_USB_FUNC_TX0},
    {"USB_FUNC_TX1",    DMA_CCR_SYNC_USB_FUNC_TX1},
    {"USB_FUNC_TX2",    DMA_CCR_SYNC_USB_FUNC_TX2},
};

static const DebugRegValue dma_dma_ccr_fs_values[] = {
    {"ELEMENT", DMA_CCR_FS_ELEMENT},
    {"FRAME",   DMA_CCR_FS_FRAME},
};

static const DebugRegValue dma_dma_ccr_prio_values[] = {
    {"LOW",     DMA_CCR_PRIO_LOW},
    {"HIGH",    DMA_CCR_PRIO_HIGH},
};

static const DebugRegValue dma_dma_ccr_src_amode_values[] = {
    {"CONSTANT",        DMA_CCR_SRC_AMODE_CONSTANT},
    {"POST_INC",        DMA_CCR_SRC_AMODE_POST_INC},
    {"SINGLE_INDEX",    DMA_CCR_SRC_AMODE_SINGLE_INDEX},
    {"DOUBLE_INDEX",    DMA_CCR_SRC_AMODE_DOUBLE_INDEX},
};

static const DebugRegValue dma_dma_ccr_dst_amode_values[] = {
    {"CONSTANT",        DMA_CCR_DST_AMODE_CONSTANT},
    {"POST_INC",        DMA_CCR_DST_AMODE_POST_INC},
    {"SINGLE_INDEX",    DMA_CCR_DST_AMODE_SINGLE_INDEX},
    {"DOUBLE_INDEX",    DMA_CCR_DST_AMODE_DOUBLE_INDEX},
};

static const DebugRegField dma_ccr_fields[] = {
    {"SYNC",        DMA_CCR_SYNC,       DMA_CCR_SYNC_SHIFT,         dma_dma_ccr_sync_values,        ARRAY_SIZE(dma_dma_ccr_sync_values)},
    {"FS",          DMA_CCR_FS,         DMA_CCR_FS_SHIFT,           dma_dma_ccr_fs_values,          ARRAY_SIZE(dma_dma_ccr_fs_values)},
    {"PRIO",        DMA_CCR_PRIO,       DMA_CCR_PRIO_SHIFT,         dma_dma_ccr_prio_values,        ARRAY_SIZE(dma_dma_ccr_prio_values)},
    {"EN",          DMA_CCR_EN,         DMA_CCR_EN_SHIFT,           NULL,                           0},
    {"AUTO_INIT",   DMA_CCR_AUTO_INIT,  DMA_CCR_AUTO_INIT_SHIFT,    NULL,                           0},
    {"REPEAT",      DMA_CCR_REPEAT,     DMA_CCR_REPEAT_SHIFT,       NULL,                           0},
    {"END_PROG",    DMA_CCR_END_PROG,   DMA_CCR_END_PROG_SHIFT,     NULL,                           0},
    {"SRC_AMODE",   DMA_CCR_SRC_AMODE,  DMA_CCR_SRC_AMODE_SHIFT,    dma_dma_ccr_src_amode_values,   ARRAY_SIZE(dma_dma_ccr_src_amode_values)},
    {"DST_AMODE",   DMA_CCR_DST_AMODE,  DMA_CCR_DST_AMODE_SHIFT,    dma_dma_ccr_dst_amode_values,   ARRAY_SIZE(dma_dma_ccr_dst_amode_values)},
};

static const DebugRegField dma_cicr_fields[] = {
    {"TOUT_IE",     DMA_CICR_TOUT_IE,   DMA_CICR_TOUT_IE_SHIFT,     NULL,   0},
    {"DROP_IE",     DMA_CICR_DROP_IE,   DMA_CICR_DROP_IE_SHIFT,     NULL,   0},
    {"HALF_IE",     DMA_CICR_HALF_IE,   DMA_CICR_HALF_IE_SHIFT,     NULL,   0},
    {"FRAME_IE",    DMA_CICR_FRAME_IE,  DMA_CICR_FRAME_IE_SHIFT,    NULL,   0},
    {"LAST_IE",     DMA_CICR_LAST_IE,   DMA_CICR_LAST_IE_SHIFT,     NULL,   0},
    {"BLOCK_IE",    DMA_CICR_BLOCK_IE,  DMA_CICR_BLOCK_IE_SHIFT,    NULL,   0},
};

static const DebugRegField dma_csr_fields[] = {
    {"TOUT",        DMA_CSR_TOUT,       DMA_CSR_TOUT_SHIFT,         NULL,   0},
    {"DROP",        DMA_CSR_DROP,       DMA_CSR_DROP_SHIFT,         NULL,   0},
    {"HALF",        DMA_CSR_HALF,       DMA_CSR_HALF_SHIFT,         NULL,   0},
    {"FRAME",       DMA_CSR_FRAME,      DMA_CSR_FRAME_SHIFT,        NULL,   0},
    {"LAST",        DMA_CSR_LAST,       DMA_CSR_LAST_SHIFT,         NULL,   0},
    {"BLOCK",       DMA_CSR_BLOCK,      DMA_CSR_BLOCK_SHIFT,        NULL,   0},
    {"SYNC",        DMA_CSR_SYNC,       DMA_CSR_SYNC_SHIFT,         NULL,   0},
    {"ALT_STATUS",  DMA_CSR_ALT_STATUS, DMA_CSR_ALT_STATUS_SHIFT,   NULL,   0},
};

static const DebugRegValue dma_dma_lcd_ctrl_frame_mode_values[] = {
    {"ONE_BUFFER",  DMA_LCD_CTRL_FRAME_MODE_ONE_BUFFER},
    {"TWO_BUFFERS", DMA_LCD_CTRL_FRAME_MODE_TWO_BUFFERS},
};

static const DebugRegValue dma_dma_lcd_ctrl_lcd_source_values[] = {
    {"EMIFF",   DMA_LCD_CTRL_LCD_SOURCE_EMIFF},
    {"IMIF",    DMA_LCD_CTRL_LCD_SOURCE_IMIF},
};

static const DebugRegField dma_lcd_ctrl_fields[] = {
    {"FRAME_MODE",          DMA_LCD_CTRL_FRAME_MODE,        DMA_LCD_CTRL_FRAME_MODE_SHIFT,          dma_dma_lcd_ctrl_frame_mode_values, ARRAY_SIZE(dma_dma_lcd_ctrl_frame_mode_values)},
    {"FRAME_IT_IE",         DMA_LCD_CTRL_FRAME_IT_IE,       DMA_LCD_CTRL_FRAME_IT_IE_SHIFT,         NULL,                               0},
    {"BUS_ERROR_IT_IE",     DMA_LCD_CTRL_BUS_ERROR_IT_IE,   DMA_LCD_CTRL_BUS_ERROR_IT_IE_SHIFT,     NULL,                               0},
    {"FRAME_1_IT_COND",     DMA_LCD_CTRL_FRAME_1_IT_COND,   DMA_LCD_CTRL_FRAME_1_IT_COND_SHIFT,     NULL,                               0},
    {"FRAME_2_IT_COND",     DMA_LCD_CTRL_FRAME_2_IT_COND,   DMA_LCD_CTRL_FRAME_2_IT_COND_SHIFT,     NULL,                               0},
    {"BUS_ERROR_IT_COND",   DMA_LCD_CTRL_BUS_ERROR_IT_COND, DMA_LCD_CTRL_BUS_ERROR_IT_COND_SHIFT,   NULL,                               0},
    {"LCD_SOURCE",          DMA_LCD_CTRL_LCD_SOURCE,        DMA_LCD_CTRL_LCD_SOURCE_SHIFT,          dma_dma_lcd_ctrl_lcd_source_values, ARRAY_SIZE(dma_dma_lcd_ctrl_lcd_source_values)},
};

static const DebugRegValue dma_dma_gcr_free_values[] = {
    {"SUSPEND", DMA_GCR_FREE_SUSPEND},
    {"RUN",     DMA_GCR_FREE_RUN},
};

static const DebugRegField dma_gcr_fields[] = {
    {"FREE",            DMA_GCR_FREE,           DMA_GCR_FREE_SHIFT,             dma_dma_gcr_free_values,    ARRAY_SIZE(dma_dma_gcr_free_values)},
    {"AUTOGATING_ON",   DMA_GCR_AUTOGATING_ON,  DMA_GCR_AUTOGATING_ON_SHIFT,    NULL,                       0},
};

static const DebugReg dma_regs[] = {
    {"CSDP0",           DMA_CSDP0,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP1",           DMA_CSDP1,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP2",           DMA_CSDP2,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP3",           DMA_CSDP3,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP4",           DMA_CSDP4,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP5",           DMA_CSDP5,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP6",           DMA_CSDP6,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP7",           DMA_CSDP7,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CSDP8",           DMA_CSDP8,          dma_csdp_fields,        ARRAY_SIZE(dma_csdp_fields)},
    {"CCR0",            DMA_CCR0,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR1",            DMA_CCR1,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR2",            DMA_CCR2,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR3",            DMA_CCR3,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR4",            DMA_CCR4,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR5",            DMA_CCR5,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR6",            DMA_CCR6,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR7",            DMA_CCR7,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CCR8",            DMA_CCR8,           dma_ccr_fields,         ARRAY_SIZE(dma_ccr_fields)},
    {"CICR0",           DMA_CICR0,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR1",           DMA_CICR1,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR2",           DMA_CICR2,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR3",           DMA_CICR3,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR4",           DMA_CICR4,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR5",           DMA_CICR5,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR6",           DMA_CICR6,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR7",           DMA_CICR7,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CICR8",           DMA_CICR8,          dma_cicr_fields,        ARRAY_SIZE(dma_cicr_fields)},
    {"CSR0",            DMA_CSR0,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR1",            DMA_CSR1,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR2",            DMA_CSR2,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR3",            DMA_CSR3,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR4",            DMA_CSR4,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR5",            DMA_CSR5,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR6",            DMA_CSR6,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR7",            DMA_CSR7,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSR8",            DMA_CSR8,           dma_csr_fields,         ARRAY_SIZE(dma_csr_fields)},
    {"CSSA_L0",         DMA_CSSA_L0,        NULL,                   0},
    {"CSSA_L1",         DMA_CSSA_L1,        NULL,                   0},
    {"CSSA_L2",         DMA_CSSA_L2,        NULL,                   0},
    {"CSSA_L3",         DMA_CSSA_L3,        NULL,                   0},
    {"CSSA_L4",         DMA_CSSA_L4,        NULL,                   0},
    {"CSSA_L5",         DMA_CSSA_L5,        NULL,                   0},
    {"CSSA_L6",         DMA_CSSA_L6,        NULL,                   0},
    {"CSSA_L7",         DMA_CSSA_L7,        NULL,                   0},
    {"CSSA_L8",         DMA_CSSA_L8,        NULL,                   0},
    {"CSSA_U0",         DMA_CSSA_U0,        NULL,                   0},
    {"CSSA_U1",         DMA_CSSA_U1,        NULL,                   0},
    {"CSSA_U2",         DMA_CSSA_U2,        NULL,                   0},
    {"CSSA_U3",         DMA_CSSA_U3,        NULL,                   0},
    {"CSSA_U4",         DMA_CSSA_U4,        NULL,                   0},
    {"CSSA_U5",         DMA_CSSA_U5,        NULL,                   0},
    {"CSSA_U6",         DMA_CSSA_U6,        NULL,                   0},
    {"CSSA_U7",         DMA_CSSA_U7,        NULL,                   0},
    {"CSSA_U8",         DMA_CSSA_U8,        NULL,                   0},
    {"CDSA_L0",         DMA_CDSA_L0,        NULL,                   0},
    {"CDSA_L1",         DMA_CDSA_L1,        NULL,                   0},
    {"CDSA_L2",         DMA_CDSA_L2,        NULL,                   0},
    {"CDSA_L3",         DMA_CDSA_L3,        NULL,                   0},
    {"CDSA_L4",         DMA_CDSA_L4,        NULL,                   0},
    {"CDSA_L5",         DMA_CDSA_L5,        NULL,                   0},
    {"CDSA_L6",         DMA_CDSA_L6,        NULL,                   0},
    {"CDSA_L7",         DMA_CDSA_L7,        NULL,                   0},
    {"CDSA_L8",         DMA_CDSA_L8,        NULL,                   0},
    {"CDSA_U0",         DMA_CDSA_U0,        NULL,                   0},
    {"CDSA_U1",         DMA_CDSA_U1,        NULL,                   0},
    {"CDSA_U2",         DMA_CDSA_U2,        NULL,                   0},
    {"CDSA_U3",         DMA_CDSA_U3,        NULL,                   0},
    {"CDSA_U4",         DMA_CDSA_U4,        NULL,                   0},
    {"CDSA_U5",         DMA_CDSA_U5,        NULL,                   0},
    {"CDSA_U6",         DMA_CDSA_U6,        NULL,                   0},
    {"CDSA_U7",         DMA_CDSA_U7,        NULL,                   0},
    {"CDSA_U8",         DMA_CDSA_U8,        NULL,                   0},
    {"CEN0",            DMA_CEN0,           NULL,                   0},
    {"CEN1",            DMA_CEN1,           NULL,                   0},
    {"CEN2",            DMA_CEN2,           NULL,                   0},
    {"CEN3",            DMA_CEN3,           NULL,                   0},
    {"CEN4",            DMA_CEN4,           NULL,                   0},
    {"CEN5",            DMA_CEN5,           NULL,                   0},
    {"CEN6",            DMA_CEN6,           NULL,                   0},
    {"CEN7",            DMA_CEN7,           NULL,                   0},
    {"CEN8",            DMA_CEN8,           NULL,                   0},
    {"CFN0",            DMA_CFN0,           NULL,                   0},
    {"CFN1",            DMA_CFN1,           NULL,                   0},
    {"CFN2",            DMA_CFN2,           NULL,                   0},
    {"CFN3",            DMA_CFN3,           NULL,                   0},
    {"CFN4",            DMA_CFN4,           NULL,                   0},
    {"CFN5",            DMA_CFN5,           NULL,                   0},
    {"CFN6",            DMA_CFN6,           NULL,                   0},
    {"CFN7",            DMA_CFN7,           NULL,                   0},
    {"CFN8",            DMA_CFN8,           NULL,                   0},
    {"CFI0",            DMA_CFI0,           NULL,                   0},
    {"CFI1",            DMA_CFI1,           NULL,                   0},
    {"CFI2",            DMA_CFI2,           NULL,                   0},
    {"CFI3",            DMA_CFI3,           NULL,                   0},
    {"CFI4",            DMA_CFI4,           NULL,                   0},
    {"CFI5",            DMA_CFI5,           NULL,                   0},
    {"CFI6",            DMA_CFI6,           NULL,                   0},
    {"CFI7",            DMA_CFI7,           NULL,                   0},
    {"CFI8",            DMA_CFI8,           NULL,                   0},
    {"CEI0",            DMA_CEI0,           NULL,                   0},
    {"CEI1",            DMA_CEI1,           NULL,                   0},
    {"CEI2",            DMA_CEI2,           NULL,                   0},
    {"CEI3",            DMA_CEI3,           NULL,                   0},
    {"CEI4",            DMA_CEI4,           NULL,                   0},
    {"CEI5",            DMA_CEI5,           NULL,                   0},
    {"CEI6",            DMA_CEI6,           NULL,                   0},
    {"CEI7",            DMA_CEI7,           NULL,                   0},
    {"CEI8",            DMA_CEI8,           NULL,                   0},
    {"CPC0",            DMA_CPC0,           NULL,                   0},
    {"CPC1",            DMA_CPC1,           NULL,                   0},
    {"CPC2",            DMA_CPC2,           NULL,                   0},
    {"CPC3",            DMA_CPC3,           NULL,                   0},
    {"CPC4",            DMA_CPC4,           NULL,                   0},
    {"CPC5",            DMA_CPC5,           NULL,                   0},
    {"CPC6",            DMA_CPC6,           NULL,                   0},
    {"CPC7",            DMA_CPC7,           NULL,                   0},
    {"CPC8",            DMA_CPC8,           NULL,                   0},
    {"LCD_CTRL",        DMA_LCD_CTRL,       dma_lcd_ctrl_fields,    ARRAY_SIZE(dma_lcd_ctrl_fields)},
    {"LCD_TOP_F1_L",    DMA_LCD_TOP_F1_L,   NULL,                   0},
    {"LCD_TOP_F1_U",    DMA_LCD_TOP_F1_U,   NULL,                   0},
    {"LCD_BOT_F1_L",    DMA_LCD_BOT_F1_L,   NULL,                   0},
    {"LCD_BOT_F1_U",    DMA_LCD_BOT_F1_U,   NULL,                   0},
    {"LCD_TOP_F2_L",    DMA_LCD_TOP_F2_L,   NULL,                   0},
    {"LCD_TOP_F2_U",    DMA_LCD_TOP_F2_U,   NULL,                   0},
    {"LCD_BOT_F2_L",    DMA_LCD_BOT_F2_L,   NULL,                   0},
    {"LCD_BOT_F2_U",    DMA_LCD_BOT_F2_U,   NULL,                   0},
    {"GCR",             DMA_GCR,            dma_gcr_fields,         ARRAY_SIZE(dma_gcr_fields)},
};

const DebugRegs ti_dma_debug_regs = {
    .regs = dma_regs,
    .count = ARRAY_SIZE(dma_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
