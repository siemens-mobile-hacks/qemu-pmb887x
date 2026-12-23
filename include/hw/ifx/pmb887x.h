/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

#define TYPE_PMB887X_SOC "pmb887x-soc"
#define TYPE_PMB8875_SOC "pmb8875"
#define TYPE_PMB8876_SOC "pmb8876"

/* The SoC module and its GPIO line behind the dedicated chip pin @name, or NULL when the chip has no such pin. */
DeviceState *pmb887x_soc_find_dedicated_pin(DeviceState *soc, const char *name, const char **line);
