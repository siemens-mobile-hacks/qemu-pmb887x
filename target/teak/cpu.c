/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#ifdef CONFIG_TCG_WASM64
#include "qemu/w64-low.h"
#endif
#include "qemu/qemu-print.h"
#include "accel/tcg/cpu-ops.h"
#include "accel/tcg/nested-cpu.h"
#include "exec/cpu-common.h"
#include "exec/cpu-interrupt.h"
#include "exec/cputlb.h"
#include "exec/page-protection.h"
#include "exec/target_page.h"
#include "exec/translation-block.h"
#include "hw/core/qdev.h"
#include "hw/core/sysemu-cpu-ops.h"
#include "system/address-spaces.h"

#include "target/teak/cpu.h"
#include "target/teak/internal.h"

#define TEAK_RESET_VECTOR_WORDS 2

static const uint16_t teak_zero_data_page[TEAK_DATA_PAGE_WORDS];

QEMU_BUILD_BUG_ON(offsetof(TeakCPU, env) != sizeof(CPUState));

static hwaddr teak_program_offset(const CPUTeakState *env, uint32_t bank, uint32_t byte_address) {
    uint32_t bank_base = env->memory.program_bank_base * sizeof(uint16_t);

    if (byte_address < bank_base)
        return byte_address;
    return byte_address + (hwaddr) bank * (TEAK_PROGRAM_SPACE_BYTES - bank_base);
}

static hwaddr teak_code_to_physical(const CPUTeakState *env, vaddr address) {
    return teak_program_offset(env, address >> TEAK_CODE_BANK_SHIFT, address % TEAK_PROGRAM_SPACE_BYTES);
}

uint16_t teak_program_read(const CPUTeakState *env, uint16_t address) {
    return lduw_le_p(env->program + teak_program_offset(env, env->program_bank, address * sizeof(uint16_t)));
}

void teak_program_write(CPUTeakState *env, uint16_t address, uint16_t value) {
    /* P:0000 is the reset vector (TeakLite 4.41, 3.6.1); hardware ignores writes to it. */
    if (address < TEAK_RESET_VECTOR_WORDS || address >= env->memory.program_rom_base)
        return;
    if (teak_program_read(env, address) == value)
        return;
    address_space_stw_le(env_cpu(env)->as, address * sizeof(uint16_t), value, MEMTXATTRS_UNSPECIFIED, NULL);
}

uint16_t teak_data_read(CPUTeakState *env, uint32_t address) {
    return env->memory.data.read(env->memory.data.opaque, address);
}

void teak_data_write(CPUTeakState *env, uint32_t address, uint16_t value) {
    env->memory.data.write(env->memory.data.opaque, address, value);
}

static TeakModuloStep teak_modulo_step(uint16_t modulo, int16_t step, bool enabled) {
    if (!enabled)
        return (TeakModuloStep) { .mask = UINT16_MAX, .boundary = UINT16_MAX + 1U };
    if (modulo == 0 || step == 0)
        return (TeakModuloStep) { .mask = 0, .boundary = UINT16_MAX + 1U };

    uint16_t step_magnitude = step < 0 ? ~step : step;
    return (TeakModuloStep) {
        .mask = UINT32_MAX >> clz32(modulo | step_magnitude),
        .boundary = step < 0 ? 0 : modulo,
        .wrap_target = step < 0 ? modulo : 0,
    };
}

void teak_update_modulo_steps(TeakState *state) {
    for (uint8_t i = 0; i < TEAK_MODULO_REGISTERS; i++) {
        uint16_t modulo = i < 4 ? state->modi : state->modj;
        int16_t step = sextract32(i < 4 ? state->stepi : state->stepj, 0, 7);
        bool enabled = (state->modulo_enable & BIT(i)) != 0;

#ifdef CONFIG_TCG_WASM64
        /* WASM PORT FAST PATH (removable): disabled steps have no
         * dependence on the step or modulo registers. A disabled
         * increment alone has both the full mask and no boundary. */
        const TeakModuloStep *inc = &state->modulo_steps[i][TEAK_STEP_INCREASE - 1];
        if (!enabled && inc->mask == UINT16_MAX &&
            inc->boundary == UINT16_MAX + 1U) {
            continue;
        }
#endif
        state->modulo_steps[i][TEAK_STEP_INCREASE - 1] = teak_modulo_step(modulo, 1, enabled);
        state->modulo_steps[i][TEAK_STEP_DECREASE - 1] = teak_modulo_step(modulo, -1, enabled);
        state->modulo_steps[i][TEAK_STEP_PLUS_STEP - 1] = teak_modulo_step(modulo, step, enabled);
    }
}

