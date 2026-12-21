#pragma once

#include "tomlc17.h"
#include "qemu/osdep.h"

#include "hw/core/qdev.h"
#include "hw/core/pin-net.h"
#include "hw/arm/pmb887x/utils/toml.h"

typedef struct pmb887x_board_t pmb887x_board_t;

struct pmb887x_board_t {
	const char *vendor;
	const char *model;
	const char *cpu_type;
	DeviceState *soc;

	toml_result_t config_result;
	toml_datum_t config;

	PinNetList *nets;
};

void pmb887x_board_init(const char *config_file);
pmb887x_board_t *pmb887x_board(void);
