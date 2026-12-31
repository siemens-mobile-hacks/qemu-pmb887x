/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp/peripheral.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define TYPE_IFX_DSP_KERNEL "ifx-dsp-kernel"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspKernel, IFX_DSP_KERNEL)

#define DSP_OUTPUT_COUNT 3

typedef struct DspGsmInput DspGsmInput;

struct DspGsmInput {
    IfxDspKernel *dsp;
    IfxDspGsmSignal signal;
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
    DspRuntime *runtime;
    CPUState *cpu;
    QEMUTimer *sync_timer;
    VMChangeStateEntry *vmstate;
    uint64_t pending_cycles;
    uint64_t cycle_debt;
    uint64_t cycle_remainder;
    int64_t sync_time_ns;
    int64_t sync_deadline_ns;
    int64_t transmit_until_ns;
    DspClocks clocks;
    uint16_t comm_status;
    bool vm_running;
    bool comm_transition_pending;
    bool sync_queued;
    bool syncing;
    uint16_t mcu_events;
    qemu_irq mcu_interrupts[IFX_DSP_MCU_INT_COUNT];
    qemu_irq outputs[DSP_OUTPUT_COUNT];
    qemu_irq active_output;
    DspGsmInput gsm_inputs[IFX_DSP_GSM_SIGNAL_COUNT];
    DspPorts ports;
};

/* The device sets its buses in ports and initializes the debug channel before. */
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
/* Synchronizes itself: a flag that the DSP has just changed is visible before the DSP runs on. */
uint16_t ifx_dsp_kernel_get_flags(IfxDspKernel *p);
void ifx_dsp_kernel_set_flags(IfxDspKernel *p, uint16_t flags);
void ifx_dsp_kernel_clear_flags(IfxDspKernel *p, uint16_t flags);
