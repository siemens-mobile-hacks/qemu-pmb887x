#include "hw/arm/pmb887x/board/devices.h"

#include "hw/arm/pmb887x/board/accessory.h"
#include "hw/arm/pmb887x/board/board.h"
#include "hw/arm/pmb887x/board/gpio.h"
#include "hw/arm/pmb887x/board/keyboard.h"
#include "hw/arm/pmb887x/utils/toml.h"

#include "tomlc17.h"
#include "hw/core/hw-error.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/core/bus-port.h"
#include "hw/core/qdev.h"
#include "qom/object.h"
#include "hw/core/qdev-properties.h"
#include "hw/misc/phone/accessory-connector.h"
#include "qapi/error.h"
#include "block/block.h"
#include "qobject/qbool.h"
#include "qobject/qnum.h"
#include "qobject/qstring.h"
#include "qom/qom-qobject.h"
#include "system/reset.h"

typedef struct pmb887x_device_hook_t pmb887x_device_hook_t;

struct pmb887x_device_hook_t {
	const char *type;
	const char *const *keys;
	void (*configure)(GHashTable *devices, DeviceState *dev, toml_datum_t table);
};

static const char *const DEVICE_CONFIG_KEYS[] = { "type", "pins", "port", "props", NULL };

static const pmb887x_device_hook_t DEVICE_HOOKS[] = {
	{
		.type = TYPE_ACCESSORY_CONNECTOR,
		.keys = (const char *const []) { "accessories", NULL },
		.configure = pmb887x_board_accessory_configure,
	},
	{
		.type = "key-matrix",
		.keys = (const char *const []) { "keys", NULL },
		.configure = pmb887x_board_key_matrix_configure,
	},
	{
		.type = "key-switch",
		.keys = (const char *const []) { "key", NULL },
		.configure = pmb887x_board_key_switch_configure,
	},
};

static DeviceState *device_find_by_id(GHashTable *devices, const char *name) {
	DeviceState *dev = g_hash_table_lookup(devices, name);
	if (dev)
		return dev;
	Object *soc_child = object_resolve_path_component(OBJECT(pmb887x_board()->soc), name);
	return (DeviceState *) object_dynamic_cast(soc_child, TYPE_DEVICE);
}

Object *pmb887x_board_find_bus(GHashTable *devices, const char *name) {
	g_autofree char *device_name = g_strdup(name);
	char *bus_name = strchr(device_name, ':');
	if (bus_name == NULL)
		hw_error("Bus '%s' must be DEVICE:BUS", name);
	*bus_name++ = '\0';

	DeviceState *dev = device_find_by_id(devices, device_name);
	if (!dev)
		hw_error("Bus device not found: %s", device_name);
	BusState *bus = qdev_get_child_bus(dev, bus_name);
	if (!bus)
		hw_error("Bus not found: %s", name);
	return OBJECT(bus);
}

static void device_init_ports_from_config(GHashTable *devices, DeviceState *dev, toml_datum_t table) {
	toml_datum_t ports = toml_table_get(table, TOML_TABLE, "port", false);
	if (ports.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < ports.u.tab.size; i++) {
		const char *name = ports.u.tab.key[i];
		const char *bus_name = toml_table_get_string(ports, name, NULL, true);
		g_autofree char *property_name = g_strdup_printf("port.%s", name);
		Object *bus = pmb887x_board_find_bus(devices, bus_name);

		if (!object_property_find(OBJECT(dev), property_name))
			hw_error("Device '%s' has no bus port '%s'", dev->id, name);
		object_property_set_link(OBJECT(dev), property_name, bus, &error_fatal);
	}
}

static const pmb887x_device_hook_t *device_find_hook(const char *type) {
	for (size_t i = 0; i < ARRAY_SIZE(DEVICE_HOOKS); i++) {
		if (strcmp(DEVICE_HOOKS[i].type, type) == 0)
			return &DEVICE_HOOKS[i];
	}
	return NULL;
}

