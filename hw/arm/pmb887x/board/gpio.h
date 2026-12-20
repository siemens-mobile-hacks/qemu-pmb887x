#pragma once
#include "qemu/osdep.h"
#include "hw/core/pin-net.h"

void pmb887x_board_gpio_init(void);
void pmb887x_board_nets_configure(PinNetList *nets);
void pmb887x_board_connect_line(DeviceState *dev, const char *line, int n, const char *spec);

DeviceState *pmb887x_gpio_new_wired_and(qemu_irq output, uint32_t lines);
void pmb887x_qdev_connect_gpio_out(DeviceState *dev, const char *name, int n, qemu_irq gpio_in);
qemu_irq pmb887x_qdev_get_gpio_in(DeviceState *dev, const char *name, int n);
