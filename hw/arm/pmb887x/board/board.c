#include "hw/arm/pmb887x/board/board.h"

#include "hw/arm/pmb887x/utils/toml.h"
#include "tomlc17.h"
#include "hw/core/hw-error.h"
#include "qemu/error-report.h"

static pmb887x_board_t *board = NULL;

#define BOARD_CONFIG_MAX_EXTENDS 8
#define LINE_RANGE "\"([^\"\\[\\]\n]+)\\[(\\d{1,3})\\.\\.(\\d{1,3})\\]\""

static gboolean expand_line_range(const GMatchInfo *match, GString *result, gpointer config_file) {
	g_autofree char *line = g_match_info_fetch(match, 1);
	g_autofree char *line_first = g_match_info_fetch(match, 2);
	g_autofree char *line_last = g_match_info_fetch(match, 3);
	g_autofree char *target = g_match_info_fetch(match, 4);
	g_autofree char *target_first = g_match_info_fetch(match, 5);
	g_autofree char *target_last = g_match_info_fetch(match, 6);
	int first = atoi(line_first);
	int last = atoi(line_last);
	int target_offset = atoi(target_first) - first;

	if (first > last || last + target_offset != atoi(target_last)) {
		g_autofree char *pair = g_match_info_fetch(match, 0);
		error_report("Invalid board config %s: ranges do not match: %s", (const char *) config_file, pair);
		exit(EXIT_FAILURE);
	}

	for (int i = first; i <= last; i++) {
		const char *separator = i == first ? "" : ", ";
		g_string_append_printf(result, "%s\"%s%d\" = \"%s%d\"", separator, line, i, target, i + target_offset);
	}
	return false;
}

static char *expand_line_ranges(const char *text, const char *config_file) {
	g_autoptr(GRegex) regex = g_regex_new(LINE_RANGE " *= *" LINE_RANGE, G_REGEX_RAW, 0, NULL);
	char *expanded = g_regex_replace_eval(regex, text, -1, 0, 0, expand_line_range, (gpointer) config_file, NULL);

	g_autoptr(GRegex) unpaired_regex = g_regex_new(LINE_RANGE, G_REGEX_RAW, 0, NULL);
	g_autoptr(GMatchInfo) unpaired = NULL;
	if (g_regex_match(unpaired_regex, expanded, 0, &unpaired)) {
		g_autofree char *range = g_match_info_fetch(unpaired, 0);
		error_report("Invalid board config %s: range %s must connect to another range", config_file, range);
		exit(EXIT_FAILURE);
	}
	return expanded;
}

static toml_result_t parse_config(const char *config_file) {
	g_autoptr(GError) err = NULL;
	g_autofree char *source = NULL;
	if (!g_file_get_contents(config_file, &source, NULL, &err)) {
		error_report("Invalid board config %s: %s", config_file, err->message);
		exit(EXIT_FAILURE);
	}

	g_autofree char *text = expand_line_ranges(source, config_file);
	toml_result_t config = toml_parse_named(text, strlen(text), config_file);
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

	fprintf(stderr, "Board: %s %s\n", board->vendor, board->model);
}

pmb887x_board_t *pmb887x_board(void) {
	return board;
}
