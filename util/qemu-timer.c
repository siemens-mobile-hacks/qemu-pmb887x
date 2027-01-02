/*
 * QEMU System Emulator
 *
 * Copyright (c) 2003-2008 Fabrice Bellard
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "qemu/lockable.h"
#include "system/cpu-timers.h"
#include "exec/icount.h"
#include "system/replay.h"
#include "system/cpus.h"
#include "hw/core/cpu.h"

#ifdef CONFIG_POSIX
#include <pthread.h>
#endif

#ifdef CONFIG_PPOLL
#include <poll.h>
#endif

#ifdef CONFIG_PRCTL_PR_SET_TIMERSLACK
#include <sys/prctl.h>
#endif

/***********************************************************/
/* timers */

typedef struct QEMUClock {
    /* We rely on BQL to protect the timerlists */
    QLIST_HEAD(, QEMUTimerList) timerlists;

    QEMUClockType type;
    bool enabled;
} QEMUClock;

QEMUTimerListGroup main_loop_tlg;
static QEMUClock qemu_clocks[QEMU_CLOCK_MAX];

/* A QEMUTimerList is a list of timers attached to a clock. More
 * than one QEMUTimerList can be attached to each clock, for instance
 * used by different AioContexts / threads. Each clock also has
 * a list of the QEMUTimerLists associated with it, in order that
 * reenabling the clock can call all the notifiers.
 */

struct QEMUTimerList {
    QEMUClock *clock;
    QemuMutex active_timers_lock;
    QEMUTimer *active_timers;
    QLIST_ENTRY(QEMUTimerList) list;
    QEMUTimerListNotifyCB *notify_cb;
    void *notify_opaque;

    /* Expiry of the timer whose callback is running, INT64_MAX if none. */
    int64_t running_expire;

    /*
     * With qemu_virtual_timers_on_vcpu, timers that a callback of this list
     * arms for no later than its clock and before the sorted list, in expire
     * order: they run right after it, with its clock.  Only BQL holders
     * touch them.
     */
    QEMUTimer *due_timers;
    int64_t running_time;
    /*
     * The timer whose callback runs, with the due timers it arms, and the
     * same timer when they arm it again: it stays out of the sorted list
     * until they return.
     */
    QEMUTimer *running_timer;
    QEMUTimer *rerun_timer;
    uint64_t rerun_epoch;

    /* lightweight method to mark the end of timerlist's running */
    QemuEvent timers_done_ev;
};

/**
 * qemu_clock_ptr:
 * @type: type of clock
 *
 * Translate a clock type into a pointer to QEMUClock object.
 *
 * Returns: a pointer to the QEMUClock object
 */
static inline QEMUClock *qemu_clock_ptr(QEMUClockType type)
{
    return &qemu_clocks[type];
}

static bool timer_expired_ns(const QEMUTimer *timer_head, int64_t current_time)
{
    return timer_head && (timer_head->expire_time <= current_time);
}

QEMUTimerList *timerlist_new(QEMUClockType type,
                             QEMUTimerListNotifyCB *cb,
                             void *opaque)
{
    QEMUTimerList *timer_list;
    QEMUClock *clock = qemu_clock_ptr(type);

    timer_list = g_new0(QEMUTimerList, 1);
    qemu_event_init(&timer_list->timers_done_ev, true);
    timer_list->clock = clock;
    timer_list->notify_cb = cb;
    timer_list->notify_opaque = opaque;
    timer_list->running_expire = INT64_MAX;
    qemu_mutex_init(&timer_list->active_timers_lock);
    QLIST_INSERT_HEAD(&clock->timerlists, timer_list, list);
    return timer_list;
}

void timerlist_free(QEMUTimerList *timer_list)
{
    assert(!timerlist_has_timers(timer_list));
    if (timer_list->clock) {
        QLIST_REMOVE(timer_list, list);
    }
    qemu_mutex_destroy(&timer_list->active_timers_lock);
    g_free(timer_list);
}

static void qemu_clock_init(QEMUClockType type, QEMUTimerListNotifyCB *notify_cb)
{
    QEMUClock *clock = qemu_clock_ptr(type);

    /* Assert that the clock of type TYPE has not been initialized yet. */
    assert(main_loop_tlg.tl[type] == NULL);

    clock->type = type;
    clock->enabled = (type == QEMU_CLOCK_VIRTUAL ? false : true);
    QLIST_INIT(&clock->timerlists);
    main_loop_tlg.tl[type] = timerlist_new(type, notify_cb, NULL);
}

