/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/gdbstub.h"
#include "gdbstub/helpers.h"

#define GDB_REG_PC 16
#define GDB_CORE_CSFR_BASE 17

static const uint16_t core_csfrs[] = {
    C166_PSW, C166_DPP0, C166_DPP1, C166_DPP2, C166_DPP3, C166_CSP, C166_MDH, C166_MDL,
    C166_CP, C166_SP, C166_STKOV, C166_STKUN, C166_MDC, C166_TFR, C166_ZEROS, C166_ONES,
};

static const uint16_t system_csfrs[] = { C166_SYSCON };

static const uint16_t super10_csfrs[] = {
    C166_CPUCON1, C166_CPUCON2, C166_MAL, C166_MAH, C166_IDX0, C166_IDX1, C166_MRW,
    C166_MCW, C166_MSW, C166_QX0, C166_QX1, C166_QR0, C166_QR1,
};

/* The debugger must not disturb the state that software sees. */
static uint32_t read_csfr(CPUC166State *env, uint32_t addr) {
    return addr == C166_MDL ? env->mdl : c166_read_csfr(env, addr);
}

static void write_csfr(CPUC166State *env, uint32_t addr, uint32_t value) {
    bool is_config_locked = env->is_config_locked;

    switch (addr) {
        case C166_CSP:
            env->pc = c166_make_pc(value, env->pc);
            env->csp = env->pc >> 16;
            break;
        case C166_MDH:
            env->mdh = value;
            break;
        case C166_MDL:
            env->mdl = value;
            break;
        default:
            c166_commit_pending_psw(env);
            env->is_config_locked = false;
            c166_write_csfr(env, addr, value);
            env->is_config_locked = is_config_locked;
            break;
    }
}

int c166_cpu_gdb_read_register(CPUState *cs, GByteArray *buf, int n) {
    CPUC166State *env = cpu_env(cs);

    if (n < C166_GPR_COUNT)
        return gdb_get_reg16(buf, lduw_le_p(env->gpr + n * 2));
    if (n == GDB_REG_PC)
        return gdb_get_reg32(buf, env->pc);
    if (n - GDB_CORE_CSFR_BASE < ARRAY_SIZE(core_csfrs))
        return gdb_get_reg16(buf, read_csfr(env, core_csfrs[n - GDB_CORE_CSFR_BASE]));
    return 0;
}

int c166_cpu_gdb_write_register(CPUState *cs, uint8_t *buf, int n) {
    CPUC166State *env = cpu_env(cs);

    if (n < C166_GPR_COUNT) {
        stw_le_p(env->gpr + n * 2, lduw_le_p(buf));
        return 2;
    }
    if (n == GDB_REG_PC) {
        cpu_set_pc(cs, ldl_le_p(buf));
        return 4;
    }
    if (n - GDB_CORE_CSFR_BASE < ARRAY_SIZE(core_csfrs)) {
        write_csfr(env, core_csfrs[n - GDB_CORE_CSFR_BASE], lduw_le_p(buf));
        return 2;
    }
    return 0;
}

static int read_system_register(CPUState *cs, GByteArray *buf, int n) {
    return gdb_get_reg16(buf, read_csfr(cpu_env(cs), system_csfrs[n]));
}

static int write_system_register(CPUState *cs, uint8_t *buf, int n) {
    write_csfr(cpu_env(cs), system_csfrs[n], lduw_le_p(buf));
    return 2;
}

static int read_super10_register(CPUState *cs, GByteArray *buf, int n) {
    return gdb_get_reg16(buf, read_csfr(cpu_env(cs), super10_csfrs[n]));
}

static int write_super10_register(CPUState *cs, uint8_t *buf, int n) {
    write_csfr(cpu_env(cs), super10_csfrs[n], lduw_le_p(buf));
    return 2;
}

void c166_cpu_register_gdb_regs(C166CPU *cpu) {
    CPUState *cs = CPU(cpu);

    if (cpu->env.model->has_mac) {
        const GDBFeature *feature = gdb_find_static_feature("c166-super10.xml");
        gdb_register_coprocessor(cs, read_super10_register, write_super10_register, feature);
    } else {
        const GDBFeature *feature = gdb_find_static_feature("c166-system.xml");
        gdb_register_coprocessor(cs, read_system_register, write_system_register, feature);
    }
}