static void teak_data_map_init(TeakDataMap *map, uint16_t y_space_base) {
    uint32_t y_space_page = y_space_base / TEAK_DATA_PAGE_WORDS;

    g_assert(y_space_base % TEAK_DATA_PAGE_WORDS == 0);
    for (uint32_t page = 0; page < y_space_page; page++)
        map->read_pages[TEAK_DATA_SPACE_Y][page] = teak_zero_data_page;
    for (uint32_t page = y_space_page; page < TEAK_DATA_PAGE_COUNT; page++)
        map->read_pages[TEAK_DATA_SPACE_XZ][page] = teak_zero_data_page;
}

static void teak_data_map_check_range(uint32_t address, uint32_t words) {
    g_assert(address % TEAK_DATA_PAGE_WORDS == 0);
    g_assert(words % TEAK_DATA_PAGE_WORDS == 0);
    g_assert(address + words <= TEAK_DATA_ADDRESS_SPACE_WORDS);
}

void teak_cpu_map_data_read(TeakCPU *cpu, uint32_t address, uint32_t words, const uint16_t *host) {
    TeakDataMap *map = &cpu->env.data_map;

    teak_data_map_check_range(address, words);
    for (uint32_t offset = 0; offset < words; offset += TEAK_DATA_PAGE_WORDS) {
        uint32_t page = (address + offset) / TEAK_DATA_PAGE_WORDS;
        bool y_space = address + offset >= cpu->env.memory.y_space_base;
        TeakDataSpace space = y_space ? TEAK_DATA_SPACE_Y : TEAK_DATA_SPACE_XZ;

        map->read_pages[TEAK_DATA_SPACE_ALL][page] = host + offset;
        map->read_pages[space][page] = host + offset;
    }
}

void teak_cpu_map_data_write(TeakCPU *cpu, uint32_t address, uint32_t words, uint16_t *host) {
    teak_data_map_check_range(address, words);
    for (uint32_t offset = 0; offset < words; offset += TEAK_DATA_PAGE_WORDS)
        cpu->env.data_map.write_pages[(address + offset) / TEAK_DATA_PAGE_WORDS] = host + offset;
}

void teak_cpu_request_exit(TeakCPU *cpu) {
    CPUState *cs = CPU(cpu);

    qatomic_store_release(&cs->exit_request, true);
    qatomic_store_release(&cs->neg.icount_decr.u16.high, -1);
}

void teak_cpu_request_interrupt(TeakCPU *cpu, uint8_t interrupt) {
    g_assert(interrupt <= TEAK_INTERRUPT_NMI);
    cpu->env.state.pending_interrupts |= BIT(interrupt);
    cpu_interrupt(CPU(cpu), CPU_INTERRUPT_HARD);
}

void teak_cpu_set_interrupt_lines(TeakCPU *cpu, uint8_t lines) {
    TeakState *state = &cpu->env.state;

    state->interrupt_lines = lines & (BIT(TEAK_INTERRUPT_NMI) - 1);
    if (state->interrupt_lines != 0) {
        cpu_interrupt(CPU(cpu), CPU_INTERRUPT_HARD);
    } else if (state->pending_interrupts == 0) {
        cpu_reset_interrupt(CPU(cpu), CPU_INTERRUPT_HARD);
    }
}

void teak_cpu_set_program_bank(TeakCPU *cpu, uint32_t bank) {
    g_assert(bank < cpu->env.memory.program_bank_count);
    cpu->env.program_bank = bank;
    /* Links between blocks hold for one bank, so the running block must not continue to the next one directly. */
    teak_cpu_request_exit(cpu);
}

TeakStop teak_cpu_run(TeakCPU *cpu, uint32_t target_cycles, uint32_t max_cycles, bool exact, uint32_t *cycles) {
    CPUState *cs = CPU(cpu);
    CPUTeakState *env = &cpu->env;

    cs->neg.cycle_count = 0;
    cs->neg.cycle_limit = target_cycles;
    cs->cycle_limit_max = max_cycles;
    cs->cycle_limit_exact = exact;
    env->advanced_cycles = 0;
    env->translation_error = TEAK_TRANSLATION_ERROR_NONE;

    int exception = cpu_exec_nested(cs);

    *cycles = MAX(cs->neg.cycle_count, env->advanced_cycles);
    if (*cycles != env->advanced_cycles)
        env->memory.advance_cycles(env->memory.cycle_opaque, *cycles - env->advanced_cycles);

    if (env->translation_error != TEAK_TRANSLATION_ERROR_NONE)
        return TEAK_STOP_INVALID;
    if (exception == EXCP_CYCLE_LIMIT)
        return TEAK_STOP_LIMIT;
    return exception == EXCP_INTERRUPT ? TEAK_STOP_RETRY : TEAK_STOP_BUDGET;
}

void teak_cpu_reset(TeakCPU *cpu, uint16_t pc) {
    cpu_reset(CPU(cpu));
    cpu->env.state.pc = pc;
}

