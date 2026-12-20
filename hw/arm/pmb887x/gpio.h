#pragma once

#include "qemu/osdep.h"
#include "hw/core/pinmux.h"
#include "hw/timer/pwm-bus.h"
#include "hw/arm/pmb887x/gen/cpu_modules.h"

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
void pmb887x_gpio_connect_pwm(DeviceState *dev, int pin, int alt, PWMBus *bus);
