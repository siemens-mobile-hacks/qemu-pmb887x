/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "accel/tcg/cpu-ldst.h"
#include "gdbstub/helpers.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"

#include "core-t1050/core-isa.h"
#include "overlay_tool.h"

/* The base instruction set of a later core; t1050_normalize_insn() rejects what this one does not have. */
#define xtensa_modules xtensa_modules_t1050
#include "core-dc233c/xtensa-modules.c.inc"

#define INSN_ILL 0x000000
#define INSN_DSYNC 0x002030
#define INSN_MOVI_0(t) (0x00A002 | ((t) << 4))
#define INSN_OR(r, s, t) (0x200000 | ((r) << 12) | ((s) << 8) | ((t) << 4))
#define INSN_XOR(r, s, t) (0x300000 | ((r) << 12) | ((s) << 8) | ((t) << 4))
#define INSN_RSR 0x030000
#define INSN_WSR 0x130000
#define INSN_OPCODE_MASK 0xFF000F

#define INSN_BREAK 0x004000
#define INSN_BREAK_MASK 0xFFF00F
#define INSN_BREAK_N 0xF02D
#define INSN_BREAK_N_MASK 0xF0FF

#define FIELD_T 0x0000F0
#define FIELD_S 0x000F00

/* One bit for every legal value of a field */
#define LEGAL_SI_LOOPS (BIT(8) | BIT(9) | BIT(10))
#define LEGAL_LSAI 0x3677
#define LEGAL_CACHE_DPFL_OP1 0x003D
#define LEGAL_CACHE_IPFL_OP1 0x000D
#define LEGAL_CACHE_T 0xD0FF
#define LEGAL_SYNC_T 0x110F
#define LEGAL_RFE_S 0x0035
#define LEGAL_TLB_R 0xF8F8
#define LEGAL_IMP_R 0x030F
#define LEGAL_RST3 0xCFF7

enum SpecialRegisterKind {
    SR_ABSENT,
    SR_READ_ONLY,
    SR_WRITE_ONLY,
    SR_PRESENT,
};

static const uint8_t t1050_special_registers[256] = {
    [LBEG] = SR_PRESENT,
    [LEND] = SR_PRESENT,
    [LCOUNT] = SR_PRESENT,
    [SAR] = SR_PRESENT,
    [WINDOW_BASE] = SR_PRESENT,
    [WINDOW_START] = SR_PRESENT,
    [IBREAKENABLE] = SR_PRESENT,
    [IBREAKA ... IBREAKA + 1] = SR_PRESENT,
    [DBREAKA ... DBREAKA + 1] = SR_PRESENT,
    [DBREAKC ... DBREAKC + 1] = SR_PRESENT,
    [CONFIGID0] = SR_READ_ONLY,
    [EPC1 ... EPC1 + 3] = SR_PRESENT,
    [DEPC] = SR_PRESENT,
    [EPS2 ... EPS2 + 2] = SR_PRESENT,
    [CONFIGID1] = SR_READ_ONLY,
    [EXCSAVE1 ... EXCSAVE1 + 3] = SR_PRESENT,
    [INTSET] = SR_PRESENT,
    [INTCLEAR] = SR_WRITE_ONLY,
    [INTENABLE] = SR_PRESENT,
    [PS] = SR_PRESENT,
    [EXCCAUSE] = SR_PRESENT,
    [DEBUGCAUSE] = SR_READ_ONLY,
    [CCOUNT] = SR_PRESENT,
    [PRID] = SR_READ_ONLY,
    [ICOUNT] = SR_PRESENT,
    [ICOUNTLEVEL] = SR_PRESENT,
    [EXCVADDR] = SR_PRESENT,
    [CCOMPARE ... CCOMPARE + 1] = SR_PRESENT,
};

static bool is_legal(uint32_t legal, uint32_t value) {
    return legal & BIT(value);
}

/* An absent register reads 0 and ignores writes. */
static uint32_t normalize_special_register(uint32_t code) {
    uint32_t t = extract32(code, 4, 4);
    uint32_t opcode = code & INSN_OPCODE_MASK;
    bool is_read = opcode == INSN_RSR;
    bool is_write = opcode == INSN_WSR;
    uint32_t operands = code & ~INSN_OPCODE_MASK;

    switch (t1050_special_registers[extract32(code, 8, 8)]) {
    case SR_ABSENT:
        return is_write ? INSN_OR(t, t, t) : INSN_MOVI_0(t);
    case SR_READ_ONLY:
        return is_write ? INSN_OR(t, t, t) : INSN_RSR | operands;
    case SR_WRITE_ONLY:
        return is_read ? INSN_MOVI_0(t) : INSN_WSR | operands;
    }
    return code;
}

