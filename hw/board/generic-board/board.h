#pragma once

#include "tomlc17.h"
#include "qemu/osdep.h"

#include "hw/core/base-soc.h"
#include "hw/core/pin-net.h"
#include "hw/board/generic-board/toml.h"

typedef struct board_t board_t;

struct board_t {
	const char *vendor;
	const char *model;
	BaseSoc *soc;

	toml_result_t config_result;
	toml_datum_t config;

	PinNetList *nets;
};

void board_init(const char *config_file);
board_t *board_get(void);
