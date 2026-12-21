#include "hw/arm/pmb887x/board/devices.h"

#include "hw/block/cfi-flash.h"
#include "hw/arm/pmb887x/board/accessory.h"
#include "hw/arm/pmb887x/board/board.h"
#include "hw/arm/pmb887x/board/gpio.h"
#include "hw/arm/pmb887x/board/keyboard.h"
#include "hw/arm/pmb887x/board/memory.h"
#include "hw/arm/pmb887x/dsp.h"
#include "hw/arm/pmb887x/mmicif.h"
#include "hw/arm/pmb887x/sim.h"
#include "hw/lcd/lcd.h"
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
#include "hw/usb/slave.h"
#include "qapi/error.h"
#include "system/reset.h"

typedef enum pmb887x_dev_prop_type_t pmb887x_dev_prop_type_t;
typedef enum pmb887x_dev_bus_type_t pmb887x_dev_bus_type_t;
typedef struct pmb887x_dev_prop_t pmb887x_dev_prop_t;
typedef struct pmb887x_dev_t pmb887x_dev_t;

enum pmb887x_dev_bus_type_t {
	DEV_BUS_NONE,
	DEV_BUS_MMICIF,
};

enum pmb887x_dev_prop_type_t {
	DEV_PROP_INT,
	DEV_PROP_UINT,
	DEV_PROP_STRING,
	DEV_PROP_BOOL,
};

struct pmb887x_dev_prop_t {
	char name[32];
	pmb887x_dev_prop_type_t type;
	bool required;
};

struct pmb887x_dev_t {
	char name[32];
	pmb887x_dev_prop_t props[32];
};

static const pmb887x_dev_prop_t LCD_PROPS[] = {
	{ "width", DEV_PROP_UINT, false },
	{ "height", DEV_PROP_UINT, false },
	{ "gram_width", DEV_PROP_UINT, false },
	{ "gram_height", DEV_PROP_UINT, false },
	{ "gram_x", DEV_PROP_UINT, false },
	{ "gram_y", DEV_PROP_UINT, false },
	{ "rotation", DEV_PROP_UINT, false },
	{ "flip_horizontal", DEV_PROP_BOOL, false },
	{ "flip_vertical", DEV_PROP_BOOL, false },
	{ "bgr_filter", DEV_PROP_BOOL, false },
};

