/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define TIMER1_DIVIDER      384U
#define TIMER1_RESTART_CYCLES   3U
#define TIMER_INTERRUPT_GROUP   2

typedef struct Timer1State Timer1State;

struct Timer1State {
    uint16_t control;
    uint16_t counter;
    uint16_t compare[2];
    size_t prescaler;
    size_t restart_cycles;
    bool restart_pending;
    DspDevice *interrupt;
    DspHost host;
};

static void timer1_destroy(DspDevice *device) {
    g_free(device->state);
}

static void timer1_reset(DspDevice *device) {
    Timer1State *state = device->state;
    state->control = 0;
    state->counter = 0;
    state->prescaler = 0;
    state->restart_cycles = 0;
    state->restart_pending = false;
    state->compare[0] = TEAK_TMR1_INT0_T1INT0;
    state->compare[1] = TEAK_TMR1_INT1_T1INT1;
}

static bool timer1_read(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t *value) {
    Timer1State *state = device->state;

    switch (offset) {
        case TEAK_TMR1_CTRL:
            *value = state->control;
            break;

        case TEAK_TMR1_CNT:
            *value = state->counter;
            break;

        case TEAK_TMR1_INT0:
            *value = state->compare[0];
            break;

        case TEAK_TMR1_INT1:
            *value = state->compare[1];
            break;

        default:
            *value = 0;
            break;
    }

    dsp_device_debug_io(device, offset, *value, false, pc);
    return true;
}

static bool timer1_write(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t value) {
    Timer1State *state = device->state;

    switch (offset) {
        case TEAK_TMR1_CTRL:
            if ((value & TEAK_TMR1_CTRL_DT1ENA) == 0) {
                state->control = 0;
                state->restart_cycles = 0;
                state->restart_pending = false;
            } else if ((value & TEAK_TMR1_CTRL_RESTART) != 0) {
                state->control = TEAK_TMR1_CTRL_DT1ENA;
                state->restart_cycles = TIMER1_RESTART_CYCLES;
                state->restart_pending = true;
            } else {
                state->control |= TEAK_TMR1_CTRL_DT1ENA;
            }
            break;

        case TEAK_TMR1_INT0:
            state->compare[0] = value & TEAK_TMR1_INT0_T1INT0;
            break;

        case TEAK_TMR1_INT1:
            state->compare[1] = value & TEAK_TMR1_INT1_T1INT1;
            break;
    }

    if (state->host.events_changed != NULL)
        state->host.events_changed(state->host.opaque);
    dsp_device_debug_io(device, offset, value, true, pc);
    return true;
}

void timer1_advance(DspDevice *device, size_t cycles) {
    Timer1State *state = device->state;

    if (state->restart_pending) {
        if (cycles < state->restart_cycles) {
            state->restart_cycles -= cycles;
            return;
        }
        cycles -= state->restart_cycles;
        state->counter = 0;
        state->prescaler = 0;
        state->restart_cycles = 0;
        state->control |= TEAK_TMR1_CTRL_DT1ACT;
        state->restart_pending = false;
    }

    if ((state->control & TEAK_TMR1_CTRL_DT1ACT) == 0)
        return;

    state->prescaler += cycles;
    while (state->prescaler >= TIMER1_DIVIDER) {
        uint16_t interrupts = 0;

        state->prescaler -= TIMER1_DIVIDER;
        state->counter++;

        if (state->counter == state->compare[0])
            interrupts |= TEAK_INT_FINT1_TMR10;
        if (state->counter == state->compare[1])
            interrupts |= TEAK_INT_FINT1_TMR11;
        if (interrupts != 0)
            dsp_int_set_flags(state->interrupt, TIMER_INTERRUPT_GROUP, interrupts);

        if (state->counter == TEAK_TMR1_CNT_T1CNT) {
            state->control &= (uint16_t) ~TEAK_TMR1_CTRL_DT1ACT;
            break;
        }
    }
}


static const DspDeviceOps timer1_ops = {
    .destroy = timer1_destroy,
    .reset = timer1_reset,
    .read = timer1_read,
    .write = timer1_write,
};

DspDevice *timer1_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host
) {
    Timer1State *state = g_new0(Timer1State, 1);
    state->interrupt = interrupt;
    state->host = *host;
    return dsp_device_create(config, parent, &timer1_ops, state);
}

bool timer1_is_active(const DspDevice *device) {
    const Timer1State *state = device->state;
    return state->restart_pending || (state->control & TEAK_TMR1_CTRL_DT1ACT) != 0;
}

size_t timer1_get_cycles_until_interrupt(const DspDevice *device) {
    const Timer1State *state = device->state;
    uint16_t counter = state->restart_pending ? 0 : state->counter;
    size_t prescaler = state->restart_pending ? 0 : state->prescaler;
    size_t ticks = SIZE_MAX;

    for (size_t i = 0; i < ARRAY_SIZE(state->compare); i++) {
        if (state->compare[i] > counter)
            ticks = MIN(ticks, (size_t) (state->compare[i] - counter));
    }
    if (ticks == SIZE_MAX)
        return SIZE_MAX;
    return state->restart_cycles + ticks * TIMER1_DIVIDER - prescaler;
}
