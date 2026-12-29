/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "internals.h"
#include "cpregs.h"
#include "helper.h"
#include "accel/tcg/cpu-loop.h"
#include "accel/tcg/cpu-ldst-common.h"
#include "jazelle.h"

#define JAZELLE_ID 0x64100004

#define JAZELLE_OS_CONTROL_USER_DISABLE     (1 << 0)
#define JAZELLE_OS_CONTROL_VALID            (1 << 1)
#define JAZELLE_OS_CONTROL_MASK             0x3

#define JAZELLE_MAIN_MASK                   0xBC000001
#define JAZELLE_ARRAY_MASK                  0x003FFFFF

#define JAZELLE_FIRST_ABSENT_REGISTER       5

static CPAccessResult jazelle_user_access(CPUARMState *env,
                                          const ARMCPRegInfo *_ri, bool _isread)
{
    bool is_disabled = env->jazelle.os_control &
                       JAZELLE_OS_CONTROL_USER_DISABLE;

    return arm_current_el(env) == 0 && is_disabled ? CP_ACCESS_UNDEFINED :
                                                     CP_ACCESS_OK;
}

static uint64_t jazelle_id_read(CPUARMState *_env, const ARMCPRegInfo *_ri)
{
    return JAZELLE_ID;
}

static void jazelle_id_write(CPUARMState *env, const ARMCPRegInfo *_ri,
                             uint64_t _value)
{
    memset(env->jazelle.config.opcodes, 0,
           sizeof(env->jazelle.config.opcodes));
    env->jazelle.config.opcodes_count = 0;
}

static void jazelle_os_control_write(CPUARMState *env, const ARMCPRegInfo *_ri,
                                     uint64_t value)
{
    env->jazelle.os_control = value & JAZELLE_OS_CONTROL_MASK;
}

static void jazelle_main_write(CPUARMState *env, const ARMCPRegInfo *_ri,
                               uint64_t value)
{
    env->jazelle.config.main = value & JAZELLE_MAIN_MASK;
}

static void jazelle_array_write(CPUARMState *env, const ARMCPRegInfo *_ri,
                                uint64_t value)
{
    env->jazelle.config.array = value & JAZELLE_ARRAY_MASK;
}

static uint64_t jazelle_opcode_read(CPUARMState *_env, const ARMCPRegInfo *_ri)
{
    return 0;
}

static void jazelle_opcode_write(CPUARMState *env, const ARMCPRegInfo *_ri,
                                 uint64_t value)
{
    ARMJazelleConfig *config = &env->jazelle.config;

    if (FIELD_EX32(value, JAZELLE_OPCODE, OPERATION) >=
        JAZELLE_OPERATIONS_COUNT) {
        return;
    }
    if (config->opcodes_count == ARRAY_SIZE(config->opcodes)) {
        return;
    }
    config->opcodes[config->opcodes_count++] = value;
}

static const ARMCPRegInfo arm_jazelle_reginfo[] = {
    { .name = "JIDR", .cp = 14, .opc1 = 7, .crn = 0, .crm = 0, .opc2 = 0,
      .access = PL0_RW, .accessfn = jazelle_user_access, .type = ARM_CP_NO_RAW,
      .readfn = jazelle_id_read, .writefn = jazelle_id_write },
    { .name = "JOSCR", .cp = 14, .opc1 = 7, .crn = 1, .crm = 0, .opc2 = 0,
      .access = PL1_RW, .writefn = jazelle_os_control_write,
      .fieldoffset = offsetof(CPUARMState, jazelle.os_control) },
    { .name = "JMCR", .cp = 14, .opc1 = 7, .crn = 2, .crm = 0, .opc2 = 0,
      .access = PL1_R | PL0_W, .accessfn = jazelle_user_access,
      .writefn = jazelle_main_write,
      .fieldoffset = offsetof(CPUARMState, jazelle.config.main) },
    { .name = "JPR", .cp = 14, .opc1 = 7, .crn = 3, .crm = 0, .opc2 = 0,
      .access = PL1_R | PL0_W, .accessfn = jazelle_user_access,
      .writefn = jazelle_array_write,
      .fieldoffset = offsetof(CPUARMState, jazelle.config.array) },
    { .name = "JCOTTR", .cp = 14, .opc1 = 7, .crn = 4, .crm = 0, .opc2 = 0,
      .access = PL1_R | PL0_W, .accessfn = jazelle_user_access,
      .type = ARM_CP_NO_RAW,
      .readfn = jazelle_opcode_read, .writefn = jazelle_opcode_write },
};

