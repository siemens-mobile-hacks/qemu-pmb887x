/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/power/power-pin.h"
#include "qemu/error-report.h"

void power_output_init(PowerOutput *output, DeviceState *dev, const char *name, double ohms) {
    output->ohms = ohms;
    output->wire = analog_wire_init(dev, name);
    output->supply = pin_supply_new_source(dev, name);
    analog_wire_set_source(output->wire, 0, ohms);
}

void power_output_set(PowerOutput *output, uint32_t millivolts) {
    analog_wire_set_source(output->wire, millivolts / 1000.0, output->ohms);
    pin_supply_set(output->supply, millivolts);
}

static const char *power_input_get_chip(const PowerInput *input) {
    return input->dev->id ? input->dev->id : object_get_typename(OBJECT(input->dev));
}

static enum PowerInputState power_input_get_state(const PowerInput *input, uint32_t millivolts) {
    const PowerInputSpec *spec = input->spec;

    if (spec->absolute_max_mv && millivolts > spec->absolute_max_mv)
        return POWER_INPUT_BURNT;
    return millivolts && millivolts >= spec->min_mv ? POWER_INPUT_ON : POWER_INPUT_OFF;
}

static void power_input_report(const PowerInput *input, uint32_t millivolts) {
    const PowerInputSpec *spec = input->spec;
    const char *net = pin_net_get_label(pin_supply_get_net(input->supply));

    if (input->state == POWER_INPUT_BURNT) {
        error_report("%s: %s = %u mV from net '%s', absolute maximum %u mV: everything is fucking burnt",
            power_input_get_chip(input), spec->name, millivolts, net, spec->absolute_max_mv);
    } else if (spec->max_mv && millivolts > spec->max_mv) {
        warn_report("%s: %s = %u mV from net '%s' is above the operating maximum of %u mV",
            power_input_get_chip(input), spec->name, millivolts, net, spec->max_mv);
    } else if (millivolts && input->state == POWER_INPUT_OFF) {
        warn_report("%s: %s = %u mV from net '%s' is below the operating minimum of %u mV",
            power_input_get_chip(input), spec->name, millivolts, net, spec->min_mv);
    }
}

static void power_input_handle_voltage(void *opaque, uint32_t millivolts) {
    PowerInput *input = opaque;
    if (input->state == POWER_INPUT_BURNT)
        return;

    bool was_on = power_input_is_on(input);
    input->state = power_input_get_state(input, millivolts);
    power_input_report(input, millivolts);
    if (power_input_is_on(input) != was_on)
        input->changed(input);
}

void power_input_init(PowerInput *input, DeviceState *dev, const PowerInputSpec *spec,
                      void (*changed)(PowerInput *input)) {
    input->dev = dev;
    input->spec = spec;
    input->changed = changed;
    input->supply = pin_supply_new_sink(dev, spec->name, power_input_handle_voltage, input);
}

bool power_input_is_on(const PowerInput *input) {
    return input->state == POWER_INPUT_ON;
}
