/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/units.h"
#include "qapi/error.h"
#include "system/memory.h"
#include "exec/cputlb.h"
#include "cpu.h"
#include "cpregs.h"
#include "internals.h"

#define ARM926_TCM_REGION_SIZE_SHIFT    2
#define ARM926_TCM_REGION_SIZE_MASK     (0xF << ARM926_TCM_REGION_SIZE_SHIFT)
#define ARM926_TCMTR_ITCM_PRESENT       (1 << 0)
#define ARM926_TCMTR_DTCM_PRESENT       (1 << 16)

static uint32_t arm926_tcm_region_value(uint32_t size, uint64_t value) {
    uint32_t size_field = ctz32(size / KiB) + 1;
    return (value & ~ARM926_TCM_REGION_SIZE_MASK) | (size_field << ARM926_TCM_REGION_SIZE_SHIFT);
}

static void arm926_dtcm_write(CPUARMState *env, const ARMCPRegInfo *_ri, uint64_t value) {
    ARMCPU *cpu = env_archcpu(env);

    env->cp15.c9_dtcm_region = arm926_tcm_region_value(cpu->dtcm_size, value);
    tlb_flush(CPU(cpu));
}

static void arm926_itcm_write(CPUARMState *env, const ARMCPRegInfo *_ri, uint64_t value) {
    ARMCPU *cpu = env_archcpu(env);
    uint32_t region = arm926_tcm_region_value(cpu->itcm_size, value);

    env->cp15.c9_itcm_region = region;

    memory_region_transaction_begin();
    if (memory_region_is_mapped(cpu->itcm))
        memory_region_del_subregion(CPU(cpu)->memory, cpu->itcm);
    if (region & ARM926_TCM_REGION_ENABLE) {
        hwaddr base = region & ARM926_TCM_REGION_BASE_MASK;
        memory_region_add_subregion_overlap(CPU(cpu)->memory, base, cpu->itcm, INT_MAX);
    }
    memory_region_transaction_commit();
}

static void arm926_dtcm_reset(CPUARMState *env, const ARMCPRegInfo *ri) {
    arm926_dtcm_write(env, ri, 0);
}

static void arm926_itcm_reset(CPUARMState *env, const ARMCPRegInfo *ri) {
    arm926_itcm_write(env, ri, 0);
}

static const ARMCPRegInfo arm926_dtcm_reginfo = {
    .name = "DTCM_REGION", .cp = 15, .opc1 = 0, .crn = 9, .crm = 1, .opc2 = 0,
    .access = PL1_RW, .type = ARM_CP_IO,
    .fieldoffset = offsetof(CPUARMState, cp15.c9_dtcm_region),
    .writefn = arm926_dtcm_write, .raw_writefn = arm926_dtcm_write, .resetfn = arm926_dtcm_reset,
};

static const ARMCPRegInfo arm926_itcm_reginfo = {
    .name = "ITCM_REGION", .cp = 15, .opc1 = 0, .crn = 9, .crm = 1, .opc2 = 1,
    .access = PL1_RW, .type = ARM_CP_IO,
    .fieldoffset = offsetof(CPUARMState, cp15.c9_itcm_region),
    .writefn = arm926_itcm_write, .raw_writefn = arm926_itcm_write, .resetfn = arm926_itcm_reset,
};

static bool arm926_tcm_validate_size(const char *name, uint32_t size, Error **errp) {
    if (size == 0)
        return true;
    if (!is_power_of_2(size) || size < 4 * KiB || size > 1 * MiB) {
        error_setg(errp, "%s must be 0 or a power of two from 4 KiB to 1 MiB", name);
        return false;
    }
    return true;
}

static MemoryRegion *arm926_tcm_create_ram(ARMCPU *cpu, const char *name, uint32_t size, Error **errp) {
    MemoryRegion *ram = g_new(MemoryRegion, 1);

    if (!memory_region_init_ram(ram, OBJECT(cpu), name, size, errp)) {
        g_free(ram);
        return NULL;
    }
    return ram;
}

bool arm926_tcm_realize(ARMCPU *cpu, Error **errp) {
    if (!arm926_tcm_validate_size("itcm-size", cpu->itcm_size, errp))
        return false;
    if (!arm926_tcm_validate_size("dtcm-size", cpu->dtcm_size, errp))
        return false;
    if (!cpu->itcm_size && !cpu->dtcm_size)
        return true;

    uint32_t tcmtr = 0;

    if (cpu->itcm_size) {
        cpu->itcm = arm926_tcm_create_ram(cpu, "itcm", cpu->itcm_size, errp);
        if (!cpu->itcm)
            return false;
        define_one_arm_cp_reg(cpu, &arm926_itcm_reginfo);
        tcmtr |= ARM926_TCMTR_ITCM_PRESENT;
    }

    if (cpu->dtcm_size) {
        cpu->dtcm = arm926_tcm_create_ram(cpu, "dtcm", cpu->dtcm_size, errp);
        if (!cpu->dtcm)
            return false;
        memory_region_add_subregion(CPU(cpu)->memory, ARM926_DTCM_BACKING_ADDR, cpu->dtcm);
        define_one_arm_cp_reg(cpu, &arm926_dtcm_reginfo);
        tcmtr |= ARM926_TCMTR_DTCM_PRESENT;
    }

    ARMCPRegInfo tcmtr_reginfo = {
        .name = "TCMTR", .cp = 15, .opc1 = 0, .crn = 0, .crm = 0, .opc2 = 2,
        .access = PL1_R, .type = ARM_CP_CONST | ARM_CP_OVERRIDE, .resetvalue = tcmtr,
    };
    define_one_arm_cp_reg(cpu, &tcmtr_reginfo);
    return true;
}
