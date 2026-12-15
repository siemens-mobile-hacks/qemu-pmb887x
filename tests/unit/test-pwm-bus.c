/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/timer/pwm-bus.h"

static void test_fractional_clock(void) {
    PWMSignal signal = {
        .epoch_ns = 100,
        .clock_hz = 3000000,
        .fractional_tick = 500000000,
        .initial_level = true,
        .fall_ticks = 2,
        .rise_ticks = 4,
        .high_ticks = 1,
        .period_ticks = 3,
    };
    g_assert_true(pwm_signal_level(&signal, 599));
    g_assert_false(pwm_signal_level(&signal, 600));
    g_assert_false(pwm_signal_level(&signal, 1266));
    g_assert_true(pwm_signal_level(&signal, 1267));
    g_assert_false(pwm_signal_level(&signal, 1600));
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, 600), ==, 500);
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, 1600), ==, 833);

    int64_t day_ns = 86400LL * 1000000000;
    g_assert_true(pwm_signal_level(&signal, day_ns + 1267));
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, day_ns + 1367), ==, day_ns / 3 + 600);
}

static void test_single_pulse(void) {
    PWMSignal signal = { .clock_hz = 1000000, .rise_ticks = 5, .high_ticks = 2 };
    g_assert_true(pwm_signal_level(&signal, 5000));
    g_assert_false(pwm_signal_level(&signal, 7000));
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, 20833), ==, 2000);

    signal.high_ticks = 0;
    g_assert_true(pwm_signal_level(&signal, 20833));
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, 20833), ==, 15833);
}

static void test_subsample_pulses(void) {
    PWMSignal signal = { .clock_hz = 4000000, .rise_ticks = 3, .high_ticks = 1, .period_ticks = 4 };
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, 20833), ==, 5083);
    g_assert_cmpuint(pwm_signal_high_time_ns(&signal, 41666), ==, 10250);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/pwm/fractional-clock", test_fractional_clock);
    g_test_add_func("/pwm/single-pulse", test_single_pulse);
    g_test_add_func("/pwm/subsample-pulses", test_subsample_pulses);
    return g_test_run();
}
