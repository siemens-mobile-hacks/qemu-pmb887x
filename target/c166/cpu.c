/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "accel/tcg/cpu-ops.h"
#include "exec/cputlb.h"
#include "exec/page-protection.h"
#include "exec/target_page.h"
#include "exec/translation-block.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysemu-cpu-ops.h"
#include "qapi/error.h"
#include "qemu/qemu-print.h"
#include "system/address-spaces.h"
#include "system/physmem.h"
#include "tcg/debug-assert.h"

/* The backing memory starts below the IRAM, at the end of the ESFR and XBUS area. */
#define IRAM_BACKING_BASE 0xF400

static const C166Model c166_models[] = {
    { .name = "c166", .extends_bit_ram = true, .has_state_times = true, .bit_jump_cycles = 2 },
    { .name = "c166s", .clears_sfr_byte = true, .masks_field_data = true, .stores_invalid_quotient = true,
        .advances_pointer_first = true, .has_writable_mulip = true, .skips_taken_jumps = true,
        .jumps_before_overflow_trap = true, .delays_sp_trap = true, .completes_odd_words = true,
        .delays_requested_trap = true, .delays_allowed_irq = true, .delays_pointers = true,
        .corrupts_division_overflow = true, .mirrors_iram = true, .crosses_segments = true,
        .accepts_invalid_einit = true, .has_state_times = true, .bit_jump_cycles = 4, .cpuid = 0x0403 },
    { .name = "c167", .extends_bit_ram = true, .has_state_times = true, .bit_jump_cycles = 2 },
    { .name = "super10", .has_mac = true, .extends_bit_ram = true },
};

/*
 * Generated code writes registers past the dirty log, so a bank is logged for
 * the migration when it is left. The code log keeps its state: it tells whether
 * writes to the page have to invalidate translated code.
 */
static void log_bank_writes(C166CPU *cpu) {
    MemoryRegion *backing = &cpu->iram_backing;
    uint8_t *memory = memory_region_get_ram_ptr(backing);
    uint8_t *gpr = cpu->env.gpr;

    if (gpr >= memory && gpr < memory + memory_region_size(backing))
        physical_memory_set_dirty_range(memory_region_get_ram_addr(backing) + (gpr - memory), C166_GPR_COUNT * 2,
            1 << DIRTY_MEMORY_MIGRATION);
}

static uint8_t *find_bank(CPUC166State *env, uint32_t cp) {
    C166CPU *cpu = env_archcpu(env);
    uint32_t bank = env->psw_control & C166_PSW_BANK;

    if (bank == C166_PSW_BANK_LOCAL1 || bank == C166_PSW_BANK_LOCAL2)
        return env->local_banks[bank == C166_PSW_BANK_LOCAL2];
    if (cp >= C166_IRAM_BASE && cp <= C166_IRAM_END - C166_GPR_COUNT * 2)
        return (uint8_t *) memory_region_get_ram_ptr(&cpu->iram_backing) + cp - IRAM_BACKING_BASE;
    return env->detached_bank;
}

void c166_cpu_select_bank(CPUC166State *env) {
    log_bank_writes(env_archcpu(env));
    env->gpr = find_bank(env, env->cp);
}

/* The bank pointers are not a part of the migration. */
void c166_cpu_restore_banks(CPUC166State *env) {
    env->gpr = find_bank(env, env->cp);
    env->old_gpr = find_bank(env, env->old_cp);
}

bool c166_is_sfr(uint32_t addr) {
    return (addr >= C166_ESFR_BASE && addr < C166_ESFR_BASE + C166_SFR_AREA_SIZE) ||
        (addr >= C166_SFR_BASE && addr < C166_SFR_BASE + C166_SFR_AREA_SIZE);
}

static const MemoryRegion *find_memory(uint32_t addr) {
    hwaddr offset;
    hwaddr size = 1;

    RCU_READ_LOCK_GUARD();
    return address_space_translate(&address_space_memory, addr, &offset, &size, false, MEMTXATTRS_UNSPECIFIED);
}

bool c166_cpu_is_internal(const C166CPU *cpu, uint32_t addr) {
    if (c166_is_sfr(addr))
        return true;

    const MemoryRegion *memory = find_memory(addr);
    return memory == &cpu->iram_backing || memory == cpu->local_memory;
}

bool c166_cpu_is_xbus_ram(const C166CPU *cpu, uint32_t addr) {
    return cpu->xbus_ram && find_memory(addr) == cpu->xbus_ram;
}

