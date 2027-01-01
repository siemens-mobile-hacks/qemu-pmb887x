/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_CORE_H
#define HW_IFX_DSP_CORE_H

#include <stdbool.h>

#include "hw/ifx/dsp/peripheral.h"

IfxDspCore *dsp_core_create(
    Object *parent,
    CPUState *runner,
    const IfxDspConfig *config,
    const uint8_t *program_rom,
    const uint8_t *data_rom,
    void *device_opaque,
    void (*notify_activity)(void *opaque),
    void (*notify_comm)(void *opaque, uint16_t flags, bool set),
    IfxDspExt *ext,
    const DebugChannel *dbg,
    Error **errp
);
void dsp_core_destroy(IfxDspCore *core);
void dsp_core_reset(IfxDspCore *core);
void dsp_core_set_position(IfxDspCore *core, int64_t position_ns);
void dsp_core_set_clocks(IfxDspCore *core, const DspClocks *clocks, int64_t position_ns);
void dsp_core_set_clock_divider(IfxDspCore *core, uint32_t divider);
size_t dsp_core_run(IfxDspCore *core, size_t max_cycles, bool *deferred);
size_t dsp_core_advance_idle_until_event(IfxDspCore *core, size_t max_cycles);
void dsp_core_advance_idle(IfxDspCore *core, size_t cycles);
bool dsp_core_is_running(const IfxDspCore *core);
bool dsp_core_is_idle(const IfxDspCore *core);
bool dsp_core_needs_core_catchup(const IfxDspCore *core);
void dsp_core_wake(IfxDspCore *core);
void dsp_core_request_reschedule(IfxDspCore *core);
uint16_t dsp_core_shared_read(IfxDspCore *core, uint16_t offset);
void dsp_core_shared_write(IfxDspCore *core, uint16_t offset, uint16_t value);
uint64_t dsp_core_shared_read_bytes(IfxDspCore *core, size_t offset, size_t size);
void dsp_core_shared_write_bytes(IfxDspCore *core, size_t offset, uint64_t value, size_t size);
void dsp_core_commit(IfxDspCore *core, int64_t idle_until_ns);
uint32_t dsp_core_get_pc(const IfxDspCore *core);
uint16_t dsp_core_get_comm(IfxDspCore *core);
void dsp_core_set_comm(IfxDspCore *core, uint16_t value);
void dsp_core_clear_comm(IfxDspCore *core, uint16_t value);
uint16_t dsp_core_take_comm_clear(IfxDspCore *core);
uint16_t dsp_core_get_mcu_semaphores(IfxDspCore *core);
void dsp_core_request_mcu_semaphores(IfxDspCore *core, uint16_t value);
void dsp_core_release_mcu_semaphores(IfxDspCore *core, uint16_t value);

/* For the peripherals. */
uint32_t dsp_core_get_trace_pc(const IfxDspCore *core);
uint16_t dsp_core_ram_read(IfxDspCore *core, uint16_t address);
void dsp_core_ram_write(IfxDspCore *core, uint16_t address, uint16_t value);
void dsp_core_set_page(IfxDspCore *core, uint16_t page);
void dsp_core_set_core_disabled(IfxDspCore *core, bool disabled);
void dsp_core_notify_comm(IfxDspCore *core, uint16_t flags, bool set);
void dsp_core_request_exit(IfxDspCore *core);

#endif
