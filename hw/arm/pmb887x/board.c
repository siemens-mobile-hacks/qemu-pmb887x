#include "qemu/osdep.h"
#include "qapi/error.h"
#include "chardev/char.h"
#include "cpu.h"
#include "hw/core/sysbus.h"
#include "hw/arm/boot.h"
#include "net/net.h"
#include "hw/core/boards.h"
#include "qemu/error-report.h"
#include "qobject/qlist.h"
#include "qom/object.h"
#include "system/address-spaces.h"
#include "system/cpus.h"
#include "system/reset.h"
#include "system/runstate.h"
#include "hw/core/irq.h"
#include "hw/core/loader.h"
#include "hw/core/qdev-clock.h"
#include "hw/arm/machines-qom.h"
#include "system/system.h"
#include "target/arm/cpregs.h"
#include "system/cpu-timers.h"

#include "hw/arm/pmb887x/board/dsp.h"
#include "hw/ifx/dsp.h"
#include "hw/ifx/sccu.h"
#include "hw/arm/pmb887x/board/devices.h"
#include "hw/arm/pmb887x/board/board.h"
#include "hw/arm/pmb887x/board/timings/bus.h"
#include "hw/arm/pmb887x/board/timings/memory.h"
#include "hw/arm/pmb887x/board/gpio.h"
#include "hw/core/pin-group.h"
#include "hw/sd/sd-slot.h"
#include "hw/core/pinmux.h"
#include "hw/arm/pmb887x/board/cpu_module.h"
#include "hw/arm/pmb887x/board/startup.h"
#include "hw/gsm/gsm-network.h"

#include "hw/arm/pmb887x/gen/brom.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/gen/cpu_modules.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/ifx/mmicif/regs.h"
#include "hw/ifx/scu/regs-v2.h"
#include "hw/ifx/vic/regs.h"

#include "hw/ifx/tpu.h"

#define TYPE_PMB887X_MACHINE MACHINE_TYPE_NAME("pmb887x")

/* ARM926EJ-S TRM 2.3.2: write-back with lockdown format C, Harvard, 8 KB DCache, 4-way, 8-word lines */
#define CTR_ICACHE_8K	0x1D112112
#define CTR_ICACHE_16K	0x1D112152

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

static void connect_wakeup_source(DeviceState *sccu, enum IfxSccuWakeup source, DeviceState *dev) {
	qdev_connect_gpio_out_named(dev, "WAKEUP", 0, qdev_get_gpio_in_named(sccu, "WAKEUP", source));
}

static void pmb887x_cpu_clock_update(void *opaque, ClockEvent _event) {
	cpu_clock_set_cpu_hz(clock_get_hz(opaque));
}

static void pmb887x_init_gpio_names(DeviceState *gpio) {
	const pmb887x_board_t *board = pmb887x_board();
	const pmb887x_cpu_meta_t *cpu_info = pmb887x_get_cpu_meta(board->cpu);
	QList *list = qlist_new();
	for (int i = 0; i < cpu_info->gpios_count; i++) {
		const char *name = board->gpio_names[i];
		qlist_append_str(list, strcmp(name, cpu_info->gpios[i].name) ? name : "");
	}
	qdev_prop_set_array(gpio, "pin-names", list);

	const pmb887x_cpu_t *cpu = pmb887x_cpu_get(board->cpu);
	QList *reset = qlist_new();
	for (size_t i = 0; i < cpu->gpio_reset_count; i++)
		qlist_append_int(reset, cpu->gpio_reset[i]);
	qdev_prop_set_array(gpio, "pin-reset", reset);
}

