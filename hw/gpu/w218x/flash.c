/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

typedef struct FlashOutput FlashOutput;

struct FlashOutput {
    enum W218xGpioGroup group;
    uint8_t pin;
    uint32_t enable;
    uint32_t active_low;
};

static const FlashOutput FLASH_OUTPUTS[] = {
    { W218X_GPIO_GROUP_0, 3, W218X_FLASH_CNTL_FLASH_OUT_GPIO3_EN, W218X_FLASH_CNTL_FLASH_OUT_GPIO3_POL },
    { W218X_GPIO_GROUP_16, 1, W218X_FLASH_CNTL_FLASH_OUT_GPIO17_EN, W218X_FLASH_CNTL_FLASH_OUT_GPIO17_POL },
    { W218X_GPIO_GROUP_16, 2, W218X_FLASH_CNTL_FLASH_OUT_GPIO18_EN, W218X_FLASH_CNTL_FLASH_OUT_GPIO18_POL },
};

uint32_t w218x_flash_override_levels(W218xState *s, enum W218xGpioGroup group, uint32_t levels) {
    uint32_t control = s->mm[W218X_FLASH_CNTL / 4];

    for (size_t i = 0; i < ARRAY_SIZE(FLASH_OUTPUTS); i++) {
        const FlashOutput *output = &FLASH_OUTPUTS[i];
        bool is_active_low = (control & output->active_low) != 0;
        if (output->group == group && (control & output->enable))
            levels = deposit32(levels, output->pin, 1, s->flash.is_on != is_active_low);
    }
    return levels;
}

static bool flash_is_in_reset(W218xState *s) {
    return (s->mm[W218X_FLASH_CNTL / 4] & W218X_FLASH_CNTL_FLASH_RESET) != 0;
}

static int64_t flash_ticks_to_ns(W218xState *s, uint32_t ticks) {
    uint64_t vclk_periods = (uint64_t) ticks * (s->mm[W218X_FLASH_TICK / 4] & W218X_FLASH_TICK_TICK_DIV);

    return muldiv64(vclk_periods, NANOSECONDS_PER_SECOND, w218x_clock_get_vclk_hz(s));
}

static void flash_stop_pulses(W218xState *s) {
    timer_del(&s->flash.edge_timer);
    s->flash.pulses_left = 0;
    s->flash.is_on = false;
}

/* Pulses without a pause join. */
static void flash_run_pulses(W218xState *s) {
    W218xFlash *flash = &s->flash;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (flash->pulses_left && flash->next_edge_ns <= now_ns && w218x_clock_get_vclk_hz(s)) {
        uint32_t timing = s->mm[flash->pulse_register / 4];
        if (flash->is_on) {
            uint32_t pause = timing & W218X_FLASH_PULSE_PULSE_PAUSE;
            flash->pulses_left--;
            flash->next_edge_ns += flash_ticks_to_ns(s, pause);
        } else {
            uint32_t width = (timing & W218X_FLASH_PULSE_PULSE_WIDTH) >> W218X_FLASH_PULSE_PULSE_WIDTH_SHIFT;
            flash->next_edge_ns += flash_ticks_to_ns(s, width);
        }
        flash->is_on = !flash->is_on;
    }

    if (flash->pulses_left && w218x_clock_get_vclk_hz(s)) {
        timer_mod(&flash->edge_timer, flash->next_edge_ns);
    } else {
        flash_stop_pulses(s);
    }
}

static void flash_handle_edge(void *opaque) {
    flash_run_pulses(opaque);
    w218x_gpio_update(opaque);
}

static void flash_start_pulses(W218xState *s, uint32_t pulse_register, uint32_t count, uint32_t delay) {
    W218xFlash *flash = &s->flash;

    flash_stop_pulses(s);
    if (!w218x_clock_get_vclk_hz(s))
        return;
    flash->pulse_register = pulse_register;
    flash->pulses_left = count;
    flash->next_edge_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + flash_ticks_to_ns(s, delay);
    flash_run_pulses(s);
}

static void flash_start_preflash(W218xState *s) {
    uint32_t count = s->mm[W218X_FLASH_PULSE_COUNT / 4] & W218X_FLASH_PULSE_COUNT_PREFLASH_PULSES;
    uint32_t delay = s->mm[W218X_FLASH_DELAY / 4] & W218X_FLASH_DELAY_PREFLASH_DELAY;

    flash_start_pulses(s, W218X_PREFLASH_PULSE, count, delay);
}

static void flash_start_mainflash(W218xState *s) {
    W218xFlash *flash = &s->flash;
    uint32_t count = (s->mm[W218X_FLASH_PULSE_COUNT / 4] & W218X_FLASH_PULSE_COUNT_FLASH_PULSES) >>
        W218X_FLASH_PULSE_COUNT_FLASH_PULSES_SHIFT;
    uint32_t delay = (s->mm[W218X_FLASH_DELAY / 4] & W218X_FLASH_DELAY_FLASH_DELAY) >>
        W218X_FLASH_DELAY_FLASH_DELAY_SHIFT;
    uint32_t frames = (s->mm[W218X_FLASH_CNTL / 4] & W218X_FLASH_CNTL_FRAMES_FLASH_TO_CAPTURE) >>
        W218X_FLASH_CNTL_FRAMES_FLASH_TO_CAPTURE_SHIFT;

    flash_start_pulses(s, W218X_FLASH_PULSE, count, delay);
    if (flash->is_capture_held && !flash->frames_to_capture)
        flash->frames_to_capture = frames + 1;
}

