#pragma once
#include "qemu/osdep.h"
#include "hw/core/pin-net.h"

void board_nets_init_aliases(PinNetList *nets);
void board_nets_init_resistors(PinNetList *nets);
void board_connect_line(DeviceState *dev, const char *line, int n, const char *spec);