static void teak_cpu_reset_hold(Object *obj, ResetType type) {
    TeakCPU *cpu = TEAK_CPU(obj);

    RESETTABLE_CLASS(object_class_by_name(TYPE_CPU))->phases.hold(obj, type);
    memset(&cpu->env.state, 0, sizeof(cpu->env.state));
    cpu->env.state.sata = 1;
    cpu->env.state.cpc = 1;
    teak_update_modulo_steps(&cpu->env.state);
}

static void teak_cpu_set_pc(CPUState *cs, vaddr value) {
    cpu_env(cs)->state.pc = (uint16_t) (value >> 1);
}

static vaddr teak_cpu_get_pc(CPUState *cs) {
    CPUTeakState *env = cpu_env(cs);
    return teak_code_address(env->program_bank, env->state.pc);
}

static bool teak_cpu_has_work(CPUState *cs) {
    return cpu_test_interrupt(cs, CPU_INTERRUPT_HARD);
}

static int teak_cpu_mmu_index(CPUState *_cs, bool _ifetch) {
    return 0;
}

static TCGTBCPUState teak_cpu_get_tb_cpu_state(CPUState *cs) {
    CPUTeakState *env = cpu_env(cs);
    const TeakState *state = &env->state;
    uint32_t flags = 0;
    uint64_t cs_base = 0;

    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, PRODUCT_SHIFT, state->product_shift);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, MODULO_ENABLE, state->modulo_enable);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, SAT, state->sat);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, SATA, state->sata);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, LP, state->lp);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, BCN, state->bcn);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, REPEAT_ACTIVE, state->repeat_active);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, FETCH_SPLIT, state->fetch_split_pending);
    if (state->lp) {
        uint8_t slot = teak_block_repeat_slot(state->bcn);

        cs_base = FIELD_DP64(cs_base, TEAK_TB_CS_BASE, BLOCK_REPEAT_END, state->block_repeat_end[slot]);
        cs_base = FIELD_DP64(cs_base, TEAK_TB_CS_BASE, BLOCK_REPEAT_START, state->block_repeat_start[slot]);
    }
    if (state->fetch_split_pending) {
        uint16_t word = teak_program_read(env, state->fetch_split_target);

        cs_base = FIELD_DP64(cs_base, TEAK_TB_CS_BASE, SPLIT_TARGET, state->fetch_split_target);
        cs_base = FIELD_DP64(cs_base, TEAK_TB_CS_BASE, SPLIT_WORD, word);
    }
    return (TCGTBCPUState) {
        .pc = teak_code_address(env->program_bank, state->pc),
        .flags = flags,
        .cs_base = cs_base,
    };
}

static void teak_cpu_synchronize_from_tb(CPUState *cs, const TranslationBlock *tb) {
    teak_cpu_set_pc(cs, tb->pc);
}

static void teak_cpu_restore_state_to_opc(CPUState *cs, const TranslationBlock *_tb, const uint64_t *data) {
    cpu_env(cs)->state.pc = data[0];
}

static bool teak_cpu_tlb_fill(
    CPUState *cs,
    vaddr address,
    int _size,
    MMUAccessType _access_type,
    int mmu_idx,
    bool _probe,
    uintptr_t _retaddr
) {
    vaddr page = address & TARGET_PAGE_MASK;

    tlb_set_page(cs, page, teak_code_to_physical(cpu_env(cs), page), PAGE_READ | PAGE_EXEC, mmu_idx,
        TARGET_PAGE_SIZE);
    return true;
}

static bool teak_cpu_translate_for_debug(CPUState *cs, vaddr address, TranslateForDebugResult *result) {
    *result = (TranslateForDebugResult) {
        .physaddr = teak_code_to_physical(cpu_env(cs), address),
        .lg_page_size = TARGET_PAGE_BITS,
        .attrs.debug = 1,
    };
    return true;
}

static bool teak_cpu_exec_interrupt(CPUState *cs, int interrupt_request) {
    CPUTeakState *env = cpu_env(cs);

    if ((interrupt_request & CPU_INTERRUPT_HARD) == 0 || !teak_service_interrupt(env))
        return false;
    if ((env->state.pending_interrupts | env->state.interrupt_lines) == 0)
        cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD);
    return true;
}

static void teak_cpu_dump_state(CPUState *cs, FILE *f, int _flags) {
    const TeakState *state = &cpu_env(cs)->state;

    qemu_fprintf(f, "pc=%04X sp=%04X lp=%u bcn=%u repc=%04X\n", state->pc, state->sp, state->lp, state->bcn,
        state->repc);
    qemu_fprintf(f, "a0=%09" PRIX64 " a1=%09" PRIX64 " b0=%09" PRIX64 " b1=%09" PRIX64 "\n",
        state->a[0] & TEAK_ACCUMULATOR_MASK, state->a[1] & TEAK_ACCUMULATOR_MASK,
        state->b[0] & TEAK_ACCUMULATOR_MASK, state->b[1] & TEAK_ACCUMULATOR_MASK);
    for (size_t i = 0; i < ARRAY_SIZE(state->r); i++)
        qemu_fprintf(f, "r%zu=%04X%s", i, state->r[i], i + 1 == ARRAY_SIZE(state->r) ? "\n" : " ");
}