static void c166_cpu_set_pc(CPUState *cs, vaddr value) {
    CPUC166State *env = cpu_env(cs);

    env->pc = value & C166_ADDR_MASK;
    env->csp = env->pc >> 16;
    env->block_flags &= ~C166_TB_CROSSED;
}

static vaddr c166_cpu_get_pc(CPUState *cs) {
    return cpu_env(cs)->pc;
}

static bool c166_cpu_has_work(CPUState *cs) {
    CPUC166State *env = cpu_env(cs);

    if (env->power_state == C166_POWER_OFF)
        return false;
    return env->irq.is_pending || cpu_test_interrupt(cs, CPU_INTERRUPT_HARD);
}

static int c166_cpu_mmu_index(CPUState *_cs, bool ifetch) {
    return ifetch ? MMU_CODE_IDX : MMU_DATA_IDX;
}

static TCGTBCPUState c166_get_tb_cpu_state(CPUState *cs) {
    CPUC166State *env = cpu_env(cs);
    uint32_t flags = env->ext_state | env->block_flags;

    if (env->power_state == C166_POWER_IDLE)
        flags |= C166_TB_IDLE;
    return (TCGTBCPUState) { .pc = env->pc, .flags = flags };
}

static void c166_cpu_synchronize_from_tb(CPUState *cs, const TranslationBlock *tb) {
    CPUC166State *env = cpu_env(cs);

    tcg_debug_assert(!tcg_cflags_has(cs, CF_PCREL));
    env->pc = tb->pc;
    env->ext_state = tb->flags & C166_EXT_STATE;
}

static void c166_restore_state_to_opc(CPUState *cs, const TranslationBlock *_tb, const uint64_t *data) {
    CPUC166State *env = cpu_env(cs);

    env->pc = data[0];
    env->ext_state = data[1] & C166_EXT_STATE;
    env->block_flags = (env->block_flags & ~C166_TB_PIPELINE) | (data[1] & C166_TB_PIPELINE);
    env->insn_length = data[2];
}

static bool c166_cpu_tlb_fill(
    CPUState *cs,
    vaddr addr,
    int _size,
    MMUAccessType _access_type,
    int mmu_idx,
    bool _probe,
    uintptr_t _retaddr
) {
    vaddr page = addr & TARGET_PAGE_MASK;
    hwaddr phys = page & C166_ADDR_MASK;
    int prot = PAGE_READ | PAGE_WRITE;

    if (mmu_idx == MMU_CODE_IDX) {
        phys |= C166_CODE_SPACE_BASE;
        prot = PAGE_READ | PAGE_EXEC;
    }
    tlb_set_page(cs, page, phys, prot, mmu_idx, TARGET_PAGE_SIZE);
    return true;
}

static bool c166_cpu_translate_for_debug(CPUState *_cs, vaddr addr, TranslateForDebugResult *result) {
    *result = (TranslateForDebugResult) {
        .physaddr = addr & C166_ADDR_MASK,
        .lg_page_size = TARGET_PAGE_BITS,
        .attrs.debug = 1,
    };
    return true;
}

static void c166_cpu_reset_hold(Object *obj, ResetType type) {
    C166CPUClass *cc = C166_CPU_GET_CLASS(obj);
    C166CPU *cpu = C166_CPU(obj);
    CPUC166State *env = &cpu->env;
    C166IrqRequest irq = env->irq;

    if (cc->parent_phases.hold)
        cc->parent_phases.hold(obj, type);

    if (env->gpr)
        log_bank_writes(cpu);
    memset(env, 0, offsetof(CPUC166State, end_reset_fields));
    env->irq = irq;
    c166_set_psw_flags(env, 0);
    for (int i = 0; i < ARRAY_SIZE(env->dpp_base); i++)
        env->dpp_base[i] = i << 14;
    env->sp = 0xFC00;
    env->stkov = 0xFA00;
    env->stkun = 0xFC00;
    if (env->model->has_mac) {
        env->cpucon1 = 0x0007;
        env->cpucon2 = 0x8FBB;
    } else {
        env->syscon = 0x0680;
    }
    c166_update_stack_window(env);
    c166_update_rom_location(env);
    c166_set_cp(env, 0xFC00);
}

