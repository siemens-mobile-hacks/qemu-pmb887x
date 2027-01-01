#include "hw/board/generic-board/accessory.h"

#include "hw/board/generic-board/board.h"
#include "hw/board/generic-board/devices.h"
#include "hw/board/generic-board/gpio.h"
#include "hw/board/generic-board/toml.h"
#include "tomlc17.h"

#include "hw/core/base-soc.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev.h"
#include "hw/misc/phone/accessory-connector.h"

typedef struct accessory_config_t accessory_config_t;

struct accessory_config_t {
	GPtrArray *inputs;
	GPtrArray *outputs;
	GPtrArray *power_inputs;
	GPtrArray *power_outputs;
	AccessoryProfile *profiles;
	size_t profile_count;
};

static unsigned accessory_add_spec(GPtrArray *specs, const char *spec) {
	for (unsigned i = 0; i < specs->len; i++) {
		if (strcmp(g_ptr_array_index(specs, i), spec) == 0)
			return i;
	}
	g_ptr_array_add(specs, (gpointer) spec);
	return specs->len - 1;
}

static AccessoryGpioRoute accessory_parse_gpio_route(
	accessory_config_t *config,
	const char *name,
	const char *output,
	toml_datum_t value
) {
	unsigned output_index = accessory_add_spec(config->outputs, output);

	switch (value.type) {
		case TOML_INT64:
			if (value.u.int64 != 0 && value.u.int64 != 1)
				break;
			return (AccessoryGpioRoute) { .output = output_index, .level = value.u.int64 == 1 };
		case TOML_STRING: {
			bool inverted = value.u.s[0] == '!';
			const char *input = inverted ? value.u.s + 1 : value.u.s;
			return (AccessoryGpioRoute) {
				.output = output_index,
				.from_input = true,
				.input = accessory_add_spec(config->inputs, input),
				.level = inverted,
			};
		}
		default:
			break;
	}
	toml_fail(value, "accessory '%s': pin '%s' must be 0, 1 or a pin name with an optional '!'", name, output);
}

static DeviceState *accessory_find_line(GHashTable *devices, const char *spec, const char **line) {
	const char *separator = strchr(spec, ':');
	if (!separator)
		return base_soc_find_dedicated_pin(board_get()->soc, spec, line);

	g_autofree char *device_id = g_strndup(spec, separator - spec);
	*line = separator + 1;
	return board_find_device(devices, device_id);
}

static bool accessory_is_bus_pin(GHashTable *devices, const char *pin) {
	const char *line;
	DeviceState *device = accessory_find_line(devices, pin, &line);
	return device && pin_groups_has_line(device, line);
}

static bool accessory_is_supply_source(GHashTable *devices, toml_datum_t pin) {
	if (pin.type != TOML_STRING)
		return false;

	const char *line;
	DeviceState *device = accessory_find_line(devices, pin.u.s, &line);
	return device && pin_supply_is_source(device, line);
}

static AccessoryPortRoute accessory_parse_port_route(GHashTable *devices, const char *pin, toml_datum_t peer) {
	if (peer.type != TOML_STRING)
		toml_fail(peer, "pin '%s' must name a pin", pin);

	const char *line;
	const char *peer_line;
	DeviceState *device = accessory_find_line(devices, pin, &line);
	DeviceState *peer_device = accessory_find_line(devices, peer.u.s, &peer_line);
	if (!peer_device)
		toml_fail(peer, "pin '%s' not found", peer.u.s);

	const char *port;
	BusState *bus = pin_groups_find_bus(device, line, peer_device, peer_line, &port);
	if (!bus)
		toml_fail(peer, "pin '%s' cannot be connected to '%s'", pin, peer.u.s);
	return (AccessoryPortRoute) { .device = device, .port = port, .bus = bus };
}

static size_t accessory_add_port_route(
	AccessoryPortRoute *routes,
	size_t count,
	AccessoryPortRoute route,
	toml_datum_t source
) {
	for (size_t i = 0; i < count; i++) {
		if (routes[i].device != route.device || strcmp(routes[i].port, route.port) != 0)
			continue;
		if (routes[i].bus != route.bus)
			toml_fail(source, "the pins of '%s' lead to different lines", route.device->id);
		return count;
	}
	routes[count] = route;
	return count + 1;
}

