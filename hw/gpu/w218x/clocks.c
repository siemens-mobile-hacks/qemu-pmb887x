/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "accel/tcg/device-cpu.h"
#include "hw/core/clock.h"

#include "regs.h"
#include "w218x.h"

#define PLL_32_REF_HZ 32768
#define PLL_32_FB_DIV_HI_POSITION 8
/* Measured on a W2182 with the multiplier field at its reset value 0. */
#define PLL_32_RESET_MULTIPLIER 317

/* Measured on a W2182: the reference periods of the clock test with PLL_LOCK_TIME 0. */
#define TEST_WINDOW_DEFAULT 141
#define TEST_COUNT_MAX 0xFF

/* Measured on a W2182: bit 0 of CCLK_CNTL.UNK5 divides CCLK by this. */
#define CCLK_PRESCALER 9
#define CCLK_PRESCALER_EN (1u << W218X_CCLK_CNTL_UNK5_SHIFT)

#define PLL_32_RUNNING (1u << W218X_PLL_32_REF_FB_DIV_UNK28_SHIFT)
#define PLL2_FRACTION_UNITS 12

/* Measured on a W2182: PLL_32_I2S runs only with both bits and stops with the lower bit of CNTL.UNK8. */
#define PLL_32_I2S_RUNNING W218X_PLL_32_I2S_REF_FB_DIV_UNK29
#define PLL_32_I2S_STOP \
    (W218X_PLL_32_I2S_CNTL_PWDN | W218X_PLL_32_I2S_CNTL_RESET | (1u << W218X_PLL_32_I2S_CNTL_UNK8_SHIFT))

/* Measured on a W2182: the unit of PLL_LOCK_TIME in reference clocks. */
#define PLL2_LOCK_UNIT 64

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

/* Measured on a W2182: the fraction that PLL_FB_DIV_FRAC adds to the multiplier of PLL2, in 1/PLL2_FRACTION_UNITS. */
static const uint8_t PLL2_FRACTIONS[] = { 0, 6, 4, 3, 0, 6, 8, 9 };

int64_t w218x_clock_virtual_to_chip_ns(W218xState *s, int64_t virtual_ns) {
    return MIN(virtual_ns, s->power.sleep_ns) - s->power.slept_ns;
}

int64_t w218x_clock_get_ns(W218xState *s) {
    return w218x_clock_virtual_to_chip_ns(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

int64_t w218x_clock_get_access_ns(W218xState *s) {
    return w218x_clock_virtual_to_chip_ns(s, tcg_device_cpu_get_access_ns());
}

/* Measured on a W2182: while the PLL does not run, the chip runs from the crystal. */
uint32_t w218x_clock_get_reference_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_PLL_32_CNTL / 4];
    uint32_t div = s->mm[W218X_PLL_32_REF_FB_DIV / 4];
    uint32_t bypass = W218X_PLL_32_CNTL_PLL_32_PWDN | W218X_PLL_32_CNTL_PLL_32_RESET | W218X_PLL_32_CNTL_PLL_32_MODE;

    if ((control & bypass) || (div & W218X_PLL_32_REF_FB_DIV_UNK28) != PLL_32_RUNNING)
        return PLL_32_REF_HZ;

    uint32_t reference_div =
        ((div & W218X_PLL_32_REF_FB_DIV_PLL_32_REF_DIV) >> W218X_PLL_32_REF_FB_DIV_PLL_32_REF_DIV_SHIFT) + 1;
    uint32_t feedback_div = div & W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV;
    feedback_div |= (div >> W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_HI_SHIFT) << PLL_32_FB_DIV_HI_POSITION;
    return PLL_32_REF_HZ * (feedback_div ? feedback_div + 1 : PLL_32_RESET_MULTIPLIER) / reference_div;
}

