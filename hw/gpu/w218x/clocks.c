/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/clock.h"

#include "regs.h"
#include "w218x.h"

#define PLL_32_REF_HZ 32768
#define PLL_32_FB_DIV_HI_POSITION 8
/* Measured on a W2182 with the multiplier field at its reset value 0. */
#define PLL_32_RESET_HZ (317 * PLL_32_REF_HZ)

/* Measured on a W2182: the reference periods of the clock test while PLL2 is stopped. */
#define TEST_WINDOW_PLL2_STOPPED 141

#define PLL2_PVG_CODES 8
#define PLL2_IOFFSET_CODES 4
#define PLL2_VCOFR_PERCENT 70

typedef struct VcoRange VcoRange;

/* In tenths of the reference clock. */
struct VcoRange {
    uint32_t min;
    uint32_t max;
};

/* Measured on a W2182, by PLL_PVG and PLL_IOFFSET. */
static const VcoRange VCO_RANGES[PLL2_PVG_CODES][PLL2_IOFFSET_CODES] = {
    { { 35, 103 }, { 45, 110 }, { 57, 118 }, { 64, 123 } },
    { { 45, 140 }, { 63, 146 }, { 78, 155 }, { 92, 165 } },
    { { 57, 169 }, { 80, 176 }, { 98, 189 }, { 113, 194 } },
    { { 69, 195 }, { 95, 207 }, { 115, 216 }, { 128, 220 } },
    { { 79, 215 }, { 103, 225 }, { 128, 234 }, { 150, 246 } },
    { { 88, 236 }, { 116, 244 }, { 143, 258 }, { 164, 267 } },
    { { 95, 249 }, { 130, 262 }, { 157, 270 }, { 178, 278 } },
    { { 107, 265 }, { 138, 276 }, { 164, 282 }, { 194, 285 } },
};

/*
 * Measured on a W2182: the PLL_DACTAL codes other than 0 open the loop and set the VCO to a fixed place in its range,
 * here in percent. The codes that are 0 here stop it.
 */
static const uint8_t VCO_DACTAL_PERCENTS[] = { 0, 0, 0, 0, 100, 40, 0, 0, 100, 75, 41, 27, 100, 85, 51, 41 };

uint32_t w218x_clock_get_reference_hz(W218xState *s) {
    uint32_t div = s->mm[W218X_PLL_32_REF_FB_DIV / 4];
    uint32_t multiplier = div & W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV;
    uint32_t multiplier_high = div >> W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_HI_SHIFT;

    multiplier |= multiplier_high << PLL_32_FB_DIV_HI_POSITION;
    return multiplier ? PLL_32_REF_HZ * multiplier : PLL_32_RESET_HZ;
}

static bool clock_is_pll2_running(W218xState *s) {
    return !(s->mm[W218X_PLL_CNTL / 4] & (W218X_PLL_CNTL_PLL_PWDN | W218X_PLL_CNTL_PLL_RESET));
}

/* Measured on a W2182: PLL_VCOFR lowers the whole range. */
static VcoRange clock_get_vco_range(uint32_t control) {
    uint32_t pvg = (control & W218X_PLL_CNTL_PLL_PVG) >> W218X_PLL_CNTL_PLL_PVG_SHIFT;
    uint32_t ioffset = (control & W218X_PLL_CNTL_PLL_IOFFSET) >> W218X_PLL_CNTL_PLL_IOFFSET_SHIFT;
    VcoRange range = VCO_RANGES[pvg][ioffset];

    if (control & W218X_PLL_CNTL_PLL_VCOFR) {
        range.min = range.min * PLL2_VCOFR_PERCENT / 100;
        range.max = range.max * PLL2_VCOFR_PERCENT / 100;
    }
    return range;
}

