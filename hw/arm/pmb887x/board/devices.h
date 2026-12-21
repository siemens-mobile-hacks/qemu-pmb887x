#pragma once

#include "qemu/osdep.h"
#include "hw/core/qdev.h"
#include "tomlc17.h"

void pmb887x_board_init_device_props(DeviceState *dev, toml_datum_t table);
void pmb887x_board_init_devices(BusState *memory_bus, Object *gsm_network);
Object *pmb887x_board_find_bus(GHashTable *devices, const char *name);