uint32_t w218x_clock_get_audio_pll_hz(W218xState *s) {
    uint32_t div = s->mm[W218X_PLL_32_I2S_REF_FB_DIV / 4];
    uint32_t feedback_div = (div & W218X_PLL_32_I2S_REF_FB_DIV_FB_DIV) + 1;
    uint32_t reference_div =
        ((div & W218X_PLL_32_I2S_REF_FB_DIV_REF_DIV) >> W218X_PLL_32_I2S_REF_FB_DIV_REF_DIV_SHIFT) + 1;

    if ((s->mm[W218X_PLL_32_I2S_CNTL / 4] & PLL_32_I2S_STOP) || (div & PLL_32_I2S_RUNNING) != PLL_32_I2S_RUNNING)
        return 0;
    return PLL_32_REF_HZ * feedback_div / reference_div;
}

bool w218x_clock_is_pll2_running(W218xState *s) {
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
    uint32_t control = s->mm[W218X_PLL_CNTL / 4];

    if (control & (W218X_PLL_CNTL_PLL_PWDN | W218X_PLL_CNTL_PLL_RING_OFF | W218X_PLL_CNTL_PLL_REFCLK_SEL))
        return 0;
    if (control & W218X_PLL_CNTL_PLL_MODE)
        return w218x_clock_get_reference_hz(s);

    uint32_t dactal = (control & W218X_PLL_CNTL_PLL_DACTAL) >> W218X_PLL_CNTL_PLL_DACTAL_SHIFT;
    uint64_t reference_hz = w218x_clock_get_reference_hz(s);
    VcoRange range = clock_get_vco_range(control);

    /* Measured on a W2182: the VCO runs on by itself in the reset; its frequency there is an estimate. */
    if (control & W218X_PLL_CNTL_PLL_RESET)
        return reference_hz * range.min / 10;
    if (dactal) {
        uint32_t percent = VCO_DACTAL_PERCENTS[dactal];
        return percent ? reference_hz * (range.min + (range.max - range.min) * percent / 100) / 10 : 0;
    }

    uint32_t div = s->mm[W218X_PLL_REF_FB_DIV / 4];
    uint32_t reference_div = (div & W218X_PLL_REF_FB_DIV_PLL_REF_DIV) + 1;
    uint32_t feedback_div =
        ((div & W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT) >> W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT_SHIFT) + 1;
    uint32_t fraction = (div & W218X_PLL_REF_FB_DIV_PLL_FB_DIV_FRAC) >> W218X_PLL_REF_FB_DIV_PLL_FB_DIV_FRAC_SHIFT;
    uint32_t feedback_units = feedback_div * PLL2_FRACTION_UNITS + PLL2_FRACTIONS[fraction];
    return CLAMP(reference_hz * feedback_units / (reference_div * PLL2_FRACTION_UNITS),
        reference_hz * range.min / 10, reference_hz * range.max / 10);
}

bool w218x_clock_is_system_from_pll2(W218xState *s) {
    return (s->mm[W218X_SCLK_CNTL / 4] & W218X_SCLK_CNTL_SCLK_SRC_SEL) == W218X_SCLK_CNTL_SCLK_SRC_SEL_PLL2;
}

/* Measured on a W2182: outside Fast and Turbo mode a clock leaves PLL2 unless its bit of PWRMGT_CNTL_2 keeps it. */
static uint64_t clock_get_source_hz(W218xState *s, bool is_pll2_selected, uint32_t ignore_mode) {
    bool is_fast = s->power.mode == W218X_POWER_FAST || s->power.mode == W218X_POWER_TURBO;
    bool has_pll2 = is_fast || (s->mm[W218X_PWRMGT_CNTL_2 / 4] & ignore_mode);

    return is_pll2_selected && has_pll2 ? clock_get_pll2_hz(s) : w218x_clock_get_reference_hz(s);
}

