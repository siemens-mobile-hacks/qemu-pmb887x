/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "regs.h"
#include "w218x.h"

/*
 * Measured on a W2182: these conditions hold the FIFO, every other bit passes. Only the frame events are known
 * to release them.
 */
#define FRAME_CONDITIONS 0x000039BE
/* Measured on a W2182: these conditions hold the FIFO while the 2D engine is busy. */
#define ENGINE_CONDITIONS (W218X_WAIT_UNTIL_WAIT_2D_IDLE | W218X_WAIT_UNTIL_WAIT_2D_IDLECLEAN)

#define ENGINE_REGS_BASE 0x2000
/* Measured on a W2182: a host write that waits for an engine that cannot go on has room for one write behind it. */
#define STUCK_HOST_ENTRIES 2

bool w218x_command_fifo_is_full(W218xState *s) {
    return s->command_fifo.count >= W218X_COMMAND_FIFO_ENTRIES;
}

static bool command_fifo_is_held(W218xState *s, uint32_t offset) {
    return s->command_fifo.wait_conditions || w218x_2d_is_blocked(s, offset);
}

/* Measured on a W2182: 33 to 35 host writes wait behind a running 2D operation, the later ones are lost. */
static void command_fifo_push(W218xState *s, uint32_t offset, uint32_t value) {
    W218xCommandFifo *fifo = &s->command_fifo;

    if (fifo->count == ARRAY_SIZE(fifo->commands)) {
        DEBUG_GUEST_ERROR(&s->dbg, "command FIFO overflow: %04X = %08X\n", offset, value);
        return;
    }
    fifo->commands[fifo->count++] = (W218xCommand) { .offset = offset, .value = value };
}

static bool command_fifo_has_wait(W218xState *s) {
    const W218xCommandFifo *fifo = &s->command_fifo;

    for (uint32_t i = 0; i < fifo->count; i++) {
        if (fifo->commands[i].offset == W218X_WAIT_UNTIL)
            return true;
    }
    return fifo->wait_conditions != 0;
}

/* Measured on a W2182: WAIT_UNTIL also holds the host writes of the scratch registers, the 2D engine does not. */
static bool command_fifo_is_host_write_queued(W218xState *s, uint32_t offset) {
    if (offset >= W218X_SCRATCH_REG0 && offset <= W218X_SCRATCH_REG5)
        return command_fifo_has_wait(s);
    return offset >= ENGINE_REGS_BASE && (s->command_fifo.count || command_fifo_is_held(s, offset));
}

static bool command_fifo_blocks_host(uint32_t offset) {
    return offset == W218X_DP_WRITE_MSK || w218x_2d_is_host_data(offset);
}

/* Measured on a W2182: the setup registers of the engine take any number of writes, these ones block the host. */
static bool command_fifo_is_stuck(W218xState *s) {
    const W218xCommandFifo *fifo = &s->command_fifo;
    bool is_engine_stuck = s->d2.is_hung || !s->d2.is_running;
    uint32_t first = 0;

    while (first < fifo->count && !command_fifo_blocks_host(fifo->commands[first].offset))
        first++;
    return is_engine_stuck && !command_fifo_has_wait(s) && fifo->count - first >= STUCK_HOST_ENTRIES;
}

/* A FIFO that is not held passes a write at once. */
void w218x_command_fifo_write(W218xState *s, uint32_t offset, uint32_t value) {
    if (s->command_fifo.count || command_fifo_is_held(s, offset)) {
        command_fifo_push(s, offset, value);
    } else {
        w218x_mm_write(s, offset, value, true);
    }
}

void w218x_command_fifo_write_host(W218xState *s, uint32_t offset, uint32_t value, bool is_complete) {
    if (!command_fifo_is_host_write_queued(s, offset)) {
        w218x_mm_write(s, offset, value, is_complete);
    } else if (is_complete && command_fifo_is_stuck(s)) {
        s->is_silent = true;
    } else if (is_complete) {
        command_fifo_push(s, offset, value);
    }
}

void w218x_command_fifo_wait(W218xState *s, uint32_t conditions) {
    s->command_fifo.wait_conditions = conditions & FRAME_CONDITIONS;
    if (w218x_2d_is_busy(s))
        s->command_fifo.wait_conditions |= conditions & ENGINE_CONDITIONS;
    if (!s->command_fifo.wait_conditions)
        return;
    DEBUG_LOG(&s->dbg, "command FIFO waits for %08X\n", s->command_fifo.wait_conditions);
    w218x_engine_update(s);
    w218x_display_update(s);
}

/* Execute the writes up to the first one that is held. */
void w218x_command_fifo_advance(W218xState *s) {
    W218xCommandFifo *fifo = &s->command_fifo;
    uint32_t old_count = fifo->count;

    if (!w218x_2d_is_busy(s))
        fifo->wait_conditions &= ~ENGINE_CONDITIONS;
    while (fifo->count && !command_fifo_is_held(s, fifo->commands[0].offset)) {
        W218xCommand command = fifo->commands[0];
        fifo->count--;
        memmove(&fifo->commands[0], &fifo->commands[1], fifo->count * sizeof(fifo->commands[0]));
        w218x_mm_write(s, command.offset, command.value, true);
    }
    if (fifo->count != old_count)
        w218x_engine_kick(s);
}

void w218x_command_fifo_release(W218xState *s, uint32_t conditions) {
    if (!(s->command_fifo.wait_conditions & conditions))
        return;
    w218x_engine_sync(s);
    s->command_fifo.wait_conditions &= ~conditions;
    w218x_command_fifo_advance(s);
    w218x_engine_update(s);
}
