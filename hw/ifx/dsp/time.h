/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_TIME_H
#define HW_IFX_DSP_TIME_H

#include "qemu/notify.h"
#include "qemu/timer.h"

typedef struct DspTime DspTime;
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
 * After a slice, the commit notifiers get a pointer to the time until which no signal from outside can come any more.
 */
struct DspTime {
    DspTimerList events;
    DspTimerList background;
    int64_t anchor_ns;
    uint32_t clock_hz;
    uint64_t cycles;
    void (*notify)(void *opaque);
    void *notify_opaque;
    NotifierList commit_notifiers;
};

void dsp_time_init(DspTime *time, void (*notify)(void *opaque), void *opaque);
void dsp_time_cleanup(DspTime *time);
void dsp_time_set_anchor(DspTime *time, int64_t position_ns, uint32_t clock_hz);
int64_t dsp_time_get_ns(const DspTime *time);
void dsp_time_advance(DspTime *time, size_t cycles);
size_t dsp_time_get_cycles_until_event(DspTime *time);
void dsp_time_commit(DspTime *time, int64_t until_ns);

#endif
