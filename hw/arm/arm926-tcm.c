/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "cpu.h"
#include "cpregs.h"
#include "exec/cputlb.h"
#include "hw/core/qdev-properties.h"
#include "system/debug-channel.h"


#define TYPE_ARM926_TCM     "arm926-tcm"
OBJECT_DECLARE_SIMPLE_TYPE(Arm926Tcm, ARM926_TCM)
#define DTCM_PHYS_BASE      (1ULL << 32)

struct Arm926Tcm {
    SysBusDevice parent_obj;
    MemoryRegion memory[2];
    uint32_t regs[2];
    CPUState *cpu;
    DebugChannel dbg;
};

static void arm926_tcm_update_state(Arm926Tcm *p, int i) {
    char tcm_names[] = { 'D', 'I' };
    uint32_t base = p->regs[i] & 0xFFFFF000;
    uint32_t size = (p->regs[i] >> 2) & 0x1F;
    bool enabled = (p->regs[i] & 1) && size > 0;

    if (size > 0)
        size = (1 << (size - 1)) * 1024;

    DEBUG_LOG(&p->dbg, "%cTCM %08X (%08X, enabled=%d)\n", tcm_names[i], base, size, enabled);

    if (i == 0) {
        ARMCPU *cpu = ARM_CPU(p->cpu);
        memory_region_set_size(&p->memory[i], size);
        cpu->dtcm_base = base;
        cpu->dtcm_size = enabled ? size : 0;
        cpu->dtcm_phys_base = DTCM_PHYS_BASE;
        tlb_flush(p->cpu);
        return;
    }

    if (memory_region_is_mapped(&p->memory[i]))
        memory_region_del_subregion(p->cpu->memory, &p->memory[i]);

    if (enabled && !memory_region_is_mapped(&p->memory[i])) {
        memory_region_set_size(&p->memory[i], size);
        memory_region_add_subregion_overlap(p->cpu->memory, base, &p->memory[i], 20002 - i);
    }
}

static uint64_t arm926_tcm_dtcm_read(CPUARMState *_env, const ARMCPRegInfo *ri) {
    Arm926Tcm *p = ri->opaque;
    return p->regs[0];
}

static uint64_t arm926_tcm_itcm_read(CPUARMState *_env, const ARMCPRegInfo *ri) {
    Arm926Tcm *p = ri->opaque;
    return p->regs[1];
}

static void arm926_tcm_dtcm_write(CPUARMState *_env, const ARMCPRegInfo *ri, uint64_t value) {
    Arm926Tcm *p = ri->opaque;
    if (p->regs[0] != value) {
        p->regs[0] = value;
        arm926_tcm_update_state(p, 0);
    }
}

static void arm926_tcm_itcm_write(CPUARMState *_env, const ARMCPRegInfo *ri, uint64_t value) {
    Arm926Tcm *p = ri->opaque;
    if (p->regs[1] != value) {
        p->regs[1] = value;
        arm926_tcm_update_state(p, 1);
    }
}

static const ARMCPRegInfo arm926_tcm_cp_reginfo[] = {
    {
        .name = "TCMTR", .cp = 15, .opc1 = 0, .crn = 0, .crm = 0, .opc2 = 2,
        .access = PL1_R, .type = (ARM_CP_CONST | ARM_CP_OVERRIDE), .resetvalue = 0x00010001,
    },
    {
        .name = "DTCM", .cp = 15, .opc1 = 0, .crn = 9, .crm = 1, .opc2 = 0,
        .access = PL1_RW, .type = ARM_CP_IO,
        .readfn = arm926_tcm_dtcm_read, .writefn = arm926_tcm_dtcm_write
    },
    {
        .name = "ITCM", .cp = 15, .opc1 = 0, .crn = 9, .crm = 1, .opc2 = 1,
        .access = PL1_RW, .type = ARM_CP_IO,
        .readfn = arm926_tcm_itcm_read, .writefn = arm926_tcm_itcm_write
    },
};

static const Property arm926_tcm_properties[] = {
    DEFINE_PROP_LINK("cpu", Arm926Tcm, cpu, TYPE_CPU, CPUState *),
};

static void arm926_tcm_init(Object *obj) {
    Arm926Tcm *p = ARM926_TCM(obj);
    memory_region_init_ram(&p->memory[0], NULL, "BTCM", 8 * 1024, &error_fatal);
    memory_region_init_ram(&p->memory[1], NULL, "ATCM", 8 * 1024, &error_fatal);
}

static void arm926_tcm_reset(DeviceState *dev) {
    Arm926Tcm *p = ARM926_TCM(dev);

    p->regs[0] = 0x10;
    p->regs[1] = 0x10;
    arm926_tcm_update_state(p, 0);
    arm926_tcm_update_state(p, 1);
}

static void arm926_tcm_realize(DeviceState *dev, Error **errp) {
    Arm926Tcm *p = ARM926_TCM(dev);
    debug_channel_init_device(&p->dbg, dev);
    memory_region_add_subregion(p->cpu->memory, DTCM_PHYS_BASE, &p->memory[0]);

    for (int i = 0; i < ARRAY_SIZE(arm926_tcm_cp_reginfo); i++) {
        ARMCPRegInfo cp_reg_info = arm926_tcm_cp_reginfo[i];
        cp_reg_info.opaque = p;
        define_arm_cp_regs_len(ARM_CPU(p->cpu), &cp_reg_info, 1);
    }
}

static void arm926_tcm_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, arm926_tcm_properties);
    device_class_set_legacy_reset(dc, arm926_tcm_reset);
    dc->realize = arm926_tcm_realize;
}

static const TypeInfo arm926_tcm_info = {
    .name           = TYPE_ARM926_TCM,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(Arm926Tcm),
    .instance_init  = arm926_tcm_init,
    .class_init     = arm926_tcm_class_init,
};

static void arm926_tcm_register_types(void) {
    type_register_static(&arm926_tcm_info);
}
type_init(arm926_tcm_register_types)