bool qemu_virtual_timers_on_vcpu;
static __thread QEMUTimerList *running_timer_list;
static __thread int64_t virtual_clock_override = -1;
static __thread int64_t virtual_clock_running;
static __thread bool is_virtual_timers_thread;
/*
 * Expiry of the earliest main_loop_tlg virtual timer among the deferred ones
 * ahead of every eager one.
 */
static int64_t qemu_virtual_deferred_expire = INT64_MAX;
uint64_t qemu_virtual_deferred_epoch;
static bool qemu_virtual_has_horizons;
int64_t qemu_virtual_clock_cap = INT64_MAX;
int64_t qemu_virtual_clock_last;

static void timerlist_publish_cap(QEMUTimerList *timer_list)
{
    int64_t expire, deferred_expire;
    QEMUTimer *t;

    if (!qemu_virtual_timers_on_vcpu ||
        timer_list != main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL]) {
        return;
    }
    expire = timer_list->running_expire;
    deferred_expire = INT64_MAX;
    for (t = timer_list->active_timers; t; t = t->next) {
        if (t->horizon_time <= t->expire_time) {
            expire = MIN(expire, t->expire_time);
            break;
        }
        deferred_expire = MIN(deferred_expire, t->expire_time);
        expire = MIN(expire, t->horizon_time);
    }
    if (expire != INT64_MAX) {
        expire = MAX(expire, qatomic_read(&qemu_virtual_clock_last));
    }
    qatomic_set(&qemu_virtual_clock_cap, expire);
    qatomic_set(&qemu_virtual_deferred_expire, deferred_expire);
}

bool qemu_clock_use_for_deadline(QEMUClockType type)
{
    return !(icount_enabled() && (type == QEMU_CLOCK_VIRTUAL));
}

void qemu_clock_notify(QEMUClockType type)
{
    QEMUTimerList *timer_list;
    QEMUClock *clock = qemu_clock_ptr(type);
    QLIST_FOREACH(timer_list, &clock->timerlists, list) {
        timerlist_notify(timer_list);
    }
}

/* Disabling the clock will wait for related timerlists to stop
 * executing qemu_run_timers.  Thus, this functions should not
 * be used from the callback of a timer that is based on @clock.
 * Doing so would cause a deadlock.
 *
 * Caller should hold BQL.
 */
void qemu_clock_enable(QEMUClockType type, bool enabled)
{
    QEMUClock *clock = qemu_clock_ptr(type);
    QEMUTimerList *tl;
    bool old = clock->enabled;
    clock->enabled = enabled;
    if (enabled && !old) {
        qemu_clock_notify(type);
    } else if (!enabled && old) {
        QLIST_FOREACH(tl, &clock->timerlists, list) {
            qemu_event_wait(&tl->timers_done_ev);
        }
    }
}

bool timerlist_has_timers(QEMUTimerList *timer_list)
{
    return !!qatomic_read(&timer_list->active_timers);
}

bool qemu_clock_has_timers(QEMUClockType type)
{
    return timerlist_has_timers(
        main_loop_tlg.tl[type]);
}

bool timerlist_expired(QEMUTimerList *timer_list)
{
    int64_t expire_time = 0;

    if (!qatomic_read(&timer_list->active_timers)) {
        return false;
    }

    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        if (!timer_list->active_timers) {
            return false;
        }
        expire_time = timer_list->active_timers->expire_time;
    }

    return expire_time <= qemu_clock_get_ns(timer_list->clock->type);
}

bool qemu_clock_expired(QEMUClockType type)
{
    return timerlist_expired(
        main_loop_tlg.tl[type]);
}

/*
 * As above, but return -1 for no deadline, and do not cap to 2^32
 * as we know the result is always positive.
 */

int64_t timerlist_expire_time_ns(QEMUTimerList *timer_list)
{
    if (!qatomic_read(&timer_list->active_timers) ||
        !timer_list->clock->enabled) {
        return -1;
    }
    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        if (timer_list->active_timers) {
            return timer_list->active_timers->expire_time;
        }
    }
    return -1;
}

int64_t qemu_clock_expire_time_ns(QEMUClockType type)
{
    return timerlist_expire_time_ns(main_loop_tlg.tl[type]);
}

