#include "hw/arm/pmb887x/board/cpu_module.h"

#include "hw/arm/pmb887x/board/board.h"
#include "hw/arm/pmb887x/board/timings/bus.h"
#include "hw/arm/pmb887x/board/gpio.h"
#include "hw/arm/pmb887x/gen/cpu_modules.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/ifx/mod-regs.h"
#include "hw/arm/pmb887x/utils/toml.h"
#include "tomlc17.h"

#include "hw/core/hw-error.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "qom/object.h"

static const struct pmb887x_cpu_module_t *get_cpu_module_definition(const char *name) {
	const pmb887x_cpu_t *cpu = pmb887x_cpu_get(pmb887x_board()->cpu);

	for (size_t i = 0; i < cpu->modules_count; i++) {
		const pmb887x_cpu_module_t *mod = &cpu->modules[i];
		if (strcmp(name, mod->name) == 0)
			return mod;
	}
	hw_error("Can't find CPU module: %s\n", name);
}

static void cpu_module_set_quirks(DeviceState *dev, const char *name) {
	g_autofree char *key = g_strdup_printf("quirks.%s", name);
	toml_datum_t quirks = toml_table_get(pmb887x_board()->config, TOML_TABLE, key, false);
	if (quirks.type == TOML_UNKNOWN)
		return;

	for (size_t i = 0; i < quirks.u.tab.size; i++) {
		const char *quirk = quirks.u.tab.key[i];
		g_autofree char *prop = g_strdup_printf("quirk_%s", quirk);
		object_property_set_bool(OBJECT(dev), prop, toml_table_get_bool(quirks, quirk, false, true), &error_fatal);
	}
}

static GHashTable *cpu_modules;

DeviceState *pmb887x_new_cpu_module(const char *name) {
	const pmb887x_cpu_module_t *mod = get_cpu_module_definition(name);

	DeviceState *dev = qdev_new(mod->dev);
	dev->id = g_strdup(name);
	if (!cpu_modules)
		cpu_modules = g_hash_table_new(g_str_hash, g_str_equal);
	g_hash_table_insert(cpu_modules, dev->id, dev);
	qdev_prop_set_uint32(dev, "revision", mod->id & MOD_ID_REV);
	if (object_property_find(OBJECT(dev), "peripheral-id"))
		qdev_prop_set_uint32(dev, "peripheral-id", mod->id);
	if (object_property_get_bool(qdev_get_machine(), "quirks", &error_abort))
		cpu_module_set_quirks(dev, name);

	sysbus_mmio_map(SYS_BUS_DEVICE(dev), 0, mod->base);
	if (mod->bus[0])
		pmb887x_bus_add_region(mod->bus, sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 0));

	if (mod->clock[0]) {
		DeviceState *cgu = qdev_find_recursive(sysbus_get_default(), "CGU");
		g_assert(cgu != NULL);
		qdev_connect_clock_in(dev, "clk", qdev_get_clock_out(cgu, mod->clock));
	}

	if (mod->irqs_count > 0) {
		DeviceState *vic = qdev_find_recursive(sysbus_get_default(), "VIC");
		g_assert(vic != NULL);

		for (int i = 0; i < mod->irqs_count; i++)
			sysbus_connect_irq(SYS_BUS_DEVICE(dev), i, qdev_get_gpio_in(vic, mod->irqs[i]));
	}

	return dev;
}

typedef struct cpu_module_input_net_t cpu_module_input_net_t;

struct cpu_module_input_net_t {
	uint32_t pins;
	uint32_t connected;
	DeviceState *wired_and;
};

static void cpu_module_add_pad_function(
	DeviceState *gpio,
	int pin,
	int alt,
	DeviceState *module,
	const char *line,
	int n,
	unsigned directions,
	enum pmb887x_gpio_pull_t pull
) {
	static const int idle_levels[] = {
		[PMB887X_GPIO_PULL_NONE] = -1,
		[PMB887X_GPIO_PULL_UP] = 1,
		[PMB887X_GPIO_PULL_DOWN] = 0,
	};
	g_autofree char *pad_name = g_strdup_printf("pad[%d]", pin);
	PinPad *pad = PIN_PAD(object_resolve_path_component(OBJECT(gpio), pad_name));

	pin_pad_add_function(pad, alt + 1, module, line, n, directions, idle_levels[pull], &error_fatal);
}

static void cpu_module_add_input(
	DeviceState *gpio,
	DeviceState *dev,
	GHashTable *nets,
	const pmb887x_cpu_module_gpio_t *gpio_link
) {
	cpu_module_input_net_t *net = g_hash_table_lookup(nets, gpio_link->name);
	if (!net || net->pins == 1) {
		cpu_module_add_pad_function(gpio, gpio_link->pin, gpio_link->alt, dev, gpio_link->name, 0,
			PIN_PAD_INPUT, gpio_link->pull);
		return;
	}

	if (!net->wired_and)
		net->wired_and = pmb887x_gpio_new_wired_and(pmb887x_qdev_get_gpio_in(dev, gpio_link->name, 0), net->pins);
	cpu_module_add_pad_function(gpio, gpio_link->pin, gpio_link->alt, net->wired_and, NULL, net->connected++,
		PIN_PAD_INPUT, gpio_link->pull);
}