static void c166_cpu_set_nmi(void *opaque, int _n, int level) {
    C166CPU *cpu = opaque;
    CPUC166State *env = &cpu->env;

    if (level && !cpu->is_nmi_active && env->power_state != C166_POWER_OFF) {
        env->tfr |= C166_TFR_NMI;
        c166_update_interrupt(env);
    }
    cpu->is_nmi_active = level;
}

static void c166_cpu_initfn(Object *obj) {
    C166CPU *cpu = C166_CPU(obj);
    DeviceState *dev = DEVICE(obj);

    cpu->env.model = C166_CPU_GET_CLASS(obj)->model;
    debug_channel_init_device_regs(&cpu->dbg, dev, &c166_debug_regs);
    memory_region_init(&cpu->internal, obj, "c166.core.internal", 0x10000);
    qdev_init_gpio_in_named(dev, c166_cpu_set_nmi, "NMI", 1);
    qdev_init_gpio_out_named(dev, &cpu->software_reset, "SRST", 1);
    qdev_init_gpio_out_named(dev, &cpu->watchdog_service, "SRVWDT", 1);
    qdev_init_gpio_out_named(dev, &cpu->watchdog_disable, "DISWDT", 1);
    qdev_init_gpio_out_named(dev, &cpu->init_end, "EINIT", 1);
    qdev_init_gpio_out_named(dev, &cpu->power_down, "PWRDN", 1);
    qdev_init_gpio_out_named(dev, &cpu->rom_enable, "ROMEN", 1);
    qdev_init_gpio_out_named(dev, &cpu->rom_segment, "ROMS1", 1);
    qdev_init_gpio_out_named(dev, &cpu->segmentation_disable, "SGTDIS", 1);
}

static bool c166_cpu_init_iram(C166CPU *cpu, Error **errp) {
    Object *obj = OBJECT(cpu);
    uint32_t backing_size = C166_IRAM_END - IRAM_BACKING_BASE;
    uint32_t iram_offset = C166_IRAM_BASE - IRAM_BACKING_BASE;
    uint32_t iram_size = C166_IRAM_END - C166_IRAM_BASE;

    if (!memory_region_init_ram(&cpu->iram_backing, obj, "c166.core.internal-data-backing", backing_size, errp))
        return false;
    memory_region_init_alias(&cpu->iram, obj, "c166.core.iram", &cpu->iram_backing, iram_offset, iram_size);
    memory_region_add_subregion(&cpu->internal, C166_IRAM_BASE, &cpu->iram);
    if (cpu->env.model->mirrors_iram) {
        memory_region_init_alias(&cpu->iram_mirror, obj, "c166.core.iram-mirror", &cpu->iram_backing,
            backing_size - C166_IRAM_MIRROR_SIZE, C166_IRAM_MIRROR_SIZE);
        memory_region_add_subregion(&cpu->internal, C166_IRAM_MIRROR_BASE, &cpu->iram_mirror);
    }
    return true;
}

static void c166_cpu_realize(DeviceState *dev, Error **errp) {
    CPUState *cs = CPU(dev);
    C166CPU *cpu = C166_CPU(dev);
    Error *err = NULL;

    if (!c166_cpu_init_iram(cpu, errp))
        return;
    c166_cpu_init_csfr(cpu);

    cpu_common_realize(cs, &err);
    if (err) {
        error_propagate(errp, err);
        return;
    }
    c166_cpu_register_gdb_regs(cpu);
    qemu_init_vcpu(cs);
    cpu_reset(cs);

    C166_CPU_GET_CLASS(dev)->parent_realize(dev, errp);
}

static ObjectClass *c166_cpu_class_by_name(const char *cpu_model) {
    g_autofree char *type_name = g_strdup_printf(C166_CPU_TYPE_NAME("%s"), cpu_model);

    return object_class_by_name(type_name);
}

static void c166_cpu_dump_state(CPUState *cs, FILE *f, int _flags) {
    CPUC166State *env = cpu_env(cs);

    qemu_fprintf(f, "PC=%06x CSP=%02x PSW=%04x CP=%04x SP=%04x STKOV=%04x STKUN=%04x\n",
        env->pc, env->csp, c166_get_psw(env), env->cp, env->sp, env->stkov, env->stkun);
    qemu_fprintf(f, "DPP0=%03x DPP1=%03x DPP2=%03x DPP3=%03x MDH=%04x MDL=%04x MDC=%04x TFR=%04x\n",
        env->dpp_base[0] >> 14, env->dpp_base[1] >> 14, env->dpp_base[2] >> 14, env->dpp_base[3] >> 14,
        env->mdh, env->mdl, env->mdc, env->tfr);
    for (int i = 0; i < C166_GPR_COUNT; i++)
        qemu_fprintf(f, "R%-2d=%04x%c", i, lduw_le_p(env->gpr + i * 2), i % 8 == 7 ? '\n' : ' ');
}

