#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue nand_nand_flash_cmd_op_cmd_values[] = {
    {"SOFT_RESET",      NAND_FLASH_CMD_OP_CMD_SOFT_RESET},
    {"PAGE_READ",       NAND_FLASH_CMD_OP_CMD_PAGE_READ},
    {"FLAG_READ",       NAND_FLASH_CMD_OP_CMD_FLAG_READ},
    {"PAGE_WRITE",      NAND_FLASH_CMD_OP_CMD_PAGE_WRITE},
    {"BLOCK_ERASE",     NAND_FLASH_CMD_OP_CMD_BLOCK_ERASE},
    {"ID_FETCH",        NAND_FLASH_CMD_OP_CMD_ID_FETCH},
    {"STATUS_CHECK",    NAND_FLASH_CMD_OP_CMD_STATUS_CHECK},
    {"FLASH_RESET",     NAND_FLASH_CMD_OP_CMD_FLASH_RESET},
};

static const DebugRegField nand_flash_cmd_fields[] = {
    {"OP_CMD",  NAND_FLASH_CMD_OP_CMD,  NAND_FLASH_CMD_OP_CMD_SHIFT,    nand_nand_flash_cmd_op_cmd_values,  ARRAY_SIZE(nand_nand_flash_cmd_op_cmd_values)},
};

static const DebugRegField nand_flash_addr_fields[] = {
    {"BYTE",    NAND_FLASH_ADDR_BYTE,   NAND_FLASH_ADDR_BYTE_SHIFT, NULL,   0},
    {"PAGE",    NAND_FLASH_ADDR_PAGE,   NAND_FLASH_ADDR_PAGE_SHIFT, NULL,   0},
};

static const DebugRegField nand_flash_status_fields[] = {
    {"OP_FAILURE",  NAND_FLASH_STATUS_OP_FAILURE,   NAND_FLASH_STATUS_OP_FAILURE_SHIFT, NULL,   0},
    {"BUSY",        NAND_FLASH_STATUS_BUSY,         NAND_FLASH_STATUS_BUSY_SHIFT,       NULL,   0},
    {"UNK3",        NAND_FLASH_STATUS_UNK3,         NAND_FLASH_STATUS_UNK3_SHIFT,       NULL,   0},
    {"UNK7",        NAND_FLASH_STATUS_UNK7,         NAND_FLASH_STATUS_UNK7_SHIFT,       NULL,   0},
    {"DEVICE_ID",   NAND_FLASH_STATUS_DEVICE_ID,    NAND_FLASH_STATUS_DEVICE_ID_SHIFT,  NULL,   0},
    {"MAKER_ID",    NAND_FLASH_STATUS_MAKER_ID,     NAND_FLASH_STATUS_MAKER_ID_SHIFT,   NULL,   0},
};

static const DebugRegField nand_flash_cfg_fields[] = {
    {"ECC_DISABLED",    NAND_FLASH_CFG_ECC_DISABLED,    NAND_FLASH_CFG_ECC_DISABLED_SHIFT,      NULL,   0},
    {"WAIT_STATE_SEL",  NAND_FLASH_CFG_WAIT_STATE_SEL,  NAND_FLASH_CFG_WAIT_STATE_SEL_SHIFT,    NULL,   0},
};

static const DebugReg nand_regs[] = {
    {"FLASH_CMD",       NAND_FLASH_CMD,     nand_flash_cmd_fields,      ARRAY_SIZE(nand_flash_cmd_fields)},
    {"FLASH_ADDR",      NAND_FLASH_ADDR,    nand_flash_addr_fields,     ARRAY_SIZE(nand_flash_addr_fields)},
    {"FLASH_STATUS",    NAND_FLASH_STATUS,  nand_flash_status_fields,   ARRAY_SIZE(nand_flash_status_fields)},
    {"FLASH_CFG",       NAND_FLASH_CFG,     nand_flash_cfg_fields,      ARRAY_SIZE(nand_flash_cfg_fields)},
    {"FLAG_DATA",       NAND_FLAG_DATA,     NULL,                       0},
};

static const DebugRegion nand_regions[] = {
    {"BUFFER",  NAND_BUFFER_BASE,   0x210},
};

const DebugRegs qcom_nand_debug_regs = {
    .regs = nand_regs,
    .count = ARRAY_SIZE(nand_regs),
    .regions = nand_regions,
    .regions_count = ARRAY_SIZE(nand_regions),
    .reg_size = 4,
    .addr_digits = 8,
};