static pmb887x_dev_t devices_meta[] = {
	// LCD
	{ .name = "jbt6k71" },
	{ .name = "ssd1286" },
	{ .name = "s6b33b2" },
	{ .name = "pcf8882" },
	{ .name = "hx5050a" },
	{ .name = "l2f50333t" },
	{ .name = "l2f50126t" },
	{ .name = "l2f50250" },
	{ .name = "lh15kah2" },
	{ .name = "lr38826" },
	{ .name = "r61505" },
	{ .name = "r63400" },

	// PMIC
	{
		.name = "d1094xx",
		.props = {
			{ "addr", DEV_PROP_UINT, true },
			{ "revision", DEV_PROP_UINT, true },
		},
	},
	{
		.name = "pmb6812",
		.props = {
			{ "addr", DEV_PROP_UINT, true },
		},
	},
	{
		.name = TYPE_ISO7816_SLOT,
		.props = {},
	},

	// FM Radio
	{
		.name = "tea5761uk",
		.props = {
			{ "addr", DEV_PROP_UINT, true },
		},
	},

	// Camera sensor
	{
		.name = "ov9650",
		.props = {
			{ "addr", DEV_PROP_UINT, true },
		},
	},

	// Input
	{
		.name = "rotary-encoder",
		.props = {
			{ "steps", DEV_PROP_UINT, false },
			{ "edge_us", DEV_PROP_UINT, false },
			{ "repeat_delay_us", DEV_PROP_UINT, false },
			{ "detent_us", DEV_PROP_UINT, false },
		},
	},

	{
		.name = "key-matrix",
		.props = {},
	},
	{
		.name = "siemens-keypad-expander",
		.props = {
			{ "addr", DEV_PROP_UINT, true },
		},
	},
	{
		.name = "slider-sensor",
		.props = {
			{ "open", DEV_PROP_BOOL, false },
			{ "travel_ms", DEV_PROP_UINT, false },
		},
	},
	{
		.name = "key-switch",
		.props = {},
	},

	// UMTS baseband
	{
		.name = "bcm2141",
		.props = {},
	},

	// RF transceiver
	{
		.name = "bright-6pla",
		.props = {},
	},
	{
		.name = "hd155153np",
		.props = {},
	},
	{
		.name = "hd155155npeb",
		.props = {},
	},
	{
		.name = "hd155165bp",
		.props = {},
	},
	{
		.name = "pmb6270",
		.props = {},
	},
	{
		.name = "pmb6272",
		.props = {},
	},

	// Gimmick
	{
		.name = "s1d13732",
		.props = {},
	},
	{
		.name = "s1d13705",
		.props = {},
	},
	{
		.name = "s1d13716",
		.props = {},
	},

	{
		.name = "brf6150",
	},

	// Audio Codec
	{
		.name = "b00b10b",
		.props = {},
	},
	// Audio amplifier (LM4845/LM4946)
	{
		.name = "lm4946",
		.props = {
			{ "addr", DEV_PROP_UINT, true },
		},
	},

	// Audio output
	{
		.name = "speaker",
		.props = {
			{ "gain", DEV_PROP_INT, false },
		},
	},
	// Audio input
	{
		.name = "microphone",
		.props = {
			{ "gain", DEV_PROP_INT, false },
		},
	},
	{
		.name = "audio-switch",
		.props = {},
	},
	{
		.name = "audio-junction",
		.props = {},
	},

	// Analog circuits
	{
		.name = "battery",
		.props = {
			{ "voltage", DEV_PROP_UINT, true },
			{ "bsi", DEV_PROP_UINT, false },
		},
	},
	{
		.name = "resistor",
		.props = {
			{ "value", DEV_PROP_UINT, true },
		},
	},
	{
		.name = "voltage-divider",
		.props = {
			{ "top", DEV_PROP_UINT, true },
			{ "bottom", DEV_PROP_UINT, true },
		},
	},
	{
		.name = "thermistor",
		.props = {
			{ "r25", DEV_PROP_UINT, true },
			{ "beta", DEV_PROP_UINT, true },
			{ "shunt", DEV_PROP_UINT, false },
			{ "temperature", DEV_PROP_INT, false },
		},
	},
	{
		.name = "voltage-source",
		.props = {
			{ "voltage", DEV_PROP_UINT, true },
		},
	},

	// System connector
	{ .name = TYPE_USB_SLAVE_PORT },
	{
		.name = TYPE_ACCESSORY_CONNECTOR,
		.props = {
			{ "unplugged", DEV_PROP_STRING, false },
			{ "replug-delay-ms", DEV_PROP_UINT, false },
		},
	},

	// Memory card slot
	{
		.name = "sd-slot",
		.props = {
			{ "index", DEV_PROP_UINT, false },
			{ "cd-pull-up", DEV_PROP_BOOL, false },
			{ "cd-active-high", DEV_PROP_BOOL, false },
		},
	},

	// NOR FLASH
	{
		.name = "cfi-flash",
		.props = {},
	},

	{
		.name = "and-gate",
		.props = {},
	},

	// SDRAM
	{
		.name = "sdram",
		.props = {
			{ "size", DEV_PROP_UINT, true },
		},
	},
};

static const pmb887x_dev_t *dev_get_metadata(const char *name) {
	for (size_t i = 0; i < ARRAY_SIZE(devices_meta); i++) {
		if (strcasecmp(devices_meta[i].name, name) == 0)
			return &devices_meta[i];
	}
	hw_error("Unknown device: %s", name);
	return NULL;
}

static DeviceState *device_find_by_id(GHashTable *devices, const char *name) {
	DeviceState *dev = g_hash_table_lookup(devices, name);
	return dev != NULL ? dev : qdev_find_recursive(sysbus_get_default(), name);
}

