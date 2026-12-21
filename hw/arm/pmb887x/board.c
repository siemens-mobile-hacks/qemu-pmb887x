#include "qemu/osdep.h"
#include "qapi/error.h"
#include "chardev/char.h"
#include "cpu.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/arm/boot.h"
#include "hw/core/boards.h"
#include "qemu/error-report.h"
#include "qom/object.h"
#include "system/cpus.h"
#include "system/reset.h"
#include "system/runstate.h"
#include "system/system.h"
#include "hw/core/irq.h"
#include "hw/core/loader.h"
#include "hw/arm/machines-qom.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "hw/gsm/gsm-network.h"
#include "hw/ifx/pmb887x.h"

#include "hw/arm/pmb887x/board/board.h"
#include "hw/arm/pmb887x/board/devices.h"
#include "hw/arm/pmb887x/board/dsp.h"
#include "hw/arm/pmb887x/board/gpio.h"
#include "hw/arm/pmb887x/board/startup.h"

#define TYPE_PMB887X_MACHINE MACHINE_TYPE_NAME("pmb887x")

typedef struct pmb887x_machine_t pmb887x_machine_t;

struct pmb887x_machine_t {
	MachineState parent_obj;
	Object *gsm_network;
	char *fullflash;
	char *flash_otp0;
	char *flash_otp1;
	char *flash_otp0_file;
	char *flash_otp1_file;
	char *flash_efa_file;
	char *board;
	char *startup;
	bool memory_timing;
	bool wait_for_serial;
	bool stop_on_exception;
	bool has_quirks;
};

static bool power_on_reset = true;

static uint32_t pmb887x_get_initial_pc(void) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, qdev_get_machine(), TYPE_PMB887X_MACHINE);
	return machine->wait_for_serial ? 0x00082000 : 0x00000000;
}

static void pmb887x_cpu_reset(void *opaque) {
	CPUState *cpu = opaque;

	cpu_reset(cpu);
	cpu_set_pc(cpu, power_on_reset ? pmb887x_get_initial_pc() : 0x00000000);
	power_on_reset = false;
}

static void pmb887x_power_reset(void *_opaque, int _id, int level) {
	if (level)
		return;

	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, qdev_get_machine(), TYPE_PMB887X_MACHINE);
	if (machine->wait_for_serial) {
		power_on_reset = true;
		qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
	} else {
		cpu_stop_current();
		qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
	}
}

static DeviceState *pmb887x_soc_find(DeviceState *soc, const char *name) {
	return (DeviceState *) object_dynamic_cast(object_resolve_path_component(OBJECT(soc), name), TYPE_DEVICE);
}

static DeviceState *pmb887x_soc_new(pmb887x_machine_t *machine) {
	const pmb887x_board_t *board = pmb887x_board();
	ObjectClass *klass = object_class_by_name(board->cpu_type);
	if (!klass || !object_class_dynamic_cast(klass, TYPE_PMB887X_SOC) || object_class_is_abstract(klass)) {
		error_report("Invalid CPU type: %s", board->cpu_type);
		exit(EXIT_FAILURE);
	}

	DeviceState *soc = qdev_new(board->cpu_type);
	object_property_add_child(OBJECT(machine), "soc", OBJECT(soc));
	object_unref(OBJECT(soc));

	static const char *const ids[][2] = {
		{ "board.cpu.rev", "revision" },
		{ "board.cpu.uid0", "uid0" },
		{ "board.cpu.uid1", "uid1" },
		{ "board.cpu.uid2", "uid2" },
	};
	for (size_t i = 0; i < ARRAY_SIZE(ids); i++) {
		toml_datum_t value = toml_table_get(board->config, TOML_INT64, ids[i][0], false);
		if (value.type != TOML_UNKNOWN)
			qdev_prop_set_uint32(soc, ids[i][1], toml_table_get_uint32(board->config, ids[i][0], 0, true));
	}
	qdev_prop_set_bit(soc, "memory-timing", machine->memory_timing);
	qdev_prop_set_bit(soc, "stop-on-exception", machine->stop_on_exception);
	return soc;
}

