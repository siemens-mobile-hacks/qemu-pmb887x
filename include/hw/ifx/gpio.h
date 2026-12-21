/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"
#include "hw/core/pinmux.h"

enum IfxGpioPull {
    IFX_GPIO_PULL_NONE,
    IFX_GPIO_PULL_UP,
    IFX_GPIO_PULL_DOWN,
};

void ifx_gpio_add_function(
    DeviceState *dev,
    int pin,
    int alt,
    DeviceState *module,
    const char *line,
    int n,
    unsigned directions,
    enum IfxGpioPull pull
);
