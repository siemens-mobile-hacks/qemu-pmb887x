#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ebu_addrsel1__fields[] = {
    {"RGSZ",    EBU_ADDRSEL1__RGSZ,     EBU_ADDRSEL1__RGSZ_SHIFT,   NULL,   0},
    {"RGSAD",   EBU_ADDRSEL1__RGSAD,    EBU_ADDRSEL1__RGSAD_SHIFT,  NULL,   0},
};

static const DebugRegValue ebu_ebu_buscon0_btyp_values[] = {
    {"DEMUX_8BIT",  EBU_BUSCON0_BTYP_DEMUX_8BIT},
    {"DEMUX_16BIT", EBU_BUSCON0_BTYP_DEMUX_16BIT},
};

static const DebugRegField ebu_buscon0_fields[] = {
    {"MCTC",    EBU_BUSCON0_MCTC,   EBU_BUSCON0_MCTC_SHIFT,     NULL,                           0},
    {"RWDC",    EBU_BUSCON0_RWDC,   EBU_BUSCON0_RWDC_SHIFT,     NULL,                           0},
    {"MTTC",    EBU_BUSCON0_MTTC,   EBU_BUSCON0_MTTC_SHIFT,     NULL,                           0},
    {"BTYP",    EBU_BUSCON0_BTYP,   EBU_BUSCON0_BTYP_SHIFT,     ebu_ebu_buscon0_btyp_values,    ARRAY_SIZE(ebu_ebu_buscon0_btyp_values)},
    {"EWEN",    EBU_BUSCON0_EWEN,   EBU_BUSCON0_EWEN_SHIFT,     NULL,                           0},
    {"ALECTL",  EBU_BUSCON0_ALECTL, EBU_BUSCON0_ALECTL_SHIFT,   NULL,                           0},
    {"BUSACT",  EBU_BUSCON0_BUSACT, EBU_BUSCON0_BUSACT_SHIFT,   NULL,                           0},
    {"BSWC",    EBU_BUSCON0_BSWC,   EBU_BUSCON0_BSWC_SHIFT,     NULL,                           0},
    {"RDYEN",   EBU_BUSCON0_RDYEN,  EBU_BUSCON0_RDYEN_SHIFT,    NULL,                           0},
    {"CSREN",   EBU_BUSCON0_CSREN,  EBU_BUSCON0_CSREN_SHIFT,    NULL,                           0},
    {"CSWEN",   EBU_BUSCON0_CSWEN,  EBU_BUSCON0_CSWEN_SHIFT,    NULL,                           0},
};

static const DebugRegValue ebu_ebu_buscon1__btyp_values[] = {
    {"DEMUX_8BIT",  EBU_BUSCON1__BTYP_DEMUX_8BIT},
    {"DEMUX_16BIT", EBU_BUSCON1__BTYP_DEMUX_16BIT},
};

static const DebugRegField ebu_buscon1__fields[] = {
    {"MCTC",    EBU_BUSCON1__MCTC,      EBU_BUSCON1__MCTC_SHIFT,    NULL,                           0},
    {"RWDC",    EBU_BUSCON1__RWDC,      EBU_BUSCON1__RWDC_SHIFT,    NULL,                           0},
    {"MTTC",    EBU_BUSCON1__MTTC,      EBU_BUSCON1__MTTC_SHIFT,    NULL,                           0},
    {"BTYP",    EBU_BUSCON1__BTYP,      EBU_BUSCON1__BTYP_SHIFT,    ebu_ebu_buscon1__btyp_values,   ARRAY_SIZE(ebu_ebu_buscon1__btyp_values)},
    {"EWEN",    EBU_BUSCON1__EWEN,      EBU_BUSCON1__EWEN_SHIFT,    NULL,                           0},
    {"ALECTL",  EBU_BUSCON1__ALECTL,    EBU_BUSCON1__ALECTL_SHIFT,  NULL,                           0},
    {"BUSACT",  EBU_BUSCON1__BUSACT,    EBU_BUSCON1__BUSACT_SHIFT,  NULL,                           0},
    {"BSWC",    EBU_BUSCON1__BSWC,      EBU_BUSCON1__BSWC_SHIFT,    NULL,                           0},
    {"RDYEN",   EBU_BUSCON1__RDYEN,     EBU_BUSCON1__RDYEN_SHIFT,   NULL,                           0},
    {"CSREN",   EBU_BUSCON1__CSREN,     EBU_BUSCON1__CSREN_SHIFT,   NULL,                           0},
    {"CSWEN",   EBU_BUSCON1__CSWEN,     EBU_BUSCON1__CSWEN_SHIFT,   NULL,                           0},
};

static const DebugReg ebu_regs[] = {
    {"ADDRSEL1_0",  EBU_ADDRSEL1_0, ebu_addrsel1__fields,   ARRAY_SIZE(ebu_addrsel1__fields)},
    {"ADDRSEL1_1",  EBU_ADDRSEL1_1, ebu_addrsel1__fields,   ARRAY_SIZE(ebu_addrsel1__fields)},
    {"ADDRSEL1_2",  EBU_ADDRSEL1_2, ebu_addrsel1__fields,   ARRAY_SIZE(ebu_addrsel1__fields)},
    {"ADDRSEL1_3",  EBU_ADDRSEL1_3, ebu_addrsel1__fields,   ARRAY_SIZE(ebu_addrsel1__fields)},
    {"BUSCON0",     EBU_BUSCON0,    ebu_buscon0_fields,     ARRAY_SIZE(ebu_buscon0_fields)},
    {"BUSCON1_0",   EBU_BUSCON1_0,  ebu_buscon1__fields,    ARRAY_SIZE(ebu_buscon1__fields)},
    {"BUSCON1_1",   EBU_BUSCON1_1,  ebu_buscon1__fields,    ARRAY_SIZE(ebu_buscon1__fields)},
    {"BUSCON1_2",   EBU_BUSCON1_2,  ebu_buscon1__fields,    ARRAY_SIZE(ebu_buscon1__fields)},
    {"BUSCON1_3",   EBU_BUSCON1_3,  ebu_buscon1__fields,    ARRAY_SIZE(ebu_buscon1__fields)},
};

const DebugRegs c166_ebu_debug_regs = {
    .regs = ebu_regs,
    .count = ARRAY_SIZE(ebu_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