int64_t timerlist_deadline_ns(QEMUTimerList *timer_list)
{
    int64_t delta;
    int64_t expire_time = 0;

    if (!qatomic_read(&timer_list->active_timers)) {
        return -1;
    }

    if (!timer_list->clock->enabled) {
        return -1;
    }

    /* The active timers list may be modified before the caller uses our return
     * value but ->notify_cb() is called when the deadline changes.  Therefore
     * the caller should notice the change and there is no race condition.
     */
    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        if (!timer_list->active_timers) {
            return -1;
        }
        expire_time = timer_list->active_timers->expire_time;
    }

    delta = expire_time - qemu_clock_get_ns(timer_list->clock->type);

    if (delta <= 0) {
        return 0;
    }

    return delta;
}

/* Calculate the soonest deadline across all timerlists attached
 * to the clock. This is used for the icount timeout so we
 * ignore whether or not the clock should be used in deadline
 * calculations.
 */
int64_t qemu_clock_deadline_ns_all(QEMUClockType type, int attr_mask)
{
    int64_t deadline = -1;
    int64_t delta;
    int64_t expire_time;
    QEMUTimer *ts;
    QEMUTimerList *timer_list;
    QEMUClock *clock = qemu_clock_ptr(type);

    if (!clock->enabled) {
        return -1;
    }

    QLIST_FOREACH(timer_list, &clock->timerlists, list) {
        if (!qatomic_read(&timer_list->active_timers)) {
            continue;
        }
        qemu_mutex_lock(&timer_list->active_timers_lock);
        ts = timer_list->active_timers;
        /* Skip all external timers */
        while (ts && (ts->attributes & ~attr_mask)) {
            ts = ts->next;
        }
        if (!ts) {
            qemu_mutex_unlock(&timer_list->active_timers_lock);
            continue;
        }
        expire_time = ts->expire_time;
        qemu_mutex_unlock(&timer_list->active_timers_lock);

        delta = expire_time - qemu_clock_get_ns(type);
        if (delta <= 0) {
            delta = 0;
        }
        deadline = qemu_soonest_timeout(deadline, delta);
    }
    return deadline;
}

void timerlist_notify(QEMUTimerList *timer_list)
{
    if (timer_list->notify_cb) {
        timer_list->notify_cb(timer_list->notify_opaque, timer_list->clock->type);
    } else {
        qemu_notify_event();
    }
}

/* Transition function to convert a nanosecond timeout to ms
 * This is used where a system does not support ppoll
 */
int qemu_timeout_ns_to_ms(int64_t ns)
{
    int64_t ms;
    if (ns < 0) {
        return -1;
    }

    if (!ns) {
        return 0;
    }

    /* Always round up, because it's better to wait too long than to wait too
     * little and effectively busy-wait
     */
    ms = DIV_ROUND_UP(ns, SCALE_MS);

    /* To avoid overflow problems, limit this to 2^31, i.e. approx 25 days */
    return MIN(ms, INT32_MAX);
}


/* qemu implementation of g_poll which uses a nanosecond timeout but is
 * otherwise identical to g_poll
 */
int qemu_poll_ns(GPollFD *fds, guint nfds, int64_t timeout)
{
#ifdef CONFIG_PPOLL
    if (timeout < 0) {
        return ppoll((struct pollfd *)fds, nfds, NULL, NULL);
    } else {
        struct timespec ts;
        int64_t tvsec = timeout / 1000000000LL;
        /* Avoid possibly overflowing and specifying a negative number of
         * seconds, which would turn a very long timeout into a busy-wait.
         */
        if (tvsec > (int64_t)INT32_MAX) {
            tvsec = INT32_MAX;
        }
        ts.tv_sec = tvsec;
        ts.tv_nsec = timeout % 1000000000LL;
        return ppoll((struct pollfd *)fds, nfds, &ts, NULL);
    }
#else
    return g_poll(fds, nfds, qemu_timeout_ns_to_ms(timeout));
#endif
}


void timer_init_full(QEMUTimer *ts,
                     QEMUTimerListGroup *timer_list_group, QEMUClockType type,
                     int scale, int attributes,
                     QEMUTimerCB *cb, void *opaque)
{
    if (!timer_list_group) {
        timer_list_group = &main_loop_tlg;
    }
    ts->timer_list = timer_list_group->tl[type];
    ts->cb = cb;
    ts->opaque = opaque;
    ts->scale = scale;
    ts->attributes = attributes;
    ts->expire_time = -1;
    ts->horizon_time = -1;
}

void timer_deinit(QEMUTimer *ts)
{
    assert(ts->expire_time == -1);
    ts->timer_list = NULL;
}

static bool timer_is_behind(int64_t expire_time)
{
    return virtual_clock_override >= 0 && expire_time < virtual_clock_running;
}

