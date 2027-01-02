#include "qemu/osdep.h"
#include "qapi/error.h"
#include "chardev/char.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/core/base-soc.h"
#include "hw/core/boards.h"
#include "qemu/error-report.h"
#include "qom/object.h"
#include "system/cpus.h"
#include "system/runstate.h"
#include "system/system.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/gsm/gsm-network.h"

#include "hw/board/generic-board/board.h"
#include "hw/board/generic-board/devices.h"
#include "hw/board/generic-board/gpio.h"
#include "hw/board/generic-board/startup.h"
#include "hw/board/generic-board/toml.h"

#define TYPE_BOARD_MACHINE MACHINE_TYPE_NAME("generic-board")

typedef struct board_machine_t board_machine_t;

struct board_machine_t {
	MachineState parent_obj;
	Object *gsm_network;
	char *fullflash;
	char *flash_id;
	char *flash_otp0;
	char *flash_otp1;
	char *flash_otp0_file;
	char *flash_otp1_file;
	char *flash_efa_file;
	char *board;
	char *startup;
	bool memory_timing;
	bool wait_for_serial;
	bool test_point;
	bool stop_on_exception;
	bool has_quirks;
};

static void board_power_reset(void *opaque, int _id, int level) {
	if (level)
		return;

	board_machine_t *machine = opaque;
	if (machine->wait_for_serial) {
		qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
	} else {
		cpu_stop_current();
		qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
	}
}

static void board_soc_enable_option(BaseSoc *soc, const char *name) {
	if (!object_property_find(OBJECT(soc), name)) {
		error_report("SoC '%s' does not support '%s'", object_get_typename(OBJECT(soc)), name);
		exit(EXIT_FAILURE);
	}
	qdev_prop_set_bit(DEVICE(soc), name, true);
}

static BaseSoc *board_soc_new(board_machine_t *machine, toml_datum_t config) {
	toml_datum_t type = toml_table_get(config, TOML_STRING, "type", true);
	ObjectClass *klass = object_class_by_name(type.u.s);
	if (!klass || !object_class_dynamic_cast(klass, TYPE_BASE_SOC) || object_class_is_abstract(klass))
		toml_fail(type, "Unknown SoC type '%s'", type.u.s);

	DeviceState *dev = qdev_new(type.u.s);
	BaseSoc *soc = BASE_SOC(dev);
	dev->id = g_strdup("soc");
	object_property_add_child(OBJECT(machine), "soc", OBJECT(soc));
	object_unref(OBJECT(soc));

	board_init_device_props(dev, config);
	if (machine->memory_timing)
		board_soc_enable_option(soc, "memory-timing");
	if (machine->stop_on_exception)
		board_soc_enable_option(soc, "stop-on-exception");
	if (machine->wait_for_serial)
		board_soc_enable_option(soc, "wait-for-serial");
	return soc;
}

static void board_soc_init_module_props(BaseSoc *soc, toml_datum_t config) {
	for (int i = 0; i < config.u.tab.size; i++) {
		const char *name = config.u.tab.key[i];
		if (strcmp(name, "type") == 0 || strcmp(name, "props") == 0)
			continue;

		toml_datum_t module = toml_table_get(config, TOML_TABLE, name, true);
		DeviceState *dev = base_soc_find_module(soc, name);
		if (!dev)
			toml_fail(module, "Unknown SoC module '%s'", name);
		toml_table_get(module, TOML_TABLE, "props", true);
		if (module.u.tab.size != 1)
			toml_fail(module, "SoC module '%s' accepts only 'props'", name);
		board_init_device_props(dev, module);
	}
}

static void board_soc_set_quirks(BaseSoc *soc) {
	toml_datum_t quirks = toml_table_get(board_get()->config, TOML_TABLE, "quirks", false);
	if (quirks.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < quirks.u.tab.size; i++) {
		const char *module = quirks.u.tab.key[i];
		toml_datum_t module_quirks = toml_table_get(quirks, TOML_TABLE, module, true);
		DeviceState *dev = base_soc_find_module(soc, module);
		if (!dev)
			toml_fail(module_quirks, "Unknown SoC module '%s'", module);

		for (size_t j = 0; j < module_quirks.u.tab.size; j++) {
			const char *quirk = module_quirks.u.tab.key[j];
			g_autofree char *prop = g_strdup_printf("quirk-%s", quirk);
			bool enabled = toml_table_get_bool(module_quirks, quirk, false, true);
			object_property_set_bool(OBJECT(dev), prop, enabled, &error_fatal);
		}
	}
}