static const Property c166_cpu_properties[] = {
    DEFINE_PROP_BOOL("power-down", C166CPU, has_power_down, true),
    DEFINE_PROP_LINK("irq-controller", C166CPU, irq_controller, TYPE_C166_IRQ_CONTROLLER, C166IrqController *),
    DEFINE_PROP_LINK("local-memory", C166CPU, local_memory, TYPE_MEMORY_REGION, MemoryRegion *),
    DEFINE_PROP_LINK("xbus-ram", C166CPU, xbus_ram, TYPE_MEMORY_REGION, MemoryRegion *),
};

static const struct SysemuCPUOps c166_sysemu_ops = {
    .has_work = c166_cpu_has_work,
    .translate_for_debug = c166_cpu_translate_for_debug,
};

static const TCGCPUOps c166_tcg_ops = {
    .guest_default_memory_order = 0,
    .mttcg_supported = false,
    .precise_smc = true,
    .initialize = c166_cpu_tcg_init,
    .translate_code = c166_cpu_translate_code,
    .get_tb_cpu_state = c166_get_tb_cpu_state,
    .synchronize_from_tb = c166_cpu_synchronize_from_tb,
    .restore_state_to_opc = c166_restore_state_to_opc,
    .mmu_index = c166_cpu_mmu_index,
    .cpu_exec_interrupt = c166_cpu_exec_interrupt,
    .cpu_exec_reset = cpu_reset,
    .tlb_fill = c166_cpu_tlb_fill,
    .do_interrupt = c166_cpu_do_interrupt,
    .do_unaligned_access = c166_cpu_do_unaligned_access,
    .pointer_wrap = cpu_pointer_wrap_uint32,
};

static void c166_cpu_class_init(ObjectClass *oc, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(oc);
    CPUClass *cc = CPU_CLASS(oc);
    C166CPUClass *mcc = C166_CPU_CLASS(oc);
    ResettableClass *rc = RESETTABLE_CLASS(oc);

    device_class_set_parent_realize(dc, c166_cpu_realize, &mcc->parent_realize);
    device_class_set_props(dc, c166_cpu_properties);
    resettable_class_set_parent_phases(rc, NULL, c166_cpu_reset_hold, NULL, &mcc->parent_phases);
    dc->vmsd = &vmstate_c166_cpu;

    cc->class_by_name = c166_cpu_class_by_name;
    cc->dump_state = c166_cpu_dump_state;
    cc->set_pc = c166_cpu_set_pc;
    cc->get_pc = c166_cpu_get_pc;
    cc->sysemu_ops = &c166_sysemu_ops;
    cc->gdb_read_register = c166_cpu_gdb_read_register;
    cc->gdb_write_register = c166_cpu_gdb_write_register;
    cc->gdb_stop_before_watchpoint = true;
    cc->gdb_core_xml_file = "c166-core.xml";
    cc->tcg_ops = &c166_tcg_ops;
}

static void c166_model_class_init(ObjectClass *oc, const void *data) {
    C166_CPU_CLASS(oc)->model = data;
}

static const TypeInfo c166_cpu_types[] = {
    {
        .name = TYPE_C166_IRQ_CONTROLLER,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(C166IrqControllerClass),
    },
    {
        .name = TYPE_C166_CPU,
        .parent = TYPE_CPU,
        .instance_size = sizeof(C166CPU),
        .instance_align = __alignof(C166CPU),
        .instance_init = c166_cpu_initfn,
        .abstract = true,
        .class_size = sizeof(C166CPUClass),
        .class_init = c166_cpu_class_init,
    },
};

static void c166_cpu_register_types(void) {
    type_register_static_array(c166_cpu_types, ARRAY_SIZE(c166_cpu_types));
    for (int i = 0; i < ARRAY_SIZE(c166_models); i++) {
        g_autofree char *name = g_strdup_printf(C166_CPU_TYPE_NAME("%s"), c166_models[i].name);
        TypeInfo info = {
            .name = name,
            .parent = TYPE_C166_CPU,
            .class_init = c166_model_class_init,
            .class_data = &c166_models[i],
        };
        type_register_static(&info);
    }
}

type_init(c166_cpu_register_types)
