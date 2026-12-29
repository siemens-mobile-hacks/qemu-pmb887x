/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_POWER_POWER_PIN_H
#define HW_POWER_POWER_PIN_H

#include "hw/analog/analog-wire.h"
#include "hw/core/pin-net.h"

/*
 * A power output is the source of a supply net. The chips on the net are told
 * about every new voltage, analog ports on it, such as a voltage divider, see
 * an analog wire driven to the same voltage.
 *
 * A power input is a supply pin of a chip. It is off until its net carries at
 * least the minimum voltage. A voltage above the absolute maximum burns the
 * chip: the input stays off until the emulator exits, also over a reset.
 */

typedef struct PowerOutput PowerOutput;
typedef struct PowerInput PowerInput;
typedef struct PowerInputSpec PowerInputSpec;

struct PowerOutput {
    PinSupply *supply;
    AnalogWire *wire;
    double ohms;
};

/**
 * PowerInputSpec - the limits of a supply pin
 * @name: the pin name
 * @min_mv: the lowest operating voltage
 * @max_mv: the highest operating voltage, 0 if unknown
 * @absolute_max_mv: the absolute maximum rating, 0 if unknown
 */
struct PowerInputSpec {
    const char *name;
    uint32_t min_mv;
    uint32_t max_mv;
    uint32_t absolute_max_mv;
};

enum PowerInputState {
    POWER_INPUT_OFF,
    POWER_INPUT_ON,
    POWER_INPUT_BURNT,
};

struct PowerInput {
    DeviceState *dev;
    const PowerInputSpec *spec;
    PinSupply *supply;
    enum PowerInputState state;
    void (*changed)(PowerInput *input);
};

/**
 * power_output_init - add the power output @name to @dev
 * @output: the output, off at first
 * @dev: the device
 * @name: the pin name
 * @ohms: the source resistance that analog ports see
 */
void power_output_init(PowerOutput *output, DeviceState *dev, const char *name, double ohms);

void power_output_set(PowerOutput *output, uint32_t millivolts);

/**
 * power_input_init - add the supply pin of @spec to @dev
 * @input: the input, off at first
 * @dev: the device
 * @spec: the limits of the pin
 * @changed: called when power_input_is_on() changes
 */
void power_input_init(PowerInput *input, DeviceState *dev, const PowerInputSpec *spec,
                      void (*changed)(PowerInput *input));

bool power_input_is_on(const PowerInput *input);

#endif
