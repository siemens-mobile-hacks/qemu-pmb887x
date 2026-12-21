#pragma once
#include "qemu/osdep.h"
#include "hw/core/pin-net.h"

void pmb887x_board_nets_configure(PinNetList *nets);
void pmb887x_board_connect_line(DeviceState *dev, const char *line, int n, const char *spec);