static uint32_t normalize_st0(uint32_t code) {
    uint32_t t = extract32(code, 4, 4);
    uint32_t s = extract32(code, 8, 4);

    switch (extract32(code, 12, 4)) {
    case 0:
        /* ret and retw have no operand, jx and callx have one. */
        if (t >= 10 && t != 11)
            return code;
        return (t == 8 || t == 9) && s == 0 ? code : INSN_ILL;
    case 1:
    case 4:
    case 6:
        return code;
    case 2:
        return s == 0 && is_legal(LEGAL_SYNC_T, t) ? code : INSN_ILL;
    case 3:
        if (t == 0)
            return is_legal(LEGAL_RFE_S, s) ? code : INSN_ILL;
        return t == 1 ? code : INSN_ILL;
    case 5:
        if (s == 1)
            return INSN_DSYNC;
        return s == 0 ? code & ~FIELD_T : INSN_ILL;
    case 7:
        return code & ~FIELD_T;
    }
    return INSN_ILL;
}

static uint32_t normalize_st1(uint32_t code) {
    switch (extract32(code, 12, 4)) {
    case 0 ... 3:
        return code & ~FIELD_T;
    case 4:
        return code & ~(FIELD_T & ~BIT(4));
    case 8:
        return code & ~FIELD_S;
    case 14:
    case 15:
        return code;
    }
    return INSN_ILL;
}

static uint32_t normalize_tlb(uint32_t code) {
    uint32_t r = extract32(code, 12, 4);

    if (r == 4 || r == 12)
        return code & ~FIELD_T;
    return is_legal(LEGAL_TLB_R, r) ? code : INSN_ILL;
}

static uint32_t normalize_rst0(uint32_t code) {
    switch (extract32(code, 20, 4)) {
    case 0:
        return normalize_st0(code);
    case 4:
        return normalize_st1(code);
    case 5:
        return normalize_tlb(code);
    case 6:
        return extract32(code, 8, 4) <= 1 ? code : INSN_ILL;
    case 7:
        return INSN_ILL;
    }
    return code;
}

static uint32_t normalize_rst1(uint32_t code) {
    uint32_t t = extract32(code, 4, 4);
    uint32_t s = extract32(code, 8, 4);
    uint32_t r = extract32(code, 12, 4);

    switch (extract32(code, 20, 4)) {
    case 0:
        /* slli by 32 */
        return t == 0 ? INSN_XOR(r, s, s) : code;
    case 1 ... 4:
    case 8:
        return code;
    case 6:
        return normalize_special_register(code);
    case 9:
    case 11:
        return code & ~FIELD_S;
    case 10:
        return code & ~FIELD_T;
    case 15:
        return is_legal(LEGAL_IMP_R, r) ? code : INSN_ILL;
    }
    return INSN_ILL;
}

static uint32_t normalize_rst3(uint32_t code) {
    uint32_t op2 = extract32(code, 20, 4);

    if (op2 <= 1)
        return normalize_special_register(code);
    return is_legal(LEGAL_RST3, op2) ? code : INSN_ILL;
}

static uint32_t normalize_qrst(uint32_t code) {
    uint32_t op2 = extract32(code, 20, 4);

    switch (extract32(code, 16, 4)) {
    case 0:
        return normalize_rst0(code);
    case 1:
        return normalize_rst1(code);
    case 3:
        return normalize_rst3(code);
    case 4:
    case 5:
        return code;
    case 9:
        return op2 == 0 || op2 == 4 ? code : INSN_ILL;
    }
    return INSN_ILL;
}

static uint32_t normalize_lsai(uint32_t code) {
    uint32_t t = extract32(code, 4, 4);
    uint32_t r = extract32(code, 12, 4);
    uint32_t op1 = extract32(code, 16, 4);

    if (r != 7)
        return is_legal(LEGAL_LSAI, r) ? code : INSN_ILL;
    switch (t) {
    case 8:
        return is_legal(LEGAL_CACHE_DPFL_OP1, op1) ? code : INSN_ILL;
    case 13:
        return is_legal(LEGAL_CACHE_IPFL_OP1, op1) ? code : INSN_ILL;
    }
    return is_legal(LEGAL_CACHE_T, t) ? code : INSN_ILL;
}