static uint64_t clock_get_pll2_hz(W218xState *s) {
    if (!clock_is_pll2_running(s))
        return 0;

    uint32_t control = s->mm[W218X_PLL_CNTL / 4];
    uint32_t dactal = (control & W218X_PLL_CNTL_PLL_DACTAL) >> W218X_PLL_CNTL_PLL_DACTAL_SHIFT;
    uint64_t reference_hz = w218x_clock_get_reference_hz(s);
    VcoRange range = clock_get_vco_range(control);

    if (dactal) {
        uint32_t percent = VCO_DACTAL_PERCENTS[dactal];
        return percent ? reference_hz * (range.min + (range.max - range.min) * percent / 100) / 10 : 0;
    }

    uint32_t div = s->mm[W218X_PLL_REF_FB_DIV / 4];
    uint32_t reference_div = (div & W218X_PLL_REF_FB_DIV_PLL_REF_DIV) + 1;
    uint32_t feedback_div =
        ((div & W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT) >> W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT_SHIFT) + 1;
    return CLAMP(reference_hz * feedback_div / reference_div, reference_hz * range.min / 10,
        reference_hz * range.max / 10);
}

static bool clock_is_system_from_pll2(W218xState *s) {
    return (s->mm[W218X_SCLK_CNTL / 4] & W218X_SCLK_CNTL_SCLK_SRC_SEL) == W218X_SCLK_CNTL_SCLK_SRC_SEL_PLL2;
}

/*
 * Measured on a W2182: with these settings host accesses and 2D operations hold Fast mode, and the chip returns to
 * Normal mode about 370 us after the last one. That return is not modelled.
 */
static bool clock_is_fast_on_activity(W218xState *s) {
    uint32_t power = s->mm[W218X_PWRMGT_CNTL / 4];
    uint32_t condition = power & W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND;

    if (!(power & W218X_PWRMGT_CNTL_PWM_ENABLE) || !(power & W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN))
        return false;
    return condition == W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND_ACTIVITY && clock_is_pll2_running(s);
}

bool w218x_clock_is_fast_mode(W218xState *s) {
    return clock_is_system_from_pll2(s) || clock_is_fast_on_activity(s);
}

static bool clock_is_reference_div_fast(W218xState *s) {
    bool follows_mode = s->mm[W218X_PWRMGT_CNTL_2 / 4] & W218X_PWRMGT_CNTL_2_SCLK_FREQ_CHANGE_ONLY_PLL_SRC;
    return follows_mode && clock_is_fast_on_activity(s);
}

/* The clock of the CP, the 2D engine and the I2C master. */
uint32_t w218x_clock_get_system_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_SCLK_CNTL / 4];
    uint32_t fast_div = (control & W218X_SCLK_CNTL_SCLK_POST_DIV_FAST) >> W218X_SCLK_CNTL_SCLK_POST_DIV_FAST_SHIFT;
    uint32_t slow_div = (control & W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW) >> W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW_SHIFT;
    uint64_t pll2_hz = clock_is_system_from_pll2(s) ? clock_get_pll2_hz(s) : 0;

    if (pll2_hz)
        return pll2_hz / (fast_div + 1);
    return w218x_clock_get_reference_hz(s) / ((clock_is_reference_div_fast(s) ? fast_div : slow_div) + 1);
}

/* The media DSPs run at this clock. */
void w218x_clock_update_system(W218xState *s) {
    clock_update_hz(s->sclk, w218x_clock_get_system_hz(s));
}

/* The clock of the TFT-CLI port. */
uint32_t w218x_clock_get_panel_port_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_TFT_CLI_CLK_CNTL / 4];
    uint32_t post_div = (control & W218X_TFT_CLI_CLK_CNTL_POST_DIV) >> W218X_TFT_CLI_CLK_CNTL_POST_DIV_SHIFT;
    bool is_from_pll2 = (control & W218X_TFT_CLI_CLK_CNTL_SRC_SEL) == W218X_TFT_CLI_CLK_CNTL_SRC_SEL_PLL2;

    return (is_from_pll2 ? clock_get_pll2_hz(s) : w218x_clock_get_reference_hz(s)) / (post_div + 1);
}

static uint64_t clock_get_vclk_source_hz(W218xState *s) {
    uint32_t source = s->mm[W218X_VCLK_CNTL / 4] & W218X_VCLK_CNTL_VCLK_SRC_SEL;

    return source == W218X_VCLK_CNTL_VCLK_SRC_SEL_PLL2 ? clock_get_pll2_hz(s) : w218x_clock_get_reference_hz(s);
}