static bool timer_del_due(QEMUTimerList *timer_list, QEMUTimer *ts)
{
    for (QEMUTimer **pt = &timer_list->due_timers; *pt; pt = &(*pt)->next) {
        if (*pt == ts) {
            *pt = ts->next;
            ts->next = NULL;
            return true;
        }
    }
    return false;
}

static void timer_del_locked(QEMUTimerList *timer_list, QEMUTimer *ts)
{
    QEMUTimer **pt, *t;
    bool is_after_eager = false;

#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): only linked timers have a
     * non-negative deadline, including due and rerun timers. */
    if (ts->expire_time < 0) {
        return;
    }
#endif
    ts->expire_time = -1;
    if (timer_del_due(timer_list, ts)) {
        return;
    }
    if (timer_list->rerun_timer == ts) {
        timer_list->rerun_timer = NULL;
        return;
    }
    pt = &timer_list->active_timers;
    for(;;) {
        t = *pt;
        if (!t)
            break;
        if (t == ts) {
            qatomic_set(pt, t->next);
            if (!is_after_eager) {
                timerlist_publish_cap(timer_list);
            }
            break;
        }
        is_after_eager |= t->horizon_time <= t->expire_time;
        pt = &t->next;
    }
}

static void timer_fire(CPUState *cpu, run_on_cpu_data data)
{
    QEMUTimer *t = data.host_ptr;

    t->cb(t->opaque);
}

static bool timer_mod_ns_locked(QEMUTimerList *timer_list,
                                QEMUTimer *ts, int64_t expire_time)
{
    QEMUTimer **pt, *t;
    bool is_after_eager = false;

    /*
     * Normally during record-replay virtual clock timers and CPU work are
     * deterministically ordered. This is because the virtual clock can be
     * advanced only by instructions running on a CPU.
     *
     * A notable exception are timers that are armed already expired. Their
     * expiration is not constrained by instruction execution, and, therefore,
     * their ordering relative to CPU work is affected by what the
     * record-replay thread is doing when they are armed. This introduces
     * non-determinism.
     *
     * Convert such timers to CPU work in order to avoid it.
     */
    if (replay_mode != REPLAY_MODE_NONE &&
        timer_list->clock->type == QEMU_CLOCK_VIRTUAL &&
        !(ts->attributes & QEMU_TIMER_ATTR_EXTERNAL) &&
        expire_time <= qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL)) {
        async_run_on_cpu(first_cpu, timer_fire,
                         RUN_ON_CPU_HOST_PTR(ts));
        return false;
    }

    /* add the timer in the sorted list */
    pt = &timer_list->active_timers;
    for (;;) {
        t = *pt;
        if (!timer_expired_ns(t, expire_time)) {
            break;
        }
        is_after_eager |= t->horizon_time <= t->expire_time;
        pt = &t->next;
    }
    ts->expire_time = MAX(expire_time, 0);
    ts->next = *pt;
    qatomic_set(pt, ts);
    /* Behind deferred timers only, it may still bring the deadline forward */
    if (!is_after_eager) {
        timerlist_publish_cap(timer_list);
    }

    return !is_after_eager;
}

static void timerlist_rearm(QEMUTimerList *timer_list)
{
    timerlist_notify(timer_list);
}

/* stop a timer, but do not dealloc it */
void timer_del(QEMUTimer *ts)
{
    QEMUTimerList *timer_list = ts->timer_list;

    if (timer_list) {
        qemu_mutex_lock(&timer_list->active_timers_lock);
        timer_del_locked(timer_list, ts);
        qemu_mutex_unlock(&timer_list->active_timers_lock);
    }
}

/*
 * Inserts @ts into the due timers in expire order if it comes no later than
 * the running callback and before the sorted list.
 */
static bool timer_arm_due(QEMUTimerList *timer_list, QEMUTimer *ts,
                          int64_t expire_time)
{
    QEMUTimer **pt = &timer_list->due_timers;
    QEMUTimer *head;

    if (expire_time > timer_list->running_time) {
        return false;
    }
    if (timer_pending(ts) && !timer_del_due(timer_list, ts)) {
        timer_del(ts);
    }
    head = qatomic_read(&timer_list->active_timers);
    if (head && head->expire_time <= expire_time) {
        return false;
    }
    while (*pt && (*pt)->expire_time <= expire_time) {
        pt = &(*pt)->next;
    }
    ts->expire_time = MAX(expire_time, 0);
    ts->horizon_time = -1;
    ts->next = *pt;
    *pt = ts;
    return true;
}

