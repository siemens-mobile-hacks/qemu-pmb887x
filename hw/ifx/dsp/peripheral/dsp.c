/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define DSP_OUTPUT_MASK (TEAK_DSP_DSPOUT_DSPOUT0 | TEAK_DSP_DSPOUT_DSPOUT1 | TEAK_DSP_DSPOUT_DSPOUT2)
#define DSP_INPUT_COUNT 2

typedef struct ControlState ControlState;

struct ControlState {
    uint16_t page;
    uint16_t inputs;
    uint16_t outputs;
    uint16_t output_events;
    DspHost host;
};

static void control_destroy(DspDevice *device) {
    g_free(device->state);
}

static void control_reset(DspDevice *device) {
    ControlState *state = device->state;
    state->page = 0;
    qatomic_set(&state->outputs, 0);
    qatomic_set(&state->output_events, 0);
    state->host.set_page(state->host.opaque, 0);
    state->host.set_core_disabled(state->host.opaque, false);
}

static bool control_read(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t *value) {
    ControlState *state = device->state;

    switch (offset) {
        case TEAK_DSP_ID:
            *value = device->dsp_config->hardware_version;
            break;

        case TEAK_DSP_DEBUG:
            *value = 0;
            break;

        case TEAK_DSP_PAGE:
            *value = state->page;
            break;

        case TEAK_DSP_DSPOUT:
            *value = qatomic_read(&state->outputs) |
                qatomic_read(&state->inputs) << TEAK_DSP_DSPOUT_DSPIN0_SHIFT;
            break;

        default:
            *value = 0;
            break;
    }

    dsp_device_debug_io(device, offset, *value, false, pc);
    return true;
}

static bool control_write(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t value) {
    ControlState *state = device->state;

    switch (offset) {
        case TEAK_DSP_CTRL:
            state->host.set_core_disabled(state->host.opaque, true);
            break;

        case TEAK_DSP_DSPOUT: {
            uint16_t outputs = value & DSP_OUTPUT_MASK;
            uint16_t changed = outputs ^ qatomic_read(&state->outputs);

            qatomic_set(&state->outputs, outputs);
            qatomic_or(&state->output_events, changed);
            break;
        }

        case TEAK_DSP_PAGE:
            state->page = value;
            state->host.set_page(state->host.opaque, value);
            break;
    }

    dsp_device_debug_io(device, offset, value, true, pc);
    return true;
}


static const DspDeviceOps control_ops = {
    .destroy = control_destroy,
    .reset = control_reset,
    .read = control_read,
    .write = control_write,
};

DspDevice *control_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    const DspHost *host
) {
    ControlState *state = g_new0(ControlState, 1);
    state->host = *host;
    return dsp_device_create(config, parent, &control_ops, state);
}

int control_set_input(DspDevice *device, size_t index, bool level) {
    ControlState *state = device->state;
    uint16_t mask;
    uint16_t old_inputs;

    g_assert(index < DSP_INPUT_COUNT);
    mask = (uint16_t) BIT(index);
    old_inputs = qatomic_read(&state->inputs);

    if (((old_inputs & mask) != 0) == level)
        return 0;

    if (level) {
        qatomic_or(&state->inputs, mask);
        return 1;
    }
    qatomic_and(&state->inputs, (uint16_t) ~mask);
    return -1;
}

uint16_t control_get_outputs(DspDevice *device) {
    ControlState *state = device->state;
    return qatomic_read(&state->outputs);
}

uint16_t control_take_output_events(DspDevice *device) {
    ControlState *state = device->state;
    return qatomic_xchg(&state->output_events, 0);
}
