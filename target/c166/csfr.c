/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"

/* The registers hide the plain storage at their addresses. */
#define CSFR_PRIORITY 2
#define SYSCON_WRITE_MASK 0xFE46
#define SYSCON_WRCFG 0x0080
#define CPUCON1_WRITE_MASK 0x007F
#define CPUCON2_WRITE_MASK 0xFFFB
#define TFR_MASK 0xF08F
#define PSW_WRITE_MASK 0xFC5F
#define PSW_MAC_WRITE_MASK 0xFFDF
#define PSW_CONTROL_MASK (C166_PSW_MULIP | C166_PSW_USR0 | C166_PSW_HLDEN | C166_PSW_IEN | C166_PSW_ILVL)
#define PSW_MAC_CONTROL_MASK (PSW_CONTROL_MASK | C166_PSW_USR1 | C166_PSW_BANK)

typedef struct C166Csfr C166Csfr;

/* On which cores a register exists. */
enum C166CsfrScope {
    CSFR_ALL,
    CSFR_WITHOUT_MAC,
    CSFR_WITH_MAC,
    CSFR_WITH_CPUID,
};

struct C166Csfr {
    uint16_t reg;
    enum C166CsfrScope scope;
};

typedef struct C166CsfrMmio {
    CPUC166State *env;
    uint32_t reg;
} C166CsfrMmio;

static const C166Csfr csfr_table[] = {
    { C166_CPUID, CSFR_WITH_CPUID },
    { C166_QX0, CSFR_WITH_MAC },
    { C166_QX1, CSFR_WITH_MAC },
    { C166_QR0, CSFR_WITH_MAC },
    { C166_QR1, CSFR_WITH_MAC },
    { C166_DPP0, CSFR_ALL },
    { C166_DPP1, CSFR_ALL },
    { C166_DPP2, CSFR_ALL },
    { C166_DPP3, CSFR_ALL },
    { C166_CSP, CSFR_ALL },
    { C166_MDH, CSFR_ALL },
    { C166_MDL, CSFR_ALL },
    { C166_CP, CSFR_ALL },
    { C166_SP, CSFR_ALL },
    { C166_STKOV, CSFR_ALL },
    { C166_STKUN, CSFR_ALL },
    { C166_CPUCON1, CSFR_WITH_MAC },
    { C166_CPUCON2, CSFR_WITH_MAC },
    { C166_MAL, CSFR_WITH_MAC },
    { C166_MAH, CSFR_WITH_MAC },
    { C166_IDX0, CSFR_WITH_MAC },
    { C166_IDX1, CSFR_WITH_MAC },
    { C166_MDC, CSFR_ALL },
    { C166_PSW, CSFR_ALL },
    { C166_SYSCON, CSFR_WITHOUT_MAC },
    { C166_ZEROS, CSFR_ALL },
    { C166_ONES, CSFR_ALL },
    { C166_TFR, CSFR_ALL },
    { C166_MRW, CSFR_WITH_MAC },
    { C166_MCW, CSFR_WITH_MAC },
    { C166_MSW, CSFR_WITH_MAC },
};

static bool csfr_exists(const C166Csfr *csfr, const C166Model *model) {
    switch (csfr->scope) {
        case CSFR_WITHOUT_MAC:
            return !model->has_mac;
        case CSFR_WITH_MAC:
            return model->has_mac;
        case CSFR_WITH_CPUID:
            return model->cpuid;
        case CSFR_ALL:
            break;
    }
    return true;
}

bool c166_has_csfr(const C166Model *model, uint32_t reg) {
    for (int i = 0; i < ARRAY_SIZE(csfr_table); i++) {
        if (csfr_table[i].reg == reg)
            return csfr_exists(&csfr_table[i], model);
    }
    return false;
}

uint32_t c166_get_psw(const CPUC166State *env) {
    if (env->is_psw_pending)
        return env->pending_psw;

    uint32_t psw = env->psw_control;

    psw |= extract32(env->cc_n, 15, 1) << C166_PSW_N_SHIFT;
    psw |= env->cc_c << C166_PSW_C_SHIFT;
    psw |= extract32(env->cc_v, 15, 1) << C166_PSW_V_SHIFT;
    if (env->cc_z == 0)
        psw |= C166_PSW_Z;
    if (env->cc_e == 0)
        psw |= C166_PSW_E;
    return psw;
}

void c166_set_psw_flags(CPUC166State *env, uint32_t value) {
    env->cc_n = extract32(value, C166_PSW_N_SHIFT, 1) << 15;
    env->cc_c = extract32(value, C166_PSW_C_SHIFT, 1);
    env->cc_v = extract32(value, C166_PSW_V_SHIFT, 1) << 15;
    env->cc_z = !(value & C166_PSW_Z);
    env->cc_e = !(value & C166_PSW_E);
}

