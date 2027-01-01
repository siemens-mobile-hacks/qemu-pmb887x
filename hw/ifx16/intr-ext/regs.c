#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField intr_ext_mcd_bbs_fields[] = {
    {"BS_MCU",          INTR_EXT_MCD_BBS_BS_MCU,        INTR_EXT_MCD_BBS_BS_MCU_SHIFT,          NULL,   0},
    {"BS_DSP",          INTR_EXT_MCD_BBS_BS_DSP,        INTR_EXT_MCD_BBS_BS_DSP_SHIFT,          NULL,   0},
    {"BS_DSPEN",        INTR_EXT_MCD_BBS_BS_DSPEN,      INTR_EXT_MCD_BBS_BS_DSPEN_SHIFT,        NULL,   0},
    {"BT_MCU",          INTR_EXT_MCD_BBS_BT_MCU,        INTR_EXT_MCD_BBS_BT_MCU_SHIFT,          NULL,   0},
    {"BT_DSP",          INTR_EXT_MCD_BBS_BT_DSP,        INTR_EXT_MCD_BBS_BT_DSP_SHIFT,          NULL,   0},
    {"BT_DSPEN",        INTR_EXT_MCD_BBS_BT_DSPEN,      INTR_EXT_MCD_BBS_BT_DSPEN_SHIFT,        NULL,   0},
    {"BS_PIN0",         INTR_EXT_MCD_BBS_BS_PIN0,       INTR_EXT_MCD_BBS_BS_PIN0_SHIFT,         NULL,   0},
    {"BS_PIN1",         INTR_EXT_MCD_BBS_BS_PIN1,       INTR_EXT_MCD_BBS_BS_PIN1_SHIFT,         NULL,   0},
    {"BT_PIN1",         INTR_EXT_MCD_BBS_BT_PIN1,       INTR_EXT_MCD_BBS_BT_PIN1_SHIFT,         NULL,   0},
    {"TRIG_IN_LATCH",   INTR_EXT_MCD_BBS_TRIG_IN_LATCH, INTR_EXT_MCD_BBS_TRIG_IN_LATCH_SHIFT,   NULL,   0},
    {"BSS_MCU",         INTR_EXT_MCD_BBS_BSS_MCU,       INTR_EXT_MCD_BBS_BSS_MCU_SHIFT,         NULL,   0},
    {"BSS_DSP",         INTR_EXT_MCD_BBS_BSS_DSP,       INTR_EXT_MCD_BBS_BSS_DSP_SHIFT,         NULL,   0},
    {"BBS0",            INTR_EXT_MCD_BBS_BBS0,          INTR_EXT_MCD_BBS_BBS0_SHIFT,            NULL,   0},
    {"BBS1",            INTR_EXT_MCD_BBS_BBS1,          INTR_EXT_MCD_BBS_BBS1_SHIFT,            NULL,   0},
};

static const DebugRegField intr_ext_mcu_dsp_int_ack_fields[] = {
    {"MCU_TO_DSP_IRQ",  INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_IRQ,    INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_IRQ_SHIFT,  NULL,   0},
    {"MCU_TO_DSP_ACK",  INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_ACK,    INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_ACK_SHIFT,  NULL,   0},
    {"DSP_TO_MCU_ACK",  INTR_EXT_MCU_DSP_INT_ACK_DSP_TO_MCU_ACK,    INTR_EXT_MCU_DSP_INT_ACK_DSP_TO_MCU_ACK_SHIFT,  NULL,   0},
};

static const DebugReg intr_ext_regs[] = {
    {"MCD_BBS",         INTR_EXT_MCD_BBS,           intr_ext_mcd_bbs_fields,            ARRAY_SIZE(intr_ext_mcd_bbs_fields)},
    {"MCU_DSP_INT_ACK", INTR_EXT_MCU_DSP_INT_ACK,   intr_ext_mcu_dsp_int_ack_fields,    ARRAY_SIZE(intr_ext_mcu_dsp_int_ack_fields)},
};

const DebugRegs c166_intr_ext_debug_regs = {
    .regs = intr_ext_regs,
    .count = ARRAY_SIZE(intr_ext_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