static void accessory_parse_profile(
	accessory_config_t *config,
	GHashTable *devices,
	AccessoryProfile *profile,
	const char *name,
	toml_datum_t pins
) {
	AccessoryGpioRoute *gpio_routes = g_new0(AccessoryGpioRoute, pins.u.tab.size);
	AccessoryPowerRoute *power_routes = g_new0(AccessoryPowerRoute, pins.u.tab.size);
	AccessoryPortRoute *port_routes = g_new0(AccessoryPortRoute, pins.u.tab.size);
	size_t gpio_count = 0;
	size_t power_count = 0;
	size_t port_count = 0;

	for (size_t i = 0; i < pins.u.tab.size; i++) {
		const char *pin = pins.u.tab.key[i];
		toml_datum_t value = pins.u.tab.value[i];

		if (accessory_is_bus_pin(devices, pin)) {
			AccessoryPortRoute route = accessory_parse_port_route(devices, pin, value);
			port_count = accessory_add_port_route(port_routes, port_count, route, value);
		} else if (accessory_is_supply_source(devices, value)) {
			power_routes[power_count++] = (AccessoryPowerRoute) {
				.output = accessory_add_spec(config->power_outputs, pin),
				.input = accessory_add_spec(config->power_inputs, value.u.s),
			};
		} else {
			gpio_routes[gpio_count++] = accessory_parse_gpio_route(config, name, pin, value);
		}
	}

	*profile = (AccessoryProfile) {
		.name = name,
		.gpio = gpio_routes,
		.gpio_count = gpio_count,
		.power = power_routes,
		.power_count = power_count,
		.ports = port_routes,
		.port_count = port_count,
	};
}

static void accessory_config_free(accessory_config_t *config) {
	for (size_t i = 0; i < config->profile_count; i++) {
		g_free((gpointer) config->profiles[i].gpio);
		g_free((gpointer) config->profiles[i].power);
		g_free((gpointer) config->profiles[i].ports);
	}
	g_free(config->profiles);
	g_ptr_array_free(config->inputs, true);
	g_ptr_array_free(config->outputs, true);
	g_ptr_array_free(config->power_inputs, true);
	g_ptr_array_free(config->power_outputs, true);
}

void board_accessory_configure(GHashTable *devices, DeviceState *dev, toml_datum_t table) {
	toml_datum_t accessories = toml_table_get(table, TOML_TABLE, "accessories", true);
	accessory_config_t config = {
		.inputs = g_ptr_array_new(),
		.outputs = g_ptr_array_new(),
		.power_inputs = g_ptr_array_new(),
		.power_outputs = g_ptr_array_new(),
		.profile_count = accessories.u.tab.size,
		.profiles = g_new0(AccessoryProfile, accessories.u.tab.size),
	};

	for (size_t i = 0; i < config.profile_count; i++) {
		const char *name = accessories.u.tab.key[i];
		toml_datum_t pins = accessories.u.tab.value[i];

		if (pins.type != TOML_TABLE)
			toml_fail(pins, "accessory '%s' must be a table of pins", name);
		accessory_parse_profile(&config, devices, &config.profiles[i], name, pins);
	}
	accessory_connector_set_profiles(ACCESSORY_CONNECTOR(dev), config.profiles, config.profile_count);

	for (unsigned i = 0; i < config.inputs->len; i++)
		board_connect_line(dev, "IN", i, g_ptr_array_index(config.inputs, i));
	for (unsigned i = 0; i < config.outputs->len; i++)
		board_connect_line(dev, "OUT", i, g_ptr_array_index(config.outputs, i));
	for (unsigned i = 0; i < config.power_inputs->len; i++) {
		g_autofree char *line = g_strdup_printf("POWER_IN%u", i);
		board_connect_line(dev, line, 0, g_ptr_array_index(config.power_inputs, i));
	}
	for (unsigned i = 0; i < config.power_outputs->len; i++) {
		g_autofree char *line = g_strdup_printf("POWER_OUT%u", i);
		board_connect_line(dev, line, 0, g_ptr_array_index(config.power_outputs, i));
	}

	accessory_config_free(&config);
}