static void timer_mod_horizon_ns(QEMUTimer *ts, int64_t expire_time,
                                 int64_t horizon_time)
{
    QEMUTimerList *timer_list = ts->timer_list;
    bool is_lagging = timer_is_behind(expire_time);
    bool rearm;

    if (timer_list == running_timer_list &&
        timer_arm_due(timer_list, ts, expire_time)) {
        return;
    }
    if (timer_list == running_timer_list && ts == timer_list->running_timer &&
        !timer_pending(ts)) {
        ts->expire_time = MAX(expire_time, 0);
        ts->horizon_time = horizon_time;
        ts->is_lagging = is_lagging;
        timer_list->rerun_timer = ts;
        timer_list->rerun_epoch = qemu_virtual_deferred_epoch;
        return;
    }

    qemu_mutex_lock(&timer_list->active_timers_lock);
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): a pending virtual timer already
     * last among ties would be reinserted in exactly the same position.
     * Keep rearm notification for the head. A deferred prefix, replay,
     * and timers being delivered take the normal path. */
    if (qemu_virtual_timers_on_vcpu && is_virtual_timers_thread &&
        timer_list == main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL] &&
        !running_timer_list && replay_mode == REPLAY_MODE_NONE &&
        expire_time >= 0 && ts->expire_time == expire_time &&
        ts->horizon_time == horizon_time &&
        (!ts->next || ts->next->expire_time > expire_time) &&
        timer_list->active_timers &&
        timer_list->active_timers->horizon_time <=
            timer_list->active_timers->expire_time) {
        ts->is_lagging = is_lagging;
        rearm = ts == timer_list->active_timers;
        if (rearm) {
            timerlist_publish_cap(timer_list);
        }
        qemu_mutex_unlock(&timer_list->active_timers_lock);
        if (rearm) {
            timerlist_rearm(timer_list);
        }
        return;
    }
#endif
    ts->horizon_time = horizon_time;
    ts->is_lagging = is_lagging;
    timer_del_locked(timer_list, ts);
    rearm = timer_mod_ns_locked(timer_list, ts, expire_time);
    qemu_mutex_unlock(&timer_list->active_timers_lock);

    if (rearm) {
        timerlist_rearm(timer_list);
    }
}

/* modify the current timer so that it will be fired when current_time
   >= expire_time. The corresponding callback will be called. */
void timer_mod_ns(QEMUTimer *ts, int64_t expire_time)
{
    timer_mod_horizon_ns(ts, expire_time, -1);
}

void timer_mod_deferred_ns(QEMUTimer *ts, int64_t expire_time,
                           int64_t horizon_time)
{
    bool is_deferrable = qemu_virtual_timers_on_vcpu &&
                         ts->timer_list == main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL];
    int64_t horizon = is_deferrable ? MAX(horizon_time, expire_time) : -1;

    if (horizon > expire_time) {
        qatomic_set(&qemu_virtual_has_horizons, true);
    }
    if (ts->expire_time == expire_time && ts->horizon_time == horizon) {
        return;
    }
    timer_mod_horizon_ns(ts, expire_time, horizon);
}

/* modify the current timer so that it will be fired when current_time
   >= expire_time or the current deadline, whichever comes earlier.
   The corresponding callback will be called. */
void timer_mod_anticipate_ns(QEMUTimer *ts, int64_t expire_time)
{
    QEMUTimerList *timer_list = ts->timer_list;
    bool rearm = false;

    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        if (ts->expire_time == -1 || ts->expire_time > expire_time) {
            if (ts->expire_time != -1) {
                timer_del_locked(timer_list, ts);
            }
            ts->horizon_time = -1;
            ts->is_lagging = timer_is_behind(expire_time);
            rearm = timer_mod_ns_locked(timer_list, ts, expire_time);
        } else {
            rearm = false;
        }
    }
    if (rearm) {
        timerlist_rearm(timer_list);
    }
}

void timer_mod(QEMUTimer *ts, int64_t expire_time)
{
    timer_mod_ns(ts, expire_time * ts->scale);
}

void timer_mod_anticipate(QEMUTimer *ts, int64_t expire_time)
{
    timer_mod_anticipate_ns(ts, expire_time * ts->scale);
}

bool timer_pending(const QEMUTimer *ts)
{
    return ts->expire_time >= 0;
}