static void pmb887x_soc_set_quirks(DeviceState *soc) {
	toml_datum_t quirks = toml_table_get(pmb887x_board()->config, TOML_TABLE, "quirks", false);
	if (quirks.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < quirks.u.tab.size; i++) {
		const char *module = quirks.u.tab.key[i];
		toml_datum_t module_quirks = toml_table_get(quirks, TOML_TABLE, module, true);
		DeviceState *dev = pmb887x_soc_find(soc, module);
		if (!dev)
			toml_fail(module_quirks, "Unknown SoC module '%s'", module);

		for (size_t j = 0; j < module_quirks.u.tab.size; j++) {
			const char *quirk = module_quirks.u.tab.key[j];
			g_autofree char *prop = g_strdup_printf("quirk_%s", quirk);
			bool enabled = toml_table_get_bool(module_quirks, quirk, false, true);
			object_property_set_bool(OBJECT(dev), prop, enabled, &error_fatal);
		}
	}
}

static void pmb887x_soc_configure(pmb887x_machine_t *machine, DeviceState *soc) {
	if (machine->has_quirks)
		pmb887x_soc_set_quirks(soc);

	// [rtc] format = "unix" | "calendar": how the firmware reads CNT at
	// power-on (see rtc.c); LG boards set calendar in their config.
	qdev_prop_set_string(pmb887x_soc_find(soc, "RTC"), "cnt-format",
		toml_table_get_string(pmb887x_board()->config, "rtc.format", "unix", false));
	pmb887x_board_init_dsp(pmb887x_soc_find(soc, "DSP"));
	qdev_connect_gpio_out_named(soc, "RESET_REQUEST", 0, qemu_allocate_irq(pmb887x_power_reset, NULL, 0));
}

