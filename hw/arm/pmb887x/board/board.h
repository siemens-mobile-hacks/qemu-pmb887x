#pragma once

#include "tomlc17.h"
#include "qemu/osdep.h"

#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/core/pin-net.h"
#include "hw/arm/pmb887x/utils/toml.h"

typedef struct pmb887x_board_t pmb887x_board_t;

struct pmb887x_board_t {
	const char *vendor;
	const char *model;
	uint32_t cpu;
	uint32_t cpu_rev;
	uint32_t cpu_uid[3];

	toml_result_t config_result;
	toml_datum_t config;

	const char **gpio_names;
	PinNetList *nets;

	uint32_t flash_offset;
};

void pmb887x_board_init(const char *config_file);
pmb887x_board_t *pmb887x_board(void);
