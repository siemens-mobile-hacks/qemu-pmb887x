/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

/* Measured on a W2182: the codes of PWM_NOML_FAST_COND and PWM_FAST_NOML_COND that react to these events, as masks. */
#define ENTER_FAST_ON_WORK 0x05D0
#define ENTER_FAST_ON_ACCESS 0x0010
#define HOLD_FAST_ON_WORK 0x0585

/* Measured on a W2182: the fixed part of the delay between an access and the automatic Suspend. */
#define AUTO_SUSPEND_CLOCKS 900
/*
 * Measured on a W2182: an access that changes the mode still reads the old one in STATUS, and Turbo starts with Fast. A
 * write of another mode shows at once.
 */
#define REPORT_DELAY_CLOCKS 32

#define WAKEUP_IGNORES_STATUS_PORT (1u << W218X_PWRMGT_CNTL_PWM_WAKEUP_COND_SHIFT)

static int64_t power_clocks_to_ns(W218xState *s, uint32_t clocks) {
    return muldiv64(clocks, NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s));
}

/* Without PWM_ENABLE the mode only reports the source of SCLK. */
static enum W218xPowerMode power_get_requested_mode(W218xState *s) {
    uint32_t control = s->mm[W218X_PWRMGT_CNTL / 4];
    uint32_t control_2 = s->mm[W218X_PWRMGT_CNTL_2 / 4];
    bool is_pll2_running = w218x_clock_is_pll2_running(s);
    enum W218xPowerMode request =
        (control & W218X_PWRMGT_CNTL_PWM_MODE_REQ) >> W218X_PWRMGT_CNTL_PWM_MODE_REQ_SHIFT;

    if (!(control & W218X_PWRMGT_CNTL_PWM_ENABLE))
        return is_pll2_running && w218x_clock_is_system_from_pll2(s) ? W218X_POWER_FAST : W218X_POWER_NORMAL;
    if (request == W218X_POWER_SUSPEND)
        return s->power.is_suspend_blocked ? W218X_POWER_NORMAL : W218X_POWER_SUSPEND;
    if (!is_pll2_running)
        return W218X_POWER_NORMAL;

    bool is_turbo_left = (control & W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN) && !(control_2 & W218X_PWRMGT_CNTL_2_UNK12);
    if (request == W218X_POWER_TURBO && (is_turbo_left || (control_2 & W218X_PWRMGT_CNTL_2_UNK15)))
        return W218X_POWER_FAST;
    return request;
}

static bool power_is_fast_entered_on(W218xState *s, uint32_t conditions) {
    uint32_t control = s->mm[W218X_PWRMGT_CNTL / 4];
    uint32_t condition = (control & W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND) >> W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND_SHIFT;

    if (!(control & W218X_PWRMGT_CNTL_PWM_ENABLE) || !(control & W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN))
        return false;
    return (conditions & BIT(condition)) && w218x_clock_is_pll2_running(s);
}

/* The time when the chip leaves its mode by itself if nothing happens until then, INT64_MAX if it does not. */
static int64_t power_get_idle_end_ns(W218xState *s) {
    uint32_t control = s->mm[W218X_PWRMGT_CNTL / 4];
    uint32_t control_2 = s->mm[W218X_PWRMGT_CNTL_2 / 4];
    uint32_t step_clocks = 2 * (control_2 & W218X_PWRMGT_CNTL_2_PWM_TIMER_EXTENDED) + 1;
    uint32_t clocks;

    if (!(control & W218X_PWRMGT_CNTL_PWM_ENABLE))
        return INT64_MAX;

    if (s->power.mode == W218X_POWER_FAST) {
        uint32_t condition =
            (control & W218X_PWRMGT_CNTL_PWM_FAST_NOML_COND) >> W218X_PWRMGT_CNTL_PWM_FAST_NOML_COND_SHIFT;
        bool is_held = s->engine.is_active && (HOLD_FAST_ON_WORK & BIT(condition));

        if (!(control & W218X_PWRMGT_CNTL_PWM_FAST_NOML_HW_EN) || is_held)
            return INT64_MAX;
        clocks = (control & W218X_PWRMGT_CNTL_PWM_IDLE_TIMER) >> W218X_PWRMGT_CNTL_PWM_IDLE_TIMER_SHIFT;
        clocks *= step_clocks;
    } else if (s->power.mode == W218X_POWER_NORMAL) {
        bool is_enabled = (control_2 & W218X_PWRMGT_CNTL_2_PWM_AUTO_SUSPEND_EN) != 0;

        if (!is_enabled || (control_2 & W218X_PWRMGT_CNTL_2_KEEP_AWAKE) || s->engine.is_keeping_awake)
            return INT64_MAX;
        clocks = (control_2 & W218X_PWRMGT_CNTL_2_PWM_BUSY_SUSPEND_TIMER) >>
            W218X_PWRMGT_CNTL_2_PWM_BUSY_SUSPEND_TIMER_SHIFT;
        clocks = AUTO_SUSPEND_CLOCKS + clocks * step_clocks;
    } else {
        return INT64_MAX;
    }
    return s->power.activity_ns + power_clocks_to_ns(s, clocks);
}

