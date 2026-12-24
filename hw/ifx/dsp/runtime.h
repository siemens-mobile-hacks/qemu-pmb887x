/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_RUNTIME_H
#define HW_IFX_DSP_RUNTIME_H

#include <stdbool.h>

#include "hw/ifx/dsp/peripheral.h"

DspRuntime *dsp_runtime_create(
    Object *parent,
    CPUState *runner,
    const IfxDspConfig *config,
    const uint8_t *program_rom,
    const uint8_t *data_rom,
    void *device_opaque,
    void (*notify_activity)(void *opaque),
    void (*notify_comm)(void *opaque, uint16_t flags, bool set),
    const DspPorts *ports,
    const DebugChannel *dbg,
    Error **errp
);
void dsp_runtime_destroy(DspRuntime *runtime);
void dsp_runtime_reset(DspRuntime *runtime);
void dsp_runtime_set_position(DspRuntime *runtime, int64_t position_ns);
void dsp_runtime_set_clock_hz(DspRuntime *runtime, uint32_t frequency_hz, int64_t position_ns);
void dsp_runtime_set_ms_clock_hz(DspRuntime *runtime, uint32_t frequency_hz);
void dsp_runtime_set_clock_divider(DspRuntime *runtime, uint32_t divider);
size_t dsp_runtime_run(DspRuntime *runtime, size_t max_cycles, bool *deferred);
size_t dsp_runtime_advance_idle_until_event(DspRuntime *runtime, size_t max_cycles);
void dsp_runtime_advance_idle(DspRuntime *runtime, size_t cycles);
bool dsp_runtime_is_running(const DspRuntime *runtime);
bool dsp_runtime_is_idle(const DspRuntime *runtime);
bool dsp_runtime_needs_core_catchup(const DspRuntime *runtime);
void dsp_runtime_wake(DspRuntime *runtime);
void dsp_runtime_request_reschedule(DspRuntime *runtime);
uint16_t dsp_runtime_shared_read(DspRuntime *runtime, uint16_t offset);
void dsp_runtime_shared_write(DspRuntime *runtime, uint16_t offset, uint16_t value);
uint64_t dsp_runtime_shared_read_bytes(DspRuntime *runtime, size_t offset, size_t size);
void dsp_runtime_shared_write_bytes(DspRuntime *runtime, size_t offset, uint64_t value, size_t size);
void dsp_runtime_set_request(DspRuntime *runtime, size_t index, bool level);
void dsp_runtime_set_input(DspRuntime *runtime, size_t index, bool level);
void dsp_runtime_commit_transmit(DspRuntime *runtime, int64_t idle_until_ns);
void dsp_runtime_set_gsm_signal(
    DspRuntime *runtime,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
);
uint16_t dsp_runtime_get_outputs(DspRuntime *runtime);
uint32_t dsp_runtime_get_pc(const DspRuntime *runtime);
uint16_t dsp_runtime_take_output_events(DspRuntime *runtime);
uint16_t dsp_runtime_get_comm(DspRuntime *runtime);
void dsp_runtime_set_comm(DspRuntime *runtime, uint16_t value);
void dsp_runtime_clear_comm(DspRuntime *runtime, uint16_t value);
uint16_t dsp_runtime_take_comm_clear(DspRuntime *runtime);
uint16_t dsp_runtime_get_mcu_semaphores(DspRuntime *runtime);
void dsp_runtime_request_mcu_semaphores(DspRuntime *runtime, uint16_t value);
void dsp_runtime_release_mcu_semaphores(DspRuntime *runtime, uint16_t value);

/* For the peripherals. */
uint32_t dsp_runtime_get_trace_pc(const DspRuntime *runtime);
uint16_t dsp_runtime_ram_read(DspRuntime *runtime, uint16_t address);
void dsp_runtime_ram_write(DspRuntime *runtime, uint16_t address, uint16_t value);
void dsp_runtime_set_page(DspRuntime *runtime, uint16_t page);
void dsp_runtime_set_core_disabled(DspRuntime *runtime, bool disabled);
void dsp_runtime_notify_comm(DspRuntime *runtime, uint16_t flags, bool set);
void dsp_runtime_request_exit(DspRuntime *runtime);

#endif