bool timer_expired(const QEMUTimer *timer_head, int64_t current_time)
{
    return timer_expired_ns(timer_head, current_time * timer_head->scale);
}

static bool timer_runs_at_expiry(const QEMUTimer *ts)
{
    return ts->horizon_time > ts->expire_time || ts->is_lagging ||
           (ts->attributes & QEMU_TIMER_ATTR_EXACT);
}

/*
 * The timer its callback armed again, if it runs right away: no other timer
 * comes first.  Otherwise it goes into the sorted list.
 */
static QEMUTimer *timerlist_take_rerun(QEMUTimerList *timer_list,
                                       int64_t current_time)
{
    QEMUTimer *ts;
    bool rearm = false;

    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        QEMUTimer *head = timer_list->active_timers;

        ts = timer_list->rerun_timer;
        if (!ts) {
            return NULL;
        }
        timer_list->rerun_timer = NULL;
        if (ts->expire_time <= current_time &&
            (!head || ts->expire_time < head->expire_time)) {
            timer_list->running_expire = ts->expire_time;
            timerlist_publish_cap(timer_list);
            return ts;
        }
        if (timer_list->rerun_epoch != qemu_virtual_deferred_epoch) {
            ts->horizon_time = -1;
        }
        rearm = timer_mod_ns_locked(timer_list, ts, ts->expire_time);
    }
    if (rearm) {
        timerlist_rearm(timer_list);
    }
    return NULL;
}

/*
 * Runs @timer, which expired at @expire_time, then the timers its callback
 * arms for no later than its time, then @timer again while it is armed again
 * and comes first.  A deferred, lagging or exact timer sees the virtual clock at
 * its own expiry, unless an earlier callback of the pass saw a later clock; the
 * due timers see the clock of @timer.
 */
static void timerlist_run_with_due(QEMUTimerList *timer_list,
                                   QEMUTimer *timer, int64_t current_time,
                                   int64_t expire_time, bool is_late)
{
    QEMUTimer *ts;

    running_timer_list = timer_list;
    virtual_clock_running = current_time;
    while (timer) {
        timer_list->running_timer = timer;
        timer_list->running_time = is_late ?
            MAX(expire_time, timer_list->running_time) :
            cpus_get_virtual_clock();
        virtual_clock_override = is_late ? timer_list->running_time : -1;
        timer->cb(timer->opaque);
        while ((ts = timer_list->due_timers)) {
            timer_list->due_timers = ts->next;
            ts->next = NULL;
            ts->expire_time = -1;
            ts->cb(ts->opaque);
        }
        timer_list->running_timer = NULL;

        timer = timerlist_take_rerun(timer_list, current_time);
        if (timer) {
            expire_time = timer->expire_time;
            is_late = timer_runs_at_expiry(timer);
            timer->expire_time = -1;
            timer->horizon_time = -1;
        }
    }
    virtual_clock_override = -1;
    running_timer_list = NULL;
}