void c166_set_psw(CPUC166State *env, uint32_t value) {
    uint32_t control = value & (env->model->has_mac ? PSW_MAC_CONTROL_MASK : PSW_CONTROL_MASK);
    bool is_bank_changed = (env->psw_control ^ control) & C166_PSW_BANK;

    env->psw_control = control;
    c166_set_psw_flags(env, value);
    if (is_bank_changed)
        c166_cpu_select_bank(env);
}

static uint32_t make_written_psw(const CPUC166State *env, uint32_t value) {
    uint32_t mask = env->model->has_mac ? PSW_MAC_WRITE_MASK : PSW_WRITE_MASK;

    if (env->model->has_writable_mulip)
        return value & (mask | C166_PSW_MULIP);
    return (value & mask) | (env->psw_control & C166_PSW_MULIP);
}

void c166_commit_pending_psw(CPUC166State *env) {
    if (env->is_psw_pending) {
        env->is_psw_pending = false;
        c166_write_psw(env, env->pending_psw);
    }
}

/* CP values below the internal RAM select the bank in its upper part. */
void c166_set_cp(CPUC166State *env, uint32_t value) {
    env->cp = (value & 0x0FFE) | 0xF000;
    if (!(env->cp & 0x0E00))
        env->cp |= 0x0C00;
    c166_cpu_select_bank(env);
}

void c166_write_cp(CPUC166State *env, uint32_t value) {
    if (env->model->delays_pointers) {
        env->old_cp = env->cp;
        env->old_gpr = env->gpr;
        env->block_flags &= ~C166_TB_OLD_BANK_READS;
        env->block_flags |= C166_TB_OLD_BANK;
    }
    c166_set_cp(env, value);
}

/* The physical stack repeats in a window of the internal RAM below 0xFC00. */
void c166_update_stack_window(CPUC166State *env) {
    switch (env->syscon & C166_SYSCON_STKSZ) {
        case C166_SYSCON_STKSZ_WORDS256:
            env->stack_mask = 0x1FF;
            break;
        case C166_SYSCON_STKSZ_WORDS128:
            env->stack_mask = 0xFF;
            break;
        case C166_SYSCON_STKSZ_WORDS64:
            env->stack_mask = 0x7F;
            break;
        case C166_SYSCON_STKSZ_WORDS32:
            env->stack_mask = 0x3F;
            break;
        case C166_SYSCON_STKSZ_WORDS512:
            env->stack_mask = 0x3FF;
            break;
        default:
            env->stack_mask = 0xFFFF;
            env->stack_base = 0;
            return;
    }
    env->stack_base = 0xFBFF & ~env->stack_mask;
}

void c166_update_rom_location(CPUC166State *env) {
    C166CPU *cpu = env_archcpu(env);

    qemu_set_irq(cpu->rom_enable, !!(env->syscon & C166_SYSCON_ROMEN));
    qemu_set_irq(cpu->rom_segment, !!(env->syscon & C166_SYSCON_ROMS1));
    qemu_set_irq(cpu->segmentation_disable, !!(env->syscon & C166_SYSCON_SGTDIS));
}

static void set_segmentation(CPUC166State *env, bool is_enabled) {
    bool was_enabled = !(env->block_flags & C166_TB_UNSEGMENTED);

    if (is_enabled == was_enabled)
        return;
    env->block_flags ^= C166_TB_UNSEGMENTED;
    /* The chained blocks belong to the old mode. */
    cpu_exit(env_cpu(env));
}

static void write_syscon(CPUC166State *env, uint32_t value) {
    if (env->is_config_locked)
        return;
    env->syscon = (value & SYSCON_WRITE_MASK) | SYSCON_WRCFG;
    set_segmentation(env, !(env->syscon & C166_SYSCON_SGTDIS));
    c166_update_stack_window(env);
    c166_update_rom_location(env);
}

static void write_cpucon1(CPUC166State *env, uint32_t value) {
    if (env->is_config_locked)
        return;
    env->cpucon1 = value & CPUCON1_WRITE_MASK;
    set_segmentation(env, !(env->cpucon1 & C166_CPUCON1_SGTDIS));
}

static void write_cpucon2(CPUC166State *env, uint32_t value) {
    if (!env->is_config_locked)
        env->cpucon2 = value & CPUCON2_WRITE_MASK;
}

uint32_t c166_read_csfr(CPUC166State *env, uint32_t reg) {
    switch (reg) {
        case C166_CPUID:
            return env->model->cpuid;
        case C166_DPP0:
        case C166_DPP1:
        case C166_DPP2:
        case C166_DPP3:
            return env->dpp_base[(reg - C166_DPP0) / 2] >> 14;
        case C166_CSP:
            return env->csp;
        case C166_MDH:
            return env->mdh;
        case C166_MDL:
            env->mdc &= ~C166_MDC_MDRIU;
            return env->mdl;
        case C166_CP:
            return env->cp;
        case C166_SP:
            return env->sp;
        case C166_STKOV:
            return env->stkov;
        case C166_STKUN:
            return env->stkun;
        case C166_CPUCON1:
            return env->cpucon1;
        case C166_CPUCON2:
            return env->cpucon2;
        case C166_MDC:
            return env->mdc;
        case C166_PSW:
            return c166_get_psw(env);
        case C166_SYSCON:
            return env->syscon;
        case C166_ZEROS:
            return 0;
        case C166_ONES:
            return 0xFFFF;
        case C166_TFR:
            return env->tfr;
    }
    return c166_mac_read(env, reg);
}