static uint32_t normalize_st3(uint32_t code) {
    uint32_t s = extract32(code, 8, 4);

    if (extract32(code, 12, 4) == 0)
        return code;
    if (extract32(code, 12, 4) != 15)
        return INSN_ILL;
    switch (extract32(code, 4, 4)) {
    case 0:
    case 1:
        return s == 0 ? code : INSN_ILL;
    case 2:
        return code;
    case 3:
        return code & ~FIELD_S;
    }
    return INSN_ILL;
}

/*
 * Measured on a T1050: the core ignores fields that the ISA requires to be 0,
 * and special registers that do not exist cause no exception.
 */
static uint32_t t1050_normalize_insn(uint32_t code) {
    switch (extract32(code, 0, 4)) {
    case 0x0:
        return normalize_qrst(code);
    case 0x2:
        return normalize_lsai(code);
    case 0x4:
    case 0xE:
    case 0xF:
        return INSN_ILL;
    case 0x6:
        if (extract32(code, 4, 4) == 7 && !is_legal(LEGAL_SI_LOOPS, extract32(code, 12, 4)))
            return INSN_ILL;
        return code;
    case 0xD:
        return normalize_st3(code);
    }
    return code;
}

static void t1050_reset(CPUXtensaState *env) {
    static const uint8_t cleared[] = {
        LCOUNT, WINDOW_BASE, WINDOW_START, IBREAKENABLE, INTSET, INTENABLE, ICOUNT, DEBUGCAUSE,
    };

    for (int i = 0; i < ARRAY_SIZE(cleared); i++)
        env->sregs[cleared[i]] = 0;
    env->sregs[ICOUNTLEVEL] = 0xF;
}

static uint32_t fetch_byte(CPUXtensaState *env, uint32_t address) {
    return cpu_ldb_code_mmu(env, address, make_memop_idx(MO_UB, cpu_mmu_index(env_cpu(env), true)), 0);
}

/* The causes of one instruction add up, except for DBREAK. DBNUM is always 0. */
static uint32_t t1050_get_debug_cause(CPUXtensaState *env, uint32_t pc, uint32_t cause) {
    uint32_t insn;

    if (cause & DEBUGCAUSE_DB)
        return DEBUGCAUSE_DB;
    if (env->sregs[ICOUNT] == UINT32_MAX && xtensa_get_cintlevel(env) < env->sregs[ICOUNTLEVEL])
        cause |= DEBUGCAUSE_IC;
    for (unsigned i = 0; i < env->config->nibreak; i++) {
        if ((env->sregs[IBREAKENABLE] & BIT(i)) && env->sregs[IBREAKA + i] == pc)
            cause |= DEBUGCAUSE_IB;
    }

    insn = fetch_byte(env, pc) | (fetch_byte(env, pc + 1) << 8);
    if ((insn & INSN_BREAK_N_MASK) == INSN_BREAK_N)
        return cause | DEBUGCAUSE_BN;
    if ((insn & INSN_BREAK_MASK) == INSN_BREAK && fetch_byte(env, pc + 2) == 0)
        cause |= DEBUGCAUSE_BI;
    return cause;
}

static const XtensaOpcodeTranslators *t1050_opcode_translators[] = {
    &xtensa_t1050_opcodes,
    &xtensa_core_opcodes,
    NULL
};

static XtensaConfig t1050 __attribute__((unused)) = {
    .name = "t1050",
    .gdb_regmap = {
        .reg = {
            XTREG_END
        }
    },
    .isa_internal = &xtensa_modules,
    .opcode_translators = t1050_opcode_translators,
    .translate_insn = xtensa_t1050_translate_insn,
    .normalize_insn = t1050_normalize_insn,
    .reset = t1050_reset,
    .get_debug_cause = t1050_get_debug_cause,
    .taken_branch_cycles = 3,
    .dbreak_matches_access_start = true,
    .reserved_region_attributes = 1 << 5,
    .clock_freq_khz = 10000,
    DEFAULT_SECTIONS
};

REGISTER_CORE(t1050)