bool timerlist_run_timers_until(QEMUTimerList *timer_list,
                                const int64_t *until)
{
    QEMUTimer *ts;
    int64_t current_time;
    bool progress = false;
    QEMUTimerCB *cb;
    void *opaque;
    int64_t expire_time;
    bool is_late;

    if (!qatomic_read(&timer_list->active_timers)) {
        return false;
    }
    if (qemu_virtual_timers_on_vcpu &&
        timer_list == main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL]) {
        int64_t now = until ? *until : qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

        if (now < qatomic_load_acquire(&qemu_virtual_clock_cap) &&
            now < qatomic_read(&qemu_virtual_deferred_expire)) {
            return false;
        }
    }

    qemu_event_reset(&timer_list->timers_done_ev);
    if (!timer_list->clock->enabled) {
        goto out;
    }

    switch (timer_list->clock->type) {
    case QEMU_CLOCK_REALTIME:
        break;
    default:
    case QEMU_CLOCK_VIRTUAL:
        break;
    case QEMU_CLOCK_HOST:
        if (!replay_checkpoint(CHECKPOINT_CLOCK_HOST)) {
            goto out;
        }
        break;
    case QEMU_CLOCK_VIRTUAL_RT:
        if (!replay_checkpoint(CHECKPOINT_CLOCK_VIRTUAL_RT)) {
            goto out;
        }
        break;
    }

    /*
     * Extract expired timers from active timers list and process them.
     *
     * In rr mode we need "filtered" checkpointing for virtual clock.  The
     * checkpoint must be recorded/replayed before processing any non-EXTERNAL timer,
     * and that must only be done once since the clock value stays the same. Because
     * non-EXTERNAL timers may appear in the timers list while it being processed,
     * the checkpoint can be issued at a time until no timers are left and we are
     * done".
     */
    current_time = until ? *until : qemu_clock_get_ns(timer_list->clock->type);
    timer_list->running_time = -1;
    qemu_mutex_lock(&timer_list->active_timers_lock);
    while ((ts = timer_list->active_timers)) {
        if (!timer_expired_ns(ts, current_time)) {
            /* No expired timers left.  The checkpoint can be skipped
             * if no timers fired or they were all external.
             */
            break;
        }
        /* Checkpoint for virtual clock is redundant in cases where
         * it's being triggered with only non-EXTERNAL timers, because
         * these timers don't change guest state directly.
         */
        if (replay_mode != REPLAY_MODE_NONE
            && timer_list->clock->type == QEMU_CLOCK_VIRTUAL
            && !(ts->attributes & QEMU_TIMER_ATTR_EXTERNAL)
            && !replay_checkpoint(CHECKPOINT_CLOCK_VIRTUAL)) {
            qemu_mutex_unlock(&timer_list->active_timers_lock);
            goto out;
        }

        /* remove timer from the list before calling the callback */
        timer_list->active_timers = ts->next;
        timer_list->running_expire = ts->expire_time;
        timerlist_publish_cap(timer_list);
        expire_time = ts->expire_time;
        is_late = timer_runs_at_expiry(ts);
        ts->next = NULL;
        ts->expire_time = -1;
        ts->horizon_time = -1;
        cb = ts->cb;
        opaque = ts->opaque;

        /* run the callback (the timer list can be modified) */
        qemu_mutex_unlock(&timer_list->active_timers_lock);
        if (qemu_virtual_timers_on_vcpu &&
            timer_list == main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL]) {
            timerlist_run_with_due(timer_list, ts, current_time, expire_time,
                                   is_late);
        } else {
            cb(opaque);
        }
        qemu_mutex_lock(&timer_list->active_timers_lock);
        timer_list->running_expire = INT64_MAX;
        timerlist_publish_cap(timer_list);

        progress = true;
    }
    qemu_mutex_unlock(&timer_list->active_timers_lock);

out:
    qemu_event_set(&timer_list->timers_done_ev);
    return progress;
}

bool timerlist_run_timers(QEMUTimerList *timer_list)
{
    return timerlist_run_timers_until(timer_list, NULL);
}

static bool qemu_clock_is_guest_access(void)
{
    return !running_timer_list && is_virtual_timers_thread && bql_locked();
}

static void qemu_clock_run_deferred(void)
{
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (now > qatomic_read(&qemu_virtual_deferred_expire)) {
        int64_t until = now - 1;

        timerlist_run_timers_until(main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL],
                                   &until);
    }
}

static void qemu_clock_withdraw_horizons(void)
{
    QEMUTimerList *timer_list = main_loop_tlg.tl[QEMU_CLOCK_VIRTUAL];

    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        for (QEMUTimer *t = timer_list->active_timers; t; t = t->next) {
            t->horizon_time = -1;
        }
        timerlist_publish_cap(timer_list);
    }
    qatomic_set(&qemu_virtual_has_horizons, false);
    qemu_virtual_deferred_epoch++;
    timerlist_rearm(timer_list);
}

void qemu_clock_catch_up(void)
{
    if (unlikely(qatomic_read(&qemu_virtual_deferred_expire) != INT64_MAX) &&
        qemu_clock_is_guest_access()) {
        qemu_clock_run_deferred();
    }
}

void qemu_clock_revoke_deferred(void)
{
    if (unlikely(qatomic_read(&qemu_virtual_has_horizons)) &&
        qemu_clock_is_guest_access()) {
        qemu_clock_revoke_deferred_cb(NULL);
    }
}

void qemu_clock_set_virtual_timers_thread(void)
{
    is_virtual_timers_thread = true;
}

void qemu_clock_revoke_deferred_cb(void *opaque)
{
    if (!qatomic_read(&qemu_virtual_has_horizons)) {
        return;
    }
    if (qemu_clock_is_guest_access()) {
        qemu_clock_run_deferred();
    }
    qemu_clock_withdraw_horizons();
}

bool qemu_clock_is_catching_up(void)
{
    return virtual_clock_override >= 0 &&
           virtual_clock_override < cpus_get_virtual_clock() &&
           !(running_timer_list->running_timer->attributes & QEMU_TIMER_ATTR_EXACT);
}