static void power_schedule(W218xState *s) {
    W218xPower *power = &s->power;
    int64_t idle_end_ns = power_get_idle_end_ns(s);

    if (power->mode != W218X_POWER_SUSPEND)
        power->sleep_ns = power->mode == W218X_POWER_NORMAL ? idle_end_ns : INT64_MAX;
    power->is_access_watched = power->mode == W218X_POWER_SUSPEND || idle_end_ns != INT64_MAX ||
        power_is_fast_entered_on(s, ENTER_FAST_ON_ACCESS);

    if (idle_end_ns == INT64_MAX) {
        timer_del(&power->timer);
    } else {
        timer_mod_anticipate_ns(&power->timer, idle_end_ns);
    }
}

/* The work that Suspend holds: its next event and the time that it counts from. */
static void power_init_held_works(W218xState *s) {
    const W218xHeldWork works[W218X_HELD_WORKS] = {
        { &s->engine.timer, &s->engine.time_ns },
        { &s->image_path.timer, &s->image_path.mcu_end_ns },
        { &s->cli.timer, &s->cli.start_ns },
        { &s->flash.edge_timer, &s->flash.next_edge_ns },
        { &s->i2c.timer },
        { &s->sd.command_timer },
        { &s->sd.card_timer },
    };

    memcpy(s->power.held_works, works, sizeof(works));
}

static void power_hold_works(W218xState *s) {
    for (int i = 0; i < W218X_HELD_WORKS; i++) {
        W218xHeldWork *work = &s->power.held_works[i];

        work->is_held = timer_pending(work->timer);
        work->event_ns = timer_expire_time_ns(work->timer);
        timer_del(work->timer);
    }
}

static void power_continue_works(W218xState *s, int64_t sleep_ns) {
    for (int i = 0; i < W218X_HELD_WORKS; i++) {
        W218xHeldWork *work = &s->power.held_works[i];

        if (!work->is_held)
            continue;
        work->is_held = false;
        if (work->start_ns)
            qatomic_set(work->start_ns, *work->start_ns + sleep_ns);
        timer_mod(work->timer, work->event_ns + sleep_ns);
    }
}

/* @time_ns is in the past when the timer of an automatic change is late. */
static void power_change_mode(W218xState *s, enum W218xPowerMode mode, int64_t time_ns) {
    W218xPower *power = &s->power;

    w218x_engine_sync(s);
    w218x_image_path_sync(s);
    if (mode != W218X_POWER_SUSPEND)
        w218x_display_sync(s);
    if (mode == power->mode)
        return;
    DEBUG_LOG(&s->dbg, "power mode %d -> %d\n", power->mode, mode);

    if (power->is_automatic) {
        power->reported_mode = w218x_power_get_reported_mode(s);
        power->report_ns = time_ns + power_clocks_to_ns(s, REPORT_DELAY_CLOCKS);
    } else {
        power->reported_mode = W218X_POWER_FAST;
        power->report_ns = mode == W218X_POWER_TURBO ? time_ns + power_clocks_to_ns(s, REPORT_DELAY_CLOCKS) : 0;
    }
    if (power->mode == W218X_POWER_SUSPEND) {
        power->slept_ns += time_ns - power->sleep_ns;
        power_continue_works(s, time_ns - power->sleep_ns);
    }
    if (mode == W218X_POWER_SUSPEND) {
        power->sleep_ns = time_ns;
        power_hold_works(s);
    }
    power->mode = mode;
    power->activity_ns = time_ns;
    power_schedule(s);
    w218x_clock_update(s);
}