static uint32_t clock_get_system_divider(W218xState *s) {
    uint32_t control = s->mm[W218X_SCLK_CNTL / 4];
    uint32_t fast_div = (control & W218X_SCLK_CNTL_SCLK_POST_DIV_FAST) >> W218X_SCLK_CNTL_SCLK_POST_DIV_FAST_SHIFT;
    uint32_t slow_div = (control & W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW) >> W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW_SHIFT;
    bool is_reference_scaled =
        (s->mm[W218X_PWRMGT_CNTL_2 / 4] & W218X_PWRMGT_CNTL_2_SCLK_FREQ_CHANGE_ONLY_PLL_SRC) != 0;

    if (w218x_clock_is_system_from_pll2(s) || is_reference_scaled) {
        if (s->power.mode == W218X_POWER_FAST)
            return fast_div + 1;
        if (s->power.mode == W218X_POWER_TURBO)
            return 1;
    }
    return slow_div + 1;
}

/* The clock of the CP, the 2D engine and the I2C master. A stopped PLL2 hangs a W2182, here SCLK then runs on. */
uint32_t w218x_clock_get_system_hz(W218xState *s) {
    uint64_t source_hz =
        clock_get_source_hz(s, w218x_clock_is_system_from_pll2(s), W218X_PWRMGT_CNTL_2_SCLK_SEL_IGNORE_PWM);

    return (source_hz ? source_hz : w218x_clock_get_reference_hz(s)) / clock_get_system_divider(s);
}

/* The clock of the TFT-CLI port. */
uint32_t w218x_clock_get_panel_port_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_TFT_CLI_CLK_CNTL / 4];
    uint32_t post_div = (control & W218X_TFT_CLI_CLK_CNTL_POST_DIV) >> W218X_TFT_CLI_CLK_CNTL_POST_DIV_SHIFT;
    bool is_from_pll2 = (control & W218X_TFT_CLI_CLK_CNTL_SRC_SEL) == W218X_TFT_CLI_CLK_CNTL_SRC_SEL_PLL2;

    return (is_from_pll2 ? clock_get_pll2_hz(s) : w218x_clock_get_reference_hz(s)) / (post_div + 1);
}

static uint64_t clock_get_pclk_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_PCLK_SCLK_CNTL / 4];
    uint32_t divider = ((control & W218X_PCLK_SCLK_CNTL_UNK10) >> W218X_PCLK_SCLK_CNTL_UNK10_SHIFT) + 1;
    bool is_from_pll2 = (control & W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL) == W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL_PLL2;

    return clock_get_source_hz(s, is_from_pll2, W218X_PWRMGT_CNTL_2_PCLK_SEL_IGNORE_PWM) / divider;
}

/* The pixels of the CRTC. */
uint32_t w218x_clock_get_pixel_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_PCLK_SCLK_CNTL / 4];
    uint32_t post_div = (control & W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV) >> W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV_SHIFT;

    return clock_get_pclk_hz(s) / (post_div + 1);
}

static uint64_t clock_get_cclk_hz(W218xState *s) {
    uint32_t control = s->mm[W218X_CCLK_CNTL / 4];
    uint32_t divider = ((control & W218X_CCLK_CNTL_CCLK_POST_DIV) >> W218X_CCLK_CNTL_CCLK_POST_DIV_SHIFT) + 1;
    bool is_from_pll2 = (control & W218X_CCLK_CNTL_CCLK_SRC_SEL) == W218X_CCLK_CNTL_CCLK_SRC_SEL_PLL2;

    if (control & CCLK_PRESCALER_EN)
        divider *= CCLK_PRESCALER;
    return clock_get_source_hz(s, is_from_pll2, W218X_PWRMGT_CNTL_2_CCLK_SEL_IGNORE_PWM) / divider;
}

static uint64_t clock_get_vclk_source_hz(W218xState *s) {
    uint32_t source = s->mm[W218X_VCLK_CNTL / 4] & W218X_VCLK_CNTL_VCLK_SRC_SEL;

    return clock_get_source_hz(s, source == W218X_VCLK_CNTL_VCLK_SRC_SEL_PLL2,
        W218X_PWRMGT_CNTL_2_VCLK_SEL_IGNORE_PWM);
}

