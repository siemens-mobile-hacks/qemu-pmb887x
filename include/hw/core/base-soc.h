/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_BASE_SOC_H
#define HW_CORE_BASE_SOC_H

#include "hw/core/qdev.h"

/*
 * A SoC that a board described by a config file can use. Besides the class
 * members below it has:
 * - a child "nets", the PinNetList with the nets of the chip pins;
 * - a child or a link for every module, named after the module;
 * - optionally a GPIO output "RESET_REQUEST", low while the board holds the
 *   chip in reset;
 * - optionally the boolean properties "memory-timing", "stop-on-exception"
 *   and "wait-for-serial".
 *
 * All modules and their GPIO lines exist before realize, so that the board
 * can connect its devices first. Realize completes the nets with
 * pin_net_list_realize() and pin_groups_resolve(). The SoC resets its CPU
 * itself.
 */
#define TYPE_BASE_SOC "base-soc"
OBJECT_DECLARE_TYPE(BaseSoc, BaseSocClass, BASE_SOC)

struct BaseSoc {
    DeviceState parent_obj;
};

struct BaseSocClass {
    DeviceClass parent_class;
    /*
     * Modules with a child bus "UART" in the order of -serial, NULL-terminated.
     * A chip may lack some of them.
     */
    const char *const *uarts;
    DeviceState *(*find_dedicated_pin)(BaseSoc *soc, const char *name, const char **line);
};

/**
 * base_soc_find_module: the module @name of @soc, or NULL.
 */
DeviceState *base_soc_find_module(BaseSoc *soc, const char *name);

/**
 * base_soc_find_dedicated_pin: the module behind the dedicated pin @name.
 *
 * Sets @line to the GPIO line of the module. Returns NULL when the chip has
 * no such pin.
 */
DeviceState *base_soc_find_dedicated_pin(BaseSoc *soc, const char *name, const char **line);

#endif
