#include "hw/arm/pmb887x/board/gpio.h"

#include "hw/arm/pmb887x/board/board.h"

#include "hw/arm/pmb887x/utils/toml.h"
#include "tomlc17.h"
#include "hw/core/hw-error.h"
#include "hw/core/qdev.h"
#include "qapi/error.h"
#include "qemu/error-report.h"

typedef struct pmb887x_qdev_search_result_t pmb887x_qdev_search_result_t;

struct pmb887x_qdev_search_result_t {
	const char *id;
	DeviceState *device;
};

static int find_qdev_by_id(Object *object, void *opaque) {
	pmb887x_qdev_search_result_t *result = opaque;
	DeviceState *device = (DeviceState *) object_dynamic_cast(object, TYPE_DEVICE);
	if (device && g_strcmp0(device->id, result->id) == 0) {
		result->device = device;
		return 1;
	}
	return 0;
}

static DeviceState *find_qdev(const char *id) {
	DeviceState *device = qdev_find_recursive(sysbus_get_default(), id);
	if (device)
		return device;

	pmb887x_qdev_search_result_t result = { .id = id };
	object_child_foreach_recursive(object_get_root(), find_qdev_by_id, &result);
	return result.device;
}

static PinNet *board_find_net(PinNetList *nets, const char *name) {
	PinNet *net = pin_net_list_find(nets, name);
	if (!net)
		hw_error("GPIO pin '%s' not found", name);
	return net;
}

static PinNet *board_get_device_line_net(PinNetList *nets, const char *spec) {
	const char *separator = strchr(spec, ':');
	g_autofree char *dev_id = g_strndup(spec, separator - spec);
	DeviceState *dev = find_qdev(dev_id);
	if (!dev)
		hw_error("Device not found: %s", dev_id);
	return pin_net_list_get_line(nets, dev, separator + 1, 0, &error_fatal);
}

static PinNet *board_get_net(const char *spec) {
	PinNetList *nets = pmb887x_board()->nets;

	if (strcmp(spec, "GND") == 0) {
		PinNet *gnd = pin_net_list_get(nets, spec);
		pin_net_tie(gnd, false);
		return gnd;
	}
	if (strchr(spec, ':'))
		return board_get_device_line_net(nets, spec);
	return board_find_net(nets, spec);
}

void pmb887x_board_connect_line(DeviceState *dev, const char *line, int n, const char *spec) {
	pin_net_attach(board_get_net(spec), dev, line, n, &error_fatal);
}

static void board_nets_init_pulls(void) {
	toml_datum_t table = toml_table_get(pmb887x_board()->config, TOML_TABLE, "gpio.pull-resistors", false);
	if (table.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < table.u.tab.size; i++) {
		const char *name = table.u.tab.key[i];
		PinNet *net = board_get_net(name);
		if (table.u.tab.value[i].type == TOML_STRING) {
			pin_net_pull_to(net, board_get_net(toml_table_get_string(table, name, NULL, true)));
			continue;
		}
		uint32_t level = toml_table_get_uint32(table, name, 0, true);
		if (level > 1)
			toml_fail(table.u.tab.value[i], "pull resistor level of '%s' must be 0, 1 or a supply net", name);
		pin_net_pull(net, level);
	}
}

/*
 * Fixed board inputs, such as hardware ID straps, act as strong external
 * resistors: the pad reads them as long as no output drives the net.
 */
static void board_nets_init_fixed_inputs(PinNetList *nets) {
	toml_datum_t table = toml_table_get(pmb887x_board()->config, TOML_TABLE, "gpio.inputs", false);
	if (table.type == TOML_UNKNOWN)
		return;
	for (size_t i = 0; i < table.u.tab.size; i++) {
		const char *name = table.u.tab.key[i];
		pin_net_pull(board_find_net(nets, name), toml_table_get_uint32(table, name, 0, true));
	}
}

void pmb887x_board_nets_init_aliases(PinNetList *nets) {
	toml_datum_t aliases = toml_table_get(pmb887x_board()->config, TOML_TABLE, "gpio.aliases", false);
	if (aliases.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < aliases.u.tab.size; i++) {
		const char *key = aliases.u.tab.key[i];
		PinNet *net = pin_net_list_find(nets, key);
		if (!net) {
			warn_report("Unknown cpu GPIO '%s'", key);
			continue;
		}
		pin_net_list_add_name(nets, net, toml_table_get_string(aliases, key, NULL, true), &error_fatal);
	}
}

void pmb887x_board_nets_init_resistors(PinNetList *nets) {
	board_nets_init_pulls();
	board_nets_init_fixed_inputs(nets);
}
