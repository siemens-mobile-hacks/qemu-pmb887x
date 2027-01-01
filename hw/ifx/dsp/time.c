/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/host-utils.h"

#include "hw/ifx/dsp/time.h"

static void dsp_time_background_changed(void *opaque, QEMUClockType type) {
    DspTime *time = opaque;

    if (type == QEMU_CLOCK_VIRTUAL)
        time->background.changed = true;
}

static void dsp_time_events_changed(void *opaque, QEMUClockType type) {
    DspTime *time = opaque;

    if (type != QEMU_CLOCK_VIRTUAL)
        return;
    time->events.changed = true;
    time->stop_core(time->core_opaque);
}

void dsp_time_attach_core(DspTime *time, void (*stop_core)(void *opaque), void *opaque, const uint32_t *pc) {
    time->stop_core = stop_core;
    time->core_opaque = opaque;
    time->core_pc = pc;
}

int64_t dsp_time_get_ns(const DspTime *time) {
    if (time->clock_hz == 0)
        return time->anchor_ns;
    return time->anchor_ns + muldiv64(time->cycles, NANOSECONDS_PER_SECOND, time->clock_hz);
}

void dsp_time_set_clock(DspTime *time, int64_t position_ns, uint32_t clock_hz) {
    time->anchor_ns = position_ns;
    time->clock_hz = clock_hz;
    time->cycles = 0;
    time->events.changed = true;
    time->background.changed = true;
}

void dsp_time_set_position(DspTime *time, int64_t position_ns) {
    dsp_time_set_clock(time, position_ns, time->clock_hz);
    notifier_list_notify(&time->position_notifiers, NULL);
}

static uint64_t dsp_time_get_next_cycles(DspTime *time, DspTimerList *list) {
    if (!list->changed)
        return list->next_cycles;

    int64_t expire_ns = timerlist_expire_time_ns(list->group.tl[QEMU_CLOCK_VIRTUAL]);

    list->changed = false;
    if (expire_ns < 0 || time->clock_hz == 0) {
        list->next_cycles = UINT64_MAX;
    } else {
        uint64_t delay_ns = MAX(expire_ns - time->anchor_ns, 0);

        list->next_cycles = muldiv64_round_up(delay_ns, time->clock_hz, NANOSECONDS_PER_SECOND);
    }
    return list->next_cycles;
}

static void dsp_time_run_timers(DspTime *time, DspTimerList *list) {
    int64_t position_ns = dsp_time_get_ns(time);

    timerlist_run_timers_until(list->group.tl[QEMU_CLOCK_VIRTUAL], &position_ns);
    list->changed = true;
}

void dsp_time_advance(DspTime *time, size_t cycles) {
    uint64_t target_cycles = time->cycles + cycles;
    uint64_t next_cycles;

    while ((next_cycles = dsp_time_get_next_cycles(time, &time->events)) <= target_cycles) {
        time->cycles = MAX(time->cycles, next_cycles);
        dsp_time_run_timers(time, &time->events);
    }
    time->cycles = target_cycles;
    if (dsp_time_get_next_cycles(time, &time->background) <= target_cycles)
        dsp_time_run_timers(time, &time->background);
}

size_t dsp_time_get_cycles_until_event(DspTime *time) {
    uint64_t next_cycles = dsp_time_get_next_cycles(time, &time->events);

    if (next_cycles == UINT64_MAX)
        return SIZE_MAX;
    return next_cycles > time->cycles ? next_cycles - time->cycles : 0;
}

void dsp_time_end_slice(DspTime *time) {
    time->slice_ended = true;
    time->stop_core(time->core_opaque);
}

bool dsp_time_take_slice_end(DspTime *time) {
    bool slice_ended = time->slice_ended;

    time->slice_ended = false;
    return slice_ended;
}

void dsp_time_commit(DspTime *time, int64_t until_ns) {
    notifier_list_notify(&time->commit_notifiers, &until_ns);
}

bool dsp_time_is_busy(DspTime *time) {
    bool busy = false;

    notifier_list_notify(&time->busy_notifiers, &busy);
    return busy;
}

static void dsp_time_init(Object *obj) {
    DspTime *time = IFX_DSP_TIME(obj);

    time->events.changed = true;
    time->background.changed = true;
    notifier_list_init(&time->position_notifiers);
    notifier_list_init(&time->commit_notifiers);
    notifier_list_init(&time->busy_notifiers);
    timerlistgroup_init(&time->events.group, dsp_time_events_changed, time);
    timerlistgroup_init(&time->background.group, dsp_time_background_changed, time);
}

static void dsp_time_finalize(Object *obj) {
    DspTime *time = IFX_DSP_TIME(obj);

    timerlistgroup_deinit(&time->events.group);
    timerlistgroup_deinit(&time->background.group);
}

static const TypeInfo dsp_time_info = {
    .name = TYPE_IFX_DSP_TIME,
    .parent = TYPE_OBJECT,
    .instance_size = sizeof(DspTime),
    .instance_init = dsp_time_init,
    .instance_finalize = dsp_time_finalize,
};

static void dsp_time_register_types(void) {
    type_register_static(&dsp_time_info);
}
type_init(dsp_time_register_types)