static void board_connect_uarts(BaseSoc *soc) {
	const char *const *names = BASE_SOC_GET_CLASS(soc)->uarts;
	size_t count = g_strv_length((char **) names);

	for (size_t i = 0; i < count; i++) {
		const char *name = names[i];
		Chardev *chr = qemu_chr_find(name);
		DeviceState *port = base_soc_find_module(soc, name);
		if (!port) {
			if (chr) {
				error_report("UART %s is unavailable on this SoC", name);
				exit(EXIT_FAILURE);
			}
			continue;
		}

		BusState *bus = qdev_get_child_bus(port, "UART");
		if (pin_groups_bus_is_linked(bus)) {
			if (chr) {
				error_report("UART %s is already connected to a board device", name);
				exit(EXIT_FAILURE);
			}
			continue;
		}

		Chardev *positional = serial_hd(i);
		if (chr && positional && positional != chr && !serial_hd_is_default(positional)) {
			error_report("UART %s has conflicting named and positional backends", name);
			exit(EXIT_FAILURE);
		}
		if (chr) {
			for (size_t j = 0; j < count; j++) {
				if (j != i && serial_hd(j) == chr) {
					error_report("UART %s is also assigned to -serial slot %zu", name, j);
					exit(EXIT_FAILURE);
				}
			}
		} else {
			chr = positional;
		}
		if (!chr)
			continue;

		DeviceState *bridge = qdev_new("uart-chardev");
		qdev_prop_set_chr(bridge, "chardev", chr);
		qdev_realize_and_unref(bridge, bus, &error_fatal);
	}
}

static void board_machine_init(MachineState *state) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, state, TYPE_BOARD_MACHINE);
	if (!machine->board) {
		error_report("Please, set the board config with -machine generic-board,board=path/to/board.toml");
		exit(1);
	}

	board_init(machine->board);
	board_t *board = board_get();

	toml_datum_t soc_config = toml_table_get(board->config, TOML_TABLE, "soc", true);
	BaseSoc *soc = board_soc_new(machine, soc_config);
	board->soc = soc;
	board->nets = PIN_NET_LIST(object_resolve_path_component(OBJECT(soc), "nets"));
	board_soc_init_module_props(soc, soc_config);
	if (machine->has_quirks)
		board_soc_set_quirks(soc);
	if (qdev_has_gpio_out_named(DEVICE(soc), "RESET_REQUEST", 0)) {
		qdev_connect_gpio_out_named(DEVICE(soc), "RESET_REQUEST", 0,
			qemu_allocate_irq(board_power_reset, machine, 0));
	}

	board_nets_init_aliases(board->nets);
	board_init_devices(machine->gsm_network);
	board_nets_init_resistors(board->nets);
	qdev_realize(DEVICE(soc), NULL, &error_fatal);
	board_connect_uarts(soc);
	board_startup_init();
}

static bool machine_get_quirks(Object *obj, Error **_errp) {
	return OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->has_quirks;
}

static void machine_set_quirks(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->has_quirks = value;
}

static char *machine_get_fullflash(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->fullflash ?: "");
}

static void machine_set_fullflash(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->fullflash);
	machine->fullflash = g_strdup(value);
}

static char *machine_get_flash_id(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->flash_id ?: "");
}

static void machine_set_flash_id(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->flash_id);
	machine->flash_id = g_strdup(value);
}

static char *machine_get_flash_otp0(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->flash_otp0 ?: "");
}

static void machine_set_flash_otp0(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->flash_otp0);
	machine->flash_otp0 = g_strdup(value);
}

static char *machine_get_flash_otp1(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->flash_otp1 ?: "");
}

static void machine_set_flash_otp1(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->flash_otp1);
	machine->flash_otp1 = g_strdup(value);
}

static char *machine_get_flash_otp0_file(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->flash_otp0_file ?: "");
}

static void machine_set_flash_otp0_file(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->flash_otp0_file);
	machine->flash_otp0_file = g_strdup(value);
}

static char *machine_get_flash_otp1_file(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->flash_otp1_file ?: "");
}

static void machine_set_flash_otp1_file(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->flash_otp1_file);
	machine->flash_otp1_file = g_strdup(value);
}

static char *machine_get_flash_efa_file(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->flash_efa_file ?: "");
}

static void machine_set_flash_efa_file(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->flash_efa_file);
	machine->flash_efa_file = g_strdup(value);
}

static char *machine_get_board(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->board ?: "");
}

static void machine_set_board(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->board);
	machine->board = g_strdup(value);
}

