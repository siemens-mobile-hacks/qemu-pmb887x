#pragma once

#include "qemu/osdep.h"
#include "tomlc17.h"

/* Memory kinds that index the code fetch and literal load costs of the board memory timings. */
enum {
	PMB887X_FETCH_SDRAM = 1,
	PMB887X_FETCH_FLASH,
	PMB887X_FETCH_SRAM,
};

DeviceState *pmb887x_board_create_nor_flash(const char *id, toml_datum_t table);
