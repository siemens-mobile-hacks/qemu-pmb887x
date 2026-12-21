#pragma once

#include "qemu/osdep.h"
#include "hw/core/pinmux.h"

enum pmb887x_gpio_pull {
    PMB887X_GPIO_PULL_NONE,
    PMB887X_GPIO_PULL_UP,
    PMB887X_GPIO_PULL_DOWN,
};

void pmb887x_gpio_add_function(
    DeviceState *dev,
    int pin,
    int alt,
    DeviceState *module,
    const char *line,
    int n,
    unsigned directions,
    enum pmb887x_gpio_pull pull
);
