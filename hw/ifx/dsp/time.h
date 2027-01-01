/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_TIME_H
#define HW_IFX_DSP_TIME_H

#include "qemu/notify.h"
#include "qemu/timer.h"
#include "qom/object.h"

#define TYPE_IFX_DSP_TIME "ifx-dsp-time"
OBJECT_DECLARE_SIMPLE_TYPE(DspTime, IFX_DSP_TIME)

typedef struct DspTimerList DspTimerList;

struct DspTimerList {
    QEMUTimerListGroup group;
    uint64_t next_cycles;
    bool changed;
};

/*
 * The DSP executes in slices while QEMU_CLOCK_VIRTUAL stands still.  Its position is the virtual time of the cycle it
 * has reached, dsp_time_get_ns(); the timers of its peripherals expire at that position, between the instructions of the
 * slice.  Everything outside the DSP keeps reading QEMU_CLOCK_VIRTUAL.
 *
 * An event timer ends the slice at its cycle, for changes that the program must see on time without reading a register.
 * A background timer runs when the slice stops for another reason, for data that moves all the time.
 *
 * The notifiers of a peripheral run
 * - after the position was set (position_notifiers),
 * - after a slice, with a pointer to the time until which no signal from outside can come any more (commit_notifiers),
 * - with a pointer to a bool, which a peripheral with a transfer or calculation in progress sets (busy_notifiers).
 */
struct DspTime {
    Object parent_obj;
    DspTimerList events;
    DspTimerList background;
    int64_t anchor_ns;
    uint32_t clock_hz;
    uint64_t cycles;
    bool slice_ended;
    void (*stop_core)(void *opaque);
    void *core_opaque;
    /* Where the program accesses a peripheral, for the trace. */
    const uint32_t *core_pc;
    NotifierList position_notifiers;
    NotifierList commit_notifiers;
    NotifierList busy_notifiers;
};

void dsp_time_attach_core(DspTime *time, void (*stop_core)(void *opaque), void *opaque, const uint32_t *pc);
void dsp_time_set_position(DspTime *time, int64_t position_ns);
void dsp_time_set_clock(DspTime *time, int64_t position_ns, uint32_t clock_hz);
int64_t dsp_time_get_ns(const DspTime *time);
void dsp_time_advance(DspTime *time, size_t cycles);
size_t dsp_time_get_cycles_until_event(DspTime *time);
/* For a change that the MCU must see before the program goes on. */
void dsp_time_end_slice(DspTime *time);
bool dsp_time_take_slice_end(DspTime *time);
void dsp_time_commit(DspTime *time, int64_t until_ns);
bool dsp_time_is_busy(DspTime *time);

#endif