static void pmb887x_connect_uarts(DeviceState *const ports[], size_t count) {
	for (size_t i = 0; i < count; i++) {
		DeviceState *port = ports[i];
		if (!port)
			continue;

		Chardev *chr = qemu_chr_find(port->id);
		BusState *bus = qdev_get_child_bus(port, "UART");
		if (pin_groups_bus_is_linked(bus)) {
			if (chr) {
				error_report("UART %s is already connected to a board device", port->id);
				exit(EXIT_FAILURE);
			}
			continue;
		}

		Chardev *positional = serial_hd(i);
		if (chr && positional && positional != chr && !serial_hd_is_default(positional)) {
			error_report("UART %s has conflicting named and positional backends", port->id);
			exit(EXIT_FAILURE);
		}
		if (chr) {
			for (size_t j = 0; j < count; j++) {
				if (j != i && serial_hd(j) == chr) {
					error_report("UART %s is also assigned to -serial slot %zu", port->id, j);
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

static void pmb887x_init(MachineState *machine) {
	pmb887x_machine_t *pmb887x_machine = OBJECT_CHECK(pmb887x_machine_t, machine, TYPE_PMB887X_MACHINE);
	if (!pmb887x_machine->board) {
		error_report("Please, set the board config with -machine pmb887x,board=path/to/board.toml");
		exit(1);
	}

	pmb887x_board_init(pmb887x_machine->board);
	pmb887x_board_t *board = pmb887x_board();

	DeviceState *soc = pmb887x_soc_new(pmb887x_machine);
	board->soc = soc;
	board->nets = PIN_NET_LIST(object_resolve_path_component(OBJECT(soc), "nets"));
	pmb887x_soc_configure(pmb887x_machine, soc);

	DeviceState *usif = pmb887x_soc_find(soc, "USIF");
	if (!usif && qemu_chr_find("USIF")) {
		error_report("USIF is unavailable on this CPU");
		exit(EXIT_FAILURE);
	}

	pmb887x_board_nets_configure(board->nets);
	pmb887x_board_init_devices(qdev_get_child_bus(pmb887x_soc_find(soc, "EBU"), "EBU"), pmb887x_machine->gsm_network);
	qdev_realize(soc, NULL, &error_fatal);

	DeviceState *uarts[] = { pmb887x_soc_find(soc, "USART0"), pmb887x_soc_find(soc, "USART1"), usif };
	pmb887x_connect_uarts(uarts, ARRAY_SIZE(uarts));

	pmb887x_board_startup_init();

	CPUState *cpu = CPU(object_resolve_path_component(OBJECT(soc), "cpu"));
	qemu_register_reset(pmb887x_cpu_reset, cpu);
	if (pmb887x_machine->wait_for_serial) {
		uint8_t wait_for_serial_rom[] = {
			0xf1, 0x04, 0xa0, 0xe3, 0x42, 0x1f, 0xa0, 0xe3, 0x00, 0x10, 0x80, 0xe5,
			0x76, 0x1f, 0xa0, 0xe3, 0x18, 0x10, 0x80, 0xe5, 0x0c, 0x10, 0xa0, 0xe3,
			0x14, 0x10, 0x80, 0xe5, 0x22, 0x1b, 0xa0, 0xe3, 0x11, 0x10, 0x81, 0xe3,
			0x10, 0x10, 0x80, 0xe5, 0x20, 0x10, 0xa0, 0xe3, 0x50, 0x10, 0x80, 0xe5,
			0x04, 0x20, 0xa0, 0xe3, 0x64, 0x20, 0x80, 0xe5, 0x6c, 0x10, 0x90, 0xe5,
			0x02, 0x00, 0x11, 0xe1, 0xfc, 0xff, 0xff, 0x0a, 0x00, 0x00, 0xa0, 0xe3,
			0x10, 0xff, 0x2f, 0xe1
		};
		rom_add_blob_fixed("BROM", wait_for_serial_rom, sizeof(wait_for_serial_rom), 0x00082000);
	}
	cpu_set_pc(cpu, pmb887x_get_initial_pc());
}

static bool pmb887x_get_quirks(Object *obj, Error **_errp) {
	return OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->has_quirks;
}

static void pmb887x_set_quirks(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->has_quirks = value;
}

static char *machine_get_fullflash(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->fullflash ?: "");
}

static void machine_set_fullflash(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->fullflash);
	machine->fullflash = g_strdup(value);
}

static char *machine_get_flash_otp0(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->flash_otp0 ?: "");
}

static void machine_set_flash_otp0(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->flash_otp0);
	machine->flash_otp0 = g_strdup(value);
}

static char *machine_get_flash_otp1(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->flash_otp1 ?: "");
}

static void machine_set_flash_otp1(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->flash_otp1);
	machine->flash_otp1 = g_strdup(value);
}

static char *machine_get_flash_otp0_file(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->flash_otp0_file ?: "");
}

static void machine_set_flash_otp0_file(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->flash_otp0_file);
	machine->flash_otp0_file = g_strdup(value);
}

static char *machine_get_flash_otp1_file(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->flash_otp1_file ?: "");
}

static void machine_set_flash_otp1_file(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->flash_otp1_file);
	machine->flash_otp1_file = g_strdup(value);
}

static char *machine_get_flash_efa_file(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->flash_efa_file ?: "");
}

static void machine_set_flash_efa_file(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->flash_efa_file);
	machine->flash_efa_file = g_strdup(value);
}

static char *machine_get_board(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->board ?: "");
}

static void machine_set_board(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->board);
	machine->board = g_strdup(value);
}

static char *machine_get_startup(Object *obj, Error **_errp) {
	return g_strdup(OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->startup ?: "");
}

static void machine_set_startup(Object *obj, const char *value, Error **_errp) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->startup);
	machine->startup = g_strdup(value);
}

static bool machine_get_memory_timing(Object *obj, Error **_errp) {
	return OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->memory_timing;
}

static void machine_set_memory_timing(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->memory_timing = value;
}

static bool machine_get_wait_for_serial(Object *obj, Error **_errp) {
	return OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->wait_for_serial;
}

static void machine_set_wait_for_serial(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->wait_for_serial = value;
}

