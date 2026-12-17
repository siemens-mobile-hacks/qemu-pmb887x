#include "hw/arm/pmb887x/board/board.h"

#include "hw/arm/pmb887x/board/gpio.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/utils/toml.h"
#include "tomlc17.h"
#include "hw/core/hw-error.h"
#include "qemu/error-report.h"

static pmb887x_board_t *board = NULL;

#define BOARD_CONFIG_MAX_EXTENDS 8

static int find_cpu_by_name(const char *cpu_name);

static struct {
	uint32_t rev;
	uint32_t uid0;
	uint32_t uid1;
	uint32_t uid2;
} default_cpu_id[] = {
	[CPU_PMB8875] = { 0x05, 0x1324A000, 0x008D3106, 0x00051F1F },
	[CPU_PMB8876] = { 0x10, 0x006025DB, 0x180121A5, 0x00071303 },
};

static toml_result_t parse_config(const char *config_file) {
	toml_result_t config = toml_parse_file_ex(config_file);
	if (!config.ok) {
		error_report("Invalid board config %s: %s", config_file, config.errmsg);
		exit(EXIT_FAILURE);
	}
	return config;
}

static void merge_config(toml_result_t *config, toml_result_t layer, const char *layer_file) {
	if (!config->ok) {
		*config = layer;
		return;
	}

	toml_result_t merged_config = toml_merge(config, &layer);
	if (!merged_config.ok) {
		error_report("Invalid board config %s: %s", layer_file, merged_config.errmsg);
		exit(EXIT_FAILURE);
	}
	toml_free(*config);
	toml_free(layer);
	*config = merged_config;
}

static void load_mixin(const char *mixin_file, toml_result_t *config) {
	toml_result_t mixin = parse_config(mixin_file);
	toml_datum_t board_table = toml_seek(mixin.toptab, "board");
	if (board_table.type != TOML_UNKNOWN)
		toml_fail(board_table, "a mixin must not have a [board] table");
	merge_config(config, mixin, mixin_file);
}

static void load_board_config(const char *config_file, unsigned depth, toml_result_t *config) {
	if (depth > BOARD_CONFIG_MAX_EXTENDS) {
		error_report("Board config %s: too many nested extends", config_file);
		exit(EXIT_FAILURE);
	}

	toml_result_t board_config = parse_config(config_file);
	g_autofree char *config_dir = g_path_get_dirname(config_file);

	const char *base = toml_table_get_string(board_config.toptab, "board.extends", NULL, false);
	if (base) {
		g_autofree char *base_file = g_build_filename(config_dir, base, NULL);
		load_board_config(base_file, depth + 1, config);
	}

	toml_datum_t mixins = toml_table_get(board_config.toptab, TOML_ARRAY, "board.mixins", false);
	int mixin_count = mixins.type == TOML_UNKNOWN ? 0 : mixins.u.arr.size;
	for (int i = 0; i < mixin_count; i++) {
		g_autofree char *mixin_file = g_build_filename(config_dir, toml_array_get_string(mixins, i, NULL, true), NULL);
		load_mixin(mixin_file, config);
	}

	merge_config(config, board_config, config_file);
}

void pmb887x_board_init(const char *config_file) {
	board = g_new0(pmb887x_board_t, 1);

	load_board_config(config_file, 0, &board->config_result);
	board->config = board->config_result.toptab;

	board->vendor = toml_table_get_string(board->config, "board.vendor", NULL, true);
	board->model = toml_table_get_string(board->config, "board.model", NULL, true);
	board->cpu = find_cpu_by_name(toml_table_get_string(board->config, "board.cpu.type", NULL, true));

	fprintf(stderr, "Board: %s %s\n", board->vendor, board->model);

	board->cpu_rev = toml_table_get_uint32(board->config, "board.cpu.rev", default_cpu_id[board->cpu].rev, false);
	board->cpu_uid[0] = toml_table_get_uint32(board->config, "board.cpu.uid0", default_cpu_id[board->cpu].uid0, false);
	board->cpu_uid[1] = toml_table_get_uint32(board->config, "board.cpu.uid1", default_cpu_id[board->cpu].uid1, false);
	board->cpu_uid[2] = toml_table_get_uint32(board->config, "board.cpu.uid2", default_cpu_id[board->cpu].uid2, false);

	pmb887x_board_gpio_init();
}

pmb887x_board_t *pmb887x_board(void) {
	return board;
}

static int find_cpu_by_name(const char *cpu_name) {
	static struct {
		uint32_t id;
		char name[64];
	} cpu_list[] = {
		{ CPU_PMB8875, "pmb8875" },
		{ CPU_PMB8876, "pmb8876" },
	};

	for (size_t i = 0; i < ARRAY_SIZE(cpu_list); i++) {
		if (strcmp(cpu_name, cpu_list[i].name) == 0)
			return cpu_list[i].id;
	}
	error_report("Invalid CPU type: %s", cpu_name);
	exit(EXIT_FAILURE);
	return -1;
}