static void device_validate_config_keys(toml_datum_t table, const pmb887x_device_hook_t *hook) {
	for (int i = 0; i < table.u.tab.size; i++) {
		const char *key = table.u.tab.key[i];
		if (g_strv_contains(DEVICE_CONFIG_KEYS, key))
			continue;
		if (hook && g_strv_contains(hook->keys, key))
			continue;
		toml_fail(table.u.tab.value[i], "Unknown device key '%s', device properties belong in 'props'", key);
	}
}

static QObject *device_prop_value_to_qobject(toml_datum_t value) {
	switch (value.type) {
		case TOML_INT64:
			return QOBJECT(qnum_from_int(value.u.int64));
		case TOML_BOOLEAN:
			return QOBJECT(qbool_from_bool(value.u.boolean));
		case TOML_STRING:
			return QOBJECT(qstring_from_str(value.u.s));
		default:
			toml_fail(value, "Device property must be an integer, a boolean or a string");
	}
}

static void device_init_props_from_config(DeviceState *dev, toml_datum_t table) {
	toml_datum_t props = toml_table_get(table, TOML_TABLE, "props", false);
	if (props.type == TOML_UNKNOWN)
		return;

	for (int i = 0; i < props.u.tab.size; i++) {
		const char *name = props.u.tab.key[i];
		toml_datum_t value = props.u.tab.value[i];
		ObjectProperty *prop = object_property_find(OBJECT(dev), name);
		if (!prop)
			toml_fail(value, "Device '%s' has no property '%s'", dev->id, name);
		if (g_str_has_prefix(prop->type, "link<") || strcmp(name, "realized") == 0)
			toml_fail(value, "Device property '%s' cannot be set from the board config", name);
		if (qdev_find_global_prop(OBJECT(dev), name))
			continue;

		QObject *qvalue = device_prop_value_to_qobject(value);
		Error *err = NULL;
		bool is_set = object_property_set_qobject(OBJECT(dev), name, qvalue, &err);
		qobject_unref(qvalue);
		if (!is_set)
			toml_fail(value, "Device '%s' property '%s': %s", dev->id, name, error_get_pretty(err));
	}
}

static int device_get_line_target_count(toml_datum_t lines, size_t i) {
	toml_datum_t targets = lines.u.tab.value[i];
	return targets.type == TOML_ARRAY ? targets.u.arr.size : 1;
}

static const char *device_get_line_target(toml_datum_t lines, size_t i, int target) {
	toml_datum_t targets = lines.u.tab.value[i];
	if (targets.type == TOML_ARRAY)
		return toml_array_get_string(targets, target, NULL, true);
	return toml_table_get_string(lines, lines.u.tab.key[i], NULL, true);
}

static void device_connect_pins_from_config(DeviceState *dev, toml_datum_t table) {
	toml_datum_t lines = toml_table_get(table, TOML_TABLE, "pins", false);
	if (lines.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < lines.u.tab.size; i++) {
		for (int j = 0; j < device_get_line_target_count(lines, i); j++)
			pmb887x_board_connect_line(dev, lines.u.tab.key[i], 0, device_get_line_target(lines, i, j));
	}
}

static DeviceState *device_create_from_config(const char *id, toml_datum_t table) {
	toml_datum_t type = toml_table_get(table, TOML_STRING, "type", true);
	ObjectClass *klass = object_class_by_name(type.u.s);
	if (!klass || !object_class_dynamic_cast(klass, TYPE_DEVICE) || object_class_is_abstract(klass))
		toml_fail(type, "Unknown device type '%s'", type.u.s);

	device_validate_config_keys(table, device_find_hook(type.u.s));

	DeviceState *dev = qdev_new(type.u.s);
	dev->id = g_strdup(id);
	object_property_add_child(machine_get_container("peripheral"), id, OBJECT(dev));
	device_init_props_from_config(dev, table);
	return dev;
}