static void cpu_module_connect_gpios(DeviceState *dev, const pmb887x_cpu_module_t *mod) {
	DeviceState *gpio = qdev_find_recursive(sysbus_get_default(), "GPIO");
	g_assert(gpio != NULL);

	g_autoptr(GHashTable) nets = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, g_free);
	for (int i = 0; i < mod->gpios_count; i++) {
		const pmb887x_cpu_module_gpio_t *gpio_link = &mod->gpios[i];
		bool is_pulled_input = (gpio_link->directions & PMB887X_GPIO_DIR_IN) && gpio_link->pull != PMB887X_GPIO_PULL_NONE;
		if (!is_pulled_input)
			continue;
		cpu_module_input_net_t *net = g_hash_table_lookup(nets, gpio_link->name);
		if (!net) {
			net = g_new0(cpu_module_input_net_t, 1);
			g_hash_table_insert(nets, (gpointer) gpio_link->name, net);
		}
		net->pins++;
	}

	for (int i = 0; i < mod->gpios_count; i++) {
		const pmb887x_cpu_module_gpio_t *gpio_link = &mod->gpios[i];

		if (gpio_link->directions & PMB887X_GPIO_DIR_OUT) {
			cpu_module_add_pad_function(gpio, gpio_link->pin, gpio_link->alt, dev, gpio_link->name, 0,
				PIN_PAD_OUTPUT, PMB887X_GPIO_PULL_NONE);
		}

		if (gpio_link->directions & PMB887X_GPIO_DIR_IN)
			cpu_module_add_input(gpio, dev, nets, gpio_link);
	}
}

static void pmb887x_cpu_module_post_init(DeviceState *dev, const pmb887x_cpu_module_t *mod) {
	if (mod->gpios_count > 0)
		cpu_module_connect_gpios(dev, mod);

	if (mod->dma_count > 0) {
		DeviceState *dmac = qdev_find_recursive(sysbus_get_default(), "DMAC");
		g_assert(dmac != NULL);

		const char *module_signals[] = { "SREQ", "LSREQ", "BREQ", "LBREQ" };
		const char *dmac_signals[] = { "CLR", "TC" };

		// DMA signals
		for (int i = 0; i < mod->dma_count; i++) {
			const pmb887x_cpu_module_dma_t *dma_channel = &mod->dma[i];

			for (int j = 0; j < ARRAY_SIZE(module_signals); j++) {
				char module_signal_out[128];
				sprintf(module_signal_out, "DMAC_%s_%s", dma_channel->channel, module_signals[j]);

				if (!qdev_has_gpio_out_named(dev, module_signal_out, 0))
					continue;

				char dmac_signal_in[128];
				sprintf(dmac_signal_in, "SEL%d_%s", dma_channel->sel, module_signals[j]);

				qemu_irq signal = qdev_get_gpio_in_named(dmac, dmac_signal_in, dma_channel->request);
				qdev_connect_gpio_out_named(dev, module_signal_out, 0, signal);
			}

			for (int j = 0; j < ARRAY_SIZE(dmac_signals); j++) {
				char module_signal_in[128];
				sprintf(module_signal_in, "DMAC_%s_%s", dma_channel->channel, dmac_signals[j]);

				if (!qdev_has_gpio_in_named(dev, module_signal_in, 0))
					continue;

				char dmac_signal_out[128];
				sprintf(dmac_signal_out, "SEL%d_%s", dma_channel->sel, dmac_signals[j]);

				qemu_irq signal = qdev_get_gpio_in_named(dev, module_signal_in, 0);
				qdev_connect_gpio_out_named(dmac, dmac_signal_out, dma_channel->request, signal);
			}
		}
	}
}

void pmb887x_cpu_modules_post_init(void) {
	const pmb887x_cpu_t *cpu = pmb887x_cpu_get(pmb887x_board()->cpu);

	for (size_t i = 0; i < cpu->modules_count; i++) {
		const pmb887x_cpu_module_t *mod = &cpu->modules[i];
		DeviceState *dev = qdev_find_recursive(sysbus_get_default(), mod->name);
		if (dev)
			pmb887x_cpu_module_post_init(dev, mod);
	}
}

static void cpu_module_count_net_member(PinNet *_net, DeviceState *_dev, const char *_line, int _n, void *opaque) {
	(*(unsigned *) opaque)++;
}

void pmb887x_cpu_connect_dedicated_pins(void) {
	const pmb887x_cpu_t *cpu = pmb887x_cpu_get(pmb887x_board()->cpu);

	for (size_t i = 0; i < cpu->dedicated_pins_count; i++) {
		const pmb887x_cpu_dedicated_pin_t *pin = &cpu->dedicated_pins[i];
		PinNet *net = pin_net_list_get(pmb887x_board()->nets, pin->name);
		unsigned members = 0;

		pin_net_foreach_member(net, cpu_module_count_net_member, &members);
		if (!members)
			continue;

		DeviceState *dev = g_hash_table_lookup(cpu_modules, pin->module);
		g_assert(dev != NULL);
		pin_net_attach(net, dev, pin->line, 0, &error_fatal);
	}
}
