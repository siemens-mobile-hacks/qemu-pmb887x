/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

/*
 * The CP, the IDCT, the 2D engine and the memory DMA take turns. A turn must be shorter than the time to draw the host
 * data of a full FIFO.
 */
#define TURN_CLOCKS 32
#define TIMER_PERIOD_NS (50 * SCALE_US)

static void engine_advance(void *opaque) {
    W218xState *s = opaque;
    W218xEngine *engine = &s->engine;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t turn_ns = muldiv64(TURN_CLOCKS, NANOSECONDS_PER_SECOND, w218x_clock_get_system_hz(s));

    engine->is_advancing = true;
    while (engine->has_work && engine->time_ns + turn_ns <= now) {
        engine->time_ns += turn_ns;
        qatomic_set(&engine->has_work, false);
        w218x_cp_run(s, TURN_CLOCKS);
        w218x_idct_run(s, TURN_CLOCKS);
        w218x_2d_run(s, TURN_CLOCKS);
        w218x_dma_run(s, TURN_CLOCKS);
    }
    engine->is_advancing = false;

    if (!engine->has_work && s->cp.is_polling) {
        qatomic_set(&engine->has_work, true);
        engine->time_ns = now;
    }
    if (engine->has_work && !timer_pending(&engine->timer))
        timer_mod(&engine->timer, now + TIMER_PERIOD_NS);
    w218x_engine_update(s);
}

/* One of the units can continue. */
void w218x_engine_kick(W218xState *s) {
    W218xEngine *engine = &s->engine;
    bool is_sleeping = !engine->has_work && !engine->is_advancing;

    qatomic_set(&engine->has_work, true);
    if (!is_sleeping)
        return;
    engine->time_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    timer_mod(&engine->timer, engine->time_ns + TIMER_PERIOD_NS);
}

/* An access of the host sees the state of its own time. */
void w218x_engine_sync(W218xState *s) {
    if (s->engine.has_work && !s->engine.is_advancing && s->power.mode != W218X_POWER_SUSPEND)
        engine_advance(s);
}

/* GUI_IDLE is the event of the engine going idle, PM4_IDLE is set again as long as the CP is idle. */
void w218x_engine_update(W218xState *s) {
    bool is_active = s->cp.is_busy || w218x_2d_is_busy(s) || s->command_fifo.count || s->command_fifo.wait_conditions;
    bool was_active = s->engine.is_active;
    /* Measured on a W2182: a stalled DMA keeps the chip awake, WAIT_UNTIL does not. */
    bool is_keeping_awake = (is_active && !s->command_fifo.wait_conditions) || s->dma.is_active;
    bool was_keeping_awake = s->engine.is_keeping_awake;
    uint32_t *status = &s->mm[W218X_GEN_INT_STATUS / 4];

    if (!s->cp.is_busy)
        *status |= W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT;
    if (was_active && !is_active)
        *status |= W218X_GEN_INT_STATUS_GUI_IDLE_STAT;
    if (w218x_cp_is_above_watermark(s))
        *status |= W218X_GEN_INT_STATUS_RB_WATERMARK_STAT;
    s->engine.is_active = is_active;
    s->engine.is_keeping_awake = is_keeping_awake;
    w218x_irq_update(s);
    if (is_active != was_active || is_keeping_awake != was_keeping_awake)
        w218x_power_handle_engine(s);
}

uint32_t w218x_engine_read_status(W218xState *s) {
    const W218xCommandFifo *fifo = &s->command_fifo;
    uint32_t status = s->mm[W218X_RBBM_STATUS / 4] & ~W218X_RBBM_STATUS_CMDFIFO_AVAIL;

    status |= W218X_COMMAND_FIFO_ENTRIES - MIN(fifo->count, W218X_COMMAND_FIFO_ENTRIES);
    if (s->engine.is_active)
        status |= W218X_RBBM_STATUS_GUI_ACTIVE;
    if (s->cp.is_busy)
        status |= W218X_RBBM_STATUS_CP_CMDSTRM_BUSY;
    if (w218x_2d_is_busy(s))
        status |= W218X_RBBM_STATUS_E2_BUSY;
    if (fifo->count || fifo->wait_conditions)
        status |= W218X_RBBM_STATUS_CF_PIPE_BUSY;
    if (fifo->wait_conditions)
        status |= W218X_RBBM_STATUS_ENG_EV_BUSY;
    if (s->image_path.is_processing || w218x_idct_is_busy(s))
        status |= W218X_RBBM_STATUS_JM_BUSY;
    return status;
}

void w218x_engine_reset(W218xState *s) {
    qatomic_set(&s->engine.has_work, false);
    s->engine.is_active = false;
    s->engine.is_keeping_awake = false;
    timer_del(&s->engine.timer);
    s->command_fifo.count = 0;
    s->command_fifo.wait_conditions = 0;
    w218x_cp_reset(s);
    w218x_2d_reset(s);
    w218x_dma_reset(s);
}

void w218x_engine_init(W218xState *s) {
    timer_init_ns(&s->engine.timer, QEMU_CLOCK_VIRTUAL, engine_advance, s);
}