static void pmb887x_init_pad_nets(DeviceState *gpio) {
	pmb887x_board_t *board = pmb887x_board();
	const pmb887x_cpu_meta_t *cpu_info = pmb887x_get_cpu_meta(board->cpu);
	board->nets = pin_net_list_new(qdev_get_machine(), "nets");

	for (int i = 0; i < cpu_info->gpios_count; i++) {
		const pmb887x_cpu_meta_gpio_t *cpu_gpio = &cpu_info->gpios[i];
		g_autofree char *pad_name = g_strdup_printf("pad[%d]", cpu_gpio->id);
		DeviceState *pad = DEVICE(object_resolve_path_component(OBJECT(gpio), pad_name));
		PinNet *net = pin_net_list_get(board->nets, cpu_gpio->name);
		pin_net_attach(net, pad, PIN_PAD_LINE, 0, &error_fatal);
		pin_net_list_add_name(board->nets, net, cpu_gpio->func_name, &error_fatal);
	}

	const pmb887x_cpu_t *cpu = pmb887x_cpu_get(board->cpu);
	for (size_t i = 0; i < cpu->dedicated_pins_count; i++)
		pin_net_list_get(board->nets, cpu->dedicated_pins[i].name);
}

static void pmb887x_init_irq_names(DeviceState *vic) {
	const pmb887x_cpu_meta_t *cpu = pmb887x_get_cpu_meta(pmb887x_board()->cpu);
	uint32_t count = 0;
	for (int i = 0; i < cpu->irqs_count; i++)
		count = MAX(count, (cpu->irqs[i].addr - VIC_CON0) / 4 + 1);

	g_autofree const char **names = g_new0(const char *, count);
	for (int i = 0; i < cpu->irqs_count; i++)
		names[(cpu->irqs[i].addr - VIC_CON0) / 4] = cpu->irqs[i].name;

	QList *list = qlist_new();
	for (uint32_t i = 0; i < count; i++)
		qlist_append_str(list, names[i] ? names[i] : "");
	qdev_prop_set_array(vic, "irq-names", list);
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

	MemoryRegion *sysmem = get_system_memory();

	Object *cpuobj = object_new(machine->cpu_type);
	ARMCPU *cpu = ARM_CPU(cpuobj);

	if (object_property_find(cpuobj, "has_el3"))
		object_property_set_bool(cpuobj, "has_el3", false, &error_fatal);

	// PMB887X has no VFP coprocessor
	if (object_property_find(cpuobj, "vfp"))
		object_property_set_bool(cpuobj, "vfp", false, &error_fatal);

	cpu->ctr = pmb887x_board()->cpu == CPU_PMB8876 ? CTR_ICACHE_16K : CTR_ICACHE_8K;
	object_property_set_bool(cpuobj, "stop-on-exception", pmb887x_machine->stop_on_exception, &error_fatal);

	object_property_set_bool(cpuobj, "realized", false, &error_fatal);

	qdev_realize(DEVICE(cpuobj), NULL, &error_fatal);
	qemu_register_reset(pmb887x_cpu_reset, CPU(cpu));

	// TCM
	DeviceState *tcm = qdev_new("pmb887x-tcm");
	tcm->id = g_strdup("TCM");
	object_property_set_link(OBJECT(tcm), "cpu", OBJECT(cpu), &error_fatal);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(tcm), &error_fatal);

	// 0x00000000-0xFFFFFFFF (Unmapped IO access)
	DeviceState *unknown_io = qdev_new("pmb887x-unknown");
	unknown_io->id = g_strdup("UNKNOWN");
	sysbus_mmio_map(SYS_BUS_DEVICE(unknown_io), 0, 0);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(unknown_io), &error_fatal);

	// 0x00800000 (Internal SRAM, 96k)
	MemoryRegion *sram = g_new(MemoryRegion, 1);
	memory_region_init_ram(sram, NULL, "SRAM", 0x18000, &error_fatal);
	memory_region_set_fetch_kind(sram, MEMORY_FETCH_SRAM);
	memory_region_add_subregion_overlap(sysmem, 0x00800000, sram, 1);

	// Mirrors of SRAM
	for (uint32_t i = 0x00000000; i < 0x00800000; i += 0x20000) {
		char salias_name[64];
		sprintf(salias_name, "SRAM_MIRROR_%X", i / 0x20000);
		MemoryRegion *sram_alias = g_new(MemoryRegion, 1);
		memory_region_init_alias(sram_alias, NULL, salias_name, sram, 0, memory_region_size(sram));
		memory_region_add_subregion_overlap(sysmem, i, sram_alias, 1);
	}

	// 0x00400000 (BROM)
	size_t brom_size;
	const uint8_t *brom_data = pmb887x_get_brom_image(pmb887x_board()->cpu, &brom_size, pmb887x_board()->cpu_rev);
	MemoryRegion *brom = g_new(MemoryRegion, 1);
	memory_region_init_rom(brom, NULL, "BROM", brom_size, &error_fatal);
	memory_region_add_subregion_overlap(sysmem, 0x00400000, brom, 1);

	// Mirror of BROM at top of IO (enabled/disabled by SCU)
	MemoryRegion *brom_mirror = g_new(MemoryRegion, 1);
	memory_region_init_alias(brom_mirror, NULL, "BROM_MIRROR", brom, 0, memory_region_size(brom));
	memory_region_set_enabled(brom_mirror, true);
	memory_region_add_subregion_overlap(sysmem, 0x00000000, brom_mirror, 1);

	rom_add_blob_fixed("BROM", brom_data, brom_size, 0x00400000);

	// VIC
	DeviceState *vic = pmb887x_new_cpu_module("VIC");
	pmb887x_init_irq_names(vic);
	sysbus_connect_irq(SYS_BUS_DEVICE(vic), 0, qdev_get_gpio_in(DEVICE(cpu), ARM_CPU_IRQ));
	sysbus_connect_irq(SYS_BUS_DEVICE(vic), 1, qdev_get_gpio_in(DEVICE(cpu), ARM_CPU_FIQ));
	sysbus_realize_and_unref(SYS_BUS_DEVICE(vic), &error_fatal);

	// CGU
	DeviceState *cgu = pmb887x_new_cpu_module("CGU");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(cgu), &error_fatal);
	Clock *cpu_clock = clock_new(OBJECT(cgu), "cpu-clock");
	clock_set_callback(cpu_clock, pmb887x_cpu_clock_update, cpu_clock, ClockUpdate);
	clock_set_source(cpu_clock, qdev_get_clock_out(cgu, "CPU"));
	pmb887x_cpu_clock_update(cpu_clock, ClockUpdate);
	if (pmb887x_machine->memory_timing)
		pmb887x_bus_init(cgu);

	// Port Control Logic
	DeviceState *gpio = pmb887x_new_cpu_module("GPIO");
	pmb887x_init_gpio_names(gpio);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(gpio), &error_fatal);
	pmb887x_init_pad_nets(gpio);
	pmb887x_board_nets_configure(pmb887x_board()->nets);

	// System Timer
	DeviceState *stm = pmb887x_new_cpu_module("STM");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(stm), &error_fatal);
	pmb887x_qdev_connect_gpio_out(cgu, "FPI2_PLL_SELECTED", 0,
		qdev_get_gpio_in_named(stm, "RMC2_ENABLE", 0));

	// Time Processing Unit
	DeviceState *tpu = pmb887x_new_cpu_module("TPU");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(tpu), &error_fatal);

	// DMA Controller
	DeviceState *dmac = pmb887x_new_cpu_module("DMAC");
	object_property_set_link(OBJECT(dmac), "downstream", OBJECT(sysmem), &error_fatal);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(dmac), &error_fatal);

	// USB Device Controller
	DeviceState *usb = pmb887x_new_cpu_module("USB");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(usb), &error_fatal);

	// DSP
	DeviceState *dsp = pmb887x_new_cpu_module("DSP");
	qdev_connect_clock_in(dsp, "MS_CLOCK", qdev_get_clock_out(cgu, "MS"));
	object_property_set_link(OBJECT(dsp), "cpu", OBJECT(cpu), &error_fatal);
	ifx_dsp_set_config(dsp, pmb887x_cpu_get(pmb887x_board()->cpu)->dsp_config);
	pmb887x_board_init_dsp(dsp);
	qdev_connect_clock_in(dsp, "GSM_CLOCK", qdev_get_clock_out(tpu, "GSM_CLOCK"));
	qdev_connect_gpio_out_named(dsp, "ACTIVE", 0,
		qdev_get_gpio_in_named(cgu, "DSP_ACTIVE", 0));
	sysbus_realize_and_unref(SYS_BUS_DEVICE(dsp), &error_fatal);
	ifx_tpu_set_dsp(tpu, dsp);

	// GPRS Ciphering Unit
	DeviceState *gprscu = pmb887x_new_cpu_module("GPRSCU");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(gprscu), &error_fatal);

	// Automatic Frequency Correction
	DeviceState *afc = pmb887x_new_cpu_module("AFC");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(afc), &error_fatal);

	DeviceState *mmci = NULL;
	if (pmb887x_board()->cpu == CPU_PMB8876) {
		// MMCI
		mmci = pmb887x_new_cpu_module("MMCI");
		sysbus_realize_and_unref(SYS_BUS_DEVICE(mmci), &error_fatal);

		// Multimedia Card Interface
		DeviceState *mci = pmb887x_new_cpu_module("MCI");
		object_property_set_link(OBJECT(mci), "mmci", OBJECT(mmci), &error_fatal);
		qdev_connect_clock_in(mci, "MCLK", qdev_get_clock_out(mmci, "MCLK"));
		qdev_connect_gpio_out_named(mmci, "KERNEL_RESET", 0, qdev_get_gpio_in_named(mci, "MODULE_RESET", 0));
		sysbus_realize_and_unref(SYS_BUS_DEVICE(mci), &error_fatal);
		static const char *const mmci_lines[SD_PINS] = { "CLK", "CMD", "DAT0", "DAT1", "DAT2", "DAT3" };
		pin_group_add_bus(mmci, "CARD", &sd_pin_protocol, mmci_lines, qdev_get_child_bus(mci, "CARD"));

		// Multi Media Controller Interface
		DeviceState *mmicif = pmb887x_new_cpu_module("MMICIF");
		sysbus_mmio_map(SYS_BUS_DEVICE(mmicif), 1, PMB8876_MMICIF_BASE + MMICIF_MMAP_BASE);
		sysbus_realize_and_unref(SYS_BUS_DEVICE(mmicif), &error_fatal);

		// Camera Interface
		DeviceState *cif = pmb887x_new_cpu_module("CIF");
		sysbus_realize_and_unref(SYS_BUS_DEVICE(cif), &error_fatal);
	}

	// SIM card interface
	DeviceState *sim = pmb887x_new_cpu_module("SIM");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(sim), &error_fatal);

	// USART0
	DeviceState *usart0 = pmb887x_new_cpu_module("USART0");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(usart0), &error_fatal);

	// USART1
	DeviceState *usart1 = pmb887x_new_cpu_module("USART1");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(usart1), &error_fatal);

	DeviceState *usif = NULL;
	if (pmb887x_board()->cpu == CPU_PMB8876) {
		usif = pmb887x_new_cpu_module("USIF");
		sysbus_realize_and_unref(SYS_BUS_DEVICE(usif), &error_fatal);
	} else if (qemu_chr_find("USIF")) {
		error_report("USIF is unavailable on this CPU");
		exit(EXIT_FAILURE);
	}

	// DIF
	DeviceState *dif = pmb887x_new_cpu_module("DIF");
	if (object_property_find(OBJECT(dif), "dmac"))
		object_property_set_link(OBJECT(dif), "dmac", OBJECT(dmac), &error_fatal);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(dif), &error_fatal);

	// I2C
	DeviceState *i2c = pmb887x_new_cpu_module("I2C");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(i2c), &error_fatal);

	// Synchronous Serial Controller
	DeviceState *ssc = pmb887x_new_cpu_module("SSC");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(ssc), &error_fatal);

	// Standby Clock Control Unit
	DeviceState *sccu = pmb887x_new_cpu_module("SCCU");
	qdev_connect_clock_in(sccu, "clk32", qdev_get_clock_out(cgu, "RTC"));
	object_property_set_link(OBJECT(sccu), "tpu", OBJECT(tpu), &error_fatal);
	qdev_connect_gpio_out_named(sccu, "CLK_CPU_EN", 0, qdev_get_gpio_in_named(cgu, "CLK_CPU_EN", 0));
	sysbus_realize_and_unref(SYS_BUS_DEVICE(sccu), &error_fatal);
	qdev_connect_gpio_out_named(tpu, "SLPSTART", 0, qdev_get_gpio_in_named(sccu, "SLPSTART", 0));

	// System Control Unit
	DeviceState *scu = pmb887x_new_cpu_module("SCU");
	qdev_connect_gpio_out_named(scu, "RESET_REQUEST", 0, qemu_allocate_irq(pmb887x_power_reset, NULL, 0));
	if (pmb887x_machine->memory_timing)
		pmb887x_memory_timing_init(CPU(cpu), cgu, scu);
	object_property_set_bool(OBJECT(scu), "stop_on_watchdog", pmb887x_machine->stop_on_exception, &error_fatal);
	object_property_set_link(OBJECT(scu), "brom_mirror", OBJECT(brom_mirror), &error_fatal);
	object_property_set_link(OBJECT(scu), "sccu", OBJECT(sccu), &error_fatal);
	object_property_set_link(OBJECT(scu), "dmac", OBJECT(dmac), &error_fatal);
	uint32_t chip_number = pmb887x_board()->cpu == CPU_PMB8876 ? SCUv2_CHIPID_CHIPD_PMB8876 : SCUv2_CHIPID_CHIPD_PMB8875;
	object_property_set_uint(OBJECT(scu), "chip_id", chip_number | pmb887x_board()->cpu_rev, &error_fatal);
	object_property_set_uint(OBJECT(scu), "cpu_uid0", pmb887x_board()->cpu_uid[0], &error_fatal);
	object_property_set_uint(OBJECT(scu), "cpu_uid1", pmb887x_board()->cpu_uid[1], &error_fatal);
	object_property_set_uint(OBJECT(scu), "cpu_uid2", pmb887x_board()->cpu_uid[2], &error_fatal);
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_DSP_SHIFT, qdev_get_gpio_in_named(dsp, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_USB_SHIFT, qdev_get_gpio_in_named(usb, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_DMA1_SHIFT, qdev_get_gpio_in_named(dmac, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_DMA2_SHIFT, qdev_get_gpio_in_named(dmac, "MODULE_RESET", 1));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_DMA3_SHIFT, qdev_get_gpio_in_named(dmac, "MODULE_RESET", 2));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_SSC0_SHIFT, qdev_get_gpio_in_named(ssc, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_SIM_SHIFT, qdev_get_gpio_in_named(sim, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_USART0_SHIFT, qdev_get_gpio_in_named(usart0, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_USART1_SHIFT, qdev_get_gpio_in_named(usart1, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_DISP_SHIFT, qdev_get_gpio_in_named(dif, "MODULE_RESET", 0));
	if (pmb887x_board()->cpu == CPU_PMB8876) {
		qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_I2C_SHIFT, qdev_get_gpio_in_named(i2c, "MODULE_RESET", 0));
		qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_MMCI_SHIFT, qdev_get_gpio_in_named(mmci, "MODULE_RESET", 0));
	}
	for (int i = 0; i < IFX_DSP_INT_COUNT; i++)
		qdev_connect_gpio_out_named(scu, "DSP_INT", i, qdev_get_gpio_in_named(dsp, "INT", i));
	sysbus_realize_and_unref(SYS_BUS_DEVICE(scu), &error_fatal);
	for (int i = 0; i < IFX_DSP_MCU_INT_COUNT; i++)
		qdev_connect_gpio_out_named(dsp, "INT", i, qdev_get_gpio_in_named(scu, "DSP_INT", i));

	// CAPCOM0
	DeviceState *capcom0 = pmb887x_new_cpu_module("CAPCOM0");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(capcom0), &error_fatal);
	
	// CAPCOM1
	DeviceState *capcom1 = pmb887x_new_cpu_module("CAPCOM1");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(capcom1), &error_fatal);

	// RTC
	DeviceState *rtc = pmb887x_new_cpu_module("RTC");
	// [rtc] format = "unix" | "calendar": how the firmware reads CNT at
	// power-on (see rtc.c); LG boards set calendar in their config.
	qdev_prop_set_string(rtc, "cnt-format",
		toml_table_get_string(pmb887x_board()->config, "rtc.format", "unix", false));
	sysbus_realize_and_unref(SYS_BUS_DEVICE(rtc), &error_fatal);
	qdev_connect_gpio_out_named(scu, "MODULE_RESET", SCUv2_RST_REQ_RTC_SHIFT, qdev_get_gpio_in_named(rtc, "MODULE_RESET", 0));
	qdev_connect_gpio_out_named(scu, "RTCIF", 0, qdev_get_gpio_in_named(rtc, "RTCIF", 0));

	// GPTU0
	DeviceState *gptu0 = pmb887x_new_cpu_module("GPTU0");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(gptu0), &error_fatal);
	
	// GPTU1
	DeviceState *gptu1 = pmb887x_new_cpu_module("GPTU1");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(gptu1), &error_fatal);

	// ADC
	DeviceState *adc = pmb887x_new_cpu_module("ADC");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(adc), &error_fatal);
	ifx_tpu_set_adc(tpu, adc);

	qdev_connect_gpio_out_named(DEVICE(cpu), "standby-wfi", 0, qdev_get_gpio_in_named(scu, "STANDBYWFI", 0));
	DeviceState *sleeping_modules[] = {
		gptu0, gptu1, capcom0, capcom1, rtc, tpu, usart0, usart1, usif, ssc, sim, mmci, dif, i2c, adc,
	};
	for (size_t i = 0; i < ARRAY_SIZE(sleeping_modules); i++) {
		if (sleeping_modules[i])
			pmb887x_qdev_connect_gpio_out(scu, "SLEEP", 0, qdev_get_gpio_in_named(sleeping_modules[i], "SLEEP", 0));
	}

	// KEYPAD
	DeviceState *keypad = pmb887x_new_cpu_module("KEYPAD");
	sysbus_realize_and_unref(SYS_BUS_DEVICE(keypad), &error_fatal);

	connect_wakeup_source(sccu, IFX_SCCU_WAKEUP_RTC, rtc);
	connect_wakeup_source(sccu, IFX_SCCU_WAKEUP_KPD, keypad);
	connect_wakeup_source(sccu, IFX_SCCU_WAKEUP_EXT, scu);
	connect_wakeup_source(sccu, IFX_SCCU_WAKEUP_ICU, vic);

	// External Bus Unit
	DeviceState *ebuc = pmb887x_new_cpu_module("EBU");

	pmb887x_cpu_modules_post_init();
	pmb887x_board_init_devices(qdev_get_child_bus(ebuc, "EBU"), pmb887x_machine->gsm_network);
	pmb887x_cpu_connect_dedicated_pins();
	pin_net_list_realize(pmb887x_board()->nets, &error_fatal);
	pin_groups_resolve(pmb887x_board()->nets, &error_fatal);

	DeviceState *uarts[] = { usart0, usart1, usif };
	pmb887x_connect_uarts(uarts, ARRAY_SIZE(uarts));

	sysbus_realize_and_unref(SYS_BUS_DEVICE(ebuc), &error_fatal);
	pmb887x_board_startup_init();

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
	cpu_set_pc(CPU(cpu), pmb887x_get_initial_pc());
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
	mc->default_cpu_type = ARM_CPU_TYPE_NAME("arm926");
	mc->default_ram_size = 16 * 1024 * 1024;
	mc->tcg_auxiliary_threads = 1;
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
