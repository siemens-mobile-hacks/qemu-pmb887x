#include "hw/board/generic-board/devices.h"

#include "hw/board/generic-board/accessory.h"
#include "hw/board/generic-board/board.h"
#include "hw/board/generic-board/gpio.h"
#include "hw/board/generic-board/keyboard.h"
#include "hw/board/generic-board/toml.h"

#include "tomlc17.h"
#include "hw/core/hw-error.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev.h"
#include "qom/object.h"
#include "hw/core/qdev-properties.h"
#include "hw/misc/phone/accessory-connector.h"
#include "qapi/error.h"
#include "qemu/cutils.h"
#include "block/block.h"
#include "qobject/qbool.h"
#include "qobject/qnum.h"
#include "qobject/qstring.h"
#include "qom/qom-qobject.h"
#include "system/reset.h"

#define TEST_POINT_DURATION_MS 1000

typedef struct device_hook_t device_hook_t;

struct device_hook_t {
	const char *type;
	const char *const *keys;
	void (*configure)(GHashTable *devices, DeviceState *dev, toml_datum_t table);
};

static const char *const DEVICE_CONFIG_KEYS[] = { "type", "pins", "props", NULL };

static const device_hook_t DEVICE_HOOKS[] = {
	{
		.type = TYPE_ACCESSORY_CONNECTOR,
		.keys = (const char *const []) { "accessories", NULL },
		.configure = board_accessory_configure,
	},
	{
		.type = "key-matrix",
		.keys = (const char *const []) { "keys", NULL },
		.configure = board_key_matrix_configure,
	},
	{
		.type = "key-switch",
		.keys = (const char *const []) { "key", NULL },
		.configure = board_key_switch_configure,
	},
};

DeviceState *board_find_device(GHashTable *devices, const char *name) {
	DeviceState *dev = g_hash_table_lookup(devices, name);
	if (dev)
		return dev;
	return base_soc_find_module(board_get()->soc, name);
}

static const device_hook_t *device_find_hook(const char *type) {
	for (size_t i = 0; i < ARRAY_SIZE(DEVICE_HOOKS); i++) {
		if (strcmp(DEVICE_HOOKS[i].type, type) == 0)
			return &DEVICE_HOOKS[i];
	}
	return NULL;
}

static void device_validate_config_keys(toml_datum_t table, const device_hook_t *hook) {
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

void board_init_device_props(DeviceState *dev, toml_datum_t table) {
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
			board_connect_line(dev, lines.u.tab.key[i], 0, device_get_line_target(lines, i, j));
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
	board_init_device_props(dev, table);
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

static void device_replace_flash_chip(DeviceState *dev) {
	static const char *const PROPERTIES[] = { "vid", "pid", "pid2", "pid3" };
	g_autofree char *flash_id = object_property_get_str(OBJECT(qdev_get_machine()), "flash-id", &error_fatal);
	if (!flash_id[0])
		return;

	g_auto(GStrv) words = g_strsplit(flash_id, ":", -1);
	if (g_strv_length(words) != ARRAY_SIZE(PROPERTIES))
		hw_error("Invalid flash-id: %s", flash_id);
	for (size_t i = 0; i < ARRAY_SIZE(PROPERTIES); i++) {
		uint64_t word;
		if (qemu_strtou64(words[i], NULL, 16, &word) != 0)
			hw_error("Invalid flash-id: %s", flash_id);
		object_property_set_uint(OBJECT(dev), PROPERTIES[i], word, &error_fatal);
	}
}

static void device_check_fullflash_size(const char *node, uint64_t flash_size) {
	int64_t fullflash_size = bdrv_getlength(bdrv_lookup_bs(NULL, node, &error_fatal));
	if (fullflash_size != flash_size)
		hw_error("Invalid fullflash size=0x%08"PRIX64". Please, specify fullflash with size=0x%08"PRIX64,
			fullflash_size, flash_size);
}

static void device_configure_fullflash(GHashTable *devices) {
	g_autofree char *node = object_property_get_str(OBJECT(qdev_get_machine()), "fullflash", &error_fatal);
	DeviceState *first = g_hash_table_lookup(devices, "FLASH0");
	bool is_whole_image = first && !object_property_find(OBJECT(first), "offset");
	uint64_t flash_size = 0;

	if (is_whole_image) {
		if (node[0])
			object_property_set_str(OBJECT(first), "drive", node, &error_fatal);
		return;
	}

	for (int i = 0; ; i++) {
		g_autofree char *id = g_strdup_printf("FLASH%d", i);
		DeviceState *dev = g_hash_table_lookup(devices, id);
		if (!dev)
			break;

		if (i == 0) {
			device_replace_flash_chip(dev);
			device_set_machine_string(dev, "otp0-data", "flash-otp0");
			device_set_machine_string(dev, "otp1-data", "flash-otp1");
			device_set_machine_string(dev, "otp0-file", "flash-otp0-file");
			device_set_machine_string(dev, "otp1-file", "flash-otp1-file");
			device_set_machine_string(dev, "efa-file", "flash-efa-file");
			if (object_property_get_bool(OBJECT(qdev_get_machine()), "test-point", &error_fatal))
				object_property_set_uint(OBJECT(dev), "unpowered-ms", TEST_POINT_DURATION_MS, &error_fatal);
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

void board_init_devices(Object *gsm_network) {
	board_t *board = board_get();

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
		if (object_property_find(OBJECT(dev), "gsm-network"))
			object_property_set_link(OBJECT(dev), "gsm-network", gsm_network, &error_fatal);
		const device_hook_t *hook = device_find_hook(object_get_typename(OBJECT(dev)));
		if (hook && hook->configure)
			hook->configure(devices, dev, table);
	}

	device_configure_fullflash(devices);

	for (int i = 0; i < value.u.tab.size; i++)
		device_realize_from_config(g_hash_table_lookup(devices, value.u.tab.key[i]));

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		DeviceState *dev = g_hash_table_lookup(devices, id);
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		device_connect_pins_from_config(dev, table);
	}
	g_hash_table_unref(devices);
}