void c166_write_csfr(CPUC166State *env, uint32_t reg, uint32_t value) {
    switch (reg) {
        case C166_DPP0:
        case C166_DPP1:
        case C166_DPP2:
        case C166_DPP3:
            env->dpp_base[(reg - C166_DPP0) / 2] = (value & C166_DPP_PN) << 14;
            break;
        case C166_CSP:
            env->csp = value & 0xFF;
            break;
        case C166_CPUID:
        case C166_ZEROS:
        case C166_ONES:
            break;
        case C166_MDH:
            env->mdh = value;
            env->mdc |= C166_MDC_MDRIU;
            break;
        case C166_MDL:
            env->mdl = value;
            env->mdc |= C166_MDC_MDRIU;
            break;
        case C166_CP:
            c166_write_cp(env, value);
            break;
        case C166_SP:
            env->sp = c166_make_stack_pointer(value);
            break;
        case C166_STKOV:
            env->stkov = c166_make_stack_pointer(value);
            break;
        case C166_STKUN:
            env->stkun = c166_make_stack_pointer(value);
            break;
        case C166_CPUCON1:
            write_cpucon1(env, value);
            break;
        case C166_CPUCON2:
            write_cpucon2(env, value);
            break;
        case C166_MDC:
            env->mdc = value & 0xFF;
            break;
        case C166_PSW:
            c166_write_psw(env, make_written_psw(env, value));
            break;
        case C166_SYSCON:
            write_syscon(env, value);
            break;
        case C166_TFR:
            c166_request_traps(env, value & TFR_MASK);
            break;
        default:
            c166_mac_write(env, reg, value);
            break;
    }
}

static uint64_t csfr_mmio_read(void *opaque, hwaddr offset, unsigned size) {
    C166CsfrMmio *mmio = opaque;
    uint32_t value = c166_read_csfr(mmio->env, mmio->reg);

    return extract32(value, offset * 8, size * 8);
}

/* The flags of the writing instruction follow the memory access, so PSW has to wait. */
static void postpone_psw_write(CPUC166State *env, uint32_t value) {
    env->pending_psw = make_written_psw(env, value);
    env->is_psw_pending = true;
    cpu_interrupt(env_cpu(env), CPU_INTERRUPT_HARD);
}

static void csfr_mmio_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    C166CsfrMmio *mmio = opaque;
    CPUC166State *env = mmio->env;

    value <<= offset * 8;
    if (mmio->reg == C166_PSW) {
        postpone_psw_write(env, value);
        return;
    }
    if (size == 1 && !env->model->clears_sfr_byte)
        value |= c166_read_csfr(env, mmio->reg) & (0xFF00 >> (offset * 8));
    c166_write_csfr(env, mmio->reg, value);
}

static const MemoryRegionOps csfr_mmio_ops = {
    .read = csfr_mmio_read,
    .write = csfr_mmio_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid.min_access_size = 1,
    .valid.max_access_size = 2,
    .impl.min_access_size = 1,
    .impl.max_access_size = 2,
};

static char *csfr_region_name(uint32_t addr) {
    if (addr < C166_SFR_BASE)
        return g_strdup_printf("c166-core.esfr%02x", (addr - C166_ESFR_BASE) / 2);
    return g_strdup_printf("c166-core.sfr%02x", (addr - C166_SFR_BASE) / 2);
}

void c166_cpu_init_csfr(C166CPU *cpu) {
    C166CsfrMmio *mmio = g_new0(C166CsfrMmio, ARRAY_SIZE(csfr_table));

    cpu->csfr = g_new0(MemoryRegion, ARRAY_SIZE(csfr_table));
    for (int i = 0; i < ARRAY_SIZE(csfr_table); i++) {
        if (!csfr_exists(&csfr_table[i], cpu->env.model))
            continue;

        uint32_t reg = csfr_table[i].reg;
        uint32_t addr = C166_ESFR_BASE + reg;
        g_autofree char *name = csfr_region_name(addr);
        mmio[i] = (C166CsfrMmio) { &cpu->env, reg };
        memory_region_init_io(&cpu->csfr[i], OBJECT(cpu), &csfr_mmio_ops, &mmio[i], name, 2);
        debug_channel_attach_mr(&cpu->dbg, &cpu->csfr[i], reg);
        memory_region_add_subregion_overlap(&cpu->internal, addr, &cpu->csfr[i], CSFR_PRIORITY);
    }
}