static void power_sync(W218xState *s) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t idle_end_ns = power_get_idle_end_ns(s);

    while (idle_end_ns <= now) {
        s->power.is_automatic = true;
        power_change_mode(s, s->power.mode == W218X_POWER_FAST ? W218X_POWER_NORMAL : W218X_POWER_SUSPEND, idle_end_ns);
        idle_end_ns = power_get_idle_end_ns(s);
    }
}

static void power_handle_activity(W218xState *s, uint32_t conditions) {
    s->power.activity_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (s->power.mode == W218X_POWER_NORMAL && power_is_fast_entered_on(s, conditions)) {
        s->power.is_automatic = true;
        power_change_mode(s, W218X_POWER_FAST, s->power.activity_ns);
    }
    power_schedule(s);
}

void w218x_power_handle_host_access(W218xState *s, bool is_status_read) {
    if (!s->power.is_access_watched)
        return;

    power_sync(s);
    if (s->power.mode == W218X_POWER_SUSPEND) {
        if (is_status_read && (s->mm[W218X_PWRMGT_CNTL / 4] & WAKEUP_IGNORES_STATUS_PORT))
            return;
        s->power.is_automatic = true;
        power_change_mode(s, W218X_POWER_NORMAL, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }
    power_handle_activity(s, ENTER_FAST_ON_ACCESS);
}

void w218x_power_handle_engine(W218xState *s) {
    power_handle_activity(s, s->engine.is_active ? ENTER_FAST_ON_WORK : 0);
}

/* A mode that the chip entered by itself lasts until the next write of PWRMGT_CNTL. */
void w218x_power_handle_write(W218xState *s, uint32_t offset) {
    W218xPower *power = &s->power;
    bool is_enabled = (s->mm[W218X_PWRMGT_CNTL / 4] & W218X_PWRMGT_CNTL_PWM_ENABLE) != 0;
    bool can_block_suspend = is_enabled && w218x_clock_is_pll2_running(s);
    enum W218xPowerMode mode = power->mode;

    if (offset == W218X_PWRMGT_CNTL || !is_enabled)
        power->is_automatic = false;
    if (!can_block_suspend)
        power->is_suspend_blocked = false;

    if (!power->is_automatic) {
        mode = power_get_requested_mode(s);
    } else if (mode == W218X_POWER_FAST && !w218x_clock_is_pll2_running(s)) {
        mode = W218X_POWER_NORMAL;
    }
    /* Measured on a W2182: after Turbo and Normal a Suspend request waits for the end of PWM_ENABLE or PLL2. */
    if (can_block_suspend && power->mode == W218X_POWER_TURBO && mode == W218X_POWER_NORMAL)
        power->is_suspend_blocked = true;

    power_change_mode(s, mode, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    power_handle_activity(s, offset == W218X_PWRMGT_CNTL ? ENTER_FAST_ON_ACCESS : 0);
}

enum W218xPowerMode w218x_power_get_reported_mode(W218xState *s) {
    bool is_reported = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= s->power.report_ns;
    return is_reported ? s->power.mode : s->power.reported_mode;
}

static void power_handle_timer(void *opaque) {
    W218xState *s = opaque;

    power_sync(s);
    power_schedule(s);
}

void w218x_power_reset(W218xState *s) {
    W218xPower *power = &s->power;

    timer_del(&power->timer);
    power->mode = W218X_POWER_NORMAL;
    power->is_automatic = false;
    power->is_suspend_blocked = false;
    power->is_access_watched = false;
    power->report_ns = 0;
    power->activity_ns = 0;
    power->sleep_ns = INT64_MAX;
    power->slept_ns = 0;
    for (int i = 0; i < W218X_HELD_WORKS; i++)
        power->held_works[i].is_held = false;
}

void w218x_power_init(W218xState *s) {
    timer_init_ns(&s->power.timer, QEMU_CLOCK_VIRTUAL, power_handle_timer, s);
    power_init_held_works(s);
}
