/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp/peripheral.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define DSP_ID_BASE 0xF022C000

#define TYPE_IFX_DSP_KERNEL "ifx-dsp-kernel"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspKernel, IFX_DSP_KERNEL)

typedef struct DspGsmInput DspGsmInput;

struct DspGsmInput {
    IfxDspKernel *dsp;
    size_t line;
};

struct IfxDspKernel {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    uint32_t module_id;
    uint32_t rom_version;
    uint16_t default_rom_version;
    uint16_t hardware_version;
    const IfxDspConfig *config;
    bool trace_boot_mode;
    IfxDspExt *ext;
    IfxDspCore *core;
    Object *peripherals;
    /* The registers of the MCU side. */
    MemoryRegion *mcs;
    CPUState *cpu;
    /* The address space of the MCU for a DSP that reaches it, NULL for the others. */
    MemoryRegion *mcu_memory;
    QEMUTimer *sync_timer;
    VMChangeStateEntry *vmstate;
    uint64_t pending_cycles;
    uint64_t cycle_debt;
    uint64_t cycle_remainder;
    int64_t sync_time_ns;
    int64_t sync_deadline_ns;
    int64_t transmit_until_ns;
    DspClocks clocks;
    bool vm_running;
    bool comm_transition_pending;
    bool sync_queued;
    bool syncing;
    qemu_irq mcu_interrupts[IFX_DSP_MCU_INT_COUNT];
    qemu_irq outputs[DSP_EXT_OUTPUT_COUNT];
    qemu_irq active_output;
    DspGsmInput gsm_inputs[DSP_EXT_GSM_LINE_COUNT];
};

/* The device creates its buses and initializes the debug channel before. */
bool ifx_dsp_kernel_realize(IfxDspKernel *p, Error **errp);
/* Leaves the clocks stopped until the device sets them. */
void ifx_dsp_kernel_reset(IfxDspKernel *p);
void ifx_dsp_kernel_set_clocks(IfxDspKernel *p, const DspClocks *clocks);
void ifx_dsp_kernel_set_ms_clock_hz(IfxDspKernel *p, uint32_t clock_hz);

void ifx_dsp_kernel_sync_access(IfxDspKernel *p);
void ifx_dsp_kernel_sync_ram_access(IfxDspKernel *p);
void ifx_dsp_kernel_schedule_sync(IfxDspKernel *p);

void ifx_dsp_kernel_request(IfxDspKernel *p, size_t index);
void ifx_dsp_kernel_set_input(IfxDspKernel *p, size_t index, bool level);
/* Before the MCU reads the flags: a flag that the DSP has just changed is visible before the DSP runs on. */
void ifx_dsp_kernel_sync_flags_access(IfxDspKernel *p);
/* The MCU side of the block MCS by its register numbers TEAK_MCS_*; the caller synchronizes before. */
uint16_t ifx_dsp_kernel_mcs_read(IfxDspKernel *p, uint16_t reg);
void ifx_dsp_kernel_mcs_write(IfxDspKernel *p, uint16_t reg, uint16_t value);