static void device_realize_from_config(DeviceState *dev) {
	if (object_dynamic_cast(OBJECT(dev), TYPE_SYS_BUS_DEVICE)) {
		sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
	} else {
		qdev_realize_and_unref(dev, NULL, &error_fatal);
		qemu_register_resettable(OBJECT(dev));
	}
}

static void device_set_machine_string(DeviceState *dev, const char *name, const char *machine_name) {
	g_autofree char *value = object_property_get_str(OBJECT(qdev_get_machine()), machine_name, &error_fatal);
	if (value[0])
		object_property_set_str(OBJECT(dev), name, value, &error_fatal);
}

static void device_check_fullflash_size(const char *node, uint64_t flash_size) {
	int64_t fullflash_size = bdrv_getlength(bdrv_lookup_bs(NULL, node, &error_fatal));
	if (fullflash_size != flash_size)
		hw_error("Invalid fullflash size=0x%08"PRIX64". Please, specify fullflash with size=0x%08"PRIX64,
			fullflash_size, flash_size);
}

static void device_configure_fullflash_dies(GHashTable *devices) {
	g_autofree char *node = object_property_get_str(OBJECT(qdev_get_machine()), "fullflash", &error_fatal);
	uint64_t flash_size = 0;

	for (int i = 0; ; i++) {
		g_autofree char *id = g_strdup_printf("FLASH%d", i);
		DeviceState *dev = g_hash_table_lookup(devices, id);
		if (!dev)
			break;

		if (i == 0) {
			device_set_machine_string(dev, "otp0-data", "flash-otp0");
			device_set_machine_string(dev, "otp1-data", "flash-otp1");
			device_set_machine_string(dev, "otp0-file", "flash-otp0-file");
			device_set_machine_string(dev, "otp1-file", "flash-otp1-file");
			device_set_machine_string(dev, "efa-file", "flash-efa-file");
		}
		if (node[0]) {
			object_property_set_str(OBJECT(dev), "drive", node, &error_fatal);
			object_property_set_uint(OBJECT(dev), "offset", flash_size, &error_fatal);
		}
		flash_size += object_property_get_uint(OBJECT(dev), "size", &error_fatal);
	}

	if (node[0])
		device_check_fullflash_size(node, flash_size);
}

void pmb887x_board_init_devices(BusState *memory_bus, Object *gsm_network) {
	pmb887x_board_t *board = pmb887x_board();

	toml_datum_t value = toml_table_get(board->config, TOML_TABLE, "peripheral", false);
	if (value.type == TOML_UNKNOWN)
		return;

	GHashTable *devices = g_hash_table_new(g_str_hash, g_str_equal);

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		DeviceState *dev = device_create_from_config(id, table);
		if (!g_hash_table_insert(devices, dev->id, dev))
			hw_error("Duplicate device id: %s", id);
	}

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		DeviceState *dev = g_hash_table_lookup(devices, id);
		device_init_ports_from_config(devices, dev, table);
		if (object_property_find(OBJECT(dev), "gsm-network"))
			object_property_set_link(OBJECT(dev), "gsm-network", gsm_network, &error_fatal);
		const pmb887x_device_hook_t *hook = device_find_hook(object_get_typename(OBJECT(dev)));
		if (hook && hook->configure)
			hook->configure(devices, dev, table);
	}

	device_configure_fullflash_dies(devices);

	for (int i = 0; i < value.u.tab.size; i++) {
		DeviceState *dev = g_hash_table_lookup(devices, value.u.tab.key[i]);
		device_realize_from_config(dev);
		if (qdev_bus_port_check(dev, "BUS", memory_bus, NULL))
			qdev_bus_port_bind(dev, "BUS", memory_bus, &error_fatal);
	}

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		DeviceState *dev = g_hash_table_lookup(devices, id);
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		device_connect_pins_from_config(dev, table);
	}
	g_hash_table_unref(devices);
}