/*
 * Measured on a W2182: without a preflash the main flash comes at the first VSYNC but at the second edge of FLASH_IN,
 * and the sequence takes two edges. A preflash takes the first edge and makes the sequence FRAMES + 3 edges long.
 */
static void flash_handle_trigger(W218xState *s) {
    W218xFlash *flash = &s->flash;
    uint32_t control = s->mm[W218X_FLASH_CNTL / 4];
    bool has_preflash = (control & W218X_FLASH_CNTL_PREFLASH_EN) != 0;
    uint32_t main_edge = (control & W218X_FLASH_CNTL_FLASH_IN_TRIGGER) ? 1 : 0;
    uint32_t sequence_edges = 2;

    if (!flash->is_running)
        return;
    if (has_preflash) {
        uint32_t frames = (control & W218X_FLASH_CNTL_FRAMES_PREFLASH_TO_MAINFLASH) >>
            W218X_FLASH_CNTL_FRAMES_PREFLASH_TO_MAINFLASH_SHIFT;
        main_edge = frames + 1;
        sequence_edges = frames + 3;
    }

    if (flash->trigger_edge >= sequence_edges) {
        flash->trigger_edge = 0;
        flash->is_running = !(control & W218X_FLASH_CNTL_SINGLE) || !flash->is_started;
        if (!flash->is_running)
            return;
    }
    if (has_preflash && flash->trigger_edge == 0)
        flash_start_preflash(s);
    if (flash->trigger_edge == main_edge)
        flash_start_mainflash(s);
    flash->trigger_edge++;
    w218x_gpio_update(s);
}

/* Measured on a W2182: only the frames of a capture count. */
void w218x_flash_handle_frame(W218xState *s, bool is_capturing) {
    W218xFlash *flash = &s->flash;

    if (flash->frames_to_capture) {
        flash->frames_to_capture--;
        flash->is_capture_held = flash->frames_to_capture != 0;
    }
    if (is_capturing && !(s->mm[W218X_FLASH_CNTL / 4] & W218X_FLASH_CNTL_FLASH_IN_TRIGGER))
        flash_handle_trigger(s);
}

void w218x_flash_handle_input(W218xState *s, bool level) {
    uint32_t control = s->mm[W218X_FLASH_CNTL / 4];
    bool is_falling = (control & W218X_FLASH_CNTL_FLASH_IN_FALLING) != 0;

    if (level == s->flash.input_level)
        return;
    s->flash.input_level = level;
    if ((control & W218X_FLASH_CNTL_FLASH_IN_TRIGGER) && level != is_falling)
        flash_handle_trigger(s);
}

static bool flash_has_output(W218xState *s) {
    uint32_t enables = W218X_FLASH_CNTL_FLASH_OUT_GPIO3_EN | W218X_FLASH_CNTL_FLASH_OUT_GPIO17_EN |
        W218X_FLASH_CNTL_FLASH_OUT_GPIO18_EN;

    return (s->mm[W218X_FLASH_CNTL / 4] & enables) != 0;
}

/* Measured on a W2182: an enabled output flashes without a start too, then SINGLE has no effect. */
static void flash_run_unstarted(W218xState *s) {
    W218xFlash *flash = &s->flash;

    if (flash->is_started || flash->is_running || !flash_has_output(s))
        return;
    flash->is_running = true;
    flash->trigger_edge = 0;
}

/*
 * Measured on a W2182: only a change from 0 to 1 starts a sequence and holds the capture. A write of 0 keeps the
 * sequence, but cancels SINGLE and the hold.
 */
void w218x_flash_write_start(W218xState *s, uint32_t value) {
    W218xFlash *flash = &s->flash;
    bool is_started = (value & W218X_FLASH_START_START) != 0;

    if (is_started == flash->is_started || flash_is_in_reset(s))
        return;
    flash->is_started = is_started;
    flash->is_capture_held = is_started;
    flash->frames_to_capture = 0;
    if (is_started) {
        flash->is_running = true;
        flash->trigger_edge = 0;
    } else {
        flash_run_unstarted(s);
    }
}

void w218x_flash_update(W218xState *s) {
    if (flash_is_in_reset(s)) {
        w218x_flash_reset(s);
    } else {
        flash_run_unstarted(s);
    }
    w218x_gpio_update(s);
}

void w218x_flash_reset(W218xState *s) {
    flash_stop_pulses(s);
    s->flash.is_started = false;
    s->flash.is_running = false;
    s->flash.is_capture_held = false;
    s->flash.frames_to_capture = 0;
}

void w218x_flash_init(W218xState *s) {
    timer_init_ns(&s->flash.edge_timer, QEMU_CLOCK_VIRTUAL, flash_handle_edge, s);
}