Object *pmb887x_board_find_bus(GHashTable *devices, const char *name) {
	g_autofree char *device_name = g_strdup(name);
	char *bus_name = strchr(device_name, ':');
	DeviceState *dev;

	if (bus_name != NULL) {
		*bus_name = '\0';
		bus_name++;
	}
	dev = device_find_by_id(devices, device_name);
	if (!dev)
		hw_error("Bus device not found: %s", device_name);
	if (bus_name != NULL) {
		BusState *child_bus = qdev_get_child_bus(dev, bus_name);
		if (!child_bus)
			hw_error("Bus not found: %s", name);
		return OBJECT(child_bus);
	}

	if (object_property_find(OBJECT(dev), "bus")) {
		Object *bus_obj = object_property_get_link(OBJECT(dev), "bus", &error_fatal);
		g_assert(bus_obj);
		return bus_obj;
	}

	return OBJECT(dev);
}

static pmb887x_dev_bus_type_t bus_get_type(Object *dev) {
	const char *typename = object_get_typename(dev);
	if (strcmp(typename, TYPE_PMB887X_MMICIF_BUS) == 0)
		return DEV_BUS_MMICIF;
	hw_error("Unknown bus type: %s", typename);
	return DEV_BUS_NONE;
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

static void device_init_prop_from_config(DeviceState *dev, const pmb887x_dev_prop_t *prop, toml_datum_t table) {
	if (!prop->required && toml_seek(table, prop->name).type == TOML_UNKNOWN)
		return;

	switch (prop->type) {
		case DEV_PROP_INT: {
			int value = toml_table_get_int32(table, prop->name, -1, true);
			qdev_prop_set_int32(dev, prop->name, value);
			break;
		}
		case DEV_PROP_UINT: {
			uint32_t value = toml_table_get_uint32(table, prop->name, 0, true);
			qdev_prop_set_uint32(dev, prop->name, value);
			break;
		}
		case DEV_PROP_STRING: {
			const char *value = toml_table_get_string(table, prop->name, NULL, true);
			qdev_prop_set_string(dev, prop->name, value);
			break;
		}
		case DEV_PROP_BOOL: {
			bool value = toml_table_get_bool(table, prop->name, false, true);
			object_property_set_bool(OBJECT(dev), prop->name, value, &error_fatal);
			break;
		}
	}
}

static void device_init_props_from_config(DeviceState *dev, const pmb887x_dev_t *meta, toml_datum_t table) {
	if (object_dynamic_cast(OBJECT(dev), TYPE_LCD)) {
		for (int i = 0; i < ARRAY_SIZE(LCD_PROPS); i++)
			device_init_prop_from_config(dev, &LCD_PROPS[i], table);
	}
	for (int i = 0; i < ARRAY_SIZE(meta->props); i++)
		device_init_prop_from_config(dev, &meta->props[i], table);
}

static void device_get_nor_flash_pid(toml_datum_t table, uint32_t pid[PMB887X_NOR_FLASH_PID_WORDS]) {
	toml_datum_t value = toml_seek(table, "flash.pid");
	if (value.type != TOML_ARRAY) {
		pid[0] = toml_table_get_uint32(table, "flash.pid", 0, true);
		return;
	}
	if (value.u.arr.size == 0 || value.u.arr.size > PMB887X_NOR_FLASH_PID_WORDS)
		toml_fail(value, "'flash.pid' must have 1 to %d device ID words", PMB887X_NOR_FLASH_PID_WORDS);
	for (int i = 0; i < value.u.arr.size; i++)
		pid[i] = toml_array_get_uint32(value, i, 0, true);
}

static DeviceState *device_create_nor_flash(toml_datum_t table, const char *id) {
	pmb887x_board_t *board = pmb887x_board();
	uint32_t vid = toml_table_get_uint32(table, "flash.vid", 0, true);
	uint32_t pid[PMB887X_NOR_FLASH_PID_WORDS] = { 0 };
	device_get_nor_flash_pid(table, pid);
	bool dyb_protected = toml_table_get_bool(table, "flash.dyb_protected", false, false);
	DeviceState *flash = pmb887x_board_create_nor_flash(id, vid, pid, board->flash_offset, dyb_protected);
	board->flash_offset += memory_region_size(sysbus_mmio_get_region(SYS_BUS_DEVICE(flash), 0));
	return flash;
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

static void device_connect_lines_from_config(DeviceState *dev, toml_datum_t table, const char *key) {
	toml_datum_t lines = toml_table_get(table, TOML_TABLE, key, false);
	if (lines.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < lines.u.tab.size; i++) {
		for (int j = 0; j < device_get_line_target_count(lines, i); j++)
			pmb887x_board_connect_line(dev, lines.u.tab.key[i], 0, device_get_line_target(lines, i, j));
	}
}

static DeviceState *device_create_from_config(const char *id, toml_datum_t table) {
	const char *type = toml_table_get_string(table, "type", NULL, true);
	const pmb887x_dev_t *meta = dev_get_metadata(type);
	if (strcmp(type, "cfi-flash") == 0)
		return device_create_nor_flash(table, id);

	DeviceState *dev = qdev_new(type);
	dev->id = g_strdup(id);
	object_property_add_child(machine_get_container("peripheral"), id, OBJECT(dev));
	device_init_props_from_config(dev, meta, table);
	return dev;
}

static void device_realize_from_config(GHashTable *devices, const char *id, toml_datum_t table) {
	const char *bus_id = toml_table_get_string(table, "bus", NULL, false);
	DeviceState *dev = g_hash_table_lookup(devices, id);
	if (dev->realized)
		return;

	Object *bus = bus_id ? pmb887x_board_find_bus(devices, bus_id) : NULL;
	pmb887x_dev_bus_type_t bus_type = bus ? bus_get_type(bus) : DEV_BUS_NONE;
	if (!bus) {
		if (object_dynamic_cast(OBJECT(dev), TYPE_SYS_BUS_DEVICE)) {
			sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
			if (object_dynamic_cast(OBJECT(dev), "sdram"))
				memory_region_set_fetch_kind(sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 0), PMB887X_FETCH_SDRAM);
		} else {
			qdev_realize_and_unref(dev, NULL, &error_fatal);
			qemu_register_resettable(OBJECT(dev));
		}
		return;
	}

	switch (bus_type) {
		case DEV_BUS_MMICIF:
			qdev_realize_and_unref(dev, BUS(bus), &error_fatal);
			break;

		default:
			error_report("Invalid parent bus for device '%s'", id);
			exit(EXIT_FAILURE);
	}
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
		if (qdev_bus_port_check(dev, "BUS", memory_bus, NULL))
			qdev_bus_port_bind(dev, "BUS", memory_bus, &error_fatal);
	}

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		DeviceState *dev = g_hash_table_lookup(devices, id);
		device_init_ports_from_config(devices, dev, table);
		if (object_property_find(OBJECT(dev), "gsm-network"))
			object_property_set_link(OBJECT(dev), "gsm-network", gsm_network, &error_fatal);
		if (object_dynamic_cast(OBJECT(dev), TYPE_ACCESSORY_CONNECTOR))
			pmb887x_board_accessory_configure(devices, dev, table);
		if (object_dynamic_cast(OBJECT(dev), "key-matrix"))
			pmb887x_board_key_matrix_configure(dev, table);
		if (object_dynamic_cast(OBJECT(dev), "key-switch"))
			pmb887x_board_key_switch_configure(dev, table);
	}

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		device_realize_from_config(devices, id, table);
	}

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		DeviceState *dev = g_hash_table_lookup(devices, id);
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		device_connect_lines_from_config(dev, table, "in");
		device_connect_lines_from_config(dev, table, "out");
		device_connect_lines_from_config(dev, table, "pins");
	}
	g_hash_table_unref(devices);

	DeviceState *flash_blk = qdev_find_recursive(sysbus_get_default(), "FULLFLASH");
	if (flash_blk) {
		int64_t total_flash_size = cfi_flash_storage_size(CFI_FLASH_STORAGE(flash_blk));
		if (board->flash_offset != total_flash_size)
			hw_error("Invalid fullflash size=0x%08"PRIX64". Please, specify fullflash with size=0x%08X", total_flash_size, board->flash_offset);
	}
}