uint64_t w218x_clock_get_vclk_hz(W218xState *s) {
    uint32_t post_div =
        (s->mm[W218X_VCLK_CNTL / 4] & W218X_VCLK_CNTL_VCLK_POST_DIV) >> W218X_VCLK_CNTL_VCLK_POST_DIV_SHIFT;

    return clock_get_vclk_source_hz(s) / (post_div + 1);
}

void w218x_clock_update_camera(W218xState *s) {
    bool is_enabled = (s->mm[W218X_VCLK_CNTL / 4] & W218X_VCLK_CNTL_VIPCLKO_EN) &&
        (s->mm[W218X_CAMERA_CNTL / 4] & W218X_CAMERA_CNTL_VIPCLKO_OE);

    clock_update_hz(s->vip0clko, is_enabled ? w218x_clock_get_vclk_hz(s) : 0);
}

/* The media DSPs run at SCLK, which Suspend stops. */
void w218x_clock_update(W218xState *s) {
    bool is_suspended = s->power.mode == W218X_POWER_SUSPEND;

    w218x_audio_update(s);
    w218x_display_update(s);
    w218x_gpio_update(s);
    w218x_sd_update_clock(s);
    w218x_idct_update_clock(s);
    w218x_clock_update_camera(s);
    clock_update_hz(s->sclk, is_suspended ? 0 : w218x_clock_get_system_hz(s));
}

void w218x_clock_handle_pll2_write(W218xState *s) {
    bool is_running = w218x_clock_is_pll2_running(s);

    if (is_running && !s->is_pll2_running)
        s->pll2_start_ns = w218x_clock_get_ns(s);
    s->is_pll2_running = is_running;
}

static bool clock_is_pll2_locked(W218xState *s) {
    uint32_t lock_time = s->mm[W218X_PLL_REF_FB_DIV / 4] >> W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME_SHIFT;
    int64_t lock_ns =
        muldiv64(PLL2_LOCK_UNIT * (lock_time + 1), NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s));

    return s->is_pll2_running && w218x_clock_get_ns(s) >= s->pll2_start_ns + lock_ns;
}

/* Measured on a W2182: the inputs without a name in the register map carry the same clocks. */
static uint64_t clock_get_tested_hz(W218xState *s) {
    switch (s->mm[W218X_CLK_TEST_CNTL / 4] & W218X_CLK_TEST_CNTL_TESTCLK_SEL) {
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_PLL2:
            return clock_get_pll2_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_SCLK:
        case 12:
        case 28:
        case 31:
            return w218x_clock_get_system_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_PCLK:
            return clock_get_pclk_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_CCLK:
        case 21:
            return clock_get_cclk_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK:
        case 23:
            return w218x_clock_get_vclk_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_TFT_CLI_CLK:
        case 20:
            return w218x_clock_get_panel_port_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK_SOURCE:
            return clock_get_vclk_source_hz(s);
        case W218X_CLK_TEST_CNTL_TESTCLK_SEL_REFERENCE:
            return w218x_clock_get_reference_hz(s);
        default:
            return 0;
    }
}

void w218x_clock_test_write(W218xState *s, uint32_t value) {
    uint32_t old_value = s->mm[W218X_CLK_TEST_CNTL / 4];

    s->mm[W218X_CLK_TEST_CNTL / 4] = value & ~(W218X_CLK_TEST_CNTL_TEST_COUNT | W218X_CLK_TEST_CNTL_PLL_LOCKED);
    if (!(value & ~old_value & W218X_CLK_TEST_CNTL_START_CHECK_FREQ))
        return;

    uint32_t lock_time = s->mm[W218X_PLL_REF_FB_DIV / 4] >> W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME_SHIFT;
    uint32_t window = lock_time ? lock_time + 1 : TEST_WINDOW_DEFAULT;
    uint32_t reference_hz = w218x_clock_get_reference_hz(s);
    uint64_t tested_hz = (value & W218X_CLK_TEST_CNTL_UNK28) ? 0 : clock_get_tested_hz(s);

    s->clock_test_count = (tested_hz * window + reference_hz / 2) / reference_hz;
    s->clock_test_done_ns = w218x_clock_get_ns(s) + muldiv64(window, NANOSECONDS_PER_SECOND, reference_hz);
}