int64_t qemu_clock_get_batch_end_ns(void)
{
    QEMUTimerList *timer_list = running_timer_list;
    int64_t end_ns = virtual_clock_running;

    if (!timer_list) {
        return qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    }
    if (timer_list->due_timers) {
        end_ns = MIN(end_ns, timer_list->due_timers->expire_time - 1);
    }
    WITH_QEMU_LOCK_GUARD(&timer_list->active_timers_lock) {
        QEMUTimer *head = timer_list->active_timers;

        if (head) {
            end_ns = MIN(end_ns, head->expire_time - 1);
        }
    }
    return end_ns;
}

bool qemu_clock_run_timers(QEMUClockType type)
{
    return timerlist_run_timers(main_loop_tlg.tl[type]);
}

void timerlistgroup_init(QEMUTimerListGroup *tlg,
                         QEMUTimerListNotifyCB *cb, void *opaque)
{
    QEMUClockType type;
    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        tlg->tl[type] = timerlist_new(type, cb, opaque);
    }
}

void timerlistgroup_deinit(QEMUTimerListGroup *tlg)
{
    QEMUClockType type;
    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        timerlist_free(tlg->tl[type]);
    }
}

bool timerlistgroup_run_timers(QEMUTimerListGroup *tlg)
{
    QEMUClockType type;
    bool progress = false;
    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        progress |= timerlist_run_timers(tlg->tl[type]);
    }
    return progress;
}

static bool main_loop_runs_timers(QEMUClockType type)
{
    return qemu_clock_use_for_deadline(type) &&
           !(qemu_virtual_timers_on_vcpu && type == QEMU_CLOCK_VIRTUAL);
}

int64_t timerlistgroup_deadline_ns(QEMUTimerListGroup *tlg)
{
    int64_t deadline = -1;
    QEMUClockType type;
    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        bool runs = qemu_clock_use_for_deadline(type);

        if (tlg == &main_loop_tlg) {
            runs = main_loop_runs_timers(type);
        }
        if (runs) {
            deadline = qemu_soonest_timeout(deadline,
                                            timerlist_deadline_ns(tlg->tl[type]));
        }
    }
    return deadline;
}

int64_t qemu_clock_get_ns(QEMUClockType type)
{
    switch (type) {
    case QEMU_CLOCK_REALTIME:
        return get_clock();
    default:
    case QEMU_CLOCK_VIRTUAL:
        if (unlikely(virtual_clock_override >= 0)) {
            return virtual_clock_override;
        }
        return cpus_get_virtual_clock();
    case QEMU_CLOCK_HOST:
        return REPLAY_CLOCK(REPLAY_CLOCK_HOST, get_clock_realtime());
    case QEMU_CLOCK_VIRTUAL_RT:
        return REPLAY_CLOCK(REPLAY_CLOCK_VIRTUAL_RT, cpu_get_clock());
    }
}

static void qemu_virtual_clock_set_ns(int64_t time)
{
    return cpus_set_virtual_clock(time);
}

void qemu_init_clocks(QEMUTimerListNotifyCB *notify_cb)
{
    QEMUClockType type;
    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        qemu_clock_init(type, notify_cb);
    }

#ifdef CONFIG_PRCTL_PR_SET_TIMERSLACK
    prctl(PR_SET_TIMERSLACK, 1, 0, 0, 0);
#endif
}

uint64_t timer_expire_time_ns(const QEMUTimer *ts)
{
    return timer_pending(ts) ? ts->expire_time : -1;
}

bool qemu_clock_run_all_timers(void)
{
    bool progress = false;
    QEMUClockType type;

    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        if (main_loop_runs_timers(type)) {
            progress |= qemu_clock_run_timers(type);
        }
    }

    return progress;
}

int64_t qemu_clock_advance_virtual_time(int64_t dest)
{
    int64_t clock = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    AioContext *aio_context;
    aio_context = qemu_get_aio_context();
    while (clock < dest) {
        int64_t deadline = qemu_clock_deadline_ns_all(QEMU_CLOCK_VIRTUAL,
                                                      QEMU_TIMER_ATTR_ALL);
        int64_t warp = qemu_soonest_timeout(dest - clock, deadline);

        qemu_virtual_clock_set_ns(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + warp);

        qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
        timerlist_run_timers(aio_context->tlg.tl[QEMU_CLOCK_VIRTUAL]);
        clock = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    }
    qemu_clock_notify(QEMU_CLOCK_VIRTUAL);

    return clock;
}
