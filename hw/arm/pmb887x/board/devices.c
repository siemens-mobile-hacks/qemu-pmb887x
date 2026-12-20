#include "hw/arm/pmb887x/board/devices.h"

#include "hw/block/cfi-flash.h"
#include "hw/char/uart-bus.h"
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
#include "hw/core/qdev.h"
#include "qom/object.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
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
	DEV_BUS_UART,
	DEV_BUS_I2C,
	DEV_BUS_SSI,
	DEV_BUS_SIM,
	DEV_BUS_EBU,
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

static int global_cs_index = 0;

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
		.props = {},
	},
	{
		.name = TYPE_ISO7816_SLOT,
		.props = {},
	},

	// FM Radio
	{
		.name = "tea5761uk",
		.props = {},
	},

	// Camera sensor
	{
		.name = "ov9650",
		.props = {},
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
		.props = {},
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
		.props = {},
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

	// SDRAM
	{
		.name = "sdram",
		.props = {},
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
	if (strcmp(typename, "i2c-bus") == 0)
		return DEV_BUS_I2C;
	if (strcmp(typename, TYPE_UART_BUS) == 0)
		return DEV_BUS_UART;
	if (strcmp(typename, "SSI") == 0)
		return DEV_BUS_SSI;
	if (strcmp(typename, TYPE_PMB887X_SIM) == 0)
		return DEV_BUS_SIM;
	if (strcmp(typename, "pmb887x-ebu") == 0)
		return DEV_BUS_EBU;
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

static void device_init_clocks_from_config(GHashTable *devices, DeviceState *dev, toml_datum_t table) {
	toml_datum_t clocks = toml_table_get(table, TOML_TABLE, "clock", false);
	if (clocks.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < clocks.u.tab.size; i++) {
		const char *name = clocks.u.tab.key[i];
		g_autofree char *source_name = g_strdup(toml_table_get_string(clocks, name, NULL, true));
		char *output_name = strchr(source_name, ':');
		if (output_name == NULL)
			hw_error("Clock source '%s' must be DEVICE:OUTPUT", source_name);
		*output_name++ = '\0';

		DeviceState *source = device_find_by_id(devices, source_name);
		if (source == NULL)
			hw_error("Clock source device not found: %s", source_name);
		Clock *output = qdev_get_clock_out(source, output_name);
		if (output == NULL)
			hw_error("Device '%s' has no clock output '%s'", source_name, output_name);
		qdev_connect_clock_in(dev, name, output);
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

static void device_init_nor_flash(DeviceState *ebuc, toml_datum_t table, const char *id) {
	pmb887x_board_t *board = pmb887x_board();
	uint32_t vid = toml_table_get_uint32(table, "flash.vid", 0, true);
	uint32_t pid[PMB887X_NOR_FLASH_PID_WORDS] = { 0 };
	device_get_nor_flash_pid(table, pid);
	bool dyb_protected = toml_table_get_bool(table, "flash.dyb_protected", false, false);
	MemoryRegion *flash = pmb887x_board_create_nor_flash(id, vid, pid, board->flash_offset, dyb_protected);
	uint32_t flash_size = memory_region_size(flash);
	board->flash_offset += flash_size;

	toml_datum_t windows = toml_table_get(table, TOML_ARRAY, "ebu.windows", false);
	if (windows.type == TOML_UNKNOWN) {
		pmb887x_board_ebu_connect(ebuc, toml_table_get_uint32(table, "ebu.cs", 0, true), flash);
		return;
	}

	for (uint32_t i = 0; i < windows.u.arr.size; i++) {
		toml_datum_t window_config = toml_array_get(windows, TOML_TABLE, i, true);
		uint32_t cs = toml_table_get_uint32(window_config, "cs", 0, true);
		uint32_t offset = toml_table_get_uint32(window_config, "offset", 0, true);
		uint32_t size = toml_table_get_uint32(window_config, "size", 0, true);
		if (!size || offset > flash_size || size > flash_size - offset)
			toml_fail(window_config, "window 0x%08X+0x%08X is outside the 0x%08X byte flash", offset, size, flash_size);

		g_autofree char *name = g_strdup_printf("%s.cs%u", id, cs);
		MemoryRegion *window = g_new(MemoryRegion, 1);
		memory_region_init_alias(window, NULL, name, flash, offset, size);
		pmb887x_board_ebu_connect(ebuc, cs, window);
	}
}

typedef struct pmb887x_dev_net_t pmb887x_dev_net_t;

struct pmb887x_dev_net_t {
	qemu_irq input;
	uint32_t drivers;
	uint32_t connected;
	DeviceState *wired_and;
};

static int device_get_out_target_count(toml_datum_t gpio_out_tab, size_t i) {
	toml_datum_t targets = gpio_out_tab.u.tab.value[i];
	return targets.type == TOML_ARRAY ? targets.u.arr.size : 1;
}

static const char *device_get_out_target(toml_datum_t gpio_out_tab, size_t i, int target) {
	toml_datum_t targets = gpio_out_tab.u.tab.value[i];
	if (targets.type == TOML_ARRAY)
		return toml_array_get_string(targets, target, NULL, true);
	return toml_table_get_string(gpio_out_tab, gpio_out_tab.u.tab.key[i], NULL, true);
}

static void device_count_net_drivers(GHashTable *nets, toml_datum_t table) {
	toml_datum_t gpio_out_tab = toml_table_get(table, TOML_TABLE, "out", false);
	if (gpio_out_tab.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < gpio_out_tab.u.tab.size; i++) {
		for (int j = 0; j < device_get_out_target_count(gpio_out_tab, i); j++) {
			qemu_irq input = pmb887x_gpio_get_input(device_get_out_target(gpio_out_tab, i, j));
			pmb887x_dev_net_t *net = g_hash_table_lookup(nets, input);
			if (!net) {
				net = g_new0(pmb887x_dev_net_t, 1);
				net->input = input;
				g_hash_table_insert(nets, input, net);
			}
			net->drivers++;
		}
	}
}

static qemu_irq device_get_net_driver_input(pmb887x_dev_net_t *net) {
	if (net->drivers == 1)
		return net->input;

	if (!net->wired_and)
		net->wired_and = pmb887x_gpio_new_wired_and(net->input, net->drivers);
	return qdev_get_gpio_in(net->wired_and, net->connected++);
}

static void device_init_gpios_from_config(GHashTable *nets, DeviceState *dev, toml_datum_t table) {
	toml_datum_t gpio_in_tab = toml_table_get(table, TOML_TABLE, "in", false);
	toml_datum_t gpio_out_tab = toml_table_get(table, TOML_TABLE, "out", false);

	if (gpio_in_tab.type != TOML_UNKNOWN) {
		for (size_t i = 0; i < gpio_in_tab.u.tab.size; i++) {
			g_autofree char *dev_pin_name = g_strdup_printf("%s:%s", dev->id, gpio_in_tab.u.tab.key[i]);
			const char *per_pin_name = toml_table_get_string(gpio_in_tab, gpio_in_tab.u.tab.key[i], NULL, true);
			pmb887x_gpio_connect(per_pin_name, dev_pin_name);
		}
	}

	if (gpio_out_tab.type != TOML_UNKNOWN) {
		for (size_t i = 0; i < gpio_out_tab.u.tab.size; i++) {
			g_autofree char *dev_pin_name = g_strdup_printf("%s:%s", dev->id, gpio_out_tab.u.tab.key[i]);
			for (int j = 0; j < device_get_out_target_count(gpio_out_tab, i); j++) {
				qemu_irq input = pmb887x_gpio_get_input(device_get_out_target(gpio_out_tab, i, j));
				pmb887x_dev_net_t *net = g_hash_table_lookup(nets, input);
				pmb887x_gpio_connect_output(dev_pin_name, device_get_net_driver_input(net));
			}
		}
	}
}

static DeviceState *device_create_from_config(const char *id, toml_datum_t table) {
	const char *type = toml_table_get_string(table, "type", NULL, true);
	const char *bus_id = toml_table_get_string(table, "bus", NULL, false);
	const pmb887x_dev_t *meta = dev_get_metadata(type);
	bool is_ebu_memory = strcmp(type, "sdram") == 0 || strcmp(type, "cfi-flash") == 0;
	if (bus_id && strcmp(bus_id, "EBU") == 0 && is_ebu_memory)
		return NULL;

	DeviceState *dev = qdev_new(type);
	dev->id = g_strdup(id);
	object_property_add_child(machine_get_container("peripheral"), id, OBJECT(dev));
	device_init_props_from_config(dev, meta, table);
	return dev;
}

static void device_realize_from_config(GHashTable *devices, const char *id, toml_datum_t table) {
	const char *type = toml_table_get_string(table, "type", NULL, true);
	const char *bus_id = toml_table_get_string(table, "bus", NULL, false);
	DeviceState *dev = g_hash_table_lookup(devices, id);

	Object *bus = bus_id ? pmb887x_board_find_bus(devices, bus_id) : NULL;
	pmb887x_dev_bus_type_t bus_type = bus ? bus_get_type(bus) : DEV_BUS_NONE;
	bool is_uart_device = dev && object_dynamic_cast(OBJECT(dev), TYPE_UART_DEVICE);
	if (is_uart_device != (bus_type == DEV_BUS_UART)) {
		error_report("Device '%s' (%s) %s a UART bus", id, type, is_uart_device ? "requires" : "cannot use");
		exit(EXIT_FAILURE);
	}

	if (!bus) {
		if (object_dynamic_cast(OBJECT(dev), TYPE_SYS_BUS_DEVICE)) {
			sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
		} else {
			qdev_realize_and_unref(dev, NULL, &error_fatal);
			qemu_register_resettable(OBJECT(dev));
		}
		return;
	}

	switch (bus_type) {
		case DEV_BUS_I2C: {
			uint32_t addr = toml_table_get_uint32(table, "addr", 0, true);
			qdev_prop_set_uint8(dev, "address", addr);
			i2c_slave_realize_and_unref(I2C_SLAVE(dev), I2C_BUS(bus), &error_fatal);
			break;
		}

		case DEV_BUS_SSI:
			qdev_prop_set_uint8(dev, "cs", global_cs_index++);
			qdev_realize_and_unref(dev, BUS(bus), &error_fatal);
			break;

		case DEV_BUS_SIM:
			qdev_connect_clock_in(dev, "CLK", qdev_get_clock_out(DEVICE(bus), "CC_CLK"));
			pmb887x_sim_connect_slot(PMB887X_SIM(bus), ISO7816_SLOT(dev));
			sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
			break;

		case DEV_BUS_EBU:
			if (strcmp(type, "sdram") == 0) {
				uint32_t cs = toml_table_get_uint32(table, "ebu.cs", 0, true);
				uint32_t size = toml_table_get_uint32(table, "ram.size", 0, true);
				pmb887x_board_ebu_connect(DEVICE(bus), cs, pmb887x_board_create_sdram(id, size));
			} else if (strcmp(type, "cfi-flash") == 0) {
				device_init_nor_flash(DEVICE(bus), table, id);
			} else {
				uint32_t cs = toml_table_get_uint32(table, "ebu.cs", 0, true);
				sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
				pmb887x_board_ebu_connect(DEVICE(bus), cs, sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 0));
			}
			break;

		case DEV_BUS_UART:
		case DEV_BUS_MMICIF:
			qdev_realize_and_unref(dev, BUS(bus), &error_fatal);
			break;

		default:
			error_report("Invalid parent bus for device '%s'", id);
			exit(EXIT_FAILURE);
	}
}

void pmb887x_board_init_devices(DeviceState *ebuc, Object *gsm_network) {
	pmb887x_board_t *board = pmb887x_board();

	toml_datum_t value = toml_table_get(board->config, TOML_TABLE, "peripheral", false);
	if (value.type == TOML_UNKNOWN)
		return;

	GHashTable *devices = g_hash_table_new(g_str_hash, g_str_equal);
	g_hash_table_insert(devices, ebuc->id, ebuc);

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		DeviceState *dev = device_create_from_config(id, table);
		if (dev != NULL && !g_hash_table_insert(devices, dev->id, dev))
			hw_error("Duplicate device id: %s", id);
	}

	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		toml_datum_t table = toml_table_get(value, TOML_TABLE, id, true);
		DeviceState *dev = g_hash_table_lookup(devices, id);
		if (dev == NULL)
			continue;
		device_init_ports_from_config(devices, dev, table);
		device_init_clocks_from_config(devices, dev, table);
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

	GHashTable *nets = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_free);
	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		if (g_hash_table_lookup(devices, id))
			device_count_net_drivers(nets, toml_table_get(value, TOML_TABLE, id, true));
	}
	for (int i = 0; i < value.u.tab.size; i++) {
		const char *id = value.u.tab.key[i];
		DeviceState *dev = g_hash_table_lookup(devices, id);
		if (dev)
			device_init_gpios_from_config(nets, dev, toml_table_get(value, TOML_TABLE, id, true));
	}
	g_hash_table_unref(nets);
	g_hash_table_unref(devices);

	DeviceState *flash_blk = qdev_find_recursive(sysbus_get_default(), "FULLFLASH");
	if (flash_blk) {
		int64_t total_flash_size = cfi_flash_storage_size(CFI_FLASH_STORAGE(flash_blk));
		if (board->flash_offset != total_flash_size)
			hw_error("Invalid fullflash size=0x%08"PRIX64". Please, specify fullflash with size=0x%08X", total_flash_size, board->flash_offset);
	}
}
