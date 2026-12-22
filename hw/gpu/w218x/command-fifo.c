/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "regs.h"
#include "w218x.h"

/*
 * Measured on a W2182: these conditions hold the FIFO, every other bit passes. Only the frame events are known
 * to release them.
 */
#define WAIT_CONDITIONS 0x000039BE

#define ENGINE_REGS_BASE 0x2000

/* Host writes of these registers pass the FIFO like the writes of the CP. */
static bool command_fifo_is_register_queued(uint32_t offset) {
    return offset >= ENGINE_REGS_BASE || (offset >= W218X_SCRATCH_REG0 && offset <= W218X_SCRATCH_REG5);
}

bool w218x_command_fifo_is_full(W218xState *s) {
    return s->command_fifo.count == W218X_COMMAND_FIFO_ENTRIES;
}

static void command_fifo_push(W218xState *s, uint32_t offset, uint32_t value) {
    W218xCommandFifo *fifo = &s->command_fifo;

    if (w218x_command_fifo_is_full(s)) {
        DEBUG_GUEST_ERROR(&s->dbg, "command FIFO overflow: %04X = %08X\n", offset, value);
        return;
    }
    fifo->commands[fifo->count++] = (W218xCommand) { .offset = offset, .value = value };
}

/* A FIFO that is not held passes a write at once. */
void w218x_command_fifo_write(W218xState *s, uint32_t offset, uint32_t value) {
    if (s->command_fifo.wait_conditions) {
        command_fifo_push(s, offset, value);
    } else {
        w218x_mm_write(s, offset, value, true);
    }
}

void w218x_command_fifo_write_host(W218xState *s, uint32_t offset, uint32_t value, bool is_complete) {
    if (!s->command_fifo.wait_conditions || !command_fifo_is_register_queued(offset)) {
        w218x_mm_write(s, offset, value, is_complete);
    } else if (is_complete) {
        command_fifo_push(s, offset, value);
    }
}

void w218x_command_fifo_wait(W218xState *s, uint32_t conditions) {
    s->command_fifo.wait_conditions = conditions & WAIT_CONDITIONS;
    if (!s->command_fifo.wait_conditions)
        return;
    DEBUG_LOG(&s->dbg, "command FIFO waits for %08X\n", s->command_fifo.wait_conditions);
    w218x_engine_update(s);
    w218x_display_update(s);
}

void w218x_command_fifo_release(W218xState *s, uint32_t condition) {
    W218xCommandFifo *fifo = &s->command_fifo;

    if (!(fifo->wait_conditions & condition))
        return;
    fifo->wait_conditions &= ~condition;

    while (!fifo->wait_conditions && fifo->count) {
        W218xCommand command = fifo->commands[0];
        fifo->count--;
        memmove(&fifo->commands[0], &fifo->commands[1], fifo->count * sizeof(fifo->commands[0]));
        w218x_mm_write(s, command.offset, command.value, true);
    }
    w218x_engine_update(s);
    w218x_cp_kick(s);
}

/* GUI_IDLE is the event of the engine going idle, PM4_IDLE is set again as long as the CP is idle. */
void w218x_engine_update(W218xState *s) {
    bool is_active = s->cp.is_busy || s->command_fifo.wait_conditions;
    uint32_t *status = &s->mm[W218X_GEN_INT_STATUS / 4];

    if (!s->cp.is_busy)
        *status |= W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT;
    if (s->engine_active && !is_active)
        *status |= W218X_GEN_INT_STATUS_GUI_IDLE_STAT;
    s->engine_active = is_active;
    w218x_irq_update(s);
}

uint32_t w218x_engine_read_status(W218xState *s) {
    uint32_t status = s->mm[W218X_RBBM_STATUS / 4] & ~W218X_RBBM_STATUS_CMDFIFO_AVAIL;

    status |= W218X_COMMAND_FIFO_ENTRIES - s->command_fifo.count;
    if (s->engine_active)
        status |= W218X_RBBM_STATUS_GUI_ACTIVE;
    if (s->cp.is_busy)
        status |= W218X_RBBM_STATUS_CP_CMDSTRM_BUSY;
    if (s->command_fifo.wait_conditions)
        status |= W218X_RBBM_STATUS_CF_PIPE_BUSY | W218X_RBBM_STATUS_ENG_EV_BUSY;
    return status;
}
