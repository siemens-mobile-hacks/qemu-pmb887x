#pragma once

#include "qemu/osdep.h"
#include "hw/core/qdev.h"
#include "qapi/qapi-types-ui.h"
#include "tomlc17.h"

bool board_find_keycode(const char *name, QKeyCode *qcode);
void board_key_matrix_configure(GHashTable *_devices, DeviceState *dev, toml_datum_t table);
void board_key_switch_configure(GHashTable *_devices, DeviceState *dev, toml_datum_t table);
