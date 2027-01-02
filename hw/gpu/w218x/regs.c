#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField w218x_chip_id_fields[] = {
    { "VENDOR_ID",  W218X_CHIP_ID_VENDOR_ID,    W218X_CHIP_ID_VENDOR_ID_SHIFT,  NULL,   0 },
    { "DEVICE_ID",  W218X_CHIP_ID_DEVICE_ID,    W218X_CHIP_ID_DEVICE_ID_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_revision_id_fields[] = {
    { "MINOR_REV_ID",   W218X_REVISION_ID_MINOR_REV_ID, W218X_REVISION_ID_MINOR_REV_ID_SHIFT,   NULL,   0 },
    { "MAJOR_REV_ID",   W218X_REVISION_ID_MAJOR_REV_ID, W218X_REVISION_ID_MAJOR_REV_ID_SHIFT,   NULL,   0 },
    { "UNK8",           W218X_REVISION_ID_UNK8,         W218X_REVISION_ID_UNK8_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_wrap_buf_a_fields[] = {
    { "OFFSET_ADDR_A",  W218X_WRAP_BUF_A_OFFSET_ADDR_A, W218X_WRAP_BUF_A_OFFSET_ADDR_A_SHIFT,   NULL,   0 },
    { "BLOCK_SIZE_A",   W218X_WRAP_BUF_A_BLOCK_SIZE_A,  W218X_WRAP_BUF_A_BLOCK_SIZE_A_SHIFT,    NULL,   0 },
    { "UNK27",          W218X_WRAP_BUF_A_UNK27,         W218X_WRAP_BUF_A_UNK27_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_wrap_buf_b_fields[] = {
    { "OFFSET_ADDR_B",  W218X_WRAP_BUF_B_OFFSET_ADDR_B, W218X_WRAP_BUF_B_OFFSET_ADDR_B_SHIFT,   NULL,   0 },
    { "BLOCK_SIZE_B",   W218X_WRAP_BUF_B_BLOCK_SIZE_B,  W218X_WRAP_BUF_B_BLOCK_SIZE_B_SHIFT,    NULL,   0 },
    { "UNK27",          W218X_WRAP_BUF_B_UNK27,         W218X_WRAP_BUF_B_UNK27_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_wrap_top_dir_fields[] = {
    { "TOP_ADDR",   W218X_WRAP_TOP_DIR_TOP_ADDR,    W218X_WRAP_TOP_DIR_TOP_ADDR_SHIFT,  NULL,   0 },
    { "UNK23",      W218X_WRAP_TOP_DIR_UNK23,       W218X_WRAP_TOP_DIR_UNK23_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_wrap_start_dir_fields[] = {
    { "START_ADDR", W218X_WRAP_START_DIR_START_ADDR,    W218X_WRAP_START_DIR_START_ADDR_SHIFT,  NULL,   0 },
    { "UNK23",      W218X_WRAP_START_DIR_UNK23,         W218X_WRAP_START_DIR_UNK23_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_cif_cntl_fields[] = {
    { "SWAP_REG",                           W218X_CIF_CNTL_SWAP_REG,                            W218X_CIF_CNTL_SWAP_REG_SHIFT,                          NULL,   0 },
    { "SWAP_FBUF_1",                        W218X_CIF_CNTL_SWAP_FBUF_1,                         W218X_CIF_CNTL_SWAP_FBUF_1_SHIFT,                       NULL,   0 },
    { "SWAP_FBUF_2",                        W218X_CIF_CNTL_SWAP_FBUF_2,                         W218X_CIF_CNTL_SWAP_FBUF_2_SHIFT,                       NULL,   0 },
    { "SWAP_FBUF_3",                        W218X_CIF_CNTL_SWAP_FBUF_3,                         W218X_CIF_CNTL_SWAP_FBUF_3_SHIFT,                       NULL,   0 },
    { "PMI_INT_DISABLE",                    W218X_CIF_CNTL_PMI_INT_DISABLE,                     W218X_CIF_CNTL_PMI_INT_DISABLE_SHIFT,                   NULL,   0 },
    { "PMI_SCHMEN_DISABLE",                 W218X_CIF_CNTL_PMI_SCHMEN_DISABLE,                  W218X_CIF_CNTL_PMI_SCHMEN_DISABLE_SHIFT,                NULL,   0 },
    { "INTB_OE",                            W218X_CIF_CNTL_INTB_OE,                             W218X_CIF_CNTL_INTB_OE_SHIFT,                           NULL,   0 },
    { "EN_WAIT_TO_COMPENSATE_DQ_PROP_DLY",  W218X_CIF_CNTL_EN_WAIT_TO_COMPENSATE_DQ_PROP_DLY,   W218X_CIF_CNTL_EN_WAIT_TO_COMPENSATE_DQ_PROP_DLY_SHIFT, NULL,   0 },
    { "COMPENSATE_WAIT_RD_SIZE",            W218X_CIF_CNTL_COMPENSATE_WAIT_RD_SIZE,             W218X_CIF_CNTL_COMPENSATE_WAIT_RD_SIZE_SHIFT,           NULL,   0 },
    { "WAIT_ASSERTED_TIMEOUT_VAL",          W218X_CIF_CNTL_WAIT_ASSERTED_TIMEOUT_VAL,           W218X_CIF_CNTL_WAIT_ASSERTED_TIMEOUT_VAL_SHIFT,         NULL,   0 },
    { "WAIT_MASKED_VAL",                    W218X_CIF_CNTL_WAIT_MASKED_VAL,                     W218X_CIF_CNTL_WAIT_MASKED_VAL_SHIFT,                   NULL,   0 },
    { "EN_WAIT_TIMEOUT",                    W218X_CIF_CNTL_EN_WAIT_TIMEOUT,                     W218X_CIF_CNTL_EN_WAIT_TIMEOUT_SHIFT,                   NULL,   0 },
    { "EN_ONE_CLK_SETUP_BEFORE_WAIT",       W218X_CIF_CNTL_EN_ONE_CLK_SETUP_BEFORE_WAIT,        W218X_CIF_CNTL_EN_ONE_CLK_SETUP_BEFORE_WAIT_SHIFT,      NULL,   0 },
    { "INTERRUPT_ACTIVE_HIGH",              W218X_CIF_CNTL_INTERRUPT_ACTIVE_HIGH,               W218X_CIF_CNTL_INTERRUPT_ACTIVE_HIGH_SHIFT,             NULL,   0 },
    { "EN_OVERWRITE_STRAPS",                W218X_CIF_CNTL_EN_OVERWRITE_STRAPS,                 W218X_CIF_CNTL_EN_OVERWRITE_STRAPS_SHIFT,               NULL,   0 },
    { "STRAP_WAIT_ACTIVE_HI",               W218X_CIF_CNTL_STRAP_WAIT_ACTIVE_HI,                W218X_CIF_CNTL_STRAP_WAIT_ACTIVE_HI_SHIFT,              NULL,   0 },
    { "LAT_BUSY_COUNT",                     W218X_CIF_CNTL_LAT_BUSY_COUNT,                      W218X_CIF_CNTL_LAT_BUSY_COUNT_SHIFT,                    NULL,   0 },
    { "LAT_RD_PM4_SCLK_BUSY",               W218X_CIF_CNTL_LAT_RD_PM4_SCLK_BUSY,                W218X_CIF_CNTL_LAT_RD_PM4_SCLK_BUSY_SHIFT,              NULL,   0 },
    { "DIS_SYSTEM_BITS",                    W218X_CIF_CNTL_DIS_SYSTEM_BITS,                     W218X_CIF_CNTL_DIS_SYSTEM_BITS_SHIFT,                   NULL,   0 },
    { "DIS_MR",                             W218X_CIF_CNTL_DIS_MR,                              W218X_CIF_CNTL_DIS_MR_SHIFT,                            NULL,   0 },
    { "ENDIANESS_BOUNDARY_IN_16BIT",        W218X_CIF_CNTL_ENDIANESS_BOUNDARY_IN_16BIT,         W218X_CIF_CNTL_ENDIANESS_BOUNDARY_IN_16BIT_SHIFT,       NULL,   0 },
    { "EN_BYPASS_FBUF_READ_REQ",            W218X_CIF_CNTL_EN_BYPASS_FBUF_READ_REQ,             W218X_CIF_CNTL_EN_BYPASS_FBUF_READ_REQ_SHIFT,           NULL,   0 },
    { "EN_MASK_WRITE_OP_DURING_SUSPEND",    W218X_CIF_CNTL_EN_MASK_WRITE_OP_DURING_SUSPEND,     W218X_CIF_CNTL_EN_MASK_WRITE_OP_DURING_SUSPEND_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_cfgreg_base_fields[] = {
    { "CFGREG_BASE",    W218X_CFGREG_BASE_CFGREG_BASE,  W218X_CFGREG_BASE_CFGREG_BASE_SHIFT,    NULL,   0 },
    { "UNK24",          W218X_CFGREG_BASE_UNK24,        W218X_CFGREG_BASE_UNK24_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_cif_io_fields[] = {
    { "DQ_SRP",         W218X_CIF_IO_DQ_SRP,            W218X_CIF_IO_DQ_SRP_SHIFT,          NULL,   0 },
    { "DQ_SRN",         W218X_CIF_IO_DQ_SRN,            W218X_CIF_IO_DQ_SRN_SHIFT,          NULL,   0 },
    { "DQ_SP",          W218X_CIF_IO_DQ_SP,             W218X_CIF_IO_DQ_SP_SHIFT,           NULL,   0 },
    { "DQ_SN",          W218X_CIF_IO_DQ_SN,             W218X_CIF_IO_DQ_SN_SHIFT,           NULL,   0 },
    { "WAITB_SRP",      W218X_CIF_IO_WAITB_SRP,         W218X_CIF_IO_WAITB_SRP_SHIFT,       NULL,   0 },
    { "WAITB_SRN",      W218X_CIF_IO_WAITB_SRN,         W218X_CIF_IO_WAITB_SRN_SHIFT,       NULL,   0 },
    { "WAITB_SP",       W218X_CIF_IO_WAITB_SP,          W218X_CIF_IO_WAITB_SP_SHIFT,        NULL,   0 },
    { "WAITB_SN",       W218X_CIF_IO_WAITB_SN,          W218X_CIF_IO_WAITB_SN_SHIFT,        NULL,   0 },
    { "INTB_SRP",       W218X_CIF_IO_INTB_SRP,          W218X_CIF_IO_INTB_SRP_SHIFT,        NULL,   0 },
    { "INTB_SRN",       W218X_CIF_IO_INTB_SRN,          W218X_CIF_IO_INTB_SRN_SHIFT,        NULL,   0 },
    { "INTB_SP",        W218X_CIF_IO_INTB_SP,           W218X_CIF_IO_INTB_SP_SHIFT,         NULL,   0 },
    { "INTB_SN",        W218X_CIF_IO_INTB_SN,           W218X_CIF_IO_INTB_SN_SHIFT,         NULL,   0 },
    { "EN_INTB_PD",     W218X_CIF_IO_EN_INTB_PD,        W218X_CIF_IO_EN_INTB_PD_SHIFT,      NULL,   0 },
    { "DIS_IO_PD_CNTL", W218X_CIF_IO_DIS_IO_PD_CNTL,    W218X_CIF_IO_DIS_IO_PD_CNTL_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cif_read_dbg_fields[] = {
    { "CIF_READ_DBG_REZERVED_1_0",          W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_1_0,           W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_1_0_SHIFT,             NULL,   0 },
    { "CIF_READ_DBG_REZERVED_2",            W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_2,             W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_2_SHIFT,               NULL,   0 },
    { "RST_RD_BURST_ID",                    W218X_CIF_READ_DBG_RST_RD_BURST_ID,                     W218X_CIF_READ_DBG_RST_RD_BURST_ID_SHIFT,                       NULL,   0 },
    { "DIS_RD_BURST_ID",                    W218X_CIF_READ_DBG_DIS_RD_BURST_ID,                     W218X_CIF_READ_DBG_DIS_RD_BURST_ID_SHIFT,                       NULL,   0 },
    { "EN_BLOCK_RD_WHEN_PACKER_IS_NOT_EMP", W218X_CIF_READ_DBG_EN_BLOCK_RD_WHEN_PACKER_IS_NOT_EMP,  W218X_CIF_READ_DBG_EN_BLOCK_RD_WHEN_PACKER_IS_NOT_EMP_SHIFT,    NULL,   0 },
    { "CIF_READ_DBG_REZERVED_6",            W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_6,             W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_6_SHIFT,               NULL,   0 },
    { "RBBM_CHRNCY_DIS",                    W218X_CIF_READ_DBG_RBBM_CHRNCY_DIS,                     W218X_CIF_READ_DBG_RBBM_CHRNCY_DIS_SHIFT,                       NULL,   0 },
    { "RBBM_RD_AFTER_WR_LAT",               W218X_CIF_READ_DBG_RBBM_RD_AFTER_WR_LAT,                W218X_CIF_READ_DBG_RBBM_RD_AFTER_WR_LAT_SHIFT,                  NULL,   0 },
    { "DIS_BE_DURING_RD",                   W218X_CIF_READ_DBG_DIS_BE_DURING_RD,                    W218X_CIF_READ_DBG_DIS_BE_DURING_RD_SHIFT,                      NULL,   0 },
    { "ONE_CLK_INVALIDATE_PULSE",           W218X_CIF_READ_DBG_ONE_CLK_INVALIDATE_PULSE,            W218X_CIF_READ_DBG_ONE_CLK_INVALIDATE_PULSE_SHIFT,              NULL,   0 },
    { "EN_CHNL_PRIORITY",                   W218X_CIF_READ_DBG_EN_CHNL_PRIORITY,                    W218X_CIF_READ_DBG_EN_CHNL_PRIORITY_SHIFT,                      NULL,   0 },
    { "RST_READ_PATH_A_PLS",                W218X_CIF_READ_DBG_RST_READ_PATH_A_PLS,                 W218X_CIF_READ_DBG_RST_READ_PATH_A_PLS_SHIFT,                   NULL,   0 },
    { "RST_READ_PATH_B_PLS",                W218X_CIF_READ_DBG_RST_READ_PATH_B_PLS,                 W218X_CIF_READ_DBG_RST_READ_PATH_B_PLS_SHIFT,                   NULL,   0 },
    { "DIS_REG_RD_FETCH_TRIG",              W218X_CIF_READ_DBG_DIS_REG_RD_FETCH_TRIG,               W218X_CIF_READ_DBG_DIS_REG_RD_FETCH_TRIG_SHIFT,                 NULL,   0 },
    { "CIF_READ_DBG_REZERVED_16",           W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_16,            W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_16_SHIFT,              NULL,   0 },
    { "CIF_READ_DBG_REZERVED_17",           W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_17,            W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_17_SHIFT,              NULL,   0 },
    { "DIS_DIR_WRAP",                       W218X_CIF_READ_DBG_DIS_DIR_WRAP,                        W218X_CIF_READ_DBG_DIS_DIR_WRAP_SHIFT,                          NULL,   0 },
    { "DIS_RING_BUF_TO_FORCE_DEC",          W218X_CIF_READ_DBG_DIS_RING_BUF_TO_FORCE_DEC,           W218X_CIF_READ_DBG_DIS_RING_BUF_TO_FORCE_DEC_SHIFT,             NULL,   0 },
    { "DIS_ADDR_COMP_IN_DIRMODE",           W218X_CIF_READ_DBG_DIS_ADDR_COMP_IN_DIRMODE,            W218X_CIF_READ_DBG_DIS_ADDR_COMP_IN_DIRMODE_SHIFT,              NULL,   0 },
    { "CLR_W",                              W218X_CIF_READ_DBG_CLR_W,                               W218X_CIF_READ_DBG_CLR_W_SHIFT,                                 NULL,   0 },
    { "ERR_RD_TAG_IS_3",                    W218X_CIF_READ_DBG_ERR_RD_TAG_IS_3,                     W218X_CIF_READ_DBG_ERR_RD_TAG_IS_3_SHIFT,                       NULL,   0 },
    { "ERR_LOAD_WHEN_FUL_A",                W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_A,                 W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_A_SHIFT,                   NULL,   0 },
    { "ERR_LOAD_WHEN_FUL_B",                W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_B,                 W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_B_SHIFT,                   NULL,   0 },
    { "DIS_UNTRIG_RD_CYLE",                 W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYLE,                  W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYLE_SHIFT,                    NULL,   0 },
    { "DIS_UNTRIG_RD_CYCLE_INVAL_CNTL",     W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYCLE_INVAL_CNTL,      W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYCLE_INVAL_CNTL_SHIFT,        NULL,   0 },
    { "EN_INVALIDATE_BY_WR_TO_IND_ADDR",    W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_ADDR,     W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_ADDR_SHIFT,       NULL,   0 },
    { "EN_INVALIDATE_BY_UPPER_BYTE",        W218X_CIF_READ_DBG_EN_INVALIDATE_BY_UPPER_BYTE,         W218X_CIF_READ_DBG_EN_INVALIDATE_BY_UPPER_BYTE_SHIFT,           NULL,   0 },
    { "EN_INVALIDATE_BY_WR_TO_IND_DATA",    W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_DATA,     W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_DATA_SHIFT,       NULL,   0 },
    { "EN_INVALIDATE_BY_DW_ADDR_CHANGED",   W218X_CIF_READ_DBG_EN_INVALIDATE_BY_DW_ADDR_CHANGED,    W218X_CIF_READ_DBG_EN_INVALIDATE_BY_DW_ADDR_CHANGED_SHIFT,      NULL,   0 },
    { "DIS_WAIT_INVALIDATE_COND",           W218X_CIF_READ_DBG_DIS_WAIT_INVALIDATE_COND,            W218X_CIF_READ_DBG_DIS_WAIT_INVALIDATE_COND_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_cif_write_dbg_fields[] = {
    { "PACKER_TIMEOUT_COUNT",               W218X_CIF_WRITE_DBG_PACKER_TIMEOUT_COUNT,               W218X_CIF_WRITE_DBG_PACKER_TIMEOUT_COUNT_SHIFT,                 NULL,   0 },
    { "EN_UPPER_LOAD_COND",                 W218X_CIF_WRITE_DBG_EN_UPPER_LOAD_COND,                 W218X_CIF_WRITE_DBG_EN_UPPER_LOAD_COND_SHIFT,                   NULL,   0 },
    { "EN_CHNL_CHANGE_COND",                W218X_CIF_WRITE_DBG_EN_CHNL_CHANGE_COND,                W218X_CIF_WRITE_DBG_EN_CHNL_CHANGE_COND_SHIFT,                  NULL,   0 },
    { "DIS_ADDR_COMP_COND",                 W218X_CIF_WRITE_DBG_DIS_ADDR_COMP_COND,                 W218X_CIF_WRITE_DBG_DIS_ADDR_COMP_COND_SHIFT,                   NULL,   0 },
    { "DIS_LOAD_SAME_BYTE_ADDR_COND",       W218X_CIF_WRITE_DBG_DIS_LOAD_SAME_BYTE_ADDR_COND,       W218X_CIF_WRITE_DBG_DIS_LOAD_SAME_BYTE_ADDR_COND_SHIFT,         NULL,   0 },
    { "DIS_TIMEOUT_COND",                   W218X_CIF_WRITE_DBG_DIS_TIMEOUT_COND,                   W218X_CIF_WRITE_DBG_DIS_TIMEOUT_COND_SHIFT,                     NULL,   0 },
    { "DIS_TIMEOUT_DURING_RBBM",            W218X_CIF_WRITE_DBG_DIS_TIMEOUT_DURING_RBBM,            W218X_CIF_WRITE_DBG_DIS_TIMEOUT_DURING_RBBM_SHIFT,              NULL,   0 },
    { "DIS_PACKER_FUL_DURING_RBBM_TIMEOUT", W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_DURING_RBBM_TIMEOUT, W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_DURING_RBBM_TIMEOUT_SHIFT,   NULL,   0 },
    { "EN_DWORD_SPLIT_TO_RBBM",             W218X_CIF_WRITE_DBG_EN_DWORD_SPLIT_TO_RBBM,             W218X_CIF_WRITE_DBG_EN_DWORD_SPLIT_TO_RBBM_SHIFT,               NULL,   0 },
    { "EN_DUMMY_VAL",                       W218X_CIF_WRITE_DBG_EN_DUMMY_VAL,                       W218X_CIF_WRITE_DBG_EN_DUMMY_VAL_SHIFT,                         NULL,   0 },
    { "DUMMY_VAL_SEL",                      W218X_CIF_WRITE_DBG_DUMMY_VAL_SEL,                      W218X_CIF_WRITE_DBG_DUMMY_VAL_SEL_SHIFT,                        NULL,   0 },
    { "MASK_PM4_WRPTR_DEC",                 W218X_CIF_WRITE_DBG_MASK_PM4_WRPTR_DEC,                 W218X_CIF_WRITE_DBG_MASK_PM4_WRPTR_DEC_SHIFT,                   NULL,   0 },
    { "DIS_MC_CLEAN_COND",                  W218X_CIF_WRITE_DBG_DIS_MC_CLEAN_COND,                  W218X_CIF_WRITE_DBG_DIS_MC_CLEAN_COND_SHIFT,                    NULL,   0 },
    { "ERR_TWO_REQI_DURING_FUL",            W218X_CIF_WRITE_DBG_ERR_TWO_REQI_DURING_FUL,            W218X_CIF_WRITE_DBG_ERR_TWO_REQI_DURING_FUL_SHIFT,              NULL,   0 },
    { "ERR_LOAD_DURING_WR_BUF_FULL",        W218X_CIF_WRITE_DBG_ERR_LOAD_DURING_WR_BUF_FULL,        W218X_CIF_WRITE_DBG_ERR_LOAD_DURING_WR_BUF_FULL_SHIFT,          NULL,   0 },
    { "ERR_GLOBAL",                         W218X_CIF_WRITE_DBG_ERR_GLOBAL,                         W218X_CIF_WRITE_DBG_ERR_GLOBAL_SHIFT,                           NULL,   0 },
    { "EN_WR_BUF_DBG_LOAD",                 W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_LOAD,                 W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_LOAD_SHIFT,                   NULL,   0 },
    { "EN_WR_BUF_DBG_PATH",                 W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_PATH,                 W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_PATH_SHIFT,                   NULL,   0 },
    { "SEL_WR_BUF_BYTE",                    W218X_CIF_WRITE_DBG_SEL_WR_BUF_BYTE,                    W218X_CIF_WRITE_DBG_SEL_WR_BUF_BYTE_SHIFT,                      NULL,   0 },
    { "DIS_RD_FLUSH_WR",                    W218X_CIF_WRITE_DBG_DIS_RD_FLUSH_WR,                    W218X_CIF_WRITE_DBG_DIS_RD_FLUSH_WR_SHIFT,                      NULL,   0 },
    { "DIS_PACKER_FUL_COND",                W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_COND,                W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_COND_SHIFT,                  NULL,   0 },
    { "DIS_INVALIDATE_BY_OPS_CHNL",         W218X_CIF_WRITE_DBG_DIS_INVALIDATE_BY_OPS_CHNL,         W218X_CIF_WRITE_DBG_DIS_INVALIDATE_BY_OPS_CHNL_SHIFT,           NULL,   0 },
    { "CIF_SPARE_2",                        W218X_CIF_WRITE_DBG_CIF_SPARE_2,                        W218X_CIF_WRITE_DBG_CIF_SPARE_2_SHIFT,                          NULL,   0 },
    { "DIS_PC_FLPEN",                       W218X_CIF_WRITE_DBG_DIS_PC_FLPEN,                       W218X_CIF_WRITE_DBG_DIS_PC_FLPEN_SHIFT,                         NULL,   0 },
    { "CIF_WRITE_DBG_REZERVED_27",          W218X_CIF_WRITE_DBG_CIF_WRITE_DBG_REZERVED_27,          W218X_CIF_WRITE_DBG_CIF_WRITE_DBG_REZERVED_27_SHIFT,            NULL,   0 },
    { "INT0_ALWAYS_DRIVEN",                 W218X_CIF_WRITE_DBG_INT0_ALWAYS_DRIVEN,                 W218X_CIF_WRITE_DBG_INT0_ALWAYS_DRIVEN_SHIFT,                   NULL,   0 },
    { "INT1_ALWAYS_DRIVEN",                 W218X_CIF_WRITE_DBG_INT1_ALWAYS_DRIVEN,                 W218X_CIF_WRITE_DBG_INT1_ALWAYS_DRIVEN_SHIFT,                   NULL,   0 },
    { "CIF_SPARE_3",                        W218X_CIF_WRITE_DBG_CIF_SPARE_3,                        W218X_CIF_WRITE_DBG_CIF_SPARE_3_SHIFT,                          NULL,   0 },
    { "MUX_DBG_BUS",                        W218X_CIF_WRITE_DBG_MUX_DBG_BUS,                        W218X_CIF_WRITE_DBG_MUX_DBG_BUS_SHIFT,                          NULL,   0 },
};

static const DebugRegField w218x_qspi_control_1_fields[] = {
    { "MSBFE",          W218X_QSPI_CONTROL_1_MSBFE,         W218X_QSPI_CONTROL_1_MSBFE_SHIFT,           NULL,   0 },
    { "UNK1",           W218X_QSPI_CONTROL_1_UNK1,          W218X_QSPI_CONTROL_1_UNK1_SHIFT,            NULL,   0 },
    { "CPHA",           W218X_QSPI_CONTROL_1_CPHA,          W218X_QSPI_CONTROL_1_CPHA_SHIFT,            NULL,   0 },
    { "CPOL",           W218X_QSPI_CONTROL_1_CPOL,          W218X_QSPI_CONTROL_1_CPOL_SHIFT,            NULL,   0 },
    { "SPOL",           W218X_QSPI_CONTROL_1_SPOL,          W218X_QSPI_CONTROL_1_SPOL_SHIFT,            NULL,   0 },
    { "UNK5",           W218X_QSPI_CONTROL_1_UNK5,          W218X_QSPI_CONTROL_1_UNK5_SHIFT,            NULL,   0 },
    { "SPE",            W218X_QSPI_CONTROL_1_SPE,           W218X_QSPI_CONTROL_1_SPE_SHIFT,             NULL,   0 },
    { "UNK7",           W218X_QSPI_CONTROL_1_UNK7,          W218X_QSPI_CONTROL_1_UNK7_SHIFT,            NULL,   0 },
    { "ABORT_DELAY",    W218X_QSPI_CONTROL_1_ABORT_DELAY,   W218X_QSPI_CONTROL_1_ABORT_DELAY_SHIFT,     NULL,   0 },
    { "WAKEUP_SELECT",  W218X_QSPI_CONTROL_1_WAKEUP_SELECT, W218X_QSPI_CONTROL_1_WAKEUP_SELECT_SHIFT,   NULL,   0 },
    { "QSPI_SPARE_1",   W218X_QSPI_CONTROL_1_QSPI_SPARE_1,  W218X_QSPI_CONTROL_1_QSPI_SPARE_1_SHIFT,    NULL,   0 },
    { "UNK21",          W218X_QSPI_CONTROL_1_UNK21,         W218X_QSPI_CONTROL_1_UNK21_SHIFT,           NULL,   0 },
    { "UNK24",          W218X_QSPI_CONTROL_1_UNK24,         W218X_QSPI_CONTROL_1_UNK24_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_qspi_control_2_fields[] = {
    { "SPCO",           W218X_QSPI_CONTROL_2_SPCO,          W218X_QSPI_CONTROL_2_SPCO_SHIFT,            NULL,   0 },
    { "UNK1",           W218X_QSPI_CONTROL_2_UNK1,          W218X_QSPI_CONTROL_2_UNK1_SHIFT,            NULL,   0 },
    { "BIDIROE",        W218X_QSPI_CONTROL_2_BIDIROE,       W218X_QSPI_CONTROL_2_BIDIROE_SHIFT,         NULL,   0 },
    { "MODFEN",         W218X_QSPI_CONTROL_2_MODFEN,        W218X_QSPI_CONTROL_2_MODFEN_SHIFT,          NULL,   0 },
    { "WRITE_LATENCY",  W218X_QSPI_CONTROL_2_WRITE_LATENCY, W218X_QSPI_CONTROL_2_WRITE_LATENCY_SHIFT,   NULL,   0 },
    { "UNK7",           W218X_QSPI_CONTROL_2_UNK7,          W218X_QSPI_CONTROL_2_UNK7_SHIFT,            NULL,   0 },
    { "READ_LATENCY",   W218X_QSPI_CONTROL_2_READ_LATENCY,  W218X_QSPI_CONTROL_2_READ_LATENCY_SHIFT,    NULL,   0 },
    { "QSPI_SPARE_2",   W218X_QSPI_CONTROL_2_QSPI_SPARE_2,  W218X_QSPI_CONTROL_2_QSPI_SPARE_2_SHIFT,    NULL,   0 },
    { "UNK16",          W218X_QSPI_CONTROL_2_UNK16,         W218X_QSPI_CONTROL_2_UNK16_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_qspi_status_fields[] = {
    { "BUSY",               W218X_QSPI_STATUS_BUSY,             W218X_QSPI_STATUS_BUSY_SHIFT,               NULL,   0 },
    { "UNK1",               W218X_QSPI_STATUS_UNK1,             W218X_QSPI_STATUS_UNK1_SHIFT,               NULL,   0 },
    { "FORMAT_ERROR",       W218X_QSPI_STATUS_FORMAT_ERROR,     W218X_QSPI_STATUS_FORMAT_ERROR_SHIFT,       NULL,   0 },
    { "FORMAT_ERROR_EN",    W218X_QSPI_STATUS_FORMAT_ERROR_EN,  W218X_QSPI_STATUS_FORMAT_ERROR_EN_SHIFT,    NULL,   0 },
    { "UNK5",               W218X_QSPI_STATUS_UNK5,             W218X_QSPI_STATUS_UNK5_SHIFT,               NULL,   0 },
    { "READ_FAILURE",       W218X_QSPI_STATUS_READ_FAILURE,     W218X_QSPI_STATUS_READ_FAILURE_SHIFT,       NULL,   0 },
    { "READ_FAILURE_EN",    W218X_QSPI_STATUS_READ_FAILURE_EN,  W218X_QSPI_STATUS_READ_FAILURE_EN_SHIFT,    NULL,   0 },
    { "WRITE_FAILURE",      W218X_QSPI_STATUS_WRITE_FAILURE,    W218X_QSPI_STATUS_WRITE_FAILURE_SHIFT,      NULL,   0 },
    { "WRITE_FAILURE_EN",   W218X_QSPI_STATUS_WRITE_FAILURE_EN, W218X_QSPI_STATUS_WRITE_FAILURE_EN_SHIFT,   NULL,   0 },
    { "UNK12",              W218X_QSPI_STATUS_UNK12,            W218X_QSPI_STATUS_UNK12_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_qspi_debug_fields[] = {
    { "QSPI_DEBUG", W218X_QSPI_DEBUG_QSPI_DEBUG,    W218X_QSPI_DEBUG_QSPI_DEBUG_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cif_cntl_dbg_fields[] = {
    { "UNK0",                                   W218X_CIF_CNTL_DBG_UNK0,                                    W218X_CIF_CNTL_DBG_UNK0_SHIFT,                                      NULL,   0 },
    { "DIS_SUSTAIN_DWORD_ADDR",                 W218X_CIF_CNTL_DBG_DIS_SUSTAIN_DWORD_ADDR,                  W218X_CIF_CNTL_DBG_DIS_SUSTAIN_DWORD_ADDR_SHIFT,                    NULL,   0 },
    { "EN_SW_CLR_SUSTAIN_BIT",                  W218X_CIF_CNTL_DBG_EN_SW_CLR_SUSTAIN_BIT,                   W218X_CIF_CNTL_DBG_EN_SW_CLR_SUSTAIN_BIT_SHIFT,                     NULL,   0 },
    { "DIS_RECTANGLE_ACCEESS",                  W218X_CIF_CNTL_DBG_DIS_RECTANGLE_ACCEESS,                   W218X_CIF_CNTL_DBG_DIS_RECTANGLE_ACCEESS_SHIFT,                     NULL,   0 },
    { "EN_SW_CLR_RECTANGLE_ACCESS",             W218X_CIF_CNTL_DBG_EN_SW_CLR_RECTANGLE_ACCESS,              W218X_CIF_CNTL_DBG_EN_SW_CLR_RECTANGLE_ACCESS_SHIFT,                NULL,   0 },
    { "EN_INT_TO_RST_PENDING_ACCESS",           W218X_CIF_CNTL_DBG_EN_INT_TO_RST_PENDING_ACCESS,            W218X_CIF_CNTL_DBG_EN_INT_TO_RST_PENDING_ACCESS_SHIFT,              NULL,   0 },
    { "DIS_DW_ACCESS_TO_IND_ADDR",              W218X_CIF_CNTL_DBG_DIS_DW_ACCESS_TO_IND_ADDR,               W218X_CIF_CNTL_DBG_DIS_DW_ACCESS_TO_IND_ADDR_SHIFT,                 NULL,   0 },
    { "DIS_PM4_HW_UPDATE",                      W218X_CIF_CNTL_DBG_DIS_PM4_HW_UPDATE,                       W218X_CIF_CNTL_DBG_DIS_PM4_HW_UPDATE_SHIFT,                         NULL,   0 },
    { "DIS_ADDR_COMP_PM4_SW_UPDATE",            W218X_CIF_CNTL_DBG_DIS_ADDR_COMP_PM4_SW_UPDATE,             W218X_CIF_CNTL_DBG_DIS_ADDR_COMP_PM4_SW_UPDATE_SHIFT,               NULL,   0 },
    { "DIS_SEL_BE_FOR_CHNL_B",                  W218X_CIF_CNTL_DBG_DIS_SEL_BE_FOR_CHNL_B,                   W218X_CIF_CNTL_DBG_DIS_SEL_BE_FOR_CHNL_B_SHIFT,                     NULL,   0 },
    { "DIS_RBBM_POLL_TO_WAIT_FOR_RRTS",         W218X_CIF_CNTL_DBG_DIS_RBBM_POLL_TO_WAIT_FOR_RRTS,          W218X_CIF_CNTL_DBG_DIS_RBBM_POLL_TO_WAIT_FOR_RRTS_SHIFT,            NULL,   0 },
    { "EN_INT_TO_RST_INDIRECT_MODES",           W218X_CIF_CNTL_DBG_EN_INT_TO_RST_INDIRECT_MODES,            W218X_CIF_CNTL_DBG_EN_INT_TO_RST_INDIRECT_MODES_SHIFT,              NULL,   0 },
    { "DIS_BYTE_WRITE_MODE_TO_CANCEL_SWAPPING", W218X_CIF_CNTL_DBG_DIS_BYTE_WRITE_MODE_TO_CANCEL_SWAPPING,  W218X_CIF_CNTL_DBG_DIS_BYTE_WRITE_MODE_TO_CANCEL_SWAPPING_SHIFT,    NULL,   0 },
    { "DIS_BIG_ENDIAN_INVALID_BYTE",            W218X_CIF_CNTL_DBG_DIS_BIG_ENDIAN_INVALID_BYTE,             W218X_CIF_CNTL_DBG_DIS_BIG_ENDIAN_INVALID_BYTE_SHIFT,               NULL,   0 },
    { "DIS_WAIT_PAD",                           W218X_CIF_CNTL_DBG_DIS_WAIT_PAD,                            W218X_CIF_CNTL_DBG_DIS_WAIT_PAD_SHIFT,                              NULL,   0 },
    { "DIS_BE_IO",                              W218X_CIF_CNTL_DBG_DIS_BE_IO,                               W218X_CIF_CNTL_DBG_DIS_BE_IO_SHIFT,                                 NULL,   0 },
    { "MASK_DIS_WAITB_BIT",                     W218X_CIF_CNTL_DBG_MASK_DIS_WAITB_BIT,                      W218X_CIF_CNTL_DBG_MASK_DIS_WAITB_BIT_SHIFT,                        NULL,   0 },
    { "DIS_PF_DURING_RECTANGLE_RD",             W218X_CIF_CNTL_DBG_DIS_PF_DURING_RECTANGLE_RD,              W218X_CIF_CNTL_DBG_DIS_PF_DURING_RECTANGLE_RD_SHIFT,                NULL,   0 },
    { "EN_BYTE_ACCESS_DURING_RECTANGLE",        W218X_CIF_CNTL_DBG_EN_BYTE_ACCESS_DURING_RECTANGLE,         W218X_CIF_CNTL_DBG_EN_BYTE_ACCESS_DURING_RECTANGLE_SHIFT,           NULL,   0 },
    { "EN_LT_ENDIAN_DW_ACCESS_TO_IND_ADDR",     W218X_CIF_CNTL_DBG_EN_LT_ENDIAN_DW_ACCESS_TO_IND_ADDR,      W218X_CIF_CNTL_DBG_EN_LT_ENDIAN_DW_ACCESS_TO_IND_ADDR_SHIFT,        NULL,   0 },
    { "UNK20",                                  W218X_CIF_CNTL_DBG_UNK20,                                   W218X_CIF_CNTL_DBG_UNK20_SHIFT,                                     NULL,   0 },
    { "INT1_OE",                                W218X_CIF_CNTL_DBG_INT1_OE,                                 W218X_CIF_CNTL_DBG_INT1_OE_SHIFT,                                   NULL,   0 },
    { "EN_INT1_PD",                             W218X_CIF_CNTL_DBG_EN_INT1_PD,                              W218X_CIF_CNTL_DBG_EN_INT1_PD_SHIFT,                                NULL,   0 },
    { "INT1_ACTIVE_HIGH",                       W218X_CIF_CNTL_DBG_INT1_ACTIVE_HIGH,                        W218X_CIF_CNTL_DBG_INT1_ACTIVE_HIGH_SHIFT,                          NULL,   0 },
    { "UNK24",                                  W218X_CIF_CNTL_DBG_UNK24,                                   W218X_CIF_CNTL_DBG_UNK24_SHIFT,                                     NULL,   0 },
    { "DIS_WAITB_IN_4BIT",                      W218X_CIF_CNTL_DBG_DIS_WAITB_IN_4BIT,                       W218X_CIF_CNTL_DBG_DIS_WAITB_IN_4BIT_SHIFT,                         NULL,   0 },
    { "EN_RETRY_INTERRUPT",                     W218X_CIF_CNTL_DBG_EN_RETRY_INTERRUPT,                      W218X_CIF_CNTL_DBG_EN_RETRY_INTERRUPT_SHIFT,                        NULL,   0 },
    { "DIS_QSPI_READ_CFGREGS",                  W218X_CIF_CNTL_DBG_DIS_QSPI_READ_CFGREGS,                   W218X_CIF_CNTL_DBG_DIS_QSPI_READ_CFGREGS_SHIFT,                     NULL,   0 },
    { "DIS_SDBUF0_DEC_FOR_QSPI",                W218X_CIF_CNTL_DBG_DIS_SDBUF0_DEC_FOR_QSPI,                 W218X_CIF_CNTL_DBG_DIS_SDBUF0_DEC_FOR_QSPI_SHIFT,                   NULL,   0 },
    { "EN_READ_CACHE",                          W218X_CIF_CNTL_DBG_EN_READ_CACHE,                           W218X_CIF_CNTL_DBG_EN_READ_CACHE_SHIFT,                             NULL,   0 },
    { "EN_SWAP_PARAM_DURING_PACK",              W218X_CIF_CNTL_DBG_EN_SWAP_PARAM_DURING_PACK,               W218X_CIF_CNTL_DBG_EN_SWAP_PARAM_DURING_PACK_SHIFT,                 NULL,   0 },
    { "CIF_SPARE_5",                            W218X_CIF_CNTL_DBG_CIF_SPARE_5,                             W218X_CIF_CNTL_DBG_CIF_SPARE_5_SHIFT,                               NULL,   0 },
};

static const DebugRegField w218x_cif_pf_cntl_fields[] = {
    { "RECTANGLE_PITCH",                    W218X_CIF_PF_CNTL_RECTANGLE_PITCH,                      W218X_CIF_PF_CNTL_RECTANGLE_PITCH_SHIFT,                    NULL,   0 },
    { "RECTANGLE_LENGTH",                   W218X_CIF_PF_CNTL_RECTANGLE_LENGTH,                     W218X_CIF_PF_CNTL_RECTANGLE_LENGTH_SHIFT,                   NULL,   0 },
    { "DIS_UPPER_BYTE_TO_RST_READ_PATH",    W218X_CIF_PF_CNTL_DIS_UPPER_BYTE_TO_RST_READ_PATH,      W218X_CIF_PF_CNTL_DIS_UPPER_BYTE_TO_RST_READ_PATH_SHIFT,    NULL,   0 },
    { "DIS_PRE_FETCH_MODE_INVAL",           W218X_CIF_PF_CNTL_DIS_PRE_FETCH_MODE_INVAL,             W218X_CIF_PF_CNTL_DIS_PRE_FETCH_MODE_INVAL_SHIFT,           NULL,   0 },
    { "PF_SEL_FIFO_RDYI",                   W218X_CIF_PF_CNTL_PF_SEL_FIFO_RDYI,                     W218X_CIF_PF_CNTL_PF_SEL_FIFO_RDYI_SHIFT,                   NULL,   0 },
    { "PF_ASSERT_RD_DATA_RDY",              W218X_CIF_PF_CNTL_PF_ASSERT_RD_DATA_RDY,                W218X_CIF_PF_CNTL_PF_ASSERT_RD_DATA_RDY_SHIFT,              NULL,   0 },
    { "EN_POLL_DURING_PF",                  W218X_CIF_PF_CNTL_EN_POLL_DURING_PF,                    W218X_CIF_PF_CNTL_EN_POLL_DURING_PF_SHIFT,                  NULL,   0 },
    { "DIS_4DW_PF_BUF",                     W218X_CIF_PF_CNTL_DIS_4DW_PF_BUF,                       W218X_CIF_PF_CNTL_DIS_4DW_PF_BUF_SHIFT,                     NULL,   0 },
    { "EN_POLL_DURING_PF_FROM_SD",          W218X_CIF_PF_CNTL_EN_POLL_DURING_PF_FROM_SD,            W218X_CIF_PF_CNTL_EN_POLL_DURING_PF_FROM_SD_SHIFT,          NULL,   0 },
    { "ABORT_READ_WHOLE_SECTOR_DURING_PF",  W218X_CIF_PF_CNTL_ABORT_READ_WHOLE_SECTOR_DURING_PF,    W218X_CIF_PF_CNTL_ABORT_READ_WHOLE_SECTOR_DURING_PF_SHIFT,  NULL,   0 },
    { "DIS_SD_PF",                          W218X_CIF_PF_CNTL_DIS_SD_PF,                            W218X_CIF_PF_CNTL_DIS_SD_PF_SHIFT,                          NULL,   0 },
    { "DATA_LOST_ERR",                      W218X_CIF_PF_CNTL_DATA_LOST_ERR,                        W218X_CIF_PF_CNTL_DATA_LOST_ERR_SHIFT,                      NULL,   0 },
    { "PF_ADDR_ERR",                        W218X_CIF_PF_CNTL_PF_ADDR_ERR,                          W218X_CIF_PF_CNTL_PF_ADDR_ERR_SHIFT,                        NULL,   0 },
    { "PF_LOAD_MISMATCH_ERR",               W218X_CIF_PF_CNTL_PF_LOAD_MISMATCH_ERR,                 W218X_CIF_PF_CNTL_PF_LOAD_MISMATCH_ERR_SHIFT,               NULL,   0 },
    { "PF_LOAD_EMP_FIFO_ERR",               W218X_CIF_PF_CNTL_PF_LOAD_EMP_FIFO_ERR,                 W218X_CIF_PF_CNTL_PF_LOAD_EMP_FIFO_ERR_SHIFT,               NULL,   0 },
    { "CIF_SPARE_6_R",                      W218X_CIF_PF_CNTL_CIF_SPARE_6_R,                        W218X_CIF_PF_CNTL_CIF_SPARE_6_R_SHIFT,                      NULL,   0 },
};

static const DebugRegField w218x_mmreg_048_fields[] = {
    { "UNK0",   W218X_MMREG_048_UNK0,   W218X_MMREG_048_UNK0_SHIFT,     NULL,   0 },
    { "UNK15",  W218X_MMREG_048_UNK15,  W218X_MMREG_048_UNK15_SHIFT,    NULL,   0 },
    { "UNK16",  W218X_MMREG_048_UNK16,  W218X_MMREG_048_UNK16_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_MMREG_048_UNK24,  W218X_MMREG_048_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_04c_fields[] = {
    { "UNK0",   W218X_MMREG_04C_UNK0,   W218X_MMREG_04C_UNK0_SHIFT,     NULL,   0 },
    { "UNK2",   W218X_MMREG_04C_UNK2,   W218X_MMREG_04C_UNK2_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_MMREG_04C_UNK24,  W218X_MMREG_04C_UNK24_SHIFT,    NULL,   0 },
    { "UNK28",  W218X_MMREG_04C_UNK28,  W218X_MMREG_04C_UNK28_SHIFT,    NULL,   0 },
    { "UNK29",  W218X_MMREG_04C_UNK29,  W218X_MMREG_04C_UNK29_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_050_fields[] = {
    { "UNK0",   W218X_MMREG_050_UNK0,   W218X_MMREG_050_UNK0_SHIFT,     NULL,   0 },
    { "UNK2",   W218X_MMREG_050_UNK2,   W218X_MMREG_050_UNK2_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_MMREG_050_UNK24,  W218X_MMREG_050_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_host_if_cntl_fields[] = {
    { "UNK0",                   W218X_HOST_IF_CNTL_UNK0,                    W218X_HOST_IF_CNTL_UNK0_SHIFT,                  NULL,   0 },
    { "DIF_BYPASS_DISCONNECT",  W218X_HOST_IF_CNTL_DIF_BYPASS_DISCONNECT,   W218X_HOST_IF_CNTL_DIF_BYPASS_DISCONNECT_SHIFT, NULL,   0 },
    { "UNK10",                  W218X_HOST_IF_CNTL_UNK10,                   W218X_HOST_IF_CNTL_UNK10_SHIFT,                 NULL,   0 },
    { "UNK13",                  W218X_HOST_IF_CNTL_UNK13,                   W218X_HOST_IF_CNTL_UNK13_SHIFT,                 NULL,   0 },
};

static const DebugRegField w218x_pll_ref_fb_div_fields[] = {
    { "PLL_REF_DIV",        W218X_PLL_REF_FB_DIV_PLL_REF_DIV,       W218X_PLL_REF_FB_DIV_PLL_REF_DIV_SHIFT,     NULL,   0 },
    { "UNK2",               W218X_PLL_REF_FB_DIV_UNK2,              W218X_PLL_REF_FB_DIV_UNK2_SHIFT,            NULL,   0 },
    { "PLL_FB_DIV_INT",     W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT,    W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT_SHIFT,  NULL,   0 },
    { "UNK13",              W218X_PLL_REF_FB_DIV_UNK13,             W218X_PLL_REF_FB_DIV_UNK13_SHIFT,           NULL,   0 },
    { "PLL_FB_DIV_FRAC",    W218X_PLL_REF_FB_DIV_PLL_FB_DIV_FRAC,   W218X_PLL_REF_FB_DIV_PLL_FB_DIV_FRAC_SHIFT, NULL,   0 },
    { "UNK19",              W218X_PLL_REF_FB_DIV_UNK19,             W218X_PLL_REF_FB_DIV_UNK19_SHIFT,           NULL,   0 },
    { "PLL_RESET_TIME",     W218X_PLL_REF_FB_DIV_PLL_RESET_TIME,    W218X_PLL_REF_FB_DIV_PLL_RESET_TIME_SHIFT,  NULL,   0 },
    { "PLL_LOCK_TIME",      W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME,     W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_pll_cntl_fields[] = {
    { "PLL_PWDN",       W218X_PLL_CNTL_PLL_PWDN,        W218X_PLL_CNTL_PLL_PWDN_SHIFT,          NULL,   0 },
    { "PLL_RESET",      W218X_PLL_CNTL_PLL_RESET,       W218X_PLL_CNTL_PLL_RESET_SHIFT,         NULL,   0 },
    { "PLL_PM_EN",      W218X_PLL_CNTL_PLL_PM_EN,       W218X_PLL_CNTL_PLL_PM_EN_SHIFT,         NULL,   0 },
    { "PLL_MODE",       W218X_PLL_CNTL_PLL_MODE,        W218X_PLL_CNTL_PLL_MODE_SHIFT,          NULL,   0 },
    { "PLL_REFCLK_SEL", W218X_PLL_CNTL_PLL_REFCLK_SEL,  W218X_PLL_CNTL_PLL_REFCLK_SEL_SHIFT,    NULL,   0 },
    { "PLL_FBCLK_SEL",  W218X_PLL_CNTL_PLL_FBCLK_SEL,   W218X_PLL_CNTL_PLL_FBCLK_SEL_SHIFT,     NULL,   0 },
    { "PLL_TCPOFF",     W218X_PLL_CNTL_PLL_TCPOFF,      W218X_PLL_CNTL_PLL_TCPOFF_SHIFT,        NULL,   0 },
    { "PLL_RING_OFF",   W218X_PLL_CNTL_PLL_RING_OFF,    W218X_PLL_CNTL_PLL_RING_OFF_SHIFT,      NULL,   0 },
    { "PLL_PCP",        W218X_PLL_CNTL_PLL_PCP,         W218X_PLL_CNTL_PLL_PCP_SHIFT,           NULL,   0 },
    { "PLL_PVG",        W218X_PLL_CNTL_PLL_PVG,         W218X_PLL_CNTL_PLL_PVG_SHIFT,           NULL,   0 },
    { "PLL_IOFFSET",    W218X_PLL_CNTL_PLL_IOFFSET,     W218X_PLL_CNTL_PLL_IOFFSET_SHIFT,       NULL,   0 },
    { "UNK16",          W218X_PLL_CNTL_UNK16,           W218X_PLL_CNTL_UNK16_SHIFT,             NULL,   0 },
    { "UNK17",          W218X_PLL_CNTL_UNK17,           W218X_PLL_CNTL_UNK17_SHIFT,             NULL,   0 },
    { "PLL_DACTAL",     W218X_PLL_CNTL_PLL_DACTAL,      W218X_PLL_CNTL_PLL_DACTAL_SHIFT,        NULL,   0 },
    { "PLL_CP_CLIP",    W218X_PLL_CNTL_PLL_CP_CLIP,     W218X_PLL_CNTL_PLL_CP_CLIP_SHIFT,       NULL,   0 },
    { "PLL_CONF",       W218X_PLL_CNTL_PLL_CONF,        W218X_PLL_CNTL_PLL_CONF_SHIFT,          NULL,   0 },
    { "PLL_MBCTRL",     W218X_PLL_CNTL_PLL_MBCTRL,      W218X_PLL_CNTL_PLL_MBCTRL_SHIFT,        NULL,   0 },
    { "PLL_VCOFR",      W218X_PLL_CNTL_PLL_VCOFR,       W218X_PLL_CNTL_PLL_VCOFR_SHIFT,         NULL,   0 },
};

static const DebugRegValue w218x_sclk_cntl_fields_sclk_src_sel_values[] = {
    { "PLL2",   W218X_SCLK_CNTL_SCLK_SRC_SEL_PLL2 },
};

static const DebugRegValue w218x_sclk_cntl_fields_sclk_force_mux_values[] = {
    { "GATED",  W218X_SCLK_CNTL_SCLK_FORCE_MUX_GATED },
};

static const DebugRegField w218x_sclk_cntl_fields[] = {
    { "SCLK_SRC_SEL",           W218X_SCLK_CNTL_SCLK_SRC_SEL,           W218X_SCLK_CNTL_SCLK_SRC_SEL_SHIFT,         w218x_sclk_cntl_fields_sclk_src_sel_values,     ARRAY_SIZE(w218x_sclk_cntl_fields_sclk_src_sel_values) },
    { "UNK2",                   W218X_SCLK_CNTL_UNK2,                   W218X_SCLK_CNTL_UNK2_SHIFT,                 NULL,                                           0 },
    { "SCLK_POST_DIV_FAST",     W218X_SCLK_CNTL_SCLK_POST_DIV_FAST,     W218X_SCLK_CNTL_SCLK_POST_DIV_FAST_SHIFT,   NULL,                                           0 },
    { "UNK10",                  W218X_SCLK_CNTL_UNK10,                  W218X_SCLK_CNTL_UNK10_SHIFT,                NULL,                                           0 },
    { "SCLK_POST_DIV_SLOW",     W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW,     W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW_SHIFT,   NULL,                                           0 },
    { "DISP_CG_OK2SWITCH_EN",   W218X_SCLK_CNTL_DISP_CG_OK2SWITCH_EN,   W218X_SCLK_CNTL_DISP_CG_OK2SWITCH_EN_SHIFT, NULL,                                           0 },
    { "SCLK_FORCE_MUX",         W218X_SCLK_CNTL_SCLK_FORCE_MUX,         W218X_SCLK_CNTL_SCLK_FORCE_MUX_SHIFT,       w218x_sclk_cntl_fields_sclk_force_mux_values,   ARRAY_SIZE(w218x_sclk_cntl_fields_sclk_force_mux_values) },
    { "BUSY_EXTEND_MUX",        W218X_SCLK_CNTL_BUSY_EXTEND_MUX,        W218X_SCLK_CNTL_BUSY_EXTEND_MUX_SHIFT,      NULL,                                           0 },
    { "UNK27",                  W218X_SCLK_CNTL_UNK27,                  W218X_SCLK_CNTL_UNK27_SHIFT,                NULL,                                           0 },
    { "UNK29",                  W218X_SCLK_CNTL_UNK29,                  W218X_SCLK_CNTL_UNK29_SHIFT,                NULL,                                           0 },
};

static const DebugRegValue w218x_pclk_sclk_cntl_fields_pclk_src_sel_values[] = {
    { "PLL2",   W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL_PLL2 },
};

static const DebugRegField w218x_pclk_sclk_cntl_fields[] = {
    { "PCLK_SRC_SEL",   W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL,  W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL_SHIFT,    w218x_pclk_sclk_cntl_fields_pclk_src_sel_values,    ARRAY_SIZE(w218x_pclk_sclk_cntl_fields_pclk_src_sel_values) },
    { "CG_DEBUG_PCLK",  W218X_PCLK_SCLK_CNTL_CG_DEBUG_PCLK, W218X_PCLK_SCLK_CNTL_CG_DEBUG_PCLK_SHIFT,   NULL,                                               0 },
    { "PCLK_POST_DIV",  W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV, W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV_SHIFT,   NULL,                                               0 },
    { "UNK8",           W218X_PCLK_SCLK_CNTL_UNK8,          W218X_PCLK_SCLK_CNTL_UNK8_SHIFT,            NULL,                                               0 },
    { "PE_PWR",         W218X_PCLK_SCLK_CNTL_PE_PWR,        W218X_PCLK_SCLK_CNTL_PE_PWR_SHIFT,          NULL,                                               0 },
    { "UNK10",          W218X_PCLK_SCLK_CNTL_UNK10,         W218X_PCLK_SCLK_CNTL_UNK10_SHIFT,           NULL,                                               0 },
    { "UNK12",          W218X_PCLK_SCLK_CNTL_UNK12,         W218X_PCLK_SCLK_CNTL_UNK12_SHIFT,           NULL,                                               0 },
};

static const DebugRegValue w218x_clk_test_cntl_fields_testclk_sel_values[] = {
    { "PLL2",           W218X_CLK_TEST_CNTL_TESTCLK_SEL_PLL2 },
    { "SCLK",           W218X_CLK_TEST_CNTL_TESTCLK_SEL_SCLK },
    { "PCLK",           W218X_CLK_TEST_CNTL_TESTCLK_SEL_PCLK },
    { "CCLK",           W218X_CLK_TEST_CNTL_TESTCLK_SEL_CCLK },
    { "VCLK",           W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK },
    { "TFT_CLI_CLK",    W218X_CLK_TEST_CNTL_TESTCLK_SEL_TFT_CLI_CLK },
    { "VCLK_SOURCE",    W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK_SOURCE },
    { "REFERENCE",      W218X_CLK_TEST_CNTL_TESTCLK_SEL_REFERENCE },
};

static const DebugRegField w218x_clk_test_cntl_fields[] = {
    { "TESTCLK_SEL",            W218X_CLK_TEST_CNTL_TESTCLK_SEL,            W218X_CLK_TEST_CNTL_TESTCLK_SEL_SHIFT,              w218x_clk_test_cntl_fields_testclk_sel_values,  ARRAY_SIZE(w218x_clk_test_cntl_fields_testclk_sel_values) },
    { "CG_DEBUG_TESTSEL",       W218X_CLK_TEST_CNTL_CG_DEBUG_TESTSEL,       W218X_CLK_TEST_CNTL_CG_DEBUG_TESTSEL_SHIFT,         NULL,                                           0 },
    { "START_CHECK_FREQ",       W218X_CLK_TEST_CNTL_START_CHECK_FREQ,       W218X_CLK_TEST_CNTL_START_CHECK_FREQ_SHIFT,         NULL,                                           0 },
    { "TSTCOUNT_RST",           W218X_CLK_TEST_CNTL_TSTCOUNT_RST,           W218X_CLK_TEST_CNTL_TSTCOUNT_RST_SHIFT,             NULL,                                           0 },
    { "TESTCLK_THROUGH_VCLKO",  W218X_CLK_TEST_CNTL_TESTCLK_THROUGH_VCLKO,  W218X_CLK_TEST_CNTL_TESTCLK_THROUGH_VCLKO_SHIFT,    NULL,                                           0 },
    { "UNK11",                  W218X_CLK_TEST_CNTL_UNK11,                  W218X_CLK_TEST_CNTL_UNK11_SHIFT,                    NULL,                                           0 },
    { "PLL_LOCKED",             W218X_CLK_TEST_CNTL_PLL_LOCKED,             W218X_CLK_TEST_CNTL_PLL_LOCKED_SHIFT,               NULL,                                           0 },
    { "UNK13",                  W218X_CLK_TEST_CNTL_UNK13,                  W218X_CLK_TEST_CNTL_UNK13_SHIFT,                    NULL,                                           0 },
    { "PLL_32_LOCKED",          W218X_CLK_TEST_CNTL_PLL_32_LOCKED,          W218X_CLK_TEST_CNTL_PLL_32_LOCKED_SHIFT,            NULL,                                           0 },
    { "UNK15",                  W218X_CLK_TEST_CNTL_UNK15,                  W218X_CLK_TEST_CNTL_UNK15_SHIFT,                    NULL,                                           0 },
    { "TEST_COUNT",             W218X_CLK_TEST_CNTL_TEST_COUNT,             W218X_CLK_TEST_CNTL_TEST_COUNT_SHIFT,               NULL,                                           0 },
    { "UNK24",                  W218X_CLK_TEST_CNTL_UNK24,                  W218X_CLK_TEST_CNTL_UNK24_SHIFT,                    NULL,                                           0 },
    { "UNK28",                  W218X_CLK_TEST_CNTL_UNK28,                  W218X_CLK_TEST_CNTL_UNK28_SHIFT,                    NULL,                                           0 },
    { "UNK29",                  W218X_CLK_TEST_CNTL_UNK29,                  W218X_CLK_TEST_CNTL_UNK29_SHIFT,                    NULL,                                           0 },
};

static const DebugRegValue w218x_pwrmgt_cntl_fields_pwm_mode_req_values[] = {
    { "FAST",       W218X_PWRMGT_CNTL_PWM_MODE_REQ_FAST },
    { "NORMAL",     W218X_PWRMGT_CNTL_PWM_MODE_REQ_NORMAL },
    { "TURBO",      W218X_PWRMGT_CNTL_PWM_MODE_REQ_TURBO },
    { "SUSPEND",    W218X_PWRMGT_CNTL_PWM_MODE_REQ_SUSPEND },
};

static const DebugRegValue w218x_pwrmgt_cntl_fields_pwm_noml_fast_cond_values[] = {
    { "ACTIVITY",   W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND_ACTIVITY },
};

static const DebugRegField w218x_pwrmgt_cntl_fields[] = {
    { "PWM_ENABLE",             W218X_PWRMGT_CNTL_PWM_ENABLE,           W218X_PWRMGT_CNTL_PWM_ENABLE_SHIFT,             NULL,                                               0 },
    { "CG_DEBUG_PWM",           W218X_PWRMGT_CNTL_CG_DEBUG_PWM,         W218X_PWRMGT_CNTL_CG_DEBUG_PWM_SHIFT,           NULL,                                               0 },
    { "PWM_MODE_REQ",           W218X_PWRMGT_CNTL_PWM_MODE_REQ,         W218X_PWRMGT_CNTL_PWM_MODE_REQ_SHIFT,           w218x_pwrmgt_cntl_fields_pwm_mode_req_values,       ARRAY_SIZE(w218x_pwrmgt_cntl_fields_pwm_mode_req_values) },
    { "PWM_WAKEUP_COND",        W218X_PWRMGT_CNTL_PWM_WAKEUP_COND,      W218X_PWRMGT_CNTL_PWM_WAKEUP_COND_SHIFT,        NULL,                                               0 },
    { "PWM_FAST_NOML_HW_EN",    W218X_PWRMGT_CNTL_PWM_FAST_NOML_HW_EN,  W218X_PWRMGT_CNTL_PWM_FAST_NOML_HW_EN_SHIFT,    NULL,                                               0 },
    { "PWM_NOML_FAST_HW_EN",    W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN,  W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN_SHIFT,    NULL,                                               0 },
    { "PWM_FAST_NOML_COND",     W218X_PWRMGT_CNTL_PWM_FAST_NOML_COND,   W218X_PWRMGT_CNTL_PWM_FAST_NOML_COND_SHIFT,     NULL,                                               0 },
    { "PWM_NOML_FAST_COND",     W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND,   W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND_SHIFT,     w218x_pwrmgt_cntl_fields_pwm_noml_fast_cond_values, ARRAY_SIZE(w218x_pwrmgt_cntl_fields_pwm_noml_fast_cond_values) },
    { "PWM_IDLE_TIMER",         W218X_PWRMGT_CNTL_PWM_IDLE_TIMER,       W218X_PWRMGT_CNTL_PWM_IDLE_TIMER_SHIFT,         NULL,                                               0 },
    { "UNK24",                  W218X_PWRMGT_CNTL_UNK24,                W218X_PWRMGT_CNTL_UNK24_SHIFT,                  NULL,                                               0 },
};

static const DebugRegField w218x_pwrmgt_cntl_2_fields[] = {
    { "PWM_TIMER_EXTENDED",             W218X_PWRMGT_CNTL_2_PWM_TIMER_EXTENDED,             W218X_PWRMGT_CNTL_2_PWM_TIMER_EXTENDED_SHIFT,               NULL,   0 },
    { "SCLK_SEL_IGNORE_PWM",            W218X_PWRMGT_CNTL_2_SCLK_SEL_IGNORE_PWM,            W218X_PWRMGT_CNTL_2_SCLK_SEL_IGNORE_PWM_SHIFT,              NULL,   0 },
    { "PCLK_SEL_IGNORE_PWM",            W218X_PWRMGT_CNTL_2_PCLK_SEL_IGNORE_PWM,            W218X_PWRMGT_CNTL_2_PCLK_SEL_IGNORE_PWM_SHIFT,              NULL,   0 },
    { "SCLK_FREQ_CHANGE_ONLY_PLL_SRC",  W218X_PWRMGT_CNTL_2_SCLK_FREQ_CHANGE_ONLY_PLL_SRC,  W218X_PWRMGT_CNTL_2_SCLK_FREQ_CHANGE_ONLY_PLL_SRC_SHIFT,    NULL,   0 },
    { "PWM_AUTO_SUSPEND_EN",            W218X_PWRMGT_CNTL_2_PWM_AUTO_SUSPEND_EN,            W218X_PWRMGT_CNTL_2_PWM_AUTO_SUSPEND_EN_SHIFT,              NULL,   0 },
    { "PWM_WAKEUP_COND_EXT",            W218X_PWRMGT_CNTL_2_PWM_WAKEUP_COND_EXT,            W218X_PWRMGT_CNTL_2_PWM_WAKEUP_COND_EXT_SHIFT,              NULL,   0 },
    { "UNK9",                           W218X_PWRMGT_CNTL_2_UNK9,                           W218X_PWRMGT_CNTL_2_UNK9_SHIFT,                             NULL,   0 },
    { "KEEP_AWAKE",                     W218X_PWRMGT_CNTL_2_KEEP_AWAKE,                     W218X_PWRMGT_CNTL_2_KEEP_AWAKE_SHIFT,                       NULL,   0 },
    { "UNK11",                          W218X_PWRMGT_CNTL_2_UNK11,                          W218X_PWRMGT_CNTL_2_UNK11_SHIFT,                            NULL,   0 },
    { "UNK12",                          W218X_PWRMGT_CNTL_2_UNK12,                          W218X_PWRMGT_CNTL_2_UNK12_SHIFT,                            NULL,   0 },
    { "VCLK_SEL_IGNORE_PWM",            W218X_PWRMGT_CNTL_2_VCLK_SEL_IGNORE_PWM,            W218X_PWRMGT_CNTL_2_VCLK_SEL_IGNORE_PWM_SHIFT,              NULL,   0 },
    { "CCLK_SEL_IGNORE_PWM",            W218X_PWRMGT_CNTL_2_CCLK_SEL_IGNORE_PWM,            W218X_PWRMGT_CNTL_2_CCLK_SEL_IGNORE_PWM_SHIFT,              NULL,   0 },
    { "UNK15",                          W218X_PWRMGT_CNTL_2_UNK15,                          W218X_PWRMGT_CNTL_2_UNK15_SHIFT,                            NULL,   0 },
    { "PWM_BUSY_SUSPEND_TIMER",         W218X_PWRMGT_CNTL_2_PWM_BUSY_SUSPEND_TIMER,         W218X_PWRMGT_CNTL_2_PWM_BUSY_SUSPEND_TIMER_SHIFT,           NULL,   0 },
    { "UNK24",                          W218X_PWRMGT_CNTL_2_UNK24,                          W218X_PWRMGT_CNTL_2_UNK24_SHIFT,                            NULL,   0 },
};

static const DebugRegField w218x_clk_test_status_fields[] = {
    { "UNK0",               W218X_CLK_TEST_STATUS_UNK0,                 W218X_CLK_TEST_STATUS_UNK0_SHIFT,               NULL,   0 },
    { "UNK1",               W218X_CLK_TEST_STATUS_UNK1,                 W218X_CLK_TEST_STATUS_UNK1_SHIFT,               NULL,   0 },
    { "TEST_COUNT_INVALID", W218X_CLK_TEST_STATUS_TEST_COUNT_INVALID,   W218X_CLK_TEST_STATUS_TEST_COUNT_INVALID_SHIFT, NULL,   0 },
    { "UNK3",               W218X_CLK_TEST_STATUS_UNK3,                 W218X_CLK_TEST_STATUS_UNK3_SHIFT,               NULL,   0 },
    { "UNK4",               W218X_CLK_TEST_STATUS_UNK4,                 W218X_CLK_TEST_STATUS_UNK4_SHIFT,               NULL,   0 },
    { "UNK5",               W218X_CLK_TEST_STATUS_UNK5,                 W218X_CLK_TEST_STATUS_UNK5_SHIFT,               NULL,   0 },
    { "UNK16",              W218X_CLK_TEST_STATUS_UNK16,                W218X_CLK_TEST_STATUS_UNK16_SHIFT,              NULL,   0 },
    { "UNK28",              W218X_CLK_TEST_STATUS_UNK28,                W218X_CLK_TEST_STATUS_UNK28_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_pll_32_ref_fb_div_fields[] = {
    { "PLL_32_FB_DIV",      W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV,      W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_SHIFT,        NULL,   0 },
    { "PLL_32_RESET_TIME",  W218X_PLL_32_REF_FB_DIV_PLL_32_RESET_TIME,  W218X_PLL_32_REF_FB_DIV_PLL_32_RESET_TIME_SHIFT,    NULL,   0 },
    { "PLL_32_LOCK_TIME",   W218X_PLL_32_REF_FB_DIV_PLL_32_LOCK_TIME,   W218X_PLL_32_REF_FB_DIV_PLL_32_LOCK_TIME_SHIFT,     NULL,   0 },
    { "PLL_32_REF_DIV",     W218X_PLL_32_REF_FB_DIV_PLL_32_REF_DIV,     W218X_PLL_32_REF_FB_DIV_PLL_32_REF_DIV_SHIFT,       NULL,   0 },
    { "UNK18",              W218X_PLL_32_REF_FB_DIV_UNK18,              W218X_PLL_32_REF_FB_DIV_UNK18_SHIFT,                NULL,   0 },
    { "UNK19",              W218X_PLL_32_REF_FB_DIV_UNK19,              W218X_PLL_32_REF_FB_DIV_UNK19_SHIFT,                NULL,   0 },
    { "UNK28",              W218X_PLL_32_REF_FB_DIV_UNK28,              W218X_PLL_32_REF_FB_DIV_UNK28_SHIFT,                NULL,   0 },
    { "PLL_32_FB_DIV_HI",   W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_HI,   W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_HI_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_pll_32_cntl_fields[] = {
    { "PLL_32_PWDN",        W218X_PLL_32_CNTL_PLL_32_PWDN,          W218X_PLL_32_CNTL_PLL_32_PWDN_SHIFT,        NULL,   0 },
    { "PLL_32_RESET",       W218X_PLL_32_CNTL_PLL_32_RESET,         W218X_PLL_32_CNTL_PLL_32_RESET_SHIFT,       NULL,   0 },
    { "PLL_32_PM_EN",       W218X_PLL_32_CNTL_PLL_32_PM_EN,         W218X_PLL_32_CNTL_PLL_32_PM_EN_SHIFT,       NULL,   0 },
    { "PLL_32_PCP",         W218X_PLL_32_CNTL_PLL_32_PCP,           W218X_PLL_32_CNTL_PLL_32_PCP_SHIFT,         NULL,   0 },
    { "PLL_32_PDC",         W218X_PLL_32_CNTL_PLL_32_PDC,           W218X_PLL_32_CNTL_PLL_32_PDC_SHIFT,         NULL,   0 },
    { "PLL_32_MODE",        W218X_PLL_32_CNTL_PLL_32_MODE,          W218X_PLL_32_CNTL_PLL_32_MODE_SHIFT,        NULL,   0 },
    { "PLL_32_REFCLK_SEL",  W218X_PLL_32_CNTL_PLL_32_REFCLK_SEL,    W218X_PLL_32_CNTL_PLL_32_REFCLK_SEL_SHIFT,  NULL,   0 },
    { "PLL_32_FBCLK_SEL",   W218X_PLL_32_CNTL_PLL_32_FBCLK_SEL,     W218X_PLL_32_CNTL_PLL_32_FBCLK_SEL_SHIFT,   NULL,   0 },
    { "PLL_32_TMONEN",      W218X_PLL_32_CNTL_PLL_32_TMONEN,        W218X_PLL_32_CNTL_PLL_32_TMONEN_SHIFT,      NULL,   0 },
    { "PLL_32_PVG",         W218X_PLL_32_CNTL_PLL_32_PVG,           W218X_PLL_32_CNTL_PLL_32_PVG_SHIFT,         NULL,   0 },
    { "UNK16",              W218X_PLL_32_CNTL_UNK16,                W218X_PLL_32_CNTL_UNK16_SHIFT,              NULL,   0 },
};

static const DebugRegValue w218x_cclk_cntl_fields_cclk_src_sel_values[] = {
    { "PLL2",   W218X_CCLK_CNTL_CCLK_SRC_SEL_PLL2 },
};

static const DebugRegField w218x_cclk_cntl_fields[] = {
    { "CCLK_SRC_SEL",   W218X_CCLK_CNTL_CCLK_SRC_SEL,   W218X_CCLK_CNTL_CCLK_SRC_SEL_SHIFT,     w218x_cclk_cntl_fields_cclk_src_sel_values, ARRAY_SIZE(w218x_cclk_cntl_fields_cclk_src_sel_values) },
    { "CCLK_POST_DIV",  W218X_CCLK_CNTL_CCLK_POST_DIV,  W218X_CCLK_CNTL_CCLK_POST_DIV_SHIFT,    NULL,                                       0 },
    { "UNK5",           W218X_CCLK_CNTL_UNK5,           W218X_CCLK_CNTL_UNK5_SHIFT,             NULL,                                       0 },
    { "UNK8",           W218X_CCLK_CNTL_UNK8,           W218X_CCLK_CNTL_UNK8_SHIFT,             NULL,                                       0 },
};

static const DebugRegValue w218x_vclk_cntl_fields_vclk_src_sel_values[] = {
    { "XTAL",   W218X_VCLK_CNTL_VCLK_SRC_SEL_XTAL },
    { "PLL2",   W218X_VCLK_CNTL_VCLK_SRC_SEL_PLL2 },
};

static const DebugRegField w218x_vclk_cntl_fields[] = {
    { "VCLK_SRC_SEL",   W218X_VCLK_CNTL_VCLK_SRC_SEL,   W218X_VCLK_CNTL_VCLK_SRC_SEL_SHIFT,     w218x_vclk_cntl_fields_vclk_src_sel_values, ARRAY_SIZE(w218x_vclk_cntl_fields_vclk_src_sel_values) },
    { "VCLK_POST_DIV",  W218X_VCLK_CNTL_VCLK_POST_DIV,  W218X_VCLK_CNTL_VCLK_POST_DIV_SHIFT,    NULL,                                       0 },
    { "VIPCLKO_EN",     W218X_VCLK_CNTL_VIPCLKO_EN,     W218X_VCLK_CNTL_VIPCLKO_EN_SHIFT,       NULL,                                       0 },
    { "UNK7",           W218X_VCLK_CNTL_UNK7,           W218X_VCLK_CNTL_UNK7_SHIFT,             NULL,                                       0 },
    { "UNK8",           W218X_VCLK_CNTL_UNK8,           W218X_VCLK_CNTL_UNK8_SHIFT,             NULL,                                       0 },
};

static const DebugRegField w218x_dyn_volt_cntl_fields[] = {
    { "DYN_VOLT_EN",            W218X_DYN_VOLT_CNTL_DYN_VOLT_EN,            W218X_DYN_VOLT_CNTL_DYN_VOLT_EN_SHIFT,          NULL,   0 },
    { "UNK1",                   W218X_DYN_VOLT_CNTL_UNK1,                   W218X_DYN_VOLT_CNTL_UNK1_SHIFT,                 NULL,   0 },
    { "DYN_VOLT_MODE",          W218X_DYN_VOLT_CNTL_DYN_VOLT_MODE,          W218X_DYN_VOLT_CNTL_DYN_VOLT_MODE_SHIFT,        NULL,   0 },
    { "DYN_VOLT_THRESH",        W218X_DYN_VOLT_CNTL_DYN_VOLT_THRESH,        W218X_DYN_VOLT_CNTL_DYN_VOLT_THRESH_SHIFT,      NULL,   0 },
    { "DYN_VOLT_DELAY_RISE",    W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_RISE,    W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_RISE_SHIFT,  NULL,   0 },
    { "DYN_VOLT_DELAY_FALL",    W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_FALL,    W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_FALL_SHIFT,  NULL,   0 },
    { "UNK8",                   W218X_DYN_VOLT_CNTL_UNK8,                   W218X_DYN_VOLT_CNTL_UNK8_SHIFT,                 NULL,   0 },
    { "UNK9",                   W218X_DYN_VOLT_CNTL_UNK9,                   W218X_DYN_VOLT_CNTL_UNK9_SHIFT,                 NULL,   0 },
    { "DYN_VOLT_V0",            W218X_DYN_VOLT_CNTL_DYN_VOLT_V0,            W218X_DYN_VOLT_CNTL_DYN_VOLT_V0_SHIFT,          NULL,   0 },
    { "UNK16",                  W218X_DYN_VOLT_CNTL_UNK16,                  W218X_DYN_VOLT_CNTL_UNK16_SHIFT,                NULL,   0 },
    { "DYN_VOLT_V1",            W218X_DYN_VOLT_CNTL_DYN_VOLT_V1,            W218X_DYN_VOLT_CNTL_DYN_VOLT_V1_SHIFT,          NULL,   0 },
    { "UNK24",                  W218X_DYN_VOLT_CNTL_UNK24,                  W218X_DYN_VOLT_CNTL_UNK24_SHIFT,                NULL,   0 },
    { "UNK25",                  W218X_DYN_VOLT_CNTL_UNK25,                  W218X_DYN_VOLT_CNTL_UNK25_SHIFT,                NULL,   0 },
    { "UNK26",                  W218X_DYN_VOLT_CNTL_UNK26,                  W218X_DYN_VOLT_CNTL_UNK26_SHIFT,                NULL,   0 },
    { "UNK29",                  W218X_DYN_VOLT_CNTL_UNK29,                  W218X_DYN_VOLT_CNTL_UNK29_SHIFT,                NULL,   0 },
};

static const DebugRegValue w218x_tft_cli_clk_cntl_fields_src_sel_values[] = {
    { "XTAL",   W218X_TFT_CLI_CLK_CNTL_SRC_SEL_XTAL },
    { "PLL2",   W218X_TFT_CLI_CLK_CNTL_SRC_SEL_PLL2 },
};

static const DebugRegField w218x_tft_cli_clk_cntl_fields[] = {
    { "SRC_SEL",    W218X_TFT_CLI_CLK_CNTL_SRC_SEL,     W218X_TFT_CLI_CLK_CNTL_SRC_SEL_SHIFT,   w218x_tft_cli_clk_cntl_fields_src_sel_values,   ARRAY_SIZE(w218x_tft_cli_clk_cntl_fields_src_sel_values) },
    { "POST_DIV",   W218X_TFT_CLI_CLK_CNTL_POST_DIV,    W218X_TFT_CLI_CLK_CNTL_POST_DIV_SHIFT,  NULL,                                           0 },
};

static const DebugRegField w218x_pll_32_i2s_ref_fb_div_fields[] = {
    { "FB_DIV",     W218X_PLL_32_I2S_REF_FB_DIV_FB_DIV,     W218X_PLL_32_I2S_REF_FB_DIV_FB_DIV_SHIFT,   NULL,   0 },
    { "UNK10",      W218X_PLL_32_I2S_REF_FB_DIV_UNK10,      W218X_PLL_32_I2S_REF_FB_DIV_UNK10_SHIFT,    NULL,   0 },
    { "UNK12",      W218X_PLL_32_I2S_REF_FB_DIV_UNK12,      W218X_PLL_32_I2S_REF_FB_DIV_UNK12_SHIFT,    NULL,   0 },
    { "REF_DIV",    W218X_PLL_32_I2S_REF_FB_DIV_REF_DIV,    W218X_PLL_32_I2S_REF_FB_DIV_REF_DIV_SHIFT,  NULL,   0 },
    { "UNK28",      W218X_PLL_32_I2S_REF_FB_DIV_UNK28,      W218X_PLL_32_I2S_REF_FB_DIV_UNK28_SHIFT,    NULL,   0 },
    { "UNK29",      W218X_PLL_32_I2S_REF_FB_DIV_UNK29,      W218X_PLL_32_I2S_REF_FB_DIV_UNK29_SHIFT,    NULL,   0 },
    { "UNK31",      W218X_PLL_32_I2S_REF_FB_DIV_UNK31,      W218X_PLL_32_I2S_REF_FB_DIV_UNK31_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_pll_32_i2s_cntl_fields[] = {
    { "PWDN",   W218X_PLL_32_I2S_CNTL_PWDN,     W218X_PLL_32_I2S_CNTL_PWDN_SHIFT,   NULL,   0 },
    { "RESET",  W218X_PLL_32_I2S_CNTL_RESET,    W218X_PLL_32_I2S_CNTL_RESET_SHIFT,  NULL,   0 },
    { "PM_EN",  W218X_PLL_32_I2S_CNTL_PM_EN,    W218X_PLL_32_I2S_CNTL_PM_EN_SHIFT,  NULL,   0 },
    { "PCP",    W218X_PLL_32_I2S_CNTL_PCP,      W218X_PLL_32_I2S_CNTL_PCP_SHIFT,    NULL,   0 },
    { "PDC",    W218X_PLL_32_I2S_CNTL_PDC,      W218X_PLL_32_I2S_CNTL_PDC_SHIFT,    NULL,   0 },
    { "UNK8",   W218X_PLL_32_I2S_CNTL_UNK8,     W218X_PLL_32_I2S_CNTL_UNK8_SHIFT,   NULL,   0 },
    { "PVG",    W218X_PLL_32_I2S_CNTL_PVG,      W218X_PLL_32_I2S_CNTL_PVG_SHIFT,    NULL,   0 },
    { "UNK16",  W218X_PLL_32_I2S_CNTL_UNK16,    W218X_PLL_32_I2S_CNTL_UNK16_SHIFT,  NULL,   0 },
    { "UNK23",  W218X_PLL_32_I2S_CNTL_UNK23,    W218X_PLL_32_I2S_CNTL_UNK23_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_PLL_32_I2S_CNTL_UNK24,    W218X_PLL_32_I2S_CNTL_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_i2s_dac_cntl_fields[] = {
    { "CLK0_DIV",   W218X_I2S_DAC_CNTL_CLK0_DIV,    W218X_I2S_DAC_CNTL_CLK0_DIV_SHIFT,  NULL,   0 },
    { "UNK7",       W218X_I2S_DAC_CNTL_UNK7,        W218X_I2S_DAC_CNTL_UNK7_SHIFT,      NULL,   0 },
    { "CLK1_DIV",   W218X_I2S_DAC_CNTL_CLK1_DIV,    W218X_I2S_DAC_CNTL_CLK1_DIV_SHIFT,  NULL,   0 },
    { "UNK15",      W218X_I2S_DAC_CNTL_UNK15,       W218X_I2S_DAC_CNTL_UNK15_SHIFT,     NULL,   0 },
    { "CLK2_DIV",   W218X_I2S_DAC_CNTL_CLK2_DIV,    W218X_I2S_DAC_CNTL_CLK2_DIV_SHIFT,  NULL,   0 },
    { "UNK27",      W218X_I2S_DAC_CNTL_UNK27,       W218X_I2S_DAC_CNTL_UNK27_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_audio_clk_cntl_fields[] = {
    { "CLK0_SEL",   W218X_AUDIO_CLK_CNTL_CLK0_SEL,      W218X_AUDIO_CLK_CNTL_CLK0_SEL_SHIFT,    NULL,   0 },
    { "UNK2",       W218X_AUDIO_CLK_CNTL_UNK2,          W218X_AUDIO_CLK_CNTL_UNK2_SHIFT,        NULL,   0 },
    { "UNK3",       W218X_AUDIO_CLK_CNTL_UNK3,          W218X_AUDIO_CLK_CNTL_UNK3_SHIFT,        NULL,   0 },
    { "UNK4",       W218X_AUDIO_CLK_CNTL_UNK4,          W218X_AUDIO_CLK_CNTL_UNK4_SHIFT,        NULL,   0 },
    { "CLK_ON",     W218X_AUDIO_CLK_CNTL_CLK_ON,        W218X_AUDIO_CLK_CNTL_CLK_ON_SHIFT,      NULL,   0 },
    { "UNK7",       W218X_AUDIO_CLK_CNTL_UNK7,          W218X_AUDIO_CLK_CNTL_UNK7_SHIFT,        NULL,   0 },
    { "CLK0_ON",    W218X_AUDIO_CLK_CNTL_CLK0_ON,       W218X_AUDIO_CLK_CNTL_CLK0_ON_SHIFT,     NULL,   0 },
    { "UNK10",      W218X_AUDIO_CLK_CNTL_UNK10,         W218X_AUDIO_CLK_CNTL_UNK10_SHIFT,       NULL,   0 },
    { "UNK12",      W218X_AUDIO_CLK_CNTL_UNK12,         W218X_AUDIO_CLK_CNTL_UNK12_SHIFT,       NULL,   0 },
    { "UNK15",      W218X_AUDIO_CLK_CNTL_UNK15,         W218X_AUDIO_CLK_CNTL_UNK15_SHIFT,       NULL,   0 },
    { "UNK16",      W218X_AUDIO_CLK_CNTL_UNK16,         W218X_AUDIO_CLK_CNTL_UNK16_SHIFT,       NULL,   0 },
    { "RX_DIV_SEL", W218X_AUDIO_CLK_CNTL_RX_DIV_SEL,    W218X_AUDIO_CLK_CNTL_RX_DIV_SEL_SHIFT,  NULL,   0 },
    { "UNK19",      W218X_AUDIO_CLK_CNTL_UNK19,         W218X_AUDIO_CLK_CNTL_UNK19_SHIFT,       NULL,   0 },
    { "CLK1_ON",    W218X_AUDIO_CLK_CNTL_CLK1_ON,       W218X_AUDIO_CLK_CNTL_CLK1_ON_SHIFT,     NULL,   0 },
    { "UNK22",      W218X_AUDIO_CLK_CNTL_UNK22,         W218X_AUDIO_CLK_CNTL_UNK22_SHIFT,       NULL,   0 },
    { "UNK24",      W218X_AUDIO_CLK_CNTL_UNK24,         W218X_AUDIO_CLK_CNTL_UNK24_SHIFT,       NULL,   0 },
    { "CLK2_ON",    W218X_AUDIO_CLK_CNTL_CLK2_ON,       W218X_AUDIO_CLK_CNTL_CLK2_ON_SHIFT,     NULL,   0 },
    { "UNK26",      W218X_AUDIO_CLK_CNTL_UNK26,         W218X_AUDIO_CLK_CNTL_UNK26_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_rbbm_status_fields[] = {
    { "CMDFIFO_AVAIL",      W218X_RBBM_STATUS_CMDFIFO_AVAIL,    W218X_RBBM_STATUS_CMDFIFO_AVAIL_SHIFT,      NULL,   0 },
    { "UNK7",               W218X_RBBM_STATUS_UNK7,             W218X_RBBM_STATUS_UNK7_SHIFT,               NULL,   0 },
    { "HIRQ_ON_RBB",        W218X_RBBM_STATUS_HIRQ_ON_RBB,      W218X_RBBM_STATUS_HIRQ_ON_RBB_SHIFT,        NULL,   0 },
    { "CPRQ_ON_RBB",        W218X_RBBM_STATUS_CPRQ_ON_RBB,      W218X_RBBM_STATUS_CPRQ_ON_RBB_SHIFT,        NULL,   0 },
    { "CFRQ_ON_RBB",        W218X_RBBM_STATUS_CFRQ_ON_RBB,      W218X_RBBM_STATUS_CFRQ_ON_RBB_SHIFT,        NULL,   0 },
    { "HIRQ_IN_RTBUF",      W218X_RBBM_STATUS_HIRQ_IN_RTBUF,    W218X_RBBM_STATUS_HIRQ_IN_RTBUF_SHIFT,      NULL,   0 },
    { "CPRQ_IN_RTBUF",      W218X_RBBM_STATUS_CPRQ_IN_RTBUF,    W218X_RBBM_STATUS_CPRQ_IN_RTBUF_SHIFT,      NULL,   0 },
    { "CFRQ_IN_RTBUF",      W218X_RBBM_STATUS_CFRQ_IN_RTBUF,    W218X_RBBM_STATUS_CFRQ_IN_RTBUF_SHIFT,      NULL,   0 },
    { "CF_PIPE_BUSY",       W218X_RBBM_STATUS_CF_PIPE_BUSY,     W218X_RBBM_STATUS_CF_PIPE_BUSY_SHIFT,       NULL,   0 },
    { "ENG_EV_BUSY",        W218X_RBBM_STATUS_ENG_EV_BUSY,      W218X_RBBM_STATUS_ENG_EV_BUSY_SHIFT,        NULL,   0 },
    { "CP_CMDSTRM_BUSY",    W218X_RBBM_STATUS_CP_CMDSTRM_BUSY,  W218X_RBBM_STATUS_CP_CMDSTRM_BUSY_SHIFT,    NULL,   0 },
    { "E2_BUSY",            W218X_RBBM_STATUS_E2_BUSY,          W218X_RBBM_STATUS_E2_BUSY_SHIFT,            NULL,   0 },
    { "JM_BUSY",            W218X_RBBM_STATUS_JM_BUSY,          W218X_RBBM_STATUS_JM_BUSY_SHIFT,            NULL,   0 },
    { "BM_NOT_CLEAN",       W218X_RBBM_STATUS_BM_NOT_CLEAN,     W218X_RBBM_STATUS_BM_NOT_CLEAN_SHIFT,       NULL,   0 },
    { "E3_BUSY",            W218X_RBBM_STATUS_E3_BUSY,          W218X_RBBM_STATUS_E3_BUSY_SHIFT,            NULL,   0 },
    { "SAB_BUSY",           W218X_RBBM_STATUS_SAB_BUSY,         W218X_RBBM_STATUS_SAB_BUSY_SHIFT,           NULL,   0 },
    { "UNK22",              W218X_RBBM_STATUS_UNK22,            W218X_RBBM_STATUS_UNK22_SHIFT,              NULL,   0 },
    { "GUI_ACTIVE",         W218X_RBBM_STATUS_GUI_ACTIVE,       W218X_RBBM_STATUS_GUI_ACTIVE_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_rbbm_cntl_fields[] = {
    { "RB_SETTLE",          W218X_RBBM_CNTL_RB_SETTLE,          W218X_RBBM_CNTL_RB_SETTLE_SHIFT,        NULL,   0 },
    { "ABORTCLKS_HI",       W218X_RBBM_CNTL_ABORTCLKS_HI,       W218X_RBBM_CNTL_ABORTCLKS_HI_SHIFT,     NULL,   0 },
    { "UNK7",               W218X_RBBM_CNTL_UNK7,               W218X_RBBM_CNTL_UNK7_SHIFT,             NULL,   0 },
    { "ABORTCLKS_CP",       W218X_RBBM_CNTL_ABORTCLKS_CP,       W218X_RBBM_CNTL_ABORTCLKS_CP_SHIFT,     NULL,   0 },
    { "UNK11",              W218X_RBBM_CNTL_UNK11,              W218X_RBBM_CNTL_UNK11_SHIFT,            NULL,   0 },
    { "ABORTCLKS_CFIFO",    W218X_RBBM_CNTL_ABORTCLKS_CFIFO,    W218X_RBBM_CNTL_ABORTCLKS_CFIFO_SHIFT,  NULL,   0 },
    { "UNK15",              W218X_RBBM_CNTL_UNK15,              W218X_RBBM_CNTL_UNK15_SHIFT,            NULL,   0 },
    { "CPQ_DATA_SWAP",      W218X_RBBM_CNTL_CPQ_DATA_SWAP,      W218X_RBBM_CNTL_CPQ_DATA_SWAP_SHIFT,    NULL,   0 },
    { "NO_ABORT_I2C",       W218X_RBBM_CNTL_NO_ABORT_I2C,       W218X_RBBM_CNTL_NO_ABORT_I2C_SHIFT,     NULL,   0 },
    { "NO_ABORT_E3",        W218X_RBBM_CNTL_NO_ABORT_E3,        W218X_RBBM_CNTL_NO_ABORT_E3_SHIFT,      NULL,   0 },
    { "NO_ABORT_RTDMA",     W218X_RBBM_CNTL_NO_ABORT_RTDMA,     W218X_RBBM_CNTL_NO_ABORT_RTDMA_SHIFT,   NULL,   0 },
    { "NO_ABORT_SAB",       W218X_RBBM_CNTL_NO_ABORT_SAB,       W218X_RBBM_CNTL_NO_ABORT_SAB_SHIFT,     NULL,   0 },
    { "NO_ABORT_IDCT",      W218X_RBBM_CNTL_NO_ABORT_IDCT,      W218X_RBBM_CNTL_NO_ABORT_IDCT_SHIFT,    NULL,   0 },
    { "NO_ABORT_USB",       W218X_RBBM_CNTL_NO_ABORT_USB,       W218X_RBBM_CNTL_NO_ABORT_USB_SHIFT,     NULL,   0 },
    { "NO_ABORT_TS",        W218X_RBBM_CNTL_NO_ABORT_TS,        W218X_RBBM_CNTL_NO_ABORT_TS_SHIFT,      NULL,   0 },
    { "NO_ABORT_CP",        W218X_RBBM_CNTL_NO_ABORT_CP,        W218X_RBBM_CNTL_NO_ABORT_CP_SHIFT,      NULL,   0 },
    { "NO_ABORT_HI",        W218X_RBBM_CNTL_NO_ABORT_HI,        W218X_RBBM_CNTL_NO_ABORT_HI_SHIFT,      NULL,   0 },
    { "NO_ABORT_SD",        W218X_RBBM_CNTL_NO_ABORT_SD,        W218X_RBBM_CNTL_NO_ABORT_SD_SHIFT,      NULL,   0 },
    { "NO_ABORT_MC",        W218X_RBBM_CNTL_NO_ABORT_MC,        W218X_RBBM_CNTL_NO_ABORT_MC_SHIFT,      NULL,   0 },
    { "NO_ABORT_BM",        W218X_RBBM_CNTL_NO_ABORT_BM,        W218X_RBBM_CNTL_NO_ABORT_BM_SHIFT,      NULL,   0 },
    { "NO_ABORT_VIP",       W218X_RBBM_CNTL_NO_ABORT_VIP,       W218X_RBBM_CNTL_NO_ABORT_VIP_SHIFT,     NULL,   0 },
    { "NO_ABORT_DISP",      W218X_RBBM_CNTL_NO_ABORT_DISP,      W218X_RBBM_CNTL_NO_ABORT_DISP_SHIFT,    NULL,   0 },
    { "NO_ABORT_CG",        W218X_RBBM_CNTL_NO_ABORT_CG,        W218X_RBBM_CNTL_NO_ABORT_CG_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_rbbm_soft_reset_fields[] = {
    { "SOFT_RESET_CP",      W218X_RBBM_SOFT_RESET_SOFT_RESET_CP,    W218X_RBBM_SOFT_RESET_SOFT_RESET_CP_SHIFT,      NULL,   0 },
    { "SOFT_RESET_HI",      W218X_RBBM_SOFT_RESET_SOFT_RESET_HI,    W218X_RBBM_SOFT_RESET_SOFT_RESET_HI_SHIFT,      NULL,   0 },
    { "SOFT_RESET_TS",      W218X_RBBM_SOFT_RESET_SOFT_RESET_TS,    W218X_RBBM_SOFT_RESET_SOFT_RESET_TS_SHIFT,      NULL,   0 },
    { "JPEG",               W218X_RBBM_SOFT_RESET_JPEG,             W218X_RBBM_SOFT_RESET_JPEG_SHIFT,               NULL,   0 },
    { "SOFT_RESET_E3",      W218X_RBBM_SOFT_RESET_SOFT_RESET_E3,    W218X_RBBM_SOFT_RESET_SOFT_RESET_E3_SHIFT,      NULL,   0 },
    { "SOFT_RESET_E2",      W218X_RBBM_SOFT_RESET_SOFT_RESET_E2,    W218X_RBBM_SOFT_RESET_SOFT_RESET_E2_SHIFT,      NULL,   0 },
    { "SOFT_RESET_USB",     W218X_RBBM_SOFT_RESET_SOFT_RESET_USB,   W218X_RBBM_SOFT_RESET_SOFT_RESET_USB_SHIFT,     NULL,   0 },
    { "SOFT_RESET_SD",      W218X_RBBM_SOFT_RESET_SOFT_RESET_SD,    W218X_RBBM_SOFT_RESET_SOFT_RESET_SD_SHIFT,      NULL,   0 },
    { "SOFT_RESET_MC",      W218X_RBBM_SOFT_RESET_SOFT_RESET_MC,    W218X_RBBM_SOFT_RESET_SOFT_RESET_MC_SHIFT,      NULL,   0 },
    { "SOFT_RESET_BM",      W218X_RBBM_SOFT_RESET_SOFT_RESET_BM,    W218X_RBBM_SOFT_RESET_SOFT_RESET_BM_SHIFT,      NULL,   0 },
    { "VIP",                W218X_RBBM_SOFT_RESET_VIP,              W218X_RBBM_SOFT_RESET_VIP_SHIFT,                NULL,   0 },
    { "SOFT_RESET_DISP",    W218X_RBBM_SOFT_RESET_SOFT_RESET_DISP,  W218X_RBBM_SOFT_RESET_SOFT_RESET_DISP_SHIFT,    NULL,   0 },
    { "SOFT_RESET_CG",      W218X_RBBM_SOFT_RESET_SOFT_RESET_CG,    W218X_RBBM_SOFT_RESET_SOFT_RESET_CG_SHIFT,      NULL,   0 },
    { "SOFT_RESET_SAB",     W218X_RBBM_SOFT_RESET_SOFT_RESET_SAB,   W218X_RBBM_SOFT_RESET_SOFT_RESET_SAB_SHIFT,     NULL,   0 },
    { "SOFT_RESET_I2C",     W218X_RBBM_SOFT_RESET_SOFT_RESET_I2C,   W218X_RBBM_SOFT_RESET_SOFT_RESET_I2C_SHIFT,     NULL,   0 },
    { "SOFT_RESET_QSPI",    W218X_RBBM_SOFT_RESET_SOFT_RESET_QSPI,  W218X_RBBM_SOFT_RESET_SOFT_RESET_QSPI_SHIFT,    NULL,   0 },
    { "AUDIO",              W218X_RBBM_SOFT_RESET_AUDIO,            W218X_RBBM_SOFT_RESET_AUDIO_SHIFT,              NULL,   0 },
    { "UNK17",              W218X_RBBM_SOFT_RESET_UNK17,            W218X_RBBM_SOFT_RESET_UNK17_SHIFT,              NULL,   0 },
    { "DSP0",               W218X_RBBM_SOFT_RESET_DSP0,             W218X_RBBM_SOFT_RESET_DSP0_SHIFT,               NULL,   0 },
    { "DSP1",               W218X_RBBM_SOFT_RESET_DSP1,             W218X_RBBM_SOFT_RESET_DSP1_SHIFT,               NULL,   0 },
    { "UNK22",              W218X_RBBM_SOFT_RESET_UNK22,            W218X_RBBM_SOFT_RESET_UNK22_SHIFT,              NULL,   0 },
    { "UNK23",              W218X_RBBM_SOFT_RESET_UNK23,            W218X_RBBM_SOFT_RESET_UNK23_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_mmreg_154_fields[] = {
    { "UNK0",   W218X_MMREG_154_UNK0,   W218X_MMREG_154_UNK0_SHIFT,     NULL,   0 },
    { "UNK10",  W218X_MMREG_154_UNK10,  W218X_MMREG_154_UNK10_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_158_fields[] = {
    { "UNK0",   W218X_MMREG_158_UNK0,   W218X_MMREG_158_UNK0_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp_int_mask_fields[] = {
    { "CRTC_INT_MASK",          W218X_DSP_INT_MASK_CRTC_INT_MASK,           W218X_DSP_INT_MASK_CRTC_INT_MASK_SHIFT,         NULL,   0 },
    { "SD_INT_MASK",            W218X_DSP_INT_MASK_SD_INT_MASK,             W218X_DSP_INT_MASK_SD_INT_MASK_SHIFT,           NULL,   0 },
    { "PM4_IDLE_INT_MASK",      W218X_DSP_INT_MASK_PM4_IDLE_INT_MASK,       W218X_DSP_INT_MASK_PM4_IDLE_INT_MASK_SHIFT,     NULL,   0 },
    { "DMA_INT_MASK",           W218X_DSP_INT_MASK_DMA_INT_MASK,            W218X_DSP_INT_MASK_DMA_INT_MASK_SHIFT,          NULL,   0 },
    { "UNK4",                   W218X_DSP_INT_MASK_UNK4,                    W218X_DSP_INT_MASK_UNK4_SHIFT,                  NULL,   0 },
    { "I2C_INT_MASK",           W218X_DSP_INT_MASK_I2C_INT_MASK,            W218X_DSP_INT_MASK_I2C_INT_MASK_SHIFT,          NULL,   0 },
    { "UNK6",                   W218X_DSP_INT_MASK_UNK6,                    W218X_DSP_INT_MASK_UNK6_SHIFT,                  NULL,   0 },
    { "RB_WATERMARK_INT_MASK",  W218X_DSP_INT_MASK_RB_WATERMARK_INT_MASK,   W218X_DSP_INT_MASK_RB_WATERMARK_INT_MASK_SHIFT, NULL,   0 },
    { "UNK8",                   W218X_DSP_INT_MASK_UNK8,                    W218X_DSP_INT_MASK_UNK8_SHIFT,                  NULL,   0 },
    { "RTDMA_INT_MASK",         W218X_DSP_INT_MASK_RTDMA_INT_MASK,          W218X_DSP_INT_MASK_RTDMA_INT_MASK_SHIFT,        NULL,   0 },
    { "UNK10",                  W218X_DSP_INT_MASK_UNK10,                   W218X_DSP_INT_MASK_UNK10_SHIFT,                 NULL,   0 },
    { "DSP0_INT_MASK",          W218X_DSP_INT_MASK_DSP0_INT_MASK,           W218X_DSP_INT_MASK_DSP0_INT_MASK_SHIFT,         NULL,   0 },
    { "UNK15",                  W218X_DSP_INT_MASK_UNK15,                   W218X_DSP_INT_MASK_UNK15_SHIFT,                 NULL,   0 },
    { "DSP1_INT_MASK",          W218X_DSP_INT_MASK_DSP1_INT_MASK,           W218X_DSP_INT_MASK_DSP1_INT_MASK_SHIFT,         NULL,   0 },
    { "UNK27",                  W218X_DSP_INT_MASK_UNK27,                   W218X_DSP_INT_MASK_UNK27_SHIFT,                 NULL,   0 },
    { "GUI_IDLE_INT_MASK",      W218X_DSP_INT_MASK_GUI_IDLE_INT_MASK,       W218X_DSP_INT_MASK_GUI_IDLE_INT_MASK_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_mem_cntl_fields[] = {
    { "EN_MEM_CH0",         W218X_MEM_CNTL_EN_MEM_CH0,          W218X_MEM_CNTL_EN_MEM_CH0_SHIFT,            NULL,   0 },
    { "EN_MEM_CH1",         W218X_MEM_CNTL_EN_MEM_CH1,          W218X_MEM_CNTL_EN_MEM_CH1_SHIFT,            NULL,   0 },
    { "EN_MEM_CH2",         W218X_MEM_CNTL_EN_MEM_CH2,          W218X_MEM_CNTL_EN_MEM_CH2_SHIFT,            NULL,   0 },
    { "INT_MEM_MAPPING",    W218X_MEM_CNTL_INT_MEM_MAPPING,     W218X_MEM_CNTL_INT_MEM_MAPPING_SHIFT,       NULL,   0 },
    { "MC_CIF_CLEAN_DELAY", W218X_MEM_CNTL_MC_CIF_CLEAN_DELAY,  W218X_MEM_CNTL_MC_CIF_CLEAN_DELAY_SHIFT,    NULL,   0 },
    { "UNK6",               W218X_MEM_CNTL_UNK6,                W218X_MEM_CNTL_UNK6_SHIFT,                  NULL,   0 },
    { "UNK11",              W218X_MEM_CNTL_UNK11,               W218X_MEM_CNTL_UNK11_SHIFT,                 NULL,   0 },
};

static const DebugRegField w218x_mem_arb_fields[] = {
    { "DISP_TIME_SLOT", W218X_MEM_ARB_DISP_TIME_SLOT,   W218X_MEM_ARB_DISP_TIME_SLOT_SHIFT, NULL,   0 },
    { "DISP_TIMER",     W218X_MEM_ARB_DISP_TIMER,       W218X_MEM_ARB_DISP_TIMER_SHIFT,     NULL,   0 },
    { "ARB_OPTION",     W218X_MEM_ARB_ARB_OPTION,       W218X_MEM_ARB_ARB_OPTION_SHIFT,     NULL,   0 },
    { "UNK9",           W218X_MEM_ARB_UNK9,             W218X_MEM_ARB_UNK9_SHIFT,           NULL,   0 },
    { "UNK10",          W218X_MEM_ARB_UNK10,            W218X_MEM_ARB_UNK10_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_mc_fb_location_fields[] = {
    { "MC_FB_START",    W218X_MC_FB_LOCATION_MC_FB_START,   W218X_MC_FB_LOCATION_MC_FB_START_SHIFT, NULL,   0 },
    { "MC_FB_TOP",      W218X_MC_FB_LOCATION_MC_FB_TOP,     W218X_MC_FB_LOCATION_MC_FB_TOP_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mem_ext_cntl_fields[] = {
    { "MEM_EXT_ENABLE",         W218X_MEM_EXT_CNTL_MEM_EXT_ENABLE,          W218X_MEM_EXT_CNTL_MEM_EXT_ENABLE_SHIFT,        NULL,   0 },
    { "MEM_AP_ENABLE",          W218X_MEM_EXT_CNTL_MEM_AP_ENABLE,           W218X_MEM_EXT_CNTL_MEM_AP_ENABLE_SHIFT,         NULL,   0 },
    { "MEM_ADDR_MAPPING",       W218X_MEM_EXT_CNTL_MEM_ADDR_MAPPING,        W218X_MEM_EXT_CNTL_MEM_ADDR_MAPPING_SHIFT,      NULL,   0 },
    { "MEM_WDOE_CNTL",          W218X_MEM_EXT_CNTL_MEM_WDOE_CNTL,           W218X_MEM_EXT_CNTL_MEM_WDOE_CNTL_SHIFT,         NULL,   0 },
    { "MEM_WDOE_EXTEND",        W218X_MEM_EXT_CNTL_MEM_WDOE_EXTEND,         W218X_MEM_EXT_CNTL_MEM_WDOE_EXTEND_SHIFT,       NULL,   0 },
    { "UNK7",                   W218X_MEM_EXT_CNTL_UNK7,                    W218X_MEM_EXT_CNTL_UNK7_SHIFT,                  NULL,   0 },
    { "MEM_PAGE_TIMER",         W218X_MEM_EXT_CNTL_MEM_PAGE_TIMER,          W218X_MEM_EXT_CNTL_MEM_PAGE_TIMER_SHIFT,        NULL,   0 },
    { "MEM_DYNAMIC_CKE",        W218X_MEM_EXT_CNTL_MEM_DYNAMIC_CKE,         W218X_MEM_EXT_CNTL_MEM_DYNAMIC_CKE_SHIFT,       NULL,   0 },
    { "MEM_SDRAM_TRI_EN",       W218X_MEM_EXT_CNTL_MEM_SDRAM_TRI_EN,        W218X_MEM_EXT_CNTL_MEM_SDRAM_TRI_EN_SHIFT,      NULL,   0 },
    { "MEM_SELF_REFRESH_EN",    W218X_MEM_EXT_CNTL_MEM_SELF_REFRESH_EN,     W218X_MEM_EXT_CNTL_MEM_SELF_REFRESH_EN_SHIFT,   NULL,   0 },
    { "MEM_POWER_DOWN",         W218X_MEM_EXT_CNTL_MEM_POWER_DOWN,          W218X_MEM_EXT_CNTL_MEM_POWER_DOWN_SHIFT,        NULL,   0 },
    { "MEM_HW_POWER_DOWN_EN",   W218X_MEM_EXT_CNTL_MEM_HW_POWER_DOWN_EN,    W218X_MEM_EXT_CNTL_MEM_HW_POWER_DOWN_EN_SHIFT,  NULL,   0 },
    { "MEM_POWER_DOWN_STAT",    W218X_MEM_EXT_CNTL_MEM_POWER_DOWN_STAT,     W218X_MEM_EXT_CNTL_MEM_POWER_DOWN_STAT_SHIFT,   NULL,   0 },
    { "UNK22",                  W218X_MEM_EXT_CNTL_UNK22,                   W218X_MEM_EXT_CNTL_UNK22_SHIFT,                 NULL,   0 },
    { "MEM_PD_MCK",             W218X_MEM_EXT_CNTL_MEM_PD_MCK,              W218X_MEM_EXT_CNTL_MEM_PD_MCK_SHIFT,            NULL,   0 },
    { "MEM_PD_MA",              W218X_MEM_EXT_CNTL_MEM_PD_MA,               W218X_MEM_EXT_CNTL_MEM_PD_MA_SHIFT,             NULL,   0 },
    { "MEM_PD_MDQ",             W218X_MEM_EXT_CNTL_MEM_PD_MDQ,              W218X_MEM_EXT_CNTL_MEM_PD_MDQ_SHIFT,            NULL,   0 },
    { "MEM_TRISTATE_MCK",       W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCK,        W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCK_SHIFT,      NULL,   0 },
    { "MEM_TRISTATE_MA",        W218X_MEM_EXT_CNTL_MEM_TRISTATE_MA,         W218X_MEM_EXT_CNTL_MEM_TRISTATE_MA_SHIFT,       NULL,   0 },
    { "MEM_TRISTATE_MCKE",      W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCKE,       W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCKE_SHIFT,     NULL,   0 },
    { "MEM_INVERT_MCK",         W218X_MEM_EXT_CNTL_MEM_INVERT_MCK,          W218X_MEM_EXT_CNTL_MEM_INVERT_MCK_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_mc_ext_mem_location_fields[] = {
    { "MC_EXT_MEM_START",   W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_START, W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_START_SHIFT,   NULL,   0 },
    { "MC_EXT_MEM_TOP",     W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_TOP,   W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_TOP_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_mem_ext_timing_cntl_fields[] = {
    { "MEM_TRP",            W218X_MEM_EXT_TIMING_CNTL_MEM_TRP,          W218X_MEM_EXT_TIMING_CNTL_MEM_TRP_SHIFT,            NULL,   0 },
    { "MEM_TRCD",           W218X_MEM_EXT_TIMING_CNTL_MEM_TRCD,         W218X_MEM_EXT_TIMING_CNTL_MEM_TRCD_SHIFT,           NULL,   0 },
    { "MEM_TRAS",           W218X_MEM_EXT_TIMING_CNTL_MEM_TRAS,         W218X_MEM_EXT_TIMING_CNTL_MEM_TRAS_SHIFT,           NULL,   0 },
    { "UNK7",               W218X_MEM_EXT_TIMING_CNTL_UNK7,             W218X_MEM_EXT_TIMING_CNTL_UNK7_SHIFT,               NULL,   0 },
    { "MEM_TRRD",           W218X_MEM_EXT_TIMING_CNTL_MEM_TRRD,         W218X_MEM_EXT_TIMING_CNTL_MEM_TRRD_SHIFT,           NULL,   0 },
    { "MEM_TR2W",           W218X_MEM_EXT_TIMING_CNTL_MEM_TR2W,         W218X_MEM_EXT_TIMING_CNTL_MEM_TR2W_SHIFT,           NULL,   0 },
    { "MEM_TWR",            W218X_MEM_EXT_TIMING_CNTL_MEM_TWR,          W218X_MEM_EXT_TIMING_CNTL_MEM_TWR_SHIFT,            NULL,   0 },
    { "UNK14",              W218X_MEM_EXT_TIMING_CNTL_UNK14,            W218X_MEM_EXT_TIMING_CNTL_UNK14_SHIFT,              NULL,   0 },
    { "MEM_TWR_MODE",       W218X_MEM_EXT_TIMING_CNTL_MEM_TWR_MODE,     W218X_MEM_EXT_TIMING_CNTL_MEM_TWR_MODE_SHIFT,       NULL,   0 },
    { "UNK19",              W218X_MEM_EXT_TIMING_CNTL_UNK19,            W218X_MEM_EXT_TIMING_CNTL_UNK19_SHIFT,              NULL,   0 },
    { "MEM_REFRESH_DIS",    W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_DIS,  W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_DIS_SHIFT,    NULL,   0 },
    { "UNK21",              W218X_MEM_EXT_TIMING_CNTL_UNK21,            W218X_MEM_EXT_TIMING_CNTL_UNK21_SHIFT,              NULL,   0 },
    { "MEM_REFRESH_RATE",   W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_RATE, W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_RATE_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mem_sdram_mode_reg_fields[] = {
    { "MEM_MODE_REG",       W218X_MEM_SDRAM_MODE_REG_MEM_MODE_REG,          W218X_MEM_SDRAM_MODE_REG_MEM_MODE_REG_SHIFT,        NULL,   0 },
    { "UNK14",              W218X_MEM_SDRAM_MODE_REG_UNK14,                 W218X_MEM_SDRAM_MODE_REG_UNK14_SHIFT,               NULL,   0 },
    { "MEM_READ_LATENCY",   W218X_MEM_SDRAM_MODE_REG_MEM_READ_LATENCY,      W218X_MEM_SDRAM_MODE_REG_MEM_READ_LATENCY_SHIFT,    NULL,   0 },
    { "MEM_SCHMEN_LATENCY", W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_LATENCY,    W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_LATENCY_SHIFT,  NULL,   0 },
    { "MEM_CAS_LATENCY",    W218X_MEM_SDRAM_MODE_REG_MEM_CAS_LATENCY,       W218X_MEM_SDRAM_MODE_REG_MEM_CAS_LATENCY_SHIFT,     NULL,   0 },
    { "MEM_SCHMEN_EXTEND",  W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_EXTEND,     W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_EXTEND_SHIFT,   NULL,   0 },
    { "UNK23",              W218X_MEM_SDRAM_MODE_REG_UNK23,                 W218X_MEM_SDRAM_MODE_REG_UNK23_SHIFT,               NULL,   0 },
    { "DATA_BUS_32BIT",     W218X_MEM_SDRAM_MODE_REG_DATA_BUS_32BIT,        W218X_MEM_SDRAM_MODE_REG_DATA_BUS_32BIT_SHIFT,      NULL,   0 },
    { "UNK25",              W218X_MEM_SDRAM_MODE_REG_UNK25,                 W218X_MEM_SDRAM_MODE_REG_UNK25_SHIFT,               NULL,   0 },
    { "MEM_SDRAM_RESET",    W218X_MEM_SDRAM_MODE_REG_MEM_SDRAM_RESET,       W218X_MEM_SDRAM_MODE_REG_MEM_SDRAM_RESET_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_mem_io_cntl_fields[] = {
    { "MEM_SN_MCK",     W218X_MEM_IO_CNTL_MEM_SN_MCK,   W218X_MEM_IO_CNTL_MEM_SN_MCK_SHIFT,     NULL,   0 },
    { "MEM_SN_MA",      W218X_MEM_IO_CNTL_MEM_SN_MA,    W218X_MEM_IO_CNTL_MEM_SN_MA_SHIFT,      NULL,   0 },
    { "MEM_SN_MDQ",     W218X_MEM_IO_CNTL_MEM_SN_MDQ,   W218X_MEM_IO_CNTL_MEM_SN_MDQ_SHIFT,     NULL,   0 },
    { "MEM_SRN_MCK",    W218X_MEM_IO_CNTL_MEM_SRN_MCK,  W218X_MEM_IO_CNTL_MEM_SRN_MCK_SHIFT,    NULL,   0 },
    { "MEM_SRN_MA",     W218X_MEM_IO_CNTL_MEM_SRN_MA,   W218X_MEM_IO_CNTL_MEM_SRN_MA_SHIFT,     NULL,   0 },
    { "MEM_SRN_MDQ",    W218X_MEM_IO_CNTL_MEM_SRN_MDQ,  W218X_MEM_IO_CNTL_MEM_SRN_MDQ_SHIFT,    NULL,   0 },
    { "UNK15",          W218X_MEM_IO_CNTL_UNK15,        W218X_MEM_IO_CNTL_UNK15_SHIFT,          NULL,   0 },
    { "MEM_SP_MCK",     W218X_MEM_IO_CNTL_MEM_SP_MCK,   W218X_MEM_IO_CNTL_MEM_SP_MCK_SHIFT,     NULL,   0 },
    { "MEM_SP_MA",      W218X_MEM_IO_CNTL_MEM_SP_MA,    W218X_MEM_IO_CNTL_MEM_SP_MA_SHIFT,      NULL,   0 },
    { "MEM_SP_MDQ",     W218X_MEM_IO_CNTL_MEM_SP_MDQ,   W218X_MEM_IO_CNTL_MEM_SP_MDQ_SHIFT,     NULL,   0 },
    { "MEM_SRP_MCK",    W218X_MEM_IO_CNTL_MEM_SRP_MCK,  W218X_MEM_IO_CNTL_MEM_SRP_MCK_SHIFT,    NULL,   0 },
    { "MEM_SRP_MA",     W218X_MEM_IO_CNTL_MEM_SRP_MA,   W218X_MEM_IO_CNTL_MEM_SRP_MA_SHIFT,     NULL,   0 },
    { "MEM_SRP_MDQ",    W218X_MEM_IO_CNTL_MEM_SRP_MDQ,  W218X_MEM_IO_CNTL_MEM_SRP_MDQ_SHIFT,    NULL,   0 },
    { "UNK31",          W218X_MEM_IO_CNTL_UNK31,        W218X_MEM_IO_CNTL_UNK31_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_mc_ext_blk_cntl_fields[] = {
    { "UNK0",               W218X_MC_EXT_BLK_CNTL_UNK0,             W218X_MC_EXT_BLK_CNTL_UNK0_SHIFT,               NULL,   0 },
    { "UNK1",               W218X_MC_EXT_BLK_CNTL_UNK1,             W218X_MC_EXT_BLK_CNTL_UNK1_SHIFT,               NULL,   0 },
    { "MEM_ENHIO_ENABLE",   W218X_MC_EXT_BLK_CNTL_MEM_ENHIO_ENABLE, W218X_MC_EXT_BLK_CNTL_MEM_ENHIO_ENABLE_SHIFT,   NULL,   0 },
    { "UNK9",               W218X_MC_EXT_BLK_CNTL_UNK9,             W218X_MC_EXT_BLK_CNTL_UNK9_SHIFT,               NULL,   0 },
    { "COL_BITS",           W218X_MC_EXT_BLK_CNTL_COL_BITS,         W218X_MC_EXT_BLK_CNTL_COL_BITS_SHIFT,           NULL,   0 },
    { "ROW_BITS",           W218X_MC_EXT_BLK_CNTL_ROW_BITS,         W218X_MC_EXT_BLK_CNTL_ROW_BITS_SHIFT,           NULL,   0 },
    { "BANKS_4",            W218X_MC_EXT_BLK_CNTL_BANKS_4,          W218X_MC_EXT_BLK_CNTL_BANKS_4_SHIFT,            NULL,   0 },
    { "UNK21",              W218X_MC_EXT_BLK_CNTL_UNK21,            W218X_MC_EXT_BLK_CNTL_UNK21_SHIFT,              NULL,   0 },
    { "EXT_MEM_CFG24",      W218X_MC_EXT_BLK_CNTL_EXT_MEM_CFG24,    W218X_MC_EXT_BLK_CNTL_EXT_MEM_CFG24_SHIFT,      NULL,   0 },
    { "UNK25",              W218X_MC_EXT_BLK_CNTL_UNK25,            W218X_MC_EXT_BLK_CNTL_UNK25_SHIFT,              NULL,   0 },
    { "UNK26",              W218X_MC_EXT_BLK_CNTL_UNK26,            W218X_MC_EXT_BLK_CNTL_UNK26_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_mc_bist_cntl_fields[] = {
    { "MC_BIST_CNTL",   W218X_MC_BIST_CNTL_MC_BIST_CNTL,    W218X_MC_BIST_CNTL_MC_BIST_CNTL_SHIFT,  NULL,   0 },
    { "UNK16",          W218X_MC_BIST_CNTL_UNK16,           W218X_MC_BIST_CNTL_UNK16_SHIFT,         NULL,   0 },
    { "UNK23",          W218X_MC_BIST_CNTL_UNK23,           W218X_MC_BIST_CNTL_UNK23_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_mc_status_fields[] = {
    { "MEM_POWER_UP_STAT",      W218X_MC_STATUS_MEM_POWER_UP_STAT,      W218X_MC_STATUS_MEM_POWER_UP_STAT_SHIFT,        NULL,   0 },
    { "MEM_POWER_DOWN_STAT",    W218X_MC_STATUS_MEM_POWER_DOWN_STAT,    W218X_MC_STATUS_MEM_POWER_DOWN_STAT_SHIFT,      NULL,   0 },
    { "UNK2",                   W218X_MC_STATUS_UNK2,                   W218X_MC_STATUS_UNK2_SHIFT,                     NULL,   0 },
    { "ENHIO_MEM_BUSY_STAT",    W218X_MC_STATUS_ENHIO_MEM_BUSY_STAT,    W218X_MC_STATUS_ENHIO_MEM_BUSY_STAT_SHIFT,      NULL,   0 },
    { "UNK7",                   W218X_MC_STATUS_UNK7,                   W218X_MC_STATUS_UNK7_SHIFT,                     NULL,   0 },
    { "INVALID_WRITE_STAT",     W218X_MC_STATUS_INVALID_WRITE_STAT,     W218X_MC_STATUS_INVALID_WRITE_STAT_SHIFT,       NULL,   0 },
    { "INVALID_READ_STAT",      W218X_MC_STATUS_INVALID_READ_STAT,      W218X_MC_STATUS_INVALID_READ_STAT_SHIFT,        NULL,   0 },
    { "READ_DATA_ERROR_STAT",   W218X_MC_STATUS_READ_DATA_ERROR_STAT,   W218X_MC_STATUS_READ_DATA_ERROR_STAT_SHIFT,     NULL,   0 },
    { "UNK11",                  W218X_MC_STATUS_UNK11,                  W218X_MC_STATUS_UNK11_SHIFT,                    NULL,   0 },
    { "INT_MEM_CH0_BUSY_STAT",  W218X_MC_STATUS_INT_MEM_CH0_BUSY_STAT,  W218X_MC_STATUS_INT_MEM_CH0_BUSY_STAT_SHIFT,    NULL,   0 },
    { "INT_MEM_CH1_BUSY_STAT",  W218X_MC_STATUS_INT_MEM_CH1_BUSY_STAT,  W218X_MC_STATUS_INT_MEM_CH1_BUSY_STAT_SHIFT,    NULL,   0 },
    { "INT_MEM_CH2_BUSY_STAT",  W218X_MC_STATUS_INT_MEM_CH2_BUSY_STAT,  W218X_MC_STATUS_INT_MEM_CH2_BUSY_STAT_SHIFT,    NULL,   0 },
    { "UNK15",                  W218X_MC_STATUS_UNK15,                  W218X_MC_STATUS_UNK15_SHIFT,                    NULL,   0 },
    { "UNK16",                  W218X_MC_STATUS_UNK16,                  W218X_MC_STATUS_UNK16_SHIFT,                    NULL,   0 },
    { "UNK18",                  W218X_MC_STATUS_UNK18,                  W218X_MC_STATUS_UNK18_SHIFT,                    NULL,   0 },
};

static const DebugRegField w218x_mc_enhio_mem_location_fields[] = {
    { "MC_ENHIO_MEM_START", W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_START, W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_START_SHIFT,   NULL,   0 },
    { "MC_ENHIO_MEM_TOP",   W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_TOP,   W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_TOP_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_mc_debug_fields[] = {
    { "UNK0",           W218X_MC_DEBUG_UNK0,            W218X_MC_DEBUG_UNK0_SHIFT,          NULL,   0 },
    { "UNK1",           W218X_MC_DEBUG_UNK1,            W218X_MC_DEBUG_UNK1_SHIFT,          NULL,   0 },
    { "MC_DEBUG_SEL",   W218X_MC_DEBUG_MC_DEBUG_SEL,    W218X_MC_DEBUG_MC_DEBUG_SEL_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_mmreg_1c8_fields[] = {
    { "UNK0",   W218X_MMREG_1C8_UNK0,   W218X_MMREG_1C8_UNK0_SHIFT,     NULL,   0 },
    { "UNK16",  W218X_MMREG_1C8_UNK16,  W218X_MMREG_1C8_UNK16_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_1cc_fields[] = {
    { "UNK0",   W218X_MMREG_1CC_UNK0,   W218X_MMREG_1CC_UNK0_SHIFT,     NULL,   0 },
    { "UNK6",   W218X_MMREG_1CC_UNK6,   W218X_MMREG_1CC_UNK6_SHIFT,     NULL,   0 },
    { "UNK8",   W218X_MMREG_1CC_UNK8,   W218X_MMREG_1CC_UNK8_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_MMREG_1CC_UNK24,  W218X_MMREG_1CC_UNK24_SHIFT,    NULL,   0 },
    { "UNK31",  W218X_MMREG_1CC_UNK31,  W218X_MMREG_1CC_UNK31_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_1d4_fields[] = {
    { "FIRST",  W218X_MMREG_1D4_FIRST,  W218X_MMREG_1D4_FIRST_SHIFT,    NULL,   0 },
    { "UNK22",  W218X_MMREG_1D4_UNK22,  W218X_MMREG_1D4_UNK22_SHIFT,    NULL,   0 },
    { "SIZE",   W218X_MMREG_1D4_SIZE,   W218X_MMREG_1D4_SIZE_SHIFT,     NULL,   0 },
    { "UNK27",  W218X_MMREG_1D4_UNK27,  W218X_MMREG_1D4_UNK27_SHIFT,    NULL,   0 },
    { "EN",     W218X_MMREG_1D4_EN,     W218X_MMREG_1D4_EN_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_mmreg_1d8_fields[] = {
    { "FIRST",  W218X_MMREG_1D8_FIRST,  W218X_MMREG_1D8_FIRST_SHIFT,    NULL,   0 },
    { "UNK22",  W218X_MMREG_1D8_UNK22,  W218X_MMREG_1D8_UNK22_SHIFT,    NULL,   0 },
    { "SIZE",   W218X_MMREG_1D8_SIZE,   W218X_MMREG_1D8_SIZE_SHIFT,     NULL,   0 },
    { "UNK27",  W218X_MMREG_1D8_UNK27,  W218X_MMREG_1D8_UNK27_SHIFT,    NULL,   0 },
    { "EN",     W218X_MMREG_1D8_EN,     W218X_MMREG_1D8_EN_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_mmreg_1dc_fields[] = {
    { "FIRST",  W218X_MMREG_1DC_FIRST,  W218X_MMREG_1DC_FIRST_SHIFT,    NULL,   0 },
    { "UNK22",  W218X_MMREG_1DC_UNK22,  W218X_MMREG_1DC_UNK22_SHIFT,    NULL,   0 },
    { "SIZE",   W218X_MMREG_1DC_SIZE,   W218X_MMREG_1DC_SIZE_SHIFT,     NULL,   0 },
    { "UNK27",  W218X_MMREG_1DC_UNK27,  W218X_MMREG_1DC_UNK27_SHIFT,    NULL,   0 },
    { "EN",     W218X_MMREG_1DC_EN,     W218X_MMREG_1DC_EN_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_mmreg_1e0_fields[] = {
    { "FIRST",  W218X_MMREG_1E0_FIRST,  W218X_MMREG_1E0_FIRST_SHIFT,    NULL,   0 },
    { "UNK22",  W218X_MMREG_1E0_UNK22,  W218X_MMREG_1E0_UNK22_SHIFT,    NULL,   0 },
    { "SIZE",   W218X_MMREG_1E0_SIZE,   W218X_MMREG_1E0_SIZE_SHIFT,     NULL,   0 },
    { "UNK27",  W218X_MMREG_1E0_UNK27,  W218X_MMREG_1E0_UNK27_SHIFT,    NULL,   0 },
    { "EN",     W218X_MMREG_1E0_EN,     W218X_MMREG_1E0_EN_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_mmreg_1e4_fields[] = {
    { "COUNT_LO",   W218X_MMREG_1E4_COUNT_LO,   W218X_MMREG_1E4_COUNT_LO_SHIFT, NULL,   0 },
    { "COUNT_HI",   W218X_MMREG_1E4_COUNT_HI,   W218X_MMREG_1E4_COUNT_HI_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_mmreg_1e8_fields[] = {
    { "COUNT_LO",   W218X_MMREG_1E8_COUNT_LO,   W218X_MMREG_1E8_COUNT_LO_SHIFT, NULL,   0 },
    { "COUNT_HI",   W218X_MMREG_1E8_COUNT_HI,   W218X_MMREG_1E8_COUNT_HI_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_mmreg_1ec_fields[] = {
    { "FIRST",  W218X_MMREG_1EC_FIRST,  W218X_MMREG_1EC_FIRST_SHIFT,    NULL,   0 },
    { "UNK22",  W218X_MMREG_1EC_UNK22,  W218X_MMREG_1EC_UNK22_SHIFT,    NULL,   0 },
    { "SIZE",   W218X_MMREG_1EC_SIZE,   W218X_MMREG_1EC_SIZE_SHIFT,     NULL,   0 },
    { "UNK27",  W218X_MMREG_1EC_UNK27,  W218X_MMREG_1EC_UNK27_SHIFT,    NULL,   0 },
    { "EN",     W218X_MMREG_1EC_EN,     W218X_MMREG_1EC_EN_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_mmreg_1f4_fields[] = {
    { "UNK0",   W218X_MMREG_1F4_UNK0,   W218X_MMREG_1F4_UNK0_SHIFT,     NULL,   0 },
    { "UNK4",   W218X_MMREG_1F4_UNK4,   W218X_MMREG_1F4_UNK4_SHIFT,     NULL,   0 },
    { "UNK8",   W218X_MMREG_1F4_UNK8,   W218X_MMREG_1F4_UNK8_SHIFT,     NULL,   0 },
    { "UNK18",  W218X_MMREG_1F4_UNK18,  W218X_MMREG_1F4_UNK18_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_1f8_fields[] = {
    { "UNK0",   W218X_MMREG_1F8_UNK0,   W218X_MMREG_1F8_UNK0_SHIFT,     NULL,   0 },
    { "UNK18",  W218X_MMREG_1F8_UNK18,  W218X_MMREG_1F8_UNK18_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_gen_int_cntl_fields[] = {
    { "CRTC_VBLANK_INT_EN",     W218X_GEN_INT_CNTL_CRTC_VBLANK_INT_EN,      W218X_GEN_INT_CNTL_CRTC_VBLANK_INT_EN_SHIFT,    NULL,   0 },
    { "CRTC_VLINE_INT_EN",      W218X_GEN_INT_CNTL_CRTC_VLINE_INT_EN,       W218X_GEN_INT_CNTL_CRTC_VLINE_INT_EN_SHIFT,     NULL,   0 },
    { "CRTC_HWINT1_INT_EN",     W218X_GEN_INT_CNTL_CRTC_HWINT1_INT_EN,      W218X_GEN_INT_CNTL_CRTC_HWINT1_INT_EN_SHIFT,    NULL,   0 },
    { "CRTC_HWINT2_INT_EN",     W218X_GEN_INT_CNTL_CRTC_HWINT2_INT_EN,      W218X_GEN_INT_CNTL_CRTC_HWINT2_INT_EN_SHIFT,    NULL,   0 },
    { "USB_MAIN_INT_EN",        W218X_GEN_INT_CNTL_USB_MAIN_INT_EN,         W218X_GEN_INT_CNTL_USB_MAIN_INT_EN_SHIFT,       NULL,   0 },
    { "USB_TOP_INT_EN",         W218X_GEN_INT_CNTL_USB_TOP_INT_EN,          W218X_GEN_INT_CNTL_USB_TOP_INT_EN_SHIFT,        NULL,   0 },
    { "USB_FUNC_INT_EN",        W218X_GEN_INT_CNTL_USB_FUNC_INT_EN,         W218X_GEN_INT_CNTL_USB_FUNC_INT_EN_SHIFT,       NULL,   0 },
    { "USB_HOST_INT_EN",        W218X_GEN_INT_CNTL_USB_HOST_INT_EN,         W218X_GEN_INT_CNTL_USB_HOST_INT_EN_SHIFT,       NULL,   0 },
    { "TS_EVENT_INT_EN",        W218X_GEN_INT_CNTL_TS_EVENT_INT_EN,         W218X_GEN_INT_CNTL_TS_EVENT_INT_EN_SHIFT,       NULL,   0 },
    { "UNK9",                   W218X_GEN_INT_CNTL_UNK9,                    W218X_GEN_INT_CNTL_UNK9_SHIFT,                  NULL,   0 },
    { "I2C_DATA_INT_EN",        W218X_GEN_INT_CNTL_I2C_DATA_INT_EN,         W218X_GEN_INT_CNTL_I2C_DATA_INT_EN_SHIFT,       NULL,   0 },
    { "CLI_ACTIVE_INT_EN",      W218X_GEN_INT_CNTL_CLI_ACTIVE_INT_EN,       W218X_GEN_INT_CNTL_CLI_ACTIVE_INT_EN_SHIFT,     NULL,   0 },
    { "UNK12",                  W218X_GEN_INT_CNTL_UNK12,                   W218X_GEN_INT_CNTL_UNK12_SHIFT,                 NULL,   0 },
    { "UNK13",                  W218X_GEN_INT_CNTL_UNK13,                   W218X_GEN_INT_CNTL_UNK13_SHIFT,                 NULL,   0 },
    { "DSP0_INT_EN",            W218X_GEN_INT_CNTL_DSP0_INT_EN,             W218X_GEN_INT_CNTL_DSP0_INT_EN_SHIFT,           NULL,   0 },
    { "UNK15",                  W218X_GEN_INT_CNTL_UNK15,                   W218X_GEN_INT_CNTL_UNK15_SHIFT,                 NULL,   0 },
    { "VIP_INT_EN",             W218X_GEN_INT_CNTL_VIP_INT_EN,              W218X_GEN_INT_CNTL_VIP_INT_EN_SHIFT,            NULL,   0 },
    { "RTDMA_INT_EN",           W218X_GEN_INT_CNTL_RTDMA_INT_EN,            W218X_GEN_INT_CNTL_RTDMA_INT_EN_SHIFT,          NULL,   0 },
    { "GUI_IDLE_INT_EN",        W218X_GEN_INT_CNTL_GUI_IDLE_INT_EN,         W218X_GEN_INT_CNTL_GUI_IDLE_INT_EN_SHIFT,       NULL,   0 },
    { "RB_WATERMARK_INT_EN",    W218X_GEN_INT_CNTL_RB_WATERMARK_INT_EN,     W218X_GEN_INT_CNTL_RB_WATERMARK_INT_EN_SHIFT,   NULL,   0 },
    { "TFT_CLI_FRAME_INT_EN",   W218X_GEN_INT_CNTL_TFT_CLI_FRAME_INT_EN,    W218X_GEN_INT_CNTL_TFT_CLI_FRAME_INT_EN_SHIFT,  NULL,   0 },
    { "UNK22",                  W218X_GEN_INT_CNTL_UNK22,                   W218X_GEN_INT_CNTL_UNK22_SHIFT,                 NULL,   0 },
    { "UNK23",                  W218X_GEN_INT_CNTL_UNK23,                   W218X_GEN_INT_CNTL_UNK23_SHIFT,                 NULL,   0 },
    { "SD_INT_EN",              W218X_GEN_INT_CNTL_SD_INT_EN,               W218X_GEN_INT_CNTL_SD_INT_EN_SHIFT,             NULL,   0 },
    { "DSP1_INT_EN",            W218X_GEN_INT_CNTL_DSP1_INT_EN,             W218X_GEN_INT_CNTL_DSP1_INT_EN_SHIFT,           NULL,   0 },
    { "UNK27",                  W218X_GEN_INT_CNTL_UNK27,                   W218X_GEN_INT_CNTL_UNK27_SHIFT,                 NULL,   0 },
    { "PM4_IDLE_INT_EN",        W218X_GEN_INT_CNTL_PM4_IDLE_INT_EN,         W218X_GEN_INT_CNTL_PM4_IDLE_INT_EN_SHIFT,       NULL,   0 },
    { "QSPI_INT_EN",            W218X_GEN_INT_CNTL_QSPI_INT_EN,             W218X_GEN_INT_CNTL_QSPI_INT_EN_SHIFT,           NULL,   0 },
    { "DMA_INT_EN",             W218X_GEN_INT_CNTL_DMA_INT_EN,              W218X_GEN_INT_CNTL_DMA_INT_EN_SHIFT,            NULL,   0 },
    { "UNK31",                  W218X_GEN_INT_CNTL_UNK31,                   W218X_GEN_INT_CNTL_UNK31_SHIFT,                 NULL,   0 },
};

static const DebugRegField w218x_gen_int_status_fields[] = {
    { "CRTC_VBLANK_STAT",   W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT,      W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT_SHIFT,    NULL,   0 },
    { "CRTC_VLINE_STAT",    W218X_GEN_INT_STATUS_CRTC_VLINE_STAT,       W218X_GEN_INT_STATUS_CRTC_VLINE_STAT_SHIFT,     NULL,   0 },
    { "CRTC_HWINT1_STAT",   W218X_GEN_INT_STATUS_CRTC_HWINT1_STAT,      W218X_GEN_INT_STATUS_CRTC_HWINT1_STAT_SHIFT,    NULL,   0 },
    { "CRTC_HWINT2_STAT",   W218X_GEN_INT_STATUS_CRTC_HWINT2_STAT,      W218X_GEN_INT_STATUS_CRTC_HWINT2_STAT_SHIFT,    NULL,   0 },
    { "USB_MAIN_STAT",      W218X_GEN_INT_STATUS_USB_MAIN_STAT,         W218X_GEN_INT_STATUS_USB_MAIN_STAT_SHIFT,       NULL,   0 },
    { "USB_TOP_STAT",       W218X_GEN_INT_STATUS_USB_TOP_STAT,          W218X_GEN_INT_STATUS_USB_TOP_STAT_SHIFT,        NULL,   0 },
    { "USB_FUNC_STAT",      W218X_GEN_INT_STATUS_USB_FUNC_STAT,         W218X_GEN_INT_STATUS_USB_FUNC_STAT_SHIFT,       NULL,   0 },
    { "USB_HOST_STAT",      W218X_GEN_INT_STATUS_USB_HOST_STAT,         W218X_GEN_INT_STATUS_USB_HOST_STAT_SHIFT,       NULL,   0 },
    { "TS_EVENT_STAT",      W218X_GEN_INT_STATUS_TS_EVENT_STAT,         W218X_GEN_INT_STATUS_TS_EVENT_STAT_SHIFT,       NULL,   0 },
    { "UNK9",               W218X_GEN_INT_STATUS_UNK9,                  W218X_GEN_INT_STATUS_UNK9_SHIFT,                NULL,   0 },
    { "I2C_DATA_STAT",      W218X_GEN_INT_STATUS_I2C_DATA_STAT,         W218X_GEN_INT_STATUS_I2C_DATA_STAT_SHIFT,       NULL,   0 },
    { "CLI_ACTIVE_STAT",    W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT,       W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT_SHIFT,     NULL,   0 },
    { "I2C_BUSY",           W218X_GEN_INT_STATUS_I2C_BUSY,              W218X_GEN_INT_STATUS_I2C_BUSY_SHIFT,            NULL,   0 },
    { "UNK13",              W218X_GEN_INT_STATUS_UNK13,                 W218X_GEN_INT_STATUS_UNK13_SHIFT,               NULL,   0 },
    { "DSP0_INT_STAT",      W218X_GEN_INT_STATUS_DSP0_INT_STAT,         W218X_GEN_INT_STATUS_DSP0_INT_STAT_SHIFT,       NULL,   0 },
    { "UNK15",              W218X_GEN_INT_STATUS_UNK15,                 W218X_GEN_INT_STATUS_UNK15_SHIFT,               NULL,   0 },
    { "VIP_STAT",           W218X_GEN_INT_STATUS_VIP_STAT,              W218X_GEN_INT_STATUS_VIP_STAT_SHIFT,            NULL,   0 },
    { "JPEG_STAT",          W218X_GEN_INT_STATUS_JPEG_STAT,             W218X_GEN_INT_STATUS_JPEG_STAT_SHIFT,           NULL,   0 },
    { "GUI_IDLE_STAT",      W218X_GEN_INT_STATUS_GUI_IDLE_STAT,         W218X_GEN_INT_STATUS_GUI_IDLE_STAT_SHIFT,       NULL,   0 },
    { "RB_WATERMARK_STAT",  W218X_GEN_INT_STATUS_RB_WATERMARK_STAT,     W218X_GEN_INT_STATUS_RB_WATERMARK_STAT_SHIFT,   NULL,   0 },
    { "TFT_CLI_FRAME_STAT", W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT,    W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT_SHIFT,  NULL,   0 },
    { "UNK22",              W218X_GEN_INT_STATUS_UNK22,                 W218X_GEN_INT_STATUS_UNK22_SHIFT,               NULL,   0 },
    { "SD_INT",             W218X_GEN_INT_STATUS_SD_INT,                W218X_GEN_INT_STATUS_SD_INT_SHIFT,              NULL,   0 },
    { "DSP1_INT_STAT",      W218X_GEN_INT_STATUS_DSP1_INT_STAT,         W218X_GEN_INT_STATUS_DSP1_INT_STAT_SHIFT,       NULL,   0 },
    { "UNK27",              W218X_GEN_INT_STATUS_UNK27,                 W218X_GEN_INT_STATUS_UNK27_SHIFT,               NULL,   0 },
    { "PM4_IDLE_INT_STAT",  W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT,     W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT_SHIFT,   NULL,   0 },
    { "QSPI_INT_STAT",      W218X_GEN_INT_STATUS_QSPI_INT_STAT,         W218X_GEN_INT_STATUS_QSPI_INT_STAT_SHIFT,       NULL,   0 },
    { "DMA_STAT",           W218X_GEN_INT_STATUS_DMA_STAT,              W218X_GEN_INT_STATUS_DMA_STAT_SHIFT,            NULL,   0 },
    { "UNK31",              W218X_GEN_INT_STATUS_UNK31,                 W218X_GEN_INT_STATUS_UNK31_SHIFT,               NULL,   0 },
};

static const DebugRegField w218x_cp_rb_cntl_fields[] = {
    { "RB_BUFSZ",       W218X_CP_RB_CNTL_RB_BUFSZ,          W218X_CP_RB_CNTL_RB_BUFSZ_SHIFT,        NULL,   0 },
    { "RB_WATERMARK",   W218X_CP_RB_CNTL_RB_WATERMARK,      W218X_CP_RB_CNTL_RB_WATERMARK_SHIFT,    NULL,   0 },
    { "RB_BLKSZ",       W218X_CP_RB_CNTL_RB_BLKSZ,          W218X_CP_RB_CNTL_RB_BLKSZ_SHIFT,        NULL,   0 },
    { "UNK14",          W218X_CP_RB_CNTL_UNK14,             W218X_CP_RB_CNTL_UNK14_SHIFT,           NULL,   0 },
    { "BUF_SWAP",       W218X_CP_RB_CNTL_BUF_SWAP,          W218X_CP_RB_CNTL_BUF_SWAP_SHIFT,        NULL,   0 },
    { "MAX_FETCH",      W218X_CP_RB_CNTL_MAX_FETCH,         W218X_CP_RB_CNTL_MAX_FETCH_SHIFT,       NULL,   0 },
    { "UNK20",          W218X_CP_RB_CNTL_UNK20,             W218X_CP_RB_CNTL_UNK20_SHIFT,           NULL,   0 },
    { "RB_NO_UPDATE",   W218X_CP_RB_CNTL_RB_NO_UPDATE,      W218X_CP_RB_CNTL_RB_NO_UPDATE_SHIFT,    NULL,   0 },
    { "UNK28",          W218X_CP_RB_CNTL_UNK28,             W218X_CP_RB_CNTL_UNK28_SHIFT,           NULL,   0 },
    { "RB_RPTR_WR_ENA", W218X_CP_RB_CNTL_RB_RPTR_WR_ENA,    W218X_CP_RB_CNTL_RB_RPTR_WR_ENA_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cp_rb_base_fields[] = {
    { "UNK0",       W218X_CP_RB_BASE_UNK0,      W218X_CP_RB_BASE_UNK0_SHIFT,    NULL,   0 },
    { "RB_BASE",    W218X_CP_RB_BASE_RB_BASE,   W218X_CP_RB_BASE_RB_BASE_SHIFT, NULL,   0 },
    { "UNK24",      W218X_CP_RB_BASE_UNK24,     W218X_CP_RB_BASE_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_cp_rb_rptr_addr_fields[] = {
    { "RB_RPTR_SWAP",   W218X_CP_RB_RPTR_ADDR_RB_RPTR_SWAP, W218X_CP_RB_RPTR_ADDR_RB_RPTR_SWAP_SHIFT,   NULL,   0 },
    { "RB_RPTR_ADDR",   W218X_CP_RB_RPTR_ADDR_RB_RPTR_ADDR, W218X_CP_RB_RPTR_ADDR_RB_RPTR_ADDR_SHIFT,   NULL,   0 },
    { "UNK24",          W218X_CP_RB_RPTR_ADDR_UNK24,        W218X_CP_RB_RPTR_ADDR_UNK24_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_cp_rb_rptr_fields[] = {
    { "RB_RPTR",    W218X_CP_RB_RPTR_RB_RPTR,   W218X_CP_RB_RPTR_RB_RPTR_SHIFT, NULL,   0 },
    { "UNK23",      W218X_CP_RB_RPTR_UNK23,     W218X_CP_RB_RPTR_UNK23_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_cp_rb_wptr_fields[] = {
    { "RB_WPTR",    W218X_CP_RB_WPTR_RB_WPTR,   W218X_CP_RB_WPTR_RB_WPTR_SHIFT, NULL,   0 },
    { "UNK23",      W218X_CP_RB_WPTR_UNK23,     W218X_CP_RB_WPTR_UNK23_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_cp_ib_base_fields[] = {
    { "UNK0",       W218X_CP_IB_BASE_UNK0,      W218X_CP_IB_BASE_UNK0_SHIFT,    NULL,   0 },
    { "IB_BASE",    W218X_CP_IB_BASE_IB_BASE,   W218X_CP_IB_BASE_IB_BASE_SHIFT, NULL,   0 },
    { "UNK24",      W218X_CP_IB_BASE_UNK24,     W218X_CP_IB_BASE_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_cp_ib_bufsz_fields[] = {
    { "IB_BUFSZ",   W218X_CP_IB_BUFSZ_IB_BUFSZ, W218X_CP_IB_BUFSZ_IB_BUFSZ_SHIFT,   NULL,   0 },
    { "UNK23",      W218X_CP_IB_BUFSZ_UNK23,    W218X_CP_IB_BUFSZ_UNK23_SHIFT,      NULL,   0 },
};

static const DebugRegValue w218x_cp_csq_cntl_fields_csq_mode_values[] = {
    { "OFF",            W218X_CP_CSQ_CNTL_CSQ_MODE_OFF },
    { "RING_INDIRECT",  W218X_CP_CSQ_CNTL_CSQ_MODE_RING_INDIRECT },
};

static const DebugRegField w218x_cp_csq_cntl_fields[] = {
    { "CSQ_CNT_PRIMARY",    W218X_CP_CSQ_CNTL_CSQ_CNT_PRIMARY,  W218X_CP_CSQ_CNTL_CSQ_CNT_PRIMARY_SHIFT,    NULL,                                       0 },
    { "CSQ_CNT_INDIRECT",   W218X_CP_CSQ_CNTL_CSQ_CNT_INDIRECT, W218X_CP_CSQ_CNTL_CSQ_CNT_INDIRECT_SHIFT,   NULL,                                       0 },
    { "UNK16",              W218X_CP_CSQ_CNTL_UNK16,            W218X_CP_CSQ_CNTL_UNK16_SHIFT,              NULL,                                       0 },
    { "CSQ_MODE",           W218X_CP_CSQ_CNTL_CSQ_MODE,         W218X_CP_CSQ_CNTL_CSQ_MODE_SHIFT,           w218x_cp_csq_cntl_fields_csq_mode_values,   ARRAY_SIZE(w218x_cp_csq_cntl_fields_csq_mode_values) },
};

static const DebugRegValue w218x_cp_me_cntl_fields_me_statmux_values[] = {
    { "BASE",       W218X_CP_ME_CNTL_ME_STATMUX_BASE },
    { "INDEX",      W218X_CP_ME_CNTL_ME_STATMUX_INDEX },
    { "INPUT_LO",   W218X_CP_ME_CNTL_ME_STATMUX_INPUT_LO },
    { "INPUT_HI",   W218X_CP_ME_CNTL_ME_STATMUX_INPUT_HI },
    { "ACC_LO",     W218X_CP_ME_CNTL_ME_STATMUX_ACC_LO },
    { "ACC_HI",     W218X_CP_ME_CNTL_ME_STATMUX_ACC_HI },
    { "SCR",        W218X_CP_ME_CNTL_ME_STATMUX_SCR },
    { "PC",         W218X_CP_ME_CNTL_ME_STATMUX_PC },
};

static const DebugRegField w218x_cp_me_cntl_fields[] = {
    { "ME_STAT",    W218X_CP_ME_CNTL_ME_STAT,       W218X_CP_ME_CNTL_ME_STAT_SHIFT,     NULL,                                       0 },
    { "ME_STATMUX", W218X_CP_ME_CNTL_ME_STATMUX,    W218X_CP_ME_CNTL_ME_STATMUX_SHIFT,  w218x_cp_me_cntl_fields_me_statmux_values,  ARRAY_SIZE(w218x_cp_me_cntl_fields_me_statmux_values) },
    { "UNK21",      W218X_CP_ME_CNTL_UNK21,         W218X_CP_ME_CNTL_UNK21_SHIFT,       NULL,                                       0 },
    { "ME_BUSY",    W218X_CP_ME_CNTL_ME_BUSY,       W218X_CP_ME_CNTL_ME_BUSY_SHIFT,     NULL,                                       0 },
    { "ME_MODE",    W218X_CP_ME_CNTL_ME_MODE,       W218X_CP_ME_CNTL_ME_MODE_SHIFT,     NULL,                                       0 },
    { "ME_STEP",    W218X_CP_ME_CNTL_ME_STEP,       W218X_CP_ME_CNTL_ME_STEP_SHIFT,     NULL,                                       0 },
};

static const DebugRegField w218x_cp_me_ram_addr_fields[] = {
    { "ME_RAM_ADDR",    W218X_CP_ME_RAM_ADDR_ME_RAM_ADDR,   W218X_CP_ME_RAM_ADDR_ME_RAM_ADDR_SHIFT, NULL,   0 },
    { "UNK8",           W218X_CP_ME_RAM_ADDR_UNK8,          W218X_CP_ME_RAM_ADDR_UNK8_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_cp_me_ram_raddr_fields[] = {
    { "ME_RAM_RADDR",   W218X_CP_ME_RAM_RADDR_ME_RAM_RADDR, W218X_CP_ME_RAM_RADDR_ME_RAM_RADDR_SHIFT,   NULL,   0 },
    { "UNK8",           W218X_CP_ME_RAM_RADDR_UNK8,         W218X_CP_ME_RAM_RADDR_UNK8_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_cp_me_ram_datah_fields[] = {
    { "ME_RAM_DATAH",   W218X_CP_ME_RAM_DATAH_ME_RAM_DATAH, W218X_CP_ME_RAM_DATAH_ME_RAM_DATAH_SHIFT,   NULL,   0 },
    { "UNK6",           W218X_CP_ME_RAM_DATAH_UNK6,         W218X_CP_ME_RAM_DATAH_UNK6_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_cp_me_ram_datal_fields[] = {
    { "ME_RAM_DATAL",   W218X_CP_ME_RAM_DATAL_ME_RAM_DATAL, W218X_CP_ME_RAM_DATAL_ME_RAM_DATAL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_scratch_reg0_fields[] = {
    { "SCRATCH_REG0",   W218X_SCRATCH_REG0_SCRATCH_REG0,    W218X_SCRATCH_REG0_SCRATCH_REG0_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_scratch_reg1_fields[] = {
    { "SCRATCH_REG1",   W218X_SCRATCH_REG1_SCRATCH_REG1,    W218X_SCRATCH_REG1_SCRATCH_REG1_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_scratch_reg2_fields[] = {
    { "SCRATCH_REG2",   W218X_SCRATCH_REG2_SCRATCH_REG2,    W218X_SCRATCH_REG2_SCRATCH_REG2_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_scratch_reg3_fields[] = {
    { "SCRATCH_REG3",   W218X_SCRATCH_REG3_SCRATCH_REG3,    W218X_SCRATCH_REG3_SCRATCH_REG3_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_scratch_reg4_fields[] = {
    { "SCRATCH_REG4",   W218X_SCRATCH_REG4_SCRATCH_REG4,    W218X_SCRATCH_REG4_SCRATCH_REG4_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_scratch_reg5_fields[] = {
    { "SCRATCH_REG5",   W218X_SCRATCH_REG5_SCRATCH_REG5,    W218X_SCRATCH_REG5_SCRATCH_REG5_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_scratch_umsk_fields[] = {
    { "SCRATCH_UMSK",   W218X_SCRATCH_UMSK_SCRATCH_UMSK,    W218X_SCRATCH_UMSK_SCRATCH_UMSK_SHIFT,  NULL,   0 },
    { "UNK6",           W218X_SCRATCH_UMSK_UNK6,            W218X_SCRATCH_UMSK_UNK6_SHIFT,          NULL,   0 },
    { "SCRATCH_SWAP",   W218X_SCRATCH_UMSK_SCRATCH_SWAP,    W218X_SCRATCH_UMSK_SCRATCH_SWAP_SHIFT,  NULL,   0 },
    { "UNK18",          W218X_SCRATCH_UMSK_UNK18,           W218X_SCRATCH_UMSK_UNK18_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_scratch_addr_fields[] = {
    { "UNK0",           W218X_SCRATCH_ADDR_UNK0,            W218X_SCRATCH_ADDR_UNK0_SHIFT,          NULL,   0 },
    { "SCRATCH_ADDR",   W218X_SCRATCH_ADDR_SCRATCH_ADDR,    W218X_SCRATCH_ADDR_SCRATCH_ADDR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dma_table_addr_fields[] = {
    { "CP_SYNC",    W218X_DMA_TABLE_ADDR_CP_SYNC,       W218X_DMA_TABLE_ADDR_CP_SYNC_SHIFT,     NULL,   0 },
    { "UNK1",       W218X_DMA_TABLE_ADDR_UNK1,          W218X_DMA_TABLE_ADDR_UNK1_SHIFT,        NULL,   0 },
    { "TABLE_ADDR", W218X_DMA_TABLE_ADDR_TABLE_ADDR,    W218X_DMA_TABLE_ADDR_TABLE_ADDR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dma_src_addr_fields[] = {
    { "SRC_ADDR",   W218X_DMA_SRC_ADDR_SRC_ADDR,    W218X_DMA_SRC_ADDR_SRC_ADDR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dma_dst_addr_fields[] = {
    { "DST_ADDR",   W218X_DMA_DST_ADDR_DST_ADDR,    W218X_DMA_DST_ADDR_DST_ADDR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dma_command_fields[] = {
    { "BYTE_COUNT", W218X_DMA_COMMAND_BYTE_COUNT,   W218X_DMA_COMMAND_BYTE_COUNT_SHIFT, NULL,   0 },
    { "UNK21",      W218X_DMA_COMMAND_UNK21,        W218X_DMA_COMMAND_UNK21_SHIFT,      NULL,   0 },
    { "SRC_SWAP",   W218X_DMA_COMMAND_SRC_SWAP,     W218X_DMA_COMMAND_SRC_SWAP_SHIFT,   NULL,   0 },
    { "DST_SWAP",   W218X_DMA_COMMAND_DST_SWAP,     W218X_DMA_COMMAND_DST_SWAP_SHIFT,   NULL,   0 },
    { "SAS",        W218X_DMA_COMMAND_SAS,          W218X_DMA_COMMAND_SAS_SHIFT,        NULL,   0 },
    { "DAS",        W218X_DMA_COMMAND_DAS,          W218X_DMA_COMMAND_DAS_SHIFT,        NULL,   0 },
    { "SAIC",       W218X_DMA_COMMAND_SAIC,         W218X_DMA_COMMAND_SAIC_SHIFT,       NULL,   0 },
    { "DAIC",       W218X_DMA_COMMAND_DAIC,         W218X_DMA_COMMAND_DAIC_SHIFT,       NULL,   0 },
    { "INTDIS",     W218X_DMA_COMMAND_INTDIS,       W218X_DMA_COMMAND_INTDIS_SHIFT,     NULL,   0 },
    { "EOL",        W218X_DMA_COMMAND_EOL,          W218X_DMA_COMMAND_EOL_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_dma_status_fields[] = {
    { "DTAQ_AVAIL",         W218X_DMA_STATUS_DTAQ_AVAIL,        W218X_DMA_STATUS_DTAQ_AVAIL_SHIFT,          NULL,   0 },
    { "UNK5",               W218X_DMA_STATUS_UNK5,              W218X_DMA_STATUS_UNK5_SHIFT,                NULL,   0 },
    { "LAST_TABLE_NUM",     W218X_DMA_STATUS_LAST_TABLE_NUM,    W218X_DMA_STATUS_LAST_TABLE_NUM_SHIFT,      NULL,   0 },
    { "CURRENT_TABLE_NUM",  W218X_DMA_STATUS_CURRENT_TABLE_NUM, W218X_DMA_STATUS_CURRENT_TABLE_NUM_SHIFT,   NULL,   0 },
    { "UNK16",              W218X_DMA_STATUS_UNK16,             W218X_DMA_STATUS_UNK16_SHIFT,               NULL,   0 },
    { "ABORT_EN",           W218X_DMA_STATUS_ABORT_EN,          W218X_DMA_STATUS_ABORT_EN_SHIFT,            NULL,   0 },
    { "ACTIVE",             W218X_DMA_STATUS_ACTIVE,            W218X_DMA_STATUS_ACTIVE_SHIFT,              NULL,   0 },
    { "SWAP",               W218X_DMA_STATUS_SWAP,              W218X_DMA_STATUS_SWAP_SHIFT,                NULL,   0 },
    { "UNK24",              W218X_DMA_STATUS_UNK24,             W218X_DMA_STATUS_UNK24_SHIFT,               NULL,   0 },
};

static const DebugRegField w218x_dma_act_dscrptr_fields[] = {
    { "UNK0",       W218X_DMA_ACT_DSCRPTR_UNK0,         W218X_DMA_ACT_DSCRPTR_UNK0_SHIFT,       NULL,   0 },
    { "TABLE_ADDR", W218X_DMA_ACT_DSCRPTR_TABLE_ADDR,   W218X_DMA_ACT_DSCRPTR_TABLE_ADDR_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dma_stall_cntl_fields[] = {
    { "DMA_STALL_MASK",     W218X_DMA_STALL_CNTL_DMA_STALL_MASK,    W218X_DMA_STALL_CNTL_DMA_STALL_MASK_SHIFT,      NULL,   0 },
    { "UNK8",               W218X_DMA_STALL_CNTL_UNK8,              W218X_DMA_STALL_CNTL_UNK8_SHIFT,                NULL,   0 },
    { "DMA_STALL_SOURCE",   W218X_DMA_STALL_CNTL_DMA_STALL_SOURCE,  W218X_DMA_STALL_CNTL_DMA_STALL_SOURCE_SHIFT,    NULL,   0 },
    { "DMA_STALL_ENABLE",   W218X_DMA_STALL_CNTL_DMA_STALL_ENABLE,  W218X_DMA_STALL_CNTL_DMA_STALL_ENABLE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cp_csq_stat_fields[] = {
    { "CSQ_RPTR_PRIMARY",   W218X_CP_CSQ_STAT_CSQ_RPTR_PRIMARY,     W218X_CP_CSQ_STAT_CSQ_RPTR_PRIMARY_SHIFT,   NULL,   0 },
    { "CSQ_WPTR_PRIMARY",   W218X_CP_CSQ_STAT_CSQ_WPTR_PRIMARY,     W218X_CP_CSQ_STAT_CSQ_WPTR_PRIMARY_SHIFT,   NULL,   0 },
    { "CSQ_RPTR_INDIRECT",  W218X_CP_CSQ_STAT_CSQ_RPTR_INDIRECT,    W218X_CP_CSQ_STAT_CSQ_RPTR_INDIRECT_SHIFT,  NULL,   0 },
    { "CSQ_WPTR_INDIRECT",  W218X_CP_CSQ_STAT_CSQ_WPTR_INDIRECT,    W218X_CP_CSQ_STAT_CSQ_WPTR_INDIRECT_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cp_stat_fields[] = {
    { "MRU_BUSY",           W218X_CP_STAT_MRU_BUSY,             W218X_CP_STAT_MRU_BUSY_SHIFT,           NULL,   0 },
    { "MWU_BUSY",           W218X_CP_STAT_MWU_BUSY,             W218X_CP_STAT_MWU_BUSY_SHIFT,           NULL,   0 },
    { "RSIU_BUSY",          W218X_CP_STAT_RSIU_BUSY,            W218X_CP_STAT_RSIU_BUSY_SHIFT,          NULL,   0 },
    { "RCIU_BUSY",          W218X_CP_STAT_RCIU_BUSY,            W218X_CP_STAT_RCIU_BUSY_SHIFT,          NULL,   0 },
    { "UNK4",               W218X_CP_STAT_UNK4,                 W218X_CP_STAT_UNK4_SHIFT,               NULL,   0 },
    { "CSF_PRIMARY_BUSY",   W218X_CP_STAT_CSF_PRIMARY_BUSY,     W218X_CP_STAT_CSF_PRIMARY_BUSY_SHIFT,   NULL,   0 },
    { "CSF_INDIRECT_BUSY",  W218X_CP_STAT_CSF_INDIRECT_BUSY,    W218X_CP_STAT_CSF_INDIRECT_BUSY_SHIFT,  NULL,   0 },
    { "CSQ_PRIMARY_BUSY",   W218X_CP_STAT_CSQ_PRIMARY_BUSY,     W218X_CP_STAT_CSQ_PRIMARY_BUSY_SHIFT,   NULL,   0 },
    { "CSQ_INDIRECT_BUSY",  W218X_CP_STAT_CSQ_INDIRECT_BUSY,    W218X_CP_STAT_CSQ_INDIRECT_BUSY_SHIFT,  NULL,   0 },
    { "CSI_BUSY",           W218X_CP_STAT_CSI_BUSY,             W218X_CP_STAT_CSI_BUSY_SHIFT,           NULL,   0 },
    { "UNK14",              W218X_CP_STAT_UNK14,                W218X_CP_STAT_UNK14_SHIFT,              NULL,   0 },
    { "GUIDMA_BUSY",        W218X_CP_STAT_GUIDMA_BUSY,          W218X_CP_STAT_GUIDMA_BUSY_SHIFT,        NULL,   0 },
    { "VIDDMA_BUSY",        W218X_CP_STAT_VIDDMA_BUSY,          W218X_CP_STAT_VIDDMA_BUSY_SHIFT,        NULL,   0 },
    { "CMDSTRM_BUSY",       W218X_CP_STAT_CMDSTRM_BUSY,         W218X_CP_STAT_CMDSTRM_BUSY_SHIFT,       NULL,   0 },
    { "CP_BUSY",            W218X_CP_STAT_CP_BUSY,              W218X_CP_STAT_CP_BUSY_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_cp_rb_rptr_wr_fields[] = {
    { "RB_RPTR_WR", W218X_CP_RB_RPTR_WR_RB_RPTR_WR, W218X_CP_RB_RPTR_WR_RB_RPTR_WR_SHIFT,   NULL,   0 },
    { "UNK23",      W218X_CP_RB_RPTR_WR_UNK23,      W218X_CP_RB_RPTR_WR_UNK23_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_lcd_format_fields[] = {
    { "LCD_TYPE",       W218X_LCD_FORMAT_LCD_TYPE,      W218X_LCD_FORMAT_LCD_TYPE_SHIFT,        NULL,   0 },
    { "COLOR_TO_MONO",  W218X_LCD_FORMAT_COLOR_TO_MONO, W218X_LCD_FORMAT_COLOR_TO_MONO_SHIFT,   NULL,   0 },
    { "DATA_INV",       W218X_LCD_FORMAT_DATA_INV,      W218X_LCD_FORMAT_DATA_INV_SHIFT,        NULL,   0 },
    { "STN_FM",         W218X_LCD_FORMAT_STN_FM,        W218X_LCD_FORMAT_STN_FM_SHIFT,          NULL,   0 },
    { "TFT_FM",         W218X_LCD_FORMAT_TFT_FM,        W218X_LCD_FORMAT_TFT_FM_SHIFT,          NULL,   0 },
    { "SCAN_LR_EN",     W218X_LCD_FORMAT_SCAN_LR_EN,    W218X_LCD_FORMAT_SCAN_LR_EN_SHIFT,      NULL,   0 },
    { "SCAN_UD_EN",     W218X_LCD_FORMAT_SCAN_UD_EN,    W218X_LCD_FORMAT_SCAN_UD_EN_SHIFT,      NULL,   0 },
    { "POL_INV",        W218X_LCD_FORMAT_POL_INV,       W218X_LCD_FORMAT_POL_INV_SHIFT,         NULL,   0 },
    { "RST_FM",         W218X_LCD_FORMAT_RST_FM,        W218X_LCD_FORMAT_RST_FM_SHIFT,          NULL,   0 },
    { "YUV_TO_RGB",     W218X_LCD_FORMAT_YUV_TO_RGB,    W218X_LCD_FORMAT_YUV_TO_RGB_SHIFT,      NULL,   0 },
    { "HR_TFT",         W218X_LCD_FORMAT_HR_TFT,        W218X_LCD_FORMAT_HR_TFT_SHIFT,          NULL,   0 },
    { "ULC_PANEL",      W218X_LCD_FORMAT_ULC_PANEL,     W218X_LCD_FORMAT_ULC_PANEL_SHIFT,       NULL,   0 },
    { "UNK17",          W218X_LCD_FORMAT_UNK17,         W218X_LCD_FORMAT_UNK17_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_lcd_background_color_fields[] = {
    { "LCD_BG_RED",     W218X_LCD_BACKGROUND_COLOR_LCD_BG_RED,      W218X_LCD_BACKGROUND_COLOR_LCD_BG_RED_SHIFT,    NULL,   0 },
    { "LCD_BG_GREEN",   W218X_LCD_BACKGROUND_COLOR_LCD_BG_GREEN,    W218X_LCD_BACKGROUND_COLOR_LCD_BG_GREEN_SHIFT,  NULL,   0 },
    { "LCD_BG_BLUE",    W218X_LCD_BACKGROUND_COLOR_LCD_BG_BLUE,     W218X_LCD_BACKGROUND_COLOR_LCD_BG_BLUE_SHIFT,   NULL,   0 },
    { "UNK24",          W218X_LCD_BACKGROUND_COLOR_UNK24,           W218X_LCD_BACKGROUND_COLOR_UNK24_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_lcdd_cntl1_fields[] = {
    { "LCDD_PD",    W218X_LCDD_CNTL1_LCDD_PD,       W218X_LCDD_CNTL1_LCDD_PD_SHIFT,     NULL,   0 },
    { "LCDD_SRP",   W218X_LCDD_CNTL1_LCDD_SRP,      W218X_LCDD_CNTL1_LCDD_SRP_SHIFT,    NULL,   0 },
    { "LCDD_SRN",   W218X_LCDD_CNTL1_LCDD_SRN,      W218X_LCDD_CNTL1_LCDD_SRN_SHIFT,    NULL,   0 },
    { "LCDD_SP",    W218X_LCDD_CNTL1_LCDD_SP,       W218X_LCDD_CNTL1_LCDD_SP_SHIFT,     NULL,   0 },
    { "LCDD_SN",    W218X_LCDD_CNTL1_LCDD_SN,       W218X_LCDD_CNTL1_LCDD_SN_SHIFT,     NULL,   0 },
    { "LCDD_ALIGN", W218X_LCDD_CNTL1_LCDD_ALIGN,    W218X_LCDD_CNTL1_LCDD_ALIGN_SHIFT,  NULL,   0 },
    { "UNK29",      W218X_LCDD_CNTL1_UNK29,         W218X_LCDD_CNTL1_UNK29_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_lcdd_cntl2_fields[] = {
    { "LCDD_OE",    W218X_LCDD_CNTL2_LCDD_OE,   W218X_LCDD_CNTL2_LCDD_OE_SHIFT, NULL,   0 },
    { "UNK18",      W218X_LCDD_CNTL2_UNK18,     W218X_LCDD_CNTL2_UNK18_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_genlcd_cntl1_fields[] = {
    { "DCLK_OE",    W218X_GENLCD_CNTL1_DCLK_OE,     W218X_GENLCD_CNTL1_DCLK_OE_SHIFT,   NULL,   0 },
    { "DCLK_PD",    W218X_GENLCD_CNTL1_DCLK_PD,     W218X_GENLCD_CNTL1_DCLK_PD_SHIFT,   NULL,   0 },
    { "DCLK_SRP",   W218X_GENLCD_CNTL1_DCLK_SRP,    W218X_GENLCD_CNTL1_DCLK_SRP_SHIFT,  NULL,   0 },
    { "DCLK_SRN",   W218X_GENLCD_CNTL1_DCLK_SRN,    W218X_GENLCD_CNTL1_DCLK_SRN_SHIFT,  NULL,   0 },
    { "DCLK_SP",    W218X_GENLCD_CNTL1_DCLK_SP,     W218X_GENLCD_CNTL1_DCLK_SP_SHIFT,   NULL,   0 },
    { "DCLK_SN",    W218X_GENLCD_CNTL1_DCLK_SN,     W218X_GENLCD_CNTL1_DCLK_SN_SHIFT,   NULL,   0 },
    { "SS_OE",      W218X_GENLCD_CNTL1_SS_OE,       W218X_GENLCD_CNTL1_SS_OE_SHIFT,     NULL,   0 },
    { "SS_PD",      W218X_GENLCD_CNTL1_SS_PD,       W218X_GENLCD_CNTL1_SS_PD_SHIFT,     NULL,   0 },
    { "LS_OE",      W218X_GENLCD_CNTL1_LS_OE,       W218X_GENLCD_CNTL1_LS_OE_SHIFT,     NULL,   0 },
    { "LS_PD",      W218X_GENLCD_CNTL1_LS_PD,       W218X_GENLCD_CNTL1_LS_PD_SHIFT,     NULL,   0 },
    { "GS_OE",      W218X_GENLCD_CNTL1_GS_OE,       W218X_GENLCD_CNTL1_GS_OE_SHIFT,     NULL,   0 },
    { "GS_PD",      W218X_GENLCD_CNTL1_GS_PD,       W218X_GENLCD_CNTL1_GS_PD_SHIFT,     NULL,   0 },
    { "GOE_OE",     W218X_GENLCD_CNTL1_GOE_OE,      W218X_GENLCD_CNTL1_GOE_OE_SHIFT,    NULL,   0 },
    { "GOE_PD",     W218X_GENLCD_CNTL1_GOE_PD,      W218X_GENLCD_CNTL1_GOE_PD_SHIFT,    NULL,   0 },
    { "REV_OE",     W218X_GENLCD_CNTL1_REV_OE,      W218X_GENLCD_CNTL1_REV_OE_SHIFT,    NULL,   0 },
    { "REV_PD",     W218X_GENLCD_CNTL1_REV_PD,      W218X_GENLCD_CNTL1_REV_PD_SHIFT,    NULL,   0 },
    { "FRAME_OE",   W218X_GENLCD_CNTL1_FRAME_OE,    W218X_GENLCD_CNTL1_FRAME_OE_SHIFT,  NULL,   0 },
    { "FRAME_PD",   W218X_GENLCD_CNTL1_FRAME_PD,    W218X_GENLCD_CNTL1_FRAME_PD_SHIFT,  NULL,   0 },
    { "UNK24",      W218X_GENLCD_CNTL1_UNK24,       W218X_GENLCD_CNTL1_UNK24_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_genlcd_cntl2_fields[] = {
    { "GCLK_OE",    W218X_GENLCD_CNTL2_GCLK_OE,     W218X_GENLCD_CNTL2_GCLK_OE_SHIFT,       NULL,   0 },
    { "GCLK_PD",    W218X_GENLCD_CNTL2_GCLK_PD,     W218X_GENLCD_CNTL2_GCLK_PD_SHIFT,       NULL,   0 },
    { "GCLK_SRP",   W218X_GENLCD_CNTL2_GCLK_SRP,    W218X_GENLCD_CNTL2_GCLK_SRP_SHIFT,      NULL,   0 },
    { "GCLK_SRN",   W218X_GENLCD_CNTL2_GCLK_SRN,    W218X_GENLCD_CNTL2_GCLK_SRN_SHIFT,      NULL,   0 },
    { "GCLK_SP",    W218X_GENLCD_CNTL2_GCLK_SP,     W218X_GENLCD_CNTL2_GCLK_SP_SHIFT,       NULL,   0 },
    { "GCLK_SN",    W218X_GENLCD_CNTL2_GCLK_SN,     W218X_GENLCD_CNTL2_GCLK_SN_SHIFT,       NULL,   0 },
    { "GENLCD_SRP", W218X_GENLCD_CNTL2_GENLCD_SRP,  W218X_GENLCD_CNTL2_GENLCD_SRP_SHIFT,    NULL,   0 },
    { "GENLCD_SRN", W218X_GENLCD_CNTL2_GENLCD_SRN,  W218X_GENLCD_CNTL2_GENLCD_SRN_SHIFT,    NULL,   0 },
    { "GENLCD_SP",  W218X_GENLCD_CNTL2_GENLCD_SP,   W218X_GENLCD_CNTL2_GENLCD_SP_SHIFT,     NULL,   0 },
    { "GENLCD_SN",  W218X_GENLCD_CNTL2_GENLCD_SN,   W218X_GENLCD_CNTL2_GENLCD_SN_SHIFT,     NULL,   0 },
    { "UNK22",      W218X_GENLCD_CNTL2_UNK22,       W218X_GENLCD_CNTL2_UNK22_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_genlcd_cntl3_fields[] = {
    { "PS1_OE",     W218X_GENLCD_CNTL3_PS1_OE,      W218X_GENLCD_CNTL3_PS1_OE_SHIFT,    NULL,   0 },
    { "PS1_PD",     W218X_GENLCD_CNTL3_PS1_PD,      W218X_GENLCD_CNTL3_PS1_PD_SHIFT,    NULL,   0 },
    { "PS2_OE",     W218X_GENLCD_CNTL3_PS2_OE,      W218X_GENLCD_CNTL3_PS2_OE_SHIFT,    NULL,   0 },
    { "PS2_PD",     W218X_GENLCD_CNTL3_PS2_PD,      W218X_GENLCD_CNTL3_PS2_PD_SHIFT,    NULL,   0 },
    { "REV2_OE",    W218X_GENLCD_CNTL3_REV2_OE,     W218X_GENLCD_CNTL3_REV2_OE_SHIFT,   NULL,   0 },
    { "REV2_PD",    W218X_GENLCD_CNTL3_REV2_PD,     W218X_GENLCD_CNTL3_REV2_PD_SHIFT,   NULL,   0 },
    { "AWL_OE",     W218X_GENLCD_CNTL3_AWL_OE,      W218X_GENLCD_CNTL3_AWL_OE_SHIFT,    NULL,   0 },
    { "AWL_PD",     W218X_GENLCD_CNTL3_AWL_PD,      W218X_GENLCD_CNTL3_AWL_PD_SHIFT,    NULL,   0 },
    { "DINV_OE",    W218X_GENLCD_CNTL3_DINV_OE,     W218X_GENLCD_CNTL3_DINV_OE_SHIFT,   NULL,   0 },
    { "DINV_PD",    W218X_GENLCD_CNTL3_DINV_PD,     W218X_GENLCD_CNTL3_DINV_PD_SHIFT,   NULL,   0 },
    { "PSK_OUT",    W218X_GENLCD_CNTL3_PSK_OUT,     W218X_GENLCD_CNTL3_PSK_OUT_SHIFT,   NULL,   0 },
    { "PSD_OUT",    W218X_GENLCD_CNTL3_PSD_OUT,     W218X_GENLCD_CNTL3_PSD_OUT_SHIFT,   NULL,   0 },
    { "ECK_OUT",    W218X_GENLCD_CNTL3_ECK_OUT,     W218X_GENLCD_CNTL3_ECK_OUT_SHIFT,   NULL,   0 },
    { "CV4_OUT",    W218X_GENLCD_CNTL3_CV4_OUT,     W218X_GENLCD_CNTL3_CV4_OUT_SHIFT,   NULL,   0 },
    { "PS1_OUT",    W218X_GENLCD_CNTL3_PS1_OUT,     W218X_GENLCD_CNTL3_PS1_OUT_SHIFT,   NULL,   0 },
    { "PS2_OUT",    W218X_GENLCD_CNTL3_PS2_OUT,     W218X_GENLCD_CNTL3_PS2_OUT_SHIFT,   NULL,   0 },
    { "REV_OUT",    W218X_GENLCD_CNTL3_REV_OUT,     W218X_GENLCD_CNTL3_REV_OUT_SHIFT,   NULL,   0 },
    { "REV2_OUT",   W218X_GENLCD_CNTL3_REV2_OUT,    W218X_GENLCD_CNTL3_REV2_OUT_SHIFT,  NULL,   0 },
    { "UNK18",      W218X_GENLCD_CNTL3_UNK18,       W218X_GENLCD_CNTL3_UNK18_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_gpio_data_fields[] = {
    { "GIO_OUT",    W218X_GPIO_DATA_GIO_OUT,    W218X_GPIO_DATA_GIO_OUT_SHIFT,  NULL,   0 },
    { "GIO_OE",     W218X_GPIO_DATA_GIO_OE,     W218X_GPIO_DATA_GIO_OE_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_gpio_data2_fields[] = {
    { "GIO2_OUT",   W218X_GPIO_DATA2_GIO2_OUT,  W218X_GPIO_DATA2_GIO2_OUT_SHIFT,    NULL,   0 },
    { "GIO2_OE",    W218X_GPIO_DATA2_GIO2_OE,   W218X_GPIO_DATA2_GIO2_OE_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl1_fields[] = {
    { "GIO_PD",     W218X_GPIO_CNTL1_GIO_PD,        W218X_GPIO_CNTL1_GIO_PD_SHIFT,      NULL,   0 },
    { "GIO_SCHMEN", W218X_GPIO_CNTL1_GIO_SCHMEN,    W218X_GPIO_CNTL1_GIO_SCHMEN_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl2_fields[] = {
    { "GIO_IN",     W218X_GPIO_CNTL2_GIO_IN,    W218X_GPIO_CNTL2_GIO_IN_SHIFT,  NULL,   0 },
    { "GIO_SRP",    W218X_GPIO_CNTL2_GIO_SRP,   W218X_GPIO_CNTL2_GIO_SRP_SHIFT, NULL,   0 },
    { "GIO_SRN",    W218X_GPIO_CNTL2_GIO_SRN,   W218X_GPIO_CNTL2_GIO_SRN_SHIFT, NULL,   0 },
    { "GIO_SP",     W218X_GPIO_CNTL2_GIO_SP,    W218X_GPIO_CNTL2_GIO_SP_SHIFT,  NULL,   0 },
    { "GIO_SN",     W218X_GPIO_CNTL2_GIO_SN,    W218X_GPIO_CNTL2_GIO_SN_SHIFT,  NULL,   0 },
    { "UNK26",      W218X_GPIO_CNTL2_UNK26,     W218X_GPIO_CNTL2_UNK26_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl3_fields[] = {
    { "GIO2_PD",        W218X_GPIO_CNTL3_GIO2_PD,       W218X_GPIO_CNTL3_GIO2_PD_SHIFT,     NULL,   0 },
    { "GIO2_SCHMEN",    W218X_GPIO_CNTL3_GIO2_SCHMEN,   W218X_GPIO_CNTL3_GIO2_SCHMEN_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl4_fields[] = {
    { "GIO2_IN",    W218X_GPIO_CNTL4_GIO2_IN,   W218X_GPIO_CNTL4_GIO2_IN_SHIFT,     NULL,   0 },
    { "GIO2_SRP",   W218X_GPIO_CNTL4_GIO2_SRP,  W218X_GPIO_CNTL4_GIO2_SRP_SHIFT,    NULL,   0 },
    { "GIO2_SRN",   W218X_GPIO_CNTL4_GIO2_SRN,  W218X_GPIO_CNTL4_GIO2_SRN_SHIFT,    NULL,   0 },
    { "GIO2_SP",    W218X_GPIO_CNTL4_GIO2_SP,   W218X_GPIO_CNTL4_GIO2_SP_SHIFT,     NULL,   0 },
    { "GIO2_SN",    W218X_GPIO_CNTL4_GIO2_SN,   W218X_GPIO_CNTL4_GIO2_SN_SHIFT,     NULL,   0 },
    { "UNK26",      W218X_GPIO_CNTL4_UNK26,     W218X_GPIO_CNTL4_UNK26_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_gpio_data3_fields[] = {
    { "GIO3_OUT",   W218X_GPIO_DATA3_GIO3_OUT,  W218X_GPIO_DATA3_GIO3_OUT_SHIFT,    NULL,   0 },
    { "GIO3_OE",    W218X_GPIO_DATA3_GIO3_OE,   W218X_GPIO_DATA3_GIO3_OE_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_gpio_data4_fields[] = {
    { "GIO4_OUT",   W218X_GPIO_DATA4_GIO4_OUT,  W218X_GPIO_DATA4_GIO4_OUT_SHIFT,    NULL,   0 },
    { "GIO4_OE",    W218X_GPIO_DATA4_GIO4_OE,   W218X_GPIO_DATA4_GIO4_OE_SHIFT,     NULL,   0 },
    { "UNK4",       W218X_GPIO_DATA4_UNK4,      W218X_GPIO_DATA4_UNK4_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl5_fields[] = {
    { "GIO3_PD",        W218X_GPIO_CNTL5_GIO3_PD,       W218X_GPIO_CNTL5_GIO3_PD_SHIFT,     NULL,   0 },
    { "GIO3_SCHMEN",    W218X_GPIO_CNTL5_GIO3_SCHMEN,   W218X_GPIO_CNTL5_GIO3_SCHMEN_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl6_fields[] = {
    { "GIO4_PD",        W218X_GPIO_CNTL6_GIO4_PD,       W218X_GPIO_CNTL6_GIO4_PD_SHIFT,     NULL,   0 },
    { "GIO4_SCHMEN",    W218X_GPIO_CNTL6_GIO4_SCHMEN,   W218X_GPIO_CNTL6_GIO4_SCHMEN_SHIFT, NULL,   0 },
    { "UNK4",           W218X_GPIO_CNTL6_UNK4,          W218X_GPIO_CNTL6_UNK4_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl7_fields[] = {
    { "GIO3_IN",    W218X_GPIO_CNTL7_GIO3_IN,   W218X_GPIO_CNTL7_GIO3_IN_SHIFT,     NULL,   0 },
    { "GIO3_SRP",   W218X_GPIO_CNTL7_GIO3_SRP,  W218X_GPIO_CNTL7_GIO3_SRP_SHIFT,    NULL,   0 },
    { "GIO3_SRN",   W218X_GPIO_CNTL7_GIO3_SRN,  W218X_GPIO_CNTL7_GIO3_SRN_SHIFT,    NULL,   0 },
    { "GIO3_SP",    W218X_GPIO_CNTL7_GIO3_SP,   W218X_GPIO_CNTL7_GIO3_SP_SHIFT,     NULL,   0 },
    { "GIO3_SN",    W218X_GPIO_CNTL7_GIO3_SN,   W218X_GPIO_CNTL7_GIO3_SN_SHIFT,     NULL,   0 },
    { "UNK26",      W218X_GPIO_CNTL7_UNK26,     W218X_GPIO_CNTL7_UNK26_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_gpio_cntl8_fields[] = {
    { "GIO4_IN",    W218X_GPIO_CNTL8_GIO4_IN,   W218X_GPIO_CNTL8_GIO4_IN_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_gpio_func1_fields[] = {
    { "GPIO0_FUNC",     W218X_GPIO_FUNC1_GPIO0_FUNC,    W218X_GPIO_FUNC1_GPIO0_FUNC_SHIFT,  NULL,   0 },
    { "GPIO1_FUNC",     W218X_GPIO_FUNC1_GPIO1_FUNC,    W218X_GPIO_FUNC1_GPIO1_FUNC_SHIFT,  NULL,   0 },
    { "GPIO2_FUNC",     W218X_GPIO_FUNC1_GPIO2_FUNC,    W218X_GPIO_FUNC1_GPIO2_FUNC_SHIFT,  NULL,   0 },
    { "GPIO3_FUNC",     W218X_GPIO_FUNC1_GPIO3_FUNC,    W218X_GPIO_FUNC1_GPIO3_FUNC_SHIFT,  NULL,   0 },
    { "GPIO4_FUNC",     W218X_GPIO_FUNC1_GPIO4_FUNC,    W218X_GPIO_FUNC1_GPIO4_FUNC_SHIFT,  NULL,   0 },
    { "GPIO5_FUNC",     W218X_GPIO_FUNC1_GPIO5_FUNC,    W218X_GPIO_FUNC1_GPIO5_FUNC_SHIFT,  NULL,   0 },
    { "GPIO6_FUNC",     W218X_GPIO_FUNC1_GPIO6_FUNC,    W218X_GPIO_FUNC1_GPIO6_FUNC_SHIFT,  NULL,   0 },
    { "GPIO7_FUNC",     W218X_GPIO_FUNC1_GPIO7_FUNC,    W218X_GPIO_FUNC1_GPIO7_FUNC_SHIFT,  NULL,   0 },
    { "GPIO8_FUNC",     W218X_GPIO_FUNC1_GPIO8_FUNC,    W218X_GPIO_FUNC1_GPIO8_FUNC_SHIFT,  NULL,   0 },
    { "GPIO9_FUNC",     W218X_GPIO_FUNC1_GPIO9_FUNC,    W218X_GPIO_FUNC1_GPIO9_FUNC_SHIFT,  NULL,   0 },
    { "GPIO10_FUNC",    W218X_GPIO_FUNC1_GPIO10_FUNC,   W218X_GPIO_FUNC1_GPIO10_FUNC_SHIFT, NULL,   0 },
    { "GPIO11_FUNC",    W218X_GPIO_FUNC1_GPIO11_FUNC,   W218X_GPIO_FUNC1_GPIO11_FUNC_SHIFT, NULL,   0 },
    { "GPIO12_FUNC",    W218X_GPIO_FUNC1_GPIO12_FUNC,   W218X_GPIO_FUNC1_GPIO12_FUNC_SHIFT, NULL,   0 },
    { "GPIO13_FUNC",    W218X_GPIO_FUNC1_GPIO13_FUNC,   W218X_GPIO_FUNC1_GPIO13_FUNC_SHIFT, NULL,   0 },
    { "GPIO14_FUNC",    W218X_GPIO_FUNC1_GPIO14_FUNC,   W218X_GPIO_FUNC1_GPIO14_FUNC_SHIFT, NULL,   0 },
    { "GPIO15_FUNC",    W218X_GPIO_FUNC1_GPIO15_FUNC,   W218X_GPIO_FUNC1_GPIO15_FUNC_SHIFT, NULL,   0 },
};

static const DebugRegValue w218x_gpio_func2_fields_gpio16_func_values[] = {
    { "PWM",    W218X_GPIO_FUNC2_GPIO16_FUNC_PWM },
};

static const DebugRegValue w218x_gpio_func2_fields_gpio17_func_values[] = {
    { "PWM",    W218X_GPIO_FUNC2_GPIO17_FUNC_PWM },
};

static const DebugRegValue w218x_gpio_func2_fields_gpio18_func_values[] = {
    { "PWM",    W218X_GPIO_FUNC2_GPIO18_FUNC_PWM },
};

static const DebugRegValue w218x_gpio_func2_fields_gpio19_func_values[] = {
    { "PWM",    W218X_GPIO_FUNC2_GPIO19_FUNC_PWM },
};

static const DebugRegField w218x_gpio_func2_fields[] = {
    { "UNK0",           W218X_GPIO_FUNC2_UNK0,          W218X_GPIO_FUNC2_UNK0_SHIFT,        NULL,                                       0 },
    { "GPIO16_FUNC",    W218X_GPIO_FUNC2_GPIO16_FUNC,   W218X_GPIO_FUNC2_GPIO16_FUNC_SHIFT, w218x_gpio_func2_fields_gpio16_func_values, ARRAY_SIZE(w218x_gpio_func2_fields_gpio16_func_values) },
    { "GPIO20_FUNC",    W218X_GPIO_FUNC2_GPIO20_FUNC,   W218X_GPIO_FUNC2_GPIO20_FUNC_SHIFT, NULL,                                       0 },
    { "GPIO17_FUNC",    W218X_GPIO_FUNC2_GPIO17_FUNC,   W218X_GPIO_FUNC2_GPIO17_FUNC_SHIFT, w218x_gpio_func2_fields_gpio17_func_values, ARRAY_SIZE(w218x_gpio_func2_fields_gpio17_func_values) },
    { "GPIO18_FUNC",    W218X_GPIO_FUNC2_GPIO18_FUNC,   W218X_GPIO_FUNC2_GPIO18_FUNC_SHIFT, w218x_gpio_func2_fields_gpio18_func_values, ARRAY_SIZE(w218x_gpio_func2_fields_gpio18_func_values) },
    { "GPIO19_FUNC",    W218X_GPIO_FUNC2_GPIO19_FUNC,   W218X_GPIO_FUNC2_GPIO19_FUNC_SHIFT, w218x_gpio_func2_fields_gpio19_func_values, ARRAY_SIZE(w218x_gpio_func2_fields_gpio19_func_values) },
    { "UNK24",          W218X_GPIO_FUNC2_UNK24,         W218X_GPIO_FUNC2_UNK24_SHIFT,       NULL,                                       0 },
};

static const DebugRegField w218x_mmreg_454_fields[] = {
    { "RED_REVERSE",    W218X_MMREG_454_RED_REVERSE,    W218X_MMREG_454_RED_REVERSE_SHIFT,      NULL,   0 },
    { "GREEN_REVERSE",  W218X_MMREG_454_GREEN_REVERSE,  W218X_MMREG_454_GREEN_REVERSE_SHIFT,    NULL,   0 },
    { "BLUE_REVERSE",   W218X_MMREG_454_BLUE_REVERSE,   W218X_MMREG_454_BLUE_REVERSE_SHIFT,     NULL,   0 },
    { "SWAP_RED_BLUE",  W218X_MMREG_454_SWAP_RED_BLUE,  W218X_MMREG_454_SWAP_RED_BLUE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_straps_fields[] = {
    { "UNK0",       W218X_STRAPS_UNK0,      W218X_STRAPS_UNK0_SHIFT,        NULL,   0 },
    { "XCLK_SRC",   W218X_STRAPS_XCLK_SRC,  W218X_STRAPS_XCLK_SRC_SHIFT,    NULL,   0 },
    { "UNK23",      W218X_STRAPS_UNK23,     W218X_STRAPS_UNK23_SHIFT,       NULL,   0 },
    { "UNK24",      W218X_STRAPS_UNK24,     W218X_STRAPS_UNK24_SHIFT,       NULL,   0 },
    { "UNK28",      W218X_STRAPS_UNK28,     W218X_STRAPS_UNK28_SHIFT,       NULL,   0 },
    { "UNK29",      W218X_STRAPS_UNK29,     W218X_STRAPS_UNK29_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_mmreg_468_fields[] = {
    { "UNK0",       W218X_MMREG_468_UNK0,       W218X_MMREG_468_UNK0_SHIFT,         NULL,   0 },
    { "DATA1",      W218X_MMREG_468_DATA1,      W218X_MMREG_468_DATA1_SHIFT,        NULL,   0 },
    { "DATA2",      W218X_MMREG_468_DATA2,      W218X_MMREG_468_DATA2_SHIFT,        NULL,   0 },
    { "OUTPUT_EN",  W218X_MMREG_468_OUTPUT_EN,  W218X_MMREG_468_OUTPUT_EN_SHIFT,    NULL,   0 },
    { "START",      W218X_MMREG_468_START,      W218X_MMREG_468_START_SHIFT,        NULL,   0 },
    { "UNK23",      W218X_MMREG_468_UNK23,      W218X_MMREG_468_UNK23_SHIFT,        NULL,   0 },
};

static const DebugRegValue w218x_rgb6_cntl_fields_rgb6_io_select_values[] = {
    { "LCDD_5_0",   W218X_RGB6_CNTL_RGB6_IO_SELECT_LCDD_5_0 },
    { "LCDD_11_6",  W218X_RGB6_CNTL_RGB6_IO_SELECT_LCDD_11_6 },
    { "LCDD_17_12", W218X_RGB6_CNTL_RGB6_IO_SELECT_LCDD_17_12 },
};

static const DebugRegField w218x_rgb6_cntl_fields[] = {
    { "RGB6_EN",        W218X_RGB6_CNTL_RGB6_EN,        W218X_RGB6_CNTL_RGB6_EN_SHIFT,          NULL,                                           0 },
    { "RGB6_IO_SELECT", W218X_RGB6_CNTL_RGB6_IO_SELECT, W218X_RGB6_CNTL_RGB6_IO_SELECT_SHIFT,   w218x_rgb6_cntl_fields_rgb6_io_select_values,   ARRAY_SIZE(w218x_rgb6_cntl_fields_rgb6_io_select_values) },
};

static const DebugRegField w218x_lcd_pad_ie_fields[] = {
    { "PADS",   W218X_LCD_PAD_IE_PADS,  W218X_LCD_PAD_IE_PADS_SHIFT,    NULL,   0 },
    { "UNK26",  W218X_LCD_PAD_IE_UNK26, W218X_LCD_PAD_IE_UNK26_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mmreg_474_fields[] = {
    { "PADS",   W218X_MMREG_474_PADS,   W218X_MMREG_474_PADS_SHIFT,     NULL,   0 },
    { "UNK26",  W218X_MMREG_474_UNK26,  W218X_MMREG_474_UNK26_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_478_fields[] = {
    { "PULL_UP_OFF",    W218X_MMREG_478_PULL_UP_OFF,    W218X_MMREG_478_PULL_UP_OFF_SHIFT,  NULL,   0 },
    { "UNK26",          W218X_MMREG_478_UNK26,          W218X_MMREG_478_UNK26_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_mmreg_47c_fields[] = {
    { "INPUT_EN",   W218X_MMREG_47C_INPUT_EN,   W218X_MMREG_47C_INPUT_EN_SHIFT, NULL,   0 },
    { "UNK20",      W218X_MMREG_47C_UNK20,      W218X_MMREG_47C_UNK20_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_480_fields[] = {
    { "PULL_UP_OFF",    W218X_MMREG_480_PULL_UP_OFF,    W218X_MMREG_480_PULL_UP_OFF_SHIFT,  NULL,   0 },
    { "UNK20",          W218X_MMREG_480_UNK20,          W218X_MMREG_480_UNK20_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_mmreg_484_fields[] = {
    { "INPUT_EN",   W218X_MMREG_484_INPUT_EN,   W218X_MMREG_484_INPUT_EN_SHIFT, NULL,   0 },
    { "UNK18",      W218X_MMREG_484_UNK18,      W218X_MMREG_484_UNK18_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_488_fields[] = {
    { "PULL_UP_OFF",    W218X_MMREG_488_PULL_UP_OFF,    W218X_MMREG_488_PULL_UP_OFF_SHIFT,  NULL,   0 },
    { "UNK18",          W218X_MMREG_488_UNK18,          W218X_MMREG_488_UNK18_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_lcd_pad_out_fields[] = {
    { "PADS",       W218X_LCD_PAD_OUT_PADS,     W218X_LCD_PAD_OUT_PADS_SHIFT,       NULL,   0 },
    { "UNK26",      W218X_LCD_PAD_OUT_UNK26,    W218X_LCD_PAD_OUT_UNK26_SHIFT,      NULL,   0 },
    { "GPIO_ALL",   W218X_LCD_PAD_OUT_GPIO_ALL, W218X_LCD_PAD_OUT_GPIO_ALL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_lcd_pad_in_fields[] = {
    { "PADS",   W218X_LCD_PAD_IN_PADS,  W218X_LCD_PAD_IN_PADS_SHIFT,    NULL,   0 },
    { "UNK26",  W218X_LCD_PAD_IN_UNK26, W218X_LCD_PAD_IN_UNK26_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_lcd_pad_gpio_fields[] = {
    { "PADS",   W218X_LCD_PAD_GPIO_PADS,    W218X_LCD_PAD_GPIO_PADS_SHIFT,  NULL,   0 },
    { "UNK26",  W218X_LCD_PAD_GPIO_UNK26,   W218X_LCD_PAD_GPIO_UNK26_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_mmreg_4a4_fields[] = {
    { "GPIO6_OVERRIDE", W218X_MMREG_4A4_GPIO6_OVERRIDE, W218X_MMREG_4A4_GPIO6_OVERRIDE_SHIFT,   NULL,   0 },
    { "GPIO6_LEVEL",    W218X_MMREG_4A4_GPIO6_LEVEL,    W218X_MMREG_4A4_GPIO6_LEVEL_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_gen_status_fields[] = {
    { "LINE",               W218X_GEN_STATUS_LINE,              W218X_GEN_STATUS_LINE_SHIFT,                NULL,   0 },
    { "ACTIVE_V",           W218X_GEN_STATUS_ACTIVE_V,          W218X_GEN_STATUS_ACTIVE_V_SHIFT,            NULL,   0 },
    { "LAST_ACTIVE_LINE",   W218X_GEN_STATUS_LAST_ACTIVE_LINE,  W218X_GEN_STATUS_LAST_ACTIVE_LINE_SHIFT,    NULL,   0 },
    { "GS",                 W218X_GEN_STATUS_GS,                W218X_GEN_STATUS_GS_SHIFT,                  NULL,   0 },
    { "VBLANK",             W218X_GEN_STATUS_VBLANK,            W218X_GEN_STATUS_VBLANK_SHIFT,              NULL,   0 },
    { "ACTIVE_H",           W218X_GEN_STATUS_ACTIVE_H,          W218X_GEN_STATUS_ACTIVE_H_SHIFT,            NULL,   0 },
    { "FRAME",              W218X_GEN_STATUS_FRAME,             W218X_GEN_STATUS_FRAME_SHIFT,               NULL,   0 },
    { "CLI_CLK_SEL",        W218X_GEN_STATUS_CLI_CLK_SEL,       W218X_GEN_STATUS_CLI_CLK_SEL_SHIFT,         NULL,   0 },
    { "UNK17",              W218X_GEN_STATUS_UNK17,             W218X_GEN_STATUS_UNK17_SHIFT,               NULL,   0 },
};

static const DebugRegValue w218x_graphic_cntl_fields_format_values[] = {
    { "4BPP",       W218X_GRAPHIC_CNTL_FORMAT_4BPP },
    { "8BPP",       W218X_GRAPHIC_CNTL_FORMAT_8BPP },
    { "RGB332",     W218X_GRAPHIC_CNTL_FORMAT_RGB332 },
    { "ARGB4444",   W218X_GRAPHIC_CNTL_FORMAT_ARGB4444 },
    { "ARGB1555",   W218X_GRAPHIC_CNTL_FORMAT_ARGB1555 },
    { "RGB565",     W218X_GRAPHIC_CNTL_FORMAT_RGB565 },
};

static const DebugRegField w218x_graphic_cntl_fields[] = {
    { "EN_CRTC",        W218X_GRAPHIC_CNTL_EN_CRTC,         W218X_GRAPHIC_CNTL_EN_CRTC_SHIFT,       NULL,                                       0 },
    { "UNK1",           W218X_GRAPHIC_CNTL_UNK1,            W218X_GRAPHIC_CNTL_UNK1_SHIFT,          NULL,                                       0 },
    { "EN_GRAPHIC",     W218X_GRAPHIC_CNTL_EN_GRAPHIC,      W218X_GRAPHIC_CNTL_EN_GRAPHIC_SHIFT,    NULL,                                       0 },
    { "UNK3",           W218X_GRAPHIC_CNTL_UNK3,            W218X_GRAPHIC_CNTL_UNK3_SHIFT,          NULL,                                       0 },
    { "FORMAT",         W218X_GRAPHIC_CNTL_FORMAT,          W218X_GRAPHIC_CNTL_FORMAT_SHIFT,        w218x_graphic_cntl_fields_format_values,    ARRAY_SIZE(w218x_graphic_cntl_fields_format_values) },
    { "UNK10",          W218X_GRAPHIC_CNTL_UNK10,           W218X_GRAPHIC_CNTL_UNK10_SHIFT,         NULL,                                       0 },
    { "LINE_WORDS",     W218X_GRAPHIC_CNTL_LINE_WORDS,      W218X_GRAPHIC_CNTL_LINE_WORDS_SHIFT,    NULL,                                       0 },
    { "UNK22",          W218X_GRAPHIC_CNTL_UNK22,           W218X_GRAPHIC_CNTL_UNK22_SHIFT,         NULL,                                       0 },
    { "UNK24",          W218X_GRAPHIC_CNTL_UNK24,           W218X_GRAPHIC_CNTL_UNK24_SHIFT,         NULL,                                       0 },
    { "UNK26",          W218X_GRAPHIC_CNTL_UNK26,           W218X_GRAPHIC_CNTL_UNK26_SHIFT,         NULL,                                       0 },
    { "SWAP_RED_BLUE",  W218X_GRAPHIC_CNTL_SWAP_RED_BLUE,   W218X_GRAPHIC_CNTL_SWAP_RED_BLUE_SHIFT, NULL,                                       0 },
    { "SWAP_BYTES",     W218X_GRAPHIC_CNTL_SWAP_BYTES,      W218X_GRAPHIC_CNTL_SWAP_BYTES_SHIFT,    NULL,                                       0 },
};

static const DebugRegField w218x_graphic_rotate_fields[] = {
    { "ROTATE",         W218X_GRAPHIC_ROTATE_ROTATE,        W218X_GRAPHIC_ROTATE_ROTATE_SHIFT,      NULL,   0 },
    { "MIRROR_HORZ",    W218X_GRAPHIC_ROTATE_MIRROR_HORZ,   W218X_GRAPHIC_ROTATE_MIRROR_HORZ_SHIFT, NULL,   0 },
    { "MIRROR_VERT",    W218X_GRAPHIC_ROTATE_MIRROR_VERT,   W218X_GRAPHIC_ROTATE_MIRROR_VERT_SHIFT, NULL,   0 },
    { "UNK4",           W218X_GRAPHIC_ROTATE_UNK4,          W218X_GRAPHIC_ROTATE_UNK4_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_graphic_offset_fields[] = {
    { "GRAPHIC_OFFSET", W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET,    W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET_SHIFT,  NULL,   0 },
    { "UNK24",          W218X_GRAPHIC_OFFSET_UNK24,             W218X_GRAPHIC_OFFSET_UNK24_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_graphic_buf_select_fields[] = {
    { "BUF",    W218X_GRAPHIC_BUF_SELECT_BUF,   W218X_GRAPHIC_BUF_SELECT_BUF_SHIFT, NULL,   0 },
};

static const DebugRegValue w218x_graphic_db_buf_cntl_fields_db_buf_cntl_values[] = {
    { "CNTL",       W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_CNTL },
    { "ROTATE",     W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_ROTATE },
    { "OFFSET",     W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_OFFSET },
    { "PITCH",      W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_PITCH },
    { "WINDOW",     W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_WINDOW },
    { "CURSOR1",    W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_CURSOR1 },
    { "CURSOR2",    W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_CURSOR2 },
    { "UPDATE",     W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_UPDATE },
};

static const DebugRegField w218x_graphic_db_buf_cntl_fields[] = {
    { "EN_DB_BUF",          W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF,            W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF_SHIFT,          NULL,                                                   0 },
    { "UPDATE_DB_BUF_DONE", W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE,   W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE_SHIFT, NULL,                                                   0 },
    { "UNK2",               W218X_GRAPHIC_DB_BUF_CNTL_UNK2,                 W218X_GRAPHIC_DB_BUF_CNTL_UNK2_SHIFT,               NULL,                                                   0 },
    { "DB_BUF_CNTL",        W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL,          W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_SHIFT,        w218x_graphic_db_buf_cntl_fields_db_buf_cntl_values,    ARRAY_SIZE(w218x_graphic_db_buf_cntl_fields_db_buf_cntl_values) },
    { "UNK12",              W218X_GRAPHIC_DB_BUF_CNTL_UNK12,                W218X_GRAPHIC_DB_BUF_CNTL_UNK12_SHIFT,              NULL,                                                   0 },
};

static const DebugRegField w218x_graphic_pitch_fields[] = {
    { "GRAPHIC_PITCH",  W218X_GRAPHIC_PITCH_GRAPHIC_PITCH,  W218X_GRAPHIC_PITCH_GRAPHIC_PITCH_SHIFT,    NULL,   0 },
    { "UNK12",          W218X_GRAPHIC_PITCH_UNK12,          W218X_GRAPHIC_PITCH_UNK12_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_graphic_h_disp_fields[] = {
    { "GRAPHIC_H_START",    W218X_GRAPHIC_H_DISP_GRAPHIC_H_START,   W218X_GRAPHIC_H_DISP_GRAPHIC_H_START_SHIFT, NULL,   0 },
    { "UNK11",              W218X_GRAPHIC_H_DISP_UNK11,             W218X_GRAPHIC_H_DISP_UNK11_SHIFT,           NULL,   0 },
    { "GRAPHIC_H_END",      W218X_GRAPHIC_H_DISP_GRAPHIC_H_END,     W218X_GRAPHIC_H_DISP_GRAPHIC_H_END_SHIFT,   NULL,   0 },
    { "UNK27",              W218X_GRAPHIC_H_DISP_UNK27,             W218X_GRAPHIC_H_DISP_UNK27_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_graphic_v_disp_fields[] = {
    { "GRAPHIC_V_START",    W218X_GRAPHIC_V_DISP_GRAPHIC_V_START,   W218X_GRAPHIC_V_DISP_GRAPHIC_V_START_SHIFT, NULL,   0 },
    { "UNK10",              W218X_GRAPHIC_V_DISP_UNK10,             W218X_GRAPHIC_V_DISP_UNK10_SHIFT,           NULL,   0 },
    { "GRAPHIC_V_END",      W218X_GRAPHIC_V_DISP_GRAPHIC_V_END,     W218X_GRAPHIC_V_DISP_GRAPHIC_V_END_SHIFT,   NULL,   0 },
    { "UNK26",              W218X_GRAPHIC_V_DISP_UNK26,             W218X_GRAPHIC_V_DISP_UNK26_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_active_h_disp_fields[] = {
    { "ACTIVE_H_START", W218X_ACTIVE_H_DISP_ACTIVE_H_START, W218X_ACTIVE_H_DISP_ACTIVE_H_START_SHIFT,   NULL,   0 },
    { "UNK11",          W218X_ACTIVE_H_DISP_UNK11,          W218X_ACTIVE_H_DISP_UNK11_SHIFT,            NULL,   0 },
    { "ACTIVE_H_END",   W218X_ACTIVE_H_DISP_ACTIVE_H_END,   W218X_ACTIVE_H_DISP_ACTIVE_H_END_SHIFT,     NULL,   0 },
    { "UNK27",          W218X_ACTIVE_H_DISP_UNK27,          W218X_ACTIVE_H_DISP_UNK27_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_active_v_disp_fields[] = {
    { "ACTIVE_V_START", W218X_ACTIVE_V_DISP_ACTIVE_V_START, W218X_ACTIVE_V_DISP_ACTIVE_V_START_SHIFT,   NULL,   0 },
    { "UNK10",          W218X_ACTIVE_V_DISP_UNK10,          W218X_ACTIVE_V_DISP_UNK10_SHIFT,            NULL,   0 },
    { "ACTIVE_V_END",   W218X_ACTIVE_V_DISP_ACTIVE_V_END,   W218X_ACTIVE_V_DISP_ACTIVE_V_END_SHIFT,     NULL,   0 },
    { "UNK26",          W218X_ACTIVE_V_DISP_UNK26,          W218X_ACTIVE_V_DISP_UNK26_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_disp_int_cntl_fields[] = {
    { "VLINE_INT_POS",  W218X_DISP_INT_CNTL_VLINE_INT_POS,  W218X_DISP_INT_CNTL_VLINE_INT_POS_SHIFT,    NULL,   0 },
    { "UNK10",          W218X_DISP_INT_CNTL_UNK10,          W218X_DISP_INT_CNTL_UNK10_SHIFT,            NULL,   0 },
    { "HPOS_INT_POS",   W218X_DISP_INT_CNTL_HPOS_INT_POS,   W218X_DISP_INT_CNTL_HPOS_INT_POS_SHIFT,     NULL,   0 },
    { "UNK26",          W218X_DISP_INT_CNTL_UNK26,          W218X_DISP_INT_CNTL_UNK26_SHIFT,            NULL,   0 },
    { "UNK28",          W218X_DISP_INT_CNTL_UNK28,          W218X_DISP_INT_CNTL_UNK28_SHIFT,            NULL,   0 },
    { "VBLANK_INT_POL", W218X_DISP_INT_CNTL_VBLANK_INT_POL, W218X_DISP_INT_CNTL_VBLANK_INT_POL_SHIFT,   NULL,   0 },
    { "FRAME_INT_POL",  W218X_DISP_INT_CNTL_FRAME_INT_POL,  W218X_DISP_INT_CNTL_FRAME_INT_POL_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_hw_int_fields[] = {
    { "HWINT1_POS",     W218X_HW_INT_HWINT1_POS,    W218X_HW_INT_HWINT1_POS_SHIFT,      NULL,   0 },
    { "HWINT2_POS",     W218X_HW_INT_HWINT2_POS,    W218X_HW_INT_HWINT2_POS_SHIFT,      NULL,   0 },
    { "HWINT1_POL",     W218X_HW_INT_HWINT1_POL,    W218X_HW_INT_HWINT1_POL_SHIFT,      NULL,   0 },
    { "HWINT2_POL",     W218X_HW_INT_HWINT2_POL,    W218X_HW_INT_HWINT2_POL_SHIFT,      NULL,   0 },
    { "HWINT1_EN_DB",   W218X_HW_INT_HWINT1_EN_DB,  W218X_HW_INT_HWINT1_EN_DB_SHIFT,    NULL,   0 },
    { "HWINT2_EN_DB",   W218X_HW_INT_HWINT2_EN_DB,  W218X_HW_INT_HWINT2_EN_DB_SHIFT,    NULL,   0 },
    { "UNK14",          W218X_HW_INT_UNK14,         W218X_HW_INT_UNK14_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_crtc_total_fields[] = {
    { "CRTC_H_TOTAL",   W218X_CRTC_TOTAL_CRTC_H_TOTAL,  W218X_CRTC_TOTAL_CRTC_H_TOTAL_SHIFT,    NULL,   0 },
    { "UNK11",          W218X_CRTC_TOTAL_UNK11,         W218X_CRTC_TOTAL_UNK11_SHIFT,           NULL,   0 },
    { "CRTC_V_TOTAL",   W218X_CRTC_TOTAL_CRTC_V_TOTAL,  W218X_CRTC_TOTAL_CRTC_V_TOTAL_SHIFT,    NULL,   0 },
    { "UNK26",          W218X_CRTC_TOTAL_UNK26,         W218X_CRTC_TOTAL_UNK26_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_crtc_ss_fields[] = {
    { "SS_START",       W218X_CRTC_SS_SS_START,     W218X_CRTC_SS_SS_START_SHIFT,       NULL,   0 },
    { "UNK11",          W218X_CRTC_SS_UNK11,        W218X_CRTC_SS_UNK11_SHIFT,          NULL,   0 },
    { "SS_END",         W218X_CRTC_SS_SS_END,       W218X_CRTC_SS_SS_END_SHIFT,         NULL,   0 },
    { "UNK27",          W218X_CRTC_SS_UNK27,        W218X_CRTC_SS_UNK27_SHIFT,          NULL,   0 },
    { "SS_ALIGN",       W218X_CRTC_SS_SS_ALIGN,     W218X_CRTC_SS_SS_ALIGN_SHIFT,       NULL,   0 },
    { "SS_POL",         W218X_CRTC_SS_SS_POL,       W218X_CRTC_SS_SS_POL_SHIFT,         NULL,   0 },
    { "SS_RUN_MODE",    W218X_CRTC_SS_SS_RUN_MODE,  W218X_CRTC_SS_SS_RUN_MODE_SHIFT,    NULL,   0 },
    { "SS_EN",          W218X_CRTC_SS_SS_EN,        W218X_CRTC_SS_SS_EN_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_crtc_ls_fields[] = {
    { "LS_START",       W218X_CRTC_LS_LS_START,     W218X_CRTC_LS_LS_START_SHIFT,       NULL,   0 },
    { "UNK11",          W218X_CRTC_LS_UNK11,        W218X_CRTC_LS_UNK11_SHIFT,          NULL,   0 },
    { "LS_END",         W218X_CRTC_LS_LS_END,       W218X_CRTC_LS_LS_END_SHIFT,         NULL,   0 },
    { "UNK27",          W218X_CRTC_LS_UNK27,        W218X_CRTC_LS_UNK27_SHIFT,          NULL,   0 },
    { "LS_ALIGN",       W218X_CRTC_LS_LS_ALIGN,     W218X_CRTC_LS_LS_ALIGN_SHIFT,       NULL,   0 },
    { "LS_POL",         W218X_CRTC_LS_LS_POL,       W218X_CRTC_LS_LS_POL_SHIFT,         NULL,   0 },
    { "LS_RUN_MODE",    W218X_CRTC_LS_LS_RUN_MODE,  W218X_CRTC_LS_LS_RUN_MODE_SHIFT,    NULL,   0 },
    { "LS_EN",          W218X_CRTC_LS_LS_EN,        W218X_CRTC_LS_LS_EN_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_crtc_rev_fields[] = {
    { "REV_POS",        W218X_CRTC_REV_REV_POS,         W218X_CRTC_REV_REV_POS_SHIFT,       NULL,   0 },
    { "UNK11",          W218X_CRTC_REV_UNK11,           W218X_CRTC_REV_UNK11_SHIFT,         NULL,   0 },
    { "REV_ALIGN",      W218X_CRTC_REV_REV_ALIGN,       W218X_CRTC_REV_REV_ALIGN_SHIFT,     NULL,   0 },
    { "REV_FREQ_NREF",  W218X_CRTC_REV_REV_FREQ_NREF,   W218X_CRTC_REV_REV_FREQ_NREF_SHIFT, NULL,   0 },
    { "REV_EN",         W218X_CRTC_REV_REV_EN,          W218X_CRTC_REV_REV_EN_SHIFT,        NULL,   0 },
    { "UNK23",          W218X_CRTC_REV_UNK23,           W218X_CRTC_REV_UNK23_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_crtc_dclk_fields[] = {
    { "DCLK_START",     W218X_CRTC_DCLK_DCLK_START,     W218X_CRTC_DCLK_DCLK_START_SHIFT,       NULL,   0 },
    { "UNK11",          W218X_CRTC_DCLK_UNK11,          W218X_CRTC_DCLK_UNK11_SHIFT,            NULL,   0 },
    { "DCLK_END",       W218X_CRTC_DCLK_DCLK_END,       W218X_CRTC_DCLK_DCLK_END_SHIFT,         NULL,   0 },
    { "DCLK_RUN_MODE",  W218X_CRTC_DCLK_DCLK_RUN_MODE,  W218X_CRTC_DCLK_DCLK_RUN_MODE_SHIFT,    NULL,   0 },
    { "DCLK_POL",       W218X_CRTC_DCLK_DCLK_POL,       W218X_CRTC_DCLK_DCLK_POL_SHIFT,         NULL,   0 },
    { "DCLK_ALIGN",     W218X_CRTC_DCLK_DCLK_ALIGN,     W218X_CRTC_DCLK_DCLK_ALIGN_SHIFT,       NULL,   0 },
    { "DCLK_EN",        W218X_CRTC_DCLK_DCLK_EN,        W218X_CRTC_DCLK_DCLK_EN_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_crtc_gs_fields[] = {
    { "GS_START",   W218X_CRTC_GS_GS_START, W218X_CRTC_GS_GS_START_SHIFT,   NULL,   0 },
    { "UNK11",      W218X_CRTC_GS_UNK11,    W218X_CRTC_GS_UNK11_SHIFT,      NULL,   0 },
    { "GS_END",     W218X_CRTC_GS_GS_END,   W218X_CRTC_GS_GS_END_SHIFT,     NULL,   0 },
    { "UNK27",      W218X_CRTC_GS_UNK27,    W218X_CRTC_GS_UNK27_SHIFT,      NULL,   0 },
    { "GS_ALIGN",   W218X_CRTC_GS_GS_ALIGN, W218X_CRTC_GS_GS_ALIGN_SHIFT,   NULL,   0 },
    { "GS_POL",     W218X_CRTC_GS_GS_POL,   W218X_CRTC_GS_GS_POL_SHIFT,     NULL,   0 },
    { "GS_EN",      W218X_CRTC_GS_GS_EN,    W218X_CRTC_GS_GS_EN_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_crtc_vpos_gs_fields[] = {
    { "GS_VPOS_START",  W218X_CRTC_VPOS_GS_GS_VPOS_START,   W218X_CRTC_VPOS_GS_GS_VPOS_START_SHIFT, NULL,   0 },
    { "UNK10",          W218X_CRTC_VPOS_GS_UNK10,           W218X_CRTC_VPOS_GS_UNK10_SHIFT,         NULL,   0 },
    { "GS_VPOS_END",    W218X_CRTC_VPOS_GS_GS_VPOS_END,     W218X_CRTC_VPOS_GS_GS_VPOS_END_SHIFT,   NULL,   0 },
    { "UNK26",          W218X_CRTC_VPOS_GS_UNK26,           W218X_CRTC_VPOS_GS_UNK26_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_crtc_gclk_fields[] = {
    { "GCLK_START", W218X_CRTC_GCLK_GCLK_START, W218X_CRTC_GCLK_GCLK_START_SHIFT,   NULL,   0 },
    { "UNK11",      W218X_CRTC_GCLK_UNK11,      W218X_CRTC_GCLK_UNK11_SHIFT,        NULL,   0 },
    { "GCLK_END",   W218X_CRTC_GCLK_GCLK_END,   W218X_CRTC_GCLK_GCLK_END_SHIFT,     NULL,   0 },
    { "UNK27",      W218X_CRTC_GCLK_UNK27,      W218X_CRTC_GCLK_UNK27_SHIFT,        NULL,   0 },
    { "GCLK_ALIGN", W218X_CRTC_GCLK_GCLK_ALIGN, W218X_CRTC_GCLK_GCLK_ALIGN_SHIFT,   NULL,   0 },
    { "GCLK_POL",   W218X_CRTC_GCLK_GCLK_POL,   W218X_CRTC_GCLK_GCLK_POL_SHIFT,     NULL,   0 },
    { "GCLK_EN",    W218X_CRTC_GCLK_GCLK_EN,    W218X_CRTC_GCLK_GCLK_EN_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_crtc_goe_fields[] = {
    { "GOE_START",  W218X_CRTC_GOE_GOE_START,   W218X_CRTC_GOE_GOE_START_SHIFT, NULL,   0 },
    { "UNK11",      W218X_CRTC_GOE_UNK11,       W218X_CRTC_GOE_UNK11_SHIFT,     NULL,   0 },
    { "GOE_END",    W218X_CRTC_GOE_GOE_END,     W218X_CRTC_GOE_GOE_END_SHIFT,   NULL,   0 },
    { "UNK27",      W218X_CRTC_GOE_UNK27,       W218X_CRTC_GOE_UNK27_SHIFT,     NULL,   0 },
    { "GOE_ALIGN",  W218X_CRTC_GOE_GOE_ALIGN,   W218X_CRTC_GOE_GOE_ALIGN_SHIFT, NULL,   0 },
    { "GOE_POL",    W218X_CRTC_GOE_GOE_POL,     W218X_CRTC_GOE_GOE_POL_SHIFT,   NULL,   0 },
    { "GOE_EN",     W218X_CRTC_GOE_GOE_EN,      W218X_CRTC_GOE_GOE_EN_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_crtc_frame_fields[] = {
    { "CRTC_FR_START",      W218X_CRTC_FRAME_CRTC_FR_START,     W218X_CRTC_FRAME_CRTC_FR_START_SHIFT,       NULL,   0 },
    { "UNK11",              W218X_CRTC_FRAME_UNK11,             W218X_CRTC_FRAME_UNK11_SHIFT,               NULL,   0 },
    { "CRTC_FR_END",        W218X_CRTC_FRAME_CRTC_FR_END,       W218X_CRTC_FRAME_CRTC_FR_END_SHIFT,         NULL,   0 },
    { "UNK27",              W218X_CRTC_FRAME_UNK27,             W218X_CRTC_FRAME_UNK27_SHIFT,               NULL,   0 },
    { "CRTC_FRAME_EN",      W218X_CRTC_FRAME_CRTC_FRAME_EN,     W218X_CRTC_FRAME_CRTC_FRAME_EN_SHIFT,       NULL,   0 },
    { "CRTC_FRAME_ALIGN",   W218X_CRTC_FRAME_CRTC_FRAME_ALIGN,  W218X_CRTC_FRAME_CRTC_FRAME_ALIGN_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_crtc_frame_vpos_fields[] = {
    { "CRTC_FR_VPOS",   W218X_CRTC_FRAME_VPOS_CRTC_FR_VPOS, W218X_CRTC_FRAME_VPOS_CRTC_FR_VPOS_SHIFT,   NULL,   0 },
    { "UNK10",          W218X_CRTC_FRAME_VPOS_UNK10,        W218X_CRTC_FRAME_VPOS_UNK10_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_crtc_ps2_fields[] = {
    { "PS2_START",  W218X_CRTC_PS2_PS2_START,   W218X_CRTC_PS2_PS2_START_SHIFT, NULL,   0 },
    { "UNK11",      W218X_CRTC_PS2_UNK11,       W218X_CRTC_PS2_UNK11_SHIFT,     NULL,   0 },
    { "PS2_END",    W218X_CRTC_PS2_PS2_END,     W218X_CRTC_PS2_PS2_END_SHIFT,   NULL,   0 },
    { "UNK27",      W218X_CRTC_PS2_UNK27,       W218X_CRTC_PS2_UNK27_SHIFT,     NULL,   0 },
    { "PS2_POL",    W218X_CRTC_PS2_PS2_POL,     W218X_CRTC_PS2_PS2_POL_SHIFT,   NULL,   0 },
    { "PS2_EN",     W218X_CRTC_PS2_PS2_EN,      W218X_CRTC_PS2_PS2_EN_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_crtc_ps2_vpos_fields[] = {
    { "PS2_VPOS_START", W218X_CRTC_PS2_VPOS_PS2_VPOS_START, W218X_CRTC_PS2_VPOS_PS2_VPOS_START_SHIFT,   NULL,   0 },
    { "UNK10",          W218X_CRTC_PS2_VPOS_UNK10,          W218X_CRTC_PS2_VPOS_UNK10_SHIFT,            NULL,   0 },
    { "PS2_VPOS_END",   W218X_CRTC_PS2_VPOS_PS2_VPOS_END,   W218X_CRTC_PS2_VPOS_PS2_VPOS_END_SHIFT,     NULL,   0 },
    { "UNK26",          W218X_CRTC_PS2_VPOS_UNK26,          W218X_CRTC_PS2_VPOS_UNK26_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_crtc_ps1_active_fields[] = {
    { "PS1_H_START",        W218X_CRTC_PS1_ACTIVE_PS1_H_START,      W218X_CRTC_PS1_ACTIVE_PS1_H_START_SHIFT,        NULL,   0 },
    { "UNK11",              W218X_CRTC_PS1_ACTIVE_UNK11,            W218X_CRTC_PS1_ACTIVE_UNK11_SHIFT,              NULL,   0 },
    { "PS1_H_END",          W218X_CRTC_PS1_ACTIVE_PS1_H_END,        W218X_CRTC_PS1_ACTIVE_PS1_H_END_SHIFT,          NULL,   0 },
    { "UNK27",              W218X_CRTC_PS1_ACTIVE_UNK27,            W218X_CRTC_PS1_ACTIVE_UNK27_SHIFT,              NULL,   0 },
    { "PS1_POL",            W218X_CRTC_PS1_ACTIVE_PS1_POL,          W218X_CRTC_PS1_ACTIVE_PS1_POL_SHIFT,            NULL,   0 },
    { "PS1_EN",             W218X_CRTC_PS1_ACTIVE_PS1_EN,           W218X_CRTC_PS1_ACTIVE_PS1_EN_SHIFT,             NULL,   0 },
    { "PS1_USE_NACTIVE",    W218X_CRTC_PS1_ACTIVE_PS1_USE_NACTIVE,  W218X_CRTC_PS1_ACTIVE_PS1_USE_NACTIVE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_crtc_ps1_nactive_fields[] = {
    { "PS1_H_START_NA", W218X_CRTC_PS1_NACTIVE_PS1_H_START_NA,  W218X_CRTC_PS1_NACTIVE_PS1_H_START_NA_SHIFT,    NULL,   0 },
    { "UNK11",          W218X_CRTC_PS1_NACTIVE_UNK11,           W218X_CRTC_PS1_NACTIVE_UNK11_SHIFT,             NULL,   0 },
    { "PS1_H_END_NA",   W218X_CRTC_PS1_NACTIVE_PS1_H_END_NA,    W218X_CRTC_PS1_NACTIVE_PS1_H_END_NA_SHIFT,      NULL,   0 },
    { "UNK27",          W218X_CRTC_PS1_NACTIVE_UNK27,           W218X_CRTC_PS1_NACTIVE_UNK27_SHIFT,             NULL,   0 },
    { "PS1_EN_NA",      W218X_CRTC_PS1_NACTIVE_PS1_EN_NA,       W218X_CRTC_PS1_NACTIVE_PS1_EN_NA_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_crtc_gclk_ext_fields[] = {
    { "GCLK_ALTER_START",   W218X_CRTC_GCLK_EXT_GCLK_ALTER_START,   W218X_CRTC_GCLK_EXT_GCLK_ALTER_START_SHIFT, NULL,   0 },
    { "UNK10",              W218X_CRTC_GCLK_EXT_UNK10,              W218X_CRTC_GCLK_EXT_UNK10_SHIFT,            NULL,   0 },
    { "GCLK_ALTER_WIDTH",   W218X_CRTC_GCLK_EXT_GCLK_ALTER_WIDTH,   W218X_CRTC_GCLK_EXT_GCLK_ALTER_WIDTH_SHIFT, NULL,   0 },
    { "GCLK_EN_ALTER",      W218X_CRTC_GCLK_EXT_GCLK_EN_ALTER,      W218X_CRTC_GCLK_EXT_GCLK_EN_ALTER_SHIFT,    NULL,   0 },
    { "GCLK_DB_WIDTH",      W218X_CRTC_GCLK_EXT_GCLK_DB_WIDTH,      W218X_CRTC_GCLK_EXT_GCLK_DB_WIDTH_SHIFT,    NULL,   0 },
    { "UNK21",              W218X_CRTC_GCLK_EXT_UNK21,              W218X_CRTC_GCLK_EXT_UNK21_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_crtc_alw_fields[] = {
    { "ALW_HSTART", W218X_CRTC_ALW_ALW_HSTART,  W218X_CRTC_ALW_ALW_HSTART_SHIFT,    NULL,   0 },
    { "UNK11",      W218X_CRTC_ALW_UNK11,       W218X_CRTC_ALW_UNK11_SHIFT,         NULL,   0 },
    { "ALW_HEND",   W218X_CRTC_ALW_ALW_HEND,    W218X_CRTC_ALW_ALW_HEND_SHIFT,      NULL,   0 },
    { "UNK27",      W218X_CRTC_ALW_UNK27,       W218X_CRTC_ALW_UNK27_SHIFT,         NULL,   0 },
    { "ALW_DELAY",  W218X_CRTC_ALW_ALW_DELAY,   W218X_CRTC_ALW_ALW_DELAY_SHIFT,     NULL,   0 },
    { "ALW_EN",     W218X_CRTC_ALW_ALW_EN,      W218X_CRTC_ALW_ALW_EN_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_crtc_alw_vpos_fields[] = {
    { "ALW_VSTART", W218X_CRTC_ALW_VPOS_ALW_VSTART, W218X_CRTC_ALW_VPOS_ALW_VSTART_SHIFT,   NULL,   0 },
    { "UNK10",      W218X_CRTC_ALW_VPOS_UNK10,      W218X_CRTC_ALW_VPOS_UNK10_SHIFT,        NULL,   0 },
    { "ALW_VEND",   W218X_CRTC_ALW_VPOS_ALW_VEND,   W218X_CRTC_ALW_VPOS_ALW_VEND_SHIFT,     NULL,   0 },
    { "UNK26",      W218X_CRTC_ALW_VPOS_UNK26,      W218X_CRTC_ALW_VPOS_UNK26_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_crtc_psk_fields[] = {
    { "PSK_VSTART", W218X_CRTC_PSK_PSK_VSTART,  W218X_CRTC_PSK_PSK_VSTART_SHIFT,    NULL,   0 },
    { "UNK10",      W218X_CRTC_PSK_UNK10,       W218X_CRTC_PSK_UNK10_SHIFT,         NULL,   0 },
    { "PSK_VEND",   W218X_CRTC_PSK_PSK_VEND,    W218X_CRTC_PSK_PSK_VEND_SHIFT,      NULL,   0 },
    { "UNK26",      W218X_CRTC_PSK_UNK26,       W218X_CRTC_PSK_UNK26_SHIFT,         NULL,   0 },
    { "PSK_POL",    W218X_CRTC_PSK_PSK_POL,     W218X_CRTC_PSK_PSK_POL_SHIFT,       NULL,   0 },
    { "PSK_EN",     W218X_CRTC_PSK_PSK_EN,      W218X_CRTC_PSK_PSK_EN_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_crtc_psk_hpos_fields[] = {
    { "PSK_HSTART", W218X_CRTC_PSK_HPOS_PSK_HSTART, W218X_CRTC_PSK_HPOS_PSK_HSTART_SHIFT,   NULL,   0 },
    { "UNK11",      W218X_CRTC_PSK_HPOS_UNK11,      W218X_CRTC_PSK_HPOS_UNK11_SHIFT,        NULL,   0 },
    { "PSK_HEND",   W218X_CRTC_PSK_HPOS_PSK_HEND,   W218X_CRTC_PSK_HPOS_PSK_HEND_SHIFT,     NULL,   0 },
    { "UNK27",      W218X_CRTC_PSK_HPOS_UNK27,      W218X_CRTC_PSK_HPOS_UNK27_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_crtc_cv4_start_fields[] = {
    { "CV4_VSTART", W218X_CRTC_CV4_START_CV4_VSTART,    W218X_CRTC_CV4_START_CV4_VSTART_SHIFT,  NULL,   0 },
    { "UNK10",      W218X_CRTC_CV4_START_UNK10,         W218X_CRTC_CV4_START_UNK10_SHIFT,       NULL,   0 },
    { "CV4_POL",    W218X_CRTC_CV4_START_CV4_POL,       W218X_CRTC_CV4_START_CV4_POL_SHIFT,     NULL,   0 },
    { "CV4_EN",     W218X_CRTC_CV4_START_CV4_EN,        W218X_CRTC_CV4_START_CV4_EN_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_crtc_cv4_end_fields[] = {
    { "CV4_VEND1",  W218X_CRTC_CV4_END_CV4_VEND1,   W218X_CRTC_CV4_END_CV4_VEND1_SHIFT, NULL,   0 },
    { "UNK10",      W218X_CRTC_CV4_END_UNK10,       W218X_CRTC_CV4_END_UNK10_SHIFT,     NULL,   0 },
    { "CV4_VEND2",  W218X_CRTC_CV4_END_CV4_VEND2,   W218X_CRTC_CV4_END_CV4_VEND2_SHIFT, NULL,   0 },
    { "UNK26",      W218X_CRTC_CV4_END_UNK26,       W218X_CRTC_CV4_END_UNK26_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_crtc_cv4_hpos_fields[] = {
    { "CV4_HSTART", W218X_CRTC_CV4_HPOS_CV4_HSTART, W218X_CRTC_CV4_HPOS_CV4_HSTART_SHIFT,   NULL,   0 },
    { "UNK11",      W218X_CRTC_CV4_HPOS_UNK11,      W218X_CRTC_CV4_HPOS_UNK11_SHIFT,        NULL,   0 },
    { "CV4_HEND",   W218X_CRTC_CV4_HPOS_CV4_HEND,   W218X_CRTC_CV4_HPOS_CV4_HEND_SHIFT,     NULL,   0 },
    { "UNK27",      W218X_CRTC_CV4_HPOS_UNK27,      W218X_CRTC_CV4_HPOS_UNK27_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_crtc_eck_fields[] = {
    { "ECK_FREQ1",  W218X_CRTC_ECK_ECK_FREQ1,   W218X_CRTC_ECK_ECK_FREQ1_SHIFT, NULL,   0 },
    { "ECK_EN",     W218X_CRTC_ECK_ECK_EN,      W218X_CRTC_ECK_ECK_EN_SHIFT,    NULL,   0 },
    { "UNK4",       W218X_CRTC_ECK_UNK4,        W218X_CRTC_ECK_UNK4_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_crtc_default_count_fields[] = {
    { "CRTC_HCOUNT_DEF",    W218X_CRTC_DEFAULT_COUNT_CRTC_HCOUNT_DEF,   W218X_CRTC_DEFAULT_COUNT_CRTC_HCOUNT_DEF_SHIFT, NULL,   0 },
    { "UNK11",              W218X_CRTC_DEFAULT_COUNT_UNK11,             W218X_CRTC_DEFAULT_COUNT_UNK11_SHIFT,           NULL,   0 },
    { "CRTC_VCOUNT_DEF",    W218X_CRTC_DEFAULT_COUNT_CRTC_VCOUNT_DEF,   W218X_CRTC_DEFAULT_COUNT_CRTC_VCOUNT_DEF_SHIFT, NULL,   0 },
    { "UNK26",              W218X_CRTC_DEFAULT_COUNT_UNK26,             W218X_CRTC_DEFAULT_COUNT_UNK26_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_refresh_cntl_fields[] = {
    { "REF_FRAME",      W218X_REFRESH_CNTL_REF_FRAME,       W218X_REFRESH_CNTL_REF_FRAME_SHIFT,     NULL,   0 },
    { "NREF_FRAME",     W218X_REFRESH_CNTL_NREF_FRAME,      W218X_REFRESH_CNTL_NREF_FRAME_SHIFT,    NULL,   0 },
    { "REF_CNTL",       W218X_REFRESH_CNTL_REF_CNTL,        W218X_REFRESH_CNTL_REF_CNTL_SHIFT,      NULL,   0 },
    { "STOP_SM_NREF",   W218X_REFRESH_CNTL_STOP_SM_NREF,    W218X_REFRESH_CNTL_STOP_SM_NREF_SHIFT,  NULL,   0 },
    { "STOP_REQ_NREF",  W218X_REFRESH_CNTL_STOP_REQ_NREF,   W218X_REFRESH_CNTL_STOP_REQ_NREF_SHIFT, NULL,   0 },
    { "UNK11",          W218X_REFRESH_CNTL_UNK11,           W218X_REFRESH_CNTL_UNK11_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_cursor1_cntl_fields[] = {
    { "ENABLE",     W218X_CURSOR1_CNTL_ENABLE,      W218X_CURSOR1_CNTL_ENABLE_SHIFT,        NULL,   0 },
    { "EARLY_LINE", W218X_CURSOR1_CNTL_EARLY_LINE,  W218X_CURSOR1_CNTL_EARLY_LINE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor1_h_pos_fields[] = {
    { "START",  W218X_CURSOR1_H_POS_START,  W218X_CURSOR1_H_POS_START_SHIFT,    NULL,   0 },
    { "END",    W218X_CURSOR1_H_POS_END,    W218X_CURSOR1_H_POS_END_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_cursor1_v_pos_fields[] = {
    { "START",  W218X_CURSOR1_V_POS_START,  W218X_CURSOR1_V_POS_START_SHIFT,    NULL,   0 },
    { "END",    W218X_CURSOR1_V_POS_END,    W218X_CURSOR1_V_POS_END_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_cursor1_color0_fields[] = {
    { "RED",    W218X_CURSOR1_COLOR0_RED,   W218X_CURSOR1_COLOR0_RED_SHIFT,     NULL,   0 },
    { "GREEN",  W218X_CURSOR1_COLOR0_GREEN, W218X_CURSOR1_COLOR0_GREEN_SHIFT,   NULL,   0 },
    { "BLUE",   W218X_CURSOR1_COLOR0_BLUE,  W218X_CURSOR1_COLOR0_BLUE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor1_color1_fields[] = {
    { "RED",    W218X_CURSOR1_COLOR1_RED,   W218X_CURSOR1_COLOR1_RED_SHIFT,     NULL,   0 },
    { "GREEN",  W218X_CURSOR1_COLOR1_GREEN, W218X_CURSOR1_COLOR1_GREEN_SHIFT,   NULL,   0 },
    { "BLUE",   W218X_CURSOR1_COLOR1_BLUE,  W218X_CURSOR1_COLOR1_BLUE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor2_cntl_fields[] = {
    { "ENABLE",     W218X_CURSOR2_CNTL_ENABLE,      W218X_CURSOR2_CNTL_ENABLE_SHIFT,        NULL,   0 },
    { "EARLY_LINE", W218X_CURSOR2_CNTL_EARLY_LINE,  W218X_CURSOR2_CNTL_EARLY_LINE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor2_h_pos_fields[] = {
    { "START",  W218X_CURSOR2_H_POS_START,  W218X_CURSOR2_H_POS_START_SHIFT,    NULL,   0 },
    { "END",    W218X_CURSOR2_H_POS_END,    W218X_CURSOR2_H_POS_END_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_cursor2_v_pos_fields[] = {
    { "START",  W218X_CURSOR2_V_POS_START,  W218X_CURSOR2_V_POS_START_SHIFT,    NULL,   0 },
    { "END",    W218X_CURSOR2_V_POS_END,    W218X_CURSOR2_V_POS_END_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_cursor2_color0_fields[] = {
    { "RED",    W218X_CURSOR2_COLOR0_RED,   W218X_CURSOR2_COLOR0_RED_SHIFT,     NULL,   0 },
    { "GREEN",  W218X_CURSOR2_COLOR0_GREEN, W218X_CURSOR2_COLOR0_GREEN_SHIFT,   NULL,   0 },
    { "BLUE",   W218X_CURSOR2_COLOR0_BLUE,  W218X_CURSOR2_COLOR0_BLUE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor2_color1_fields[] = {
    { "RED",    W218X_CURSOR2_COLOR1_RED,   W218X_CURSOR2_COLOR1_RED_SHIFT,     NULL,   0 },
    { "GREEN",  W218X_CURSOR2_COLOR1_GREEN, W218X_CURSOR2_COLOR1_GREEN_SHIFT,   NULL,   0 },
    { "BLUE",   W218X_CURSOR2_COLOR1_BLUE,  W218X_CURSOR2_COLOR1_BLUE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor1_xy_offset_fields[] = {
    { "X",  W218X_CURSOR1_XY_OFFSET_X,  W218X_CURSOR1_XY_OFFSET_X_SHIFT,    NULL,   0 },
    { "Y",  W218X_CURSOR1_XY_OFFSET_Y,  W218X_CURSOR1_XY_OFFSET_Y_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cursor2_xy_offset_fields[] = {
    { "X",  W218X_CURSOR2_XY_OFFSET_X,  W218X_CURSOR2_XY_OFFSET_X_SHIFT,    NULL,   0 },
    { "Y",  W218X_CURSOR2_XY_OFFSET_Y,  W218X_CURSOR2_XY_OFFSET_Y_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_disp_yuv_cntl_fields[] = {
    { "YUV2RGB_EN",     W218X_DISP_YUV_CNTL_YUV2RGB_EN,     W218X_DISP_YUV_CNTL_YUV2RGB_EN_SHIFT,       NULL,   0 },
    { "YUV2RGB_OPTION", W218X_DISP_YUV_CNTL_YUV2RGB_OPTION, W218X_DISP_YUV_CNTL_YUV2RGB_OPTION_SHIFT,   NULL,   0 },
    { "DIS_LIMIT",      W218X_DISP_YUV_CNTL_DIS_LIMIT,      W218X_DISP_YUV_CNTL_DIS_LIMIT_SHIFT,        NULL,   0 },
    { "UNK3",           W218X_DISP_YUV_CNTL_UNK3,           W218X_DISP_YUV_CNTL_UNK3_SHIFT,             NULL,   0 },
    { "UNK4",           W218X_DISP_YUV_CNTL_UNK4,           W218X_DISP_YUV_CNTL_UNK4_SHIFT,             NULL,   0 },
};

static const DebugRegField w218x_gamma_cntl_fields[] = {
    { "GRAPHIC_EN", W218X_GAMMA_CNTL_GRAPHIC_EN,    W218X_GAMMA_CNTL_GRAPHIC_EN_SHIFT,  NULL,   0 },
    { "OV1_EN",     W218X_GAMMA_CNTL_OV1_EN,        W218X_GAMMA_CNTL_OV1_EN_SHIFT,      NULL,   0 },
    { "OV2_EN",     W218X_GAMMA_CNTL_OV2_EN,        W218X_GAMMA_CNTL_OV2_EN_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_gamma_value1_fields[] = {
    { "GAMMA1", W218X_GAMMA_VALUE1_GAMMA1,  W218X_GAMMA_VALUE1_GAMMA1_SHIFT,    NULL,   0 },
    { "GAMMA2", W218X_GAMMA_VALUE1_GAMMA2,  W218X_GAMMA_VALUE1_GAMMA2_SHIFT,    NULL,   0 },
    { "GAMMA3", W218X_GAMMA_VALUE1_GAMMA3,  W218X_GAMMA_VALUE1_GAMMA3_SHIFT,    NULL,   0 },
    { "GAMMA4", W218X_GAMMA_VALUE1_GAMMA4,  W218X_GAMMA_VALUE1_GAMMA4_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_gamma_value2_fields[] = {
    { "GAMMA5", W218X_GAMMA_VALUE2_GAMMA5,  W218X_GAMMA_VALUE2_GAMMA5_SHIFT,    NULL,   0 },
    { "GAMMA6", W218X_GAMMA_VALUE2_GAMMA6,  W218X_GAMMA_VALUE2_GAMMA6_SHIFT,    NULL,   0 },
    { "GAMMA7", W218X_GAMMA_VALUE2_GAMMA7,  W218X_GAMMA_VALUE2_GAMMA7_SHIFT,    NULL,   0 },
    { "GAMMA8", W218X_GAMMA_VALUE2_GAMMA8,  W218X_GAMMA_VALUE2_GAMMA8_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_gamma_slope_fields[] = {
    { "SLOPE1", W218X_GAMMA_SLOPE_SLOPE1,   W218X_GAMMA_SLOPE_SLOPE1_SHIFT, NULL,   0 },
    { "SLOPE2", W218X_GAMMA_SLOPE_SLOPE2,   W218X_GAMMA_SLOPE_SLOPE2_SHIFT, NULL,   0 },
    { "SLOPE3", W218X_GAMMA_SLOPE_SLOPE3,   W218X_GAMMA_SLOPE_SLOPE3_SHIFT, NULL,   0 },
    { "SLOPE4", W218X_GAMMA_SLOPE_SLOPE4,   W218X_GAMMA_SLOPE_SLOPE4_SHIFT, NULL,   0 },
    { "SLOPE5", W218X_GAMMA_SLOPE_SLOPE5,   W218X_GAMMA_SLOPE_SLOPE5_SHIFT, NULL,   0 },
    { "SLOPE6", W218X_GAMMA_SLOPE_SLOPE6,   W218X_GAMMA_SLOPE_SLOPE6_SHIFT, NULL,   0 },
    { "SLOPE7", W218X_GAMMA_SLOPE_SLOPE7,   W218X_GAMMA_SLOPE_SLOPE7_SHIFT, NULL,   0 },
    { "SLOPE8", W218X_GAMMA_SLOPE_SLOPE8,   W218X_GAMMA_SLOPE_SLOPE8_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_gamma_value1_green_fields[] = {
    { "GAMMA1", W218X_GAMMA_VALUE1_GREEN_GAMMA1,    W218X_GAMMA_VALUE1_GREEN_GAMMA1_SHIFT,  NULL,   0 },
    { "GAMMA2", W218X_GAMMA_VALUE1_GREEN_GAMMA2,    W218X_GAMMA_VALUE1_GREEN_GAMMA2_SHIFT,  NULL,   0 },
    { "GAMMA3", W218X_GAMMA_VALUE1_GREEN_GAMMA3,    W218X_GAMMA_VALUE1_GREEN_GAMMA3_SHIFT,  NULL,   0 },
    { "GAMMA4", W218X_GAMMA_VALUE1_GREEN_GAMMA4,    W218X_GAMMA_VALUE1_GREEN_GAMMA4_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_gamma_value2_green_fields[] = {
    { "GAMMA5", W218X_GAMMA_VALUE2_GREEN_GAMMA5,    W218X_GAMMA_VALUE2_GREEN_GAMMA5_SHIFT,  NULL,   0 },
    { "GAMMA6", W218X_GAMMA_VALUE2_GREEN_GAMMA6,    W218X_GAMMA_VALUE2_GREEN_GAMMA6_SHIFT,  NULL,   0 },
    { "GAMMA7", W218X_GAMMA_VALUE2_GREEN_GAMMA7,    W218X_GAMMA_VALUE2_GREEN_GAMMA7_SHIFT,  NULL,   0 },
    { "GAMMA8", W218X_GAMMA_VALUE2_GREEN_GAMMA8,    W218X_GAMMA_VALUE2_GREEN_GAMMA8_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_gamma_slope_green_fields[] = {
    { "SLOPE1", W218X_GAMMA_SLOPE_GREEN_SLOPE1, W218X_GAMMA_SLOPE_GREEN_SLOPE1_SHIFT,   NULL,   0 },
    { "SLOPE2", W218X_GAMMA_SLOPE_GREEN_SLOPE2, W218X_GAMMA_SLOPE_GREEN_SLOPE2_SHIFT,   NULL,   0 },
    { "SLOPE3", W218X_GAMMA_SLOPE_GREEN_SLOPE3, W218X_GAMMA_SLOPE_GREEN_SLOPE3_SHIFT,   NULL,   0 },
    { "SLOPE4", W218X_GAMMA_SLOPE_GREEN_SLOPE4, W218X_GAMMA_SLOPE_GREEN_SLOPE4_SHIFT,   NULL,   0 },
    { "SLOPE5", W218X_GAMMA_SLOPE_GREEN_SLOPE5, W218X_GAMMA_SLOPE_GREEN_SLOPE5_SHIFT,   NULL,   0 },
    { "SLOPE6", W218X_GAMMA_SLOPE_GREEN_SLOPE6, W218X_GAMMA_SLOPE_GREEN_SLOPE6_SHIFT,   NULL,   0 },
    { "SLOPE7", W218X_GAMMA_SLOPE_GREEN_SLOPE7, W218X_GAMMA_SLOPE_GREEN_SLOPE7_SHIFT,   NULL,   0 },
    { "SLOPE8", W218X_GAMMA_SLOPE_GREEN_SLOPE8, W218X_GAMMA_SLOPE_GREEN_SLOPE8_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_gamma_value1_blue_fields[] = {
    { "GAMMA1", W218X_GAMMA_VALUE1_BLUE_GAMMA1, W218X_GAMMA_VALUE1_BLUE_GAMMA1_SHIFT,   NULL,   0 },
    { "GAMMA2", W218X_GAMMA_VALUE1_BLUE_GAMMA2, W218X_GAMMA_VALUE1_BLUE_GAMMA2_SHIFT,   NULL,   0 },
    { "GAMMA3", W218X_GAMMA_VALUE1_BLUE_GAMMA3, W218X_GAMMA_VALUE1_BLUE_GAMMA3_SHIFT,   NULL,   0 },
    { "GAMMA4", W218X_GAMMA_VALUE1_BLUE_GAMMA4, W218X_GAMMA_VALUE1_BLUE_GAMMA4_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_gamma_value2_blue_fields[] = {
    { "GAMMA5", W218X_GAMMA_VALUE2_BLUE_GAMMA5, W218X_GAMMA_VALUE2_BLUE_GAMMA5_SHIFT,   NULL,   0 },
    { "GAMMA6", W218X_GAMMA_VALUE2_BLUE_GAMMA6, W218X_GAMMA_VALUE2_BLUE_GAMMA6_SHIFT,   NULL,   0 },
    { "GAMMA7", W218X_GAMMA_VALUE2_BLUE_GAMMA7, W218X_GAMMA_VALUE2_BLUE_GAMMA7_SHIFT,   NULL,   0 },
    { "GAMMA8", W218X_GAMMA_VALUE2_BLUE_GAMMA8, W218X_GAMMA_VALUE2_BLUE_GAMMA8_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_gamma_slope_blue_fields[] = {
    { "SLOPE1", W218X_GAMMA_SLOPE_BLUE_SLOPE1,  W218X_GAMMA_SLOPE_BLUE_SLOPE1_SHIFT,    NULL,   0 },
    { "SLOPE2", W218X_GAMMA_SLOPE_BLUE_SLOPE2,  W218X_GAMMA_SLOPE_BLUE_SLOPE2_SHIFT,    NULL,   0 },
    { "SLOPE3", W218X_GAMMA_SLOPE_BLUE_SLOPE3,  W218X_GAMMA_SLOPE_BLUE_SLOPE3_SHIFT,    NULL,   0 },
    { "SLOPE4", W218X_GAMMA_SLOPE_BLUE_SLOPE4,  W218X_GAMMA_SLOPE_BLUE_SLOPE4_SHIFT,    NULL,   0 },
    { "SLOPE5", W218X_GAMMA_SLOPE_BLUE_SLOPE5,  W218X_GAMMA_SLOPE_BLUE_SLOPE5_SHIFT,    NULL,   0 },
    { "SLOPE6", W218X_GAMMA_SLOPE_BLUE_SLOPE6,  W218X_GAMMA_SLOPE_BLUE_SLOPE6_SHIFT,    NULL,   0 },
    { "SLOPE7", W218X_GAMMA_SLOPE_BLUE_SLOPE7,  W218X_GAMMA_SLOPE_BLUE_SLOPE7_SHIFT,    NULL,   0 },
    { "SLOPE8", W218X_GAMMA_SLOPE_BLUE_SLOPE8,  W218X_GAMMA_SLOPE_BLUE_SLOPE8_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_disp_clk_cntl_fields[] = {
    { "CLK_EN",         W218X_DISP_CLK_CNTL_CLK_EN,         W218X_DISP_CLK_CNTL_CLK_EN_SHIFT,       NULL,   0 },
    { "UNK2",           W218X_DISP_CLK_CNTL_UNK2,           W218X_DISP_CLK_CNTL_UNK2_SHIFT,         NULL,   0 },
    { "UNK3",           W218X_DISP_CLK_CNTL_UNK3,           W218X_DISP_CLK_CNTL_UNK3_SHIFT,         NULL,   0 },
    { "PCLK_RUNNING",   W218X_DISP_CLK_CNTL_PCLK_RUNNING,   W218X_DISP_CLK_CNTL_PCLK_RUNNING_SHIFT, NULL,   0 },
    { "UNK5",           W218X_DISP_CLK_CNTL_UNK5,           W218X_DISP_CLK_CNTL_UNK5_SHIFT,         NULL,   0 },
    { "SCLK_RUNNING",   W218X_DISP_CLK_CNTL_SCLK_RUNNING,   W218X_DISP_CLK_CNTL_SCLK_RUNNING_SHIFT, NULL,   0 },
    { "UNK7",           W218X_DISP_CLK_CNTL_UNK7,           W218X_DISP_CLK_CNTL_UNK7_SHIFT,         NULL,   0 },
    { "UNK8",           W218X_DISP_CLK_CNTL_UNK8,           W218X_DISP_CLK_CNTL_UNK8_SHIFT,         NULL,   0 },
    { "LOW_POWER_ON",   W218X_DISP_CLK_CNTL_LOW_POWER_ON,   W218X_DISP_CLK_CNTL_LOW_POWER_ON_SHIFT, NULL,   0 },
    { "UNK11",          W218X_DISP_CLK_CNTL_UNK11,          W218X_DISP_CLK_CNTL_UNK11_SHIFT,        NULL,   0 },
    { "REQ_FREQ",       W218X_DISP_CLK_CNTL_REQ_FREQ,       W218X_DISP_CLK_CNTL_REQ_FREQ_SHIFT,     NULL,   0 },
    { "UNK16",          W218X_DISP_CLK_CNTL_UNK16,          W218X_DISP_CLK_CNTL_UNK16_SHIFT,        NULL,   0 },
    { "UNK19",          W218X_DISP_CLK_CNTL_UNK19,          W218X_DISP_CLK_CNTL_UNK19_SHIFT,        NULL,   0 },
    { "UNK20",          W218X_DISP_CLK_CNTL_UNK20,          W218X_DISP_CLK_CNTL_UNK20_SHIFT,        NULL,   0 },
    { "UNK21",          W218X_DISP_CLK_CNTL_UNK21,          W218X_DISP_CLK_CNTL_UNK21_SHIFT,        NULL,   0 },
    { "UNK22",          W218X_DISP_CLK_CNTL_UNK22,          W218X_DISP_CLK_CNTL_UNK22_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_mmreg_5c4_fields[] = {
    { "UNK0",   W218X_MMREG_5C4_UNK0,   W218X_MMREG_5C4_UNK0_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_mmreg_5c8_fields[] = {
    { "UNK0",   W218X_MMREG_5C8_UNK0,   W218X_MMREG_5C8_UNK0_SHIFT,     NULL,   0 },
    { "UNK18",  W218X_MMREG_5C8_UNK18,  W218X_MMREG_5C8_UNK18_SHIFT,    NULL,   0 },
    { "UNK21",  W218X_MMREG_5C8_UNK21,  W218X_MMREG_5C8_UNK21_SHIFT,    NULL,   0 },
    { "UNK27",  W218X_MMREG_5C8_UNK27,  W218X_MMREG_5C8_UNK27_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_disp_debug_fields[] = {
    { "LAYERS_LATE",                W218X_DISP_DEBUG_LAYERS_LATE,               W218X_DISP_DEBUG_LAYERS_LATE_SHIFT,                 NULL,   0 },
    { "GRAPHIC_SKIP",               W218X_DISP_DEBUG_GRAPHIC_SKIP,              W218X_DISP_DEBUG_GRAPHIC_SKIP_SHIFT,                NULL,   0 },
    { "OVERLAY_ALL_LINES",          W218X_DISP_DEBUG_OVERLAY_ALL_LINES,         W218X_DISP_DEBUG_OVERLAY_ALL_LINES_SHIFT,           NULL,   0 },
    { "EN_VID_START_FIRST_LINE",    W218X_DISP_DEBUG_EN_VID_START_FIRST_LINE,   W218X_DISP_DEBUG_EN_VID_START_FIRST_LINE_SHIFT,     NULL,   0 },
    { "GRAPHIC_SKIP_WORD",          W218X_DISP_DEBUG_GRAPHIC_SKIP_WORD,         W218X_DISP_DEBUG_GRAPHIC_SKIP_WORD_SHIFT,           NULL,   0 },
    { "OVERLAY_EARLY_LINE",         W218X_DISP_DEBUG_OVERLAY_EARLY_LINE,        W218X_DISP_DEBUG_OVERLAY_EARLY_LINE_SHIFT,          NULL,   0 },
    { "UNK6",                       W218X_DISP_DEBUG_UNK6,                      W218X_DISP_DEBUG_UNK6_SHIFT,                        NULL,   0 },
    { "EN_OVERLAY_COL_DEPTHS_565",  W218X_DISP_DEBUG_EN_OVERLAY_COL_DEPTHS_565, W218X_DISP_DEBUG_EN_OVERLAY_COL_DEPTHS_565_SHIFT,   NULL,   0 },
    { "EN_MODE_332",                W218X_DISP_DEBUG_EN_MODE_332,               W218X_DISP_DEBUG_EN_MODE_332_SHIFT,                 NULL,   0 },
    { "DISP_RESV0",                 W218X_DISP_DEBUG_DISP_RESV0,                W218X_DISP_DEBUG_DISP_RESV0_SHIFT,                  NULL,   0 },
    { "R_SEL",                      W218X_DISP_DEBUG_R_SEL,                     W218X_DISP_DEBUG_R_SEL_SHIFT,                       NULL,   0 },
    { "G_SEL",                      W218X_DISP_DEBUG_G_SEL,                     W218X_DISP_DEBUG_G_SEL_SHIFT,                       NULL,   0 },
    { "B_SEL",                      W218X_DISP_DEBUG_B_SEL,                     W218X_DISP_DEBUG_B_SEL_SHIFT,                       NULL,   0 },
    { "SWAP_R_B",                   W218X_DISP_DEBUG_SWAP_R_B,                  W218X_DISP_DEBUG_SWAP_R_B_SHIFT,                    NULL,   0 },
    { "DISP_RESV",                  W218X_DISP_DEBUG_DISP_RESV,                 W218X_DISP_DEBUG_DISP_RESV_SHIFT,                   NULL,   0 },
};

static const DebugRegValue w218x_ov1_video_cntl_fields_format_values[] = {
    { "4BPP",       W218X_OV1_VIDEO_CNTL_FORMAT_4BPP },
    { "8BPP",       W218X_OV1_VIDEO_CNTL_FORMAT_8BPP },
    { "RGB332",     W218X_OV1_VIDEO_CNTL_FORMAT_RGB332 },
    { "ARGB4444",   W218X_OV1_VIDEO_CNTL_FORMAT_ARGB4444 },
    { "ARGB1555",   W218X_OV1_VIDEO_CNTL_FORMAT_ARGB1555 },
    { "RGB565",     W218X_OV1_VIDEO_CNTL_FORMAT_RGB565 },
    { "YUV422",     W218X_OV1_VIDEO_CNTL_FORMAT_YUV422 },
    { "YUV420",     W218X_OV1_VIDEO_CNTL_FORMAT_YUV420 },
    { "VYUY",       W218X_OV1_VIDEO_CNTL_FORMAT_VYUY },
    { "UYVY",       W218X_OV1_VIDEO_CNTL_FORMAT_UYVY },
    { "YVYU",       W218X_OV1_VIDEO_CNTL_FORMAT_YVYU },
    { "YUYV",       W218X_OV1_VIDEO_CNTL_FORMAT_YUYV },
    { "NV16",       W218X_OV1_VIDEO_CNTL_FORMAT_NV16 },
    { "NV12",       W218X_OV1_VIDEO_CNTL_FORMAT_NV12 },
    { "NV61",       W218X_OV1_VIDEO_CNTL_FORMAT_NV61 },
    { "NV21",       W218X_OV1_VIDEO_CNTL_FORMAT_NV21 },
};

static const DebugRegField w218x_ov1_video_cntl_fields[] = {
    { "ENABLE",         W218X_OV1_VIDEO_CNTL_ENABLE,            W218X_OV1_VIDEO_CNTL_ENABLE_SHIFT,          NULL,                                       0 },
    { "GRAPHIC_KEY_EN", W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN,    W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN_SHIFT,  NULL,                                       0 },
    { "VIDEO_KEY_EN",   W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN,      W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN_SHIFT,    NULL,                                       0 },
    { "FORMAT",         W218X_OV1_VIDEO_CNTL_FORMAT,            W218X_OV1_VIDEO_CNTL_FORMAT_SHIFT,          w218x_ov1_video_cntl_fields_format_values,  ARRAY_SIZE(w218x_ov1_video_cntl_fields_format_values) },
    { "UNK10",          W218X_OV1_VIDEO_CNTL_UNK10,             W218X_OV1_VIDEO_CNTL_UNK10_SHIFT,           NULL,                                       0 },
    { "LINE_WORDS",     W218X_OV1_VIDEO_CNTL_LINE_WORDS,        W218X_OV1_VIDEO_CNTL_LINE_WORDS_SHIFT,      NULL,                                       0 },
    { "UNK22",          W218X_OV1_VIDEO_CNTL_UNK22,             W218X_OV1_VIDEO_CNTL_UNK22_SHIFT,           NULL,                                       0 },
    { "UNK24",          W218X_OV1_VIDEO_CNTL_UNK24,             W218X_OV1_VIDEO_CNTL_UNK24_SHIFT,           NULL,                                       0 },
    { "UNK26",          W218X_OV1_VIDEO_CNTL_UNK26,             W218X_OV1_VIDEO_CNTL_UNK26_SHIFT,           NULL,                                       0 },
    { "CHROMA_FILTER",  W218X_OV1_VIDEO_CNTL_CHROMA_FILTER,     W218X_OV1_VIDEO_CNTL_CHROMA_FILTER_SHIFT,   NULL,                                       0 },
    { "SWAP_RED_BLUE",  W218X_OV1_VIDEO_CNTL_SWAP_RED_BLUE,     W218X_OV1_VIDEO_CNTL_SWAP_RED_BLUE_SHIFT,   NULL,                                       0 },
    { "SWAP_BYTES",     W218X_OV1_VIDEO_CNTL_SWAP_BYTES,        W218X_OV1_VIDEO_CNTL_SWAP_BYTES_SHIFT,      NULL,                                       0 },
};

static const DebugRegField w218x_ov1_h_window_fields[] = {
    { "START",  W218X_OV1_H_WINDOW_START,   W218X_OV1_H_WINDOW_START_SHIFT, NULL,   0 },
    { "UNK11",  W218X_OV1_H_WINDOW_UNK11,   W218X_OV1_H_WINDOW_UNK11_SHIFT, NULL,   0 },
    { "END",    W218X_OV1_H_WINDOW_END,     W218X_OV1_H_WINDOW_END_SHIFT,   NULL,   0 },
    { "UNK27",  W218X_OV1_H_WINDOW_UNK27,   W218X_OV1_H_WINDOW_UNK27_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_ov1_v_window_fields[] = {
    { "START",  W218X_OV1_V_WINDOW_START,   W218X_OV1_V_WINDOW_START_SHIFT, NULL,   0 },
    { "UNK10",  W218X_OV1_V_WINDOW_UNK10,   W218X_OV1_V_WINDOW_UNK10_SHIFT, NULL,   0 },
    { "END",    W218X_OV1_V_WINDOW_END,     W218X_OV1_V_WINDOW_END_SHIFT,   NULL,   0 },
    { "UNK26",  W218X_OV1_V_WINDOW_UNK26,   W218X_OV1_V_WINDOW_UNK26_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_ov1_y_pitch_fields[] = {
    { "UNK0",   W218X_OV1_Y_PITCH_UNK0,     W218X_OV1_Y_PITCH_UNK0_SHIFT,   NULL,   0 },
    { "PITCH",  W218X_OV1_Y_PITCH_PITCH,    W218X_OV1_Y_PITCH_PITCH_SHIFT,  NULL,   0 },
    { "UNK12",  W218X_OV1_Y_PITCH_UNK12,    W218X_OV1_Y_PITCH_UNK12_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_u_pitch_fields[] = {
    { "UNK0",   W218X_OV1_U_PITCH_UNK0,     W218X_OV1_U_PITCH_UNK0_SHIFT,   NULL,   0 },
    { "PITCH",  W218X_OV1_U_PITCH_PITCH,    W218X_OV1_U_PITCH_PITCH_SHIFT,  NULL,   0 },
    { "UNK12",  W218X_OV1_U_PITCH_UNK12,    W218X_OV1_U_PITCH_UNK12_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_v_pitch_fields[] = {
    { "UNK0",   W218X_OV1_V_PITCH_UNK0,     W218X_OV1_V_PITCH_UNK0_SHIFT,   NULL,   0 },
    { "PITCH",  W218X_OV1_V_PITCH_PITCH,    W218X_OV1_V_PITCH_PITCH_SHIFT,  NULL,   0 },
    { "UNK12",  W218X_OV1_V_PITCH_UNK12,    W218X_OV1_V_PITCH_UNK12_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf0_y_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF0_Y_PNTR_UNK0,     W218X_OV1_BUF0_Y_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF0_Y_PNTR_PNTR,     W218X_OV1_BUF0_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF0_Y_PNTR_UNK24,    W218X_OV1_BUF0_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf0_u_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF0_U_PNTR_UNK0,     W218X_OV1_BUF0_U_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF0_U_PNTR_PNTR,     W218X_OV1_BUF0_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF0_U_PNTR_UNK24,    W218X_OV1_BUF0_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf0_v_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF0_V_PNTR_UNK0,     W218X_OV1_BUF0_V_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF0_V_PNTR_PNTR,     W218X_OV1_BUF0_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF0_V_PNTR_UNK24,    W218X_OV1_BUF0_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf1_y_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF1_Y_PNTR_UNK0,     W218X_OV1_BUF1_Y_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF1_Y_PNTR_PNTR,     W218X_OV1_BUF1_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF1_Y_PNTR_UNK24,    W218X_OV1_BUF1_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf1_u_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF1_U_PNTR_UNK0,     W218X_OV1_BUF1_U_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF1_U_PNTR_PNTR,     W218X_OV1_BUF1_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF1_U_PNTR_UNK24,    W218X_OV1_BUF1_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf1_v_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF1_V_PNTR_UNK0,     W218X_OV1_BUF1_V_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF1_V_PNTR_PNTR,     W218X_OV1_BUF1_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF1_V_PNTR_UNK24,    W218X_OV1_BUF1_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf2_y_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF2_Y_PNTR_UNK0,     W218X_OV1_BUF2_Y_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF2_Y_PNTR_PNTR,     W218X_OV1_BUF2_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF2_Y_PNTR_UNK24,    W218X_OV1_BUF2_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf2_u_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF2_U_PNTR_UNK0,     W218X_OV1_BUF2_U_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF2_U_PNTR_PNTR,     W218X_OV1_BUF2_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF2_U_PNTR_UNK24,    W218X_OV1_BUF2_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf2_v_pntr_fields[] = {
    { "UNK0",   W218X_OV1_BUF2_V_PNTR_UNK0,     W218X_OV1_BUF2_V_PNTR_UNK0_SHIFT,   NULL,   0 },
    { "PNTR",   W218X_OV1_BUF2_V_PNTR_PNTR,     W218X_OV1_BUF2_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_OV1_BUF2_V_PNTR_UNK24,    W218X_OV1_BUF2_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_ov1_buf_select_fields[] = {
    { "BUF",    W218X_OV1_BUF_SELECT_BUF,   W218X_OV1_BUF_SELECT_BUF_SHIFT,     NULL,   0 },
    { "UNK2",   W218X_OV1_BUF_SELECT_UNK2,  W218X_OV1_BUF_SELECT_UNK2_SHIFT,    NULL,   0 },
};

static const DebugRegValue w218x_ov1_db_buf_cntl_fields_db_buf_cntl_values[] = {
    { "CNTL",   W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_CNTL },
    { "WINDOW", W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_WINDOW },
    { "PITCH",  W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_PITCH },
    { "PNTR",   W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_PNTR },
    { "SOURCE", W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_SOURCE },
    { "ROTATE", W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_ROTATE },
    { "SCALE",  W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_SCALE },
    { "KEY",    W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_KEY },
    { "UPDATE", W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_UPDATE },
    { "BLEND",  W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_BLEND },
};

static const DebugRegField w218x_ov1_db_buf_cntl_fields[] = {
    { "EN_DB_BUF",          W218X_OV1_DB_BUF_CNTL_EN_DB_BUF,            W218X_OV1_DB_BUF_CNTL_EN_DB_BUF_SHIFT,          NULL,                                               0 },
    { "UPDATE_DB_BUF_DONE", W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE,   W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE_SHIFT, NULL,                                               0 },
    { "UNK2",               W218X_OV1_DB_BUF_CNTL_UNK2,                 W218X_OV1_DB_BUF_CNTL_UNK2_SHIFT,               NULL,                                               0 },
    { "DB_BUF_CNTL",        W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL,          W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_SHIFT,        w218x_ov1_db_buf_cntl_fields_db_buf_cntl_values,    ARRAY_SIZE(w218x_ov1_db_buf_cntl_fields_db_buf_cntl_values) },
    { "UNK14",              W218X_OV1_DB_BUF_CNTL_UNK14,                W218X_OV1_DB_BUF_CNTL_UNK14_SHIFT,              NULL,                                               0 },
};

static const DebugRegValue w218x_ov1_buf_source_fields_source_values[] = {
    { "VIP",    W218X_OV1_BUF_SOURCE_SOURCE_VIP },
    { "VP_WR",  W218X_OV1_BUF_SOURCE_SOURCE_VP_WR },
};

static const DebugRegField w218x_ov1_buf_source_fields[] = {
    { "HARDWARE_SELECT",    W218X_OV1_BUF_SOURCE_HARDWARE_SELECT,   W218X_OV1_BUF_SOURCE_HARDWARE_SELECT_SHIFT, NULL,                                       0 },
    { "UNK1",               W218X_OV1_BUF_SOURCE_UNK1,              W218X_OV1_BUF_SOURCE_UNK1_SHIFT,            NULL,                                       0 },
    { "UNK2",               W218X_OV1_BUF_SOURCE_UNK2,              W218X_OV1_BUF_SOURCE_UNK2_SHIFT,            NULL,                                       0 },
    { "SOURCE",             W218X_OV1_BUF_SOURCE_SOURCE,            W218X_OV1_BUF_SOURCE_SOURCE_SHIFT,          w218x_ov1_buf_source_fields_source_values,  ARRAY_SIZE(w218x_ov1_buf_source_fields_source_values) },
    { "UNK8",               W218X_OV1_BUF_SOURCE_UNK8,              W218X_OV1_BUF_SOURCE_UNK8_SHIFT,            NULL,                                       0 },
};

static const DebugRegField w218x_ov1_rotate_fields[] = {
    { "ROTATION",   W218X_OV1_ROTATE_ROTATION,  W218X_OV1_ROTATE_ROTATION_SHIFT,    NULL,   0 },
    { "FLIP",       W218X_OV1_ROTATE_FLIP,      W218X_OV1_ROTATE_FLIP_SHIFT,        NULL,   0 },
    { "UNK4",       W218X_OV1_ROTATE_UNK4,      W218X_OV1_ROTATE_UNK4_SHIFT,        NULL,   0 },
    { "UNK5",       W218X_OV1_ROTATE_UNK5,      W218X_OV1_ROTATE_UNK5_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_ov1_scale_cntl_fields[] = {
    { "SCALE_EN",           W218X_OV1_SCALE_CNTL_SCALE_EN,          W218X_OV1_SCALE_CNTL_SCALE_EN_SHIFT,            NULL,   0 },
    { "UNK1",               W218X_OV1_SCALE_CNTL_UNK1,              W218X_OV1_SCALE_CNTL_UNK1_SHIFT,                NULL,   0 },
    { "FILTER_HORZ",        W218X_OV1_SCALE_CNTL_FILTER_HORZ,       W218X_OV1_SCALE_CNTL_FILTER_HORZ_SHIFT,         NULL,   0 },
    { "UNK5",               W218X_OV1_SCALE_CNTL_UNK5,              W218X_OV1_SCALE_CNTL_UNK5_SHIFT,                NULL,   0 },
    { "FILTER_VERT",        W218X_OV1_SCALE_CNTL_FILTER_VERT,       W218X_OV1_SCALE_CNTL_FILTER_VERT_SHIFT,         NULL,   0 },
    { "UNK7",               W218X_OV1_SCALE_CNTL_UNK7,              W218X_OV1_SCALE_CNTL_UNK7_SHIFT,                NULL,   0 },
    { "ROTATE_PERF_MODE",   W218X_OV1_SCALE_CNTL_ROTATE_PERF_MODE,  W218X_OV1_SCALE_CNTL_ROTATE_PERF_MODE_SHIFT,    NULL,   0 },
    { "UNK9",               W218X_OV1_SCALE_CNTL_UNK9,              W218X_OV1_SCALE_CNTL_UNK9_SHIFT,                NULL,   0 },
};

static const DebugRegField w218x_ov1_h_step_fields[] = {
    { "STEP",   W218X_OV1_H_STEP_STEP,  W218X_OV1_H_STEP_STEP_SHIFT,    NULL,   0 },
    { "UNK15",  W218X_OV1_H_STEP_UNK15, W218X_OV1_H_STEP_UNK15_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_ov1_v_step_fields[] = {
    { "STEP",   W218X_OV1_V_STEP_STEP,  W218X_OV1_V_STEP_STEP_SHIFT,    NULL,   0 },
    { "UNK15",  W218X_OV1_V_STEP_UNK15, W218X_OV1_V_STEP_UNK15_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_ov1_src_width_fields[] = {
    { "SIZE",   W218X_OV1_SRC_WIDTH_SIZE,   W218X_OV1_SRC_WIDTH_SIZE_SHIFT,     NULL,   0 },
    { "UNK12",  W218X_OV1_SRC_WIDTH_UNK12,  W218X_OV1_SRC_WIDTH_UNK12_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_ov1_src_height_fields[] = {
    { "SIZE",   W218X_OV1_SRC_HEIGHT_SIZE,  W218X_OV1_SRC_HEIGHT_SIZE_SHIFT,    NULL,   0 },
    { "UNK12",  W218X_OV1_SRC_HEIGHT_UNK12, W218X_OV1_SRC_HEIGHT_UNK12_SHIFT,   NULL,   0 },
};

static const DebugRegValue w218x_ov1_blend_cntl_fields_mode_values[] = {
    { "ALPHA",  W218X_OV1_BLEND_CNTL_MODE_ALPHA },
    { "AND",    W218X_OV1_BLEND_CNTL_MODE_AND },
    { "OR",     W218X_OV1_BLEND_CNTL_MODE_OR },
    { "INVERT", W218X_OV1_BLEND_CNTL_MODE_INVERT },
};

static const DebugRegField w218x_ov1_blend_cntl_fields[] = {
    { "BLEND_EN",           W218X_OV1_BLEND_CNTL_BLEND_EN,          W218X_OV1_BLEND_CNTL_BLEND_EN_SHIFT,        NULL,                                       0 },
    { "OPAQUE",             W218X_OV1_BLEND_CNTL_OPAQUE,            W218X_OV1_BLEND_CNTL_OPAQUE_SHIFT,          NULL,                                       0 },
    { "GRAPHIC_QUARTER",    W218X_OV1_BLEND_CNTL_GRAPHIC_QUARTER,   W218X_OV1_BLEND_CNTL_GRAPHIC_QUARTER_SHIFT, NULL,                                       0 },
    { "OV1_QUARTER",        W218X_OV1_BLEND_CNTL_OV1_QUARTER,       W218X_OV1_BLEND_CNTL_OV1_QUARTER_SHIFT,     NULL,                                       0 },
    { "UNK4",               W218X_OV1_BLEND_CNTL_UNK4,              W218X_OV1_BLEND_CNTL_UNK4_SHIFT,            NULL,                                       0 },
    { "MODE",               W218X_OV1_BLEND_CNTL_MODE,              W218X_OV1_BLEND_CNTL_MODE_SHIFT,            w218x_ov1_blend_cntl_fields_mode_values,    ARRAY_SIZE(w218x_ov1_blend_cntl_fields_mode_values) },
    { "UNK10",              W218X_OV1_BLEND_CNTL_UNK10,             W218X_OV1_BLEND_CNTL_UNK10_SHIFT,           NULL,                                       0 },
};

static const DebugRegField w218x_ov1_graphic_key_fields[] = {
    { "VALUE",  W218X_OV1_GRAPHIC_KEY_VALUE,    W218X_OV1_GRAPHIC_KEY_VALUE_SHIFT,  NULL,   0 },
    { "MASK",   W218X_OV1_GRAPHIC_KEY_MASK,     W218X_OV1_GRAPHIC_KEY_MASK_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_ov1_video_key_fields[] = {
    { "VALUE",  W218X_OV1_VIDEO_KEY_VALUE,  W218X_OV1_VIDEO_KEY_VALUE_SHIFT,    NULL,   0 },
    { "MASK",   W218X_OV1_VIDEO_KEY_MASK,   W218X_OV1_VIDEO_KEY_MASK_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_mmreg_67c_fields[] = {
    { "UNK0",   W218X_MMREG_67C_UNK0,   W218X_MMREG_67C_UNK0_SHIFT, NULL,   0 },
    { "UNK1",   W218X_MMREG_67C_UNK1,   W218X_MMREG_67C_UNK1_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_cli_offset_fields[] = {
    { "CLI_OFFSET",     W218X_CLI_OFFSET_CLI_OFFSET,    W218X_CLI_OFFSET_CLI_OFFSET_SHIFT,  NULL,   0 },
    { "UNK24",          W218X_CLI_OFFSET_UNK24,         W218X_CLI_OFFSET_UNK24_SHIFT,       NULL,   0 },
    { "TRIGGER_CLI",    W218X_CLI_OFFSET_TRIGGER_CLI,   W218X_CLI_OFFSET_TRIGGER_CLI_SHIFT, NULL,   0 },
    { "UNK26",          W218X_CLI_OFFSET_UNK26,         W218X_CLI_OFFSET_UNK26_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_cli_command_length_fields[] = {
    { "COMMAND_LENGTH", W218X_CLI_COMMAND_LENGTH_COMMAND_LENGTH,    W218X_CLI_COMMAND_LENGTH_COMMAND_LENGTH_SHIFT,  NULL,   0 },
    { "UNK18",          W218X_CLI_COMMAND_LENGTH_UNK18,             W218X_CLI_COMMAND_LENGTH_UNK18_SHIFT,           NULL,   0 },
    { "UNK22",          W218X_CLI_COMMAND_LENGTH_UNK22,             W218X_CLI_COMMAND_LENGTH_UNK22_SHIFT,           NULL,   0 },
    { "UNK23",          W218X_CLI_COMMAND_LENGTH_UNK23,             W218X_CLI_COMMAND_LENGTH_UNK23_SHIFT,           NULL,   0 },
    { "UNK29",          W218X_CLI_COMMAND_LENGTH_UNK29,             W218X_CLI_COMMAND_LENGTH_UNK29_SHIFT,           NULL,   0 },
    { "UNK30",          W218X_CLI_COMMAND_LENGTH_UNK30,             W218X_CLI_COMMAND_LENGTH_UNK30_SHIFT,           NULL,   0 },
    { "UNK31",          W218X_CLI_COMMAND_LENGTH_UNK31,             W218X_CLI_COMMAND_LENGTH_UNK31_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_cli_data_length_fields[] = {
    { "DATA_LENGTH",    W218X_CLI_DATA_LENGTH_DATA_LENGTH,  W218X_CLI_DATA_LENGTH_DATA_LENGTH_SHIFT,    NULL,   0 },
    { "UNK18",          W218X_CLI_DATA_LENGTH_UNK18,        W218X_CLI_DATA_LENGTH_UNK18_SHIFT,          NULL,   0 },
    { "UNK22",          W218X_CLI_DATA_LENGTH_UNK22,        W218X_CLI_DATA_LENGTH_UNK22_SHIFT,          NULL,   0 },
    { "UNK23",          W218X_CLI_DATA_LENGTH_UNK23,        W218X_CLI_DATA_LENGTH_UNK23_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_cli_cntl_fields[] = {
    { "EN_CLI",         W218X_CLI_CNTL_EN_CLI,          W218X_CLI_CNTL_EN_CLI_SHIFT,            NULL,   0 },
    { "CLI_DEBUG",      W218X_CLI_CNTL_CLI_DEBUG,       W218X_CLI_CNTL_CLI_DEBUG_SHIFT,         NULL,   0 },
    { "RESET_CLI",      W218X_CLI_CNTL_RESET_CLI,       W218X_CLI_CNTL_RESET_CLI_SHIFT,         NULL,   0 },
    { "CSB_CNTL",       W218X_CLI_CNTL_CSB_CNTL,        W218X_CLI_CNTL_CSB_CNTL_SHIFT,          NULL,   0 },
    { "CCLK_POL",       W218X_CLI_CNTL_CCLK_POL,        W218X_CLI_CNTL_CCLK_POL_SHIFT,          NULL,   0 },
    { "CCLK_CLK_OPT",   W218X_CLI_CNTL_CCLK_CLK_OPT,    W218X_CLI_CNTL_CCLK_CLK_OPT_SHIFT,      NULL,   0 },
    { "RESET_PRIORITY", W218X_CLI_CNTL_RESET_PRIORITY,  W218X_CLI_CNTL_RESET_PRIORITY_SHIFT,    NULL,   0 },
    { "UNK8",           W218X_CLI_CNTL_UNK8,            W218X_CLI_CNTL_UNK8_SHIFT,              NULL,   0 },
    { "UNK9",           W218X_CLI_CNTL_UNK9,            W218X_CLI_CNTL_UNK9_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_cli_io_cntl1_fields[] = {
    { "CCLK_OE",    W218X_CLI_IO_CNTL1_CCLK_OE,     W218X_CLI_IO_CNTL1_CCLK_OE_SHIFT,   NULL,   0 },
    { "CCLK_PD",    W218X_CLI_IO_CNTL1_CCLK_PD,     W218X_CLI_IO_CNTL1_CCLK_PD_SHIFT,   NULL,   0 },
    { "CCLK_SRP",   W218X_CLI_IO_CNTL1_CCLK_SRP,    W218X_CLI_IO_CNTL1_CCLK_SRP_SHIFT,  NULL,   0 },
    { "CCLK_SRN",   W218X_CLI_IO_CNTL1_CCLK_SRN,    W218X_CLI_IO_CNTL1_CCLK_SRN_SHIFT,  NULL,   0 },
    { "CCLK_SP",    W218X_CLI_IO_CNTL1_CCLK_SP,     W218X_CLI_IO_CNTL1_CCLK_SP_SHIFT,   NULL,   0 },
    { "CCLK_SN",    W218X_CLI_IO_CNTL1_CCLK_SN,     W218X_CLI_IO_CNTL1_CCLK_SN_SHIFT,   NULL,   0 },
    { "UNK12",      W218X_CLI_IO_CNTL1_UNK12,       W218X_CLI_IO_CNTL1_UNK12_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_cli_io_cntl2_fields[] = {
    { "CMD_OE",         W218X_CLI_IO_CNTL2_CMD_OE,      W218X_CLI_IO_CNTL2_CMD_OE_SHIFT,        NULL,   0 },
    { "CMD_PD",         W218X_CLI_IO_CNTL2_CMD_PD,      W218X_CLI_IO_CNTL2_CMD_PD_SHIFT,        NULL,   0 },
    { "DOUT_OE",        W218X_CLI_IO_CNTL2_DOUT_OE,     W218X_CLI_IO_CNTL2_DOUT_OE_SHIFT,       NULL,   0 },
    { "DOUT_PD",        W218X_CLI_IO_CNTL2_DOUT_PD,     W218X_CLI_IO_CNTL2_DOUT_PD_SHIFT,       NULL,   0 },
    { "CSB_OE",         W218X_CLI_IO_CNTL2_CSB_OE,      W218X_CLI_IO_CNTL2_CSB_OE_SHIFT,        NULL,   0 },
    { "CSB_PD",         W218X_CLI_IO_CNTL2_CSB_PD,      W218X_CLI_IO_CNTL2_CSB_PD_SHIFT,        NULL,   0 },
    { "CSB2_OE",        W218X_CLI_IO_CNTL2_CSB2_OE,     W218X_CLI_IO_CNTL2_CSB2_OE_SHIFT,       NULL,   0 },
    { "CSB2_PD",        W218X_CLI_IO_CNTL2_CSB2_PD,     W218X_CLI_IO_CNTL2_CSB2_PD_SHIFT,       NULL,   0 },
    { "RST_OE",         W218X_CLI_IO_CNTL2_RST_OE,      W218X_CLI_IO_CNTL2_RST_OE_SHIFT,        NULL,   0 },
    { "RST_PD",         W218X_CLI_IO_CNTL2_RST_PD,      W218X_CLI_IO_CNTL2_RST_PD_SHIFT,        NULL,   0 },
    { "GEN_CLI_SRP",    W218X_CLI_IO_CNTL2_GEN_CLI_SRP, W218X_CLI_IO_CNTL2_GEN_CLI_SRP_SHIFT,   NULL,   0 },
    { "GEN_CLI_SRN",    W218X_CLI_IO_CNTL2_GEN_CLI_SRN, W218X_CLI_IO_CNTL2_GEN_CLI_SRN_SHIFT,   NULL,   0 },
    { "GEN_CLI_SP",     W218X_CLI_IO_CNTL2_GEN_CLI_SP,  W218X_CLI_IO_CNTL2_GEN_CLI_SP_SHIFT,    NULL,   0 },
    { "GEN_CLI_SN",     W218X_CLI_IO_CNTL2_GEN_CLI_SN,  W218X_CLI_IO_CNTL2_GEN_CLI_SN_SHIFT,    NULL,   0 },
    { "UNK20",          W218X_CLI_IO_CNTL2_UNK20,       W218X_CLI_IO_CNTL2_UNK20_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_pwm_cntl_fields[] = {
    { "PWM_REF_DIV",    W218X_PWM_CNTL_PWM_REF_DIV,     W218X_PWM_CNTL_PWM_REF_DIV_SHIFT,   NULL,   0 },
    { "PWM_DUTY_CNTL",  W218X_PWM_CNTL_PWM_DUTY_CNTL,   W218X_PWM_CNTL_PWM_DUTY_CNTL_SHIFT, NULL,   0 },
    { "EN_PWM",         W218X_PWM_CNTL_EN_PWM,          W218X_PWM_CNTL_EN_PWM_SHIFT,        NULL,   0 },
    { "UNK25",          W218X_PWM_CNTL_UNK25,           W218X_PWM_CNTL_UNK25_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_mmreg_774_fields[] = {
    { "UNK0",   W218X_MMREG_774_UNK0,   W218X_MMREG_774_UNK0_SHIFT,     NULL,   0 },
    { "UNK17",  W218X_MMREG_774_UNK17,  W218X_MMREG_774_UNK17_SHIFT,    NULL,   0 },
    { "UNK18",  W218X_MMREG_774_UNK18,  W218X_MMREG_774_UNK18_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cli_port_cntl_fields[] = {
    { "LCD_TYPE",                   W218X_CLI_PORT_CNTL_LCD_TYPE,                   W218X_CLI_PORT_CNTL_LCD_TYPE_SHIFT,                     NULL,   0 },
    { "LCD_BUS_WIDTH",              W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH,              W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT,                NULL,   0 },
    { "RGB565_TO_RGB444",           W218X_CLI_PORT_CNTL_RGB565_TO_RGB444,           W218X_CLI_PORT_CNTL_RGB565_TO_RGB444_SHIFT,             NULL,   0 },
    { "UNK5",                       W218X_CLI_PORT_CNTL_UNK5,                       W218X_CLI_PORT_CNTL_UNK5_SHIFT,                         NULL,   0 },
    { "SWAP_WE_WITH_CSB",           W218X_CLI_PORT_CNTL_SWAP_WE_WITH_CSB,           W218X_CLI_PORT_CNTL_SWAP_WE_WITH_CSB_SHIFT,             NULL,   0 },
    { "UNK7",                       W218X_CLI_PORT_CNTL_UNK7,                       W218X_CLI_PORT_CNTL_UNK7_SHIFT,                         NULL,   0 },
    { "UNK8",                       W218X_CLI_PORT_CNTL_UNK8,                       W218X_CLI_PORT_CNTL_UNK8_SHIFT,                         NULL,   0 },
    { "REDBLUE_SWAP",               W218X_CLI_PORT_CNTL_REDBLUE_SWAP,               W218X_CLI_PORT_CNTL_REDBLUE_SWAP_SHIFT,                 NULL,   0 },
    { "COLOR_MSB_LSB_FLIP",         W218X_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP,         W218X_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP_SHIFT,           NULL,   0 },
    { "RGB_FORMAT",                 W218X_CLI_PORT_CNTL_RGB_FORMAT,                 W218X_CLI_PORT_CNTL_RGB_FORMAT_SHIFT,                   NULL,   0 },
    { "COMMAND_IMAGE_PHASE_INVERT", W218X_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT, W218X_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT_SHIFT,   NULL,   0 },
    { "CHIP_SELECT_INVERT",         W218X_CLI_PORT_CNTL_CHIP_SELECT_INVERT,         W218X_CLI_PORT_CNTL_CHIP_SELECT_INVERT_SHIFT,           NULL,   0 },
    { "WRITE_ENABLE_INVERT",        W218X_CLI_PORT_CNTL_WRITE_ENABLE_INVERT,        W218X_CLI_PORT_CNTL_WRITE_ENABLE_INVERT_SHIFT,          NULL,   0 },
    { "UNK17",                      W218X_CLI_PORT_CNTL_UNK17,                      W218X_CLI_PORT_CNTL_UNK17_SHIFT,                        NULL,   0 },
    { "SOFTWARE_PACK_DATA",         W218X_CLI_PORT_CNTL_SOFTWARE_PACK_DATA,         W218X_CLI_PORT_CNTL_SOFTWARE_PACK_DATA_SHIFT,           NULL,   0 },
    { "UNK19",                      W218X_CLI_PORT_CNTL_UNK19,                      W218X_CLI_PORT_CNTL_UNK19_SHIFT,                        NULL,   0 },
    { "LATE_CHIP_SELECT",           W218X_CLI_PORT_CNTL_LATE_CHIP_SELECT,           W218X_CLI_PORT_CNTL_LATE_CHIP_SELECT_SHIFT,             NULL,   0 },
    { "UNK25",                      W218X_CLI_PORT_CNTL_UNK25,                      W218X_CLI_PORT_CNTL_UNK25_SHIFT,                        NULL,   0 },
    { "LCDD16_LOW",                 W218X_CLI_PORT_CNTL_LCDD16_LOW,                 W218X_CLI_PORT_CNTL_LCDD16_LOW_SHIFT,                   NULL,   0 },
    { "VIP_TRIGGER",                W218X_CLI_PORT_CNTL_VIP_TRIGGER,                W218X_CLI_PORT_CNTL_VIP_TRIGGER_SHIFT,                  NULL,   0 },
    { "COMMAND_SWAP_MODE2",         W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE2,         W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE2_SHIFT,           NULL,   0 },
    { "DATA_SWAP_MODE2",            W218X_CLI_PORT_CNTL_DATA_SWAP_MODE2,            W218X_CLI_PORT_CNTL_DATA_SWAP_MODE2_SHIFT,              NULL,   0 },
    { "COMMAND_SWAP_MODE1",         W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE1,         W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE1_SHIFT,           NULL,   0 },
    { "DATA_SWAP_MODE1",            W218X_CLI_PORT_CNTL_DATA_SWAP_MODE1,            W218X_CLI_PORT_CNTL_DATA_SWAP_MODE1_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_cli_signal_adjust_fields[] = {
    { "PHASE_SETUP",    W218X_CLI_SIGNAL_ADJUST_PHASE_SETUP,    W218X_CLI_SIGNAL_ADJUST_PHASE_SETUP_SHIFT,  NULL,   0 },
    { "CS_HIGH",        W218X_CLI_SIGNAL_ADJUST_CS_HIGH,        W218X_CLI_SIGNAL_ADJUST_CS_HIGH_SHIFT,      NULL,   0 },
    { "CS_SETUP",       W218X_CLI_SIGNAL_ADJUST_CS_SETUP,       W218X_CLI_SIGNAL_ADJUST_CS_SETUP_SHIFT,     NULL,   0 },
    { "CS_HOLD",        W218X_CLI_SIGNAL_ADJUST_CS_HOLD,        W218X_CLI_SIGNAL_ADJUST_CS_HOLD_SHIFT,      NULL,   0 },
    { "WRITE_LOW",      W218X_CLI_SIGNAL_ADJUST_WRITE_LOW,      W218X_CLI_SIGNAL_ADJUST_WRITE_LOW_SHIFT,    NULL,   0 },
    { "WRITE_HIGH",     W218X_CLI_SIGNAL_ADJUST_WRITE_HIGH,     W218X_CLI_SIGNAL_ADJUST_WRITE_HIGH_SHIFT,   NULL,   0 },
    { "DATA_DELAY",     W218X_CLI_SIGNAL_ADJUST_DATA_DELAY,     W218X_CLI_SIGNAL_ADJUST_DATA_DELAY_SHIFT,   NULL,   0 },
    { "UNK17",          W218X_CLI_SIGNAL_ADJUST_UNK17,          W218X_CLI_SIGNAL_ADJUST_UNK17_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_cli_data_offset_fields[] = {
    { "DATA_OFFSET",    W218X_CLI_DATA_OFFSET_DATA_OFFSET,  W218X_CLI_DATA_OFFSET_DATA_OFFSET_SHIFT,    NULL,   0 },
    { "UNK24",          W218X_CLI_DATA_OFFSET_UNK24,        W218X_CLI_DATA_OFFSET_UNK24_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_cli_vip_offset_fields[] = {
    { "VIP_OFFSET", W218X_CLI_VIP_OFFSET_VIP_OFFSET,    W218X_CLI_VIP_OFFSET_VIP_OFFSET_SHIFT,  NULL,   0 },
    { "UNK24",      W218X_CLI_VIP_OFFSET_UNK24,         W218X_CLI_VIP_OFFSET_UNK24_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_pwm_cntl2_fields[] = {
    { "PWM_REF_DIV",    W218X_PWM_CNTL2_PWM_REF_DIV,    W218X_PWM_CNTL2_PWM_REF_DIV_SHIFT,      NULL,   0 },
    { "PWM_DUTY_CNTL",  W218X_PWM_CNTL2_PWM_DUTY_CNTL,  W218X_PWM_CNTL2_PWM_DUTY_CNTL_SHIFT,    NULL,   0 },
    { "EN_PWM",         W218X_PWM_CNTL2_EN_PWM,         W218X_PWM_CNTL2_EN_PWM_SHIFT,           NULL,   0 },
    { "UNK25",          W218X_PWM_CNTL2_UNK25,          W218X_PWM_CNTL2_UNK25_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_pwm_cntl3_fields[] = {
    { "PWM_REF_DIV",    W218X_PWM_CNTL3_PWM_REF_DIV,    W218X_PWM_CNTL3_PWM_REF_DIV_SHIFT,      NULL,   0 },
    { "PWM_DUTY_CNTL",  W218X_PWM_CNTL3_PWM_DUTY_CNTL,  W218X_PWM_CNTL3_PWM_DUTY_CNTL_SHIFT,    NULL,   0 },
    { "EN_PWM",         W218X_PWM_CNTL3_EN_PWM,         W218X_PWM_CNTL3_EN_PWM_SHIFT,           NULL,   0 },
    { "UNK25",          W218X_PWM_CNTL3_UNK25,          W218X_PWM_CNTL3_UNK25_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_pwm_cntl4_fields[] = {
    { "PWM_REF_DIV",    W218X_PWM_CNTL4_PWM_REF_DIV,    W218X_PWM_CNTL4_PWM_REF_DIV_SHIFT,      NULL,   0 },
    { "PWM_DUTY_CNTL",  W218X_PWM_CNTL4_PWM_DUTY_CNTL,  W218X_PWM_CNTL4_PWM_DUTY_CNTL_SHIFT,    NULL,   0 },
    { "EN_PWM",         W218X_PWM_CNTL4_EN_PWM,         W218X_PWM_CNTL4_EN_PWM_SHIFT,           NULL,   0 },
    { "UNK25",          W218X_PWM_CNTL4_UNK25,          W218X_PWM_CNTL4_UNK25_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_pwm_period_hi_fields[] = {
    { "PWM1_PERIOD_HI", W218X_PWM_PERIOD_HI_PWM1_PERIOD_HI, W218X_PWM_PERIOD_HI_PWM1_PERIOD_HI_SHIFT,   NULL,   0 },
    { "PWM2_PERIOD_HI", W218X_PWM_PERIOD_HI_PWM2_PERIOD_HI, W218X_PWM_PERIOD_HI_PWM2_PERIOD_HI_SHIFT,   NULL,   0 },
    { "PWM3_PERIOD_HI", W218X_PWM_PERIOD_HI_PWM3_PERIOD_HI, W218X_PWM_PERIOD_HI_PWM3_PERIOD_HI_SHIFT,   NULL,   0 },
    { "PWM4_PERIOD_HI", W218X_PWM_PERIOD_HI_PWM4_PERIOD_HI, W218X_PWM_PERIOD_HI_PWM4_PERIOD_HI_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_tft_cli_frame_start_fields[] = {
    { "START",  W218X_TFT_CLI_FRAME_START_START,    W218X_TFT_CLI_FRAME_START_START_SHIFT,  NULL,   0 },
    { "UNK1",   W218X_TFT_CLI_FRAME_START_UNK1,     W218X_TFT_CLI_FRAME_START_UNK1_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_cli_cmd_prefix_fields[] = {
    { "COUNT",  W218X_CLI_CMD_PREFIX_COUNT,     W218X_CLI_CMD_PREFIX_COUNT_SHIFT,   NULL,   0 },
    { "UNK18",  W218X_CLI_CMD_PREFIX_UNK18,     W218X_CLI_CMD_PREFIX_UNK18_SHIFT,   NULL,   0 },
    { "ENABLE", W218X_CLI_CMD_PREFIX_ENABLE,    W218X_CLI_CMD_PREFIX_ENABLE_SHIFT,  NULL,   0 },
};

static const DebugRegValue w218x_tft_cli_cntl_fields_chip_select_values[] = {
    { "LCDD17", W218X_TFT_CLI_CNTL_CHIP_SELECT_LCDD17 },
    { "DCLK",   W218X_TFT_CLI_CNTL_CHIP_SELECT_DCLK },
    { "SS",     W218X_TFT_CLI_CNTL_CHIP_SELECT_SS },
    { "GCLK",   W218X_TFT_CLI_CNTL_CHIP_SELECT_GCLK },
};

static const DebugRegField w218x_tft_cli_cntl_fields[] = {
    { "STREAM_EN",      W218X_TFT_CLI_CNTL_STREAM_EN,   W218X_TFT_CLI_CNTL_STREAM_EN_SHIFT,     NULL,                                           0 },
    { "CLOCK_MODE",     W218X_TFT_CLI_CNTL_CLOCK_MODE,  W218X_TFT_CLI_CNTL_CLOCK_MODE_SHIFT,    NULL,                                           0 },
    { "CHIP_SELECT",    W218X_TFT_CLI_CNTL_CHIP_SELECT, W218X_TFT_CLI_CNTL_CHIP_SELECT_SHIFT,   w218x_tft_cli_cntl_fields_chip_select_values,   ARRAY_SIZE(w218x_tft_cli_cntl_fields_chip_select_values) },
    { "UNK6",           W218X_TFT_CLI_CNTL_UNK6,        W218X_TFT_CLI_CNTL_UNK6_SHIFT,          NULL,                                           0 },
    { "NATIVE_666",     W218X_TFT_CLI_CNTL_NATIVE_666,  W218X_TFT_CLI_CNTL_NATIVE_666_SHIFT,    NULL,                                           0 },
    { "UNK9",           W218X_TFT_CLI_CNTL_UNK9,        W218X_TFT_CLI_CNTL_UNK9_SHIFT,          NULL,                                           0 },
    { "UNK10",          W218X_TFT_CLI_CNTL_UNK10,       W218X_TFT_CLI_CNTL_UNK10_SHIFT,         NULL,                                           0 },
    { "UNK11",          W218X_TFT_CLI_CNTL_UNK11,       W218X_TFT_CLI_CNTL_UNK11_SHIFT,         NULL,                                           0 },
    { "UNK23",          W218X_TFT_CLI_CNTL_UNK23,       W218X_TFT_CLI_CNTL_UNK23_SHIFT,         NULL,                                           0 },
};

static const DebugRegValue w218x_tft_cli_port_cntl_fields_lcd_bus_width_values[] = {
    { "8BIT",   W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_8BIT },
    { "16BIT",  W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_16BIT },
};

static const DebugRegField w218x_tft_cli_port_cntl_fields[] = {
    { "LCD_TYPE",                   W218X_TFT_CLI_PORT_CNTL_LCD_TYPE,                   W218X_TFT_CLI_PORT_CNTL_LCD_TYPE_SHIFT,                     NULL,                                                   0 },
    { "LCD_BUS_WIDTH",              W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH,              W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT,                w218x_tft_cli_port_cntl_fields_lcd_bus_width_values,    ARRAY_SIZE(w218x_tft_cli_port_cntl_fields_lcd_bus_width_values) },
    { "RGB565_TO_RGB444",           W218X_TFT_CLI_PORT_CNTL_RGB565_TO_RGB444,           W218X_TFT_CLI_PORT_CNTL_RGB565_TO_RGB444_SHIFT,             NULL,                                                   0 },
    { "UNK5",                       W218X_TFT_CLI_PORT_CNTL_UNK5,                       W218X_TFT_CLI_PORT_CNTL_UNK5_SHIFT,                         NULL,                                                   0 },
    { "SWAP_WE_WITH_CSB",           W218X_TFT_CLI_PORT_CNTL_SWAP_WE_WITH_CSB,           W218X_TFT_CLI_PORT_CNTL_SWAP_WE_WITH_CSB_SHIFT,             NULL,                                                   0 },
    { "UNK7",                       W218X_TFT_CLI_PORT_CNTL_UNK7,                       W218X_TFT_CLI_PORT_CNTL_UNK7_SHIFT,                         NULL,                                                   0 },
    { "UNK8",                       W218X_TFT_CLI_PORT_CNTL_UNK8,                       W218X_TFT_CLI_PORT_CNTL_UNK8_SHIFT,                         NULL,                                                   0 },
    { "REDBLUE_SWAP",               W218X_TFT_CLI_PORT_CNTL_REDBLUE_SWAP,               W218X_TFT_CLI_PORT_CNTL_REDBLUE_SWAP_SHIFT,                 NULL,                                                   0 },
    { "COLOR_MSB_LSB_FLIP",         W218X_TFT_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP,         W218X_TFT_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP_SHIFT,           NULL,                                                   0 },
    { "RGB_FORMAT",                 W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT,                 W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT_SHIFT,                   NULL,                                                   0 },
    { "COMMAND_IMAGE_PHASE_INVERT", W218X_TFT_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT, W218X_TFT_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT_SHIFT,   NULL,                                                   0 },
    { "CHIP_SELECT_INVERT",         W218X_TFT_CLI_PORT_CNTL_CHIP_SELECT_INVERT,         W218X_TFT_CLI_PORT_CNTL_CHIP_SELECT_INVERT_SHIFT,           NULL,                                                   0 },
    { "WRITE_ENABLE_INVERT",        W218X_TFT_CLI_PORT_CNTL_WRITE_ENABLE_INVERT,        W218X_TFT_CLI_PORT_CNTL_WRITE_ENABLE_INVERT_SHIFT,          NULL,                                                   0 },
    { "UNK17",                      W218X_TFT_CLI_PORT_CNTL_UNK17,                      W218X_TFT_CLI_PORT_CNTL_UNK17_SHIFT,                        NULL,                                                   0 },
    { "SOFTWARE_PACK_DATA",         W218X_TFT_CLI_PORT_CNTL_SOFTWARE_PACK_DATA,         W218X_TFT_CLI_PORT_CNTL_SOFTWARE_PACK_DATA_SHIFT,           NULL,                                                   0 },
    { "UNK19",                      W218X_TFT_CLI_PORT_CNTL_UNK19,                      W218X_TFT_CLI_PORT_CNTL_UNK19_SHIFT,                        NULL,                                                   0 },
    { "LATE_CHIP_SELECT",           W218X_TFT_CLI_PORT_CNTL_LATE_CHIP_SELECT,           W218X_TFT_CLI_PORT_CNTL_LATE_CHIP_SELECT_SHIFT,             NULL,                                                   0 },
    { "UNK25",                      W218X_TFT_CLI_PORT_CNTL_UNK25,                      W218X_TFT_CLI_PORT_CNTL_UNK25_SHIFT,                        NULL,                                                   0 },
    { "LCDD16_LOW",                 W218X_TFT_CLI_PORT_CNTL_LCDD16_LOW,                 W218X_TFT_CLI_PORT_CNTL_LCDD16_LOW_SHIFT,                   NULL,                                                   0 },
    { "UNK27",                      W218X_TFT_CLI_PORT_CNTL_UNK27,                      W218X_TFT_CLI_PORT_CNTL_UNK27_SHIFT,                        NULL,                                                   0 },
    { "COMMAND_SWAP_MODE2",         W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE2,         W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE2_SHIFT,           NULL,                                                   0 },
    { "DATA_SWAP_MODE2",            W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE2,            W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE2_SHIFT,              NULL,                                                   0 },
    { "COMMAND_SWAP_MODE1",         W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE1,         W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE1_SHIFT,           NULL,                                                   0 },
    { "DATA_SWAP_MODE1",            W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE1,            W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE1_SHIFT,              NULL,                                                   0 },
};

static const DebugRegField w218x_tft_cli_signal_adjust_fields[] = {
    { "PHASE_SETUP",    W218X_TFT_CLI_SIGNAL_ADJUST_PHASE_SETUP,    W218X_TFT_CLI_SIGNAL_ADJUST_PHASE_SETUP_SHIFT,  NULL,   0 },
    { "CS_HIGH",        W218X_TFT_CLI_SIGNAL_ADJUST_CS_HIGH,        W218X_TFT_CLI_SIGNAL_ADJUST_CS_HIGH_SHIFT,      NULL,   0 },
    { "CS_SETUP",       W218X_TFT_CLI_SIGNAL_ADJUST_CS_SETUP,       W218X_TFT_CLI_SIGNAL_ADJUST_CS_SETUP_SHIFT,     NULL,   0 },
    { "CS_HOLD",        W218X_TFT_CLI_SIGNAL_ADJUST_CS_HOLD,        W218X_TFT_CLI_SIGNAL_ADJUST_CS_HOLD_SHIFT,      NULL,   0 },
    { "WRITE_LOW",      W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_LOW,      W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_LOW_SHIFT,    NULL,   0 },
    { "WRITE_HIGH",     W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_HIGH,     W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_HIGH_SHIFT,   NULL,   0 },
    { "DATA_DELAY",     W218X_TFT_CLI_SIGNAL_ADJUST_DATA_DELAY,     W218X_TFT_CLI_SIGNAL_ADJUST_DATA_DELAY_SHIFT,   NULL,   0 },
    { "UNK17",          W218X_TFT_CLI_SIGNAL_ADJUST_UNK17,          W218X_TFT_CLI_SIGNAL_ADJUST_UNK17_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_mmreg_7b0_fields[] = {
    { "UNK0",   W218X_MMREG_7B0_UNK0,   W218X_MMREG_7B0_UNK0_SHIFT,     NULL,   0 },
    { "UNK17",  W218X_MMREG_7B0_UNK17,  W218X_MMREG_7B0_UNK17_SHIFT,    NULL,   0 },
    { "UNK18",  W218X_MMREG_7B0_UNK18,  W218X_MMREG_7B0_UNK18_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cli_cmd_prefix_data0_fields[] = {
    { "DATA",   W218X_CLI_CMD_PREFIX_DATA0_DATA,    W218X_CLI_CMD_PREFIX_DATA0_DATA_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cli_cmd_prefix_data1_fields[] = {
    { "DATA",   W218X_CLI_CMD_PREFIX_DATA1_DATA,    W218X_CLI_CMD_PREFIX_DATA1_DATA_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cli_cmd_prefix_type_fields[] = {
    { "UNK0",       W218X_CLI_CMD_PREFIX_TYPE_UNK0,         W218X_CLI_CMD_PREFIX_TYPE_UNK0_SHIFT,       NULL,   0 },
    { "UNK2",       W218X_CLI_CMD_PREFIX_TYPE_UNK2,         W218X_CLI_CMD_PREFIX_TYPE_UNK2_SHIFT,       NULL,   0 },
    { "DATA_ITEM",  W218X_CLI_CMD_PREFIX_TYPE_DATA_ITEM,    W218X_CLI_CMD_PREFIX_TYPE_DATA_ITEM_SHIFT,  NULL,   0 },
    { "UNK12",      W218X_CLI_CMD_PREFIX_TYPE_UNK12,        W218X_CLI_CMD_PREFIX_TYPE_UNK12_SHIFT,      NULL,   0 },
    { "UNK20",      W218X_CLI_CMD_PREFIX_TYPE_UNK20,        W218X_CLI_CMD_PREFIX_TYPE_UNK20_SHIFT,      NULL,   0 },
};

static const DebugRegValue w218x_clibyp_fields_clibyp_sec_pin_values[] = {
    { "AD2",    W218X_CLIBYP_CLIBYP_SEC_PIN_AD2 },
    { "MR",     W218X_CLIBYP_CLIBYP_SEC_PIN_MR },
};

static const DebugRegField w218x_clibyp_fields[] = {
    { "CLIBYP_ENABLE",          W218X_CLIBYP_CLIBYP_ENABLE,             W218X_CLIBYP_CLIBYP_ENABLE_SHIFT,           NULL,                                       0 },
    { "CLIBYP_PIN",             W218X_CLIBYP_CLIBYP_PIN,                W218X_CLIBYP_CLIBYP_PIN_SHIFT,              NULL,                                       0 },
    { "CLIBYP_PIN_POL",         W218X_CLIBYP_CLIBYP_PIN_POL,            W218X_CLIBYP_CLIBYP_PIN_POL_SHIFT,          NULL,                                       0 },
    { "CLIBYP_CLI_PORT_SELECT", W218X_CLIBYP_CLIBYP_CLI_PORT_SELECT,    W218X_CLIBYP_CLIBYP_CLI_PORT_SELECT_SHIFT,  NULL,                                       0 },
    { "CLIBYP_DATA_BYTE_SWAP",  W218X_CLIBYP_CLIBYP_DATA_BYTE_SWAP,     W218X_CLIBYP_CLIBYP_DATA_BYTE_SWAP_SHIFT,   NULL,                                       0 },
    { "CLIBYP_PIN_SELECT",      W218X_CLIBYP_CLIBYP_PIN_SELECT,         W218X_CLIBYP_CLIBYP_PIN_SELECT_SHIFT,       NULL,                                       0 },
    { "UNK7",                   W218X_CLIBYP_UNK7,                      W218X_CLIBYP_UNK7_SHIFT,                    NULL,                                       0 },
    { "CLIBYP_SEC_PIN",         W218X_CLIBYP_CLIBYP_SEC_PIN,            W218X_CLIBYP_CLIBYP_SEC_PIN_SHIFT,          w218x_clibyp_fields_clibyp_sec_pin_values,  ARRAY_SIZE(w218x_clibyp_fields_clibyp_sec_pin_values) },
    { "UNK14",                  W218X_CLIBYP_UNK14,                     W218X_CLIBYP_UNK14_SHIFT,                   NULL,                                       0 },
    { "UNK15",                  W218X_CLIBYP_UNK15,                     W218X_CLIBYP_UNK15_SHIFT,                   NULL,                                       0 },
};

static const DebugRegField w218x_cli_access_cntl_fields[] = {
    { "CLI1_ON_TFT_PORT",   W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT, W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT_SHIFT,   NULL,   0 },
    { "REG_ACCESS",         W218X_CLI_ACCESS_CNTL_REG_ACCESS,       W218X_CLI_ACCESS_CNTL_REG_ACCESS_SHIFT,         NULL,   0 },
    { "WRITE_STROBE_EN",    W218X_CLI_ACCESS_CNTL_WRITE_STROBE_EN,  W218X_CLI_ACCESS_CNTL_WRITE_STROBE_EN_SHIFT,    NULL,   0 },
    { "REG_ACCESS4",        W218X_CLI_ACCESS_CNTL_REG_ACCESS4,      W218X_CLI_ACCESS_CNTL_REG_ACCESS4_SHIFT,        NULL,   0 },
    { "UNK5",               W218X_CLI_ACCESS_CNTL_UNK5,             W218X_CLI_ACCESS_CNTL_UNK5_SHIFT,               NULL,   0 },
    { "TFT_PORT_OFF",       W218X_CLI_ACCESS_CNTL_TFT_PORT_OFF,     W218X_CLI_ACCESS_CNTL_TFT_PORT_OFF_SHIFT,       NULL,   0 },
    { "UNK17",              W218X_CLI_ACCESS_CNTL_UNK17,            W218X_CLI_ACCESS_CNTL_UNK17_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_cli_pad_owner_fields[] = {
    { "ACTIVE",     W218X_CLI_PAD_OWNER_ACTIVE,     W218X_CLI_PAD_OWNER_ACTIVE_SHIFT,       NULL,   0 },
    { "UNK1",       W218X_CLI_PAD_OWNER_UNK1,       W218X_CLI_PAD_OWNER_UNK1_SHIFT,         NULL,   0 },
    { "CTRL_PADS",  W218X_CLI_PAD_OWNER_CTRL_PADS,  W218X_CLI_PAD_OWNER_CTRL_PADS_SHIFT,    NULL,   0 },
    { "UNK7",       W218X_CLI_PAD_OWNER_UNK7,       W218X_CLI_PAD_OWNER_UNK7_SHIFT,         NULL,   0 },
    { "UNK8",       W218X_CLI_PAD_OWNER_UNK8,       W218X_CLI_PAD_OWNER_UNK8_SHIFT,         NULL,   0 },
    { "UNK11",      W218X_CLI_PAD_OWNER_UNK11,      W218X_CLI_PAD_OWNER_UNK11_SHIFT,        NULL,   0 },
    { "LCDD0_7",    W218X_CLI_PAD_OWNER_LCDD0_7,    W218X_CLI_PAD_OWNER_LCDD0_7_SHIFT,      NULL,   0 },
    { "UNK15",      W218X_CLI_PAD_OWNER_UNK15,      W218X_CLI_PAD_OWNER_UNK15_SHIFT,        NULL,   0 },
    { "LCDD8_15",   W218X_CLI_PAD_OWNER_LCDD8_15,   W218X_CLI_PAD_OWNER_LCDD8_15_SHIFT,     NULL,   0 },
    { "UNK19",      W218X_CLI_PAD_OWNER_UNK19,      W218X_CLI_PAD_OWNER_UNK19_SHIFT,        NULL,   0 },
    { "UNK20",      W218X_CLI_PAD_OWNER_UNK20,      W218X_CLI_PAD_OWNER_UNK20_SHIFT,        NULL,   0 },
    { "UNK23",      W218X_CLI_PAD_OWNER_UNK23,      W218X_CLI_PAD_OWNER_UNK23_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_vip_v_window_fields[] = {
    { "START",  W218X_VIP_V_WINDOW_START,   W218X_VIP_V_WINDOW_START_SHIFT, NULL,   0 },
    { "UNK12",  W218X_VIP_V_WINDOW_UNK12,   W218X_VIP_V_WINDOW_UNK12_SHIFT, NULL,   0 },
    { "END",    W218X_VIP_V_WINDOW_END,     W218X_VIP_V_WINDOW_END_SHIFT,   NULL,   0 },
    { "UNK28",  W218X_VIP_V_WINDOW_UNK28,   W218X_VIP_V_WINDOW_UNK28_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_vip_h_window_fields[] = {
    { "OFFSET", W218X_VIP_H_WINDOW_OFFSET,  W218X_VIP_H_WINDOW_OFFSET_SHIFT,    NULL,   0 },
    { "UNK12",  W218X_VIP_H_WINDOW_UNK12,   W218X_VIP_H_WINDOW_UNK12_SHIFT,     NULL,   0 },
    { "WIDTH",  W218X_VIP_H_WINDOW_WIDTH,   W218X_VIP_H_WINDOW_WIDTH_SHIFT,     NULL,   0 },
    { "UNK28",  W218X_VIP_H_WINDOW_UNK28,   W218X_VIP_H_WINDOW_UNK28_SHIFT,     NULL,   0 },
    { "UNK29",  W218X_VIP_H_WINDOW_UNK29,   W218X_VIP_H_WINDOW_UNK29_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_vip_port_conf_fields[] = {
    { "FORMAT",         W218X_VIP_PORT_CONF_FORMAT,         W218X_VIP_PORT_CONF_FORMAT_SHIFT,       NULL,   0 },
    { "UNK3",           W218X_VIP_PORT_CONF_UNK3,           W218X_VIP_PORT_CONF_UNK3_SHIFT,         NULL,   0 },
    { "Y_ONLY_LINE",    W218X_VIP_PORT_CONF_Y_ONLY_LINE,    W218X_VIP_PORT_CONF_Y_ONLY_LINE_SHIFT,  NULL,   0 },
    { "INV_VIP_CLK",    W218X_VIP_PORT_CONF_INV_VIP_CLK,    W218X_VIP_PORT_CONF_INV_VIP_CLK_SHIFT,  NULL,   0 },
    { "SCHMIDT_EN",     W218X_VIP_PORT_CONF_SCHMIDT_EN,     W218X_VIP_PORT_CONF_SCHMIDT_EN_SHIFT,   NULL,   0 },
    { "INPUT_EN",       W218X_VIP_PORT_CONF_INPUT_EN,       W218X_VIP_PORT_CONF_INPUT_EN_SHIFT,     NULL,   0 },
    { "SWAP_CHROMA",    W218X_VIP_PORT_CONF_SWAP_CHROMA,    W218X_VIP_PORT_CONF_SWAP_CHROMA_SHIFT,  NULL,   0 },
    { "SWAP_BYTES",     W218X_VIP_PORT_CONF_SWAP_BYTES,     W218X_VIP_PORT_CONF_SWAP_BYTES_SHIFT,   NULL,   0 },
    { "PORT_SELECT",    W218X_VIP_PORT_CONF_PORT_SELECT,    W218X_VIP_PORT_CONF_PORT_SELECT_SHIFT,  NULL,   0 },
    { "UNK11",          W218X_VIP_PORT_CONF_UNK11,          W218X_VIP_PORT_CONF_UNK11_SHIFT,        NULL,   0 },
    { "UNK13",          W218X_VIP_PORT_CONF_UNK13,          W218X_VIP_PORT_CONF_UNK13_SHIFT,        NULL,   0 },
    { "UNK14",          W218X_VIP_PORT_CONF_UNK14,          W218X_VIP_PORT_CONF_UNK14_SHIFT,        NULL,   0 },
    { "UNK15",          W218X_VIP_PORT_CONF_UNK15,          W218X_VIP_PORT_CONF_UNK15_SHIFT,        NULL,   0 },
};

static const DebugRegValue w218x_vip_capture_conf_fields_decimation_values[] = {
    { "OFF",            W218X_VIP_CAPTURE_CONF_DECIMATION_OFF },
    { "KEEP_2_OF_3",    W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_2_OF_3 },
    { "KEEP_4_OF_5",    W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_4_OF_5 },
    { "KEEP_1_OF_2",    W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_1_OF_2 },
    { "KEEP_6_OF_7",    W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_6_OF_7 },
    { "KEEP_8_OF_9",    W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_8_OF_9 },
};

static const DebugRegValue w218x_vip_capture_conf_fields_v_decimation_values[] = {
    { "OFF",            W218X_VIP_CAPTURE_CONF_V_DECIMATION_OFF },
    { "KEEP_2_OF_3",    W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_2_OF_3 },
    { "KEEP_4_OF_5",    W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_4_OF_5 },
    { "KEEP_1_OF_2",    W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_1_OF_2 },
    { "KEEP_6_OF_7",    W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_6_OF_7 },
    { "KEEP_8_OF_9",    W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_8_OF_9 },
};

static const DebugRegValue w218x_vip_capture_conf_fields_h_decimation_values[] = {
    { "OFF",            W218X_VIP_CAPTURE_CONF_H_DECIMATION_OFF },
    { "KEEP_2_OF_3",    W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_2_OF_3 },
    { "KEEP_4_OF_5",    W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_4_OF_5 },
    { "KEEP_6_OF_7",    W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_6_OF_7 },
    { "KEEP_8_OF_9",    W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_8_OF_9 },
};

static const DebugRegField w218x_vip_capture_conf_fields[] = {
    { "ONE_FRAME",              W218X_VIP_CAPTURE_CONF_ONE_FRAME,           W218X_VIP_CAPTURE_CONF_ONE_FRAME_SHIFT,             NULL,                                               0 },
    { "FIELD_MODE",             W218X_VIP_CAPTURE_CONF_FIELD_MODE,          W218X_VIP_CAPTURE_CONF_FIELD_MODE_SHIFT,            NULL,                                               0 },
    { "START_FIELD",            W218X_VIP_CAPTURE_CONF_START_FIELD,         W218X_VIP_CAPTURE_CONF_START_FIELD_SHIFT,           NULL,                                               0 },
    { "BUF_MODE",               W218X_VIP_CAPTURE_CONF_BUF_MODE,            W218X_VIP_CAPTURE_CONF_BUF_MODE_SHIFT,              NULL,                                               0 },
    { "DECIMATION",             W218X_VIP_CAPTURE_CONF_DECIMATION,          W218X_VIP_CAPTURE_CONF_DECIMATION_SHIFT,            w218x_vip_capture_conf_fields_decimation_values,    ARRAY_SIZE(w218x_vip_capture_conf_fields_decimation_values) },
    { "SHORTEN_ODD_LINES",      W218X_VIP_CAPTURE_CONF_SHORTEN_ODD_LINES,   W218X_VIP_CAPTURE_CONF_SHORTEN_ODD_LINES_SHIFT,     NULL,                                               0 },
    { "FRAME_DECIMATION",       W218X_VIP_CAPTURE_CONF_FRAME_DECIMATION,    W218X_VIP_CAPTURE_CONF_FRAME_DECIMATION_SHIFT,      NULL,                                               0 },
    { "SEPARATE_DECIMATION",    W218X_VIP_CAPTURE_CONF_SEPARATE_DECIMATION, W218X_VIP_CAPTURE_CONF_SEPARATE_DECIMATION_SHIFT,   NULL,                                               0 },
    { "V_DECIMATION",           W218X_VIP_CAPTURE_CONF_V_DECIMATION,        W218X_VIP_CAPTURE_CONF_V_DECIMATION_SHIFT,          w218x_vip_capture_conf_fields_v_decimation_values,  ARRAY_SIZE(w218x_vip_capture_conf_fields_v_decimation_values) },
    { "H_HALVE",                W218X_VIP_CAPTURE_CONF_H_HALVE,             W218X_VIP_CAPTURE_CONF_H_HALVE_SHIFT,               NULL,                                               0 },
    { "H_DECIMATION",           W218X_VIP_CAPTURE_CONF_H_DECIMATION,        W218X_VIP_CAPTURE_CONF_H_DECIMATION_SHIFT,          w218x_vip_capture_conf_fields_h_decimation_values,  ARRAY_SIZE(w218x_vip_capture_conf_fields_h_decimation_values) },
    { "UNK20",                  W218X_VIP_CAPTURE_CONF_UNK20,               W218X_VIP_CAPTURE_CONF_UNK20_SHIFT,                 NULL,                                               0 },
};

static const DebugRegField w218x_vip_invalid_pixel_code_cntl_fields[] = {
    { "INVALID_PIX_CODE",       W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE,     W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE_SHIFT,       NULL,   0 },
    { "INVALID_PIX_CODE_EN",    W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE_EN,  W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE_EN_SHIFT,    NULL,   0 },
    { "UNK9",                   W218X_VIP_INVALID_PIXEL_CODE_CNTL_UNK9,                 W218X_VIP_INVALID_PIXEL_CODE_CNTL_UNK9_SHIFT,                   NULL,   0 },
};

static const DebugRegField w218x_vip_field_cntl_fields[] = {
    { "FIELD_CNTL", W218X_VIP_FIELD_CNTL_FIELD_CNTL,    W218X_VIP_FIELD_CNTL_FIELD_CNTL_SHIFT,  NULL,   0 },
    { "TO_JPEG",    W218X_VIP_FIELD_CNTL_TO_JPEG,       W218X_VIP_FIELD_CNTL_TO_JPEG_SHIFT,     NULL,   0 },
    { "UNK3",       W218X_VIP_FIELD_CNTL_UNK3,          W218X_VIP_FIELD_CNTL_UNK3_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_vip_capture_cntl_fields[] = {
    { "START",  W218X_VIP_CAPTURE_CNTL_START,   W218X_VIP_CAPTURE_CNTL_START_SHIFT, NULL,   0 },
    { "UNK1",   W218X_VIP_CAPTURE_CNTL_UNK1,    W218X_VIP_CAPTURE_CNTL_UNK1_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_vip_fifo_cntl_fields[] = {
    { "WATERMARK",  W218X_VIP_FIFO_CNTL_WATERMARK,  W218X_VIP_FIFO_CNTL_WATERMARK_SHIFT,    NULL,   0 },
    { "BLOCK_SIZE", W218X_VIP_FIFO_CNTL_BLOCK_SIZE, W218X_VIP_FIFO_CNTL_BLOCK_SIZE_SHIFT,   NULL,   0 },
    { "UNK5",       W218X_VIP_FIFO_CNTL_UNK5,       W218X_VIP_FIFO_CNTL_UNK5_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_vip_sta_fields[] = {
    { "OVERFLOW",       W218X_VIP_STA_OVERFLOW,     W218X_VIP_STA_OVERFLOW_SHIFT,       NULL,   0 },
    { "FLUSH_ERROR",    W218X_VIP_STA_FLUSH_ERROR,  W218X_VIP_STA_FLUSH_ERROR_SHIFT,    NULL,   0 },
    { "UNK8",           W218X_VIP_STA_UNK8,         W218X_VIP_STA_UNK8_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_vip_fifo_status_fields[] = {
    { "OVERFLOW",   W218X_VIP_FIFO_STATUS_OVERFLOW, W218X_VIP_FIFO_STATUS_OVERFLOW_SHIFT,   NULL,   0 },
    { "UNK1",       W218X_VIP_FIFO_STATUS_UNK1,     W218X_VIP_FIFO_STATUS_UNK1_SHIFT,       NULL,   0 },
    { "UNK9",       W218X_VIP_FIFO_STATUS_UNK9,     W218X_VIP_FIFO_STATUS_UNK9_SHIFT,       NULL,   0 },
    { "UNK10",      W218X_VIP_FIFO_STATUS_UNK10,    W218X_VIP_FIFO_STATUS_UNK10_SHIFT,      NULL,   0 },
    { "UNK11",      W218X_VIP_FIFO_STATUS_UNK11,    W218X_VIP_FIFO_STATUS_UNK11_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_gpioc_data_fields[] = {
    { "GIOC_OUT",   W218X_GPIOC_DATA_GIOC_OUT,  W218X_GPIOC_DATA_GIOC_OUT_SHIFT,    NULL,   0 },
    { "GIOC_OE",    W218X_GPIOC_DATA_GIOC_OE,   W218X_GPIOC_DATA_GIOC_OE_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_gpioc_cntl1_fields[] = {
    { "GIOC_PD",    W218X_GPIOC_CNTL1_GIOC_PD,  W218X_GPIOC_CNTL1_GIOC_PD_SHIFT,    NULL,   0 },
    { "GIOC_IE",    W218X_GPIOC_CNTL1_GIOC_IE,  W218X_GPIOC_CNTL1_GIOC_IE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_gpioc_cntl2_fields[] = {
    { "GIOC_IN",    W218X_GPIOC_CNTL2_GIOC_IN,  W218X_GPIOC_CNTL2_GIOC_IN_SHIFT,    NULL,   0 },
    { "UNK16",      W218X_GPIOC_CNTL2_UNK16,    W218X_GPIOC_CNTL2_UNK16_SHIFT,      NULL,   0 },
    { "GIOC_SP",    W218X_GPIOC_CNTL2_GIOC_SP,  W218X_GPIOC_CNTL2_GIOC_SP_SHIFT,    NULL,   0 },
    { "UNK22",      W218X_GPIOC_CNTL2_UNK22,    W218X_GPIOC_CNTL2_UNK22_SHIFT,      NULL,   0 },
    { "UNK26",      W218X_GPIOC_CNTL2_UNK26,    W218X_GPIOC_CNTL2_UNK26_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_camera_cntl_fields[] = {
    { "UNK0",       W218X_CAMERA_CNTL_UNK0,         W218X_CAMERA_CNTL_UNK0_SHIFT,       NULL,   0 },
    { "UNK2",       W218X_CAMERA_CNTL_UNK2,         W218X_CAMERA_CNTL_UNK2_SHIFT,       NULL,   0 },
    { "UNK3",       W218X_CAMERA_CNTL_UNK3,         W218X_CAMERA_CNTL_UNK3_SHIFT,       NULL,   0 },
    { "VIPCLKO_OE", W218X_CAMERA_CNTL_VIPCLKO_OE,   W218X_CAMERA_CNTL_VIPCLKO_OE_SHIFT, NULL,   0 },
    { "CAMERA_PD",  W218X_CAMERA_CNTL_CAMERA_PD,    W218X_CAMERA_CNTL_CAMERA_PD_SHIFT,  NULL,   0 },
    { "CAMERA_SRP", W218X_CAMERA_CNTL_CAMERA_SRP,   W218X_CAMERA_CNTL_CAMERA_SRP_SHIFT, NULL,   0 },
    { "CAMERA_SRN", W218X_CAMERA_CNTL_CAMERA_SRN,   W218X_CAMERA_CNTL_CAMERA_SRN_SHIFT, NULL,   0 },
    { "CAMERA_SP",  W218X_CAMERA_CNTL_CAMERA_SP,    W218X_CAMERA_CNTL_CAMERA_SP_SHIFT,  NULL,   0 },
    { "CAMERA_SN",  W218X_CAMERA_CNTL_CAMERA_SN,    W218X_CAMERA_CNTL_CAMERA_SN_SHIFT,  NULL,   0 },
    { "UNK16",      W218X_CAMERA_CNTL_UNK16,        W218X_CAMERA_CNTL_UNK16_SHIFT,      NULL,   0 },
    { "UNK17",      W218X_CAMERA_CNTL_UNK17,        W218X_CAMERA_CNTL_UNK17_SHIFT,      NULL,   0 },
    { "UNK18",      W218X_CAMERA_CNTL_UNK18,        W218X_CAMERA_CNTL_UNK18_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_flash_start_fields[] = {
    { "START",  W218X_FLASH_START_START,    W218X_FLASH_START_START_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_flash_cntl_fields[] = {
    { "FLASH_IN_TRIGGER",               W218X_FLASH_CNTL_FLASH_IN_TRIGGER,              W218X_FLASH_CNTL_FLASH_IN_TRIGGER_SHIFT,                NULL,   0 },
    { "PREFLASH_EN",                    W218X_FLASH_CNTL_PREFLASH_EN,                   W218X_FLASH_CNTL_PREFLASH_EN_SHIFT,                     NULL,   0 },
    { "SINGLE",                         W218X_FLASH_CNTL_SINGLE,                        W218X_FLASH_CNTL_SINGLE_SHIFT,                          NULL,   0 },
    { "FLASH_IN_FALLING",               W218X_FLASH_CNTL_FLASH_IN_FALLING,              W218X_FLASH_CNTL_FLASH_IN_FALLING_SHIFT,                NULL,   0 },
    { "FLASH_OUT_GPIO17_EN",            W218X_FLASH_CNTL_FLASH_OUT_GPIO17_EN,           W218X_FLASH_CNTL_FLASH_OUT_GPIO17_EN_SHIFT,             NULL,   0 },
    { "FLASH_OUT_GPIO17_POL",           W218X_FLASH_CNTL_FLASH_OUT_GPIO17_POL,          W218X_FLASH_CNTL_FLASH_OUT_GPIO17_POL_SHIFT,            NULL,   0 },
    { "FLASH_OUT_GPIO18_EN",            W218X_FLASH_CNTL_FLASH_OUT_GPIO18_EN,           W218X_FLASH_CNTL_FLASH_OUT_GPIO18_EN_SHIFT,             NULL,   0 },
    { "FLASH_OUT_GPIO18_POL",           W218X_FLASH_CNTL_FLASH_OUT_GPIO18_POL,          W218X_FLASH_CNTL_FLASH_OUT_GPIO18_POL_SHIFT,            NULL,   0 },
    { "FRAMES_PREFLASH_TO_MAINFLASH",   W218X_FLASH_CNTL_FRAMES_PREFLASH_TO_MAINFLASH,  W218X_FLASH_CNTL_FRAMES_PREFLASH_TO_MAINFLASH_SHIFT,    NULL,   0 },
    { "UNK16",                          W218X_FLASH_CNTL_UNK16,                         W218X_FLASH_CNTL_UNK16_SHIFT,                           NULL,   0 },
    { "FRAMES_FLASH_TO_CAPTURE",        W218X_FLASH_CNTL_FRAMES_FLASH_TO_CAPTURE,       W218X_FLASH_CNTL_FRAMES_FLASH_TO_CAPTURE_SHIFT,         NULL,   0 },
    { "UNK28",                          W218X_FLASH_CNTL_UNK28,                         W218X_FLASH_CNTL_UNK28_SHIFT,                           NULL,   0 },
    { "FLASH_OUT_GPIO3_EN",             W218X_FLASH_CNTL_FLASH_OUT_GPIO3_EN,            W218X_FLASH_CNTL_FLASH_OUT_GPIO3_EN_SHIFT,              NULL,   0 },
    { "FLASH_OUT_GPIO3_POL",            W218X_FLASH_CNTL_FLASH_OUT_GPIO3_POL,           W218X_FLASH_CNTL_FLASH_OUT_GPIO3_POL_SHIFT,             NULL,   0 },
    { "FLASH_RESET",                    W218X_FLASH_CNTL_FLASH_RESET,                   W218X_FLASH_CNTL_FLASH_RESET_SHIFT,                     NULL,   0 },
};

static const DebugRegField w218x_flash_tick_fields[] = {
    { "TICK_DIV",   W218X_FLASH_TICK_TICK_DIV,  W218X_FLASH_TICK_TICK_DIV_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_preflash_pulse_fields[] = {
    { "PULSE_PAUSE",    W218X_PREFLASH_PULSE_PULSE_PAUSE,   W218X_PREFLASH_PULSE_PULSE_PAUSE_SHIFT, NULL,   0 },
    { "PULSE_WIDTH",    W218X_PREFLASH_PULSE_PULSE_WIDTH,   W218X_PREFLASH_PULSE_PULSE_WIDTH_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_flash_pulse_fields[] = {
    { "PULSE_PAUSE",    W218X_FLASH_PULSE_PULSE_PAUSE,  W218X_FLASH_PULSE_PULSE_PAUSE_SHIFT,    NULL,   0 },
    { "PULSE_WIDTH",    W218X_FLASH_PULSE_PULSE_WIDTH,  W218X_FLASH_PULSE_PULSE_WIDTH_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_flash_delay_fields[] = {
    { "PREFLASH_DELAY", W218X_FLASH_DELAY_PREFLASH_DELAY,   W218X_FLASH_DELAY_PREFLASH_DELAY_SHIFT, NULL,   0 },
    { "FLASH_DELAY",    W218X_FLASH_DELAY_FLASH_DELAY,      W218X_FLASH_DELAY_FLASH_DELAY_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_flash_pulse_count_fields[] = {
    { "PREFLASH_PULSES",    W218X_FLASH_PULSE_COUNT_PREFLASH_PULSES,    W218X_FLASH_PULSE_COUNT_PREFLASH_PULSES_SHIFT,  NULL,   0 },
    { "FLASH_PULSES",       W218X_FLASH_PULSE_COUNT_FLASH_PULSES,       W218X_FLASH_PULSE_COUNT_FLASH_PULSES_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_mmreg_878_fields[] = {
    { "UNK0",           W218X_MMREG_878_UNK0,           W218X_MMREG_878_UNK0_SHIFT,         NULL,   0 },
    { "UNK2",           W218X_MMREG_878_UNK2,           W218X_MMREG_878_UNK2_SHIFT,         NULL,   0 },
    { "INDEX_RESET",    W218X_MMREG_878_INDEX_RESET,    W218X_MMREG_878_INDEX_RESET_SHIFT,  NULL,   0 },
    { "UNK5",           W218X_MMREG_878_UNK5,           W218X_MMREG_878_UNK5_SHIFT,         NULL,   0 },
    { "UNK8",           W218X_MMREG_878_UNK8,           W218X_MMREG_878_UNK8_SHIFT,         NULL,   0 },
    { "UNK14",          W218X_MMREG_878_UNK14,          W218X_MMREG_878_UNK14_SHIFT,        NULL,   0 },
    { "UNK16",          W218X_MMREG_878_UNK16,          W218X_MMREG_878_UNK16_SHIFT,        NULL,   0 },
    { "UNK24",          W218X_MMREG_878_UNK24,          W218X_MMREG_878_UNK24_SHIFT,        NULL,   0 },
    { "UNK31",          W218X_MMREG_878_UNK31,          W218X_MMREG_878_UNK31_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_mmreg_888_fields[] = {
    { "UNK0",   W218X_MMREG_888_UNK0,   W218X_MMREG_888_UNK0_SHIFT,     NULL,   0 },
    { "INDEX",  W218X_MMREG_888_INDEX,  W218X_MMREG_888_INDEX_SHIFT,    NULL,   0 },
    { "UNK28",  W218X_MMREG_888_UNK28,  W218X_MMREG_888_UNK28_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_sd_io_cntl_fields[] = {
    { "SDCCLK_SRP",                     W218X_SD_IO_CNTL_SDCCLK_SRP,                    W218X_SD_IO_CNTL_SDCCLK_SRP_SHIFT,                      NULL,   0 },
    { "SDCCLK_SRN",                     W218X_SD_IO_CNTL_SDCCLK_SRN,                    W218X_SD_IO_CNTL_SDCCLK_SRN_SHIFT,                      NULL,   0 },
    { "SDCCLK_SP",                      W218X_SD_IO_CNTL_SDCCLK_SP,                     W218X_SD_IO_CNTL_SDCCLK_SP_SHIFT,                       NULL,   0 },
    { "SDCCLK_SN",                      W218X_SD_IO_CNTL_SDCCLK_SN,                     W218X_SD_IO_CNTL_SDCCLK_SN_SHIFT,                       NULL,   0 },
    { "SDCCMD_SRP",                     W218X_SD_IO_CNTL_SDCCMD_SRP,                    W218X_SD_IO_CNTL_SDCCMD_SRP_SHIFT,                      NULL,   0 },
    { "SDCCMD_SRN",                     W218X_SD_IO_CNTL_SDCCMD_SRN,                    W218X_SD_IO_CNTL_SDCCMD_SRN_SHIFT,                      NULL,   0 },
    { "SDCCMD_SP",                      W218X_SD_IO_CNTL_SDCCMD_SP,                     W218X_SD_IO_CNTL_SDCCMD_SP_SHIFT,                       NULL,   0 },
    { "SDCCMD_SN",                      W218X_SD_IO_CNTL_SDCCMD_SN,                     W218X_SD_IO_CNTL_SDCCMD_SN_SHIFT,                       NULL,   0 },
    { "SDCDQ_SRP",                      W218X_SD_IO_CNTL_SDCDQ_SRP,                     W218X_SD_IO_CNTL_SDCDQ_SRP_SHIFT,                       NULL,   0 },
    { "SDCDQ_SRN",                      W218X_SD_IO_CNTL_SDCDQ_SRN,                     W218X_SD_IO_CNTL_SDCDQ_SRN_SHIFT,                       NULL,   0 },
    { "SDCDQ_SP",                       W218X_SD_IO_CNTL_SDCDQ_SP,                      W218X_SD_IO_CNTL_SDCDQ_SP_SHIFT,                        NULL,   0 },
    { "SDCDQ_SN",                       W218X_SD_IO_CNTL_SDCDQ_SN,                      W218X_SD_IO_CNTL_SDCDQ_SN_SHIFT,                        NULL,   0 },
    { "DIS_IO_AFTER_C0DAT3_DETECTION",  W218X_SD_IO_CNTL_DIS_IO_AFTER_C0DAT3_DETECTION, W218X_SD_IO_CNTL_DIS_IO_AFTER_C0DAT3_DETECTION_SHIFT,   NULL,   0 },
    { "UNK31",                          W218X_SD_IO_CNTL_UNK31,                         W218X_SD_IO_CNTL_UNK31_SHIFT,                           NULL,   0 },
};

static const DebugRegField w218x_sd_debug_fields[] = {
    { "BYPASS_CORE",            W218X_SD_DEBUG_BYPASS_CORE,         W218X_SD_DEBUG_BYPASS_CORE_SHIFT,           NULL,   0 },
    { "UNK1",                   W218X_SD_DEBUG_UNK1,                W218X_SD_DEBUG_UNK1_SHIFT,                  NULL,   0 },
    { "DIS_CDpin_DETECTION",    W218X_SD_DEBUG_DIS_CDpin_DETECTION, W218X_SD_DEBUG_DIS_CDpin_DETECTION_SHIFT,   NULL,   0 },
    { "DIS_CD_TO_CNTL_IO",      W218X_SD_DEBUG_DIS_CD_TO_CNTL_IO,   W218X_SD_DEBUG_DIS_CD_TO_CNTL_IO_SHIFT,     NULL,   0 },
    { "UNK25",                  W218X_SD_DEBUG_UNK25,               W218X_SD_DEBUG_UNK25_SHIFT,                 NULL,   0 },
    { "UNK26",                  W218X_SD_DEBUG_UNK26,               W218X_SD_DEBUG_UNK26_SHIFT,                 NULL,   0 },
    { "UNK28",                  W218X_SD_DEBUG_UNK28,               W218X_SD_DEBUG_UNK28_SHIFT,                 NULL,   0 },
};

static const DebugRegField w218x_sd_status_fields[] = {
    { "WRITE_PROT_CARD_0",              W218X_SD_STATUS_WRITE_PROT_CARD_0,              W218X_SD_STATUS_WRITE_PROT_CARD_0_SHIFT,                NULL,   0 },
    { "UNK1",                           W218X_SD_STATUS_UNK1,                           W218X_SD_STATUS_UNK1_SHIFT,                             NULL,   0 },
    { "CARD_DETECTED_TO_SDC0CD_PIN",    W218X_SD_STATUS_CARD_DETECTED_TO_SDC0CD_PIN,    W218X_SD_STATUS_CARD_DETECTED_TO_SDC0CD_PIN_SHIFT,      NULL,   0 },
    { "UNK3",                           W218X_SD_STATUS_UNK3,                           W218X_SD_STATUS_UNK3_SHIFT,                             NULL,   0 },
    { "CARD_DETECTED_TO_SDC0DAT3_PIN",  W218X_SD_STATUS_CARD_DETECTED_TO_SDC0DAT3_PIN,  W218X_SD_STATUS_CARD_DETECTED_TO_SDC0DAT3_PIN_SHIFT,    NULL,   0 },
    { "UNK5",                           W218X_SD_STATUS_UNK5,                           W218X_SD_STATUS_UNK5_SHIFT,                             NULL,   0 },
    { "ERR_BE_INVALID",                 W218X_SD_STATUS_ERR_BE_INVALID,                 W218X_SD_STATUS_ERR_BE_INVALID_SHIFT,                   NULL,   0 },
    { "SD_STATUS_SPARE",                W218X_SD_STATUS_SD_STATUS_SPARE,                W218X_SD_STATUS_SD_STATUS_SPARE_SHIFT,                  NULL,   0 },
    { "CLR_W",                          W218X_SD_STATUS_CLR_W,                          W218X_SD_STATUS_CLR_W_SHIFT,                            NULL,   0 },
    { "UNK11",                          W218X_SD_STATUS_UNK11,                          W218X_SD_STATUS_UNK11_SHIFT,                            NULL,   0 },
    { "SD_DISABLE",                     W218X_SD_STATUS_SD_DISABLE,                     W218X_SD_STATUS_SD_DISABLE_SHIFT,                       NULL,   0 },
    { "EN_FAST_CORE_OP",                W218X_SD_STATUS_EN_FAST_CORE_OP,                W218X_SD_STATUS_EN_FAST_CORE_OP_SHIFT,                  NULL,   0 },
    { "FAST_CORE_WR_LATENCY",           W218X_SD_STATUS_FAST_CORE_WR_LATENCY,           W218X_SD_STATUS_FAST_CORE_WR_LATENCY_SHIFT,             NULL,   0 },
    { "UNK18",                          W218X_SD_STATUS_UNK18,                          W218X_SD_STATUS_UNK18_SHIFT,                            NULL,   0 },
    { "ERR_ADDR_OUT_OF_RANGE",          W218X_SD_STATUS_ERR_ADDR_OUT_OF_RANGE,          W218X_SD_STATUS_ERR_ADDR_OUT_OF_RANGE_SHIFT,            NULL,   0 },
    { "INV_CLKIN",                      W218X_SD_STATUS_INV_CLKIN,                      W218X_SD_STATUS_INV_CLKIN_SHIFT,                        NULL,   0 },
    { "DLY_CLKIN",                      W218X_SD_STATUS_DLY_CLKIN,                      W218X_SD_STATUS_DLY_CLKIN_SHIFT,                        NULL,   0 },
    { "MEM_EN_SEL",                     W218X_SD_STATUS_MEM_EN_SEL,                     W218X_SD_STATUS_MEM_EN_SEL_SHIFT,                       NULL,   0 },
    { "EN_DIV3_SDCLK",                  W218X_SD_STATUS_EN_DIV3_SDCLK,                  W218X_SD_STATUS_EN_DIV3_SDCLK_SHIFT,                    NULL,   0 },
    { "EN_DIV1_SDCLK",                  W218X_SD_STATUS_EN_DIV1_SDCLK,                  W218X_SD_STATUS_EN_DIV1_SDCLK_SHIFT,                    NULL,   0 },
    { "SD_SPARE_WRITE",                 W218X_SD_STATUS_SD_SPARE_WRITE,                 W218X_SD_STATUS_SD_SPARE_WRITE_SHIFT,                   NULL,   0 },
    { "SD_CORE_PWR",                    W218X_SD_STATUS_SD_CORE_PWR,                    W218X_SD_STATUS_SD_CORE_PWR_SHIFT,                      NULL,   0 },
};

static const DebugRegValue w218x_mmreg_914_fields_cd_wp_pull_values[] = {
    { "UP",     W218X_MMREG_914_CD_WP_PULL_UP },
    { "KEEP_1", W218X_MMREG_914_CD_WP_PULL_KEEP_1 },
    { "KEEP_2", W218X_MMREG_914_CD_WP_PULL_KEEP_2 },
    { "DOWN",   W218X_MMREG_914_CD_WP_PULL_DOWN },
};

static const DebugRegField w218x_mmreg_914_fields[] = {
    { "DAT0_PULL_DOWN0",    W218X_MMREG_914_DAT0_PULL_DOWN0,    W218X_MMREG_914_DAT0_PULL_DOWN0_SHIFT,  NULL,                                       0 },
    { "UNK1",               W218X_MMREG_914_UNK1,               W218X_MMREG_914_UNK1_SHIFT,             NULL,                                       0 },
    { "DAT3_KEEP",          W218X_MMREG_914_DAT3_KEEP,          W218X_MMREG_914_DAT3_KEEP_SHIFT,        NULL,                                       0 },
    { "DAT0_PULL_DOWN4",    W218X_MMREG_914_DAT0_PULL_DOWN4,    W218X_MMREG_914_DAT0_PULL_DOWN4_SHIFT,  NULL,                                       0 },
    { "UNK5",               W218X_MMREG_914_UNK5,               W218X_MMREG_914_UNK5_SHIFT,             NULL,                                       0 },
    { "DAT3_PULL_DOWN",     W218X_MMREG_914_DAT3_PULL_DOWN,     W218X_MMREG_914_DAT3_PULL_DOWN_SHIFT,   NULL,                                       0 },
    { "DAT0_PULL_UP",       W218X_MMREG_914_DAT0_PULL_UP,       W218X_MMREG_914_DAT0_PULL_UP_SHIFT,     NULL,                                       0 },
    { "UNK9",               W218X_MMREG_914_UNK9,               W218X_MMREG_914_UNK9_SHIFT,             NULL,                                       0 },
    { "CMD_PULL_DOWN",      W218X_MMREG_914_CMD_PULL_DOWN,      W218X_MMREG_914_CMD_PULL_DOWN_SHIFT,    NULL,                                       0 },
    { "CMD_PULL_UP",        W218X_MMREG_914_CMD_PULL_UP,        W218X_MMREG_914_CMD_PULL_UP_SHIFT,      NULL,                                       0 },
    { "UNK15",              W218X_MMREG_914_UNK15,              W218X_MMREG_914_UNK15_SHIFT,            NULL,                                       0 },
    { "CD_WP_PULL",         W218X_MMREG_914_CD_WP_PULL,         W218X_MMREG_914_CD_WP_PULL_SHIFT,       w218x_mmreg_914_fields_cd_wp_pull_values,   ARRAY_SIZE(w218x_mmreg_914_fields_cd_wp_pull_values) },
    { "UNK20",              W218X_MMREG_914_UNK20,              W218X_MMREG_914_UNK20_SHIFT,            NULL,                                       0 },
    { "UNK21",              W218X_MMREG_914_UNK21,              W218X_MMREG_914_UNK21_SHIFT,            NULL,                                       0 },
};

static const DebugRegField w218x_vcod_pwr_cntl_fields[] = {
    { "ENABLE0",    W218X_VCOD_PWR_CNTL_ENABLE0,    W218X_VCOD_PWR_CNTL_ENABLE0_SHIFT,      NULL,   0 },
    { "ENABLE0_B",  W218X_VCOD_PWR_CNTL_ENABLE0_B,  W218X_VCOD_PWR_CNTL_ENABLE0_B_SHIFT,    NULL,   0 },
    { "ENABLE1_B",  W218X_VCOD_PWR_CNTL_ENABLE1_B,  W218X_VCOD_PWR_CNTL_ENABLE1_B_SHIFT,    NULL,   0 },
    { "ENABLE1",    W218X_VCOD_PWR_CNTL_ENABLE1,    W218X_VCOD_PWR_CNTL_ENABLE1_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_idct_runs_fields[] = {
    { "RUNS_3", W218X_IDCT_RUNS_RUNS_3, W218X_IDCT_RUNS_RUNS_3_SHIFT,   NULL,   0 },
    { "RUNS_2", W218X_IDCT_RUNS_RUNS_2, W218X_IDCT_RUNS_RUNS_2_SHIFT,   NULL,   0 },
    { "RUNS_1", W218X_IDCT_RUNS_RUNS_1, W218X_IDCT_RUNS_RUNS_1_SHIFT,   NULL,   0 },
    { "RUNS_0", W218X_IDCT_RUNS_RUNS_0, W218X_IDCT_RUNS_RUNS_0_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_idct_levels_fields[] = {
    { "LEVEL_HI",   W218X_IDCT_LEVELS_LEVEL_HI, W218X_IDCT_LEVELS_LEVEL_HI_SHIFT,   NULL,   0 },
    { "LEVEL_LO",   W218X_IDCT_LEVELS_LEVEL_LO, W218X_IDCT_LEVELS_LEVEL_LO_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mmreg_c08_fields[] = {
    { "JM_CONTROL", W218X_MMREG_C08_JM_CONTROL, W218X_MMREG_C08_JM_CONTROL_SHIFT,   NULL,   0 },
};

static const DebugRegValue w218x_jm_control_fields_jm_ctl_mode_values[] = {
    { "IDCT",               W218X_JM_CONTROL_JM_CTL_MODE_IDCT },
    { "JPEG_ENCODE",        W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE },
    { "JPEG_PREVIEW",       W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW },
    { "MPEG_ENCODE",        W218X_JM_CONTROL_JM_CTL_MODE_MPEG_ENCODE },
    { "MPEG_DIFF_ENCODE",   W218X_JM_CONTROL_JM_CTL_MODE_MPEG_DIFF_ENCODE },
    { "JPEG_ENCODE_DC",     W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE_DC },
};

static const DebugRegValue w218x_jm_control_fields_jm_ctl_input_fmt_values[] = {
    { "YUV420", W218X_JM_CONTROL_JM_CTL_INPUT_FMT_YUV420 },
    { "YUV422", W218X_JM_CONTROL_JM_CTL_INPUT_FMT_YUV422 },
};

static const DebugRegValue w218x_jm_control_fields_jm_ctl_fmt_conv_values[] = {
    { "YUV420", W218X_JM_CONTROL_JM_CTL_FMT_CONV_YUV420 },
};

static const DebugRegField w218x_jm_control_fields[] = {
    { "JM_SOFT_RESET",          W218X_JM_CONTROL_JM_SOFT_RESET,         W218X_JM_CONTROL_JM_SOFT_RESET_SHIFT,       NULL,                                               0 },
    { "JM_CTL_MODE",            W218X_JM_CONTROL_JM_CTL_MODE,           W218X_JM_CONTROL_JM_CTL_MODE_SHIFT,         w218x_jm_control_fields_jm_ctl_mode_values,         ARRAY_SIZE(w218x_jm_control_fields_jm_ctl_mode_values) },
    { "JM_CTL_INPUT_FMT",       W218X_JM_CONTROL_JM_CTL_INPUT_FMT,      W218X_JM_CONTROL_JM_CTL_INPUT_FMT_SHIFT,    w218x_jm_control_fields_jm_ctl_input_fmt_values,    ARRAY_SIZE(w218x_jm_control_fields_jm_ctl_input_fmt_values) },
    { "JM_CTL_FMT_CONV",        W218X_JM_CONTROL_JM_CTL_FMT_CONV,       W218X_JM_CONTROL_JM_CTL_FMT_CONV_SHIFT,     w218x_jm_control_fields_jm_ctl_fmt_conv_values,     ARRAY_SIZE(w218x_jm_control_fields_jm_ctl_fmt_conv_values) },
    { "JM_DECODE_SCALE",        W218X_JM_CONTROL_JM_DECODE_SCALE,       W218X_JM_CONTROL_JM_DECODE_SCALE_SHIFT,     NULL,                                               0 },
    { "JM_CTL_RESTART_FREQ",    W218X_JM_CONTROL_JM_CTL_RESTART_FREQ,   W218X_JM_CONTROL_JM_CTL_RESTART_FREQ_SHIFT, NULL,                                               0 },
    { "JM_CTL_ENABLE_EOI",      W218X_JM_CONTROL_JM_CTL_ENABLE_EOI,     W218X_JM_CONTROL_JM_CTL_ENABLE_EOI_SHIFT,   NULL,                                               0 },
    { "JM_QTABLE_SELECT",       W218X_JM_CONTROL_JM_QTABLE_SELECT,      W218X_JM_CONTROL_JM_QTABLE_SELECT_SHIFT,    NULL,                                               0 },
    { "JM_CTL_WR_WMK",          W218X_JM_CONTROL_JM_CTL_WR_WMK,         W218X_JM_CONTROL_JM_CTL_WR_WMK_SHIFT,       NULL,                                               0 },
    { "JM_CTL_RD_WMK",          W218X_JM_CONTROL_JM_CTL_RD_WMK,         W218X_JM_CONTROL_JM_CTL_RD_WMK_SHIFT,       NULL,                                               0 },
    { "JM_CTL_BIGENDIAN",       W218X_JM_CONTROL_JM_CTL_BIGENDIAN,      W218X_JM_CONTROL_JM_CTL_BIGENDIAN_SHIFT,    NULL,                                               0 },
    { "JM_CTL_AUTO_MS_EN",      W218X_JM_CONTROL_JM_CTL_AUTO_MS_EN,     W218X_JM_CONTROL_JM_CTL_AUTO_MS_EN_SHIFT,   NULL,                                               0 },
    { "UNK26",                  W218X_JM_CONTROL_UNK26,                 W218X_JM_CONTROL_UNK26_SHIFT,               NULL,                                               0 },
};

static const DebugRegField w218x_jm_qtable_fields[] = {
    { "JM_QT_VALUE3",   W218X_JM_QTABLE_JM_QT_VALUE3,   W218X_JM_QTABLE_JM_QT_VALUE3_SHIFT, NULL,   0 },
    { "JM_QT_VALUE2",   W218X_JM_QTABLE_JM_QT_VALUE2,   W218X_JM_QTABLE_JM_QT_VALUE2_SHIFT, NULL,   0 },
    { "JM_QT_VALUE1",   W218X_JM_QTABLE_JM_QT_VALUE1,   W218X_JM_QTABLE_JM_QT_VALUE1_SHIFT, NULL,   0 },
    { "JM_QT_VALUE0",   W218X_JM_QTABLE_JM_QT_VALUE0,   W218X_JM_QTABLE_JM_QT_VALUE0_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_mmreg_c18_fields[] = {
    { "JM_CONTROL", W218X_MMREG_C18_JM_CONTROL, W218X_MMREG_C18_JM_CONTROL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_jm_image_cntrl_fields[] = {
    { "HEIGHT", W218X_JM_IMAGE_CNTRL_HEIGHT,    W218X_JM_IMAGE_CNTRL_HEIGHT_SHIFT,  NULL,   0 },
    { "UNK12",  W218X_JM_IMAGE_CNTRL_UNK12,     W218X_JM_IMAGE_CNTRL_UNK12_SHIFT,   NULL,   0 },
    { "WIDTH",  W218X_JM_IMAGE_CNTRL_WIDTH,     W218X_JM_IMAGE_CNTRL_WIDTH_SHIFT,   NULL,   0 },
    { "UNK28",  W218X_JM_IMAGE_CNTRL_UNK28,     W218X_JM_IMAGE_CNTRL_UNK28_SHIFT,   NULL,   0 },
    { "UNK31",  W218X_JM_IMAGE_CNTRL_UNK31,     W218X_JM_IMAGE_CNTRL_UNK31_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_jm_jpeg_cnt_fields[] = {
    { "JM_JPEG_CNT",    W218X_JM_JPEG_CNT_JM_JPEG_CNT,  W218X_JM_JPEG_CNT_JM_JPEG_CNT_SHIFT,    NULL,   0 },
    { "UNK20",          W218X_JM_JPEG_CNT_UNK20,        W218X_JM_JPEG_CNT_UNK20_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_jm_output_cntl_fields[] = {
    { "UNK0",   W218X_JM_OUTPUT_CNTL_UNK0,  W218X_JM_OUTPUT_CNTL_UNK0_SHIFT,    NULL,   0 },
    { "NV12",   W218X_JM_OUTPUT_CNTL_NV12,  W218X_JM_OUTPUT_CNTL_NV12_SHIFT,    NULL,   0 },
    { "UNK2",   W218X_JM_OUTPUT_CNTL_UNK2,  W218X_JM_OUTPUT_CNTL_UNK2_SHIFT,    NULL,   0 },
};

static const DebugRegValue w218x_dz_cntl_fields_mode_values[] = {
    { "REPEAT",     W218X_DZ_CNTL_MODE_REPEAT },
    { "LINEAR",     W218X_DZ_CNTL_MODE_LINEAR },
    { "SHARP_LUMA", W218X_DZ_CNTL_MODE_SHARP_LUMA },
    { "SHARP",      W218X_DZ_CNTL_MODE_SHARP },
};

static const DebugRegField w218x_dz_cntl_fields[] = {
    { "ZOOM",       W218X_DZ_CNTL_ZOOM,     W218X_DZ_CNTL_ZOOM_SHIFT,       NULL,                               0 },
    { "MODE",       W218X_DZ_CNTL_MODE,     W218X_DZ_CNTL_MODE_SHIFT,       w218x_dz_cntl_fields_mode_values,   ARRAY_SIZE(w218x_dz_cntl_fields_mode_values) },
    { "V_FILTER",   W218X_DZ_CNTL_V_FILTER, W218X_DZ_CNTL_V_FILTER_SHIFT,   NULL,                               0 },
    { "UNK7",       W218X_DZ_CNTL_UNK7,     W218X_DZ_CNTL_UNK7_SHIFT,       NULL,                               0 },
    { "ENABLE",     W218X_DZ_CNTL_ENABLE,   W218X_DZ_CNTL_ENABLE_SHIFT,     NULL,                               0 },
    { "UNK9",       W218X_DZ_CNTL_UNK9,     W218X_DZ_CNTL_UNK9_SHIFT,       NULL,                               0 },
};

static const DebugRegField w218x_mmreg_c2c_fields[] = {
    { "UNK0",   W218X_MMREG_C2C_UNK0,   W218X_MMREG_C2C_UNK0_SHIFT,     NULL,   0 },
    { "UNK6",   W218X_MMREG_C2C_UNK6,   W218X_MMREG_C2C_UNK6_SHIFT,     NULL,   0 },
    { "UNK8",   W218X_MMREG_C2C_UNK8,   W218X_MMREG_C2C_UNK8_SHIFT,     NULL,   0 },
    { "UNK14",  W218X_MMREG_C2C_UNK14,  W218X_MMREG_C2C_UNK14_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_idct_perf_fields[] = {
    { "COUNT",          W218X_IDCT_PERF_COUNT,          W218X_IDCT_PERF_COUNT_SHIFT,        NULL,   0 },
    { "UNK21",          W218X_IDCT_PERF_UNK21,          W218X_IDCT_PERF_UNK21_SHIFT,        NULL,   0 },
    { "COUNT_TYPE",     W218X_IDCT_PERF_COUNT_TYPE,     W218X_IDCT_PERF_COUNT_TYPE_SHIFT,   NULL,   0 },
    { "COUNT_RESET",    W218X_IDCT_PERF_COUNT_RESET,    W218X_IDCT_PERF_COUNT_RESET_SHIFT,  NULL,   0 },
    { "COUNT_EN",       W218X_IDCT_PERF_COUNT_EN,       W218X_IDCT_PERF_COUNT_EN_SHIFT,     NULL,   0 },
    { "TRANS",          W218X_IDCT_PERF_TRANS,          W218X_IDCT_PERF_TRANS_SHIFT,        NULL,   0 },
    { "DPMEM",          W218X_IDCT_PERF_DPMEM,          W218X_IDCT_PERF_DPMEM_SHIFT,        NULL,   0 },
    { "BLMIN",          W218X_IDCT_PERF_BLMIN,          W218X_IDCT_PERF_BLMIN_SHIFT,        NULL,   0 },
};

static const DebugRegValue w218x_idct_control_fields_luma_rd_format_values[] = {
    { "FRAME",          W218X_IDCT_CONTROL_LUMA_RD_FORMAT_FRAME },
    { "SPLIT_FIELDS",   W218X_IDCT_CONTROL_LUMA_RD_FORMAT_SPLIT_FIELDS },
    { "JOIN_FIELDS",    W218X_IDCT_CONTROL_LUMA_RD_FORMAT_JOIN_FIELDS },
};

static const DebugRegValue w218x_idct_control_fields_alt_scan_values[] = {
    { "NONE",       W218X_IDCT_CONTROL_ALT_SCAN_NONE },
    { "HORIZONTAL", W218X_IDCT_CONTROL_ALT_SCAN_HORIZONTAL },
    { "COLUMNS",    W218X_IDCT_CONTROL_ALT_SCAN_COLUMNS },
};

static const DebugRegField w218x_idct_control_fields[] = {
    { "LUMA_RD_FORMAT",     W218X_IDCT_CONTROL_LUMA_RD_FORMAT,      W218X_IDCT_CONTROL_LUMA_RD_FORMAT_SHIFT,    w218x_idct_control_fields_luma_rd_format_values,    ARRAY_SIZE(w218x_idct_control_fields_luma_rd_format_values) },
    { "CHROMA_RD_FORMAT",   W218X_IDCT_CONTROL_CHROMA_RD_FORMAT,    W218X_IDCT_CONTROL_CHROMA_RD_FORMAT_SHIFT,  NULL,                                               0 },
    { "SCAN_PATTERN",       W218X_IDCT_CONTROL_SCAN_PATTERN,        W218X_IDCT_CONTROL_SCAN_PATTERN_SHIFT,      NULL,                                               0 },
    { "INTRA",              W218X_IDCT_CONTROL_INTRA,               W218X_IDCT_CONTROL_INTRA_SHIFT,             NULL,                                               0 },
    { "UNK6",               W218X_IDCT_CONTROL_UNK6,                W218X_IDCT_CONTROL_UNK6_SHIFT,              NULL,                                               0 },
    { "DCT_BYPASS",         W218X_IDCT_CONTROL_DCT_BYPASS,          W218X_IDCT_CONTROL_DCT_BYPASS_SHIFT,        NULL,                                               0 },
    { "SW_RESET",           W218X_IDCT_CONTROL_SW_RESET,            W218X_IDCT_CONTROL_SW_RESET_SHIFT,          NULL,                                               0 },
    { "CONSTREQ",           W218X_IDCT_CONTROL_CONSTREQ,            W218X_IDCT_CONTROL_CONSTREQ_SHIFT,          NULL,                                               0 },
    { "UNK10",              W218X_IDCT_CONTROL_UNK10,               W218X_IDCT_CONTROL_UNK10_SHIFT,             NULL,                                               0 },
    { "ALT_SCAN",           W218X_IDCT_CONTROL_ALT_SCAN,            W218X_IDCT_CONTROL_ALT_SCAN_SHIFT,          w218x_idct_control_fields_alt_scan_values,          ARRAY_SIZE(w218x_idct_control_fields_alt_scan_values) },
    { "OUTPUT_MODE",        W218X_IDCT_CONTROL_OUTPUT_MODE,         W218X_IDCT_CONTROL_OUTPUT_MODE_SHIFT,       NULL,                                               0 },
    { "INTRA_BIAS_DIS",     W218X_IDCT_CONTROL_INTRA_BIAS_DIS,      W218X_IDCT_CONTROL_INTRA_BIAS_DIS_SHIFT,    NULL,                                               0 },
    { "UNK16",              W218X_IDCT_CONTROL_UNK16,               W218X_IDCT_CONTROL_UNK16_SHIFT,             NULL,                                               0 },
};

static const DebugRegField w218x_mmreg_c40_fields[] = {
    { "JM_CONTROL", W218X_MMREG_C40_JM_CONTROL, W218X_MMREG_C40_JM_CONTROL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mmreg_c48_fields[] = {
    { "JM_CONTROL", W218X_MMREG_C48_JM_CONTROL, W218X_MMREG_C48_JM_CONTROL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mmreg_c50_fields[] = {
    { "JM_CONTROL", W218X_MMREG_C50_JM_CONTROL, W218X_MMREG_C50_JM_CONTROL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_mmreg_c58_fields[] = {
    { "JM_CONTROL", W218X_MMREG_C58_JM_CONTROL, W218X_MMREG_C58_JM_CONTROL_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_i2c_cntl_0_fields[] = {
    { "I2C_DONE",       W218X_I2C_CNTL_0_I2C_DONE,      W218X_I2C_CNTL_0_I2C_DONE_SHIFT,        NULL,   0 },
    { "I2C_NACK",       W218X_I2C_CNTL_0_I2C_NACK,      W218X_I2C_CNTL_0_I2C_NACK_SHIFT,        NULL,   0 },
    { "I2C_HALT",       W218X_I2C_CNTL_0_I2C_HALT,      W218X_I2C_CNTL_0_I2C_HALT_SHIFT,        NULL,   0 },
    { "UNK3",           W218X_I2C_CNTL_0_UNK3,          W218X_I2C_CNTL_0_UNK3_SHIFT,            NULL,   0 },
    { "I2C_SOFT_RST",   W218X_I2C_CNTL_0_I2C_SOFT_RST,  W218X_I2C_CNTL_0_I2C_SOFT_RST_SHIFT,    NULL,   0 },
    { "I2C_DRIVE_EN",   W218X_I2C_CNTL_0_I2C_DRIVE_EN,  W218X_I2C_CNTL_0_I2C_DRIVE_EN_SHIFT,    NULL,   0 },
    { "I2C_DRIVE_SEL",  W218X_I2C_CNTL_0_I2C_DRIVE_SEL, W218X_I2C_CNTL_0_I2C_DRIVE_SEL_SHIFT,   NULL,   0 },
    { "I2C_START",      W218X_I2C_CNTL_0_I2C_START,     W218X_I2C_CNTL_0_I2C_START_SHIFT,       NULL,   0 },
    { "I2C_STOP",       W218X_I2C_CNTL_0_I2C_STOP,      W218X_I2C_CNTL_0_I2C_STOP_SHIFT,        NULL,   0 },
    { "I2C_RECEIVE",    W218X_I2C_CNTL_0_I2C_RECEIVE,   W218X_I2C_CNTL_0_I2C_RECEIVE_SHIFT,     NULL,   0 },
    { "I2C_ABORT",      W218X_I2C_CNTL_0_I2C_ABORT,     W218X_I2C_CNTL_0_I2C_ABORT_SHIFT,       NULL,   0 },
    { "I2C_GO",         W218X_I2C_CNTL_0_I2C_GO,        W218X_I2C_CNTL_0_I2C_GO_SHIFT,          NULL,   0 },
    { "UNK13",          W218X_I2C_CNTL_0_UNK13,         W218X_I2C_CNTL_0_UNK13_SHIFT,           NULL,   0 },
    { "I2C_PRESCALE",   W218X_I2C_CNTL_0_I2C_PRESCALE,  W218X_I2C_CNTL_0_I2C_PRESCALE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_i2c_cntl_1_fields[] = {
    { "I2C_DATA_COUNT", W218X_I2C_CNTL_1_I2C_DATA_COUNT,    W218X_I2C_CNTL_1_I2C_DATA_COUNT_SHIFT,  NULL,   0 },
    { "UNK5",           W218X_I2C_CNTL_1_UNK5,              W218X_I2C_CNTL_1_UNK5_SHIFT,            NULL,   0 },
    { "I2C_ADDR_COUNT", W218X_I2C_CNTL_1_I2C_ADDR_COUNT,    W218X_I2C_CNTL_1_I2C_ADDR_COUNT_SHIFT,  NULL,   0 },
    { "UNK11",          W218X_I2C_CNTL_1_UNK11,             W218X_I2C_CNTL_1_UNK11_SHIFT,           NULL,   0 },
    { "I2C_SEL",        W218X_I2C_CNTL_1_I2C_SEL,           W218X_I2C_CNTL_1_I2C_SEL_SHIFT,         NULL,   0 },
    { "UNK17",          W218X_I2C_CNTL_1_UNK17,             W218X_I2C_CNTL_1_UNK17_SHIFT,           NULL,   0 },
    { "I2C_ACK_WAIT",   W218X_I2C_CNTL_1_I2C_ACK_WAIT,      W218X_I2C_CNTL_1_I2C_ACK_WAIT_SHIFT,    NULL,   0 },
    { "I2C_ACK_COUNT",  W218X_I2C_CNTL_1_I2C_ACK_COUNT,     W218X_I2C_CNTL_1_I2C_ACK_COUNT_SHIFT,   NULL,   0 },
    { "I2C_TIME_LIMIT", W218X_I2C_CNTL_1_I2C_TIME_LIMIT,    W218X_I2C_CNTL_1_I2C_TIME_LIMIT_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_i2c_data_fields[] = {
    { "I2C_DATA",   W218X_I2C_DATA_I2C_DATA,    W218X_I2C_DATA_I2C_DATA_SHIFT,  NULL,   0 },
    { "UNK8",       W218X_I2C_DATA_UNK8,        W218X_I2C_DATA_UNK8_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_i2c_pad_fields[] = {
    { "I2C_SRN",    W218X_I2C_PAD_I2C_SRN,      W218X_I2C_PAD_I2C_SRN_SHIFT,    NULL,   0 },
    { "I2C_SRP",    W218X_I2C_PAD_I2C_SRP,      W218X_I2C_PAD_I2C_SRP_SHIFT,    NULL,   0 },
    { "I2C_SP",     W218X_I2C_PAD_I2C_SP,       W218X_I2C_PAD_I2C_SP_SHIFT,     NULL,   0 },
    { "I2C_SN",     W218X_I2C_PAD_I2C_SN,       W218X_I2C_PAD_I2C_SN_SHIFT,     NULL,   0 },
    { "I2C_SCHMEN", W218X_I2C_PAD_I2C_SCHMEN,   W218X_I2C_PAD_I2C_SCHMEN_SHIFT, NULL,   0 },
    { "UNK11",      W218X_I2C_PAD_UNK11,        W218X_I2C_PAD_UNK11_SHIFT,      NULL,   0 },
    { "UNK12",      W218X_I2C_PAD_UNK12,        W218X_I2C_PAD_UNK12_SHIFT,      NULL,   0 },
    { "UNK13",      W218X_I2C_PAD_UNK13,        W218X_I2C_PAD_UNK13_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_unk00_fields[] = {
    { "UNK0",   W218X_DSP0_CTRL_UNK00_UNK0,     W218X_DSP0_CTRL_UNK00_UNK0_SHIFT,   NULL,   0 },
    { "UNK14",  W218X_DSP0_CTRL_UNK00_UNK14,    W218X_DSP0_CTRL_UNK00_UNK14_SHIFT,  NULL,   0 },
    { "UNK15",  W218X_DSP0_CTRL_UNK00_UNK15,    W218X_DSP0_CTRL_UNK00_UNK15_SHIFT,  NULL,   0 },
    { "UNK26",  W218X_DSP0_CTRL_UNK00_UNK26,    W218X_DSP0_CTRL_UNK00_UNK26_SHIFT,  NULL,   0 },
    { "UNK27",  W218X_DSP0_CTRL_UNK00_UNK27,    W218X_DSP0_CTRL_UNK00_UNK27_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_unk04_fields[] = {
    { "UNK0",   W218X_DSP0_CTRL_UNK04_UNK0, W218X_DSP0_CTRL_UNK04_UNK0_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_int_enable_fields[] = {
    { "UNMAPPED_ACCESS",    W218X_DSP0_CTRL_INT_ENABLE_UNMAPPED_ACCESS, W218X_DSP0_CTRL_INT_ENABLE_UNMAPPED_ACCESS_SHIFT,   NULL,   0 },
    { "MEMORY_READ",        W218X_DSP0_CTRL_INT_ENABLE_MEMORY_READ,     W218X_DSP0_CTRL_INT_ENABLE_MEMORY_READ_SHIFT,       NULL,   0 },
    { "MEMORY_WRITE",       W218X_DSP0_CTRL_INT_ENABLE_MEMORY_WRITE,    W218X_DSP0_CTRL_INT_ENABLE_MEMORY_WRITE_SHIFT,      NULL,   0 },
    { "UNK3",               W218X_DSP0_CTRL_INT_ENABLE_UNK3,            W218X_DSP0_CTRL_INT_ENABLE_UNK3_SHIFT,              NULL,   0 },
    { "DOORBELL",           W218X_DSP0_CTRL_INT_ENABLE_DOORBELL,        W218X_DSP0_CTRL_INT_ENABLE_DOORBELL_SHIFT,          NULL,   0 },
    { "UNK1C_ZERO",         W218X_DSP0_CTRL_INT_ENABLE_UNK1C_ZERO,      W218X_DSP0_CTRL_INT_ENABLE_UNK1C_ZERO_SHIFT,        NULL,   0 },
    { "UNK6",               W218X_DSP0_CTRL_INT_ENABLE_UNK6,            W218X_DSP0_CTRL_INT_ENABLE_UNK6_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_int_status_fields[] = {
    { "UNMAPPED_ACCESS",    W218X_DSP0_CTRL_INT_STATUS_UNMAPPED_ACCESS, W218X_DSP0_CTRL_INT_STATUS_UNMAPPED_ACCESS_SHIFT,   NULL,   0 },
    { "MEMORY_READ",        W218X_DSP0_CTRL_INT_STATUS_MEMORY_READ,     W218X_DSP0_CTRL_INT_STATUS_MEMORY_READ_SHIFT,       NULL,   0 },
    { "MEMORY_WRITE",       W218X_DSP0_CTRL_INT_STATUS_MEMORY_WRITE,    W218X_DSP0_CTRL_INT_STATUS_MEMORY_WRITE_SHIFT,      NULL,   0 },
    { "UNK3",               W218X_DSP0_CTRL_INT_STATUS_UNK3,            W218X_DSP0_CTRL_INT_STATUS_UNK3_SHIFT,              NULL,   0 },
    { "DOORBELL",           W218X_DSP0_CTRL_INT_STATUS_DOORBELL,        W218X_DSP0_CTRL_INT_STATUS_DOORBELL_SHIFT,          NULL,   0 },
    { "UNK1C_ZERO",         W218X_DSP0_CTRL_INT_STATUS_UNK1C_ZERO,      W218X_DSP0_CTRL_INT_STATUS_UNK1C_ZERO_SHIFT,        NULL,   0 },
    { "UNK6",               W218X_DSP0_CTRL_INT_STATUS_UNK6,            W218X_DSP0_CTRL_INT_STATUS_UNK6_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_doorbell_fields[] = {
    { "VALUE",  W218X_DSP0_CTRL_DOORBELL_VALUE, W218X_DSP0_CTRL_DOORBELL_VALUE_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_run_fields[] = {
    { "RUN",    W218X_DSP0_CTRL_RUN_RUN,    W218X_DSP0_CTRL_RUN_RUN_SHIFT,  NULL,   0 },
    { "UNK1",   W218X_DSP0_CTRL_RUN_UNK1,   W218X_DSP0_CTRL_RUN_UNK1_SHIFT, NULL,   0 },
    { "HALT",   W218X_DSP0_CTRL_RUN_HALT,   W218X_DSP0_CTRL_RUN_HALT_SHIFT, NULL,   0 },
    { "UNK3",   W218X_DSP0_CTRL_RUN_UNK3,   W218X_DSP0_CTRL_RUN_UNK3_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_unk18_fields[] = {
    { "UNK0",       W218X_DSP0_CTRL_UNK18_UNK0,     W218X_DSP0_CTRL_UNK18_UNK0_SHIFT,       NULL,   0 },
    { "UNK3",       W218X_DSP0_CTRL_UNK18_UNK3,     W218X_DSP0_CTRL_UNK18_UNK3_SHIFT,       NULL,   0 },
    { "UNK8",       W218X_DSP0_CTRL_UNK18_UNK8,     W218X_DSP0_CTRL_UNK18_UNK8_SHIFT,       NULL,   0 },
    { "UNK9",       W218X_DSP0_CTRL_UNK18_UNK9,     W218X_DSP0_CTRL_UNK18_UNK9_SHIFT,       NULL,   0 },
    { "RELEASED",   W218X_DSP0_CTRL_UNK18_RELEASED, W218X_DSP0_CTRL_UNK18_RELEASED_SHIFT,   NULL,   0 },
    { "UNK17",      W218X_DSP0_CTRL_UNK18_UNK17,    W218X_DSP0_CTRL_UNK18_UNK17_SHIFT,      NULL,   0 },
    { "UNK20",      W218X_DSP0_CTRL_UNK18_UNK20,    W218X_DSP0_CTRL_UNK18_UNK20_SHIFT,      NULL,   0 },
    { "UNK23",      W218X_DSP0_CTRL_UNK18_UNK23,    W218X_DSP0_CTRL_UNK18_UNK23_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_dsp0_ctrl_unk1c_fields[] = {
    { "UNK0",   W218X_DSP0_CTRL_UNK1C_UNK0,     W218X_DSP0_CTRL_UNK1C_UNK0_SHIFT,   NULL,   0 },
    { "UNK5",   W218X_DSP0_CTRL_UNK1C_UNK5,     W218X_DSP0_CTRL_UNK1C_UNK5_SHIFT,   NULL,   0 },
    { "UNK8",   W218X_DSP0_CTRL_UNK1C_UNK8,     W218X_DSP0_CTRL_UNK1C_UNK8_SHIFT,   NULL,   0 },
    { "UNK16",  W218X_DSP0_CTRL_UNK1C_UNK16,    W218X_DSP0_CTRL_UNK1C_UNK16_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp0_mailbox_fields[] = {
    { "DATA",   W218X_DSP0_MAILBOX_DATA,    W218X_DSP0_MAILBOX_DATA_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_offset0_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_OFFSET0_UNK0,  W218X_DSP0_PMB_CACHE_OFFSET0_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP0_PMB_CACHE_OFFSET0_ADDR,  W218X_DSP0_PMB_CACHE_OFFSET0_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_OFFSET0_UNK24, W218X_DSP0_PMB_CACHE_OFFSET0_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_size0_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_SIZE0_UNK0,    W218X_DSP0_PMB_CACHE_SIZE0_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP0_PMB_CACHE_SIZE0_SIZE,    W218X_DSP0_PMB_CACHE_SIZE0_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_SIZE0_UNK24,   W218X_DSP0_PMB_CACHE_SIZE0_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_offset1_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_OFFSET1_UNK0,  W218X_DSP0_PMB_CACHE_OFFSET1_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP0_PMB_CACHE_OFFSET1_ADDR,  W218X_DSP0_PMB_CACHE_OFFSET1_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_OFFSET1_UNK24, W218X_DSP0_PMB_CACHE_OFFSET1_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_size1_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_SIZE1_UNK0,    W218X_DSP0_PMB_CACHE_SIZE1_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP0_PMB_CACHE_SIZE1_SIZE,    W218X_DSP0_PMB_CACHE_SIZE1_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_SIZE1_UNK24,   W218X_DSP0_PMB_CACHE_SIZE1_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_offset2_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_OFFSET2_UNK0,  W218X_DSP0_PMB_CACHE_OFFSET2_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP0_PMB_CACHE_OFFSET2_ADDR,  W218X_DSP0_PMB_CACHE_OFFSET2_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_OFFSET2_UNK24, W218X_DSP0_PMB_CACHE_OFFSET2_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_size2_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_SIZE2_UNK0,    W218X_DSP0_PMB_CACHE_SIZE2_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP0_PMB_CACHE_SIZE2_SIZE,    W218X_DSP0_PMB_CACHE_SIZE2_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_SIZE2_UNK24,   W218X_DSP0_PMB_CACHE_SIZE2_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_offset3_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_OFFSET3_UNK0,  W218X_DSP0_PMB_CACHE_OFFSET3_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP0_PMB_CACHE_OFFSET3_ADDR,  W218X_DSP0_PMB_CACHE_OFFSET3_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_OFFSET3_UNK24, W218X_DSP0_PMB_CACHE_OFFSET3_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_cache_size3_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_CACHE_SIZE3_UNK0,    W218X_DSP0_PMB_CACHE_SIZE3_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP0_PMB_CACHE_SIZE3_SIZE,    W218X_DSP0_PMB_CACHE_SIZE3_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_CACHE_SIZE3_UNK24,   W218X_DSP0_PMB_CACHE_SIZE3_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_noncache_offset0_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK0,   W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK0_SHIFT,     NULL,   0 },
    { "ADDR",   W218X_DSP0_PMB_NONCACHE_OFFSET0_ADDR,   W218X_DSP0_PMB_NONCACHE_OFFSET0_ADDR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK24,  W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_noncache_size0_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_NONCACHE_SIZE0_UNK0,     W218X_DSP0_PMB_NONCACHE_SIZE0_UNK0_SHIFT,   NULL,   0 },
    { "SIZE",   W218X_DSP0_PMB_NONCACHE_SIZE0_SIZE,     W218X_DSP0_PMB_NONCACHE_SIZE0_SIZE_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_NONCACHE_SIZE0_UNK24,    W218X_DSP0_PMB_NONCACHE_SIZE0_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_noncache_offset1_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK0,   W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK0_SHIFT,     NULL,   0 },
    { "ADDR",   W218X_DSP0_PMB_NONCACHE_OFFSET1_ADDR,   W218X_DSP0_PMB_NONCACHE_OFFSET1_ADDR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK24,  W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_noncache_size1_fields[] = {
    { "UNK0",   W218X_DSP0_PMB_NONCACHE_SIZE1_UNK0,     W218X_DSP0_PMB_NONCACHE_SIZE1_UNK0_SHIFT,   NULL,   0 },
    { "SIZE",   W218X_DSP0_PMB_NONCACHE_SIZE1_SIZE,     W218X_DSP0_PMB_NONCACHE_SIZE1_SIZE_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_DSP0_PMB_NONCACHE_SIZE1_UNK24,    W218X_DSP0_PMB_NONCACHE_SIZE1_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp0_pmb_access_delay_fields[] = {
    { "DELAY0", W218X_DSP0_PMB_ACCESS_DELAY_DELAY0, W218X_DSP0_PMB_ACCESS_DELAY_DELAY0_SHIFT,   NULL,   0 },
    { "UNK10",  W218X_DSP0_PMB_ACCESS_DELAY_UNK10,  W218X_DSP0_PMB_ACCESS_DELAY_UNK10_SHIFT,    NULL,   0 },
    { "DELAY1", W218X_DSP0_PMB_ACCESS_DELAY_DELAY1, W218X_DSP0_PMB_ACCESS_DELAY_DELAY1_SHIFT,   NULL,   0 },
    { "UNK30",  W218X_DSP0_PMB_ACCESS_DELAY_UNK30,  W218X_DSP0_PMB_ACCESS_DELAY_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp0_semaphore_fields[] = {
    { "LOCKED", W218X_DSP0_SEMAPHORE_LOCKED,    W218X_DSP0_SEMAPHORE_LOCKED_SHIFT,  NULL,   0 },
    { "UNK1",   W218X_DSP0_SEMAPHORE_UNK1,      W218X_DSP0_SEMAPHORE_UNK1_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_unk00_fields[] = {
    { "UNK0",       W218X_DSP0_DEBUG_UNK00_UNK0,        W218X_DSP0_DEBUG_UNK00_UNK0_SHIFT,      NULL,   0 },
    { "LOAD_WAIT",  W218X_DSP0_DEBUG_UNK00_LOAD_WAIT,   W218X_DSP0_DEBUG_UNK00_LOAD_WAIT_SHIFT, NULL,   0 },
    { "UNK3",       W218X_DSP0_DEBUG_UNK00_UNK3,        W218X_DSP0_DEBUG_UNK00_UNK3_SHIFT,      NULL,   0 },
    { "DEST",       W218X_DSP0_DEBUG_UNK00_DEST,        W218X_DSP0_DEBUG_UNK00_DEST_SHIFT,      NULL,   0 },
    { "UNK10",      W218X_DSP0_DEBUG_UNK00_UNK10,       W218X_DSP0_DEBUG_UNK00_UNK10_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_trace_data_fields[] = {
    { "DATA",   W218X_DSP0_DEBUG_TRACE_DATA_DATA,   W218X_DSP0_DEBUG_TRACE_DATA_DATA_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_pc_fetch_fields[] = {
    { "PC", W218X_DSP0_DEBUG_PC_FETCH_PC,   W218X_DSP0_DEBUG_PC_FETCH_PC_SHIFT, NULL,   0 },
};

static const DebugRegValue w218x_dsp0_debug_unk20_fields_state_values[] = {
    { "WAIT",   W218X_DSP0_DEBUG_UNK20_STATE_WAIT },
    { "RUN",    W218X_DSP0_DEBUG_UNK20_STATE_RUN },
};

static const DebugRegField w218x_dsp0_debug_unk20_fields[] = {
    { "INST",   W218X_DSP0_DEBUG_UNK20_INST,    W218X_DSP0_DEBUG_UNK20_INST_SHIFT,  NULL,                                       0 },
    { "STATE",  W218X_DSP0_DEBUG_UNK20_STATE,   W218X_DSP0_DEBUG_UNK20_STATE_SHIFT, w218x_dsp0_debug_unk20_fields_state_values, ARRAY_SIZE(w218x_dsp0_debug_unk20_fields_state_values) },
    { "UNK26",  W218X_DSP0_DEBUG_UNK20_UNK26,   W218X_DSP0_DEBUG_UNK20_UNK26_SHIFT, NULL,                                       0 },
};

static const DebugRegField w218x_dsp0_debug_pc_execute_fields[] = {
    { "PC", W218X_DSP0_DEBUG_PC_EXECUTE_PC, W218X_DSP0_DEBUG_PC_EXECUTE_PC_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_fetch_addr_fields[] = {
    { "ADDR",       W218X_DSP0_DEBUG_FETCH_ADDR_ADDR,       W218X_DSP0_DEBUG_FETCH_ADDR_ADDR_SHIFT,     NULL,   0 },
    { "IS_WRITE",   W218X_DSP0_DEBUG_FETCH_ADDR_IS_WRITE,   W218X_DSP0_DEBUG_FETCH_ADDR_IS_WRITE_SHIFT, NULL,   0 },
    { "UNK25",      W218X_DSP0_DEBUG_FETCH_ADDR_UNK25,      W218X_DSP0_DEBUG_FETCH_ADDR_UNK25_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_unk34_fields[] = {
    { "UNK0",       W218X_DSP0_DEBUG_UNK34_UNK0,        W218X_DSP0_DEBUG_UNK34_UNK0_SHIFT,          NULL,   0 },
    { "UNK2",       W218X_DSP0_DEBUG_UNK34_UNK2,        W218X_DSP0_DEBUG_UNK34_UNK2_SHIFT,          NULL,   0 },
    { "READ_COUNT", W218X_DSP0_DEBUG_UNK34_READ_COUNT,  W218X_DSP0_DEBUG_UNK34_READ_COUNT_SHIFT,    NULL,   0 },
    { "UNK11",      W218X_DSP0_DEBUG_UNK34_UNK11,       W218X_DSP0_DEBUG_UNK34_UNK11_SHIFT,         NULL,   0 },
    { "UNK12",      W218X_DSP0_DEBUG_UNK34_UNK12,       W218X_DSP0_DEBUG_UNK34_UNK12_SHIFT,         NULL,   0 },
    { "UNK15",      W218X_DSP0_DEBUG_UNK34_UNK15,       W218X_DSP0_DEBUG_UNK34_UNK15_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_bus_addr_fields[] = {
    { "ADDR",   W218X_DSP0_DEBUG_BUS_ADDR_ADDR, W218X_DSP0_DEBUG_BUS_ADDR_ADDR_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp0_debug_unk3c_fields[] = {
    { "UNK0",   W218X_DSP0_DEBUG_UNK3C_UNK0,    W218X_DSP0_DEBUG_UNK3C_UNK0_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_timer_count_fields[] = {
    { "COUNT",  W218X_TIMER_COUNT_COUNT,    W218X_TIMER_COUNT_COUNT_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_timer_period_fields[] = {
    { "PERIOD", W218X_TIMER_PERIOD_PERIOD,  W218X_TIMER_PERIOD_PERIOD_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_timer_cntl_fields[] = {
    { "TIMER_EN",   W218X_TIMER_CNTL_TIMER_EN,  W218X_TIMER_CNTL_TIMER_EN_SHIFT,    NULL,   0 },
    { "UNK1",       W218X_TIMER_CNTL_UNK1,      W218X_TIMER_CNTL_UNK1_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_unk00_fields[] = {
    { "UNK0",   W218X_DSP1_CTRL_UNK00_UNK0,     W218X_DSP1_CTRL_UNK00_UNK0_SHIFT,   NULL,   0 },
    { "UNK14",  W218X_DSP1_CTRL_UNK00_UNK14,    W218X_DSP1_CTRL_UNK00_UNK14_SHIFT,  NULL,   0 },
    { "UNK15",  W218X_DSP1_CTRL_UNK00_UNK15,    W218X_DSP1_CTRL_UNK00_UNK15_SHIFT,  NULL,   0 },
    { "UNK26",  W218X_DSP1_CTRL_UNK00_UNK26,    W218X_DSP1_CTRL_UNK00_UNK26_SHIFT,  NULL,   0 },
    { "UNK27",  W218X_DSP1_CTRL_UNK00_UNK27,    W218X_DSP1_CTRL_UNK00_UNK27_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_unk04_fields[] = {
    { "UNK0",   W218X_DSP1_CTRL_UNK04_UNK0, W218X_DSP1_CTRL_UNK04_UNK0_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_int_enable_fields[] = {
    { "UNMAPPED_ACCESS",    W218X_DSP1_CTRL_INT_ENABLE_UNMAPPED_ACCESS, W218X_DSP1_CTRL_INT_ENABLE_UNMAPPED_ACCESS_SHIFT,   NULL,   0 },
    { "MEMORY_READ",        W218X_DSP1_CTRL_INT_ENABLE_MEMORY_READ,     W218X_DSP1_CTRL_INT_ENABLE_MEMORY_READ_SHIFT,       NULL,   0 },
    { "MEMORY_WRITE",       W218X_DSP1_CTRL_INT_ENABLE_MEMORY_WRITE,    W218X_DSP1_CTRL_INT_ENABLE_MEMORY_WRITE_SHIFT,      NULL,   0 },
    { "UNK3",               W218X_DSP1_CTRL_INT_ENABLE_UNK3,            W218X_DSP1_CTRL_INT_ENABLE_UNK3_SHIFT,              NULL,   0 },
    { "DOORBELL",           W218X_DSP1_CTRL_INT_ENABLE_DOORBELL,        W218X_DSP1_CTRL_INT_ENABLE_DOORBELL_SHIFT,          NULL,   0 },
    { "UNK1C_ZERO",         W218X_DSP1_CTRL_INT_ENABLE_UNK1C_ZERO,      W218X_DSP1_CTRL_INT_ENABLE_UNK1C_ZERO_SHIFT,        NULL,   0 },
    { "UNK6",               W218X_DSP1_CTRL_INT_ENABLE_UNK6,            W218X_DSP1_CTRL_INT_ENABLE_UNK6_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_int_status_fields[] = {
    { "UNMAPPED_ACCESS",    W218X_DSP1_CTRL_INT_STATUS_UNMAPPED_ACCESS, W218X_DSP1_CTRL_INT_STATUS_UNMAPPED_ACCESS_SHIFT,   NULL,   0 },
    { "MEMORY_READ",        W218X_DSP1_CTRL_INT_STATUS_MEMORY_READ,     W218X_DSP1_CTRL_INT_STATUS_MEMORY_READ_SHIFT,       NULL,   0 },
    { "MEMORY_WRITE",       W218X_DSP1_CTRL_INT_STATUS_MEMORY_WRITE,    W218X_DSP1_CTRL_INT_STATUS_MEMORY_WRITE_SHIFT,      NULL,   0 },
    { "UNK3",               W218X_DSP1_CTRL_INT_STATUS_UNK3,            W218X_DSP1_CTRL_INT_STATUS_UNK3_SHIFT,              NULL,   0 },
    { "DOORBELL",           W218X_DSP1_CTRL_INT_STATUS_DOORBELL,        W218X_DSP1_CTRL_INT_STATUS_DOORBELL_SHIFT,          NULL,   0 },
    { "UNK1C_ZERO",         W218X_DSP1_CTRL_INT_STATUS_UNK1C_ZERO,      W218X_DSP1_CTRL_INT_STATUS_UNK1C_ZERO_SHIFT,        NULL,   0 },
    { "UNK6",               W218X_DSP1_CTRL_INT_STATUS_UNK6,            W218X_DSP1_CTRL_INT_STATUS_UNK6_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_doorbell_fields[] = {
    { "VALUE",  W218X_DSP1_CTRL_DOORBELL_VALUE, W218X_DSP1_CTRL_DOORBELL_VALUE_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_run_fields[] = {
    { "RUN",    W218X_DSP1_CTRL_RUN_RUN,    W218X_DSP1_CTRL_RUN_RUN_SHIFT,  NULL,   0 },
    { "UNK1",   W218X_DSP1_CTRL_RUN_UNK1,   W218X_DSP1_CTRL_RUN_UNK1_SHIFT, NULL,   0 },
    { "HALT",   W218X_DSP1_CTRL_RUN_HALT,   W218X_DSP1_CTRL_RUN_HALT_SHIFT, NULL,   0 },
    { "UNK3",   W218X_DSP1_CTRL_RUN_UNK3,   W218X_DSP1_CTRL_RUN_UNK3_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_unk18_fields[] = {
    { "UNK0",       W218X_DSP1_CTRL_UNK18_UNK0,     W218X_DSP1_CTRL_UNK18_UNK0_SHIFT,       NULL,   0 },
    { "UNK3",       W218X_DSP1_CTRL_UNK18_UNK3,     W218X_DSP1_CTRL_UNK18_UNK3_SHIFT,       NULL,   0 },
    { "UNK8",       W218X_DSP1_CTRL_UNK18_UNK8,     W218X_DSP1_CTRL_UNK18_UNK8_SHIFT,       NULL,   0 },
    { "UNK9",       W218X_DSP1_CTRL_UNK18_UNK9,     W218X_DSP1_CTRL_UNK18_UNK9_SHIFT,       NULL,   0 },
    { "RELEASED",   W218X_DSP1_CTRL_UNK18_RELEASED, W218X_DSP1_CTRL_UNK18_RELEASED_SHIFT,   NULL,   0 },
    { "UNK17",      W218X_DSP1_CTRL_UNK18_UNK17,    W218X_DSP1_CTRL_UNK18_UNK17_SHIFT,      NULL,   0 },
    { "UNK20",      W218X_DSP1_CTRL_UNK18_UNK20,    W218X_DSP1_CTRL_UNK18_UNK20_SHIFT,      NULL,   0 },
    { "UNK23",      W218X_DSP1_CTRL_UNK18_UNK23,    W218X_DSP1_CTRL_UNK18_UNK23_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_dsp1_ctrl_unk1c_fields[] = {
    { "UNK0",   W218X_DSP1_CTRL_UNK1C_UNK0,     W218X_DSP1_CTRL_UNK1C_UNK0_SHIFT,   NULL,   0 },
    { "UNK5",   W218X_DSP1_CTRL_UNK1C_UNK5,     W218X_DSP1_CTRL_UNK1C_UNK5_SHIFT,   NULL,   0 },
    { "UNK8",   W218X_DSP1_CTRL_UNK1C_UNK8,     W218X_DSP1_CTRL_UNK1C_UNK8_SHIFT,   NULL,   0 },
    { "UNK16",  W218X_DSP1_CTRL_UNK1C_UNK16,    W218X_DSP1_CTRL_UNK1C_UNK16_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp1_mailbox_fields[] = {
    { "DATA",   W218X_DSP1_MAILBOX_DATA,    W218X_DSP1_MAILBOX_DATA_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_offset0_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_OFFSET0_UNK0,  W218X_DSP1_PMB_CACHE_OFFSET0_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP1_PMB_CACHE_OFFSET0_ADDR,  W218X_DSP1_PMB_CACHE_OFFSET0_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_OFFSET0_UNK24, W218X_DSP1_PMB_CACHE_OFFSET0_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_size0_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_SIZE0_UNK0,    W218X_DSP1_PMB_CACHE_SIZE0_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP1_PMB_CACHE_SIZE0_SIZE,    W218X_DSP1_PMB_CACHE_SIZE0_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_SIZE0_UNK24,   W218X_DSP1_PMB_CACHE_SIZE0_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_offset1_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_OFFSET1_UNK0,  W218X_DSP1_PMB_CACHE_OFFSET1_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP1_PMB_CACHE_OFFSET1_ADDR,  W218X_DSP1_PMB_CACHE_OFFSET1_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_OFFSET1_UNK24, W218X_DSP1_PMB_CACHE_OFFSET1_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_size1_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_SIZE1_UNK0,    W218X_DSP1_PMB_CACHE_SIZE1_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP1_PMB_CACHE_SIZE1_SIZE,    W218X_DSP1_PMB_CACHE_SIZE1_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_SIZE1_UNK24,   W218X_DSP1_PMB_CACHE_SIZE1_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_offset2_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_OFFSET2_UNK0,  W218X_DSP1_PMB_CACHE_OFFSET2_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP1_PMB_CACHE_OFFSET2_ADDR,  W218X_DSP1_PMB_CACHE_OFFSET2_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_OFFSET2_UNK24, W218X_DSP1_PMB_CACHE_OFFSET2_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_size2_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_SIZE2_UNK0,    W218X_DSP1_PMB_CACHE_SIZE2_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP1_PMB_CACHE_SIZE2_SIZE,    W218X_DSP1_PMB_CACHE_SIZE2_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_SIZE2_UNK24,   W218X_DSP1_PMB_CACHE_SIZE2_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_offset3_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_OFFSET3_UNK0,  W218X_DSP1_PMB_CACHE_OFFSET3_UNK0_SHIFT,    NULL,   0 },
    { "ADDR",   W218X_DSP1_PMB_CACHE_OFFSET3_ADDR,  W218X_DSP1_PMB_CACHE_OFFSET3_ADDR_SHIFT,    NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_OFFSET3_UNK24, W218X_DSP1_PMB_CACHE_OFFSET3_UNK24_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_cache_size3_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_CACHE_SIZE3_UNK0,    W218X_DSP1_PMB_CACHE_SIZE3_UNK0_SHIFT,  NULL,   0 },
    { "SIZE",   W218X_DSP1_PMB_CACHE_SIZE3_SIZE,    W218X_DSP1_PMB_CACHE_SIZE3_SIZE_SHIFT,  NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_CACHE_SIZE3_UNK24,   W218X_DSP1_PMB_CACHE_SIZE3_UNK24_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_noncache_offset0_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK0,   W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK0_SHIFT,     NULL,   0 },
    { "ADDR",   W218X_DSP1_PMB_NONCACHE_OFFSET0_ADDR,   W218X_DSP1_PMB_NONCACHE_OFFSET0_ADDR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK24,  W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_noncache_size0_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_NONCACHE_SIZE0_UNK0,     W218X_DSP1_PMB_NONCACHE_SIZE0_UNK0_SHIFT,   NULL,   0 },
    { "SIZE",   W218X_DSP1_PMB_NONCACHE_SIZE0_SIZE,     W218X_DSP1_PMB_NONCACHE_SIZE0_SIZE_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_NONCACHE_SIZE0_UNK24,    W218X_DSP1_PMB_NONCACHE_SIZE0_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_noncache_offset1_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK0,   W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK0_SHIFT,     NULL,   0 },
    { "ADDR",   W218X_DSP1_PMB_NONCACHE_OFFSET1_ADDR,   W218X_DSP1_PMB_NONCACHE_OFFSET1_ADDR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK24,  W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_noncache_size1_fields[] = {
    { "UNK0",   W218X_DSP1_PMB_NONCACHE_SIZE1_UNK0,     W218X_DSP1_PMB_NONCACHE_SIZE1_UNK0_SHIFT,   NULL,   0 },
    { "SIZE",   W218X_DSP1_PMB_NONCACHE_SIZE1_SIZE,     W218X_DSP1_PMB_NONCACHE_SIZE1_SIZE_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_DSP1_PMB_NONCACHE_SIZE1_UNK24,    W218X_DSP1_PMB_NONCACHE_SIZE1_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dsp1_pmb_access_delay_fields[] = {
    { "DELAY0", W218X_DSP1_PMB_ACCESS_DELAY_DELAY0, W218X_DSP1_PMB_ACCESS_DELAY_DELAY0_SHIFT,   NULL,   0 },
    { "UNK10",  W218X_DSP1_PMB_ACCESS_DELAY_UNK10,  W218X_DSP1_PMB_ACCESS_DELAY_UNK10_SHIFT,    NULL,   0 },
    { "DELAY1", W218X_DSP1_PMB_ACCESS_DELAY_DELAY1, W218X_DSP1_PMB_ACCESS_DELAY_DELAY1_SHIFT,   NULL,   0 },
    { "UNK30",  W218X_DSP1_PMB_ACCESS_DELAY_UNK30,  W218X_DSP1_PMB_ACCESS_DELAY_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp1_semaphore_fields[] = {
    { "LOCKED", W218X_DSP1_SEMAPHORE_LOCKED,    W218X_DSP1_SEMAPHORE_LOCKED_SHIFT,  NULL,   0 },
    { "UNK1",   W218X_DSP1_SEMAPHORE_UNK1,      W218X_DSP1_SEMAPHORE_UNK1_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_unk00_fields[] = {
    { "UNK0",       W218X_DSP1_DEBUG_UNK00_UNK0,        W218X_DSP1_DEBUG_UNK00_UNK0_SHIFT,      NULL,   0 },
    { "LOAD_WAIT",  W218X_DSP1_DEBUG_UNK00_LOAD_WAIT,   W218X_DSP1_DEBUG_UNK00_LOAD_WAIT_SHIFT, NULL,   0 },
    { "UNK3",       W218X_DSP1_DEBUG_UNK00_UNK3,        W218X_DSP1_DEBUG_UNK00_UNK3_SHIFT,      NULL,   0 },
    { "DEST",       W218X_DSP1_DEBUG_UNK00_DEST,        W218X_DSP1_DEBUG_UNK00_DEST_SHIFT,      NULL,   0 },
    { "UNK10",      W218X_DSP1_DEBUG_UNK00_UNK10,       W218X_DSP1_DEBUG_UNK00_UNK10_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_trace_data_fields[] = {
    { "DATA",   W218X_DSP1_DEBUG_TRACE_DATA_DATA,   W218X_DSP1_DEBUG_TRACE_DATA_DATA_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_pc_fetch_fields[] = {
    { "PC", W218X_DSP1_DEBUG_PC_FETCH_PC,   W218X_DSP1_DEBUG_PC_FETCH_PC_SHIFT, NULL,   0 },
};

static const DebugRegValue w218x_dsp1_debug_unk20_fields_state_values[] = {
    { "WAIT",   W218X_DSP1_DEBUG_UNK20_STATE_WAIT },
    { "RUN",    W218X_DSP1_DEBUG_UNK20_STATE_RUN },
};

static const DebugRegField w218x_dsp1_debug_unk20_fields[] = {
    { "INST",   W218X_DSP1_DEBUG_UNK20_INST,    W218X_DSP1_DEBUG_UNK20_INST_SHIFT,  NULL,                                       0 },
    { "STATE",  W218X_DSP1_DEBUG_UNK20_STATE,   W218X_DSP1_DEBUG_UNK20_STATE_SHIFT, w218x_dsp1_debug_unk20_fields_state_values, ARRAY_SIZE(w218x_dsp1_debug_unk20_fields_state_values) },
    { "UNK26",  W218X_DSP1_DEBUG_UNK20_UNK26,   W218X_DSP1_DEBUG_UNK20_UNK26_SHIFT, NULL,                                       0 },
};

static const DebugRegField w218x_dsp1_debug_pc_execute_fields[] = {
    { "PC", W218X_DSP1_DEBUG_PC_EXECUTE_PC, W218X_DSP1_DEBUG_PC_EXECUTE_PC_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_fetch_addr_fields[] = {
    { "ADDR",       W218X_DSP1_DEBUG_FETCH_ADDR_ADDR,       W218X_DSP1_DEBUG_FETCH_ADDR_ADDR_SHIFT,     NULL,   0 },
    { "IS_WRITE",   W218X_DSP1_DEBUG_FETCH_ADDR_IS_WRITE,   W218X_DSP1_DEBUG_FETCH_ADDR_IS_WRITE_SHIFT, NULL,   0 },
    { "UNK25",      W218X_DSP1_DEBUG_FETCH_ADDR_UNK25,      W218X_DSP1_DEBUG_FETCH_ADDR_UNK25_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_unk34_fields[] = {
    { "UNK0",       W218X_DSP1_DEBUG_UNK34_UNK0,        W218X_DSP1_DEBUG_UNK34_UNK0_SHIFT,          NULL,   0 },
    { "UNK2",       W218X_DSP1_DEBUG_UNK34_UNK2,        W218X_DSP1_DEBUG_UNK34_UNK2_SHIFT,          NULL,   0 },
    { "READ_COUNT", W218X_DSP1_DEBUG_UNK34_READ_COUNT,  W218X_DSP1_DEBUG_UNK34_READ_COUNT_SHIFT,    NULL,   0 },
    { "UNK11",      W218X_DSP1_DEBUG_UNK34_UNK11,       W218X_DSP1_DEBUG_UNK34_UNK11_SHIFT,         NULL,   0 },
    { "UNK12",      W218X_DSP1_DEBUG_UNK34_UNK12,       W218X_DSP1_DEBUG_UNK34_UNK12_SHIFT,         NULL,   0 },
    { "UNK15",      W218X_DSP1_DEBUG_UNK34_UNK15,       W218X_DSP1_DEBUG_UNK34_UNK15_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_bus_addr_fields[] = {
    { "ADDR",   W218X_DSP1_DEBUG_BUS_ADDR_ADDR, W218X_DSP1_DEBUG_BUS_ADDR_ADDR_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_dsp1_debug_unk3c_fields[] = {
    { "UNK0",   W218X_DSP1_DEBUG_UNK3C_UNK0,    W218X_DSP1_DEBUG_UNK3C_UNK0_SHIFT,  NULL,   0 },
};

static const DebugRegValue w218x_rtdma_vip_buf_fields_num_of_planes_values[] = {
    { "PACKED",         W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_PACKED },
    { "SEMI_PLANAR",    W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_SEMI_PLANAR },
    { "PLANAR",         W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_PLANAR },
};

static const DebugRegValue w218x_rtdma_vip_buf_fields_buf_format_values[] = {
    { "YUV422", W218X_RTDMA_VIP_BUF_BUF_FORMAT_YUV422 },
    { "YUV420", W218X_RTDMA_VIP_BUF_BUF_FORMAT_YUV420 },
    { "RGB16",  W218X_RTDMA_VIP_BUF_BUF_FORMAT_RGB16 },
    { "RGB8",   W218X_RTDMA_VIP_BUF_BUF_FORMAT_RGB8 },
};

static const DebugRegField w218x_rtdma_vip_buf_fields[] = {
    { "NUM_OF_BUF",     W218X_RTDMA_VIP_BUF_NUM_OF_BUF,     W218X_RTDMA_VIP_BUF_NUM_OF_BUF_SHIFT,       NULL,                                               0 },
    { "START_BUF",      W218X_RTDMA_VIP_BUF_START_BUF,      W218X_RTDMA_VIP_BUF_START_BUF_SHIFT,        NULL,                                               0 },
    { "NUM_OF_PLANES",  W218X_RTDMA_VIP_BUF_NUM_OF_PLANES,  W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_SHIFT,    w218x_rtdma_vip_buf_fields_num_of_planes_values,    ARRAY_SIZE(w218x_rtdma_vip_buf_fields_num_of_planes_values) },
    { "BUF_FORMAT",     W218X_RTDMA_VIP_BUF_BUF_FORMAT,     W218X_RTDMA_VIP_BUF_BUF_FORMAT_SHIFT,       w218x_rtdma_vip_buf_fields_buf_format_values,       ARRAY_SIZE(w218x_rtdma_vip_buf_fields_buf_format_values) },
    { "Y_ONLY_LINE",    W218X_RTDMA_VIP_BUF_Y_ONLY_LINE,    W218X_RTDMA_VIP_BUF_Y_ONLY_LINE_SHIFT,      NULL,                                               0 },
    { "MIRROR",         W218X_RTDMA_VIP_BUF_MIRROR,         W218X_RTDMA_VIP_BUF_MIRROR_SHIFT,           NULL,                                               0 },
    { "FLIP",           W218X_RTDMA_VIP_BUF_FLIP,           W218X_RTDMA_VIP_BUF_FLIP_SHIFT,             NULL,                                               0 },
    { "UNK11",          W218X_RTDMA_VIP_BUF_UNK11,          W218X_RTDMA_VIP_BUF_UNK11_SHIFT,            NULL,                                               0 },
    { "SKIP_BUSY",      W218X_RTDMA_VIP_BUF_SKIP_BUSY,      W218X_RTDMA_VIP_BUF_SKIP_BUSY_SHIFT,        NULL,                                               0 },
    { "DROP_BUSY",      W218X_RTDMA_VIP_BUF_DROP_BUSY,      W218X_RTDMA_VIP_BUF_DROP_BUSY_SHIFT,        NULL,                                               0 },
    { "BUSY_INIT",      W218X_RTDMA_VIP_BUF_BUSY_INIT,      W218X_RTDMA_VIP_BUF_BUSY_INIT_SHIFT,        NULL,                                               0 },
    { "UNK19",          W218X_RTDMA_VIP_BUF_UNK19,          W218X_RTDMA_VIP_BUF_UNK19_SHIFT,            NULL,                                               0 },
};

static const DebugRegField w218x_rtdma_vip_buf0_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF0_Y_PNTR_PNTR,   W218X_RTDMA_VIP_BUF0_Y_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF0_Y_PNTR_UNK24,  W218X_RTDMA_VIP_BUF0_Y_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf0_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF0_U_PNTR_PNTR,   W218X_RTDMA_VIP_BUF0_U_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF0_U_PNTR_UNK24,  W218X_RTDMA_VIP_BUF0_U_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf0_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF0_V_PNTR_PNTR,   W218X_RTDMA_VIP_BUF0_V_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF0_V_PNTR_UNK24,  W218X_RTDMA_VIP_BUF0_V_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf1_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF1_Y_PNTR_PNTR,   W218X_RTDMA_VIP_BUF1_Y_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF1_Y_PNTR_UNK24,  W218X_RTDMA_VIP_BUF1_Y_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf1_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF1_U_PNTR_PNTR,   W218X_RTDMA_VIP_BUF1_U_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF1_U_PNTR_UNK24,  W218X_RTDMA_VIP_BUF1_U_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf1_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF1_V_PNTR_PNTR,   W218X_RTDMA_VIP_BUF1_V_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF1_V_PNTR_UNK24,  W218X_RTDMA_VIP_BUF1_V_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf2_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF2_Y_PNTR_PNTR,   W218X_RTDMA_VIP_BUF2_Y_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF2_Y_PNTR_UNK24,  W218X_RTDMA_VIP_BUF2_Y_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf2_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF2_U_PNTR_PNTR,   W218X_RTDMA_VIP_BUF2_U_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF2_U_PNTR_UNK24,  W218X_RTDMA_VIP_BUF2_U_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf2_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF2_V_PNTR_PNTR,   W218X_RTDMA_VIP_BUF2_V_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF2_V_PNTR_UNK24,  W218X_RTDMA_VIP_BUF2_V_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf3_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF3_Y_PNTR_PNTR,   W218X_RTDMA_VIP_BUF3_Y_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF3_Y_PNTR_UNK24,  W218X_RTDMA_VIP_BUF3_Y_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf3_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF3_U_PNTR_PNTR,   W218X_RTDMA_VIP_BUF3_U_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF3_U_PNTR_UNK24,  W218X_RTDMA_VIP_BUF3_U_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf3_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VIP_BUF3_V_PNTR_PNTR,   W218X_RTDMA_VIP_BUF3_V_PNTR_PNTR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_RTDMA_VIP_BUF3_V_PNTR_UNK24,  W218X_RTDMA_VIP_BUF3_V_PNTR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf_pitch_fields[] = {
    { "PITCH",  W218X_RTDMA_VIP_BUF_PITCH_PITCH,    W218X_RTDMA_VIP_BUF_PITCH_PITCH_SHIFT,  NULL,   0 },
    { "UNK13",  W218X_RTDMA_VIP_BUF_PITCH_UNK13,    W218X_RTDMA_VIP_BUF_PITCH_UNK13_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_plane_size_fields[] = {
    { "PLANE_HSIZE",    W218X_RTDMA_VIP_PLANE_SIZE_PLANE_HSIZE, W218X_RTDMA_VIP_PLANE_SIZE_PLANE_HSIZE_SHIFT,   NULL,   0 },
    { "UNK12",          W218X_RTDMA_VIP_PLANE_SIZE_UNK12,       W218X_RTDMA_VIP_PLANE_SIZE_UNK12_SHIFT,         NULL,   0 },
    { "PLANE_VSIZE",    W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE, W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE_SHIFT,   NULL,   0 },
    { "UNK28",          W218X_RTDMA_VIP_PLANE_SIZE_UNK28,       W218X_RTDMA_VIP_PLANE_SIZE_UNK28_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_block_size_fields[] = {
    { "BLOCK_HSIZE",    W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_HSIZE, W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_HSIZE_SHIFT,   NULL,   0 },
    { "UNK12",          W218X_RTDMA_VIP_BLOCK_SIZE_UNK12,       W218X_RTDMA_VIP_BLOCK_SIZE_UNK12_SHIFT,         NULL,   0 },
    { "BLOCK_VSIZE",    W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_VSIZE, W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_VSIZE_SHIFT,   NULL,   0 },
    { "UNK28",          W218X_RTDMA_VIP_BLOCK_SIZE_UNK28,       W218X_RTDMA_VIP_BLOCK_SIZE_UNK28_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_watermark_fields[] = {
    { "WATERMARK",  W218X_RTDMA_VIP_WATERMARK_WATERMARK,    W218X_RTDMA_VIP_WATERMARK_WATERMARK_SHIFT,  NULL,   0 },
    { "UNK8",       W218X_RTDMA_VIP_WATERMARK_UNK8,         W218X_RTDMA_VIP_WATERMARK_UNK8_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_int_cntrl_fields[] = {
    { "INT_EN",         W218X_RTDMA_VIP_INT_CNTRL_INT_EN,           W218X_RTDMA_VIP_INT_CNTRL_INT_EN_SHIFT,         NULL,   0 },
    { "INT_NUM_OF_BUF", W218X_RTDMA_VIP_INT_CNTRL_INT_NUM_OF_BUF,   W218X_RTDMA_VIP_INT_CNTRL_INT_NUM_OF_BUF_SHIFT, NULL,   0 },
    { "UNK3",           W218X_RTDMA_VIP_INT_CNTRL_UNK3,             W218X_RTDMA_VIP_INT_CNTRL_UNK3_SHIFT,           NULL,   0 },
    { "INT_IDLE",       W218X_RTDMA_VIP_INT_CNTRL_INT_IDLE,         W218X_RTDMA_VIP_INT_CNTRL_INT_IDLE_SHIFT,       NULL,   0 },
    { "UNK9",           W218X_RTDMA_VIP_INT_CNTRL_UNK9,             W218X_RTDMA_VIP_INT_CNTRL_UNK9_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_sta_ack_fields[] = {
    { "INT_STA",        W218X_RTDMA_VIP_STA_ACK_INT_STA,        W218X_RTDMA_VIP_STA_ACK_INT_STA_SHIFT,      NULL,   0 },
    { "BUF0_STA",       W218X_RTDMA_VIP_STA_ACK_BUF0_STA,       W218X_RTDMA_VIP_STA_ACK_BUF0_STA_SHIFT,     NULL,   0 },
    { "BUF1_STA",       W218X_RTDMA_VIP_STA_ACK_BUF1_STA,       W218X_RTDMA_VIP_STA_ACK_BUF1_STA_SHIFT,     NULL,   0 },
    { "BUF2_STA",       W218X_RTDMA_VIP_STA_ACK_BUF2_STA,       W218X_RTDMA_VIP_STA_ACK_BUF2_STA_SHIFT,     NULL,   0 },
    { "BUF3_STA",       W218X_RTDMA_VIP_STA_ACK_BUF3_STA,       W218X_RTDMA_VIP_STA_ACK_BUF3_STA_SHIFT,     NULL,   0 },
    { "INT_BUF",        W218X_RTDMA_VIP_STA_ACK_INT_BUF,        W218X_RTDMA_VIP_STA_ACK_INT_BUF_SHIFT,      NULL,   0 },
    { "INT_TAG",        W218X_RTDMA_VIP_STA_ACK_INT_TAG,        W218X_RTDMA_VIP_STA_ACK_INT_TAG_SHIFT,      NULL,   0 },
    { "IDLE",           W218X_RTDMA_VIP_STA_ACK_IDLE,           W218X_RTDMA_VIP_STA_ACK_IDLE_SHIFT,         NULL,   0 },
    { "BUF_DONE",       W218X_RTDMA_VIP_STA_ACK_BUF_DONE,       W218X_RTDMA_VIP_STA_ACK_BUF_DONE_SHIFT,     NULL,   0 },
    { "UNK10",          W218X_RTDMA_VIP_STA_ACK_UNK10,          W218X_RTDMA_VIP_STA_ACK_UNK10_SHIFT,        NULL,   0 },
    { "FRAME_COUNT",    W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT,    W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT_SHIFT,  NULL,   0 },
    { "UNK16",          W218X_RTDMA_VIP_STA_ACK_UNK16,          W218X_RTDMA_VIP_STA_ACK_UNK16_SHIFT,        NULL,   0 },
};

static const DebugRegValue w218x_rtdma_vp_wr_buf_fields_num_of_planes_values[] = {
    { "PACKED",         W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_PACKED },
    { "SEMI_PLANAR",    W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_SEMI_PLANAR },
    { "PLANAR",         W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_PLANAR },
};

static const DebugRegValue w218x_rtdma_vp_wr_buf_fields_buf_format_values[] = {
    { "YUV422", W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV422 },
    { "YUV420", W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV420 },
    { "RGB16",  W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_RGB16 },
    { "RGB8",   W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_RGB8 },
};

static const DebugRegValue w218x_rtdma_vp_wr_buf_fields_flip_values[] = {
    { "VERTICAL",       W218X_RTDMA_VP_WR_BUF_FLIP_VERTICAL },
    { "MIRROR_COLUMNS", W218X_RTDMA_VP_WR_BUF_FLIP_MIRROR_COLUMNS },
    { "ROTATE_180",     W218X_RTDMA_VP_WR_BUF_FLIP_ROTATE_180 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf_fields[] = {
    { "NUM_OF_BUF",     W218X_RTDMA_VP_WR_BUF_NUM_OF_BUF,       W218X_RTDMA_VP_WR_BUF_NUM_OF_BUF_SHIFT,     NULL,                                               0 },
    { "START_BUF",      W218X_RTDMA_VP_WR_BUF_START_BUF,        W218X_RTDMA_VP_WR_BUF_START_BUF_SHIFT,      NULL,                                               0 },
    { "NUM_OF_PLANES",  W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES,    W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_SHIFT,  w218x_rtdma_vp_wr_buf_fields_num_of_planes_values,  ARRAY_SIZE(w218x_rtdma_vp_wr_buf_fields_num_of_planes_values) },
    { "BUF_FORMAT",     W218X_RTDMA_VP_WR_BUF_BUF_FORMAT,       W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_SHIFT,     w218x_rtdma_vp_wr_buf_fields_buf_format_values,     ARRAY_SIZE(w218x_rtdma_vp_wr_buf_fields_buf_format_values) },
    { "Y_ONLY_LINE",    W218X_RTDMA_VP_WR_BUF_Y_ONLY_LINE,      W218X_RTDMA_VP_WR_BUF_Y_ONLY_LINE_SHIFT,    NULL,                                               0 },
    { "MIRROR",         W218X_RTDMA_VP_WR_BUF_MIRROR,           W218X_RTDMA_VP_WR_BUF_MIRROR_SHIFT,         NULL,                                               0 },
    { "FLIP",           W218X_RTDMA_VP_WR_BUF_FLIP,             W218X_RTDMA_VP_WR_BUF_FLIP_SHIFT,           w218x_rtdma_vp_wr_buf_fields_flip_values,           ARRAY_SIZE(w218x_rtdma_vp_wr_buf_fields_flip_values) },
    { "SKIP_BUSY",      W218X_RTDMA_VP_WR_BUF_SKIP_BUSY,        W218X_RTDMA_VP_WR_BUF_SKIP_BUSY_SHIFT,      NULL,                                               0 },
    { "DROP_BUSY",      W218X_RTDMA_VP_WR_BUF_DROP_BUSY,        W218X_RTDMA_VP_WR_BUF_DROP_BUSY_SHIFT,      NULL,                                               0 },
    { "BUSY_INIT",      W218X_RTDMA_VP_WR_BUF_BUSY_INIT,        W218X_RTDMA_VP_WR_BUF_BUSY_INIT_SHIFT,      NULL,                                               0 },
    { "UNK19",          W218X_RTDMA_VP_WR_BUF_UNK19,            W218X_RTDMA_VP_WR_BUF_UNK19_SHIFT,          NULL,                                               0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf0_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF0_Y_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF0_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF0_Y_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF0_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf0_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF0_U_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF0_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF0_U_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF0_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf0_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF0_V_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF0_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF0_V_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF0_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf1_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF1_Y_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF1_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF1_Y_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF1_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf1_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF1_U_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF1_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF1_U_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF1_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf1_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF1_V_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF1_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF1_V_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF1_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf2_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF2_Y_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF2_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF2_Y_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF2_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf2_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF2_U_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF2_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF2_U_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF2_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf2_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF2_V_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF2_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF2_V_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF2_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf3_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF3_Y_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF3_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF3_Y_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF3_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf3_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF3_U_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF3_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF3_U_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF3_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf3_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_WR_BUF3_V_PNTR_PNTR,     W218X_RTDMA_VP_WR_BUF3_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_WR_BUF3_V_PNTR_UNK24,    W218X_RTDMA_VP_WR_BUF3_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf_pitch_fields[] = {
    { "PITCH",  W218X_RTDMA_VP_WR_BUF_PITCH_PITCH,  W218X_RTDMA_VP_WR_BUF_PITCH_PITCH_SHIFT,    NULL,   0 },
    { "UNK13",  W218X_RTDMA_VP_WR_BUF_PITCH_UNK13,  W218X_RTDMA_VP_WR_BUF_PITCH_UNK13_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_plane_size_fields[] = {
    { "PLANE_HSIZE",    W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_HSIZE,   W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_HSIZE_SHIFT, NULL,   0 },
    { "UNK12",          W218X_RTDMA_VP_WR_PLANE_SIZE_UNK12,         W218X_RTDMA_VP_WR_PLANE_SIZE_UNK12_SHIFT,       NULL,   0 },
    { "PLANE_VSIZE",    W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_VSIZE,   W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_VSIZE_SHIFT, NULL,   0 },
    { "UNK28",          W218X_RTDMA_VP_WR_PLANE_SIZE_UNK28,         W218X_RTDMA_VP_WR_PLANE_SIZE_UNK28_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_block_size_fields[] = {
    { "BLOCK_HSIZE",    W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_HSIZE,   W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_HSIZE_SHIFT, NULL,   0 },
    { "UNK12",          W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK12,         W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK12_SHIFT,       NULL,   0 },
    { "BLOCK_VSIZE",    W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_VSIZE,   W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_VSIZE_SHIFT, NULL,   0 },
    { "UNK28",          W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK28,         W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK28_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_watermark_fields[] = {
    { "WATERMARK",  W218X_RTDMA_VP_WR_WATERMARK_WATERMARK,  W218X_RTDMA_VP_WR_WATERMARK_WATERMARK_SHIFT,    NULL,   0 },
    { "UNK8",       W218X_RTDMA_VP_WR_WATERMARK_UNK8,       W218X_RTDMA_VP_WR_WATERMARK_UNK8_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_int_cntrl_fields[] = {
    { "INT_EN",         W218X_RTDMA_VP_WR_INT_CNTRL_INT_EN,         W218X_RTDMA_VP_WR_INT_CNTRL_INT_EN_SHIFT,           NULL,   0 },
    { "INT_NUM_OF_BUF", W218X_RTDMA_VP_WR_INT_CNTRL_INT_NUM_OF_BUF, W218X_RTDMA_VP_WR_INT_CNTRL_INT_NUM_OF_BUF_SHIFT,   NULL,   0 },
    { "UNK3",           W218X_RTDMA_VP_WR_INT_CNTRL_UNK3,           W218X_RTDMA_VP_WR_INT_CNTRL_UNK3_SHIFT,             NULL,   0 },
    { "INT_IDLE",       W218X_RTDMA_VP_WR_INT_CNTRL_INT_IDLE,       W218X_RTDMA_VP_WR_INT_CNTRL_INT_IDLE_SHIFT,         NULL,   0 },
    { "UNK9",           W218X_RTDMA_VP_WR_INT_CNTRL_UNK9,           W218X_RTDMA_VP_WR_INT_CNTRL_UNK9_SHIFT,             NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_sta_ack_fields[] = {
    { "INT_STA",        W218X_RTDMA_VP_WR_STA_ACK_INT_STA,      W218X_RTDMA_VP_WR_STA_ACK_INT_STA_SHIFT,        NULL,   0 },
    { "BUF0_STA",       W218X_RTDMA_VP_WR_STA_ACK_BUF0_STA,     W218X_RTDMA_VP_WR_STA_ACK_BUF0_STA_SHIFT,       NULL,   0 },
    { "BUF1_STA",       W218X_RTDMA_VP_WR_STA_ACK_BUF1_STA,     W218X_RTDMA_VP_WR_STA_ACK_BUF1_STA_SHIFT,       NULL,   0 },
    { "BUF2_STA",       W218X_RTDMA_VP_WR_STA_ACK_BUF2_STA,     W218X_RTDMA_VP_WR_STA_ACK_BUF2_STA_SHIFT,       NULL,   0 },
    { "BUF3_STA",       W218X_RTDMA_VP_WR_STA_ACK_BUF3_STA,     W218X_RTDMA_VP_WR_STA_ACK_BUF3_STA_SHIFT,       NULL,   0 },
    { "INT_BUF",        W218X_RTDMA_VP_WR_STA_ACK_INT_BUF,      W218X_RTDMA_VP_WR_STA_ACK_INT_BUF_SHIFT,        NULL,   0 },
    { "INT_TAG",        W218X_RTDMA_VP_WR_STA_ACK_INT_TAG,      W218X_RTDMA_VP_WR_STA_ACK_INT_TAG_SHIFT,        NULL,   0 },
    { "IDLE",           W218X_RTDMA_VP_WR_STA_ACK_IDLE,         W218X_RTDMA_VP_WR_STA_ACK_IDLE_SHIFT,           NULL,   0 },
    { "BUF_DONE",       W218X_RTDMA_VP_WR_STA_ACK_BUF_DONE,     W218X_RTDMA_VP_WR_STA_ACK_BUF_DONE_SHIFT,       NULL,   0 },
    { "UNK10",          W218X_RTDMA_VP_WR_STA_ACK_UNK10,        W218X_RTDMA_VP_WR_STA_ACK_UNK10_SHIFT,          NULL,   0 },
    { "FRAME_COUNT",    W218X_RTDMA_VP_WR_STA_ACK_FRAME_COUNT,  W218X_RTDMA_VP_WR_STA_ACK_FRAME_COUNT_SHIFT,    NULL,   0 },
    { "UNK16",          W218X_RTDMA_VP_WR_STA_ACK_UNK16,        W218X_RTDMA_VP_WR_STA_ACK_UNK16_SHIFT,          NULL,   0 },
};

static const DebugRegValue w218x_rtdma_vp_rd_buf_fields_num_of_planes_values[] = {
    { "PACKED",         W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_PACKED },
    { "SEMI_PLANAR",    W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_SEMI_PLANAR },
    { "PLANAR",         W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_PLANAR },
};

static const DebugRegValue w218x_rtdma_vp_rd_buf_fields_buf_format_values[] = {
    { "YUV422", W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_YUV422 },
    { "YUV420", W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_YUV420 },
    { "RGB16",  W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_RGB16 },
    { "RGB8",   W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_RGB8 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf_fields[] = {
    { "NUM_OF_BUF",     W218X_RTDMA_VP_RD_BUF_NUM_OF_BUF,       W218X_RTDMA_VP_RD_BUF_NUM_OF_BUF_SHIFT,     NULL,                                               0 },
    { "START_BUF",      W218X_RTDMA_VP_RD_BUF_START_BUF,        W218X_RTDMA_VP_RD_BUF_START_BUF_SHIFT,      NULL,                                               0 },
    { "NUM_OF_PLANES",  W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES,    W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_SHIFT,  w218x_rtdma_vp_rd_buf_fields_num_of_planes_values,  ARRAY_SIZE(w218x_rtdma_vp_rd_buf_fields_num_of_planes_values) },
    { "BUF_FORMAT",     W218X_RTDMA_VP_RD_BUF_BUF_FORMAT,       W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_SHIFT,     w218x_rtdma_vp_rd_buf_fields_buf_format_values,     ARRAY_SIZE(w218x_rtdma_vp_rd_buf_fields_buf_format_values) },
    { "Y_ONLY_LINE",    W218X_RTDMA_VP_RD_BUF_Y_ONLY_LINE,      W218X_RTDMA_VP_RD_BUF_Y_ONLY_LINE_SHIFT,    NULL,                                               0 },
    { "MIRROR",         W218X_RTDMA_VP_RD_BUF_MIRROR,           W218X_RTDMA_VP_RD_BUF_MIRROR_SHIFT,         NULL,                                               0 },
    { "FLIP_VERTICAL",  W218X_RTDMA_VP_RD_BUF_FLIP_VERTICAL,    W218X_RTDMA_VP_RD_BUF_FLIP_VERTICAL_SHIFT,  NULL,                                               0 },
    { "UNK11",          W218X_RTDMA_VP_RD_BUF_UNK11,            W218X_RTDMA_VP_RD_BUF_UNK11_SHIFT,          NULL,                                               0 },
    { "FOLLOW_VIP",     W218X_RTDMA_VP_RD_BUF_FOLLOW_VIP,       W218X_RTDMA_VP_RD_BUF_FOLLOW_VIP_SHIFT,     NULL,                                               0 },
    { "FIFO_MODE",      W218X_RTDMA_VP_RD_BUF_FIFO_MODE,        W218X_RTDMA_VP_RD_BUF_FIFO_MODE_SHIFT,      NULL,                                               0 },
    { "UNK15",          W218X_RTDMA_VP_RD_BUF_UNK15,            W218X_RTDMA_VP_RD_BUF_UNK15_SHIFT,          NULL,                                               0 },
    { "UNK16",          W218X_RTDMA_VP_RD_BUF_UNK16,            W218X_RTDMA_VP_RD_BUF_UNK16_SHIFT,          NULL,                                               0 },
    { "UNK22",          W218X_RTDMA_VP_RD_BUF_UNK22,            W218X_RTDMA_VP_RD_BUF_UNK22_SHIFT,          NULL,                                               0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf0_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF0_Y_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF0_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF0_Y_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF0_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf0_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF0_U_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF0_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF0_U_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF0_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf0_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF0_V_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF0_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF0_V_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF0_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf1_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF1_Y_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF1_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF1_Y_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF1_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf1_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF1_U_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF1_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF1_U_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF1_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf1_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF1_V_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF1_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF1_V_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF1_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf2_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF2_Y_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF2_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF2_Y_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF2_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf2_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF2_U_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF2_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF2_U_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF2_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf2_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF2_V_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF2_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF2_V_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF2_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf3_y_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF3_Y_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF3_Y_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF3_Y_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF3_Y_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf3_u_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF3_U_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF3_U_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF3_U_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF3_U_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf3_v_pntr_fields[] = {
    { "PNTR",   W218X_RTDMA_VP_RD_BUF3_V_PNTR_PNTR,     W218X_RTDMA_VP_RD_BUF3_V_PNTR_PNTR_SHIFT,   NULL,   0 },
    { "UNK24",  W218X_RTDMA_VP_RD_BUF3_V_PNTR_UNK24,    W218X_RTDMA_VP_RD_BUF3_V_PNTR_UNK24_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_buf_pitch_fields[] = {
    { "PITCH",  W218X_RTDMA_VP_RD_BUF_PITCH_PITCH,  W218X_RTDMA_VP_RD_BUF_PITCH_PITCH_SHIFT,    NULL,   0 },
    { "UNK13",  W218X_RTDMA_VP_RD_BUF_PITCH_UNK13,  W218X_RTDMA_VP_RD_BUF_PITCH_UNK13_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_plane_size_fields[] = {
    { "PLANE_HSIZE",    W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_HSIZE,   W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_HSIZE_SHIFT, NULL,   0 },
    { "UNK12",          W218X_RTDMA_VP_RD_PLANE_SIZE_UNK12,         W218X_RTDMA_VP_RD_PLANE_SIZE_UNK12_SHIFT,       NULL,   0 },
    { "PLANE_VSIZE",    W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_VSIZE,   W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_VSIZE_SHIFT, NULL,   0 },
    { "UNK28",          W218X_RTDMA_VP_RD_PLANE_SIZE_UNK28,         W218X_RTDMA_VP_RD_PLANE_SIZE_UNK28_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_block_size_fields[] = {
    { "BLOCK_HSIZE",    W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_HSIZE,   W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_HSIZE_SHIFT, NULL,   0 },
    { "UNK12",          W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK12,         W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK12_SHIFT,       NULL,   0 },
    { "BLOCK_VSIZE",    W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_VSIZE,   W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_VSIZE_SHIFT, NULL,   0 },
    { "UNK28",          W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK28,         W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK28_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_watermark_fields[] = {
    { "WATERMARK",  W218X_RTDMA_VP_RD_WATERMARK_WATERMARK,  W218X_RTDMA_VP_RD_WATERMARK_WATERMARK_SHIFT,    NULL,   0 },
    { "UNK8",       W218X_RTDMA_VP_RD_WATERMARK_UNK8,       W218X_RTDMA_VP_RD_WATERMARK_UNK8_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_int_cntrl_fields[] = {
    { "INT_EN",         W218X_RTDMA_VP_RD_INT_CNTRL_INT_EN,         W218X_RTDMA_VP_RD_INT_CNTRL_INT_EN_SHIFT,           NULL,   0 },
    { "INT_NUM_OF_BUF", W218X_RTDMA_VP_RD_INT_CNTRL_INT_NUM_OF_BUF, W218X_RTDMA_VP_RD_INT_CNTRL_INT_NUM_OF_BUF_SHIFT,   NULL,   0 },
    { "UNK3",           W218X_RTDMA_VP_RD_INT_CNTRL_UNK3,           W218X_RTDMA_VP_RD_INT_CNTRL_UNK3_SHIFT,             NULL,   0 },
    { "INT_IDLE",       W218X_RTDMA_VP_RD_INT_CNTRL_INT_IDLE,       W218X_RTDMA_VP_RD_INT_CNTRL_INT_IDLE_SHIFT,         NULL,   0 },
    { "UNK9",           W218X_RTDMA_VP_RD_INT_CNTRL_UNK9,           W218X_RTDMA_VP_RD_INT_CNTRL_UNK9_SHIFT,             NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_rd_sta_ack_fields[] = {
    { "INT_STA",        W218X_RTDMA_VP_RD_STA_ACK_INT_STA,          W218X_RTDMA_VP_RD_STA_ACK_INT_STA_SHIFT,        NULL,   0 },
    { "BUF0_STA",       W218X_RTDMA_VP_RD_STA_ACK_BUF0_STA,         W218X_RTDMA_VP_RD_STA_ACK_BUF0_STA_SHIFT,       NULL,   0 },
    { "BUF1_STA",       W218X_RTDMA_VP_RD_STA_ACK_BUF1_STA,         W218X_RTDMA_VP_RD_STA_ACK_BUF1_STA_SHIFT,       NULL,   0 },
    { "BUF2_STA",       W218X_RTDMA_VP_RD_STA_ACK_BUF2_STA,         W218X_RTDMA_VP_RD_STA_ACK_BUF2_STA_SHIFT,       NULL,   0 },
    { "BUF3_STA",       W218X_RTDMA_VP_RD_STA_ACK_BUF3_STA,         W218X_RTDMA_VP_RD_STA_ACK_BUF3_STA_SHIFT,       NULL,   0 },
    { "INT_BUF",        W218X_RTDMA_VP_RD_STA_ACK_INT_BUF,          W218X_RTDMA_VP_RD_STA_ACK_INT_BUF_SHIFT,        NULL,   0 },
    { "INT_TAG",        W218X_RTDMA_VP_RD_STA_ACK_INT_TAG,          W218X_RTDMA_VP_RD_STA_ACK_INT_TAG_SHIFT,        NULL,   0 },
    { "IDLE",           W218X_RTDMA_VP_RD_STA_ACK_IDLE,             W218X_RTDMA_VP_RD_STA_ACK_IDLE_SHIFT,           NULL,   0 },
    { "BUF_DONE",       W218X_RTDMA_VP_RD_STA_ACK_BUF_DONE,         W218X_RTDMA_VP_RD_STA_ACK_BUF_DONE_SHIFT,       NULL,   0 },
    { "QUEUE_OVERFLOW", W218X_RTDMA_VP_RD_STA_ACK_QUEUE_OVERFLOW,   W218X_RTDMA_VP_RD_STA_ACK_QUEUE_OVERFLOW_SHIFT, NULL,   0 },
    { "UNK11",          W218X_RTDMA_VP_RD_STA_ACK_UNK11,            W218X_RTDMA_VP_RD_STA_ACK_UNK11_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_dz_channel_select_fields[] = {
    { "UNK0",   W218X_DZ_CHANNEL_SELECT_UNK0,   W218X_DZ_CHANNEL_SELECT_UNK0_SHIFT, NULL,   0 },
    { "UNK2",   W218X_DZ_CHANNEL_SELECT_UNK2,   W218X_DZ_CHANNEL_SELECT_UNK2_SHIFT, NULL,   0 },
    { "UNK4",   W218X_DZ_CHANNEL_SELECT_UNK4,   W218X_DZ_CHANNEL_SELECT_UNK4_SHIFT, NULL,   0 },
    { "UNK6",   W218X_DZ_CHANNEL_SELECT_UNK6,   W218X_DZ_CHANNEL_SELECT_UNK6_SHIFT, NULL,   0 },
    { "UNK8",   W218X_DZ_CHANNEL_SELECT_UNK8,   W218X_DZ_CHANNEL_SELECT_UNK8_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_rtdma_cntl_fields[] = {
    { "START",  W218X_RTDMA_CNTL_START, W218X_RTDMA_CNTL_START_SHIFT,   NULL,   0 },
    { "UNK1",   W218X_RTDMA_CNTL_UNK1,  W218X_RTDMA_CNTL_UNK1_SHIFT,    NULL,   0 },
    { "UNK3",   W218X_RTDMA_CNTL_UNK3,  W218X_RTDMA_CNTL_UNK3_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_13f4_fields[] = {
    { "UNK0",   W218X_MMREG_13F4_UNK0,  W218X_MMREG_13F4_UNK0_SHIFT,    NULL,   0 },
    { "UNK4",   W218X_MMREG_13F4_UNK4,  W218X_MMREG_13F4_UNK4_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_buf_status_fields[] = {
    { "BUSY",   W218X_RTDMA_VIP_BUF_STATUS_BUSY,    W218X_RTDMA_VIP_BUF_STATUS_BUSY_SHIFT,      NULL,   0 },
    { "UNK4",   W218X_RTDMA_VIP_BUF_STATUS_UNK4,    W218X_RTDMA_VIP_BUF_STATUS_UNK4_SHIFT,      NULL,   0 },
    { "UNREAD", W218X_RTDMA_VIP_BUF_STATUS_UNREAD,  W218X_RTDMA_VIP_BUF_STATUS_UNREAD_SHIFT,    NULL,   0 },
    { "UNK12",  W218X_RTDMA_VIP_BUF_STATUS_UNK12,   W218X_RTDMA_VIP_BUF_STATUS_UNK12_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_done_count_fields[] = {
    { "COUNT",  W218X_RTDMA_VIP_DONE_COUNT_COUNT,   W218X_RTDMA_VIP_DONE_COUNT_COUNT_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_rtdma_vip_done_fifo_fields[] = {
    { "BUF",    W218X_RTDMA_VIP_DONE_FIFO_BUF,  W218X_RTDMA_VIP_DONE_FIFO_BUF_SHIFT,    NULL,   0 },
    { "UNK2",   W218X_RTDMA_VIP_DONE_FIFO_UNK2, W218X_RTDMA_VIP_DONE_FIFO_UNK2_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_buf_status_fields[] = {
    { "BUSY",   W218X_RTDMA_VP_WR_BUF_STATUS_BUSY,  W218X_RTDMA_VP_WR_BUF_STATUS_BUSY_SHIFT,    NULL,   0 },
    { "UNK4",   W218X_RTDMA_VP_WR_BUF_STATUS_UNK4,  W218X_RTDMA_VP_WR_BUF_STATUS_UNK4_SHIFT,    NULL,   0 },
    { "UNK8",   W218X_RTDMA_VP_WR_BUF_STATUS_UNK8,  W218X_RTDMA_VP_WR_BUF_STATUS_UNK8_SHIFT,    NULL,   0 },
    { "UNK12",  W218X_RTDMA_VP_WR_BUF_STATUS_UNK12, W218X_RTDMA_VP_WR_BUF_STATUS_UNK12_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_done_count_fields[] = {
    { "COUNT",  W218X_RTDMA_VP_WR_DONE_COUNT_COUNT, W218X_RTDMA_VP_WR_DONE_COUNT_COUNT_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_rtdma_vp_wr_done_fifo_fields[] = {
    { "BUF",    W218X_RTDMA_VP_WR_DONE_FIFO_BUF,    W218X_RTDMA_VP_WR_DONE_FIFO_BUF_SHIFT,  NULL,   0 },
    { "UNK2",   W218X_RTDMA_VP_WR_DONE_FIFO_UNK2,   W218X_RTDMA_VP_WR_DONE_FIFO_UNK2_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_audio_status_fields[] = {
    { "RX_DONE",        W218X_AUDIO_STATUS_RX_DONE,     W218X_AUDIO_STATUS_RX_DONE_SHIFT,       NULL,   0 },
    { "RX_OVERRUN",     W218X_AUDIO_STATUS_RX_OVERRUN,  W218X_AUDIO_STATUS_RX_OVERRUN_SHIFT,    NULL,   0 },
    { "RX_STOPPED",     W218X_AUDIO_STATUS_RX_STOPPED,  W218X_AUDIO_STATUS_RX_STOPPED_SHIFT,    NULL,   0 },
    { "UNK3",           W218X_AUDIO_STATUS_UNK3,        W218X_AUDIO_STATUS_UNK3_SHIFT,          NULL,   0 },
    { "TX_DONE",        W218X_AUDIO_STATUS_TX_DONE,     W218X_AUDIO_STATUS_TX_DONE_SHIFT,       NULL,   0 },
    { "TX_UNDERRUN",    W218X_AUDIO_STATUS_TX_UNDERRUN, W218X_AUDIO_STATUS_TX_UNDERRUN_SHIFT,   NULL,   0 },
    { "TX_STOPPED",     W218X_AUDIO_STATUS_TX_STOPPED,  W218X_AUDIO_STATUS_TX_STOPPED_SHIFT,    NULL,   0 },
    { "UNK7",           W218X_AUDIO_STATUS_UNK7,        W218X_AUDIO_STATUS_UNK7_SHIFT,          NULL,   0 },
    { "TX_STARTED",     W218X_AUDIO_STATUS_TX_STARTED,  W218X_AUDIO_STATUS_TX_STARTED_SHIFT,    NULL,   0 },
    { "UNK10",          W218X_AUDIO_STATUS_UNK10,       W218X_AUDIO_STATUS_UNK10_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_audio_enable_fields[] = {
    { "SSI_SEL",    W218X_AUDIO_ENABLE_SSI_SEL,     W218X_AUDIO_ENABLE_SSI_SEL_SHIFT,   NULL,   0 },
    { "I2S_EN",     W218X_AUDIO_ENABLE_I2S_EN,      W218X_AUDIO_ENABLE_I2S_EN_SHIFT,    NULL,   0 },
    { "PORT2_EN",   W218X_AUDIO_ENABLE_PORT2_EN,    W218X_AUDIO_ENABLE_PORT2_EN_SHIFT,  NULL,   0 },
    { "SSI_EN",     W218X_AUDIO_ENABLE_SSI_EN,      W218X_AUDIO_ENABLE_SSI_EN_SHIFT,    NULL,   0 },
    { "UNK4",       W218X_AUDIO_ENABLE_UNK4,        W218X_AUDIO_ENABLE_UNK4_SHIFT,      NULL,   0 },
};

static const DebugRegValue w218x_i2s_format_fields_mute_values[] = {
    { "OFF",                W218X_I2S_FORMAT_MUTE_OFF },
    { "ON",                 W218X_I2S_FORMAT_MUTE_ON },
    { "OFF_NEXT_BUFFER",    W218X_I2S_FORMAT_MUTE_OFF_NEXT_BUFFER },
    { "ON_NEXT_BUFFER",     W218X_I2S_FORMAT_MUTE_ON_NEXT_BUFFER },
};

static const DebugRegField w218x_i2s_format_fields[] = {
    { "MODE",       W218X_I2S_FORMAT_MODE,          W218X_I2S_FORMAT_MODE_SHIFT,        NULL,                                   0 },
    { "UNK2",       W218X_I2S_FORMAT_UNK2,          W218X_I2S_FORMAT_UNK2_SHIFT,        NULL,                                   0 },
    { "WORD_LEN",   W218X_I2S_FORMAT_WORD_LEN,      W218X_I2S_FORMAT_WORD_LEN_SHIFT,    NULL,                                   0 },
    { "SLOT_WIDTH", W218X_I2S_FORMAT_SLOT_WIDTH,    W218X_I2S_FORMAT_SLOT_WIDTH_SHIFT,  NULL,                                   0 },
    { "UNK8",       W218X_I2S_FORMAT_UNK8,          W218X_I2S_FORMAT_UNK8_SHIFT,        NULL,                                   0 },
    { "UNK9",       W218X_I2S_FORMAT_UNK9,          W218X_I2S_FORMAT_UNK9_SHIFT,        NULL,                                   0 },
    { "MONO",       W218X_I2S_FORMAT_MONO,          W218X_I2S_FORMAT_MONO_SHIFT,        NULL,                                   0 },
    { "UNK11",      W218X_I2S_FORMAT_UNK11,         W218X_I2S_FORMAT_UNK11_SHIFT,       NULL,                                   0 },
    { "UNK12",      W218X_I2S_FORMAT_UNK12,         W218X_I2S_FORMAT_UNK12_SHIFT,       NULL,                                   0 },
    { "UNK16",      W218X_I2S_FORMAT_UNK16,         W218X_I2S_FORMAT_UNK16_SHIFT,       NULL,                                   0 },
    { "MUTE",       W218X_I2S_FORMAT_MUTE,          W218X_I2S_FORMAT_MUTE_SHIFT,        w218x_i2s_format_fields_mute_values,    ARRAY_SIZE(w218x_i2s_format_fields_mute_values) },
    { "UNK19",      W218X_I2S_FORMAT_UNK19,         W218X_I2S_FORMAT_UNK19_SHIFT,       NULL,                                   0 },
};

static const DebugRegField w218x_i2s_clock_fields[] = {
    { "UNK0",           W218X_I2S_CLOCK_UNK0,           W218X_I2S_CLOCK_UNK0_SHIFT,             NULL,   0 },
    { "SWAP_BYTES",     W218X_I2S_CLOCK_SWAP_BYTES,     W218X_I2S_CLOCK_SWAP_BYTES_SHIFT,       NULL,   0 },
    { "SWAP_CHANNELS",  W218X_I2S_CLOCK_SWAP_CHANNELS,  W218X_I2S_CLOCK_SWAP_CHANNELS_SHIFT,    NULL,   0 },
    { "UNK3",           W218X_I2S_CLOCK_UNK3,           W218X_I2S_CLOCK_UNK3_SHIFT,             NULL,   0 },
    { "DIV",            W218X_I2S_CLOCK_DIV,            W218X_I2S_CLOCK_DIV_SHIFT,              NULL,   0 },
    { "DIV_EN",         W218X_I2S_CLOCK_DIV_EN,         W218X_I2S_CLOCK_DIV_EN_SHIFT,           NULL,   0 },
    { "UNK9",           W218X_I2S_CLOCK_UNK9,           W218X_I2S_CLOCK_UNK9_SHIFT,             NULL,   0 },
    { "UNK10",          W218X_I2S_CLOCK_UNK10,          W218X_I2S_CLOCK_UNK10_SHIFT,            NULL,   0 },
};

static const DebugRegValue w218x_port2_format_fields_mute_values[] = {
    { "OFF",                W218X_PORT2_FORMAT_MUTE_OFF },
    { "ON",                 W218X_PORT2_FORMAT_MUTE_ON },
    { "OFF_NEXT_BUFFER",    W218X_PORT2_FORMAT_MUTE_OFF_NEXT_BUFFER },
    { "ON_NEXT_BUFFER",     W218X_PORT2_FORMAT_MUTE_ON_NEXT_BUFFER },
};

static const DebugRegField w218x_port2_format_fields[] = {
    { "UNK0",       W218X_PORT2_FORMAT_UNK0,        W218X_PORT2_FORMAT_UNK0_SHIFT,          NULL,                                   0 },
    { "UNK2",       W218X_PORT2_FORMAT_UNK2,        W218X_PORT2_FORMAT_UNK2_SHIFT,          NULL,                                   0 },
    { "WORD_LEN",   W218X_PORT2_FORMAT_WORD_LEN,    W218X_PORT2_FORMAT_WORD_LEN_SHIFT,      NULL,                                   0 },
    { "SLOT_WIDTH", W218X_PORT2_FORMAT_SLOT_WIDTH,  W218X_PORT2_FORMAT_SLOT_WIDTH_SHIFT,    NULL,                                   0 },
    { "UNK8",       W218X_PORT2_FORMAT_UNK8,        W218X_PORT2_FORMAT_UNK8_SHIFT,          NULL,                                   0 },
    { "UNK9",       W218X_PORT2_FORMAT_UNK9,        W218X_PORT2_FORMAT_UNK9_SHIFT,          NULL,                                   0 },
    { "MODE",       W218X_PORT2_FORMAT_MODE,        W218X_PORT2_FORMAT_MODE_SHIFT,          NULL,                                   0 },
    { "UNK12",      W218X_PORT2_FORMAT_UNK12,       W218X_PORT2_FORMAT_UNK12_SHIFT,         NULL,                                   0 },
    { "UNK16",      W218X_PORT2_FORMAT_UNK16,       W218X_PORT2_FORMAT_UNK16_SHIFT,         NULL,                                   0 },
    { "MUTE",       W218X_PORT2_FORMAT_MUTE,        W218X_PORT2_FORMAT_MUTE_SHIFT,          w218x_port2_format_fields_mute_values,  ARRAY_SIZE(w218x_port2_format_fields_mute_values) },
    { "UNK19",      W218X_PORT2_FORMAT_UNK19,       W218X_PORT2_FORMAT_UNK19_SHIFT,         NULL,                                   0 },
    { "UNK20",      W218X_PORT2_FORMAT_UNK20,       W218X_PORT2_FORMAT_UNK20_SHIFT,         NULL,                                   0 },
    { "UNK21",      W218X_PORT2_FORMAT_UNK21,       W218X_PORT2_FORMAT_UNK21_SHIFT,         NULL,                                   0 },
};

static const DebugRegField w218x_port2_clock_fields[] = {
    { "UNK0",           W218X_PORT2_CLOCK_UNK0,             W218X_PORT2_CLOCK_UNK0_SHIFT,           NULL,   0 },
    { "SWAP_BYTES",     W218X_PORT2_CLOCK_SWAP_BYTES,       W218X_PORT2_CLOCK_SWAP_BYTES_SHIFT,     NULL,   0 },
    { "SWAP_CHANNELS",  W218X_PORT2_CLOCK_SWAP_CHANNELS,    W218X_PORT2_CLOCK_SWAP_CHANNELS_SHIFT,  NULL,   0 },
    { "UNK3",           W218X_PORT2_CLOCK_UNK3,             W218X_PORT2_CLOCK_UNK3_SHIFT,           NULL,   0 },
    { "DIV",            W218X_PORT2_CLOCK_DIV,              W218X_PORT2_CLOCK_DIV_SHIFT,            NULL,   0 },
    { "UNK8",           W218X_PORT2_CLOCK_UNK8,             W218X_PORT2_CLOCK_UNK8_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_ssi_cntl_fields[] = {
    { "SSI_EN",     W218X_SSI_CNTL_SSI_EN,      W218X_SSI_CNTL_SSI_EN_SHIFT,    NULL,   0 },
    { "UNK1",       W218X_SSI_CNTL_UNK1,        W218X_SSI_CNTL_UNK1_SHIFT,      NULL,   0 },
    { "RX_EN",      W218X_SSI_CNTL_RX_EN,       W218X_SSI_CNTL_RX_EN_SHIFT,     NULL,   0 },
    { "UNK3",       W218X_SSI_CNTL_UNK3,        W218X_SSI_CNTL_UNK3_SHIFT,      NULL,   0 },
    { "SLOTS",      W218X_SSI_CNTL_SLOTS,       W218X_SSI_CNTL_SLOTS_SHIFT,     NULL,   0 },
    { "TX_SLOT",    W218X_SSI_CNTL_TX_SLOT,     W218X_SSI_CNTL_TX_SLOT_SHIFT,   NULL,   0 },
    { "UNK11",      W218X_SSI_CNTL_UNK11,       W218X_SSI_CNTL_UNK11_SHIFT,     NULL,   0 },
    { "UNK12",      W218X_SSI_CNTL_UNK12,       W218X_SSI_CNTL_UNK12_SHIFT,     NULL,   0 },
    { "ROUTE",      W218X_SSI_CNTL_ROUTE,       W218X_SSI_CNTL_ROUTE_SHIFT,     NULL,   0 },
    { "UNK15",      W218X_SSI_CNTL_UNK15,       W218X_SSI_CNTL_UNK15_SHIFT,     NULL,   0 },
    { "RX_SLOT",    W218X_SSI_CNTL_RX_SLOT,     W218X_SSI_CNTL_RX_SLOT_SHIFT,   NULL,   0 },
    { "UNK20",      W218X_SSI_CNTL_UNK20,       W218X_SSI_CNTL_UNK20_SHIFT,     NULL,   0 },
    { "WORD_LEN",   W218X_SSI_CNTL_WORD_LEN,    W218X_SSI_CNTL_WORD_LEN_SHIFT,  NULL,   0 },
    { "UNK26",      W218X_SSI_CNTL_UNK26,       W218X_SSI_CNTL_UNK26_SHIFT,     NULL,   0 },
    { "UNK28",      W218X_SSI_CNTL_UNK28,       W218X_SSI_CNTL_UNK28_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_audio_rx_buf_size_fields[] = {
    { "SIZE",   W218X_AUDIO_RX_BUF_SIZE_SIZE,   W218X_AUDIO_RX_BUF_SIZE_SIZE_SHIFT,     NULL,   0 },
    { "COUNT",  W218X_AUDIO_RX_BUF_SIZE_COUNT,  W218X_AUDIO_RX_BUF_SIZE_COUNT_SHIFT,    NULL,   0 },
    { "UNK19",  W218X_AUDIO_RX_BUF_SIZE_UNK19,  W218X_AUDIO_RX_BUF_SIZE_UNK19_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_rx_buf_addr_fields[] = {
    { "ADDR",   W218X_AUDIO_RX_BUF_ADDR_ADDR,   W218X_AUDIO_RX_BUF_ADDR_ADDR_SHIFT,     NULL,   0 },
    { "UNK24",  W218X_AUDIO_RX_BUF_ADDR_UNK24,  W218X_AUDIO_RX_BUF_ADDR_UNK24_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_rx_done_fifo_fields[] = {
    { "BUF",        W218X_AUDIO_RX_DONE_FIFO_BUF,       W218X_AUDIO_RX_DONE_FIFO_BUF_SHIFT,     NULL,   0 },
    { "OVERRUN",    W218X_AUDIO_RX_DONE_FIFO_OVERRUN,   W218X_AUDIO_RX_DONE_FIFO_OVERRUN_SHIFT, NULL,   0 },
    { "PARTIAL",    W218X_AUDIO_RX_DONE_FIFO_PARTIAL,   W218X_AUDIO_RX_DONE_FIFO_PARTIAL_SHIFT, NULL,   0 },
    { "UNK5",       W218X_AUDIO_RX_DONE_FIFO_UNK5,      W218X_AUDIO_RX_DONE_FIFO_UNK5_SHIFT,    NULL,   0 },
    { "SIZE",       W218X_AUDIO_RX_DONE_FIFO_SIZE,      W218X_AUDIO_RX_DONE_FIFO_SIZE_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_rx_level_fields[] = {
    { "DONE",   W218X_AUDIO_RX_LEVEL_DONE,  W218X_AUDIO_RX_LEVEL_DONE_SHIFT,    NULL,   0 },
    { "BUSY",   W218X_AUDIO_RX_LEVEL_BUSY,  W218X_AUDIO_RX_LEVEL_BUSY_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_rx_cntl_fields[] = {
    { "RELEASE",    W218X_AUDIO_RX_CNTL_RELEASE,    W218X_AUDIO_RX_CNTL_RELEASE_SHIFT,  NULL,   0 },
    { "RESET",      W218X_AUDIO_RX_CNTL_RESET,      W218X_AUDIO_RX_CNTL_RESET_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_tx_buf_size_fields[] = {
    { "SIZE",   W218X_AUDIO_TX_BUF_SIZE_SIZE,   W218X_AUDIO_TX_BUF_SIZE_SIZE_SHIFT,     NULL,   0 },
    { "UNK16",  W218X_AUDIO_TX_BUF_SIZE_UNK16,  W218X_AUDIO_TX_BUF_SIZE_UNK16_SHIFT,    NULL,   0 },
    { "UNK17",  W218X_AUDIO_TX_BUF_SIZE_UNK17,  W218X_AUDIO_TX_BUF_SIZE_UNK17_SHIFT,    NULL,   0 },
    { "UNK19",  W218X_AUDIO_TX_BUF_SIZE_UNK19,  W218X_AUDIO_TX_BUF_SIZE_UNK19_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_tx_buf_addr_fields[] = {
    { "ADDR",   W218X_AUDIO_TX_BUF_ADDR_ADDR,   W218X_AUDIO_TX_BUF_ADDR_ADDR_SHIFT,     NULL,   0 },
    { "TIMED",  W218X_AUDIO_TX_BUF_ADDR_TIMED,  W218X_AUDIO_TX_BUF_ADDR_TIMED_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_tx_level_fields[] = {
    { "WAITING",    W218X_AUDIO_TX_LEVEL_WAITING,   W218X_AUDIO_TX_LEVEL_WAITING_SHIFT, NULL,   0 },
    { "BUSY",       W218X_AUDIO_TX_LEVEL_BUSY,      W218X_AUDIO_TX_LEVEL_BUSY_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_tx_cntl_fields[] = {
    { "RESET",  W218X_AUDIO_TX_CNTL_RESET,  W218X_AUDIO_TX_CNTL_RESET_SHIFT,    NULL,   0 },
    { "UNK3",   W218X_AUDIO_TX_CNTL_UNK3,   W218X_AUDIO_TX_CNTL_UNK3_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_audio_rx_memory_limit_fields[] = {
    { "INTERVAL0",  W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL0,  W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL0_SHIFT,    NULL,   0 },
    { "UNK10",      W218X_AUDIO_RX_MEMORY_LIMIT_UNK10,      W218X_AUDIO_RX_MEMORY_LIMIT_UNK10_SHIFT,        NULL,   0 },
    { "INTERVAL1",  W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL1,  W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL1_SHIFT,    NULL,   0 },
    { "BURST",      W218X_AUDIO_RX_MEMORY_LIMIT_BURST,      W218X_AUDIO_RX_MEMORY_LIMIT_BURST_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_audio_tx_memory_limit_fields[] = {
    { "INTERVAL0",  W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL0,  W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL0_SHIFT,    NULL,   0 },
    { "UNK10",      W218X_AUDIO_TX_MEMORY_LIMIT_UNK10,      W218X_AUDIO_TX_MEMORY_LIMIT_UNK10_SHIFT,        NULL,   0 },
    { "INTERVAL1",  W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL1,  W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL1_SHIFT,    NULL,   0 },
    { "BURST",      W218X_AUDIO_TX_MEMORY_LIMIT_BURST,      W218X_AUDIO_TX_MEMORY_LIMIT_BURST_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_audio_route_cntl_fields[] = {
    { "ROUTE0",     W218X_AUDIO_ROUTE_CNTL_ROUTE0,      W218X_AUDIO_ROUTE_CNTL_ROUTE0_SHIFT,    NULL,   0 },
    { "UNK2",       W218X_AUDIO_ROUTE_CNTL_UNK2,        W218X_AUDIO_ROUTE_CNTL_UNK2_SHIFT,      NULL,   0 },
    { "ROUTE4",     W218X_AUDIO_ROUTE_CNTL_ROUTE4,      W218X_AUDIO_ROUTE_CNTL_ROUTE4_SHIFT,    NULL,   0 },
    { "ROUTE6",     W218X_AUDIO_ROUTE_CNTL_ROUTE6,      W218X_AUDIO_ROUTE_CNTL_ROUTE6_SHIFT,    NULL,   0 },
    { "UNK8",       W218X_AUDIO_ROUTE_CNTL_UNK8,        W218X_AUDIO_ROUTE_CNTL_UNK8_SHIFT,      NULL,   0 },
    { "ROUTE_EN",   W218X_AUDIO_ROUTE_CNTL_ROUTE_EN,    W218X_AUDIO_ROUTE_CNTL_ROUTE_EN_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_audio_port0_route_fields[] = {
    { "EXT_CLOCK",  W218X_AUDIO_PORT0_ROUTE_EXT_CLOCK,  W218X_AUDIO_PORT0_ROUTE_EXT_CLOCK_SHIFT,    NULL,   0 },
    { "UNK1",       W218X_AUDIO_PORT0_ROUTE_UNK1,       W218X_AUDIO_PORT0_ROUTE_UNK1_SHIFT,         NULL,   0 },
    { "SRC_SEL",    W218X_AUDIO_PORT0_ROUTE_SRC_SEL,    W218X_AUDIO_PORT0_ROUTE_SRC_SEL_SHIFT,      NULL,   0 },
    { "UNK6",       W218X_AUDIO_PORT0_ROUTE_UNK6,       W218X_AUDIO_PORT0_ROUTE_UNK6_SHIFT,         NULL,   0 },
    { "FMT31",      W218X_AUDIO_PORT0_ROUTE_FMT31,      W218X_AUDIO_PORT0_ROUTE_FMT31_SHIFT,        NULL,   0 },
    { "FMT30",      W218X_AUDIO_PORT0_ROUTE_FMT30,      W218X_AUDIO_PORT0_ROUTE_FMT30_SHIFT,        NULL,   0 },
    { "FMT29",      W218X_AUDIO_PORT0_ROUTE_FMT29,      W218X_AUDIO_PORT0_ROUTE_FMT29_SHIFT,        NULL,   0 },
    { "UNK11",      W218X_AUDIO_PORT0_ROUTE_UNK11,      W218X_AUDIO_PORT0_ROUTE_UNK11_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_audio_port1_route_fields[] = {
    { "EXT_CLOCK",  W218X_AUDIO_PORT1_ROUTE_EXT_CLOCK,  W218X_AUDIO_PORT1_ROUTE_EXT_CLOCK_SHIFT,    NULL,   0 },
    { "UNK1",       W218X_AUDIO_PORT1_ROUTE_UNK1,       W218X_AUDIO_PORT1_ROUTE_UNK1_SHIFT,         NULL,   0 },
    { "SRC_SEL",    W218X_AUDIO_PORT1_ROUTE_SRC_SEL,    W218X_AUDIO_PORT1_ROUTE_SRC_SEL_SHIFT,      NULL,   0 },
    { "UNK6",       W218X_AUDIO_PORT1_ROUTE_UNK6,       W218X_AUDIO_PORT1_ROUTE_UNK6_SHIFT,         NULL,   0 },
    { "FMT31",      W218X_AUDIO_PORT1_ROUTE_FMT31,      W218X_AUDIO_PORT1_ROUTE_FMT31_SHIFT,        NULL,   0 },
    { "FMT30",      W218X_AUDIO_PORT1_ROUTE_FMT30,      W218X_AUDIO_PORT1_ROUTE_FMT30_SHIFT,        NULL,   0 },
    { "FMT29",      W218X_AUDIO_PORT1_ROUTE_FMT29,      W218X_AUDIO_PORT1_ROUTE_FMT29_SHIFT,        NULL,   0 },
    { "UNK11",      W218X_AUDIO_PORT1_ROUTE_UNK11,      W218X_AUDIO_PORT1_ROUTE_UNK11_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_audio_port2_route_fields[] = {
    { "EXT_CLOCK",  W218X_AUDIO_PORT2_ROUTE_EXT_CLOCK,  W218X_AUDIO_PORT2_ROUTE_EXT_CLOCK_SHIFT,    NULL,   0 },
    { "UNK1",       W218X_AUDIO_PORT2_ROUTE_UNK1,       W218X_AUDIO_PORT2_ROUTE_UNK1_SHIFT,         NULL,   0 },
    { "SRC_SEL",    W218X_AUDIO_PORT2_ROUTE_SRC_SEL,    W218X_AUDIO_PORT2_ROUTE_SRC_SEL_SHIFT,      NULL,   0 },
    { "UNK6",       W218X_AUDIO_PORT2_ROUTE_UNK6,       W218X_AUDIO_PORT2_ROUTE_UNK6_SHIFT,         NULL,   0 },
    { "FMT31",      W218X_AUDIO_PORT2_ROUTE_FMT31,      W218X_AUDIO_PORT2_ROUTE_FMT31_SHIFT,        NULL,   0 },
    { "FMT30",      W218X_AUDIO_PORT2_ROUTE_FMT30,      W218X_AUDIO_PORT2_ROUTE_FMT30_SHIFT,        NULL,   0 },
    { "FMT29",      W218X_AUDIO_PORT2_ROUTE_FMT29,      W218X_AUDIO_PORT2_ROUTE_FMT29_SHIFT,        NULL,   0 },
    { "UNK11",      W218X_AUDIO_PORT2_ROUTE_UNK11,      W218X_AUDIO_PORT2_ROUTE_UNK11_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_audio_port_flags_fields[] = {
    { "PORT0_FLAGS",    W218X_AUDIO_PORT_FLAGS_PORT0_FLAGS, W218X_AUDIO_PORT_FLAGS_PORT0_FLAGS_SHIFT,   NULL,   0 },
    { "UNK2",           W218X_AUDIO_PORT_FLAGS_UNK2,        W218X_AUDIO_PORT_FLAGS_UNK2_SHIFT,          NULL,   0 },
    { "PORT1_FLAGS",    W218X_AUDIO_PORT_FLAGS_PORT1_FLAGS, W218X_AUDIO_PORT_FLAGS_PORT1_FLAGS_SHIFT,   NULL,   0 },
    { "UNK6",           W218X_AUDIO_PORT_FLAGS_UNK6,        W218X_AUDIO_PORT_FLAGS_UNK6_SHIFT,          NULL,   0 },
    { "PORT2_FLAGS",    W218X_AUDIO_PORT_FLAGS_PORT2_FLAGS, W218X_AUDIO_PORT_FLAGS_PORT2_FLAGS_SHIFT,   NULL,   0 },
    { "UNK10",          W218X_AUDIO_PORT_FLAGS_UNK10,       W218X_AUDIO_PORT_FLAGS_UNK10_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_mmreg_1d98_fields[] = {
    { "UNK0",   W218X_MMREG_1D98_UNK0,  W218X_MMREG_1D98_UNK0_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_1d9c_fields[] = {
    { "UNK0",   W218X_MMREG_1D9C_UNK0,  W218X_MMREG_1D9C_UNK0_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_mmreg_1da0_fields[] = {
    { "UNK0",   W218X_MMREG_1DA0_UNK0,  W218X_MMREG_1DA0_UNK0_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_audio_path0_cntl_fields[] = {
    { "UNK0",       W218X_AUDIO_PATH0_CNTL_UNK0,        W218X_AUDIO_PATH0_CNTL_UNK0_SHIFT,      NULL,   0 },
    { "UNK10",      W218X_AUDIO_PATH0_CNTL_UNK10,       W218X_AUDIO_PATH0_CNTL_UNK10_SHIFT,     NULL,   0 },
    { "ENABLES",    W218X_AUDIO_PATH0_CNTL_ENABLES,     W218X_AUDIO_PATH0_CNTL_ENABLES_SHIFT,   NULL,   0 },
    { "UNK15",      W218X_AUDIO_PATH0_CNTL_UNK15,       W218X_AUDIO_PATH0_CNTL_UNK15_SHIFT,     NULL,   0 },
    { "UNK17",      W218X_AUDIO_PATH0_CNTL_UNK17,       W218X_AUDIO_PATH0_CNTL_UNK17_SHIFT,     NULL,   0 },
    { "UNK18",      W218X_AUDIO_PATH0_CNTL_UNK18,       W218X_AUDIO_PATH0_CNTL_UNK18_SHIFT,     NULL,   0 },
    { "PATH_EN",    W218X_AUDIO_PATH0_CNTL_PATH_EN,     W218X_AUDIO_PATH0_CNTL_PATH_EN_SHIFT,   NULL,   0 },
    { "OEM_FLAGS",  W218X_AUDIO_PATH0_CNTL_OEM_FLAGS,   W218X_AUDIO_PATH0_CNTL_OEM_FLAGS_SHIFT, NULL,   0 },
    { "UNK27",      W218X_AUDIO_PATH0_CNTL_UNK27,       W218X_AUDIO_PATH0_CNTL_UNK27_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_audio_path1_cntl_fields[] = {
    { "UNK0",       W218X_AUDIO_PATH1_CNTL_UNK0,        W218X_AUDIO_PATH1_CNTL_UNK0_SHIFT,      NULL,   0 },
    { "UNK10",      W218X_AUDIO_PATH1_CNTL_UNK10,       W218X_AUDIO_PATH1_CNTL_UNK10_SHIFT,     NULL,   0 },
    { "ENABLES",    W218X_AUDIO_PATH1_CNTL_ENABLES,     W218X_AUDIO_PATH1_CNTL_ENABLES_SHIFT,   NULL,   0 },
    { "UNK15",      W218X_AUDIO_PATH1_CNTL_UNK15,       W218X_AUDIO_PATH1_CNTL_UNK15_SHIFT,     NULL,   0 },
    { "UNK18",      W218X_AUDIO_PATH1_CNTL_UNK18,       W218X_AUDIO_PATH1_CNTL_UNK18_SHIFT,     NULL,   0 },
    { "OEM_FLAGS",  W218X_AUDIO_PATH1_CNTL_OEM_FLAGS,   W218X_AUDIO_PATH1_CNTL_OEM_FLAGS_SHIFT, NULL,   0 },
    { "UNK27",      W218X_AUDIO_PATH1_CNTL_UNK27,       W218X_AUDIO_PATH1_CNTL_UNK27_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_audio_path2_cntl_fields[] = {
    { "UNK0",   W218X_AUDIO_PATH2_CNTL_UNK0,    W218X_AUDIO_PATH2_CNTL_UNK0_SHIFT,  NULL,   0 },
    { "UNK1",   W218X_AUDIO_PATH2_CNTL_UNK1,    W218X_AUDIO_PATH2_CNTL_UNK1_SHIFT,  NULL,   0 },
    { "UNK2",   W218X_AUDIO_PATH2_CNTL_UNK2,    W218X_AUDIO_PATH2_CNTL_UNK2_SHIFT,  NULL,   0 },
    { "UNK3",   W218X_AUDIO_PATH2_CNTL_UNK3,    W218X_AUDIO_PATH2_CNTL_UNK3_SHIFT,  NULL,   0 },
    { "UNK4",   W218X_AUDIO_PATH2_CNTL_UNK4,    W218X_AUDIO_PATH2_CNTL_UNK4_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_audio_path3_cntl_fields[] = {
    { "UNK0",   W218X_AUDIO_PATH3_CNTL_UNK0,    W218X_AUDIO_PATH3_CNTL_UNK0_SHIFT,  NULL,   0 },
    { "UNK10",  W218X_AUDIO_PATH3_CNTL_UNK10,   W218X_AUDIO_PATH3_CNTL_UNK10_SHIFT, NULL,   0 },
    { "SEL0",   W218X_AUDIO_PATH3_CNTL_SEL0,    W218X_AUDIO_PATH3_CNTL_SEL0_SHIFT,  NULL,   0 },
    { "UNK15",  W218X_AUDIO_PATH3_CNTL_UNK15,   W218X_AUDIO_PATH3_CNTL_UNK15_SHIFT, NULL,   0 },
    { "SEL1",   W218X_AUDIO_PATH3_CNTL_SEL1,    W218X_AUDIO_PATH3_CNTL_SEL1_SHIFT,  NULL,   0 },
    { "UNK19",  W218X_AUDIO_PATH3_CNTL_UNK19,   W218X_AUDIO_PATH3_CNTL_UNK19_SHIFT, NULL,   0 },
    { "SEL2",   W218X_AUDIO_PATH3_CNTL_SEL2,    W218X_AUDIO_PATH3_CNTL_SEL2_SHIFT,  NULL,   0 },
    { "UNK23",  W218X_AUDIO_PATH3_CNTL_UNK23,   W218X_AUDIO_PATH3_CNTL_UNK23_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_audio_path4_cntl_fields[] = {
    { "UNK0",   W218X_AUDIO_PATH4_CNTL_UNK0,    W218X_AUDIO_PATH4_CNTL_UNK0_SHIFT,  NULL,   0 },
    { "UNK10",  W218X_AUDIO_PATH4_CNTL_UNK10,   W218X_AUDIO_PATH4_CNTL_UNK10_SHIFT, NULL,   0 },
    { "SEL0",   W218X_AUDIO_PATH4_CNTL_SEL0,    W218X_AUDIO_PATH4_CNTL_SEL0_SHIFT,  NULL,   0 },
    { "UNK15",  W218X_AUDIO_PATH4_CNTL_UNK15,   W218X_AUDIO_PATH4_CNTL_UNK15_SHIFT, NULL,   0 },
    { "SEL1",   W218X_AUDIO_PATH4_CNTL_SEL1,    W218X_AUDIO_PATH4_CNTL_SEL1_SHIFT,  NULL,   0 },
    { "UNK19",  W218X_AUDIO_PATH4_CNTL_UNK19,   W218X_AUDIO_PATH4_CNTL_UNK19_SHIFT, NULL,   0 },
    { "SEL2",   W218X_AUDIO_PATH4_CNTL_SEL2,    W218X_AUDIO_PATH4_CNTL_SEL2_SHIFT,  NULL,   0 },
    { "UNK23",  W218X_AUDIO_PATH4_CNTL_UNK23,   W218X_AUDIO_PATH4_CNTL_UNK23_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_audio_path5_cntl_fields[] = {
    { "UNK0",   W218X_AUDIO_PATH5_CNTL_UNK0,    W218X_AUDIO_PATH5_CNTL_UNK0_SHIFT,  NULL,   0 },
    { "UNK10",  W218X_AUDIO_PATH5_CNTL_UNK10,   W218X_AUDIO_PATH5_CNTL_UNK10_SHIFT, NULL,   0 },
    { "UNK12",  W218X_AUDIO_PATH5_CNTL_UNK12,   W218X_AUDIO_PATH5_CNTL_UNK12_SHIFT, NULL,   0 },
    { "UNK13",  W218X_AUDIO_PATH5_CNTL_UNK13,   W218X_AUDIO_PATH5_CNTL_UNK13_SHIFT, NULL,   0 },
    { "UNK15",  W218X_AUDIO_PATH5_CNTL_UNK15,   W218X_AUDIO_PATH5_CNTL_UNK15_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dst_offset_fields[] = {
    { "DST_OFFSET", W218X_DST_OFFSET_DST_OFFSET,    W218X_DST_OFFSET_DST_OFFSET_SHIFT,  NULL,   0 },
    { "UNK24",      W218X_DST_OFFSET_UNK24,         W218X_DST_OFFSET_UNK24_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_dst_pitch_fields[] = {
    { "DST_PITCH",          W218X_DST_PITCH_DST_PITCH,          W218X_DST_PITCH_DST_PITCH_SHIFT,        NULL,   0 },
    { "MC_DST_PITCH_MUL",   W218X_DST_PITCH_MC_DST_PITCH_MUL,   W218X_DST_PITCH_MC_DST_PITCH_MUL_SHIFT, NULL,   0 },
    { "UNK16",              W218X_DST_PITCH_UNK16,              W218X_DST_PITCH_UNK16_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_src_pitch_offset_fields[] = {
    { "SRC_OFFSET",     W218X_SRC_PITCH_OFFSET_SRC_OFFSET,      W218X_SRC_PITCH_OFFSET_SRC_OFFSET_SHIFT,    NULL,   0 },
    { "SRC_PITCH",      W218X_SRC_PITCH_OFFSET_SRC_PITCH,       W218X_SRC_PITCH_OFFSET_SRC_PITCH_SHIFT,     NULL,   0 },
    { "SRC_PITCH_MUL",  W218X_SRC_PITCH_OFFSET_SRC_PITCH_MUL,   W218X_SRC_PITCH_OFFSET_SRC_PITCH_MUL_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_dst_pitch_offset_fields[] = {
    { "DST_OFFSET",         W218X_DST_PITCH_OFFSET_DST_OFFSET,          W218X_DST_PITCH_OFFSET_DST_OFFSET_SHIFT,        NULL,   0 },
    { "DST_PITCH",          W218X_DST_PITCH_OFFSET_DST_PITCH,           W218X_DST_PITCH_OFFSET_DST_PITCH_SHIFT,         NULL,   0 },
    { "MC_DST_PITCH_MUL",   W218X_DST_PITCH_OFFSET_MC_DST_PITCH_MUL,    W218X_DST_PITCH_OFFSET_MC_DST_PITCH_MUL_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_src_y_x_fields[] = {
    { "SRC_X",  W218X_SRC_Y_X_SRC_X,    W218X_SRC_Y_X_SRC_X_SHIFT,  NULL,   0 },
    { "SRC_Y",  W218X_SRC_Y_X_SRC_Y,    W218X_SRC_Y_X_SRC_Y_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dst_y_x_fields[] = {
    { "DST_X",  W218X_DST_Y_X_DST_X,    W218X_DST_Y_X_DST_X_SHIFT,  NULL,   0 },
    { "UNK14",  W218X_DST_Y_X_UNK14,    W218X_DST_Y_X_UNK14_SHIFT,  NULL,   0 },
    { "DST_Y",  W218X_DST_Y_X_DST_Y,    W218X_DST_Y_X_DST_Y_SHIFT,  NULL,   0 },
    { "UNK30",  W218X_DST_Y_X_UNK30,    W218X_DST_Y_X_UNK30_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dst_height_width_fields[] = {
    { "DST_WIDTH_B0",   W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B0,    W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B0_SHIFT,  NULL,   0 },
    { "DST_WIDTH_B1",   W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B1,    W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B1_SHIFT,  NULL,   0 },
    { "UNK14",          W218X_DST_HEIGHT_WIDTH_UNK14,           W218X_DST_HEIGHT_WIDTH_UNK14_SHIFT,         NULL,   0 },
    { "DST_HEIGHT",     W218X_DST_HEIGHT_WIDTH_DST_HEIGHT,      W218X_DST_HEIGHT_WIDTH_DST_HEIGHT_SHIFT,    NULL,   0 },
    { "UNK30",          W218X_DST_HEIGHT_WIDTH_UNK30,           W218X_DST_HEIGHT_WIDTH_UNK30_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_src_width_fields[] = {
    { "SRC_WIDTH",  W218X_SRC_WIDTH_SRC_WIDTH,  W218X_SRC_WIDTH_SRC_WIDTH_SHIFT,    NULL,   0 },
    { "UNK14",      W218X_SRC_WIDTH_UNK14,      W218X_SRC_WIDTH_UNK14_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_src_height_fields[] = {
    { "SRC_HEIGHT", W218X_SRC_HEIGHT_SRC_HEIGHT,    W218X_SRC_HEIGHT_SRC_HEIGHT_SHIFT,  NULL,   0 },
    { "UNK14",      W218X_SRC_HEIGHT_UNK14,         W218X_SRC_HEIGHT_UNK14_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_src_inc_fields[] = {
    { "SRC_XINC",   W218X_SRC_INC_SRC_XINC, W218X_SRC_INC_SRC_XINC_SHIFT,   NULL,   0 },
    { "UNK14",      W218X_SRC_INC_UNK14,    W218X_SRC_INC_UNK14_SHIFT,      NULL,   0 },
    { "SRC_YINC",   W218X_SRC_INC_SRC_YINC, W218X_SRC_INC_SRC_YINC_SHIFT,   NULL,   0 },
    { "UNK30",      W218X_SRC_INC_UNK30,    W218X_SRC_INC_UNK30_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_src2_x_y_fields[] = {
    { "SRC_Y",  W218X_SRC2_X_Y_SRC_Y,   W218X_SRC2_X_Y_SRC_Y_SHIFT, NULL,   0 },
    { "UNK14",  W218X_SRC2_X_Y_UNK14,   W218X_SRC2_X_Y_UNK14_SHIFT, NULL,   0 },
    { "SRC_X",  W218X_SRC2_X_Y_SRC_X,   W218X_SRC2_X_Y_SRC_X_SHIFT, NULL,   0 },
    { "UNK30",  W218X_SRC2_X_Y_UNK30,   W218X_SRC2_X_Y_UNK30_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_src2_offset_fields[] = {
    { "SRC2_OFFSET",    W218X_SRC2_OFFSET_SRC2_OFFSET,  W218X_SRC2_OFFSET_SRC2_OFFSET_SHIFT,    NULL,   0 },
    { "UNK24",          W218X_SRC2_OFFSET_UNK24,        W218X_SRC2_OFFSET_UNK24_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_src2_pitch_fields[] = {
    { "SRC2_PITCH",     W218X_SRC2_PITCH_SRC2_PITCH,        W218X_SRC2_PITCH_SRC2_PITCH_SHIFT,      NULL,   0 },
    { "SRC2_PITCH_MUL", W218X_SRC2_PITCH_SRC2_PITCH_MUL,    W218X_SRC2_PITCH_SRC2_PITCH_MUL_SHIFT,  NULL,   0 },
    { "UNK16",          W218X_SRC2_PITCH_UNK16,             W218X_SRC2_PITCH_UNK16_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_src2_pitch_offset_fields[] = {
    { "SRC2_OFFSET",    W218X_SRC2_PITCH_OFFSET_SRC2_OFFSET,    W218X_SRC2_PITCH_OFFSET_SRC2_OFFSET_SHIFT,  NULL,   0 },
    { "SRC2_PITCH",     W218X_SRC2_PITCH_OFFSET_SRC2_PITCH,     W218X_SRC2_PITCH_OFFSET_SRC2_PITCH_SHIFT,   NULL,   0 },
};

static const DebugRegValue w218x_dp_gui_master_cntl_fields_gmc_brush_datatype_values[] = {
    { "8x8MONOOPA",         W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8MONOOPA },
    { "8x8MONOTRA",         W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8MONOTRA },
    { "8x8MONOTRA_INV",     W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8MONOTRA_INV },
    { "32x1MONOOPA",        W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_32x1MONOOPA },
    { "32x1MONOTRA",        W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_32x1MONOTRA },
    { "32x1MONOTRA_INV",    W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_32x1MONOTRA_INV },
    { "8x8COLOR",           W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8COLOR },
    { "SOLIDCOLOR",         W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_SOLIDCOLOR },
    { "NONE",               W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_NONE },
};

static const DebugRegValue w218x_dp_gui_master_cntl_fields_gmc_dst_datatype_values[] = {
    { "4BPP",       W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_4BPP },
    { "8BPP",       W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_8BPP },
    { "16BPP_1555", W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_16BPP_1555 },
    { "16BPP_565",  W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_16BPP_565 },
    { "16BPP_444",  W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_16BPP_444 },
};

static const DebugRegValue w218x_dp_gui_master_cntl_fields_gmc_src_datatype_values[] = {
    { "1BPP_OPA",           W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_1BPP_OPA },
    { "1BPP_TRA",           W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_1BPP_TRA },
    { "1BPP_TRA_INV",       W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_1BPP_TRA_INV },
    { "COLOR_SAME_AS_DST",  W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_COLOR_SAME_AS_DST },
    { "SOLID_COLOR_BLT",    W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_SOLID_COLOR_BLT },
    { "4BPP",               W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_4BPP },
};

static const DebugRegValue w218x_dp_gui_master_cntl_fields_gmc_dp_src_source_values[] = {
    { "MEM_LINEAR",         W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_MEM_LINEAR },
    { "MEM_RECTANGULAR",    W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_MEM_RECTANGULAR },
    { "HOSTDATA_BIT",       W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_HOSTDATA_BIT },
    { "HOSTDATA_BYTE",      W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_HOSTDATA_BYTE },
};

static const DebugRegField w218x_dp_gui_master_cntl_fields[] = {
    { "GMC_SRC_PITCH_OFFSET_CNTL",  W218X_DP_GUI_MASTER_CNTL_GMC_SRC_PITCH_OFFSET_CNTL, W218X_DP_GUI_MASTER_CNTL_GMC_SRC_PITCH_OFFSET_CNTL_SHIFT,   NULL,                                                       0 },
    { "GMC_DST_PITCH_OFFSET_CNTL",  W218X_DP_GUI_MASTER_CNTL_GMC_DST_PITCH_OFFSET_CNTL, W218X_DP_GUI_MASTER_CNTL_GMC_DST_PITCH_OFFSET_CNTL_SHIFT,   NULL,                                                       0 },
    { "GMC_SRC_CLIPPING",           W218X_DP_GUI_MASTER_CNTL_GMC_SRC_CLIPPING,          W218X_DP_GUI_MASTER_CNTL_GMC_SRC_CLIPPING_SHIFT,            NULL,                                                       0 },
    { "GMC_DST_CLIPPING",           W218X_DP_GUI_MASTER_CNTL_GMC_DST_CLIPPING,          W218X_DP_GUI_MASTER_CNTL_GMC_DST_CLIPPING_SHIFT,            NULL,                                                       0 },
    { "GMC_BRUSH_DATATYPE",         W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE,        W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_SHIFT,          w218x_dp_gui_master_cntl_fields_gmc_brush_datatype_values,  ARRAY_SIZE(w218x_dp_gui_master_cntl_fields_gmc_brush_datatype_values) },
    { "GMC_DST_DATATYPE",           W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE,          W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_SHIFT,            w218x_dp_gui_master_cntl_fields_gmc_dst_datatype_values,    ARRAY_SIZE(w218x_dp_gui_master_cntl_fields_gmc_dst_datatype_values) },
    { "GMC_SRC_DATATYPE",           W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE,          W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_SHIFT,            w218x_dp_gui_master_cntl_fields_gmc_src_datatype_values,    ARRAY_SIZE(w218x_dp_gui_master_cntl_fields_gmc_src_datatype_values) },
    { "GMC_BYTE_PIX_ORDER",         W218X_DP_GUI_MASTER_CNTL_GMC_BYTE_PIX_ORDER,        W218X_DP_GUI_MASTER_CNTL_GMC_BYTE_PIX_ORDER_SHIFT,          NULL,                                                       0 },
    { "GMC_DEFAULT_SEL",            W218X_DP_GUI_MASTER_CNTL_GMC_DEFAULT_SEL,           W218X_DP_GUI_MASTER_CNTL_GMC_DEFAULT_SEL_SHIFT,             NULL,                                                       0 },
    { "GMC_ROP3",                   W218X_DP_GUI_MASTER_CNTL_GMC_ROP3,                  W218X_DP_GUI_MASTER_CNTL_GMC_ROP3_SHIFT,                    NULL,                                                       0 },
    { "GMC_DP_SRC_SOURCE",          W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE,         W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_SHIFT,           w218x_dp_gui_master_cntl_fields_gmc_dp_src_source_values,   ARRAY_SIZE(w218x_dp_gui_master_cntl_fields_gmc_dp_src_source_values) },
    { "GMC_CLR_CMP_FCN_DIS",        W218X_DP_GUI_MASTER_CNTL_GMC_CLR_CMP_FCN_DIS,       W218X_DP_GUI_MASTER_CNTL_GMC_CLR_CMP_FCN_DIS_SHIFT,         NULL,                                                       0 },
    { "UNK29",                      W218X_DP_GUI_MASTER_CNTL_UNK29,                     W218X_DP_GUI_MASTER_CNTL_UNK29_SHIFT,                       NULL,                                                       0 },
    { "GMC_WR_MSK_DIS",             W218X_DP_GUI_MASTER_CNTL_GMC_WR_MSK_DIS,            W218X_DP_GUI_MASTER_CNTL_GMC_WR_MSK_DIS_SHIFT,              NULL,                                                       0 },
    { "GMC_DP_OP",                  W218X_DP_GUI_MASTER_CNTL_GMC_DP_OP,                 W218X_DP_GUI_MASTER_CNTL_GMC_DP_OP_SHIFT,                   NULL,                                                       0 },
};

static const DebugRegField w218x_brush_y_x_fields[] = {
    { "BRUSH_X",    W218X_BRUSH_Y_X_BRUSH_X,    W218X_BRUSH_Y_X_BRUSH_X_SHIFT,  NULL,   0 },
    { "UNK6",       W218X_BRUSH_Y_X_UNK6,       W218X_BRUSH_Y_X_UNK6_SHIFT,     NULL,   0 },
    { "BRUSH_Y",    W218X_BRUSH_Y_X_BRUSH_Y,    W218X_BRUSH_Y_X_BRUSH_Y_SHIFT,  NULL,   0 },
    { "UNK14",      W218X_BRUSH_Y_X_UNK14,      W218X_BRUSH_Y_X_UNK14_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dp_brush_bkgd_clr_fields[] = {
    { "DP_BRUSH_BKGD_CLR",  W218X_DP_BRUSH_BKGD_CLR_DP_BRUSH_BKGD_CLR,  W218X_DP_BRUSH_BKGD_CLR_DP_BRUSH_BKGD_CLR_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dp_brush_frgd_clr_fields[] = {
    { "DP_BRUSH_FRGD_CLR",  W218X_DP_BRUSH_FRGD_CLR_DP_BRUSH_FRGD_CLR,  W218X_DP_BRUSH_FRGD_CLR_DP_BRUSH_FRGD_CLR_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_src2_width_fields[] = {
    { "SRC2_WIDTH", W218X_SRC2_WIDTH_SRC2_WIDTH,    W218X_SRC2_WIDTH_SRC2_WIDTH_SHIFT,  NULL,   0 },
    { "UNK14",      W218X_SRC2_WIDTH_UNK14,         W218X_SRC2_WIDTH_UNK14_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_src2_height_fields[] = {
    { "SRC2_HEIGHT",    W218X_SRC2_HEIGHT_SRC2_HEIGHT,  W218X_SRC2_HEIGHT_SRC2_HEIGHT_SHIFT,    NULL,   0 },
    { "UNK14",          W218X_SRC2_HEIGHT_UNK14,        W218X_SRC2_HEIGHT_UNK14_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_src2_inc_fields[] = {
    { "SRC2_XINC",  W218X_SRC2_INC_SRC2_XINC,   W218X_SRC2_INC_SRC2_XINC_SHIFT, NULL,   0 },
    { "UNK14",      W218X_SRC2_INC_UNK14,       W218X_SRC2_INC_UNK14_SHIFT,     NULL,   0 },
    { "SRC2_YINC",  W218X_SRC2_INC_SRC2_YINC,   W218X_SRC2_INC_SRC2_YINC_SHIFT, NULL,   0 },
    { "UNK30",      W218X_SRC2_INC_UNK30,       W218X_SRC2_INC_UNK30_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_brush_offset_fields[] = {
    { "BRUSH_OFFSET",   W218X_BRUSH_OFFSET_BRUSH_OFFSET,    W218X_BRUSH_OFFSET_BRUSH_OFFSET_SHIFT,  NULL,   0 },
    { "UNK24",          W218X_BRUSH_OFFSET_UNK24,           W218X_BRUSH_OFFSET_UNK24_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_dst_line_start_fields[] = {
    { "DST_START_X",    W218X_DST_LINE_START_DST_START_X,   W218X_DST_LINE_START_DST_START_X_SHIFT, NULL,   0 },
    { "UNK14",          W218X_DST_LINE_START_UNK14,         W218X_DST_LINE_START_UNK14_SHIFT,       NULL,   0 },
    { "DST_START_Y",    W218X_DST_LINE_START_DST_START_Y,   W218X_DST_LINE_START_DST_START_Y_SHIFT, NULL,   0 },
    { "UNK30",          W218X_DST_LINE_START_UNK30,         W218X_DST_LINE_START_UNK30_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_dst_line_end_fields[] = {
    { "DST_END_X",      W218X_DST_LINE_END_DST_END_X,       W218X_DST_LINE_END_DST_END_X_SHIFT,     NULL,   0 },
    { "UNK14",          W218X_DST_LINE_END_UNK14,           W218X_DST_LINE_END_UNK14_SHIFT,         NULL,   0 },
    { "DST_END_Y_B0",   W218X_DST_LINE_END_DST_END_Y_B0,    W218X_DST_LINE_END_DST_END_Y_B0_SHIFT,  NULL,   0 },
    { "DST_END_Y_B1",   W218X_DST_LINE_END_DST_END_Y_B1,    W218X_DST_LINE_END_DST_END_Y_B1_SHIFT,  NULL,   0 },
    { "UNK30",          W218X_DST_LINE_END_UNK30,           W218X_DST_LINE_END_UNK30_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_default_pitch_offset_fields[] = {
    { "OFFSET", W218X_DEFAULT_PITCH_OFFSET_OFFSET,  W218X_DEFAULT_PITCH_OFFSET_OFFSET_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_DEFAULT_PITCH_OFFSET_PITCH,   W218X_DEFAULT_PITCH_OFFSET_PITCH_SHIFT,     NULL,   0 },
};

static const DebugRegField w218x_default_sc_bottom_right_fields[] = {
    { "DEFAULT_SC_RIGHT",   W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT,     W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT_SHIFT,   NULL,   0 },
    { "UNK14",              W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK14,                W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK14_SHIFT,              NULL,   0 },
    { "DEFAULT_SC_BOTTOM",  W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM,    W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM_SHIFT,  NULL,   0 },
    { "UNK30",              W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK30,                W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK30_SHIFT,              NULL,   0 },
};

static const DebugRegField w218x_default2_sc_bottom_right_fields[] = {
    { "DEFAULT_SC_RIGHT",   W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT,    W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT_SHIFT,  NULL,   0 },
    { "UNK14",              W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK14,               W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK14_SHIFT,             NULL,   0 },
    { "DEFAULT_SC_BOTTOM",  W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM,   W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM_SHIFT, NULL,   0 },
    { "UNK30",              W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK30,               W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK30_SHIFT,             NULL,   0 },
};

static const DebugRegField w218x_ref1_pitch_offset_fields[] = {
    { "OFFSET", W218X_REF1_PITCH_OFFSET_OFFSET, W218X_REF1_PITCH_OFFSET_OFFSET_SHIFT,   NULL,   0 },
    { "UNK20",  W218X_REF1_PITCH_OFFSET_UNK20,  W218X_REF1_PITCH_OFFSET_UNK20_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_REF1_PITCH_OFFSET_PITCH,  W218X_REF1_PITCH_OFFSET_PITCH_SHIFT,    NULL,   0 },
    { "UNK30",  W218X_REF1_PITCH_OFFSET_UNK30,  W218X_REF1_PITCH_OFFSET_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_ref2_pitch_offset_fields[] = {
    { "OFFSET", W218X_REF2_PITCH_OFFSET_OFFSET, W218X_REF2_PITCH_OFFSET_OFFSET_SHIFT,   NULL,   0 },
    { "UNK20",  W218X_REF2_PITCH_OFFSET_UNK20,  W218X_REF2_PITCH_OFFSET_UNK20_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_REF2_PITCH_OFFSET_PITCH,  W218X_REF2_PITCH_OFFSET_PITCH_SHIFT,    NULL,   0 },
    { "UNK30",  W218X_REF2_PITCH_OFFSET_UNK30,  W218X_REF2_PITCH_OFFSET_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_ref3_pitch_offset_fields[] = {
    { "OFFSET", W218X_REF3_PITCH_OFFSET_OFFSET, W218X_REF3_PITCH_OFFSET_OFFSET_SHIFT,   NULL,   0 },
    { "UNK20",  W218X_REF3_PITCH_OFFSET_UNK20,  W218X_REF3_PITCH_OFFSET_UNK20_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_REF3_PITCH_OFFSET_PITCH,  W218X_REF3_PITCH_OFFSET_PITCH_SHIFT,    NULL,   0 },
    { "UNK30",  W218X_REF3_PITCH_OFFSET_UNK30,  W218X_REF3_PITCH_OFFSET_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_ref4_pitch_offset_fields[] = {
    { "OFFSET", W218X_REF4_PITCH_OFFSET_OFFSET, W218X_REF4_PITCH_OFFSET_OFFSET_SHIFT,   NULL,   0 },
    { "UNK20",  W218X_REF4_PITCH_OFFSET_UNK20,  W218X_REF4_PITCH_OFFSET_UNK20_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_REF4_PITCH_OFFSET_PITCH,  W218X_REF4_PITCH_OFFSET_PITCH_SHIFT,    NULL,   0 },
    { "UNK30",  W218X_REF4_PITCH_OFFSET_UNK30,  W218X_REF4_PITCH_OFFSET_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_ref5_pitch_offset_fields[] = {
    { "OFFSET", W218X_REF5_PITCH_OFFSET_OFFSET, W218X_REF5_PITCH_OFFSET_OFFSET_SHIFT,   NULL,   0 },
    { "UNK20",  W218X_REF5_PITCH_OFFSET_UNK20,  W218X_REF5_PITCH_OFFSET_UNK20_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_REF5_PITCH_OFFSET_PITCH,  W218X_REF5_PITCH_OFFSET_PITCH_SHIFT,    NULL,   0 },
    { "UNK30",  W218X_REF5_PITCH_OFFSET_UNK30,  W218X_REF5_PITCH_OFFSET_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_ref6_pitch_offset_fields[] = {
    { "OFFSET", W218X_REF6_PITCH_OFFSET_OFFSET, W218X_REF6_PITCH_OFFSET_OFFSET_SHIFT,   NULL,   0 },
    { "UNK20",  W218X_REF6_PITCH_OFFSET_UNK20,  W218X_REF6_PITCH_OFFSET_UNK20_SHIFT,    NULL,   0 },
    { "PITCH",  W218X_REF6_PITCH_OFFSET_PITCH,  W218X_REF6_PITCH_OFFSET_PITCH_SHIFT,    NULL,   0 },
    { "UNK30",  W218X_REF6_PITCH_OFFSET_UNK30,  W218X_REF6_PITCH_OFFSET_UNK30_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dst_width_x_fields[] = {
    { "DST_X",          W218X_DST_WIDTH_X_DST_X,        W218X_DST_WIDTH_X_DST_X_SHIFT,          NULL,   0 },
    { "UNK14",          W218X_DST_WIDTH_X_UNK14,        W218X_DST_WIDTH_X_UNK14_SHIFT,          NULL,   0 },
    { "DST_WIDTH_B0",   W218X_DST_WIDTH_X_DST_WIDTH_B0, W218X_DST_WIDTH_X_DST_WIDTH_B0_SHIFT,   NULL,   0 },
    { "DST_WIDTH_B1",   W218X_DST_WIDTH_X_DST_WIDTH_B1, W218X_DST_WIDTH_X_DST_WIDTH_B1_SHIFT,   NULL,   0 },
    { "UNK30",          W218X_DST_WIDTH_X_UNK30,        W218X_DST_WIDTH_X_UNK30_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_dst_height_width_8_fields[] = {
    { "UNK0",           W218X_DST_HEIGHT_WIDTH_8_UNK0,          W218X_DST_HEIGHT_WIDTH_8_UNK0_SHIFT,            NULL,   0 },
    { "DST_WIDTH_B0",   W218X_DST_HEIGHT_WIDTH_8_DST_WIDTH_B0,  W218X_DST_HEIGHT_WIDTH_8_DST_WIDTH_B0_SHIFT,    NULL,   0 },
    { "DST_HEIGHT",     W218X_DST_HEIGHT_WIDTH_8_DST_HEIGHT,    W218X_DST_HEIGHT_WIDTH_8_DST_HEIGHT_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_src_x_y_fields[] = {
    { "SRC_Y",  W218X_SRC_X_Y_SRC_Y,    W218X_SRC_X_Y_SRC_Y_SHIFT,  NULL,   0 },
    { "UNK14",  W218X_SRC_X_Y_UNK14,    W218X_SRC_X_Y_UNK14_SHIFT,  NULL,   0 },
    { "SRC_X",  W218X_SRC_X_Y_SRC_X,    W218X_SRC_X_Y_SRC_X_SHIFT,  NULL,   0 },
    { "UNK30",  W218X_SRC_X_Y_UNK30,    W218X_SRC_X_Y_UNK30_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dst_x_y_fields[] = {
    { "DST_Y",  W218X_DST_X_Y_DST_Y,    W218X_DST_X_Y_DST_Y_SHIFT,  NULL,   0 },
    { "UNK14",  W218X_DST_X_Y_UNK14,    W218X_DST_X_Y_UNK14_SHIFT,  NULL,   0 },
    { "DST_X",  W218X_DST_X_Y_DST_X,    W218X_DST_X_Y_DST_X_SHIFT,  NULL,   0 },
    { "UNK30",  W218X_DST_X_Y_UNK30,    W218X_DST_X_Y_UNK30_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_dst_width_height_fields[] = {
    { "DST_HEIGHT",     W218X_DST_WIDTH_HEIGHT_DST_HEIGHT,      W218X_DST_WIDTH_HEIGHT_DST_HEIGHT_SHIFT,    NULL,   0 },
    { "UNK14",          W218X_DST_WIDTH_HEIGHT_UNK14,           W218X_DST_WIDTH_HEIGHT_UNK14_SHIFT,         NULL,   0 },
    { "DST_WIDTH_B0",   W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B0,    W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B0_SHIFT,  NULL,   0 },
    { "DST_WIDTH_B1",   W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B1,    W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B1_SHIFT,  NULL,   0 },
    { "UNK30",          W218X_DST_WIDTH_HEIGHT_UNK30,           W218X_DST_WIDTH_HEIGHT_UNK30_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_dst_height_y_fields[] = {
    { "DST_Y",      W218X_DST_HEIGHT_Y_DST_Y,       W218X_DST_HEIGHT_Y_DST_Y_SHIFT,         NULL,   0 },
    { "UNK14",      W218X_DST_HEIGHT_Y_UNK14,       W218X_DST_HEIGHT_Y_UNK14_SHIFT,         NULL,   0 },
    { "DST_HEIGHT", W218X_DST_HEIGHT_Y_DST_HEIGHT,  W218X_DST_HEIGHT_Y_DST_HEIGHT_SHIFT,    NULL,   0 },
    { "UNK30",      W218X_DST_HEIGHT_Y_UNK30,       W218X_DST_HEIGHT_Y_UNK30_SHIFT,         NULL,   0 },
};

static const DebugRegField w218x_src_offset_fields[] = {
    { "SRC_OFFSET", W218X_SRC_OFFSET_SRC_OFFSET,    W218X_SRC_OFFSET_SRC_OFFSET_SHIFT,  NULL,   0 },
    { "UNK24",      W218X_SRC_OFFSET_UNK24,         W218X_SRC_OFFSET_UNK24_SHIFT,       NULL,   0 },
};

static const DebugRegField w218x_src_pitch_fields[] = {
    { "SRC_PITCH",      W218X_SRC_PITCH_SRC_PITCH,      W218X_SRC_PITCH_SRC_PITCH_SHIFT,        NULL,   0 },
    { "SRC_PITCH_MUL",  W218X_SRC_PITCH_SRC_PITCH_MUL,  W218X_SRC_PITCH_SRC_PITCH_MUL_SHIFT,    NULL,   0 },
    { "UNK16",          W218X_SRC_PITCH_UNK16,          W218X_SRC_PITCH_UNK16_SHIFT,            NULL,   0 },
};

static const DebugRegField w218x_sc_top_left_fields[] = {
    { "SC_LEFT",    W218X_SC_TOP_LEFT_SC_LEFT,  W218X_SC_TOP_LEFT_SC_LEFT_SHIFT,    NULL,   0 },
    { "UNK14",      W218X_SC_TOP_LEFT_UNK14,    W218X_SC_TOP_LEFT_UNK14_SHIFT,      NULL,   0 },
    { "SC_TOP",     W218X_SC_TOP_LEFT_SC_TOP,   W218X_SC_TOP_LEFT_SC_TOP_SHIFT,     NULL,   0 },
    { "UNK30",      W218X_SC_TOP_LEFT_UNK30,    W218X_SC_TOP_LEFT_UNK30_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_sc_bottom_right_fields[] = {
    { "SC_RIGHT",   W218X_SC_BOTTOM_RIGHT_SC_RIGHT,     W218X_SC_BOTTOM_RIGHT_SC_RIGHT_SHIFT,   NULL,   0 },
    { "UNK14",      W218X_SC_BOTTOM_RIGHT_UNK14,        W218X_SC_BOTTOM_RIGHT_UNK14_SHIFT,      NULL,   0 },
    { "SC_BOTTOM",  W218X_SC_BOTTOM_RIGHT_SC_BOTTOM,    W218X_SC_BOTTOM_RIGHT_SC_BOTTOM_SHIFT,  NULL,   0 },
    { "UNK30",      W218X_SC_BOTTOM_RIGHT_UNK30,        W218X_SC_BOTTOM_RIGHT_UNK30_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_src_sc_bottom_right_fields[] = {
    { "SC_RIGHT",   W218X_SRC_SC_BOTTOM_RIGHT_SC_RIGHT,     W218X_SRC_SC_BOTTOM_RIGHT_SC_RIGHT_SHIFT,   NULL,   0 },
    { "UNK14",      W218X_SRC_SC_BOTTOM_RIGHT_UNK14,        W218X_SRC_SC_BOTTOM_RIGHT_UNK14_SHIFT,      NULL,   0 },
    { "SC_BOTTOM",  W218X_SRC_SC_BOTTOM_RIGHT_SC_BOTTOM,    W218X_SRC_SC_BOTTOM_RIGHT_SC_BOTTOM_SHIFT,  NULL,   0 },
    { "UNK30",      W218X_SRC_SC_BOTTOM_RIGHT_UNK30,        W218X_SRC_SC_BOTTOM_RIGHT_UNK30_SHIFT,      NULL,   0 },
};

static const DebugRegField w218x_dp_cntl_fields[] = {
    { "DST_X_DIR",      W218X_DP_CNTL_DST_X_DIR,    W218X_DP_CNTL_DST_X_DIR_SHIFT,      NULL,   0 },
    { "DST_Y_DIR",      W218X_DP_CNTL_DST_Y_DIR,    W218X_DP_CNTL_DST_Y_DIR_SHIFT,      NULL,   0 },
    { "SRC_X_DIR",      W218X_DP_CNTL_SRC_X_DIR,    W218X_DP_CNTL_SRC_X_DIR_SHIFT,      NULL,   0 },
    { "SRC_Y_DIR",      W218X_DP_CNTL_SRC_Y_DIR,    W218X_DP_CNTL_SRC_Y_DIR_SHIFT,      NULL,   0 },
    { "DST_MAJOR_X",    W218X_DP_CNTL_DST_MAJOR_X,  W218X_DP_CNTL_DST_MAJOR_X_SHIFT,    NULL,   0 },
    { "SRC_MAJOR_X",    W218X_DP_CNTL_SRC_MAJOR_X,  W218X_DP_CNTL_SRC_MAJOR_X_SHIFT,    NULL,   0 },
    { "UNK6",           W218X_DP_CNTL_UNK6,         W218X_DP_CNTL_UNK6_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_dp_cntl_dst_dir_fields[] = {
    { "UNK0",       W218X_DP_CNTL_DST_DIR_UNK0,         W218X_DP_CNTL_DST_DIR_UNK0_SHIFT,       NULL,   0 },
    { "DST_Y_DIR",  W218X_DP_CNTL_DST_DIR_DST_Y_DIR,    W218X_DP_CNTL_DST_DIR_DST_Y_DIR_SHIFT,  NULL,   0 },
    { "UNK16",      W218X_DP_CNTL_DST_DIR_UNK16,        W218X_DP_CNTL_DST_DIR_UNK16_SHIFT,      NULL,   0 },
    { "DST_X_DIR",  W218X_DP_CNTL_DST_DIR_DST_X_DIR,    W218X_DP_CNTL_DST_DIR_DST_X_DIR_SHIFT,  NULL,   0 },
};

static const DebugRegValue w218x_mvc_cntl_start_fields_mc_cntl_width_height_sel_values[] = {
    { "SIZE_8X4",   W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SIZE_8X4 },
    { "SIZE_8X8",   W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SIZE_8X8 },
};

static const DebugRegField w218x_mvc_cntl_start_fields[] = {
    { "MC_CNTL_SRC_1_INDEX",        W218X_MVC_CNTL_START_MC_CNTL_SRC_1_INDEX,       W218X_MVC_CNTL_START_MC_CNTL_SRC_1_INDEX_SHIFT,         NULL,                                                           0 },
    { "MC_CNTL_DST_OFFSET",         W218X_MVC_CNTL_START_MC_CNTL_DST_OFFSET,        W218X_MVC_CNTL_START_MC_CNTL_DST_OFFSET_SHIFT,          NULL,                                                           0 },
    { "MC_DST_PITCH_MUL",           W218X_MVC_CNTL_START_MC_DST_PITCH_MUL,          W218X_MVC_CNTL_START_MC_DST_PITCH_MUL_SHIFT,            NULL,                                                           0 },
    { "MC_CNTL_SRC_2_INDEX",        W218X_MVC_CNTL_START_MC_CNTL_SRC_2_INDEX,       W218X_MVC_CNTL_START_MC_CNTL_SRC_2_INDEX_SHIFT,         NULL,                                                           0 },
    { "MC_CNTL_WIDTH_HEIGHT_SEL",   W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL,  W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SHIFT,    w218x_mvc_cntl_start_fields_mc_cntl_width_height_sel_values,    ARRAY_SIZE(w218x_mvc_cntl_start_fields_mc_cntl_width_height_sel_values) },
};

static const DebugRegField w218x_global_alpha_fields[] = {
    { "ALPHA_R",    W218X_GLOBAL_ALPHA_ALPHA_R, W218X_GLOBAL_ALPHA_ALPHA_R_SHIFT,   NULL,   0 },
    { "ALPHA_G",    W218X_GLOBAL_ALPHA_ALPHA_G, W218X_GLOBAL_ALPHA_ALPHA_G_SHIFT,   NULL,   0 },
    { "ALPHA_B",    W218X_GLOBAL_ALPHA_ALPHA_B, W218X_GLOBAL_ALPHA_ALPHA_B_SHIFT,   NULL,   0 },
    { "ALPHA_A",    W218X_GLOBAL_ALPHA_ALPHA_A, W218X_GLOBAL_ALPHA_ALPHA_A_SHIFT,   NULL,   0 },
};

static const DebugRegValue w218x_e2_arithmetic_cntl_fields_opcode_values[] = {
    { "GLBALP_ADD_SRC2",    W218X_E2_ARITHMETIC_CNTL_OPCODE_GLBALP_ADD_SRC2 },
    { "GLBALP_SUB_SRC2",    W218X_E2_ARITHMETIC_CNTL_OPCODE_GLBALP_SUB_SRC2 },
    { "SRC1_ADD_SRC2",      W218X_E2_ARITHMETIC_CNTL_OPCODE_SRC1_ADD_SRC2 },
    { "SRC1_SUB_SRC2",      W218X_E2_ARITHMETIC_CNTL_OPCODE_SRC1_SUB_SRC2 },
    { "DST_SADDBLEND_SRC2", W218X_E2_ARITHMETIC_CNTL_OPCODE_DST_SADDBLEND_SRC2 },
    { "DST_CADDBLEND_SRC2", W218X_E2_ARITHMETIC_CNTL_OPCODE_DST_CADDBLEND_SRC2 },
    { "DST_CSUBBLEND_SRC2", W218X_E2_ARITHMETIC_CNTL_OPCODE_DST_CSUBBLEND_SRC2 },
    { "LF_SRC2",            W218X_E2_ARITHMETIC_CNTL_OPCODE_LF_SRC2 },
    { "SCALE_SRC2",         W218X_E2_ARITHMETIC_CNTL_OPCODE_SCALE_SRC2 },
    { "STRETCH_SRC2",       W218X_E2_ARITHMETIC_CNTL_OPCODE_STRETCH_SRC2 },
    { "SRC1_4BPPCPYWEXP",   W218X_E2_ARITHMETIC_CNTL_OPCODE_SRC1_4BPPCPYWEXP },
    { "MC1",                W218X_E2_ARITHMETIC_CNTL_OPCODE_MC1 },
    { "MC2",                W218X_E2_ARITHMETIC_CNTL_OPCODE_MC2 },
    { "MC1_IDCT",           W218X_E2_ARITHMETIC_CNTL_OPCODE_MC1_IDCT },
    { "MC2_IDCT",           W218X_E2_ARITHMETIC_CNTL_OPCODE_MC2_IDCT },
    { "IDCT_ONLY_IFRAME",   W218X_E2_ARITHMETIC_CNTL_OPCODE_IDCT_ONLY_IFRAME },
    { "DELTA",              W218X_E2_ARITHMETIC_CNTL_OPCODE_DELTA },
};

static const DebugRegValue w218x_e2_arithmetic_cntl_fields_srcblend_values[] = {
    { "GLOBALALPHA",    W218X_E2_ARITHMETIC_CNTL_SRCBLEND_GLOBALALPHA },
    { "ZERO",           W218X_E2_ARITHMETIC_CNTL_SRCBLEND_ZERO },
    { "SRC2ALPHA",      W218X_E2_ARITHMETIC_CNTL_SRCBLEND_SRC2ALPHA },
    { "DSTALPHA",       W218X_E2_ARITHMETIC_CNTL_SRCBLEND_DSTALPHA },
    { "ALPHA1PLANE",    W218X_E2_ARITHMETIC_CNTL_SRCBLEND_ALPHA1PLANE },
};

static const DebugRegValue w218x_e2_arithmetic_cntl_fields_dstblend_values[] = {
    { "GLOBALALPHA",    W218X_E2_ARITHMETIC_CNTL_DSTBLEND_GLOBALALPHA },
    { "ZERO",           W218X_E2_ARITHMETIC_CNTL_DSTBLEND_ZERO },
};

static const DebugRegField w218x_e2_arithmetic_cntl_fields[] = {
    { "OPCODE",                 W218X_E2_ARITHMETIC_CNTL_OPCODE,                    W218X_E2_ARITHMETIC_CNTL_OPCODE_SHIFT,                  w218x_e2_arithmetic_cntl_fields_opcode_values,      ARRAY_SIZE(w218x_e2_arithmetic_cntl_fields_opcode_values) },
    { "SHIFTRIGHT",             W218X_E2_ARITHMETIC_CNTL_SHIFTRIGHT,                W218X_E2_ARITHMETIC_CNTL_SHIFTRIGHT_SHIFT,              NULL,                                               0 },
    { "CLAMP",                  W218X_E2_ARITHMETIC_CNTL_CLAMP,                     W218X_E2_ARITHMETIC_CNTL_CLAMP_SHIFT,                   NULL,                                               0 },
    { "ROUNDING",               W218X_E2_ARITHMETIC_CNTL_ROUNDING,                  W218X_E2_ARITHMETIC_CNTL_ROUNDING_SHIFT,                NULL,                                               0 },
    { "FILTER_N",               W218X_E2_ARITHMETIC_CNTL_FILTER_N,                  W218X_E2_ARITHMETIC_CNTL_FILTER_N_SHIFT,                NULL,                                               0 },
    { "SHIFT_LEFT",             W218X_E2_ARITHMETIC_CNTL_SHIFT_LEFT,                W218X_E2_ARITHMETIC_CNTL_SHIFT_LEFT_SHIFT,              NULL,                                               0 },
    { "SRCBLEND_INV",           W218X_E2_ARITHMETIC_CNTL_SRCBLEND_INV,              W218X_E2_ARITHMETIC_CNTL_SRCBLEND_INV_SHIFT,            NULL,                                               0 },
    { "SRCBLEND",               W218X_E2_ARITHMETIC_CNTL_SRCBLEND,                  W218X_E2_ARITHMETIC_CNTL_SRCBLEND_SHIFT,                w218x_e2_arithmetic_cntl_fields_srcblend_values,    ARRAY_SIZE(w218x_e2_arithmetic_cntl_fields_srcblend_values) },
    { "UNK21",                  W218X_E2_ARITHMETIC_CNTL_UNK21,                     W218X_E2_ARITHMETIC_CNTL_UNK21_SHIFT,                   NULL,                                               0 },
    { "DSTBLEND_INV",           W218X_E2_ARITHMETIC_CNTL_DSTBLEND_INV,              W218X_E2_ARITHMETIC_CNTL_DSTBLEND_INV_SHIFT,            NULL,                                               0 },
    { "DSTBLEND",               W218X_E2_ARITHMETIC_CNTL_DSTBLEND,                  W218X_E2_ARITHMETIC_CNTL_DSTBLEND_SHIFT,                w218x_e2_arithmetic_cntl_fields_dstblend_values,    ARRAY_SIZE(w218x_e2_arithmetic_cntl_fields_dstblend_values) },
    { "DST_SIGNED",             W218X_E2_ARITHMETIC_CNTL_DST_SIGNED,                W218X_E2_ARITHMETIC_CNTL_DST_SIGNED_SHIFT,              NULL,                                               0 },
    { "AUTOINC",                W218X_E2_ARITHMETIC_CNTL_AUTOINC,                   W218X_E2_ARITHMETIC_CNTL_AUTOINC_SHIFT,                 NULL,                                               0 },
    { "MC_BLEND_ROUND_DISABLE", W218X_E2_ARITHMETIC_CNTL_MC_BLEND_ROUND_DISABLE,    W218X_E2_ARITHMETIC_CNTL_MC_BLEND_ROUND_DISABLE_SHIFT,  NULL,                                               0 },
};

static const DebugRegValue w218x_clr_cmp_cntl_fields_clr_cmp_fcn_src_values[] = {
    { "FALSE",      W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_FALSE },
    { "TRUE",       W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_TRUE },
    { "DRAWONEQ",   W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_DRAWONEQ },
    { "DRAWONNEQ",  W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_DRAWONNEQ },
    { "FLIPONEQ",   W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_FLIPONEQ },
};

static const DebugRegValue w218x_clr_cmp_cntl_fields_clr_cmp_fcn_dst_values[] = {
    { "FALSE",      W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_FALSE },
    { "TRUE",       W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_TRUE },
    { "DRAWONEQ",   W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_DRAWONEQ },
    { "DRAWONNEQ",  W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_DRAWONNEQ },
};

static const DebugRegValue w218x_clr_cmp_cntl_fields_clr_cmp_src_values[] = {
    { "DST",        W218X_CLR_CMP_CNTL_CLR_CMP_SRC_DST },
    { "SRC",        W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SRC },
    { "SRCANDDST",  W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SRCANDDST },
    { "HILITE",     W218X_CLR_CMP_CNTL_CLR_CMP_SRC_HILITE },
};

static const DebugRegField w218x_clr_cmp_cntl_fields[] = {
    { "CLR_CMP_FCN_SRC",    W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC, W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_SHIFT,   w218x_clr_cmp_cntl_fields_clr_cmp_fcn_src_values,   ARRAY_SIZE(w218x_clr_cmp_cntl_fields_clr_cmp_fcn_src_values) },
    { "UNK3",               W218X_CLR_CMP_CNTL_UNK3,            W218X_CLR_CMP_CNTL_UNK3_SHIFT,              NULL,                                               0 },
    { "CLR_CMP_FCN_DST",    W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST, W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_SHIFT,   w218x_clr_cmp_cntl_fields_clr_cmp_fcn_dst_values,   ARRAY_SIZE(w218x_clr_cmp_cntl_fields_clr_cmp_fcn_dst_values) },
    { "UNK11",              W218X_CLR_CMP_CNTL_UNK11,           W218X_CLR_CMP_CNTL_UNK11_SHIFT,             NULL,                                               0 },
    { "CLR_CMP_SRC",        W218X_CLR_CMP_CNTL_CLR_CMP_SRC,     W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SHIFT,       w218x_clr_cmp_cntl_fields_clr_cmp_src_values,       ARRAY_SIZE(w218x_clr_cmp_cntl_fields_clr_cmp_src_values) },
    { "UNK26",              W218X_CLR_CMP_CNTL_UNK26,           W218X_CLR_CMP_CNTL_UNK26_SHIFT,             NULL,                                               0 },
};

static const DebugRegField w218x_clr_cmp_clr_src_fields[] = {
    { "CLR_CMP_CLR_SRC",    W218X_CLR_CMP_CLR_SRC_CLR_CMP_CLR_SRC,  W218X_CLR_CMP_CLR_SRC_CLR_CMP_CLR_SRC_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_clr_cmp_clr_dst_fields[] = {
    { "CLR_CMP_CLR_DST",    W218X_CLR_CMP_CLR_DST_CLR_CMP_CLR_DST,  W218X_CLR_CMP_CLR_DST_CLR_CMP_CLR_DST_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_clr_cmp_msk_fields[] = {
    { "CLR_CMP_MSK",    W218X_CLR_CMP_MSK_CLR_CMP_MSK,  W218X_CLR_CMP_MSK_CLR_CMP_MSK_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dp_src_frgd_clr_fields[] = {
    { "DP_SRC_FRGD_CLR",    W218X_DP_SRC_FRGD_CLR_DP_SRC_FRGD_CLR,  W218X_DP_SRC_FRGD_CLR_DP_SRC_FRGD_CLR_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_dp_src_bkgd_clr_fields[] = {
    { "DP_SRC_BKGD_CLR",    W218X_DP_SRC_BKGD_CLR_DP_SRC_BKGD_CLR,  W218X_DP_SRC_BKGD_CLR_DP_SRC_BKGD_CLR_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_debug0_fields[] = {
    { "UNK0",               W218X_DEBUG0_UNK0,              W218X_DEBUG0_UNK0_SHIFT,            NULL,   0 },
    { "UNK16",              W218X_DEBUG0_UNK16,             W218X_DEBUG0_UNK16_SHIFT,           NULL,   0 },
    { "LINE_LAST_POINT",    W218X_DEBUG0_LINE_LAST_POINT,   W218X_DEBUG0_LINE_LAST_POINT_SHIFT, NULL,   0 },
    { "SRC_BIT_REVERSE",    W218X_DEBUG0_SRC_BIT_REVERSE,   W218X_DEBUG0_SRC_BIT_REVERSE_SHIFT, NULL,   0 },
    { "UNK19",              W218X_DEBUG0_UNK19,             W218X_DEBUG0_UNK19_SHIFT,           NULL,   0 },
    { "UNK24",              W218X_DEBUG0_UNK24,             W218X_DEBUG0_UNK24_SHIFT,           NULL,   0 },
};

static const DebugRegField w218x_debug1_fields[] = {
    { "UNK0",           W218X_DEBUG1_UNK0,          W218X_DEBUG1_UNK0_SHIFT,        NULL,   0 },
    { "UNK16",          W218X_DEBUG1_UNK16,         W218X_DEBUG1_UNK16_SHIFT,       NULL,   0 },
    { "FORCE_DELTA",    W218X_DEBUG1_FORCE_DELTA,   W218X_DEBUG1_FORCE_DELTA_SHIFT, NULL,   0 },
    { "UNK19",          W218X_DEBUG1_UNK19,         W218X_DEBUG1_UNK19_SHIFT,       NULL,   0 },
    { "UNK24",          W218X_DEBUG1_UNK24,         W218X_DEBUG1_UNK24_SHIFT,       NULL,   0 },
};

static const DebugRegValue w218x_dp_datatype_fields_dp_dst_datatype_values[] = {
    { "BPP16_565",  W218X_DP_DATATYPE_DP_DST_DATATYPE_BPP16_565 },
};

static const DebugRegValue w218x_dp_datatype_fields_dp_brush_datatype_values[] = {
    { "NONE",   W218X_DP_DATATYPE_DP_BRUSH_DATATYPE_NONE },
};

static const DebugRegValue w218x_dp_datatype_fields_dp_src2_type_values[] = {
    { "BRUSH",  W218X_DP_DATATYPE_DP_SRC2_TYPE_BRUSH },
    { "SRC",    W218X_DP_DATATYPE_DP_SRC2_TYPE_SRC },
};

static const DebugRegValue w218x_dp_datatype_fields_dp_src2_datatype_values[] = {
    { "COLOR_SAME_AS_DST",  W218X_DP_DATATYPE_DP_SRC2_DATATYPE_COLOR_SAME_AS_DST },
};

static const DebugRegValue w218x_dp_datatype_fields_dp_src_datatype_values[] = {
    { "1BPP_OPA",           W218X_DP_DATATYPE_DP_SRC_DATATYPE_1BPP_OPA },
    { "1BPP_TRA",           W218X_DP_DATATYPE_DP_SRC_DATATYPE_1BPP_TRA },
    { "COLOR_SAME_AS_DST",  W218X_DP_DATATYPE_DP_SRC_DATATYPE_COLOR_SAME_AS_DST },
    { "SOLID_COLOR_BLT",    W218X_DP_DATATYPE_DP_SRC_DATATYPE_SOLID_COLOR_BLT },
    { "4BPP",               W218X_DP_DATATYPE_DP_SRC_DATATYPE_4BPP },
};

static const DebugRegValue w218x_dp_datatype_fields_brush_size_values[] = {
    { "8X8",    W218X_DP_DATATYPE_BRUSH_SIZE_8X8 },
    { "16X16",  W218X_DP_DATATYPE_BRUSH_SIZE_16X16 },
    { "32X32",  W218X_DP_DATATYPE_BRUSH_SIZE_32X32 },
    { "64X64",  W218X_DP_DATATYPE_BRUSH_SIZE_64X64 },
};

static const DebugRegField w218x_dp_datatype_fields[] = {
    { "DP_DST_DATATYPE",    W218X_DP_DATATYPE_DP_DST_DATATYPE,      W218X_DP_DATATYPE_DP_DST_DATATYPE_SHIFT,    w218x_dp_datatype_fields_dp_dst_datatype_values,    ARRAY_SIZE(w218x_dp_datatype_fields_dp_dst_datatype_values) },
    { "UNK4",               W218X_DP_DATATYPE_UNK4,                 W218X_DP_DATATYPE_UNK4_SHIFT,               NULL,                                               0 },
    { "DP_BRUSH_DATATYPE",  W218X_DP_DATATYPE_DP_BRUSH_DATATYPE,    W218X_DP_DATATYPE_DP_BRUSH_DATATYPE_SHIFT,  w218x_dp_datatype_fields_dp_brush_datatype_values,  ARRAY_SIZE(w218x_dp_datatype_fields_dp_brush_datatype_values) },
    { "DP_SRC2_TYPE",       W218X_DP_DATATYPE_DP_SRC2_TYPE,         W218X_DP_DATATYPE_DP_SRC2_TYPE_SHIFT,       w218x_dp_datatype_fields_dp_src2_type_values,       ARRAY_SIZE(w218x_dp_datatype_fields_dp_src2_type_values) },
    { "DP_SRC2_DATATYPE",   W218X_DP_DATATYPE_DP_SRC2_DATATYPE,     W218X_DP_DATATYPE_DP_SRC2_DATATYPE_SHIFT,   w218x_dp_datatype_fields_dp_src2_datatype_values,   ARRAY_SIZE(w218x_dp_datatype_fields_dp_src2_datatype_values) },
    { "DP_SRC_DATATYPE",    W218X_DP_DATATYPE_DP_SRC_DATATYPE,      W218X_DP_DATATYPE_DP_SRC_DATATYPE_SHIFT,    w218x_dp_datatype_fields_dp_src_datatype_values,    ARRAY_SIZE(w218x_dp_datatype_fields_dp_src_datatype_values) },
    { "UNK19",              W218X_DP_DATATYPE_UNK19,                W218X_DP_DATATYPE_UNK19_SHIFT,              NULL,                                               0 },
    { "BRUSH_SIZE",         W218X_DP_DATATYPE_BRUSH_SIZE,           W218X_DP_DATATYPE_BRUSH_SIZE_SHIFT,         w218x_dp_datatype_fields_brush_size_values,         ARRAY_SIZE(w218x_dp_datatype_fields_brush_size_values) },
    { "UNK26",              W218X_DP_DATATYPE_UNK26,                W218X_DP_DATATYPE_UNK26_SHIFT,              NULL,                                               0 },
    { "DP_BYTE_PIX_ORDER",  W218X_DP_DATATYPE_DP_BYTE_PIX_ORDER,    W218X_DP_DATATYPE_DP_BYTE_PIX_ORDER_SHIFT,  NULL,                                               0 },
    { "UNK31",              W218X_DP_DATATYPE_UNK31,                W218X_DP_DATATYPE_UNK31_SHIFT,              NULL,                                               0 },
};

static const DebugRegValue w218x_dp_mix_fields_dp_src_source_values[] = {
    { "MEM_LINEAR",         W218X_DP_MIX_DP_SRC_SOURCE_MEM_LINEAR },
    { "MEM_RECTANGULAR",    W218X_DP_MIX_DP_SRC_SOURCE_MEM_RECTANGULAR },
    { "HOSTDATA_BIT",       W218X_DP_MIX_DP_SRC_SOURCE_HOSTDATA_BIT },
    { "HOSTDATA_BYTE",      W218X_DP_MIX_DP_SRC_SOURCE_HOSTDATA_BYTE },
};

static const DebugRegValue w218x_dp_mix_fields_dp_src2_source_values[] = {
    { "MEM_LINEAR",         W218X_DP_MIX_DP_SRC2_SOURCE_MEM_LINEAR },
    { "MEM_RECTANGULAR",    W218X_DP_MIX_DP_SRC2_SOURCE_MEM_RECTANGULAR },
    { "HOSTDATA_BIT",       W218X_DP_MIX_DP_SRC2_SOURCE_HOSTDATA_BIT },
    { "HOSTDATA_BYTE",      W218X_DP_MIX_DP_SRC2_SOURCE_HOSTDATA_BYTE },
};

static const DebugRegValue w218x_dp_mix_fields_dp_rop4_mask_source_values[] = {
    { "HOSTDATA_BIT",   W218X_DP_MIX_DP_ROP4_MASK_SOURCE_HOSTDATA_BIT },
};

static const DebugRegField w218x_dp_mix_fields[] = {
    { "DP_ROP4_BKGD",               W218X_DP_MIX_DP_ROP4_BKGD,              W218X_DP_MIX_DP_ROP4_BKGD_SHIFT,                NULL,                                           0 },
    { "DP_SRC_SOURCE",              W218X_DP_MIX_DP_SRC_SOURCE,             W218X_DP_MIX_DP_SRC_SOURCE_SHIFT,               w218x_dp_mix_fields_dp_src_source_values,       ARRAY_SIZE(w218x_dp_mix_fields_dp_src_source_values) },
    { "DP_SRC2_SOURCE",             W218X_DP_MIX_DP_SRC2_SOURCE,            W218X_DP_MIX_DP_SRC2_SOURCE_SHIFT,              w218x_dp_mix_fields_dp_src2_source_values,      ARRAY_SIZE(w218x_dp_mix_fields_dp_src2_source_values) },
    { "UNK14",                      W218X_DP_MIX_UNK14,                     W218X_DP_MIX_UNK14_SHIFT,                       NULL,                                           0 },
    { "DP_ROP3",                    W218X_DP_MIX_DP_ROP3,                   W218X_DP_MIX_DP_ROP3_SHIFT,                     NULL,                                           0 },
    { "DP_OP",                      W218X_DP_MIX_DP_OP,                     W218X_DP_MIX_DP_OP_SHIFT,                       NULL,                                           0 },
    { "DP_ROP_TYPE",                W218X_DP_MIX_DP_ROP_TYPE,               W218X_DP_MIX_DP_ROP_TYPE_SHIFT,                 NULL,                                           0 },
    { "DP_ROP4_MASK_SOURCE",        W218X_DP_MIX_DP_ROP4_MASK_SOURCE,       W218X_DP_MIX_DP_ROP4_MASK_SOURCE_SHIFT,         w218x_dp_mix_fields_dp_rop4_mask_source_values, ARRAY_SIZE(w218x_dp_mix_fields_dp_rop4_mask_source_values) },
    { "UNK29",                      W218X_DP_MIX_UNK29,                     W218X_DP_MIX_UNK29_SHIFT,                       NULL,                                           0 },
    { "DIS_ROP_SRC_USES_DST_W_H",   W218X_DP_MIX_DIS_ROP_SRC_USES_DST_W_H,  W218X_DP_MIX_DIS_ROP_SRC_USES_DST_W_H_SHIFT,    NULL,                                           0 },
    { "DIS_SRC_USES_DST_DIRMAJ",    W218X_DP_MIX_DIS_SRC_USES_DST_DIRMAJ,   W218X_DP_MIX_DIS_SRC_USES_DST_DIRMAJ_SHIFT,     NULL,                                           0 },
};

static const DebugRegField w218x_dp_write_msk_fields[] = {
    { "DP_WRITE_MSK",   W218X_DP_WRITE_MSK_DP_WRITE_MSK,    W218X_DP_WRITE_MSK_DP_WRITE_MSK_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_host_data_fields[] = {
    { "HOST_DATA",  W218X_HOST_DATA_HOST_DATA,  W218X_HOST_DATA_HOST_DATA_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_host_data_last_fields[] = {
    { "HOST_DATA_LAST", W218X_HOST_DATA_LAST_HOST_DATA_LAST,    W218X_HOST_DATA_LAST_HOST_DATA_LAST_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_mmreg_23e8_fields[] = {
    { "UNK0",   W218X_MMREG_23E8_UNK0,  W218X_MMREG_23E8_UNK0_SHIFT,    NULL,   0 },
    { "UNK1",   W218X_MMREG_23E8_UNK1,  W218X_MMREG_23E8_UNK1_SHIFT,    NULL,   0 },
    { "UNK2",   W218X_MMREG_23E8_UNK2,  W218X_MMREG_23E8_UNK2_SHIFT,    NULL,   0 },
    { "UNK4",   W218X_MMREG_23E8_UNK4,  W218X_MMREG_23E8_UNK4_SHIFT,    NULL,   0 },
    { "UNK6",   W218X_MMREG_23E8_UNK6,  W218X_MMREG_23E8_UNK6_SHIFT,    NULL,   0 },
    { "UNK8",   W218X_MMREG_23E8_UNK8,  W218X_MMREG_23E8_UNK8_SHIFT,    NULL,   0 },
    { "UNK10",  W218X_MMREG_23E8_UNK10, W218X_MMREG_23E8_UNK10_SHIFT,   NULL,   0 },
    { "UNK11",  W218X_MMREG_23E8_UNK11, W218X_MMREG_23E8_UNK11_SHIFT,   NULL,   0 },
    { "UNK12",  W218X_MMREG_23E8_UNK12, W218X_MMREG_23E8_UNK12_SHIFT,   NULL,   0 },
    { "UNK14",  W218X_MMREG_23E8_UNK14, W218X_MMREG_23E8_UNK14_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_wait_until_fields[] = {
    { "UNK0",                       W218X_WAIT_UNTIL_UNK0,                      W218X_WAIT_UNTIL_UNK0_SHIFT,                        NULL,   0 },
    { "WAIT_OV1_DB_BUF_UPDATE",     W218X_WAIT_UNTIL_WAIT_OV1_DB_BUF_UPDATE,    W218X_WAIT_UNTIL_WAIT_OV1_DB_BUF_UPDATE_SHIFT,      NULL,   0 },
    { "WAIT_DB_BUF_UPDATE",         W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE,        W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE_SHIFT,          NULL,   0 },
    { "WAIT_VSYNC",                 W218X_WAIT_UNTIL_WAIT_VSYNC,                W218X_WAIT_UNTIL_WAIT_VSYNC_SHIFT,                  NULL,   0 },
    { "UNK5",                       W218X_WAIT_UNTIL_UNK5,                      W218X_WAIT_UNTIL_UNK5_SHIFT,                        NULL,   0 },
    { "WAIT_RTDMA_IDLE",            W218X_WAIT_UNTIL_WAIT_RTDMA_IDLE,           W218X_WAIT_UNTIL_WAIT_RTDMA_IDLE_SHIFT,             NULL,   0 },
    { "WAIT_RTDMA_VIP_WRITE_IDLE",  W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE, W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE_SHIFT,   NULL,   0 },
    { "WAIT_RTDMA_VP_WRITE_IDLE",   W218X_WAIT_UNTIL_WAIT_RTDMA_VP_WRITE_IDLE,  W218X_WAIT_UNTIL_WAIT_RTDMA_VP_WRITE_IDLE_SHIFT,    NULL,   0 },
    { "WAIT_DMA_IDLE",              W218X_WAIT_UNTIL_WAIT_DMA_IDLE,             W218X_WAIT_UNTIL_WAIT_DMA_IDLE_SHIFT,               NULL,   0 },
    { "WAIT_CMDFIFO",               W218X_WAIT_UNTIL_WAIT_CMDFIFO,              W218X_WAIT_UNTIL_WAIT_CMDFIFO_SHIFT,                NULL,   0 },
    { "UNK11",                      W218X_WAIT_UNTIL_UNK11,                     W218X_WAIT_UNTIL_UNK11_SHIFT,                       NULL,   0 },
    { "WAIT_2D_IDLE",               W218X_WAIT_UNTIL_WAIT_2D_IDLE,              W218X_WAIT_UNTIL_WAIT_2D_IDLE_SHIFT,                NULL,   0 },
    { "WAIT_3D_IDLECLEAN",          W218X_WAIT_UNTIL_WAIT_3D_IDLECLEAN,         W218X_WAIT_UNTIL_WAIT_3D_IDLECLEAN_SHIFT,           NULL,   0 },
    { "WAIT_2D_IDLECLEAN",          W218X_WAIT_UNTIL_WAIT_2D_IDLECLEAN,         W218X_WAIT_UNTIL_WAIT_2D_IDLECLEAN_SHIFT,           NULL,   0 },
    { "UNK17",                      W218X_WAIT_UNTIL_UNK17,                     W218X_WAIT_UNTIL_UNK17_SHIFT,                       NULL,   0 },
    { "WAIT_BM_CLEAN",              W218X_WAIT_UNTIL_WAIT_BM_CLEAN,             W218X_WAIT_UNTIL_WAIT_BM_CLEAN_SHIFT,               NULL,   0 },
    { "UNK19",                      W218X_WAIT_UNTIL_UNK19,                     W218X_WAIT_UNTIL_UNK19_SHIFT,                       NULL,   0 },
    { "CMDFIFO_ENTRIES",            W218X_WAIT_UNTIL_CMDFIFO_ENTRIES,           W218X_WAIT_UNTIL_CMDFIFO_ENTRIES_SHIFT,             NULL,   0 },
    { "UNK27",                      W218X_WAIT_UNTIL_UNK27,                     W218X_WAIT_UNTIL_UNK27_SHIFT,                       NULL,   0 },
};

static const DebugRegField w218x_mmreg_240c_fields[] = {
    { "UNK0",   W218X_MMREG_240C_UNK0,  W218X_MMREG_240C_UNK0_SHIFT,    NULL,   0 },
};

static const DebugReg w218x_regs[] = {
    { "CHIP_ID",                        W218X_CHIP_ID,                      w218x_chip_id_fields,                       ARRAY_SIZE(w218x_chip_id_fields) },
    { "REVISION_ID",                    W218X_REVISION_ID,                  w218x_revision_id_fields,                   ARRAY_SIZE(w218x_revision_id_fields) },
    { "WRAP_BUF_A",                     W218X_WRAP_BUF_A,                   w218x_wrap_buf_a_fields,                    ARRAY_SIZE(w218x_wrap_buf_a_fields) },
    { "WRAP_BUF_B",                     W218X_WRAP_BUF_B,                   w218x_wrap_buf_b_fields,                    ARRAY_SIZE(w218x_wrap_buf_b_fields) },
    { "WRAP_TOP_DIR",                   W218X_WRAP_TOP_DIR,                 w218x_wrap_top_dir_fields,                  ARRAY_SIZE(w218x_wrap_top_dir_fields) },
    { "WRAP_START_DIR",                 W218X_WRAP_START_DIR,               w218x_wrap_start_dir_fields,                ARRAY_SIZE(w218x_wrap_start_dir_fields) },
    { "CIF_CNTL",                       W218X_CIF_CNTL,                     w218x_cif_cntl_fields,                      ARRAY_SIZE(w218x_cif_cntl_fields) },
    { "CFGREG_BASE",                    W218X_CFGREG_BASE,                  w218x_cfgreg_base_fields,                   ARRAY_SIZE(w218x_cfgreg_base_fields) },
    { "CIF_IO",                         W218X_CIF_IO,                       w218x_cif_io_fields,                        ARRAY_SIZE(w218x_cif_io_fields) },
    { "CIF_READ_DBG",                   W218X_CIF_READ_DBG,                 w218x_cif_read_dbg_fields,                  ARRAY_SIZE(w218x_cif_read_dbg_fields) },
    { "CIF_WRITE_DBG",                  W218X_CIF_WRITE_DBG,                w218x_cif_write_dbg_fields,                 ARRAY_SIZE(w218x_cif_write_dbg_fields) },
    { "QSPI_CONTROL_1",                 W218X_QSPI_CONTROL_1,               w218x_qspi_control_1_fields,                ARRAY_SIZE(w218x_qspi_control_1_fields) },
    { "QSPI_CONTROL_2",                 W218X_QSPI_CONTROL_2,               w218x_qspi_control_2_fields,                ARRAY_SIZE(w218x_qspi_control_2_fields) },
    { "QSPI_STATUS",                    W218X_QSPI_STATUS,                  w218x_qspi_status_fields,                   ARRAY_SIZE(w218x_qspi_status_fields) },
    { "QSPI_DEBUG",                     W218X_QSPI_DEBUG,                   w218x_qspi_debug_fields,                    ARRAY_SIZE(w218x_qspi_debug_fields) },
    { "CIF_CNTL_DBG",                   W218X_CIF_CNTL_DBG,                 w218x_cif_cntl_dbg_fields,                  ARRAY_SIZE(w218x_cif_cntl_dbg_fields) },
    { "CIF_PF_CNTL",                    W218X_CIF_PF_CNTL,                  w218x_cif_pf_cntl_fields,                   ARRAY_SIZE(w218x_cif_pf_cntl_fields) },
    { "MMREG_048",                      W218X_MMREG_048,                    w218x_mmreg_048_fields,                     ARRAY_SIZE(w218x_mmreg_048_fields) },
    { "MMREG_04C",                      W218X_MMREG_04C,                    w218x_mmreg_04c_fields,                     ARRAY_SIZE(w218x_mmreg_04c_fields) },
    { "MMREG_050",                      W218X_MMREG_050,                    w218x_mmreg_050_fields,                     ARRAY_SIZE(w218x_mmreg_050_fields) },
    { "MMREG_054",                      W218X_MMREG_054,                    NULL,                                       0 },
    { "HOST_IF_CNTL",                   W218X_HOST_IF_CNTL,                 w218x_host_if_cntl_fields,                  ARRAY_SIZE(w218x_host_if_cntl_fields) },
    { "MMREG_080",                      W218X_MMREG_080,                    NULL,                                       0 },
    { "PLL_REF_FB_DIV",                 W218X_PLL_REF_FB_DIV,               w218x_pll_ref_fb_div_fields,                ARRAY_SIZE(w218x_pll_ref_fb_div_fields) },
    { "PLL_CNTL",                       W218X_PLL_CNTL,                     w218x_pll_cntl_fields,                      ARRAY_SIZE(w218x_pll_cntl_fields) },
    { "SCLK_CNTL",                      W218X_SCLK_CNTL,                    w218x_sclk_cntl_fields,                     ARRAY_SIZE(w218x_sclk_cntl_fields) },
    { "PCLK_SCLK_CNTL",                 W218X_PCLK_SCLK_CNTL,               w218x_pclk_sclk_cntl_fields,                ARRAY_SIZE(w218x_pclk_sclk_cntl_fields) },
    { "CLK_TEST_CNTL",                  W218X_CLK_TEST_CNTL,                w218x_clk_test_cntl_fields,                 ARRAY_SIZE(w218x_clk_test_cntl_fields) },
    { "PWRMGT_CNTL",                    W218X_PWRMGT_CNTL,                  w218x_pwrmgt_cntl_fields,                   ARRAY_SIZE(w218x_pwrmgt_cntl_fields) },
    { "PWRMGT_CNTL_2",                  W218X_PWRMGT_CNTL_2,                w218x_pwrmgt_cntl_2_fields,                 ARRAY_SIZE(w218x_pwrmgt_cntl_2_fields) },
    { "CLK_TEST_STATUS",                W218X_CLK_TEST_STATUS,              w218x_clk_test_status_fields,               ARRAY_SIZE(w218x_clk_test_status_fields) },
    { "PLL_32_REF_FB_DIV",              W218X_PLL_32_REF_FB_DIV,            w218x_pll_32_ref_fb_div_fields,             ARRAY_SIZE(w218x_pll_32_ref_fb_div_fields) },
    { "PLL_32_CNTL",                    W218X_PLL_32_CNTL,                  w218x_pll_32_cntl_fields,                   ARRAY_SIZE(w218x_pll_32_cntl_fields) },
    { "CCLK_CNTL",                      W218X_CCLK_CNTL,                    w218x_cclk_cntl_fields,                     ARRAY_SIZE(w218x_cclk_cntl_fields) },
    { "VCLK_CNTL",                      W218X_VCLK_CNTL,                    w218x_vclk_cntl_fields,                     ARRAY_SIZE(w218x_vclk_cntl_fields) },
    { "DYN_VOLT_CNTL",                  W218X_DYN_VOLT_CNTL,                w218x_dyn_volt_cntl_fields,                 ARRAY_SIZE(w218x_dyn_volt_cntl_fields) },
    { "MMREG_0C8",                      W218X_MMREG_0C8,                    NULL,                                       0 },
    { "TFT_CLI_CLK_CNTL",               W218X_TFT_CLI_CLK_CNTL,             w218x_tft_cli_clk_cntl_fields,              ARRAY_SIZE(w218x_tft_cli_clk_cntl_fields) },
    { "PLL_32_I2S_REF_FB_DIV",          W218X_PLL_32_I2S_REF_FB_DIV,        w218x_pll_32_i2s_ref_fb_div_fields,         ARRAY_SIZE(w218x_pll_32_i2s_ref_fb_div_fields) },
    { "PLL_32_I2S_CNTL",                W218X_PLL_32_I2S_CNTL,              w218x_pll_32_i2s_cntl_fields,               ARRAY_SIZE(w218x_pll_32_i2s_cntl_fields) },
    { "I2S_DAC_CNTL",                   W218X_I2S_DAC_CNTL,                 w218x_i2s_dac_cntl_fields,                  ARRAY_SIZE(w218x_i2s_dac_cntl_fields) },
    { "AUDIO_CLK_CNTL",                 W218X_AUDIO_CLK_CNTL,               w218x_audio_clk_cntl_fields,                ARRAY_SIZE(w218x_audio_clk_cntl_fields) },
    { "MMREG_0E0",                      W218X_MMREG_0E0,                    NULL,                                       0 },
    { "RBBM_STATUS",                    W218X_RBBM_STATUS,                  w218x_rbbm_status_fields,                   ARRAY_SIZE(w218x_rbbm_status_fields) },
    { "RBBM_CNTL",                      W218X_RBBM_CNTL,                    w218x_rbbm_cntl_fields,                     ARRAY_SIZE(w218x_rbbm_cntl_fields) },
    { "RBBM_SOFT_RESET",                W218X_RBBM_SOFT_RESET,              w218x_rbbm_soft_reset_fields,               ARRAY_SIZE(w218x_rbbm_soft_reset_fields) },
    { "MMREG_14C",                      W218X_MMREG_14C,                    NULL,                                       0 },
    { "MMREG_150",                      W218X_MMREG_150,                    NULL,                                       0 },
    { "MMREG_154",                      W218X_MMREG_154,                    w218x_mmreg_154_fields,                     ARRAY_SIZE(w218x_mmreg_154_fields) },
    { "MMREG_158",                      W218X_MMREG_158,                    w218x_mmreg_158_fields,                     ARRAY_SIZE(w218x_mmreg_158_fields) },
    { "DSP_INT_MASK",                   W218X_DSP_INT_MASK,                 w218x_dsp_int_mask_fields,                  ARRAY_SIZE(w218x_dsp_int_mask_fields) },
    { "MMREG_16C",                      W218X_MMREG_16C,                    NULL,                                       0 },
    { "MMREG_174",                      W218X_MMREG_174,                    NULL,                                       0 },
    { "MMREG_178",                      W218X_MMREG_178,                    NULL,                                       0 },
    { "MEM_CNTL",                       W218X_MEM_CNTL,                     w218x_mem_cntl_fields,                      ARRAY_SIZE(w218x_mem_cntl_fields) },
    { "MEM_ARB",                        W218X_MEM_ARB,                      w218x_mem_arb_fields,                       ARRAY_SIZE(w218x_mem_arb_fields) },
    { "MC_FB_LOCATION",                 W218X_MC_FB_LOCATION,               w218x_mc_fb_location_fields,                ARRAY_SIZE(w218x_mc_fb_location_fields) },
    { "MEM_EXT_CNTL",                   W218X_MEM_EXT_CNTL,                 w218x_mem_ext_cntl_fields,                  ARRAY_SIZE(w218x_mem_ext_cntl_fields) },
    { "MC_EXT_MEM_LOCATION",            W218X_MC_EXT_MEM_LOCATION,          w218x_mc_ext_mem_location_fields,           ARRAY_SIZE(w218x_mc_ext_mem_location_fields) },
    { "MEM_EXT_TIMING_CNTL",            W218X_MEM_EXT_TIMING_CNTL,          w218x_mem_ext_timing_cntl_fields,           ARRAY_SIZE(w218x_mem_ext_timing_cntl_fields) },
    { "MEM_SDRAM_MODE_REG",             W218X_MEM_SDRAM_MODE_REG,           w218x_mem_sdram_mode_reg_fields,            ARRAY_SIZE(w218x_mem_sdram_mode_reg_fields) },
    { "MEM_IO_CNTL",                    W218X_MEM_IO_CNTL,                  w218x_mem_io_cntl_fields,                   ARRAY_SIZE(w218x_mem_io_cntl_fields) },
    { "MC_EXT_BLK_CNTL",                W218X_MC_EXT_BLK_CNTL,              w218x_mc_ext_blk_cntl_fields,               ARRAY_SIZE(w218x_mc_ext_blk_cntl_fields) },
    { "MC_BIST_CNTL",                   W218X_MC_BIST_CNTL,                 w218x_mc_bist_cntl_fields,                  ARRAY_SIZE(w218x_mc_bist_cntl_fields) },
    { "MMREG_1A8",                      W218X_MMREG_1A8,                    NULL,                                       0 },
    { "MMREG_1B0",                      W218X_MMREG_1B0,                    NULL,                                       0 },
    { "MC_STATUS",                      W218X_MC_STATUS,                    w218x_mc_status_fields,                     ARRAY_SIZE(w218x_mc_status_fields) },
    { "MC_ENHIO_MEM_LOCATION",          W218X_MC_ENHIO_MEM_LOCATION,        w218x_mc_enhio_mem_location_fields,         ARRAY_SIZE(w218x_mc_enhio_mem_location_fields) },
    { "MC_DEBUG",                       W218X_MC_DEBUG,                     w218x_mc_debug_fields,                      ARRAY_SIZE(w218x_mc_debug_fields) },
    { "MMREG_1C8",                      W218X_MMREG_1C8,                    w218x_mmreg_1c8_fields,                     ARRAY_SIZE(w218x_mmreg_1c8_fields) },
    { "MMREG_1CC",                      W218X_MMREG_1CC,                    w218x_mmreg_1cc_fields,                     ARRAY_SIZE(w218x_mmreg_1cc_fields) },
    { "MMREG_1D0",                      W218X_MMREG_1D0,                    NULL,                                       0 },
    { "MMREG_1D4",                      W218X_MMREG_1D4,                    w218x_mmreg_1d4_fields,                     ARRAY_SIZE(w218x_mmreg_1d4_fields) },
    { "MMREG_1D8",                      W218X_MMREG_1D8,                    w218x_mmreg_1d8_fields,                     ARRAY_SIZE(w218x_mmreg_1d8_fields) },
    { "MMREG_1DC",                      W218X_MMREG_1DC,                    w218x_mmreg_1dc_fields,                     ARRAY_SIZE(w218x_mmreg_1dc_fields) },
    { "MMREG_1E0",                      W218X_MMREG_1E0,                    w218x_mmreg_1e0_fields,                     ARRAY_SIZE(w218x_mmreg_1e0_fields) },
    { "MMREG_1E4",                      W218X_MMREG_1E4,                    w218x_mmreg_1e4_fields,                     ARRAY_SIZE(w218x_mmreg_1e4_fields) },
    { "MMREG_1E8",                      W218X_MMREG_1E8,                    w218x_mmreg_1e8_fields,                     ARRAY_SIZE(w218x_mmreg_1e8_fields) },
    { "MMREG_1EC",                      W218X_MMREG_1EC,                    w218x_mmreg_1ec_fields,                     ARRAY_SIZE(w218x_mmreg_1ec_fields) },
    { "MMREG_1F0",                      W218X_MMREG_1F0,                    NULL,                                       0 },
    { "MMREG_1F4",                      W218X_MMREG_1F4,                    w218x_mmreg_1f4_fields,                     ARRAY_SIZE(w218x_mmreg_1f4_fields) },
    { "MMREG_1F8",                      W218X_MMREG_1F8,                    w218x_mmreg_1f8_fields,                     ARRAY_SIZE(w218x_mmreg_1f8_fields) },
    { "GEN_INT_CNTL",                   W218X_GEN_INT_CNTL,                 w218x_gen_int_cntl_fields,                  ARRAY_SIZE(w218x_gen_int_cntl_fields) },
    { "GEN_INT_STATUS",                 W218X_GEN_INT_STATUS,               w218x_gen_int_status_fields,                ARRAY_SIZE(w218x_gen_int_status_fields) },
    { "CP_RB_CNTL",                     W218X_CP_RB_CNTL,                   w218x_cp_rb_cntl_fields,                    ARRAY_SIZE(w218x_cp_rb_cntl_fields) },
    { "CP_RB_BASE",                     W218X_CP_RB_BASE,                   w218x_cp_rb_base_fields,                    ARRAY_SIZE(w218x_cp_rb_base_fields) },
    { "CP_RB_RPTR_ADDR",                W218X_CP_RB_RPTR_ADDR,              w218x_cp_rb_rptr_addr_fields,               ARRAY_SIZE(w218x_cp_rb_rptr_addr_fields) },
    { "CP_RB_RPTR",                     W218X_CP_RB_RPTR,                   w218x_cp_rb_rptr_fields,                    ARRAY_SIZE(w218x_cp_rb_rptr_fields) },
    { "CP_RB_WPTR",                     W218X_CP_RB_WPTR,                   w218x_cp_rb_wptr_fields,                    ARRAY_SIZE(w218x_cp_rb_wptr_fields) },
    { "CP_IB_BASE",                     W218X_CP_IB_BASE,                   w218x_cp_ib_base_fields,                    ARRAY_SIZE(w218x_cp_ib_base_fields) },
    { "CP_IB_BUFSZ",                    W218X_CP_IB_BUFSZ,                  w218x_cp_ib_bufsz_fields,                   ARRAY_SIZE(w218x_cp_ib_bufsz_fields) },
    { "CP_CSQ_CNTL",                    W218X_CP_CSQ_CNTL,                  w218x_cp_csq_cntl_fields,                   ARRAY_SIZE(w218x_cp_csq_cntl_fields) },
    { "CP_ME_CNTL",                     W218X_CP_ME_CNTL,                   w218x_cp_me_cntl_fields,                    ARRAY_SIZE(w218x_cp_me_cntl_fields) },
    { "CP_ME_RAM_ADDR",                 W218X_CP_ME_RAM_ADDR,               w218x_cp_me_ram_addr_fields,                ARRAY_SIZE(w218x_cp_me_ram_addr_fields) },
    { "CP_ME_RAM_RADDR",                W218X_CP_ME_RAM_RADDR,              w218x_cp_me_ram_raddr_fields,               ARRAY_SIZE(w218x_cp_me_ram_raddr_fields) },
    { "CP_ME_RAM_DATAH",                W218X_CP_ME_RAM_DATAH,              w218x_cp_me_ram_datah_fields,               ARRAY_SIZE(w218x_cp_me_ram_datah_fields) },
    { "CP_ME_RAM_DATAL",                W218X_CP_ME_RAM_DATAL,              w218x_cp_me_ram_datal_fields,               ARRAY_SIZE(w218x_cp_me_ram_datal_fields) },
    { "SCRATCH_REG0",                   W218X_SCRATCH_REG0,                 w218x_scratch_reg0_fields,                  ARRAY_SIZE(w218x_scratch_reg0_fields) },
    { "SCRATCH_REG1",                   W218X_SCRATCH_REG1,                 w218x_scratch_reg1_fields,                  ARRAY_SIZE(w218x_scratch_reg1_fields) },
    { "SCRATCH_REG2",                   W218X_SCRATCH_REG2,                 w218x_scratch_reg2_fields,                  ARRAY_SIZE(w218x_scratch_reg2_fields) },
    { "SCRATCH_REG3",                   W218X_SCRATCH_REG3,                 w218x_scratch_reg3_fields,                  ARRAY_SIZE(w218x_scratch_reg3_fields) },
    { "SCRATCH_REG4",                   W218X_SCRATCH_REG4,                 w218x_scratch_reg4_fields,                  ARRAY_SIZE(w218x_scratch_reg4_fields) },
    { "SCRATCH_REG5",                   W218X_SCRATCH_REG5,                 w218x_scratch_reg5_fields,                  ARRAY_SIZE(w218x_scratch_reg5_fields) },
    { "SCRATCH_UMSK",                   W218X_SCRATCH_UMSK,                 w218x_scratch_umsk_fields,                  ARRAY_SIZE(w218x_scratch_umsk_fields) },
    { "SCRATCH_ADDR",                   W218X_SCRATCH_ADDR,                 w218x_scratch_addr_fields,                  ARRAY_SIZE(w218x_scratch_addr_fields) },
    { "DMA_TABLE_ADDR",                 W218X_DMA_TABLE_ADDR,               w218x_dma_table_addr_fields,                ARRAY_SIZE(w218x_dma_table_addr_fields) },
    { "DMA_SRC_ADDR",                   W218X_DMA_SRC_ADDR,                 w218x_dma_src_addr_fields,                  ARRAY_SIZE(w218x_dma_src_addr_fields) },
    { "DMA_DST_ADDR",                   W218X_DMA_DST_ADDR,                 w218x_dma_dst_addr_fields,                  ARRAY_SIZE(w218x_dma_dst_addr_fields) },
    { "DMA_COMMAND",                    W218X_DMA_COMMAND,                  w218x_dma_command_fields,                   ARRAY_SIZE(w218x_dma_command_fields) },
    { "DMA_STATUS",                     W218X_DMA_STATUS,                   w218x_dma_status_fields,                    ARRAY_SIZE(w218x_dma_status_fields) },
    { "DMA_ACT_DSCRPTR",                W218X_DMA_ACT_DSCRPTR,              w218x_dma_act_dscrptr_fields,               ARRAY_SIZE(w218x_dma_act_dscrptr_fields) },
    { "DMA_STALL_CNTL",                 W218X_DMA_STALL_CNTL,               w218x_dma_stall_cntl_fields,                ARRAY_SIZE(w218x_dma_stall_cntl_fields) },
    { "MMREG_2E8",                      W218X_MMREG_2E8,                    NULL,                                       0 },
    { "CP_CSQ_STAT",                    W218X_CP_CSQ_STAT,                  w218x_cp_csq_stat_fields,                   ARRAY_SIZE(w218x_cp_csq_stat_fields) },
    { "CP_STAT",                        W218X_CP_STAT,                      w218x_cp_stat_fields,                       ARRAY_SIZE(w218x_cp_stat_fields) },
    { "CP_RB_RPTR_WR",                  W218X_CP_RB_RPTR_WR,                w218x_cp_rb_rptr_wr_fields,                 ARRAY_SIZE(w218x_cp_rb_rptr_wr_fields) },
    { "LCD_FORMAT",                     W218X_LCD_FORMAT,                   w218x_lcd_format_fields,                    ARRAY_SIZE(w218x_lcd_format_fields) },
    { "LCD_BACKGROUND_COLOR",           W218X_LCD_BACKGROUND_COLOR,         w218x_lcd_background_color_fields,          ARRAY_SIZE(w218x_lcd_background_color_fields) },
    { "LCDD_CNTL1",                     W218X_LCDD_CNTL1,                   w218x_lcdd_cntl1_fields,                    ARRAY_SIZE(w218x_lcdd_cntl1_fields) },
    { "LCDD_CNTL2",                     W218X_LCDD_CNTL2,                   w218x_lcdd_cntl2_fields,                    ARRAY_SIZE(w218x_lcdd_cntl2_fields) },
    { "GENLCD_CNTL1",                   W218X_GENLCD_CNTL1,                 w218x_genlcd_cntl1_fields,                  ARRAY_SIZE(w218x_genlcd_cntl1_fields) },
    { "GENLCD_CNTL2",                   W218X_GENLCD_CNTL2,                 w218x_genlcd_cntl2_fields,                  ARRAY_SIZE(w218x_genlcd_cntl2_fields) },
    { "GENLCD_CNTL3",                   W218X_GENLCD_CNTL3,                 w218x_genlcd_cntl3_fields,                  ARRAY_SIZE(w218x_genlcd_cntl3_fields) },
    { "GPIO_DATA",                      W218X_GPIO_DATA,                    w218x_gpio_data_fields,                     ARRAY_SIZE(w218x_gpio_data_fields) },
    { "GPIO_DATA2",                     W218X_GPIO_DATA2,                   w218x_gpio_data2_fields,                    ARRAY_SIZE(w218x_gpio_data2_fields) },
    { "GPIO_CNTL1",                     W218X_GPIO_CNTL1,                   w218x_gpio_cntl1_fields,                    ARRAY_SIZE(w218x_gpio_cntl1_fields) },
    { "GPIO_CNTL2",                     W218X_GPIO_CNTL2,                   w218x_gpio_cntl2_fields,                    ARRAY_SIZE(w218x_gpio_cntl2_fields) },
    { "GPIO_CNTL3",                     W218X_GPIO_CNTL3,                   w218x_gpio_cntl3_fields,                    ARRAY_SIZE(w218x_gpio_cntl3_fields) },
    { "GPIO_CNTL4",                     W218X_GPIO_CNTL4,                   w218x_gpio_cntl4_fields,                    ARRAY_SIZE(w218x_gpio_cntl4_fields) },
    { "GPIO_DATA3",                     W218X_GPIO_DATA3,                   w218x_gpio_data3_fields,                    ARRAY_SIZE(w218x_gpio_data3_fields) },
    { "GPIO_DATA4",                     W218X_GPIO_DATA4,                   w218x_gpio_data4_fields,                    ARRAY_SIZE(w218x_gpio_data4_fields) },
    { "GPIO_CNTL5",                     W218X_GPIO_CNTL5,                   w218x_gpio_cntl5_fields,                    ARRAY_SIZE(w218x_gpio_cntl5_fields) },
    { "GPIO_CNTL6",                     W218X_GPIO_CNTL6,                   w218x_gpio_cntl6_fields,                    ARRAY_SIZE(w218x_gpio_cntl6_fields) },
    { "GPIO_CNTL7",                     W218X_GPIO_CNTL7,                   w218x_gpio_cntl7_fields,                    ARRAY_SIZE(w218x_gpio_cntl7_fields) },
    { "GPIO_CNTL8",                     W218X_GPIO_CNTL8,                   w218x_gpio_cntl8_fields,                    ARRAY_SIZE(w218x_gpio_cntl8_fields) },
    { "GPIO_FUNC1",                     W218X_GPIO_FUNC1,                   w218x_gpio_func1_fields,                    ARRAY_SIZE(w218x_gpio_func1_fields) },
    { "GPIO_FUNC2",                     W218X_GPIO_FUNC2,                   w218x_gpio_func2_fields,                    ARRAY_SIZE(w218x_gpio_func2_fields) },
    { "MMREG_454",                      W218X_MMREG_454,                    w218x_mmreg_454_fields,                     ARRAY_SIZE(w218x_mmreg_454_fields) },
    { "STRAPS",                         W218X_STRAPS,                       w218x_straps_fields,                        ARRAY_SIZE(w218x_straps_fields) },
    { "MMREG_45C",                      W218X_MMREG_45C,                    NULL,                                       0 },
    { "MMREG_460",                      W218X_MMREG_460,                    NULL,                                       0 },
    { "MMREG_464",                      W218X_MMREG_464,                    NULL,                                       0 },
    { "MMREG_468",                      W218X_MMREG_468,                    w218x_mmreg_468_fields,                     ARRAY_SIZE(w218x_mmreg_468_fields) },
    { "RGB6_CNTL",                      W218X_RGB6_CNTL,                    w218x_rgb6_cntl_fields,                     ARRAY_SIZE(w218x_rgb6_cntl_fields) },
    { "LCD_PAD_IE",                     W218X_LCD_PAD_IE,                   w218x_lcd_pad_ie_fields,                    ARRAY_SIZE(w218x_lcd_pad_ie_fields) },
    { "MMREG_474",                      W218X_MMREG_474,                    w218x_mmreg_474_fields,                     ARRAY_SIZE(w218x_mmreg_474_fields) },
    { "MMREG_478",                      W218X_MMREG_478,                    w218x_mmreg_478_fields,                     ARRAY_SIZE(w218x_mmreg_478_fields) },
    { "MMREG_47C",                      W218X_MMREG_47C,                    w218x_mmreg_47c_fields,                     ARRAY_SIZE(w218x_mmreg_47c_fields) },
    { "MMREG_480",                      W218X_MMREG_480,                    w218x_mmreg_480_fields,                     ARRAY_SIZE(w218x_mmreg_480_fields) },
    { "MMREG_484",                      W218X_MMREG_484,                    w218x_mmreg_484_fields,                     ARRAY_SIZE(w218x_mmreg_484_fields) },
    { "MMREG_488",                      W218X_MMREG_488,                    w218x_mmreg_488_fields,                     ARRAY_SIZE(w218x_mmreg_488_fields) },
    { "LCD_PAD_OUT",                    W218X_LCD_PAD_OUT,                  w218x_lcd_pad_out_fields,                   ARRAY_SIZE(w218x_lcd_pad_out_fields) },
    { "LCD_PAD_IN",                     W218X_LCD_PAD_IN,                   w218x_lcd_pad_in_fields,                    ARRAY_SIZE(w218x_lcd_pad_in_fields) },
    { "LCD_PAD_GPIO",                   W218X_LCD_PAD_GPIO,                 w218x_lcd_pad_gpio_fields,                  ARRAY_SIZE(w218x_lcd_pad_gpio_fields) },
    { "MMREG_4A0",                      W218X_MMREG_4A0,                    NULL,                                       0 },
    { "MMREG_4A4",                      W218X_MMREG_4A4,                    w218x_mmreg_4a4_fields,                     ARRAY_SIZE(w218x_mmreg_4a4_fields) },
    { "GEN_STATUS",                     W218X_GEN_STATUS,                   w218x_gen_status_fields,                    ARRAY_SIZE(w218x_gen_status_fields) },
    { "GRAPHIC_CNTL",                   W218X_GRAPHIC_CNTL,                 w218x_graphic_cntl_fields,                  ARRAY_SIZE(w218x_graphic_cntl_fields) },
    { "GRAPHIC_ROTATE",                 W218X_GRAPHIC_ROTATE,               w218x_graphic_rotate_fields,                ARRAY_SIZE(w218x_graphic_rotate_fields) },
    { "GRAPHIC_OFFSET",                 W218X_GRAPHIC_OFFSET,               w218x_graphic_offset_fields,                ARRAY_SIZE(w218x_graphic_offset_fields) },
    { "GRAPHIC_BUF1_OFFSET",            W218X_GRAPHIC_BUF1_OFFSET,          NULL,                                       0 },
    { "GRAPHIC_BUF2_OFFSET",            W218X_GRAPHIC_BUF2_OFFSET,          NULL,                                       0 },
    { "GRAPHIC_BUF_SELECT",             W218X_GRAPHIC_BUF_SELECT,           w218x_graphic_buf_select_fields,            ARRAY_SIZE(w218x_graphic_buf_select_fields) },
    { "GRAPHIC_DB_BUF_CNTL",            W218X_GRAPHIC_DB_BUF_CNTL,          w218x_graphic_db_buf_cntl_fields,           ARRAY_SIZE(w218x_graphic_db_buf_cntl_fields) },
    { "GRAPHIC_PITCH",                  W218X_GRAPHIC_PITCH,                w218x_graphic_pitch_fields,                 ARRAY_SIZE(w218x_graphic_pitch_fields) },
    { "GRAPHIC_H_DISP",                 W218X_GRAPHIC_H_DISP,               w218x_graphic_h_disp_fields,                ARRAY_SIZE(w218x_graphic_h_disp_fields) },
    { "GRAPHIC_V_DISP",                 W218X_GRAPHIC_V_DISP,               w218x_graphic_v_disp_fields,                ARRAY_SIZE(w218x_graphic_v_disp_fields) },
    { "ACTIVE_H_DISP",                  W218X_ACTIVE_H_DISP,                w218x_active_h_disp_fields,                 ARRAY_SIZE(w218x_active_h_disp_fields) },
    { "ACTIVE_V_DISP",                  W218X_ACTIVE_V_DISP,                w218x_active_v_disp_fields,                 ARRAY_SIZE(w218x_active_v_disp_fields) },
    { "DISP_INT_CNTL",                  W218X_DISP_INT_CNTL,                w218x_disp_int_cntl_fields,                 ARRAY_SIZE(w218x_disp_int_cntl_fields) },
    { "HW_INT",                         W218X_HW_INT,                       w218x_hw_int_fields,                        ARRAY_SIZE(w218x_hw_int_fields) },
    { "CRTC_TOTAL",                     W218X_CRTC_TOTAL,                   w218x_crtc_total_fields,                    ARRAY_SIZE(w218x_crtc_total_fields) },
    { "CRTC_SS",                        W218X_CRTC_SS,                      w218x_crtc_ss_fields,                       ARRAY_SIZE(w218x_crtc_ss_fields) },
    { "CRTC_LS",                        W218X_CRTC_LS,                      w218x_crtc_ls_fields,                       ARRAY_SIZE(w218x_crtc_ls_fields) },
    { "CRTC_REV",                       W218X_CRTC_REV,                     w218x_crtc_rev_fields,                      ARRAY_SIZE(w218x_crtc_rev_fields) },
    { "CRTC_DCLK",                      W218X_CRTC_DCLK,                    w218x_crtc_dclk_fields,                     ARRAY_SIZE(w218x_crtc_dclk_fields) },
    { "CRTC_GS",                        W218X_CRTC_GS,                      w218x_crtc_gs_fields,                       ARRAY_SIZE(w218x_crtc_gs_fields) },
    { "CRTC_VPOS_GS",                   W218X_CRTC_VPOS_GS,                 w218x_crtc_vpos_gs_fields,                  ARRAY_SIZE(w218x_crtc_vpos_gs_fields) },
    { "CRTC_GCLK",                      W218X_CRTC_GCLK,                    w218x_crtc_gclk_fields,                     ARRAY_SIZE(w218x_crtc_gclk_fields) },
    { "CRTC_GOE",                       W218X_CRTC_GOE,                     w218x_crtc_goe_fields,                      ARRAY_SIZE(w218x_crtc_goe_fields) },
    { "CRTC_FRAME",                     W218X_CRTC_FRAME,                   w218x_crtc_frame_fields,                    ARRAY_SIZE(w218x_crtc_frame_fields) },
    { "CRTC_FRAME_VPOS",                W218X_CRTC_FRAME_VPOS,              w218x_crtc_frame_vpos_fields,               ARRAY_SIZE(w218x_crtc_frame_vpos_fields) },
    { "CRTC_PS2",                       W218X_CRTC_PS2,                     w218x_crtc_ps2_fields,                      ARRAY_SIZE(w218x_crtc_ps2_fields) },
    { "CRTC_PS2_VPOS",                  W218X_CRTC_PS2_VPOS,                w218x_crtc_ps2_vpos_fields,                 ARRAY_SIZE(w218x_crtc_ps2_vpos_fields) },
    { "CRTC_PS1_ACTIVE",                W218X_CRTC_PS1_ACTIVE,              w218x_crtc_ps1_active_fields,               ARRAY_SIZE(w218x_crtc_ps1_active_fields) },
    { "CRTC_PS1_NACTIVE",               W218X_CRTC_PS1_NACTIVE,             w218x_crtc_ps1_nactive_fields,              ARRAY_SIZE(w218x_crtc_ps1_nactive_fields) },
    { "CRTC_GCLK_EXT",                  W218X_CRTC_GCLK_EXT,                w218x_crtc_gclk_ext_fields,                 ARRAY_SIZE(w218x_crtc_gclk_ext_fields) },
    { "CRTC_ALW",                       W218X_CRTC_ALW,                     w218x_crtc_alw_fields,                      ARRAY_SIZE(w218x_crtc_alw_fields) },
    { "CRTC_ALW_VPOS",                  W218X_CRTC_ALW_VPOS,                w218x_crtc_alw_vpos_fields,                 ARRAY_SIZE(w218x_crtc_alw_vpos_fields) },
    { "CRTC_PSK",                       W218X_CRTC_PSK,                     w218x_crtc_psk_fields,                      ARRAY_SIZE(w218x_crtc_psk_fields) },
    { "CRTC_PSK_HPOS",                  W218X_CRTC_PSK_HPOS,                w218x_crtc_psk_hpos_fields,                 ARRAY_SIZE(w218x_crtc_psk_hpos_fields) },
    { "CRTC_CV4_START",                 W218X_CRTC_CV4_START,               w218x_crtc_cv4_start_fields,                ARRAY_SIZE(w218x_crtc_cv4_start_fields) },
    { "CRTC_CV4_END",                   W218X_CRTC_CV4_END,                 w218x_crtc_cv4_end_fields,                  ARRAY_SIZE(w218x_crtc_cv4_end_fields) },
    { "CRTC_CV4_HPOS",                  W218X_CRTC_CV4_HPOS,                w218x_crtc_cv4_hpos_fields,                 ARRAY_SIZE(w218x_crtc_cv4_hpos_fields) },
    { "CRTC_ECK",                       W218X_CRTC_ECK,                     w218x_crtc_eck_fields,                      ARRAY_SIZE(w218x_crtc_eck_fields) },
    { "CRTC_DEFAULT_COUNT",             W218X_CRTC_DEFAULT_COUNT,           w218x_crtc_default_count_fields,            ARRAY_SIZE(w218x_crtc_default_count_fields) },
    { "REFRESH_CNTL",                   W218X_REFRESH_CNTL,                 w218x_refresh_cntl_fields,                  ARRAY_SIZE(w218x_refresh_cntl_fields) },
    { "CURSOR1_CNTL",                   W218X_CURSOR1_CNTL,                 w218x_cursor1_cntl_fields,                  ARRAY_SIZE(w218x_cursor1_cntl_fields) },
    { "CURSOR1_OFFSET",                 W218X_CURSOR1_OFFSET,               NULL,                                       0 },
    { "CURSOR1_H_POS",                  W218X_CURSOR1_H_POS,                w218x_cursor1_h_pos_fields,                 ARRAY_SIZE(w218x_cursor1_h_pos_fields) },
    { "CURSOR1_V_POS",                  W218X_CURSOR1_V_POS,                w218x_cursor1_v_pos_fields,                 ARRAY_SIZE(w218x_cursor1_v_pos_fields) },
    { "CURSOR1_COLOR0",                 W218X_CURSOR1_COLOR0,               w218x_cursor1_color0_fields,                ARRAY_SIZE(w218x_cursor1_color0_fields) },
    { "CURSOR1_COLOR1",                 W218X_CURSOR1_COLOR1,               w218x_cursor1_color1_fields,                ARRAY_SIZE(w218x_cursor1_color1_fields) },
    { "CURSOR2_CNTL",                   W218X_CURSOR2_CNTL,                 w218x_cursor2_cntl_fields,                  ARRAY_SIZE(w218x_cursor2_cntl_fields) },
    { "CURSOR2_OFFSET",                 W218X_CURSOR2_OFFSET,               NULL,                                       0 },
    { "CURSOR2_H_POS",                  W218X_CURSOR2_H_POS,                w218x_cursor2_h_pos_fields,                 ARRAY_SIZE(w218x_cursor2_h_pos_fields) },
    { "CURSOR2_V_POS",                  W218X_CURSOR2_V_POS,                w218x_cursor2_v_pos_fields,                 ARRAY_SIZE(w218x_cursor2_v_pos_fields) },
    { "CURSOR2_COLOR0",                 W218X_CURSOR2_COLOR0,               w218x_cursor2_color0_fields,                ARRAY_SIZE(w218x_cursor2_color0_fields) },
    { "CURSOR2_COLOR1",                 W218X_CURSOR2_COLOR1,               w218x_cursor2_color1_fields,                ARRAY_SIZE(w218x_cursor2_color1_fields) },
    { "CURSOR1_XY_OFFSET",              W218X_CURSOR1_XY_OFFSET,            w218x_cursor1_xy_offset_fields,             ARRAY_SIZE(w218x_cursor1_xy_offset_fields) },
    { "CURSOR2_XY_OFFSET",              W218X_CURSOR2_XY_OFFSET,            w218x_cursor2_xy_offset_fields,             ARRAY_SIZE(w218x_cursor2_xy_offset_fields) },
    { "DISP_YUV_CNTL",                  W218X_DISP_YUV_CNTL,                w218x_disp_yuv_cntl_fields,                 ARRAY_SIZE(w218x_disp_yuv_cntl_fields) },
    { "MMREG_594",                      W218X_MMREG_594,                    NULL,                                       0 },
    { "GAMMA_CNTL",                     W218X_GAMMA_CNTL,                   w218x_gamma_cntl_fields,                    ARRAY_SIZE(w218x_gamma_cntl_fields) },
    { "GAMMA_VALUE1",                   W218X_GAMMA_VALUE1,                 w218x_gamma_value1_fields,                  ARRAY_SIZE(w218x_gamma_value1_fields) },
    { "GAMMA_VALUE2",                   W218X_GAMMA_VALUE2,                 w218x_gamma_value2_fields,                  ARRAY_SIZE(w218x_gamma_value2_fields) },
    { "GAMMA_SLOPE",                    W218X_GAMMA_SLOPE,                  w218x_gamma_slope_fields,                   ARRAY_SIZE(w218x_gamma_slope_fields) },
    { "GAMMA_VALUE1_GREEN",             W218X_GAMMA_VALUE1_GREEN,           w218x_gamma_value1_green_fields,            ARRAY_SIZE(w218x_gamma_value1_green_fields) },
    { "GAMMA_VALUE2_GREEN",             W218X_GAMMA_VALUE2_GREEN,           w218x_gamma_value2_green_fields,            ARRAY_SIZE(w218x_gamma_value2_green_fields) },
    { "GAMMA_SLOPE_GREEN",              W218X_GAMMA_SLOPE_GREEN,            w218x_gamma_slope_green_fields,             ARRAY_SIZE(w218x_gamma_slope_green_fields) },
    { "GAMMA_VALUE1_BLUE",              W218X_GAMMA_VALUE1_BLUE,            w218x_gamma_value1_blue_fields,             ARRAY_SIZE(w218x_gamma_value1_blue_fields) },
    { "GAMMA_VALUE2_BLUE",              W218X_GAMMA_VALUE2_BLUE,            w218x_gamma_value2_blue_fields,             ARRAY_SIZE(w218x_gamma_value2_blue_fields) },
    { "GAMMA_SLOPE_BLUE",               W218X_GAMMA_SLOPE_BLUE,             w218x_gamma_slope_blue_fields,              ARRAY_SIZE(w218x_gamma_slope_blue_fields) },
    { "DISP_CLK_CNTL",                  W218X_DISP_CLK_CNTL,                w218x_disp_clk_cntl_fields,                 ARRAY_SIZE(w218x_disp_clk_cntl_fields) },
    { "MMREG_5C4",                      W218X_MMREG_5C4,                    w218x_mmreg_5c4_fields,                     ARRAY_SIZE(w218x_mmreg_5c4_fields) },
    { "MMREG_5C8",                      W218X_MMREG_5C8,                    w218x_mmreg_5c8_fields,                     ARRAY_SIZE(w218x_mmreg_5c8_fields) },
    { "DISP_DEBUG",                     W218X_DISP_DEBUG,                   w218x_disp_debug_fields,                    ARRAY_SIZE(w218x_disp_debug_fields) },
    { "MMREG_608",                      W218X_MMREG_608,                    NULL,                                       0 },
    { "OV1_VIDEO_CNTL",                 W218X_OV1_VIDEO_CNTL,               w218x_ov1_video_cntl_fields,                ARRAY_SIZE(w218x_ov1_video_cntl_fields) },
    { "OV1_H_WINDOW",                   W218X_OV1_H_WINDOW,                 w218x_ov1_h_window_fields,                  ARRAY_SIZE(w218x_ov1_h_window_fields) },
    { "OV1_V_WINDOW",                   W218X_OV1_V_WINDOW,                 w218x_ov1_v_window_fields,                  ARRAY_SIZE(w218x_ov1_v_window_fields) },
    { "OV1_Y_PITCH",                    W218X_OV1_Y_PITCH,                  w218x_ov1_y_pitch_fields,                   ARRAY_SIZE(w218x_ov1_y_pitch_fields) },
    { "OV1_U_PITCH",                    W218X_OV1_U_PITCH,                  w218x_ov1_u_pitch_fields,                   ARRAY_SIZE(w218x_ov1_u_pitch_fields) },
    { "OV1_V_PITCH",                    W218X_OV1_V_PITCH,                  w218x_ov1_v_pitch_fields,                   ARRAY_SIZE(w218x_ov1_v_pitch_fields) },
    { "OV1_BUF0_Y_PNTR",                W218X_OV1_BUF0_Y_PNTR,              w218x_ov1_buf0_y_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf0_y_pntr_fields) },
    { "OV1_BUF0_U_PNTR",                W218X_OV1_BUF0_U_PNTR,              w218x_ov1_buf0_u_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf0_u_pntr_fields) },
    { "OV1_BUF0_V_PNTR",                W218X_OV1_BUF0_V_PNTR,              w218x_ov1_buf0_v_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf0_v_pntr_fields) },
    { "OV1_BUF1_Y_PNTR",                W218X_OV1_BUF1_Y_PNTR,              w218x_ov1_buf1_y_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf1_y_pntr_fields) },
    { "OV1_BUF1_U_PNTR",                W218X_OV1_BUF1_U_PNTR,              w218x_ov1_buf1_u_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf1_u_pntr_fields) },
    { "OV1_BUF1_V_PNTR",                W218X_OV1_BUF1_V_PNTR,              w218x_ov1_buf1_v_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf1_v_pntr_fields) },
    { "OV1_BUF2_Y_PNTR",                W218X_OV1_BUF2_Y_PNTR,              w218x_ov1_buf2_y_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf2_y_pntr_fields) },
    { "OV1_BUF2_U_PNTR",                W218X_OV1_BUF2_U_PNTR,              w218x_ov1_buf2_u_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf2_u_pntr_fields) },
    { "OV1_BUF2_V_PNTR",                W218X_OV1_BUF2_V_PNTR,              w218x_ov1_buf2_v_pntr_fields,               ARRAY_SIZE(w218x_ov1_buf2_v_pntr_fields) },
    { "OV1_BUF_SELECT",                 W218X_OV1_BUF_SELECT,               w218x_ov1_buf_select_fields,                ARRAY_SIZE(w218x_ov1_buf_select_fields) },
    { "OV1_DB_BUF_CNTL",                W218X_OV1_DB_BUF_CNTL,              w218x_ov1_db_buf_cntl_fields,               ARRAY_SIZE(w218x_ov1_db_buf_cntl_fields) },
    { "OV1_BUF_SOURCE",                 W218X_OV1_BUF_SOURCE,               w218x_ov1_buf_source_fields,                ARRAY_SIZE(w218x_ov1_buf_source_fields) },
    { "OV1_ROTATE",                     W218X_OV1_ROTATE,                   w218x_ov1_rotate_fields,                    ARRAY_SIZE(w218x_ov1_rotate_fields) },
    { "OV1_SCALE_CNTL",                 W218X_OV1_SCALE_CNTL,               w218x_ov1_scale_cntl_fields,                ARRAY_SIZE(w218x_ov1_scale_cntl_fields) },
    { "OV1_H_STEP",                     W218X_OV1_H_STEP,                   w218x_ov1_h_step_fields,                    ARRAY_SIZE(w218x_ov1_h_step_fields) },
    { "OV1_V_STEP",                     W218X_OV1_V_STEP,                   w218x_ov1_v_step_fields,                    ARRAY_SIZE(w218x_ov1_v_step_fields) },
    { "OV1_SRC_WIDTH",                  W218X_OV1_SRC_WIDTH,                w218x_ov1_src_width_fields,                 ARRAY_SIZE(w218x_ov1_src_width_fields) },
    { "OV1_SRC_HEIGHT",                 W218X_OV1_SRC_HEIGHT,               w218x_ov1_src_height_fields,                ARRAY_SIZE(w218x_ov1_src_height_fields) },
    { "OV1_BLEND_CNTL",                 W218X_OV1_BLEND_CNTL,               w218x_ov1_blend_cntl_fields,                ARRAY_SIZE(w218x_ov1_blend_cntl_fields) },
    { "OV1_GRAPHIC_KEY",                W218X_OV1_GRAPHIC_KEY,              w218x_ov1_graphic_key_fields,               ARRAY_SIZE(w218x_ov1_graphic_key_fields) },
    { "OV1_VIDEO_KEY",                  W218X_OV1_VIDEO_KEY,                w218x_ov1_video_key_fields,                 ARRAY_SIZE(w218x_ov1_video_key_fields) },
    { "MMREG_67C",                      W218X_MMREG_67C,                    w218x_mmreg_67c_fields,                     ARRAY_SIZE(w218x_mmreg_67c_fields) },
    { "MMREG_750",                      W218X_MMREG_750,                    NULL,                                       0 },
    { "MMREG_754",                      W218X_MMREG_754,                    NULL,                                       0 },
    { "CLI_OFFSET",                     W218X_CLI_OFFSET,                   w218x_cli_offset_fields,                    ARRAY_SIZE(w218x_cli_offset_fields) },
    { "CLI_COMMAND_LENGTH",             W218X_CLI_COMMAND_LENGTH,           w218x_cli_command_length_fields,            ARRAY_SIZE(w218x_cli_command_length_fields) },
    { "CLI_DATA_LENGTH",                W218X_CLI_DATA_LENGTH,              w218x_cli_data_length_fields,               ARRAY_SIZE(w218x_cli_data_length_fields) },
    { "CLI_CNTL",                       W218X_CLI_CNTL,                     w218x_cli_cntl_fields,                      ARRAY_SIZE(w218x_cli_cntl_fields) },
    { "CLI_IO_CNTL1",                   W218X_CLI_IO_CNTL1,                 w218x_cli_io_cntl1_fields,                  ARRAY_SIZE(w218x_cli_io_cntl1_fields) },
    { "CLI_IO_CNTL2",                   W218X_CLI_IO_CNTL2,                 w218x_cli_io_cntl2_fields,                  ARRAY_SIZE(w218x_cli_io_cntl2_fields) },
    { "PWM_CNTL",                       W218X_PWM_CNTL,                     w218x_pwm_cntl_fields,                      ARRAY_SIZE(w218x_pwm_cntl_fields) },
    { "MMREG_774",                      W218X_MMREG_774,                    w218x_mmreg_774_fields,                     ARRAY_SIZE(w218x_mmreg_774_fields) },
    { "CLI_PORT_CNTL",                  W218X_CLI_PORT_CNTL,                w218x_cli_port_cntl_fields,                 ARRAY_SIZE(w218x_cli_port_cntl_fields) },
    { "CLI_SIGNAL_ADJUST",              W218X_CLI_SIGNAL_ADJUST,            w218x_cli_signal_adjust_fields,             ARRAY_SIZE(w218x_cli_signal_adjust_fields) },
    { "CLI_DATA_OFFSET",                W218X_CLI_DATA_OFFSET,              w218x_cli_data_offset_fields,               ARRAY_SIZE(w218x_cli_data_offset_fields) },
    { "CLI_VIP_OFFSET",                 W218X_CLI_VIP_OFFSET,               w218x_cli_vip_offset_fields,                ARRAY_SIZE(w218x_cli_vip_offset_fields) },
    { "PWM_CNTL2",                      W218X_PWM_CNTL2,                    w218x_pwm_cntl2_fields,                     ARRAY_SIZE(w218x_pwm_cntl2_fields) },
    { "PWM_CNTL3",                      W218X_PWM_CNTL3,                    w218x_pwm_cntl3_fields,                     ARRAY_SIZE(w218x_pwm_cntl3_fields) },
    { "PWM_CNTL4",                      W218X_PWM_CNTL4,                    w218x_pwm_cntl4_fields,                     ARRAY_SIZE(w218x_pwm_cntl4_fields) },
    { "PWM_PERIOD_HI",                  W218X_PWM_PERIOD_HI,                w218x_pwm_period_hi_fields,                 ARRAY_SIZE(w218x_pwm_period_hi_fields) },
    { "TFT_CLI_FRAME_START",            W218X_TFT_CLI_FRAME_START,          w218x_tft_cli_frame_start_fields,           ARRAY_SIZE(w218x_tft_cli_frame_start_fields) },
    { "CLI_CMD_PREFIX",                 W218X_CLI_CMD_PREFIX,               w218x_cli_cmd_prefix_fields,                ARRAY_SIZE(w218x_cli_cmd_prefix_fields) },
    { "MMREG_7A0",                      W218X_MMREG_7A0,                    NULL,                                       0 },
    { "TFT_CLI_CNTL",                   W218X_TFT_CLI_CNTL,                 w218x_tft_cli_cntl_fields,                  ARRAY_SIZE(w218x_tft_cli_cntl_fields) },
    { "TFT_CLI_PORT_CNTL",              W218X_TFT_CLI_PORT_CNTL,            w218x_tft_cli_port_cntl_fields,             ARRAY_SIZE(w218x_tft_cli_port_cntl_fields) },
    { "TFT_CLI_SIGNAL_ADJUST",          W218X_TFT_CLI_SIGNAL_ADJUST,        w218x_tft_cli_signal_adjust_fields,         ARRAY_SIZE(w218x_tft_cli_signal_adjust_fields) },
    { "MMREG_7B0",                      W218X_MMREG_7B0,                    w218x_mmreg_7b0_fields,                     ARRAY_SIZE(w218x_mmreg_7b0_fields) },
    { "CLI_CMD_PREFIX_DATA0",           W218X_CLI_CMD_PREFIX_DATA0,         w218x_cli_cmd_prefix_data0_fields,          ARRAY_SIZE(w218x_cli_cmd_prefix_data0_fields) },
    { "CLI_CMD_PREFIX_DATA1",           W218X_CLI_CMD_PREFIX_DATA1,         w218x_cli_cmd_prefix_data1_fields,          ARRAY_SIZE(w218x_cli_cmd_prefix_data1_fields) },
    { "CLI_CMD_PREFIX_TYPE",            W218X_CLI_CMD_PREFIX_TYPE,          w218x_cli_cmd_prefix_type_fields,           ARRAY_SIZE(w218x_cli_cmd_prefix_type_fields) },
    { "CLIBYP",                         W218X_CLIBYP,                       w218x_clibyp_fields,                        ARRAY_SIZE(w218x_clibyp_fields) },
    { "CLI_ACCESS_CNTL",                W218X_CLI_ACCESS_CNTL,              w218x_cli_access_cntl_fields,               ARRAY_SIZE(w218x_cli_access_cntl_fields) },
    { "CLI_PAD_OWNER",                  W218X_CLI_PAD_OWNER,                w218x_cli_pad_owner_fields,                 ARRAY_SIZE(w218x_cli_pad_owner_fields) },
    { "VIP_V_WINDOW",                   W218X_VIP_V_WINDOW,                 w218x_vip_v_window_fields,                  ARRAY_SIZE(w218x_vip_v_window_fields) },
    { "VIP_H_WINDOW",                   W218X_VIP_H_WINDOW,                 w218x_vip_h_window_fields,                  ARRAY_SIZE(w218x_vip_h_window_fields) },
    { "VIP_PORT_CONF",                  W218X_VIP_PORT_CONF,                w218x_vip_port_conf_fields,                 ARRAY_SIZE(w218x_vip_port_conf_fields) },
    { "VIP_CAPTURE_CONF",               W218X_VIP_CAPTURE_CONF,             w218x_vip_capture_conf_fields,              ARRAY_SIZE(w218x_vip_capture_conf_fields) },
    { "VIP_INVALID_PIXEL_CODE_CNTL",    W218X_VIP_INVALID_PIXEL_CODE_CNTL,  w218x_vip_invalid_pixel_code_cntl_fields,   ARRAY_SIZE(w218x_vip_invalid_pixel_code_cntl_fields) },
    { "VIP_FIELD_CNTL",                 W218X_VIP_FIELD_CNTL,               w218x_vip_field_cntl_fields,                ARRAY_SIZE(w218x_vip_field_cntl_fields) },
    { "VIP_CAPTURE_CNTL",               W218X_VIP_CAPTURE_CNTL,             w218x_vip_capture_cntl_fields,              ARRAY_SIZE(w218x_vip_capture_cntl_fields) },
    { "VIP_FIFO_CNTL",                  W218X_VIP_FIFO_CNTL,                w218x_vip_fifo_cntl_fields,                 ARRAY_SIZE(w218x_vip_fifo_cntl_fields) },
    { "VIP_STA",                        W218X_VIP_STA,                      w218x_vip_sta_fields,                       ARRAY_SIZE(w218x_vip_sta_fields) },
    { "VIP_FIFO_STATUS",                W218X_VIP_FIFO_STATUS,              w218x_vip_fifo_status_fields,               ARRAY_SIZE(w218x_vip_fifo_status_fields) },
    { "GPIOC_DATA",                     W218X_GPIOC_DATA,                   w218x_gpioc_data_fields,                    ARRAY_SIZE(w218x_gpioc_data_fields) },
    { "GPIOC_CNTL1",                    W218X_GPIOC_CNTL1,                  w218x_gpioc_cntl1_fields,                   ARRAY_SIZE(w218x_gpioc_cntl1_fields) },
    { "GPIOC_CNTL2",                    W218X_GPIOC_CNTL2,                  w218x_gpioc_cntl2_fields,                   ARRAY_SIZE(w218x_gpioc_cntl2_fields) },
    { "CAMERA_CNTL",                    W218X_CAMERA_CNTL,                  w218x_camera_cntl_fields,                   ARRAY_SIZE(w218x_camera_cntl_fields) },
    { "MMREG_840",                      W218X_MMREG_840,                    NULL,                                       0 },
    { "MMREG_844",                      W218X_MMREG_844,                    NULL,                                       0 },
    { "MMREG_848",                      W218X_MMREG_848,                    NULL,                                       0 },
    { "MMREG_84C",                      W218X_MMREG_84C,                    NULL,                                       0 },
    { "MMREG_850",                      W218X_MMREG_850,                    NULL,                                       0 },
    { "MMREG_854",                      W218X_MMREG_854,                    NULL,                                       0 },
    { "FLASH_START",                    W218X_FLASH_START,                  w218x_flash_start_fields,                   ARRAY_SIZE(w218x_flash_start_fields) },
    { "FLASH_CNTL",                     W218X_FLASH_CNTL,                   w218x_flash_cntl_fields,                    ARRAY_SIZE(w218x_flash_cntl_fields) },
    { "FLASH_TICK",                     W218X_FLASH_TICK,                   w218x_flash_tick_fields,                    ARRAY_SIZE(w218x_flash_tick_fields) },
    { "PREFLASH_PULSE",                 W218X_PREFLASH_PULSE,               w218x_preflash_pulse_fields,                ARRAY_SIZE(w218x_preflash_pulse_fields) },
    { "FLASH_PULSE",                    W218X_FLASH_PULSE,                  w218x_flash_pulse_fields,                   ARRAY_SIZE(w218x_flash_pulse_fields) },
    { "FLASH_DELAY",                    W218X_FLASH_DELAY,                  w218x_flash_delay_fields,                   ARRAY_SIZE(w218x_flash_delay_fields) },
    { "FLASH_PULSE_COUNT",              W218X_FLASH_PULSE_COUNT,            w218x_flash_pulse_count_fields,             ARRAY_SIZE(w218x_flash_pulse_count_fields) },
    { "MMREG_878",                      W218X_MMREG_878,                    w218x_mmreg_878_fields,                     ARRAY_SIZE(w218x_mmreg_878_fields) },
    { "MMREG_87C",                      W218X_MMREG_87C,                    NULL,                                       0 },
    { "MMREG_880",                      W218X_MMREG_880,                    NULL,                                       0 },
    { "MMREG_884",                      W218X_MMREG_884,                    NULL,                                       0 },
    { "MMREG_888",                      W218X_MMREG_888,                    w218x_mmreg_888_fields,                     ARRAY_SIZE(w218x_mmreg_888_fields) },
    { "MMREG_88C",                      W218X_MMREG_88C,                    NULL,                                       0 },
    { "MMREG_890",                      W218X_MMREG_890,                    NULL,                                       0 },
    { "MMREG_894",                      W218X_MMREG_894,                    NULL,                                       0 },
    { "MMREG_898",                      W218X_MMREG_898,                    NULL,                                       0 },
    { "MMREG_89C",                      W218X_MMREG_89C,                    NULL,                                       0 },
    { "SD_IO_CNTL",                     W218X_SD_IO_CNTL,                   w218x_sd_io_cntl_fields,                    ARRAY_SIZE(w218x_sd_io_cntl_fields) },
    { "SD_DEBUG",                       W218X_SD_DEBUG,                     w218x_sd_debug_fields,                      ARRAY_SIZE(w218x_sd_debug_fields) },
    { "SD_STATUS",                      W218X_SD_STATUS,                    w218x_sd_status_fields,                     ARRAY_SIZE(w218x_sd_status_fields) },
    { "MMREG_914",                      W218X_MMREG_914,                    w218x_mmreg_914_fields,                     ARRAY_SIZE(w218x_mmreg_914_fields) },
    { "VCOD_PWR_CNTL",                  W218X_VCOD_PWR_CNTL,                w218x_vcod_pwr_cntl_fields,                 ARRAY_SIZE(w218x_vcod_pwr_cntl_fields) },
    { "IDCT_RUNS",                      W218X_IDCT_RUNS,                    w218x_idct_runs_fields,                     ARRAY_SIZE(w218x_idct_runs_fields) },
    { "IDCT_LEVELS",                    W218X_IDCT_LEVELS,                  w218x_idct_levels_fields,                   ARRAY_SIZE(w218x_idct_levels_fields) },
    { "MMREG_C08",                      W218X_MMREG_C08,                    w218x_mmreg_c08_fields,                     ARRAY_SIZE(w218x_mmreg_c08_fields) },
    { "JM_CONTROL",                     W218X_JM_CONTROL,                   w218x_jm_control_fields,                    ARRAY_SIZE(w218x_jm_control_fields) },
    { "JM_QTABLE",                      W218X_JM_QTABLE,                    w218x_jm_qtable_fields,                     ARRAY_SIZE(w218x_jm_qtable_fields) },
    { "MMREG_C18",                      W218X_MMREG_C18,                    w218x_mmreg_c18_fields,                     ARRAY_SIZE(w218x_mmreg_c18_fields) },
    { "JM_IMAGE_CNTRL",                 W218X_JM_IMAGE_CNTRL,               w218x_jm_image_cntrl_fields,                ARRAY_SIZE(w218x_jm_image_cntrl_fields) },
    { "JM_JPEG_CNT",                    W218X_JM_JPEG_CNT,                  w218x_jm_jpeg_cnt_fields,                   ARRAY_SIZE(w218x_jm_jpeg_cnt_fields) },
    { "JM_OUTPUT_CNTL",                 W218X_JM_OUTPUT_CNTL,               w218x_jm_output_cntl_fields,                ARRAY_SIZE(w218x_jm_output_cntl_fields) },
    { "DZ_CNTL",                        W218X_DZ_CNTL,                      w218x_dz_cntl_fields,                       ARRAY_SIZE(w218x_dz_cntl_fields) },
    { "MMREG_C2C",                      W218X_MMREG_C2C,                    w218x_mmreg_c2c_fields,                     ARRAY_SIZE(w218x_mmreg_c2c_fields) },
    { "MMREG_C30",                      W218X_MMREG_C30,                    NULL,                                       0 },
    { "IDCT_PERF",                      W218X_IDCT_PERF,                    w218x_idct_perf_fields,                     ARRAY_SIZE(w218x_idct_perf_fields) },
    { "IDCT_CONTROL",                   W218X_IDCT_CONTROL,                 w218x_idct_control_fields,                  ARRAY_SIZE(w218x_idct_control_fields) },
    { "MMREG_C40",                      W218X_MMREG_C40,                    w218x_mmreg_c40_fields,                     ARRAY_SIZE(w218x_mmreg_c40_fields) },
    { "MMREG_C48",                      W218X_MMREG_C48,                    w218x_mmreg_c48_fields,                     ARRAY_SIZE(w218x_mmreg_c48_fields) },
    { "MMREG_C50",                      W218X_MMREG_C50,                    w218x_mmreg_c50_fields,                     ARRAY_SIZE(w218x_mmreg_c50_fields) },
    { "MMREG_C58",                      W218X_MMREG_C58,                    w218x_mmreg_c58_fields,                     ARRAY_SIZE(w218x_mmreg_c58_fields) },
    { "I2C_CNTL_0",                     W218X_I2C_CNTL_0,                   w218x_i2c_cntl_0_fields,                    ARRAY_SIZE(w218x_i2c_cntl_0_fields) },
    { "I2C_CNTL_1",                     W218X_I2C_CNTL_1,                   w218x_i2c_cntl_1_fields,                    ARRAY_SIZE(w218x_i2c_cntl_1_fields) },
    { "I2C_DATA",                       W218X_I2C_DATA,                     w218x_i2c_data_fields,                      ARRAY_SIZE(w218x_i2c_data_fields) },
    { "MMREG_F14",                      W218X_MMREG_F14,                    NULL,                                       0 },
    { "I2C_PAD",                        W218X_I2C_PAD,                      w218x_i2c_pad_fields,                       ARRAY_SIZE(w218x_i2c_pad_fields) },
    { "DSP0_CTRL_UNK00",                W218X_DSP0_CTRL_UNK00,              w218x_dsp0_ctrl_unk00_fields,               ARRAY_SIZE(w218x_dsp0_ctrl_unk00_fields) },
    { "DSP0_CTRL_UNK04",                W218X_DSP0_CTRL_UNK04,              w218x_dsp0_ctrl_unk04_fields,               ARRAY_SIZE(w218x_dsp0_ctrl_unk04_fields) },
    { "DSP0_CTRL_INT_ENABLE",           W218X_DSP0_CTRL_INT_ENABLE,         w218x_dsp0_ctrl_int_enable_fields,          ARRAY_SIZE(w218x_dsp0_ctrl_int_enable_fields) },
    { "DSP0_CTRL_INT_STATUS",           W218X_DSP0_CTRL_INT_STATUS,         w218x_dsp0_ctrl_int_status_fields,          ARRAY_SIZE(w218x_dsp0_ctrl_int_status_fields) },
    { "DSP0_CTRL_DOORBELL",             W218X_DSP0_CTRL_DOORBELL,           w218x_dsp0_ctrl_doorbell_fields,            ARRAY_SIZE(w218x_dsp0_ctrl_doorbell_fields) },
    { "DSP0_CTRL_RUN",                  W218X_DSP0_CTRL_RUN,                w218x_dsp0_ctrl_run_fields,                 ARRAY_SIZE(w218x_dsp0_ctrl_run_fields) },
    { "DSP0_CTRL_UNK18",                W218X_DSP0_CTRL_UNK18,              w218x_dsp0_ctrl_unk18_fields,               ARRAY_SIZE(w218x_dsp0_ctrl_unk18_fields) },
    { "DSP0_CTRL_UNK1C",                W218X_DSP0_CTRL_UNK1C,              w218x_dsp0_ctrl_unk1c_fields,               ARRAY_SIZE(w218x_dsp0_ctrl_unk1c_fields) },
    { "DSP0_MAILBOX0",                  W218X_DSP0_MAILBOX(0),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX1",                  W218X_DSP0_MAILBOX(1),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX2",                  W218X_DSP0_MAILBOX(2),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX3",                  W218X_DSP0_MAILBOX(3),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX4",                  W218X_DSP0_MAILBOX(4),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX5",                  W218X_DSP0_MAILBOX(5),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX6",                  W218X_DSP0_MAILBOX(6),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_MAILBOX7",                  W218X_DSP0_MAILBOX(7),              w218x_dsp0_mailbox_fields,                  ARRAY_SIZE(w218x_dsp0_mailbox_fields) },
    { "DSP0_PMB_CACHE_OFFSET0",         W218X_DSP0_PMB_CACHE_OFFSET0,       w218x_dsp0_pmb_cache_offset0_fields,        ARRAY_SIZE(w218x_dsp0_pmb_cache_offset0_fields) },
    { "DSP0_PMB_CACHE_SIZE0",           W218X_DSP0_PMB_CACHE_SIZE0,         w218x_dsp0_pmb_cache_size0_fields,          ARRAY_SIZE(w218x_dsp0_pmb_cache_size0_fields) },
    { "DSP0_PMB_CACHE_OFFSET1",         W218X_DSP0_PMB_CACHE_OFFSET1,       w218x_dsp0_pmb_cache_offset1_fields,        ARRAY_SIZE(w218x_dsp0_pmb_cache_offset1_fields) },
    { "DSP0_PMB_CACHE_SIZE1",           W218X_DSP0_PMB_CACHE_SIZE1,         w218x_dsp0_pmb_cache_size1_fields,          ARRAY_SIZE(w218x_dsp0_pmb_cache_size1_fields) },
    { "DSP0_PMB_CACHE_OFFSET2",         W218X_DSP0_PMB_CACHE_OFFSET2,       w218x_dsp0_pmb_cache_offset2_fields,        ARRAY_SIZE(w218x_dsp0_pmb_cache_offset2_fields) },
    { "DSP0_PMB_CACHE_SIZE2",           W218X_DSP0_PMB_CACHE_SIZE2,         w218x_dsp0_pmb_cache_size2_fields,          ARRAY_SIZE(w218x_dsp0_pmb_cache_size2_fields) },
    { "DSP0_PMB_CACHE_OFFSET3",         W218X_DSP0_PMB_CACHE_OFFSET3,       w218x_dsp0_pmb_cache_offset3_fields,        ARRAY_SIZE(w218x_dsp0_pmb_cache_offset3_fields) },
    { "DSP0_PMB_CACHE_SIZE3",           W218X_DSP0_PMB_CACHE_SIZE3,         w218x_dsp0_pmb_cache_size3_fields,          ARRAY_SIZE(w218x_dsp0_pmb_cache_size3_fields) },
    { "DSP0_PMB_NONCACHE_OFFSET0",      W218X_DSP0_PMB_NONCACHE_OFFSET0,    w218x_dsp0_pmb_noncache_offset0_fields,     ARRAY_SIZE(w218x_dsp0_pmb_noncache_offset0_fields) },
    { "DSP0_PMB_NONCACHE_SIZE0",        W218X_DSP0_PMB_NONCACHE_SIZE0,      w218x_dsp0_pmb_noncache_size0_fields,       ARRAY_SIZE(w218x_dsp0_pmb_noncache_size0_fields) },
    { "DSP0_PMB_NONCACHE_OFFSET1",      W218X_DSP0_PMB_NONCACHE_OFFSET1,    w218x_dsp0_pmb_noncache_offset1_fields,     ARRAY_SIZE(w218x_dsp0_pmb_noncache_offset1_fields) },
    { "DSP0_PMB_NONCACHE_SIZE1",        W218X_DSP0_PMB_NONCACHE_SIZE1,      w218x_dsp0_pmb_noncache_size1_fields,       ARRAY_SIZE(w218x_dsp0_pmb_noncache_size1_fields) },
    { "DSP0_PMB_ACCESS_DELAY",          W218X_DSP0_PMB_ACCESS_DELAY,        w218x_dsp0_pmb_access_delay_fields,         ARRAY_SIZE(w218x_dsp0_pmb_access_delay_fields) },
    { "DSP0_SEMAPHORE0",                W218X_DSP0_SEMAPHORE(0),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE1",                W218X_DSP0_SEMAPHORE(1),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE2",                W218X_DSP0_SEMAPHORE(2),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE3",                W218X_DSP0_SEMAPHORE(3),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE4",                W218X_DSP0_SEMAPHORE(4),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE5",                W218X_DSP0_SEMAPHORE(5),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE6",                W218X_DSP0_SEMAPHORE(6),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE7",                W218X_DSP0_SEMAPHORE(7),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE8",                W218X_DSP0_SEMAPHORE(8),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE9",                W218X_DSP0_SEMAPHORE(9),            w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE10",               W218X_DSP0_SEMAPHORE(10),           w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE11",               W218X_DSP0_SEMAPHORE(11),           w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE12",               W218X_DSP0_SEMAPHORE(12),           w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE13",               W218X_DSP0_SEMAPHORE(13),           w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE14",               W218X_DSP0_SEMAPHORE(14),           w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_SEMAPHORE15",               W218X_DSP0_SEMAPHORE(15),           w218x_dsp0_semaphore_fields,                ARRAY_SIZE(w218x_dsp0_semaphore_fields) },
    { "DSP0_DEBUG_UNK00",               W218X_DSP0_DEBUG_UNK00,             w218x_dsp0_debug_unk00_fields,              ARRAY_SIZE(w218x_dsp0_debug_unk00_fields) },
    { "DSP0_DEBUG_TRACE_DATA",          W218X_DSP0_DEBUG_TRACE_DATA,        w218x_dsp0_debug_trace_data_fields,         ARRAY_SIZE(w218x_dsp0_debug_trace_data_fields) },
    { "DSP0_DEBUG_PC_FETCH",            W218X_DSP0_DEBUG_PC_FETCH,          w218x_dsp0_debug_pc_fetch_fields,           ARRAY_SIZE(w218x_dsp0_debug_pc_fetch_fields) },
    { "DSP0_DEBUG_UNK20",               W218X_DSP0_DEBUG_UNK20,             w218x_dsp0_debug_unk20_fields,              ARRAY_SIZE(w218x_dsp0_debug_unk20_fields) },
    { "DSP0_DEBUG_PC_EXECUTE",          W218X_DSP0_DEBUG_PC_EXECUTE,        w218x_dsp0_debug_pc_execute_fields,         ARRAY_SIZE(w218x_dsp0_debug_pc_execute_fields) },
    { "DSP0_DEBUG_FETCH_ADDR",          W218X_DSP0_DEBUG_FETCH_ADDR,        w218x_dsp0_debug_fetch_addr_fields,         ARRAY_SIZE(w218x_dsp0_debug_fetch_addr_fields) },
    { "DSP0_DEBUG_UNK34",               W218X_DSP0_DEBUG_UNK34,             w218x_dsp0_debug_unk34_fields,              ARRAY_SIZE(w218x_dsp0_debug_unk34_fields) },
    { "DSP0_DEBUG_BUS_ADDR",            W218X_DSP0_DEBUG_BUS_ADDR,          w218x_dsp0_debug_bus_addr_fields,           ARRAY_SIZE(w218x_dsp0_debug_bus_addr_fields) },
    { "DSP0_DEBUG_UNK3C",               W218X_DSP0_DEBUG_UNK3C,             w218x_dsp0_debug_unk3c_fields,              ARRAY_SIZE(w218x_dsp0_debug_unk3c_fields) },
    { "TIMER_COUNT",                    W218X_TIMER_COUNT,                  w218x_timer_count_fields,                   ARRAY_SIZE(w218x_timer_count_fields) },
    { "TIMER_PERIOD",                   W218X_TIMER_PERIOD,                 w218x_timer_period_fields,                  ARRAY_SIZE(w218x_timer_period_fields) },
    { "MMREG_1110",                     W218X_MMREG_1110,                   NULL,                                       0 },
    { "TIMER_CNTL",                     W218X_TIMER_CNTL,                   w218x_timer_cntl_fields,                    ARRAY_SIZE(w218x_timer_cntl_fields) },
    { "DSP1_CTRL_UNK00",                W218X_DSP1_CTRL_UNK00,              w218x_dsp1_ctrl_unk00_fields,               ARRAY_SIZE(w218x_dsp1_ctrl_unk00_fields) },
    { "DSP1_CTRL_UNK04",                W218X_DSP1_CTRL_UNK04,              w218x_dsp1_ctrl_unk04_fields,               ARRAY_SIZE(w218x_dsp1_ctrl_unk04_fields) },
    { "DSP1_CTRL_INT_ENABLE",           W218X_DSP1_CTRL_INT_ENABLE,         w218x_dsp1_ctrl_int_enable_fields,          ARRAY_SIZE(w218x_dsp1_ctrl_int_enable_fields) },
    { "DSP1_CTRL_INT_STATUS",           W218X_DSP1_CTRL_INT_STATUS,         w218x_dsp1_ctrl_int_status_fields,          ARRAY_SIZE(w218x_dsp1_ctrl_int_status_fields) },
    { "DSP1_CTRL_DOORBELL",             W218X_DSP1_CTRL_DOORBELL,           w218x_dsp1_ctrl_doorbell_fields,            ARRAY_SIZE(w218x_dsp1_ctrl_doorbell_fields) },
    { "DSP1_CTRL_RUN",                  W218X_DSP1_CTRL_RUN,                w218x_dsp1_ctrl_run_fields,                 ARRAY_SIZE(w218x_dsp1_ctrl_run_fields) },
    { "DSP1_CTRL_UNK18",                W218X_DSP1_CTRL_UNK18,              w218x_dsp1_ctrl_unk18_fields,               ARRAY_SIZE(w218x_dsp1_ctrl_unk18_fields) },
    { "DSP1_CTRL_UNK1C",                W218X_DSP1_CTRL_UNK1C,              w218x_dsp1_ctrl_unk1c_fields,               ARRAY_SIZE(w218x_dsp1_ctrl_unk1c_fields) },
    { "DSP1_MAILBOX0",                  W218X_DSP1_MAILBOX(0),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX1",                  W218X_DSP1_MAILBOX(1),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX2",                  W218X_DSP1_MAILBOX(2),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX3",                  W218X_DSP1_MAILBOX(3),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX4",                  W218X_DSP1_MAILBOX(4),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX5",                  W218X_DSP1_MAILBOX(5),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX6",                  W218X_DSP1_MAILBOX(6),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_MAILBOX7",                  W218X_DSP1_MAILBOX(7),              w218x_dsp1_mailbox_fields,                  ARRAY_SIZE(w218x_dsp1_mailbox_fields) },
    { "DSP1_PMB_CACHE_OFFSET0",         W218X_DSP1_PMB_CACHE_OFFSET0,       w218x_dsp1_pmb_cache_offset0_fields,        ARRAY_SIZE(w218x_dsp1_pmb_cache_offset0_fields) },
    { "DSP1_PMB_CACHE_SIZE0",           W218X_DSP1_PMB_CACHE_SIZE0,         w218x_dsp1_pmb_cache_size0_fields,          ARRAY_SIZE(w218x_dsp1_pmb_cache_size0_fields) },
    { "DSP1_PMB_CACHE_OFFSET1",         W218X_DSP1_PMB_CACHE_OFFSET1,       w218x_dsp1_pmb_cache_offset1_fields,        ARRAY_SIZE(w218x_dsp1_pmb_cache_offset1_fields) },
    { "DSP1_PMB_CACHE_SIZE1",           W218X_DSP1_PMB_CACHE_SIZE1,         w218x_dsp1_pmb_cache_size1_fields,          ARRAY_SIZE(w218x_dsp1_pmb_cache_size1_fields) },
    { "DSP1_PMB_CACHE_OFFSET2",         W218X_DSP1_PMB_CACHE_OFFSET2,       w218x_dsp1_pmb_cache_offset2_fields,        ARRAY_SIZE(w218x_dsp1_pmb_cache_offset2_fields) },
    { "DSP1_PMB_CACHE_SIZE2",           W218X_DSP1_PMB_CACHE_SIZE2,         w218x_dsp1_pmb_cache_size2_fields,          ARRAY_SIZE(w218x_dsp1_pmb_cache_size2_fields) },
    { "DSP1_PMB_CACHE_OFFSET3",         W218X_DSP1_PMB_CACHE_OFFSET3,       w218x_dsp1_pmb_cache_offset3_fields,        ARRAY_SIZE(w218x_dsp1_pmb_cache_offset3_fields) },
    { "DSP1_PMB_CACHE_SIZE3",           W218X_DSP1_PMB_CACHE_SIZE3,         w218x_dsp1_pmb_cache_size3_fields,          ARRAY_SIZE(w218x_dsp1_pmb_cache_size3_fields) },
    { "DSP1_PMB_NONCACHE_OFFSET0",      W218X_DSP1_PMB_NONCACHE_OFFSET0,    w218x_dsp1_pmb_noncache_offset0_fields,     ARRAY_SIZE(w218x_dsp1_pmb_noncache_offset0_fields) },
    { "DSP1_PMB_NONCACHE_SIZE0",        W218X_DSP1_PMB_NONCACHE_SIZE0,      w218x_dsp1_pmb_noncache_size0_fields,       ARRAY_SIZE(w218x_dsp1_pmb_noncache_size0_fields) },
    { "DSP1_PMB_NONCACHE_OFFSET1",      W218X_DSP1_PMB_NONCACHE_OFFSET1,    w218x_dsp1_pmb_noncache_offset1_fields,     ARRAY_SIZE(w218x_dsp1_pmb_noncache_offset1_fields) },
    { "DSP1_PMB_NONCACHE_SIZE1",        W218X_DSP1_PMB_NONCACHE_SIZE1,      w218x_dsp1_pmb_noncache_size1_fields,       ARRAY_SIZE(w218x_dsp1_pmb_noncache_size1_fields) },
    { "DSP1_PMB_ACCESS_DELAY",          W218X_DSP1_PMB_ACCESS_DELAY,        w218x_dsp1_pmb_access_delay_fields,         ARRAY_SIZE(w218x_dsp1_pmb_access_delay_fields) },
    { "DSP1_SEMAPHORE0",                W218X_DSP1_SEMAPHORE(0),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE1",                W218X_DSP1_SEMAPHORE(1),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE2",                W218X_DSP1_SEMAPHORE(2),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE3",                W218X_DSP1_SEMAPHORE(3),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE4",                W218X_DSP1_SEMAPHORE(4),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE5",                W218X_DSP1_SEMAPHORE(5),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE6",                W218X_DSP1_SEMAPHORE(6),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE7",                W218X_DSP1_SEMAPHORE(7),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE8",                W218X_DSP1_SEMAPHORE(8),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE9",                W218X_DSP1_SEMAPHORE(9),            w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE10",               W218X_DSP1_SEMAPHORE(10),           w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE11",               W218X_DSP1_SEMAPHORE(11),           w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE12",               W218X_DSP1_SEMAPHORE(12),           w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE13",               W218X_DSP1_SEMAPHORE(13),           w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE14",               W218X_DSP1_SEMAPHORE(14),           w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_SEMAPHORE15",               W218X_DSP1_SEMAPHORE(15),           w218x_dsp1_semaphore_fields,                ARRAY_SIZE(w218x_dsp1_semaphore_fields) },
    { "DSP1_DEBUG_UNK00",               W218X_DSP1_DEBUG_UNK00,             w218x_dsp1_debug_unk00_fields,              ARRAY_SIZE(w218x_dsp1_debug_unk00_fields) },
    { "DSP1_DEBUG_TRACE_DATA",          W218X_DSP1_DEBUG_TRACE_DATA,        w218x_dsp1_debug_trace_data_fields,         ARRAY_SIZE(w218x_dsp1_debug_trace_data_fields) },
    { "DSP1_DEBUG_PC_FETCH",            W218X_DSP1_DEBUG_PC_FETCH,          w218x_dsp1_debug_pc_fetch_fields,           ARRAY_SIZE(w218x_dsp1_debug_pc_fetch_fields) },
    { "DSP1_DEBUG_UNK20",               W218X_DSP1_DEBUG_UNK20,             w218x_dsp1_debug_unk20_fields,              ARRAY_SIZE(w218x_dsp1_debug_unk20_fields) },
    { "DSP1_DEBUG_PC_EXECUTE",          W218X_DSP1_DEBUG_PC_EXECUTE,        w218x_dsp1_debug_pc_execute_fields,         ARRAY_SIZE(w218x_dsp1_debug_pc_execute_fields) },
    { "DSP1_DEBUG_FETCH_ADDR",          W218X_DSP1_DEBUG_FETCH_ADDR,        w218x_dsp1_debug_fetch_addr_fields,         ARRAY_SIZE(w218x_dsp1_debug_fetch_addr_fields) },
    { "DSP1_DEBUG_UNK34",               W218X_DSP1_DEBUG_UNK34,             w218x_dsp1_debug_unk34_fields,              ARRAY_SIZE(w218x_dsp1_debug_unk34_fields) },
    { "DSP1_DEBUG_BUS_ADDR",            W218X_DSP1_DEBUG_BUS_ADDR,          w218x_dsp1_debug_bus_addr_fields,           ARRAY_SIZE(w218x_dsp1_debug_bus_addr_fields) },
    { "DSP1_DEBUG_UNK3C",               W218X_DSP1_DEBUG_UNK3C,             w218x_dsp1_debug_unk3c_fields,              ARRAY_SIZE(w218x_dsp1_debug_unk3c_fields) },
    { "RTDMA_VIP_BUF",                  W218X_RTDMA_VIP_BUF,                w218x_rtdma_vip_buf_fields,                 ARRAY_SIZE(w218x_rtdma_vip_buf_fields) },
    { "RTDMA_VIP_BUF0_Y_PNTR",          W218X_RTDMA_VIP_BUF0_Y_PNTR,        w218x_rtdma_vip_buf0_y_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf0_y_pntr_fields) },
    { "RTDMA_VIP_BUF0_U_PNTR",          W218X_RTDMA_VIP_BUF0_U_PNTR,        w218x_rtdma_vip_buf0_u_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf0_u_pntr_fields) },
    { "RTDMA_VIP_BUF0_V_PNTR",          W218X_RTDMA_VIP_BUF0_V_PNTR,        w218x_rtdma_vip_buf0_v_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf0_v_pntr_fields) },
    { "RTDMA_VIP_BUF1_Y_PNTR",          W218X_RTDMA_VIP_BUF1_Y_PNTR,        w218x_rtdma_vip_buf1_y_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf1_y_pntr_fields) },
    { "RTDMA_VIP_BUF1_U_PNTR",          W218X_RTDMA_VIP_BUF1_U_PNTR,        w218x_rtdma_vip_buf1_u_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf1_u_pntr_fields) },
    { "RTDMA_VIP_BUF1_V_PNTR",          W218X_RTDMA_VIP_BUF1_V_PNTR,        w218x_rtdma_vip_buf1_v_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf1_v_pntr_fields) },
    { "RTDMA_VIP_BUF2_Y_PNTR",          W218X_RTDMA_VIP_BUF2_Y_PNTR,        w218x_rtdma_vip_buf2_y_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf2_y_pntr_fields) },
    { "RTDMA_VIP_BUF2_U_PNTR",          W218X_RTDMA_VIP_BUF2_U_PNTR,        w218x_rtdma_vip_buf2_u_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf2_u_pntr_fields) },
    { "RTDMA_VIP_BUF2_V_PNTR",          W218X_RTDMA_VIP_BUF2_V_PNTR,        w218x_rtdma_vip_buf2_v_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf2_v_pntr_fields) },
    { "RTDMA_VIP_BUF3_Y_PNTR",          W218X_RTDMA_VIP_BUF3_Y_PNTR,        w218x_rtdma_vip_buf3_y_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf3_y_pntr_fields) },
    { "RTDMA_VIP_BUF3_U_PNTR",          W218X_RTDMA_VIP_BUF3_U_PNTR,        w218x_rtdma_vip_buf3_u_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf3_u_pntr_fields) },
    { "RTDMA_VIP_BUF3_V_PNTR",          W218X_RTDMA_VIP_BUF3_V_PNTR,        w218x_rtdma_vip_buf3_v_pntr_fields,         ARRAY_SIZE(w218x_rtdma_vip_buf3_v_pntr_fields) },
    { "RTDMA_VIP_BUF_PITCH",            W218X_RTDMA_VIP_BUF_PITCH,          w218x_rtdma_vip_buf_pitch_fields,           ARRAY_SIZE(w218x_rtdma_vip_buf_pitch_fields) },
    { "RTDMA_VIP_PLANE_SIZE",           W218X_RTDMA_VIP_PLANE_SIZE,         w218x_rtdma_vip_plane_size_fields,          ARRAY_SIZE(w218x_rtdma_vip_plane_size_fields) },
    { "RTDMA_VIP_BLOCK_SIZE",           W218X_RTDMA_VIP_BLOCK_SIZE,         w218x_rtdma_vip_block_size_fields,          ARRAY_SIZE(w218x_rtdma_vip_block_size_fields) },
    { "RTDMA_VIP_WATERMARK",            W218X_RTDMA_VIP_WATERMARK,          w218x_rtdma_vip_watermark_fields,           ARRAY_SIZE(w218x_rtdma_vip_watermark_fields) },
    { "RTDMA_VIP_INT_CNTRL",            W218X_RTDMA_VIP_INT_CNTRL,          w218x_rtdma_vip_int_cntrl_fields,           ARRAY_SIZE(w218x_rtdma_vip_int_cntrl_fields) },
    { "RTDMA_VIP_STA_ACK",              W218X_RTDMA_VIP_STA_ACK,            w218x_rtdma_vip_sta_ack_fields,             ARRAY_SIZE(w218x_rtdma_vip_sta_ack_fields) },
    { "RTDMA_VP_WR_BUF",                W218X_RTDMA_VP_WR_BUF,              w218x_rtdma_vp_wr_buf_fields,               ARRAY_SIZE(w218x_rtdma_vp_wr_buf_fields) },
    { "RTDMA_VP_WR_BUF0_Y_PNTR",        W218X_RTDMA_VP_WR_BUF0_Y_PNTR,      w218x_rtdma_vp_wr_buf0_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf0_y_pntr_fields) },
    { "RTDMA_VP_WR_BUF0_U_PNTR",        W218X_RTDMA_VP_WR_BUF0_U_PNTR,      w218x_rtdma_vp_wr_buf0_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf0_u_pntr_fields) },
    { "RTDMA_VP_WR_BUF0_V_PNTR",        W218X_RTDMA_VP_WR_BUF0_V_PNTR,      w218x_rtdma_vp_wr_buf0_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf0_v_pntr_fields) },
    { "RTDMA_VP_WR_BUF1_Y_PNTR",        W218X_RTDMA_VP_WR_BUF1_Y_PNTR,      w218x_rtdma_vp_wr_buf1_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf1_y_pntr_fields) },
    { "RTDMA_VP_WR_BUF1_U_PNTR",        W218X_RTDMA_VP_WR_BUF1_U_PNTR,      w218x_rtdma_vp_wr_buf1_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf1_u_pntr_fields) },
    { "RTDMA_VP_WR_BUF1_V_PNTR",        W218X_RTDMA_VP_WR_BUF1_V_PNTR,      w218x_rtdma_vp_wr_buf1_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf1_v_pntr_fields) },
    { "RTDMA_VP_WR_BUF2_Y_PNTR",        W218X_RTDMA_VP_WR_BUF2_Y_PNTR,      w218x_rtdma_vp_wr_buf2_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf2_y_pntr_fields) },
    { "RTDMA_VP_WR_BUF2_U_PNTR",        W218X_RTDMA_VP_WR_BUF2_U_PNTR,      w218x_rtdma_vp_wr_buf2_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf2_u_pntr_fields) },
    { "RTDMA_VP_WR_BUF2_V_PNTR",        W218X_RTDMA_VP_WR_BUF2_V_PNTR,      w218x_rtdma_vp_wr_buf2_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf2_v_pntr_fields) },
    { "RTDMA_VP_WR_BUF3_Y_PNTR",        W218X_RTDMA_VP_WR_BUF3_Y_PNTR,      w218x_rtdma_vp_wr_buf3_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf3_y_pntr_fields) },
    { "RTDMA_VP_WR_BUF3_U_PNTR",        W218X_RTDMA_VP_WR_BUF3_U_PNTR,      w218x_rtdma_vp_wr_buf3_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf3_u_pntr_fields) },
    { "RTDMA_VP_WR_BUF3_V_PNTR",        W218X_RTDMA_VP_WR_BUF3_V_PNTR,      w218x_rtdma_vp_wr_buf3_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_wr_buf3_v_pntr_fields) },
    { "RTDMA_VP_WR_BUF_PITCH",          W218X_RTDMA_VP_WR_BUF_PITCH,        w218x_rtdma_vp_wr_buf_pitch_fields,         ARRAY_SIZE(w218x_rtdma_vp_wr_buf_pitch_fields) },
    { "RTDMA_VP_WR_PLANE_SIZE",         W218X_RTDMA_VP_WR_PLANE_SIZE,       w218x_rtdma_vp_wr_plane_size_fields,        ARRAY_SIZE(w218x_rtdma_vp_wr_plane_size_fields) },
    { "RTDMA_VP_WR_BLOCK_SIZE",         W218X_RTDMA_VP_WR_BLOCK_SIZE,       w218x_rtdma_vp_wr_block_size_fields,        ARRAY_SIZE(w218x_rtdma_vp_wr_block_size_fields) },
    { "RTDMA_VP_WR_WATERMARK",          W218X_RTDMA_VP_WR_WATERMARK,        w218x_rtdma_vp_wr_watermark_fields,         ARRAY_SIZE(w218x_rtdma_vp_wr_watermark_fields) },
    { "RTDMA_VP_WR_INT_CNTRL",          W218X_RTDMA_VP_WR_INT_CNTRL,        w218x_rtdma_vp_wr_int_cntrl_fields,         ARRAY_SIZE(w218x_rtdma_vp_wr_int_cntrl_fields) },
    { "RTDMA_VP_WR_STA_ACK",            W218X_RTDMA_VP_WR_STA_ACK,          w218x_rtdma_vp_wr_sta_ack_fields,           ARRAY_SIZE(w218x_rtdma_vp_wr_sta_ack_fields) },
    { "RTDMA_VP_RD_BUF",                W218X_RTDMA_VP_RD_BUF,              w218x_rtdma_vp_rd_buf_fields,               ARRAY_SIZE(w218x_rtdma_vp_rd_buf_fields) },
    { "RTDMA_VP_RD_BUF0_Y_PNTR",        W218X_RTDMA_VP_RD_BUF0_Y_PNTR,      w218x_rtdma_vp_rd_buf0_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf0_y_pntr_fields) },
    { "RTDMA_VP_RD_BUF0_U_PNTR",        W218X_RTDMA_VP_RD_BUF0_U_PNTR,      w218x_rtdma_vp_rd_buf0_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf0_u_pntr_fields) },
    { "RTDMA_VP_RD_BUF0_V_PNTR",        W218X_RTDMA_VP_RD_BUF0_V_PNTR,      w218x_rtdma_vp_rd_buf0_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf0_v_pntr_fields) },
    { "RTDMA_VP_RD_BUF1_Y_PNTR",        W218X_RTDMA_VP_RD_BUF1_Y_PNTR,      w218x_rtdma_vp_rd_buf1_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf1_y_pntr_fields) },
    { "RTDMA_VP_RD_BUF1_U_PNTR",        W218X_RTDMA_VP_RD_BUF1_U_PNTR,      w218x_rtdma_vp_rd_buf1_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf1_u_pntr_fields) },
    { "RTDMA_VP_RD_BUF1_V_PNTR",        W218X_RTDMA_VP_RD_BUF1_V_PNTR,      w218x_rtdma_vp_rd_buf1_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf1_v_pntr_fields) },
    { "RTDMA_VP_RD_BUF2_Y_PNTR",        W218X_RTDMA_VP_RD_BUF2_Y_PNTR,      w218x_rtdma_vp_rd_buf2_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf2_y_pntr_fields) },
    { "RTDMA_VP_RD_BUF2_U_PNTR",        W218X_RTDMA_VP_RD_BUF2_U_PNTR,      w218x_rtdma_vp_rd_buf2_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf2_u_pntr_fields) },
    { "RTDMA_VP_RD_BUF2_V_PNTR",        W218X_RTDMA_VP_RD_BUF2_V_PNTR,      w218x_rtdma_vp_rd_buf2_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf2_v_pntr_fields) },
    { "RTDMA_VP_RD_BUF3_Y_PNTR",        W218X_RTDMA_VP_RD_BUF3_Y_PNTR,      w218x_rtdma_vp_rd_buf3_y_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf3_y_pntr_fields) },
    { "RTDMA_VP_RD_BUF3_U_PNTR",        W218X_RTDMA_VP_RD_BUF3_U_PNTR,      w218x_rtdma_vp_rd_buf3_u_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf3_u_pntr_fields) },
    { "RTDMA_VP_RD_BUF3_V_PNTR",        W218X_RTDMA_VP_RD_BUF3_V_PNTR,      w218x_rtdma_vp_rd_buf3_v_pntr_fields,       ARRAY_SIZE(w218x_rtdma_vp_rd_buf3_v_pntr_fields) },
    { "RTDMA_VP_RD_BUF_PITCH",          W218X_RTDMA_VP_RD_BUF_PITCH,        w218x_rtdma_vp_rd_buf_pitch_fields,         ARRAY_SIZE(w218x_rtdma_vp_rd_buf_pitch_fields) },
    { "RTDMA_VP_RD_PLANE_SIZE",         W218X_RTDMA_VP_RD_PLANE_SIZE,       w218x_rtdma_vp_rd_plane_size_fields,        ARRAY_SIZE(w218x_rtdma_vp_rd_plane_size_fields) },
    { "RTDMA_VP_RD_BLOCK_SIZE",         W218X_RTDMA_VP_RD_BLOCK_SIZE,       w218x_rtdma_vp_rd_block_size_fields,        ARRAY_SIZE(w218x_rtdma_vp_rd_block_size_fields) },
    { "RTDMA_VP_RD_WATERMARK",          W218X_RTDMA_VP_RD_WATERMARK,        w218x_rtdma_vp_rd_watermark_fields,         ARRAY_SIZE(w218x_rtdma_vp_rd_watermark_fields) },
    { "RTDMA_VP_RD_INT_CNTRL",          W218X_RTDMA_VP_RD_INT_CNTRL,        w218x_rtdma_vp_rd_int_cntrl_fields,         ARRAY_SIZE(w218x_rtdma_vp_rd_int_cntrl_fields) },
    { "RTDMA_VP_RD_STA_ACK",            W218X_RTDMA_VP_RD_STA_ACK,          w218x_rtdma_vp_rd_sta_ack_fields,           ARRAY_SIZE(w218x_rtdma_vp_rd_sta_ack_fields) },
    { "DZ_CHANNEL_SELECT",              W218X_DZ_CHANNEL_SELECT,            w218x_dz_channel_select_fields,             ARRAY_SIZE(w218x_dz_channel_select_fields) },
    { "RTDMA_CNTL",                     W218X_RTDMA_CNTL,                   w218x_rtdma_cntl_fields,                    ARRAY_SIZE(w218x_rtdma_cntl_fields) },
    { "MMREG_13F4",                     W218X_MMREG_13F4,                   w218x_mmreg_13f4_fields,                    ARRAY_SIZE(w218x_mmreg_13f4_fields) },
    { "RTDMA_VIP_BUF_STATUS",           W218X_RTDMA_VIP_BUF_STATUS,         w218x_rtdma_vip_buf_status_fields,          ARRAY_SIZE(w218x_rtdma_vip_buf_status_fields) },
    { "RTDMA_VIP_DONE_COUNT",           W218X_RTDMA_VIP_DONE_COUNT,         w218x_rtdma_vip_done_count_fields,          ARRAY_SIZE(w218x_rtdma_vip_done_count_fields) },
    { "RTDMA_VIP_DONE_FIFO",            W218X_RTDMA_VIP_DONE_FIFO,          w218x_rtdma_vip_done_fifo_fields,           ARRAY_SIZE(w218x_rtdma_vip_done_fifo_fields) },
    { "RTDMA_VP_WR_BUF_STATUS",         W218X_RTDMA_VP_WR_BUF_STATUS,       w218x_rtdma_vp_wr_buf_status_fields,        ARRAY_SIZE(w218x_rtdma_vp_wr_buf_status_fields) },
    { "RTDMA_VP_WR_DONE_COUNT",         W218X_RTDMA_VP_WR_DONE_COUNT,       w218x_rtdma_vp_wr_done_count_fields,        ARRAY_SIZE(w218x_rtdma_vp_wr_done_count_fields) },
    { "RTDMA_VP_WR_DONE_FIFO",          W218X_RTDMA_VP_WR_DONE_FIFO,        w218x_rtdma_vp_wr_done_fifo_fields,         ARRAY_SIZE(w218x_rtdma_vp_wr_done_fifo_fields) },
    { "MMREG_1D08",                     W218X_MMREG_1D08,                   NULL,                                       0 },
    { "AUDIO_STATUS",                   W218X_AUDIO_STATUS,                 w218x_audio_status_fields,                  ARRAY_SIZE(w218x_audio_status_fields) },
    { "AUDIO_ENABLE",                   W218X_AUDIO_ENABLE,                 w218x_audio_enable_fields,                  ARRAY_SIZE(w218x_audio_enable_fields) },
    { "I2S_FORMAT",                     W218X_I2S_FORMAT,                   w218x_i2s_format_fields,                    ARRAY_SIZE(w218x_i2s_format_fields) },
    { "I2S_CLOCK",                      W218X_I2S_CLOCK,                    w218x_i2s_clock_fields,                     ARRAY_SIZE(w218x_i2s_clock_fields) },
    { "PORT2_FORMAT",                   W218X_PORT2_FORMAT,                 w218x_port2_format_fields,                  ARRAY_SIZE(w218x_port2_format_fields) },
    { "PORT2_CLOCK",                    W218X_PORT2_CLOCK,                  w218x_port2_clock_fields,                   ARRAY_SIZE(w218x_port2_clock_fields) },
    { "SSI_CNTL",                       W218X_SSI_CNTL,                     w218x_ssi_cntl_fields,                      ARRAY_SIZE(w218x_ssi_cntl_fields) },
    { "AUDIO_RX_BUF_SIZE",              W218X_AUDIO_RX_BUF_SIZE,            w218x_audio_rx_buf_size_fields,             ARRAY_SIZE(w218x_audio_rx_buf_size_fields) },
    { "AUDIO_RX_BUF_ADDR",              W218X_AUDIO_RX_BUF_ADDR,            w218x_audio_rx_buf_addr_fields,             ARRAY_SIZE(w218x_audio_rx_buf_addr_fields) },
    { "AUDIO_RX_DONE_FIFO",             W218X_AUDIO_RX_DONE_FIFO,           w218x_audio_rx_done_fifo_fields,            ARRAY_SIZE(w218x_audio_rx_done_fifo_fields) },
    { "AUDIO_RX_DONE_TIME",             W218X_AUDIO_RX_DONE_TIME,           NULL,                                       0 },
    { "AUDIO_RX_LEVEL",                 W218X_AUDIO_RX_LEVEL,               w218x_audio_rx_level_fields,                ARRAY_SIZE(w218x_audio_rx_level_fields) },
    { "AUDIO_RX_CNTL",                  W218X_AUDIO_RX_CNTL,                w218x_audio_rx_cntl_fields,                 ARRAY_SIZE(w218x_audio_rx_cntl_fields) },
    { "AUDIO_TX_BUF_SIZE",              W218X_AUDIO_TX_BUF_SIZE,            w218x_audio_tx_buf_size_fields,             ARRAY_SIZE(w218x_audio_tx_buf_size_fields) },
    { "AUDIO_TX_BUF_ADDR",              W218X_AUDIO_TX_BUF_ADDR,            w218x_audio_tx_buf_addr_fields,             ARRAY_SIZE(w218x_audio_tx_buf_addr_fields) },
    { "AUDIO_TX_START_TIME",            W218X_AUDIO_TX_START_TIME,          NULL,                                       0 },
    { "AUDIO_TX_LEVEL",                 W218X_AUDIO_TX_LEVEL,               w218x_audio_tx_level_fields,                ARRAY_SIZE(w218x_audio_tx_level_fields) },
    { "AUDIO_TX_CNTL",                  W218X_AUDIO_TX_CNTL,                w218x_audio_tx_cntl_fields,                 ARRAY_SIZE(w218x_audio_tx_cntl_fields) },
    { "AUDIO_TX_TIME",                  W218X_AUDIO_TX_TIME,                NULL,                                       0 },
    { "AUDIO_RX_MEMORY_LIMIT",          W218X_AUDIO_RX_MEMORY_LIMIT,        w218x_audio_rx_memory_limit_fields,         ARRAY_SIZE(w218x_audio_rx_memory_limit_fields) },
    { "AUDIO_TX_MEMORY_LIMIT",          W218X_AUDIO_TX_MEMORY_LIMIT,        w218x_audio_tx_memory_limit_fields,         ARRAY_SIZE(w218x_audio_tx_memory_limit_fields) },
    { "MMREG_1D80",                     W218X_MMREG_1D80,                   NULL,                                       0 },
    { "AUDIO_ROUTE_CNTL",               W218X_AUDIO_ROUTE_CNTL,             w218x_audio_route_cntl_fields,              ARRAY_SIZE(w218x_audio_route_cntl_fields) },
    { "AUDIO_PORT0_ROUTE",              W218X_AUDIO_PORT0_ROUTE,            w218x_audio_port0_route_fields,             ARRAY_SIZE(w218x_audio_port0_route_fields) },
    { "AUDIO_PORT1_ROUTE",              W218X_AUDIO_PORT1_ROUTE,            w218x_audio_port1_route_fields,             ARRAY_SIZE(w218x_audio_port1_route_fields) },
    { "AUDIO_PORT2_ROUTE",              W218X_AUDIO_PORT2_ROUTE,            w218x_audio_port2_route_fields,             ARRAY_SIZE(w218x_audio_port2_route_fields) },
    { "AUDIO_PORT_FLAGS",               W218X_AUDIO_PORT_FLAGS,             w218x_audio_port_flags_fields,              ARRAY_SIZE(w218x_audio_port_flags_fields) },
    { "MMREG_1D98",                     W218X_MMREG_1D98,                   w218x_mmreg_1d98_fields,                    ARRAY_SIZE(w218x_mmreg_1d98_fields) },
    { "MMREG_1D9C",                     W218X_MMREG_1D9C,                   w218x_mmreg_1d9c_fields,                    ARRAY_SIZE(w218x_mmreg_1d9c_fields) },
    { "MMREG_1DA0",                     W218X_MMREG_1DA0,                   w218x_mmreg_1da0_fields,                    ARRAY_SIZE(w218x_mmreg_1da0_fields) },
    { "AUDIO_PATH0_CNTL",               W218X_AUDIO_PATH0_CNTL,             w218x_audio_path0_cntl_fields,              ARRAY_SIZE(w218x_audio_path0_cntl_fields) },
    { "AUDIO_PATH1_CNTL",               W218X_AUDIO_PATH1_CNTL,             w218x_audio_path1_cntl_fields,              ARRAY_SIZE(w218x_audio_path1_cntl_fields) },
    { "AUDIO_PATH2_CNTL",               W218X_AUDIO_PATH2_CNTL,             w218x_audio_path2_cntl_fields,              ARRAY_SIZE(w218x_audio_path2_cntl_fields) },
    { "AUDIO_PATH3_CNTL",               W218X_AUDIO_PATH3_CNTL,             w218x_audio_path3_cntl_fields,              ARRAY_SIZE(w218x_audio_path3_cntl_fields) },
    { "AUDIO_PATH4_CNTL",               W218X_AUDIO_PATH4_CNTL,             w218x_audio_path4_cntl_fields,              ARRAY_SIZE(w218x_audio_path4_cntl_fields) },
    { "AUDIO_PATH5_CNTL",               W218X_AUDIO_PATH5_CNTL,             w218x_audio_path5_cntl_fields,              ARRAY_SIZE(w218x_audio_path5_cntl_fields) },
    { "DST_OFFSET",                     W218X_DST_OFFSET,                   w218x_dst_offset_fields,                    ARRAY_SIZE(w218x_dst_offset_fields) },
    { "DST_PITCH",                      W218X_DST_PITCH,                    w218x_dst_pitch_fields,                     ARRAY_SIZE(w218x_dst_pitch_fields) },
    { "DST_WIDTH",                      W218X_DST_WIDTH,                    NULL,                                       0 },
    { "DST_HEIGHT",                     W218X_DST_HEIGHT,                   NULL,                                       0 },
    { "SRC_X",                          W218X_SRC_X,                        NULL,                                       0 },
    { "SRC_Y",                          W218X_SRC_Y,                        NULL,                                       0 },
    { "DST_X",                          W218X_DST_X,                        NULL,                                       0 },
    { "DST_Y",                          W218X_DST_Y,                        NULL,                                       0 },
    { "SRC_PITCH_OFFSET",               W218X_SRC_PITCH_OFFSET,             w218x_src_pitch_offset_fields,              ARRAY_SIZE(w218x_src_pitch_offset_fields) },
    { "DST_PITCH_OFFSET",               W218X_DST_PITCH_OFFSET,             w218x_dst_pitch_offset_fields,              ARRAY_SIZE(w218x_dst_pitch_offset_fields) },
    { "SRC_Y_X",                        W218X_SRC_Y_X,                      w218x_src_y_x_fields,                       ARRAY_SIZE(w218x_src_y_x_fields) },
    { "DST_Y_X",                        W218X_DST_Y_X,                      w218x_dst_y_x_fields,                       ARRAY_SIZE(w218x_dst_y_x_fields) },
    { "DST_HEIGHT_WIDTH",               W218X_DST_HEIGHT_WIDTH,             w218x_dst_height_width_fields,              ARRAY_SIZE(w218x_dst_height_width_fields) },
    { "SRC_WIDTH",                      W218X_SRC_WIDTH,                    w218x_src_width_fields,                     ARRAY_SIZE(w218x_src_width_fields) },
    { "SRC_HEIGHT",                     W218X_SRC_HEIGHT,                   w218x_src_height_fields,                    ARRAY_SIZE(w218x_src_height_fields) },
    { "SRC_INC",                        W218X_SRC_INC,                      w218x_src_inc_fields,                       ARRAY_SIZE(w218x_src_inc_fields) },
    { "SRC2_X",                         W218X_SRC2_X,                       NULL,                                       0 },
    { "SRC2_Y",                         W218X_SRC2_Y,                       NULL,                                       0 },
    { "SRC2_X_Y",                       W218X_SRC2_X_Y,                     w218x_src2_x_y_fields,                      ARRAY_SIZE(w218x_src2_x_y_fields) },
    { "SRC2_OFFSET",                    W218X_SRC2_OFFSET,                  w218x_src2_offset_fields,                   ARRAY_SIZE(w218x_src2_offset_fields) },
    { "SRC2_PITCH",                     W218X_SRC2_PITCH,                   w218x_src2_pitch_fields,                    ARRAY_SIZE(w218x_src2_pitch_fields) },
    { "SRC2_PITCH_OFFSET",              W218X_SRC2_PITCH_OFFSET,            w218x_src2_pitch_offset_fields,             ARRAY_SIZE(w218x_src2_pitch_offset_fields) },
    { "DP_GUI_MASTER_CNTL",             W218X_DP_GUI_MASTER_CNTL,           w218x_dp_gui_master_cntl_fields,            ARRAY_SIZE(w218x_dp_gui_master_cntl_fields) },
    { "BRUSH_Y_X",                      W218X_BRUSH_Y_X,                    w218x_brush_y_x_fields,                     ARRAY_SIZE(w218x_brush_y_x_fields) },
    { "DP_BRUSH_BKGD_CLR",              W218X_DP_BRUSH_BKGD_CLR,            w218x_dp_brush_bkgd_clr_fields,             ARRAY_SIZE(w218x_dp_brush_bkgd_clr_fields) },
    { "DP_BRUSH_FRGD_CLR",              W218X_DP_BRUSH_FRGD_CLR,            w218x_dp_brush_frgd_clr_fields,             ARRAY_SIZE(w218x_dp_brush_frgd_clr_fields) },
    { "SRC2_WIDTH",                     W218X_SRC2_WIDTH,                   w218x_src2_width_fields,                    ARRAY_SIZE(w218x_src2_width_fields) },
    { "SRC2_HEIGHT",                    W218X_SRC2_HEIGHT,                  w218x_src2_height_fields,                   ARRAY_SIZE(w218x_src2_height_fields) },
    { "SRC2_INC",                       W218X_SRC2_INC,                     w218x_src2_inc_fields,                      ARRAY_SIZE(w218x_src2_inc_fields) },
    { "BRUSH_OFFSET",                   W218X_BRUSH_OFFSET,                 w218x_brush_offset_fields,                  ARRAY_SIZE(w218x_brush_offset_fields) },
    { "DST_LINE_START",                 W218X_DST_LINE_START,               w218x_dst_line_start_fields,                ARRAY_SIZE(w218x_dst_line_start_fields) },
    { "DST_LINE_END",                   W218X_DST_LINE_END,                 w218x_dst_line_end_fields,                  ARRAY_SIZE(w218x_dst_line_end_fields) },
    { "DEFAULT_PITCH_OFFSET",           W218X_DEFAULT_PITCH_OFFSET,         w218x_default_pitch_offset_fields,          ARRAY_SIZE(w218x_default_pitch_offset_fields) },
    { "DEFAULT_SC_BOTTOM_RIGHT",        W218X_DEFAULT_SC_BOTTOM_RIGHT,      w218x_default_sc_bottom_right_fields,       ARRAY_SIZE(w218x_default_sc_bottom_right_fields) },
    { "DEFAULT2_SC_BOTTOM_RIGHT",       W218X_DEFAULT2_SC_BOTTOM_RIGHT,     w218x_default2_sc_bottom_right_fields,      ARRAY_SIZE(w218x_default2_sc_bottom_right_fields) },
    { "REF1_PITCH_OFFSET",              W218X_REF1_PITCH_OFFSET,            w218x_ref1_pitch_offset_fields,             ARRAY_SIZE(w218x_ref1_pitch_offset_fields) },
    { "REF2_PITCH_OFFSET",              W218X_REF2_PITCH_OFFSET,            w218x_ref2_pitch_offset_fields,             ARRAY_SIZE(w218x_ref2_pitch_offset_fields) },
    { "REF3_PITCH_OFFSET",              W218X_REF3_PITCH_OFFSET,            w218x_ref3_pitch_offset_fields,             ARRAY_SIZE(w218x_ref3_pitch_offset_fields) },
    { "REF4_PITCH_OFFSET",              W218X_REF4_PITCH_OFFSET,            w218x_ref4_pitch_offset_fields,             ARRAY_SIZE(w218x_ref4_pitch_offset_fields) },
    { "REF5_PITCH_OFFSET",              W218X_REF5_PITCH_OFFSET,            w218x_ref5_pitch_offset_fields,             ARRAY_SIZE(w218x_ref5_pitch_offset_fields) },
    { "REF6_PITCH_OFFSET",              W218X_REF6_PITCH_OFFSET,            w218x_ref6_pitch_offset_fields,             ARRAY_SIZE(w218x_ref6_pitch_offset_fields) },
    { "SC_LEFT",                        W218X_SC_LEFT,                      NULL,                                       0 },
    { "SC_RIGHT",                       W218X_SC_RIGHT,                     NULL,                                       0 },
    { "SC_TOP",                         W218X_SC_TOP,                       NULL,                                       0 },
    { "SC_BOTTOM",                      W218X_SC_BOTTOM,                    NULL,                                       0 },
    { "SRC_SC_RIGHT",                   W218X_SRC_SC_RIGHT,                 NULL,                                       0 },
    { "SRC_SC_BOTTOM",                  W218X_SRC_SC_BOTTOM,                NULL,                                       0 },
    { "DST_WIDTH_X",                    W218X_DST_WIDTH_X,                  w218x_dst_width_x_fields,                   ARRAY_SIZE(w218x_dst_width_x_fields) },
    { "DST_HEIGHT_WIDTH_8",             W218X_DST_HEIGHT_WIDTH_8,           w218x_dst_height_width_8_fields,            ARRAY_SIZE(w218x_dst_height_width_8_fields) },
    { "SRC_X_Y",                        W218X_SRC_X_Y,                      w218x_src_x_y_fields,                       ARRAY_SIZE(w218x_src_x_y_fields) },
    { "DST_X_Y",                        W218X_DST_X_Y,                      w218x_dst_x_y_fields,                       ARRAY_SIZE(w218x_dst_x_y_fields) },
    { "DST_WIDTH_HEIGHT",               W218X_DST_WIDTH_HEIGHT,             w218x_dst_width_height_fields,              ARRAY_SIZE(w218x_dst_width_height_fields) },
    { "DST_HEIGHT_Y",                   W218X_DST_HEIGHT_Y,                 w218x_dst_height_y_fields,                  ARRAY_SIZE(w218x_dst_height_y_fields) },
    { "SRC_OFFSET",                     W218X_SRC_OFFSET,                   w218x_src_offset_fields,                    ARRAY_SIZE(w218x_src_offset_fields) },
    { "SRC_PITCH",                      W218X_SRC_PITCH,                    w218x_src_pitch_fields,                     ARRAY_SIZE(w218x_src_pitch_fields) },
    { "SC_TOP_LEFT",                    W218X_SC_TOP_LEFT,                  w218x_sc_top_left_fields,                   ARRAY_SIZE(w218x_sc_top_left_fields) },
    { "SC_BOTTOM_RIGHT",                W218X_SC_BOTTOM_RIGHT,              w218x_sc_bottom_right_fields,               ARRAY_SIZE(w218x_sc_bottom_right_fields) },
    { "SRC_SC_BOTTOM_RIGHT",            W218X_SRC_SC_BOTTOM_RIGHT,          w218x_src_sc_bottom_right_fields,           ARRAY_SIZE(w218x_src_sc_bottom_right_fields) },
    { "DP_CNTL",                        W218X_DP_CNTL,                      w218x_dp_cntl_fields,                       ARRAY_SIZE(w218x_dp_cntl_fields) },
    { "DP_CNTL_DST_DIR",                W218X_DP_CNTL_DST_DIR,              w218x_dp_cntl_dst_dir_fields,               ARRAY_SIZE(w218x_dp_cntl_dst_dir_fields) },
    { "MVC_CNTL_START",                 W218X_MVC_CNTL_START,               w218x_mvc_cntl_start_fields,                ARRAY_SIZE(w218x_mvc_cntl_start_fields) },
    { "GLOBAL_ALPHA",                   W218X_GLOBAL_ALPHA,                 w218x_global_alpha_fields,                  ARRAY_SIZE(w218x_global_alpha_fields) },
    { "FILTER_COEF",                    W218X_FILTER_COEF,                  NULL,                                       0 },
    { "MMREG_2218",                     W218X_MMREG_2218,                   NULL,                                       0 },
    { "E2_ARITHMETIC_CNTL",             W218X_E2_ARITHMETIC_CNTL,           w218x_e2_arithmetic_cntl_fields,            ARRAY_SIZE(w218x_e2_arithmetic_cntl_fields) },
    { "CLR_CMP_CNTL",                   W218X_CLR_CMP_CNTL,                 w218x_clr_cmp_cntl_fields,                  ARRAY_SIZE(w218x_clr_cmp_cntl_fields) },
    { "CLR_CMP_CLR_SRC",                W218X_CLR_CMP_CLR_SRC,              w218x_clr_cmp_clr_src_fields,               ARRAY_SIZE(w218x_clr_cmp_clr_src_fields) },
    { "CLR_CMP_CLR_DST",                W218X_CLR_CMP_CLR_DST,              w218x_clr_cmp_clr_dst_fields,               ARRAY_SIZE(w218x_clr_cmp_clr_dst_fields) },
    { "CLR_CMP_MSK",                    W218X_CLR_CMP_MSK,                  w218x_clr_cmp_msk_fields,                   ARRAY_SIZE(w218x_clr_cmp_msk_fields) },
    { "DP_SRC_FRGD_CLR",                W218X_DP_SRC_FRGD_CLR,              w218x_dp_src_frgd_clr_fields,               ARRAY_SIZE(w218x_dp_src_frgd_clr_fields) },
    { "DP_SRC_BKGD_CLR",                W218X_DP_SRC_BKGD_CLR,              w218x_dp_src_bkgd_clr_fields,               ARRAY_SIZE(w218x_dp_src_bkgd_clr_fields) },
    { "DEBUG0",                         W218X_DEBUG0,                       w218x_debug0_fields,                        ARRAY_SIZE(w218x_debug0_fields) },
    { "DEBUG1",                         W218X_DEBUG1,                       w218x_debug1_fields,                        ARRAY_SIZE(w218x_debug1_fields) },
    { "DEBUG2",                         W218X_DEBUG2,                       NULL,                                       0 },
    { "DP_DATATYPE",                    W218X_DP_DATATYPE,                  w218x_dp_datatype_fields,                   ARRAY_SIZE(w218x_dp_datatype_fields) },
    { "DP_MIX",                         W218X_DP_MIX,                       w218x_dp_mix_fields,                        ARRAY_SIZE(w218x_dp_mix_fields) },
    { "DP_WRITE_MSK",                   W218X_DP_WRITE_MSK,                 w218x_dp_write_msk_fields,                  ARRAY_SIZE(w218x_dp_write_msk_fields) },
    { "HOST_DATA0",                     W218X_HOST_DATA(0),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA1",                     W218X_HOST_DATA(1),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA2",                     W218X_HOST_DATA(2),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA3",                     W218X_HOST_DATA(3),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA4",                     W218X_HOST_DATA(4),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA5",                     W218X_HOST_DATA(5),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA6",                     W218X_HOST_DATA(6),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA7",                     W218X_HOST_DATA(7),                 w218x_host_data_fields,                     ARRAY_SIZE(w218x_host_data_fields) },
    { "HOST_DATA_LAST",                 W218X_HOST_DATA_LAST,               w218x_host_data_last_fields,                ARRAY_SIZE(w218x_host_data_last_fields) },
    { "MMREG_23E4",                     W218X_MMREG_23E4,                   NULL,                                       0 },
    { "MMREG_23E8",                     W218X_MMREG_23E8,                   w218x_mmreg_23e8_fields,                    ARRAY_SIZE(w218x_mmreg_23e8_fields) },
    { "MMREG_23F0",                     W218X_MMREG_23F0,                   NULL,                                       0 },
    { "WAIT_UNTIL",                     W218X_WAIT_UNTIL,                   w218x_wait_until_fields,                    ARRAY_SIZE(w218x_wait_until_fields) },
    { "MMREG_2404",                     W218X_MMREG_2404,                   NULL,                                       0 },
    { "MMREG_2408",                     W218X_MMREG_2408,                   NULL,                                       0 },
    { "MMREG_240C",                     W218X_MMREG_240C,                   w218x_mmreg_240c_fields,                    ARRAY_SIZE(w218x_mmreg_240c_fields) },
    { "MMREG_2410",                     W218X_MMREG_2410,                   NULL,                                       0 },
    { "MMREG_24B0",                     W218X_MMREG_24B0,                   NULL,                                       0 },
    { "MMREG_24B4",                     W218X_MMREG_24B4,                   NULL,                                       0 },
};

const DebugRegs w218x_debug_regs = {
    .regs = w218x_regs,
    .count = ARRAY_SIZE(w218x_regs),
    .reg_size = 1,
    .addr_digits = 4,
};
