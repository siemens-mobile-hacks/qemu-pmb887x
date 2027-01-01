#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField i2c_id_fields[] = {
    {"REV",     MOD16_ID_REV,       MOD16_ID_REV_SHIFT,     NULL,   0},
    {"NUMBER",  MOD16_ID_NUMBER,    MOD16_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegField i2c_con_fields[] = {
    {"DONE_IE",     I2C_CON_DONE_IE,    I2C_CON_DONE_IE_SHIFT,  NULL,   0},
    {"RXRDY_IE",    I2C_CON_RXRDY_IE,   I2C_CON_RXRDY_IE_SHIFT, NULL,   0},
    {"ERROR_IE",    I2C_CON_ERROR_IE,   I2C_CON_ERROR_IE_SHIFT, NULL,   0},
    {"UNK3",        I2C_CON_UNK3,       I2C_CON_UNK3_SHIFT,     NULL,   0},
    {"SERIAL",      I2C_CON_SERIAL,     I2C_CON_SERIAL_SHIFT,   NULL,   0},
    {"SHIFT_UP",    I2C_CON_SHIFT_UP,   I2C_CON_SHIFT_UP_SHIFT, NULL,   0},
    {"UNK6",        I2C_CON_UNK6,       I2C_CON_UNK6_SHIFT,     NULL,   0},
    {"RESET",       I2C_CON_RESET,      I2C_CON_RESET_SHIFT,    NULL,   0},
    {"BITS",        I2C_CON_BITS,       I2C_CON_BITS_SHIFT,     NULL,   0},
    {"UNK12",       I2C_CON_UNK12,      I2C_CON_UNK12_SHIFT,    NULL,   0},
};

static const DebugRegField i2c_stat_fields[] = {
    {"BUSY",    I2C_STAT_BUSY,  I2C_STAT_BUSY_SHIFT,    NULL,   0},
    {"DONE",    I2C_STAT_DONE,  I2C_STAT_DONE_SHIFT,    NULL,   0},
    {"RXRDY",   I2C_STAT_RXRDY, I2C_STAT_RXRDY_SHIFT,   NULL,   0},
    {"ERROR",   I2C_STAT_ERROR, I2C_STAT_ERROR_SHIFT,   NULL,   0},
};

static const DebugRegField i2c_len_fields[] = {
    {"LEN", I2C_LEN_LEN,    I2C_LEN_LEN_SHIFT,  NULL,   0},
};

static const DebugRegField i2c_rxb_fields[] = {
    {"RX",  I2C_RXB_RX, I2C_RXB_RX_SHIFT,   NULL,   0},
};

static const DebugRegField i2c_div_fields[] = {
    {"DIV", I2C_DIV_DIV,    I2C_DIV_DIV_SHIFT,  NULL,   0},
};

static const DebugReg i2c_regs[] = {
    {"ID",      I2C_ID,     i2c_id_fields,      ARRAY_SIZE(i2c_id_fields)},
    {"CON",     I2C_CON,    i2c_con_fields,     ARRAY_SIZE(i2c_con_fields)},
    {"STAT",    I2C_STAT,   i2c_stat_fields,    ARRAY_SIZE(i2c_stat_fields)},
    {"LEN",     I2C_LEN,    i2c_len_fields,     ARRAY_SIZE(i2c_len_fields)},
    {"RXB",     I2C_RXB,    i2c_rxb_fields,     ARRAY_SIZE(i2c_rxb_fields)},
    {"DIV",     I2C_DIV,    i2c_div_fields,     ARRAY_SIZE(i2c_div_fields)},
};

static const DebugRegion i2c_regions[] = {
    {"TXBUF",   I2C_TXBUF_BASE, 0x80},
};

const DebugRegs c166_i2c_debug_regs = {
    .regs = i2c_regs,
    .count = ARRAY_SIZE(i2c_regs),
    .regions = i2c_regions,
    .regions_count = ARRAY_SIZE(i2c_regions),
    .reg_size = 2,
    .addr_digits = 8,
};