static bool clock_has_test_result(W218xState *s) {
    bool is_started = (s->mm[W218X_CLK_TEST_CNTL / 4] & W218X_CLK_TEST_CNTL_START_CHECK_FREQ) != 0;
    return is_started && w218x_clock_get_ns(s) >= s->clock_test_done_ns;
}

uint32_t w218x_clock_test_read(W218xState *s) {
    uint32_t value = s->mm[W218X_CLK_TEST_CNTL / 4] | W218X_CLK_TEST_CNTL_PLL_32_LOCKED;

    if (clock_is_pll2_locked(s))
        value |= W218X_CLK_TEST_CNTL_PLL_LOCKED;
    if (clock_has_test_result(s))
        value |= (s->clock_test_count & TEST_COUNT_MAX) << W218X_CLK_TEST_CNTL_TEST_COUNT_SHIFT;
    return value;
}

uint32_t w218x_clock_test_read_status(W218xState *s) {
    uint32_t value = s->mm[W218X_CLK_TEST_STATUS / 4] & ~W218X_CLK_TEST_STATUS_TEST_COUNT_INVALID;

    if (clock_has_test_result(s) && s->clock_test_count > TEST_COUNT_MAX)
        value |= W218X_CLK_TEST_STATUS_TEST_COUNT_INVALID;
    return value;
}

uint64_t w218x_clock_get_reference_ticks(W218xState *s) {
    int64_t elapsed_ns = w218x_clock_get_ns(s) - s->reference_base_ns;
    return s->reference_base_ticks +
        muldiv64(elapsed_ns, w218x_clock_get_reference_hz(s), NANOSECONDS_PER_SECOND);
}

int64_t w218x_clock_get_tick_ns(W218xState *s, uint64_t tick) {
    return s->power.slept_ns + s->reference_base_ns +
        muldiv64_round_up(tick - s->reference_base_ticks, NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s));
}

void w218x_clock_sync_reference(W218xState *s) {
    s->reference_base_ticks = w218x_clock_get_reference_ticks(s);
    s->reference_base_ns = w218x_clock_get_ns(s);
}

static bool timer_is_enabled(W218xState *s) {
    return (s->mm[W218X_TIMER_CNTL / 4] & W218X_TIMER_CNTL_TIMER_EN) != 0;
}

static uint64_t timer_get_elapsed_ticks(W218xState *s, uint64_t tick) {
    return timer_is_enabled(s) && tick > s->timer_base_tick ? tick - s->timer_base_tick : 0;
}

uint32_t w218x_timer_get_count(W218xState *s, uint64_t tick) {
    uint64_t period_ticks = (uint64_t) s->mm[W218X_TIMER_PERIOD / 4] + 1;
    return s->mm[W218X_TIMER_COUNT / 4] + timer_get_elapsed_ticks(s, tick) / period_ticks;
}

uint32_t w218x_timer_get_phase(W218xState *s) {
    uint64_t period_ticks = (uint64_t) s->mm[W218X_TIMER_PERIOD / 4] + 1;

    if (!timer_is_enabled(s))
        return s->timer_stopped_phase;
    return timer_get_elapsed_ticks(s, w218x_clock_get_reference_ticks(s)) % period_ticks;
}

void w218x_timer_sync(W218xState *s) {
    uint64_t now = w218x_clock_get_reference_ticks(s);
    uint32_t phase = w218x_timer_get_phase(s);

    s->mm[W218X_TIMER_COUNT / 4] = w218x_timer_get_count(s, now);
    s->timer_base_tick = now - phase;
    s->timer_stopped_phase = phase;
}
