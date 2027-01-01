/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "system/cpu-timers.h"

#define MAX_EVENTS 16
#define MAX_ARMS 2

typedef struct TestEvent {
    char name;
    int64_t clock_ns;
} TestEvent;

typedef struct TestTimer TestTimer;

typedef struct TestArm {
    TestTimer *timer;
    int64_t expire_ns;
} TestArm;

struct TestTimer {
    QEMUTimer timer;
    char name;
    int reruns_left;
    int64_t rerun_step_ns;
    TestArm arms[MAX_ARMS];
    bool revokes_on_run;
    bool reads_batch_end;
};

static int64_t test_clock_ns;
static int64_t batch_end_ns;
static TestEvent events[MAX_EVENTS];
static int num_events;

int64_t cpus_get_virtual_clock(void)
{
    return test_clock_ns;
}

void cpus_set_virtual_clock(int64_t new_time)
{
    test_clock_ns = new_time;
}

static void test_notify(void *_opaque, QEMUClockType _type)
{
}

static void test_timer_cb(void *opaque)
{
    TestTimer *t = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    g_assert_cmpint(num_events, <, MAX_EVENTS);
    events[num_events++] = (TestEvent) { t->name, now };
    for (int i = 0; i < MAX_ARMS && t->arms[i].timer; i++) {
        timer_mod_ns(&t->arms[i].timer->timer, t->arms[i].expire_ns);
    }
    if (t->revokes_on_run) {
        qemu_clock_revoke_deferred_cb(NULL);
    }
    if (t->reads_batch_end) {
        batch_end_ns = qemu_clock_get_batch_end_ns();
    }
    if (t->reruns_left > 0) {
        t->reruns_left--;
        timer_mod_deferred_ns(&t->timer, now + t->rerun_step_ns, INT64_MAX);
    }
}

static void test_timer_init(TestTimer *t, char name)
{
    *t = (TestTimer) { .name = name };
    timer_init_ns(&t->timer, QEMU_CLOCK_VIRTUAL, test_timer_cb, t);
}

static void test_reset(void)
{
    num_events = 0;
    test_clock_ns = 0;
}

static void assert_events(const char *names, const int64_t *clocks_ns)
{
    g_assert_cmpint(num_events, ==, strlen(names));
    for (int i = 0; i < num_events; i++) {
        g_assert_cmpint(events[i].name, ==, names[i]);
        g_assert_cmpint(events[i].clock_ns, ==, clocks_ns[i]);
    }
}

/* The vCPU budget ends at the horizon, but the timers run by expiry */
static void test_deferred_order(void)
{
    TestTimer a, b;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&b, 'b');
    timer_mod_deferred_ns(&a.timer, 100, 1000);
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 1000);
    timer_mod_ns(&b.timer, 150);
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 150);

    test_clock_ns = 200;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("ab", (int64_t[]) { 100, 200 });
}

/* A guest read runs the deferred timers that expired, at their own time */
static void test_catch_up(void)
{
    TestTimer a, d;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&d, 'd');
    a.arms[0] = (TestArm) { &d, 100 };
    timer_mod_deferred_ns(&a.timer, 100, 1000);

    test_clock_ns = 300;
    qemu_clock_catch_up();
    assert_events("ad", (int64_t[]) { 100, 100 });
    g_assert_false(timer_pending(&a.timer));
}

/* A guest write takes the horizons away: the vCPU stops at the expiry */
static void test_revoke(void)
{
    TestTimer a;
    uint64_t epoch = qemu_virtual_deferred_epoch;

    test_reset();
    test_timer_init(&a, 'a');
    timer_mod_deferred_ns(&a.timer, 500, 1000);

    test_clock_ns = 200;
    qemu_clock_revoke_deferred();
    g_assert_cmpint(num_events, ==, 0);
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 500);
    g_assert_cmpint(qemu_virtual_deferred_epoch, !=, epoch);
    timer_del(&a.timer);
}

/* A guest write takes the horizons also behind an eager timer */
static void test_revoke_behind_eager(void)
{
    TestTimer e, d;
    uint64_t epoch = qemu_virtual_deferred_epoch;

    test_reset();
    test_timer_init(&e, 'e');
    test_timer_init(&d, 'd');
    timer_mod_ns(&e.timer, 50);
    timer_mod_deferred_ns(&d.timer, 100, 1000);

    test_clock_ns = 40;
    qemu_clock_revoke_deferred();
    g_assert_cmpint(qemu_virtual_deferred_epoch, !=, epoch);
    timer_del(&e.timer);
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 100);
    timer_del(&d.timer);
}

/* A guard that a timer callback fires takes the horizons, though it cannot catch up */
static void test_revoke_in_callback(void)
{
    TestTimer c, d;

    test_reset();
    test_timer_init(&c, 'c');
    test_timer_init(&d, 'd');
    c.revokes_on_run = true;
    timer_mod_ns(&c.timer, 50);
    timer_mod_deferred_ns(&d.timer, 100, 1000);

    test_clock_ns = 50;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("c", (int64_t[]) { 50 });
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 100);
    timer_del(&d.timer);
}

