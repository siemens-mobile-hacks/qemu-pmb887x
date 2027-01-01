/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "migration/cpu.h"

/* The active bank is saved with the internal RAM or the local banks. */
static int c166_cpu_pre_save(void *opaque) {
    C166CPU *cpu = opaque;

    c166_cpu_select_bank(&cpu->env);
    return 0;
}

static int c166_cpu_post_load(void *opaque, int _version_id) {
    C166CPU *cpu = opaque;

    c166_update_stack_window(&cpu->env);
    c166_update_rom_location(&cpu->env);
    c166_cpu_restore_banks(&cpu->env);
    return 0;
}

static const VMStateDescription vmstate_mac = {
    .name = "cpu/mac",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(mal, C166Mac),
        VMSTATE_UINT16(mah, C166Mac),
        VMSTATE_UINT16(msw, C166Mac),
        VMSTATE_UINT16(mcw, C166Mac),
        VMSTATE_UINT16(mrw, C166Mac),
        VMSTATE_UINT16_ARRAY(idx, C166Mac, 2),
        VMSTATE_UINT16_ARRAY(qx, C166Mac, 2),
        VMSTATE_UINT16_ARRAY(qr, C166Mac, 2),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_irq_request = {
    .name = "cpu/irq-request",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_BOOL(is_pending, C166IrqRequest),
        VMSTATE_BOOL(is_pec, C166IrqRequest),
        VMSTATE_UINT8(level, C166IrqRequest),
        VMSTATE_UINT8(vector, C166IrqRequest),
        VMSTATE_UINT8(bank, C166IrqRequest),
        VMSTATE_UINT8(pec_channel, C166IrqRequest),
        VMSTATE_END_OF_LIST()
    }
};

const VMStateDescription vmstate_c166_cpu = {
    .name = "cpu",
    .version_id = 1,
    .minimum_version_id = 1,
    .pre_save = c166_cpu_pre_save,
    .post_load = c166_cpu_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT(parent_obj, C166CPU, 0, vmstate_cpu_common, CPUState),
        VMSTATE_UINT32(env.pc, C166CPU),
        VMSTATE_UINT32(env.csp, C166CPU),
        VMSTATE_UINT32(env.sp, C166CPU),
        VMSTATE_UINT32(env.cc_n, C166CPU),
        VMSTATE_UINT32(env.cc_c, C166CPU),
        VMSTATE_UINT32(env.cc_v, C166CPU),
        VMSTATE_UINT32(env.cc_z, C166CPU),
        VMSTATE_UINT32(env.cc_e, C166CPU),
        VMSTATE_UINT32(env.psw_control, C166CPU),
        VMSTATE_UINT32_ARRAY(env.dpp_base, C166CPU, 4),
        VMSTATE_UINT32(env.old_dpp_base, C166CPU),
        VMSTATE_UINT32(env.ext_base, C166CPU),
        VMSTATE_UINT32(env.ext_state, C166CPU),
        VMSTATE_UINT32(env.cp, C166CPU),
        VMSTATE_UINT32(env.old_cp, C166CPU),
        VMSTATE_UINT32(env.stkov, C166CPU),
        VMSTATE_UINT32(env.stkun, C166CPU),
        VMSTATE_UINT32(env.mdh, C166CPU),
        VMSTATE_UINT32(env.mdl, C166CPU),
        VMSTATE_UINT32(env.mdc, C166CPU),
        VMSTATE_UINT32(env.tfr, C166CPU),
        VMSTATE_UINT32(env.syscon, C166CPU),
        VMSTATE_UINT32(env.cpucon1, C166CPU),
        VMSTATE_UINT32(env.cpucon2, C166CPU),
        VMSTATE_STRUCT(env.mac, C166CPU, 1, vmstate_mac, C166Mac),
        VMSTATE_UINT8_2DARRAY(env.local_banks, C166CPU, C166_LOCAL_BANK_COUNT, C166_GPR_COUNT * 2),
        VMSTATE_UINT8_ARRAY(env.detached_bank, C166CPU, C166_GPR_COUNT * 2),
        VMSTATE_UINT8(env.power_state, C166CPU),
        VMSTATE_BOOL(env.is_config_locked, C166CPU),
        VMSTATE_BOOL(env.is_muldiv_active, C166CPU),
        VMSTATE_UINT32(env.delayed_tfr, C166CPU),
        VMSTATE_UINT32(env.trap_delay, C166CPU),
        VMSTATE_UINT32(env.irq_delay, C166CPU),
        VMSTATE_UINT32(env.block_flags, C166CPU),
        VMSTATE_BOOL(env.is_psw_pending, C166CPU),
        VMSTATE_UINT32(env.pending_psw, C166CPU),
        VMSTATE_UINT32(env.nesting, C166CPU),
        VMSTATE_UINT32_ARRAY(env.class_nesting, C166CPU, C166_TRAP_CLASS_COUNT),
        VMSTATE_STRUCT(env.irq, C166CPU, 1, vmstate_irq_request, C166IrqRequest),
        VMSTATE_STRUCT(env.accepted_irq, C166CPU, 1, vmstate_irq_request, C166IrqRequest),
        VMSTATE_BOOL(is_nmi_active, C166CPU),
        VMSTATE_END_OF_LIST()
    }
};