static bool machine_get_stop_on_exception(Object *obj, Error **_errp) {
	return OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->stop_on_exception;
}

static void machine_set_stop_on_exception(Object *obj, bool value, Error **_errp) {
	OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->stop_on_exception = value;
}

static void machine_instance_finalize(Object *obj) {
	pmb887x_machine_t *machine = OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE);
	g_free(machine->fullflash);
	g_free(machine->flash_otp0);
	g_free(machine->flash_otp1);
	g_free(machine->flash_otp0_file);
	g_free(machine->flash_otp1_file);
	g_free(machine->flash_efa_file);
	g_free(machine->board);
	g_free(machine->startup);
}

static void pmb887x_instance_init(Object *obj) {
	OBJECT_CHECK(pmb887x_machine_t, obj, TYPE_PMB887X_MACHINE)->has_quirks = true;
}

/*
 * Generic PMB887X machine
 * */
static void pmb887x_class_init(ObjectClass *oc, const void *data) {
	MachineClass *mc = MACHINE_CLASS(oc);
	mc->desc = "Generic PMB8875/PMB8876 board";
	mc->init = pmb887x_init;
	mc->default_ram_size = 16 * 1024 * 1024;
	mc->tcg_auxiliary_threads = 1;
#ifdef CONFIG_TCG_WASM64
	/*
	 * 4 KB pages: a TB may then run and branch across more of its code
	 * (the firmware maps only 1 MB sections).  This is the only page-size
	 * lever that runs before machine_memory_init() commits the size; see
	 * arm_cpu_realizefn.
	 */
	/* Match native Thumb-1 BL/BLX splits at 1 KiB boundaries in lockstep. */
	if (!getenv("W64_LOCKSTEP"))
		mc->minimum_page_bits = 12;
#endif
	object_class_property_add_link(oc, "gsm-network", TYPE_GSM_NETWORK, offsetof(pmb887x_machine_t, gsm_network),
		object_property_allow_set_link, OBJ_PROP_LINK_STRONG);
	object_class_property_add_bool(oc, "quirks", pmb887x_get_quirks, pmb887x_set_quirks);
	object_class_property_set_description(oc, "quirks", "Apply the quirks of the board config");
	object_class_property_add_str(oc, "fullflash", machine_get_fullflash, machine_set_fullflash);
	object_class_property_add_str(oc, "flash-otp0", machine_get_flash_otp0, machine_set_flash_otp0);
	object_class_property_add_str(oc, "flash-otp1", machine_get_flash_otp1, machine_set_flash_otp1);
	object_class_property_add_str(oc, "flash-otp0-file", machine_get_flash_otp0_file, machine_set_flash_otp0_file);
	object_class_property_add_str(oc, "flash-otp1-file", machine_get_flash_otp1_file, machine_set_flash_otp1_file);
	object_class_property_add_str(oc, "flash-efa-file", machine_get_flash_efa_file, machine_set_flash_efa_file);
	object_class_property_add_str(oc, "board", machine_get_board, machine_set_board);
	object_class_property_add_str(oc, "startup", machine_get_startup, machine_set_startup);
	object_class_property_add_bool(oc, "memory-timing", machine_get_memory_timing, machine_set_memory_timing);
	object_class_property_add_bool(oc, "wait-for-serial", machine_get_wait_for_serial, machine_set_wait_for_serial);
	object_class_property_add_bool(oc, "stop-on-exception", machine_get_stop_on_exception,
		machine_set_stop_on_exception);
}

static const TypeInfo pmb887x_type = {
	.name = TYPE_PMB887X_MACHINE,
	.parent = TYPE_MACHINE,
	.instance_size = sizeof(pmb887x_machine_t),
	.instance_init = pmb887x_instance_init,
	.instance_finalize = machine_instance_finalize,
	.class_init = pmb887x_class_init,
	.interfaces = arm_machine_interfaces,
};

static void pmb887x_type_init(void) {
	type_register_static(&pmb887x_type);
}

type_init(pmb887x_type_init);