void define_arm_jazelle_regs(ARMCPU *cpu)
{
    define_arm_cp_regs(cpu, arm_jazelle_reginfo);
    for (int crn = JAZELLE_FIRST_ABSENT_REGISTER; crn < 16; crn++) {
        ARMCPRegInfo absent = {
            .name = "JAZELLE_ABSENT", .cp = 14, .opc1 = 7, .crn = crn,
            .crm = 0, .opc2 = 0, .access = PL0_RW, .type = ARM_CP_CONST,
        };

        define_one_arm_cp_reg(cpu, &absent);
    }
}

static void jazelle_set_state(CPUARMState *env, bool is_jazelle)
{
    env->uncached_cpsr = deposit32(env->uncached_cpsr, ctz32(CPSR_J), 1,
                                   is_jazelle);
    DP_TBFLAG_A32(env->hflags, JAZELLE, is_jazelle);
}

/* The CPU state must be complete: an abort is taken from it as it is. */
static uint32_t jazelle_load(CPUARMState *env, uint32_t address)
{
    CPUState *cs = env_cpu(env);
    MemOp memop = MO_UL | MO_ALIGN;

    memop |= EX_TBFLAG_ANY(env->hflags, BE_DATA) ? MO_BE : MO_LE;

    if (!EX_TBFLAG_ANY(env->hflags, ALIGN_MEM)) {
        memop |= MO_ALIGN_DOWN | MO_ALIGN_DOWN_ROR;
    }
    cs->neg.can_do_io = true;
    return cpu_ldl_mmu(env, address,
                       make_memop_idx(memop, arm_env_mmu_index(env)), 0);
}

static void jazelle_call_handler(CPUARMState *env, uint32_t offset)
{
    uint32_t table = env->regs[5] & R_JAZELLE_R5_HANDLERS_MASK;
    uint32_t handler = jazelle_load(env, table + offset);

    env->regs[14] = env->regs[15];
    env->regs[12] = handler;
    env->regs[15] = handler & ~1;
    env->thumb = handler & 1;
    jazelle_set_state(env, false);
}

void arm_jazelle_update_tb_config(CPUARMState *env)
{
    static uint32_t last_config_id;

    if (memcmp(&env->jazelle_tb_config, &env->jazelle.config,
               sizeof(env->jazelle_tb_config))) {
        env->jazelle_tb_config = env->jazelle.config;
        env->jazelle_tb_config_id = qatomic_add_fetch(&last_config_id, 1);
    }
}

/* Starts the bytecode at the PC; CPSR.J is set already. */
static void jazelle_enter(CPUARMState *env)
{
    if (!(env->jazelle.os_control & JAZELLE_OS_CONTROL_VALID)) {
        env->jazelle.os_control |= JAZELLE_OS_CONTROL_VALID;
        jazelle_call_handler(env, JAZELLE_HANDLER_INVALID_CONFIGURATION);
        return;
    }
    env->regs[4] = jazelle_load(env, env->regs[7]);
    arm_jazelle_update_tb_config(env);
}

void HELPER(bxj)(CPUARMState *env, uint32_t target)
{
    if (!(env->jazelle.config.main & R_JAZELLE_MAIN_ENABLE_MASK)) {
        env->regs[15] = target & ~1;
        env->thumb = target & 1;
        return;
    }
    env->regs[15] = env->regs[14];
    jazelle_set_state(env, true);
    jazelle_enter(env);
}

void arm_jazelle_return(CPUARMState *env)
{
    if (!(env->jazelle.config.main & R_JAZELLE_MAIN_ENABLE_MASK)) {
        jazelle_call_handler(env, JAZELLE_HANDLER_DISABLED);
        return;
    }
    jazelle_enter(env);
}

void HELPER(jazelle_call_handler)(CPUARMState *env, uint32_t offset)
{
    jazelle_call_handler(env, offset);
}

void arm_jazelle_operand_abort(CPUARMState *env)
{
    jazelle_call_handler(env, JAZELLE_HANDLER_OPERAND_ABORT);
    cpu_loop_exit(env_cpu(env));
}

/* Opcode FF aborts like a fetch but does not change the fault registers. */
void HELPER(jazelle_breakpoint)(CPUARMState *env)
{
    env->exception.fsr = A32_BANKED_CURRENT_REG_GET(env, ifsr);
    env->exception.vaddress = A32_BANKED_CURRENT_REG_GET(env, ifar);
    raise_exception(env, EXCP_PREFETCH_ABORT, syn_uncategorized(),
                    exception_target_el(env));
}