/* A timer its callback arms again keeps its place among the other timers */
static void test_rerun_order(void)
{
    TestTimer a, b;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&b, 'b');
    a.reruns_left = 4;
    a.rerun_step_ns = 10;
    timer_mod_deferred_ns(&a.timer, 100, INT64_MAX);
    timer_mod_ns(&b.timer, 125);
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 125);

    test_clock_ns = 125;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    test_clock_ns = 150;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("aaabaa", (int64_t[]) { 100, 110, 120, 125, 130, 140 });
}

/* An exact timer and its reruns see their own expiry though the vCPU overshot, an eager one does not */
static void test_exact(void)
{
    TestTimer a, b;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&b, 'b');
    timer_init_full(&a.timer, NULL, QEMU_CLOCK_VIRTUAL, SCALE_NS,
                    QEMU_TIMER_ATTR_EXACT, test_timer_cb, &a);
    a.arms[0] = (TestArm) { &a, 110 };
    timer_mod_ns(&a.timer, 100);
    timer_mod_ns(&b.timer, 120);
    g_assert_cmpint(qemu_virtual_clock_cap, ==, 100);

    test_clock_ns = 105;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    a.arms[0].timer = NULL;
    test_clock_ns = 125;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("aab", (int64_t[]) { 100, 110, 125 });
}

/* A timer armed for now after the vCPU overshot runs after the timers that expired before */
static void test_due_after_expired(void)
{
    TestTimer a, b, x;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&b, 'b');
    test_timer_init(&x, 'x');
    a.arms[0] = (TestArm) { &x, 105 };
    timer_mod_ns(&a.timer, 100);
    timer_mod_ns(&b.timer, 102);

    test_clock_ns = 105;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("abx", (int64_t[]) { 105, 105, 105 });
}

/* A deferred timer after an eager one that saw a later clock does not see the clock go back */
static void test_clock_monotonic(void)
{
    TestTimer a, b;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&b, 'b');
    timer_mod_ns(&b.timer, 125);
    timer_mod_deferred_ns(&a.timer, 128, 1000);

    test_clock_ns = 130;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("ba", (int64_t[]) { 130, 130 });
}

/* Timers a callback arms for times the clock has passed run in expire order */
static void test_due_order(void)
{
    TestTimer a, x, y;

    test_reset();
    test_timer_init(&a, 'a');
    test_timer_init(&x, 'x');
    test_timer_init(&y, 'y');
    a.arms[0] = (TestArm) { &x, 110 };
    a.arms[1] = (TestArm) { &y, 105 };
    timer_mod_ns(&a.timer, 100);

    test_clock_ns = 120;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    assert_events("ayx", (int64_t[]) { 120, 120, 120 });
}

/* A catch-up does not show a later timer an earlier clock than an eager one saw */
static void test_catch_up_clock_monotonic(void)
{
    TestTimer d, e, f;

    test_reset();
    test_timer_init(&d, 'd');
    test_timer_init(&e, 'e');
    test_timer_init(&f, 'f');
    timer_mod_deferred_ns(&d.timer, 100, 1000);
    timer_mod_ns(&e.timer, 100);
    timer_mod_deferred_ns(&f.timer, 200, 1000);

    test_clock_ns = 300;
    qemu_clock_catch_up();
    assert_events("def", (int64_t[]) { 100, 300, 300 });
}

/* A callback may batch its events up to the pass time, but not past the next timer */
static void test_batch_end(void)
{
    TestTimer d, e;

    test_reset();
    test_timer_init(&d, 'd');
    test_timer_init(&e, 'e');
    d.reads_batch_end = true;
    timer_mod_deferred_ns(&d.timer, 100, 1000);
    timer_mod_ns(&e.timer, 200);
    test_clock_ns = 150;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    g_assert_cmpint(batch_end_ns, ==, 150);

    timer_mod_deferred_ns(&d.timer, 160, 1000);
    test_clock_ns = 300;
    qemu_clock_catch_up();
    g_assert_cmpint(batch_end_ns, ==, 199);
    timer_del(&e.timer);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);

    qemu_virtual_timers_on_vcpu = true;
    qemu_init_clocks(test_notify);
    qemu_clock_enable(QEMU_CLOCK_VIRTUAL, true);
    qemu_clock_set_virtual_timers_thread();
    rust_bql_mock_lock();

    g_test_add_func("/timer-deferred/order", test_deferred_order);
    g_test_add_func("/timer-deferred/catch-up", test_catch_up);
    g_test_add_func("/timer-deferred/revoke", test_revoke);
    g_test_add_func("/timer-deferred/revoke-behind-eager", test_revoke_behind_eager);
    g_test_add_func("/timer-deferred/revoke-in-callback", test_revoke_in_callback);
    g_test_add_func("/timer-deferred/rerun-order", test_rerun_order);
    g_test_add_func("/timer-deferred/exact", test_exact);
    g_test_add_func("/timer-deferred/due-after-expired", test_due_after_expired);
    g_test_add_func("/timer-deferred/clock-monotonic", test_clock_monotonic);
    g_test_add_func("/timer-deferred/due-order", test_due_order);
    g_test_add_func("/timer-deferred/catch-up-clock-monotonic",
                    test_catch_up_clock_monotonic);
    g_test_add_func("/timer-deferred/batch-end", test_batch_end);
    return g_test_run();
}