static char *machine_get_startup(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->startup ?: "");
}

static void machine_set_startup(Object *obj, const char *value, Error **_errp) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->startup);
	machine->startup = g_strdup(value);
}

static bool machine_get_memory_timing(Object *obj, Error **_errp) {
	return OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->memory_timing;
}

static void machine_set_memory_timing(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->memory_timing = value;
}

static bool machine_get_wait_for_serial(Object *obj, Error **_errp) {
	return OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->wait_for_serial;
}

static void machine_set_wait_for_serial(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->wait_for_serial = value;
}

static bool machine_get_test_point(Object *obj, Error **_errp) {
	return OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->test_point;
}

static void machine_set_test_point(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->test_point = value;
}

static bool machine_get_stop_on_exception(Object *obj, Error **_errp) {
	return OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->stop_on_exception;
}

static void machine_set_stop_on_exception(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->stop_on_exception = value;
}

static void machine_instance_finalize(Object *obj) {
	board_machine_t *machine = OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE);
	g_free(machine->fullflash);
	g_free(machine->flash_id);
	g_free(machine->flash_otp0);
	g_free(machine->flash_otp1);
	g_free(machine->flash_otp0_file);
	g_free(machine->flash_otp1_file);
	g_free(machine->flash_efa_file);
	g_free(machine->board);
	g_free(machine->startup);
}

static void machine_instance_init(Object *obj) {
	OBJECT_CHECK(board_machine_t, obj, TYPE_BOARD_MACHINE)->has_quirks = true;
}

static void machine_class_init(ObjectClass *oc, const void *data) {
	MachineClass *mc = MACHINE_CLASS(oc);
	mc->desc = "Generic board described by a TOML config";
	mc->init = board_machine_init;
	mc->tcg_device_cpus = 3;
#ifdef CONFIG_TCG_WASM64
	/* WASM PORT FAST PATH (removable): longer TBs. Match native page
	 * boundaries in deterministic instruction comparisons. */
	if (!getenv("W64_LOCKSTEP"))
		mc->minimum_page_bits = 12;
#endif
	object_class_property_add_link(oc, "gsm-network", TYPE_GSM_NETWORK, offsetof(board_machine_t, gsm_network),
		object_property_allow_set_link, OBJ_PROP_LINK_STRONG);
	object_class_property_add_bool(oc, "quirks", machine_get_quirks, machine_set_quirks);
	object_class_property_set_description(oc, "quirks", "Apply the quirks of the board config");
	object_class_property_add_str(oc, "fullflash", machine_get_fullflash, machine_set_fullflash);
	object_class_property_add_str(oc, "flash-id", machine_get_flash_id, machine_set_flash_id);
	object_class_property_set_description(oc, "flash-id",
		"Replace the chip of FLASH0: VID:PID:PID2:PID3 in hex");
	object_class_property_add_str(oc, "flash-otp0", machine_get_flash_otp0, machine_set_flash_otp0);
	object_class_property_add_str(oc, "flash-otp1", machine_get_flash_otp1, machine_set_flash_otp1);
	object_class_property_add_str(oc, "flash-otp0-file", machine_get_flash_otp0_file, machine_set_flash_otp0_file);
	object_class_property_add_str(oc, "flash-otp1-file", machine_get_flash_otp1_file, machine_set_flash_otp1_file);
	object_class_property_add_str(oc, "flash-efa-file", machine_get_flash_efa_file, machine_set_flash_efa_file);
	object_class_property_add_str(oc, "board", machine_get_board, machine_set_board);
	object_class_property_add_str(oc, "startup", machine_get_startup, machine_set_startup);
	object_class_property_add_bool(oc, "memory-timing", machine_get_memory_timing, machine_set_memory_timing);
	object_class_property_add_bool(oc, "wait-for-serial", machine_get_wait_for_serial, machine_set_wait_for_serial);
	object_class_property_add_bool(oc, "test-point", machine_get_test_point, machine_set_test_point);
	object_class_property_set_description(oc, "test-point",
		"Cut the boot flash power for one second from its first access");
	object_class_property_add_bool(oc, "stop-on-exception", machine_get_stop_on_exception,
		machine_set_stop_on_exception);
}

static const TypeInfo board_machine_types[] = {
	{
		.name = TYPE_BOARD_MACHINE,
		.parent = TYPE_MACHINE,
		.instance_size = sizeof(board_machine_t),
		.instance_init = machine_instance_init,
		.instance_finalize = machine_instance_finalize,
		.class_init = machine_class_init,
	},
};

DEFINE_TYPES(board_machine_types)