static uint64_t clock_get_vclk_hz(W218xState *s) {
    uint32_t post_div =
        (s->mm[W218X_VCLK_CNTL / 4] & W218X_VCLK_CNTL_VCLK_POST_DIV) >> W218X_VCLK_CNTL_VCLK_POST_DIV_SHIFT;

    return clock_get_vclk_source_hz(s) / (post_div + 1);
}

void w218x_clock_update_camera(W218xState *s) {
    bool is_enabled = (s->mm[W218X_VCLK_CNTL / 4] & W218X_VCLK_CNTL_VIPCLKO_EN) &&
        (s->mm[W218X_CAMERA_CNTL / 4] & W218X_CAMERA_CNTL_VIPCLKO_OE);

    clock_update_hz(s->vip0clko, is_enabled ? clock_get_vclk_hz(s) : 0);
}

static uint64_t clock_get_tested_hz(W218xState *s) {
    switch (s->mm[W218X_CLK_TEST_CNTL / 4] & W218X_CLK_TEST_CNTL_TESTCLK_SEL) {
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_PLL2:
            return clock_get_pll2_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_XTAL:
            return w218x_clock_get_reference_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK:
            return clock_get_vclk_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK_SOURCE:
            return clock_get_vclk_source_hz(s);
        default:
            return 0;
    }
}

/* Measured on a W2182: with a running PLL2 the test takes as long as its lock time, and the count wraps. */
static uint32_t clock_get_test_window(W218xState *s) {
    if (!clock_is_pll2_running(s))
        return TEST_WINDOW_PLL2_STOPPED;
    return (s->mm[W218X_PLL_REF_FB_DIV / 4] >> W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME_SHIFT) + 1;
}

void w218x_clock_test_write(W218xState *s, uint32_t value) {
    uint32_t old_value = s->mm[W218X_CLK_TEST_CNTL / 4];

    s->mm[W218X_CLK_TEST_CNTL / 4] =
        (value & ~W218X_CLK_TEST_CNTL_TEST_COUNT) | W218X_CLK_TEST_CNTL_PLL_32_LOCKED;
    if (!(value & ~old_value & W218X_CLK_TEST_CNTL_START_CHECK_FREQ))
        return;

    uint32_t window = clock_get_test_window(s);
    uint32_t reference_hz = w218x_clock_get_reference_hz(s);
    s->clock_test_count = (clock_get_tested_hz(s) * window + reference_hz / 2) / reference_hz;

    s->clock_test_done_ns =
        qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + muldiv64(window, NANOSECONDS_PER_SECOND, reference_hz);
}

uint32_t w218x_clock_test_read(W218xState *s) {
    uint32_t value = s->mm[W218X_CLK_TEST_CNTL / 4];

    if (!(value & W218X_CLK_TEST_CNTL_START_CHECK_FREQ))
        return value;
    if (qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) < s->clock_test_done_ns)
        return value;
    return value | ((uint32_t) s->clock_test_count << W218X_CLK_TEST_CNTL_TEST_COUNT_SHIFT);
}

uint64_t w218x_clock_get_reference_ticks(W218xState *s) {
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - s->reference_base_ns;
    return s->reference_base_ticks +
        muldiv64(elapsed_ns, w218x_clock_get_reference_hz(s), NANOSECONDS_PER_SECOND);
}

int64_t w218x_clock_get_tick_ns(W218xState *s, uint64_t tick) {
    return s->reference_base_ns +
        muldiv64_round_up(tick - s->reference_base_ticks, NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s));
}

void w218x_clock_sync_reference(W218xState *s) {
    s->reference_base_ticks = w218x_clock_get_reference_ticks(s);
    s->reference_base_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

uint32_t w218x_timer_get_count(W218xState *s, uint64_t tick) {
    uint32_t count = s->mm[W218X_TIMER_COUNT / 4];

    if (!(s->mm[W218X_TIMER_CNTL / 4] & W218X_TIMER_CNTL_TIMER_EN))
        return count;
    return count + (tick - s->timer_base_tick);
}

void w218x_timer_sync(W218xState *s) {
    uint64_t now = w218x_clock_get_reference_ticks(s);

    s->mm[W218X_TIMER_COUNT / 4] = w218x_timer_get_count(s, now);
    s->timer_base_tick = now;
}