TeakCPU *teak_cpu_create(Object *parent, CPUState *runner, const TeakMemory *memory, Error **errp) {
#ifdef CONFIG_TCG_WASM64
    Object *obj = NULL;

    /* WASM PORT FAST PATH (removable): fit both CPUs' hot registers in
     * arm64 load offsets. Leave the ARM slot intact if Teak grows. */
    if (sizeof(TeakCPU) <= W64_LOW_CPU - W64_LOW_DSP) {
        obj = w64_low_place(W64_LOW_DSP, sizeof(TeakCPU));
        if (obj) {
            object_initialize(obj, sizeof(TeakCPU), TYPE_TEAK_CPU);
        }
    }
    TeakCPU *cpu = TEAK_CPU(obj ? obj : object_new(TYPE_TEAK_CPU));
#else
    TeakCPU *cpu = TEAK_CPU(object_new(TYPE_TEAK_CPU));
#endif

    CPU(cpu)->runner = runner;
    cpu->env.memory = *memory;
    object_property_add_child(parent, "core", OBJECT(cpu));
    object_unref(OBJECT(cpu));
    if (!qdev_realize(DEVICE(cpu), NULL, errp))
        return NULL;
    return cpu;
}

static void teak_cpu_realize(DeviceState *dev, Error **errp) {
    CPUState *cs = CPU(dev);
    TeakCPU *cpu = TEAK_CPU(dev);
    const TeakMemory *memory = &cpu->env.memory;
    uint32_t bank_words = TEAK_PROGRAM_SPACE_WORDS - memory->program_bank_base;
    uint64_t program_words = TEAK_PROGRAM_SPACE_WORDS + (uint64_t) (memory->program_bank_count - 1) * bank_words;
    Error *error = NULL;

    if (cs->runner == NULL) {
        error_setg(errp, "a Teak CPU needs a CPU that runs it");
        return;
    }

    if (!memory_region_init_ram(&cpu->program, OBJECT(cpu), "teak-program", program_words * sizeof(uint16_t), errp))
        return;
    cpu->env.program = memory_region_get_ram_ptr(&cpu->program);
    teak_data_map_init(&cpu->env.data_map, memory->y_space_base);
    if (!object_property_set_link(OBJECT(cpu), "memory", OBJECT(&cpu->program), errp))
        return;

    cpu_common_realize(cs, &error);
    if (error != NULL) {
        error_propagate(errp, error);
        return;
    }
    tcg_nested_cpu_init(cs);
    cpu_reset(cs);
    DEVICE_CLASS(object_class_by_name(TYPE_CPU))->realize(dev, errp);
}

static const struct SysemuCPUOps teak_sysemu_ops = {
    .has_work = teak_cpu_has_work,
    .translate_for_debug = teak_cpu_translate_for_debug,
};

static const TCGCPUOps teak_tcg_ops = {
    .guest_default_memory_order = 0,
    .mttcg_supported = false,
    .initialize = teak_translate_init,
    .translate_code = teak_translate_code,
    .get_tb_cpu_state = teak_cpu_get_tb_cpu_state,
    .synchronize_from_tb = teak_cpu_synchronize_from_tb,
    .restore_state_to_opc = teak_cpu_restore_state_to_opc,
    .mmu_index = teak_cpu_mmu_index,
    .cpu_exec_interrupt = teak_cpu_exec_interrupt,
    .cpu_exec_reset = cpu_reset,
    .tlb_fill = teak_cpu_tlb_fill,
    .pointer_wrap = cpu_pointer_wrap_uint32,
};

static void teak_cpu_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    CPUClass *cc = CPU_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = teak_cpu_realize;
    rc->phases.hold = teak_cpu_reset_hold;
    cc->dump_state = teak_cpu_dump_state;
    cc->set_pc = teak_cpu_set_pc;
    cc->get_pc = teak_cpu_get_pc;
    cc->sysemu_ops = &teak_sysemu_ops;
    cc->tcg_ops = &teak_tcg_ops;
}

static const TypeInfo teak_cpu_info = {
    .name           = TYPE_TEAK_CPU,
    .parent         = TYPE_CPU,
    .instance_size  = sizeof(TeakCPU),
    .instance_align = __alignof(TeakCPU),
    .class_init     = teak_cpu_class_init,
};

static void teak_cpu_register_types(void) {
    type_register_static(&teak_cpu_info);
}
type_init(teak_cpu_register_types)
