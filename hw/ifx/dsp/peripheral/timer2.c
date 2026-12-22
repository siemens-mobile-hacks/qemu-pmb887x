/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define TIMER2_DIVIDER      96U
#define TIMER_INTERRUPT_GROUP   2

typedef struct Timer2State Timer2State;

struct Timer2State {
    uint16_t control;
    uint16_t counter;
    uint16_t maximum;
    size_t prescaler;
    DspDevice *interrupt;
    DspHost host;
};

static void timer2_destroy(DspDevice *device) {
    g_free(device->state);
}

static void timer2_reset(DspDevice *device) {
    Timer2State *state = device->state;

    state->control = 0;
    state->counter = 0;
    state->maximum = TEAK_TMR2_MAX_T2MAX;
    state->prescaler = 0;
}

static bool timer2_read(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t *value) {
    Timer2State *state = device->state;

    switch (offset) {
        case TEAK_TMR2_CTRL:
            *value = state->control;
            break;

        case TEAK_TMR2_CNT:
            *value = state->counter;
            break;

        case TEAK_TMR2_MAX:
            *value = state->maximum;
            break;

        default:
            *value = 0;
            break;
    }

    dsp_device_debug_io(device, offset, *value, false, pc);
    return true;
}

static bool timer2_write(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t value) {
    Timer2State *state = device->state;

    switch (offset) {
        case TEAK_TMR2_CTRL:
            state->control = value & TEAK_TMR2_CTRL_DT2ACT;
            if (state->control != 0)
                state->prescaler = 0;
            break;

        case TEAK_TMR2_CNT:
            if ((state->control & TEAK_TMR2_CTRL_DT2ACT) == 0)
                state->counter = value;
            break;

        case TEAK_TMR2_MAX:
            state->maximum = value;
            break;
    }

    if (state->host.events_changed != NULL)
        state->host.events_changed(state->host.opaque);
    dsp_device_debug_io(device, offset, value, true, pc);
    return true;
}

void timer2_advance(DspDevice *device, size_t cycles) {
    Timer2State *state = device->state;
    size_t ticks = (state->prescaler + cycles) / TIMER2_DIVIDER;
    bool interrupt = false;

    state->prescaler = (state->prescaler + cycles) % TIMER2_DIVIDER;
    while (ticks != 0) {
        ticks--;
        if (state->counter == state->maximum) {
            state->counter = 0;
            continue;
        }
        state->counter++;
        if (state->counter == state->maximum)
            interrupt = true;
    }
    if (interrupt)
        dsp_int_set_flags(state->interrupt, TIMER_INTERRUPT_GROUP, TEAK_INT_FINT1_TMR2);
}


static const DspDeviceOps timer2_ops = {
    .destroy = timer2_destroy,
    .reset = timer2_reset,
    .read = timer2_read,
    .write = timer2_write,
};

DspDevice *timer2_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host
) {
    Timer2State *state = g_new0(Timer2State, 1);
    state->interrupt = interrupt;
    state->host = *host;
    return dsp_device_create(config, parent, &timer2_ops, state);
}

bool timer2_is_active(const DspDevice *device) {
    const Timer2State *state = device->state;
    return (state->control & TEAK_TMR2_CTRL_DT2ACT) != 0;
}

size_t timer2_get_cycles_until_interrupt(const DspDevice *device) {
    const Timer2State *state = device->state;

    if (state->maximum == 0)
        return SIZE_MAX;

    size_t ticks = (uint16_t) (state->maximum - state->counter);
    if (ticks == 0)
        ticks = (size_t) state->maximum + 1;
    return ticks * TIMER2_DIVIDER - state->prescaler;
}
