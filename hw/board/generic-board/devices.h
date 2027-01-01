#pragma once

#include "qemu/osdep.h"
#include "hw/core/qdev.h"
#include "tomlc17.h"

void board_init_device_props(DeviceState *dev, toml_datum_t table);
void board_init_devices(Object *gsm_network);
DeviceState *board_find_device(GHashTable *devices, const char *name);
