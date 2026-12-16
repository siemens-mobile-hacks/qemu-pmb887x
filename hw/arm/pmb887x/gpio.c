/*
 * Port Control Logic
 * */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "cpu.h"

#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/gpio.h"
#include "hw/arm/pmb887x/mod.h"
#include "hw/arm/pmb887x/io_bridge.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"

#define TYPE_PMB887X_GPIO	"pmb887x-gpio"
#define PMB887X_GPIO(obj)	OBJECT_CHECK(pmb887x_gpio_t, (obj), TYPE_PMB887X_GPIO)

#define GPIOS_COUNT ((GPIO_PIN113 - GPIO_PIN0) / 4 + 1)

typedef struct pmb887x_gpio_t pmb887x_gpio_t;
typedef struct pmb887x_gpio_pwm_t pmb887x_gpio_pwm_t;

struct pmb887x_gpio_pwm_t {
	PWMBus *bus;
	uint8_t mux;
};

struct pmb887x_gpio_t {
	SysBusDevice parent_obj;
	MemoryRegion mmio;
	DebugChannel dbg;
	uint32_t revision;
	
	pmb887x_clc_reg_t clc;
	uint32_t pins[GPIOS_COUNT];
	pmb887x_gpio_pwm_t pwm[GPIOS_COUNT];
	uint32_t mon_cr[4];
	
	bool input_state[8][GPIOS_COUNT];
	bool input_driven[8][GPIOS_COUNT];
	bool external_pull[GPIOS_COUNT];
	bool external_pull_level[GPIOS_COUNT];
	qemu_irq pins_out[8][GPIOS_COUNT];
	enum pmb887x_gpio_pull input_pulls[8][GPIOS_COUNT];

	qemu_irq mon3_out;
	qemu_irq mon4_out;

	char **pin_names;
	uint32_t pin_names_count;
	uint32_t *pullup_pins;
	uint32_t pullup_pins_count;
	uint32_t *pulldown_pins;
	uint32_t pulldown_pins_count;
};

static uint8_t gpio_get_mux_is(pmb887x_gpio_t *p, int pin) {
	if ((p->pins[pin] & GPIO_IS) != GPIO_IS_NONE)
		return ((p->pins[pin] & GPIO_IS) >> GPIO_IS_SHIFT);
	return 0;
}

static uint8_t gpio_get_mux_os(pmb887x_gpio_t *p, int pin) {
	if ((p->pins[pin] & GPIO_PS) != GPIO_PS_ALT || (p->pins[pin] & GPIO_ENAQ) != GPIO_ENAQ_OUTPUT_ENABLED)
		return 0;
	return (p->pins[pin] & GPIO_OS) >> GPIO_OS_SHIFT;
}

static bool gpio_get_pad_level(pmb887x_gpio_t *p, int id) {
	if (p->input_driven[0][id])
		return p->input_state[0][id];

	if (p->external_pull[id])
		return p->external_pull_level[id];

	return (p->pins[id] & GPIO_PDPU) == GPIO_PDPU_PULLUP;
}

static bool gpio_get_pin_level(pmb887x_gpio_t *p, int id) {
	if ((p->pins[id] & GPIO_PS) == GPIO_PS_MANUAL) {
		bool output_enabled = (p->pins[id] & GPIO_ENAQ) == GPIO_ENAQ_OUTPUT_ENABLED;
		bool gpio_output = (p->pins[id] & GPIO_DIR) == GPIO_DIR_OUT && output_enabled;
		return gpio_output ? (p->pins[id] & GPIO_DATA) == GPIO_DATA_HIGH : gpio_get_pad_level(p, id);
	}

	int pin_mux_os = gpio_get_mux_os(p, id);
	if (!pin_mux_os)
		return gpio_get_pad_level(p, id);
	if (pin_mux_os == p->pwm[id].mux)
		return pwm_bus_source_level(p->pwm[id].bus, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
	return p->input_state[pin_mux_os][id];
}

static void gpio_sync_pin_state(pmb887x_gpio_t *p, int id) {
	int pin_mux_is = gpio_get_mux_is(p, id);
	bool pad_level = gpio_get_pin_level(p, id);

	pmb887x_gpio_pwm_t *pwm = &p->pwm[id];
	if (pwm->bus) {
		PWMDrive drive = pad_level ? PWM_DRIVE_HIGH : PWM_DRIVE_LOW;
		if (gpio_get_mux_os(p, id) == pwm->mux)
			drive = PWM_DRIVE_SIGNAL;
		pwm_bus_set_drive(pwm->bus, drive);
	}

	qemu_set_irq(p->pins_out[0][id], pad_level);
	for (uint32_t mux = 1; mux < ARRAY_SIZE(p->pins_out); mux++) {
		enum pmb887x_gpio_pull pull = p->input_pulls[mux][id];
		if (mux == pin_mux_is) {
			qemu_set_irq(p->pins_out[mux][id], pad_level);
		} else if (pull != PMB887X_GPIO_PULL_NONE) {
			qemu_set_irq(p->pins_out[mux][id], pull == PMB887X_GPIO_PULL_UP);
		}
	}
}

void pmb887x_gpio_connect_pwm(DeviceState *dev, int pin, int alt, PWMBus *bus) {
	pmb887x_gpio_t *p = PMB887X_GPIO(dev);
	g_assert(!p->pwm[pin].bus);
	p->pwm[pin].bus = bus;
	p->pwm[pin].mux = alt + 1;
	gpio_sync_pin_state(p, pin);
}

void pmb887x_gpio_set_input_pull(DeviceState *dev, int pin, int alt, enum pmb887x_gpio_pull pull) {
	pmb887x_gpio_t *p = PMB887X_GPIO(dev);
	p->input_pulls[alt + 1][pin] = pull;
	gpio_sync_pin_state(p, pin);
}

static uint64_t gpio_io_read(void *opaque, hwaddr haddr, unsigned size) {
	pmb887x_gpio_t *p = opaque;
	
	uint64_t value = 0;

	#if PMB887X_IO_BRIDGE
	value = pmb8876_io_bridge_read(haddr + p->mmio.addr, size);
	return value;
	#endif
	
	switch (haddr) {
		case GPIO_CLC:
			value = pmb887x_clc_get(&p->clc);
			break;
		
		case GPIO_ID:
			value = 0xF023C000 | p->revision;
			break;
		
		case GPIO_PIN0 ... GPIO_PIN113: {
			uint32_t id = (haddr - GPIO_PIN0) / 4;
			value = p->pins[id];
			if ((value & GPIO_PS) == GPIO_PS_ALT || (value & GPIO_DIR) == GPIO_DIR_IN) {
				value &= ~GPIO_DATA;
				value |= gpio_get_pin_level(p, id) ? GPIO_DATA_HIGH : GPIO_DATA_LOW;
			}
			break;
		}
		
		case GPIO_MON_CR1 ... GPIO_MON_CR4:
			value = p->mon_cr[(haddr - GPIO_MON_CR1) / 4];
		break;
		
		default:
			DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
			break;
	}
	
	return value;
}

static void gpio_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
	pmb887x_gpio_t *p = opaque;
	
	#if PMB887X_IO_BRIDGE
	pmb8876_io_bridge_write(haddr + p->mmio.addr, size, value);
	return;
	#endif
	
	switch (haddr) {
		case GPIO_CLC:
			pmb887x_clc_set(&p->clc, value);
			break;
		
		case GPIO_PIN0 ... GPIO_PIN113:
		{
			uint32_t id = (haddr - GPIO_PIN0) / 4;
			p->pins[id] = value;
			gpio_sync_pin_state(p, id);
			break;
		}
		
		case GPIO_MON_CR1 ... GPIO_MON_CR4:
			p->mon_cr[(haddr - GPIO_MON_CR1) / 4] = value;
			break;
		
		default:
			DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
			break;
	}
}

static const MemoryRegionOps io_ops = {
	.read			= gpio_io_read,
	.write			= gpio_io_write,
	.endianness		= DEVICE_NATIVE_ENDIAN,
	.valid			= {
		.min_access_size	= 4,
		.max_access_size	= 4
	}
};

static void gpio_handle_gpio_change(pmb887x_gpio_t *p, int mux, int id, int level) {
	if (p->input_driven[mux][id] && p->input_state[mux][id] == (level != 0))
		return;

	p->input_state[mux][id] = level;
	p->input_driven[mux][id] = true;
	gpio_sync_pin_state(p, id);
}

static void gpio_input_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 0, id, level);
}

static void gpio_input_alt0_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 1, id, level);
}

static void gpio_input_alt1_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 2, id, level);
}

static void gpio_input_alt2_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 3, id, level);
}

static void gpio_input_alt3_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 4, id, level);
}

static void gpio_input_alt4_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 5, id, level);
}

static void gpio_input_alt5_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 6, id, level);
}

static void gpio_input_alt6_handler(void *opaque, int id, int level) {
	gpio_handle_gpio_change(opaque, 7, id, level);
}

static void gpio_init(Object *obj) {
	DeviceState *dev = DEVICE(obj);
	pmb887x_gpio_t *p = PMB887X_GPIO(obj);
	pmb887x_clc_init(&p->clc, dev);
	memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-gpio", GPIO_IO_SIZE);
	sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
	DEBUG_LOG(&p->dbg, "gpio count: %d\n", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_handler, "pin", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[0], "pin", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt0_handler, "pin_alt0", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[1], "pin_alt0", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt1_handler, "pin_alt1", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[2], "pin_alt1", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt2_handler, "pin_alt2", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[3], "pin_alt2", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt3_handler, "pin_alt3", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[4], "pin_alt3", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt4_handler, "pin_alt4", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[5], "pin_alt4", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt5_handler, "pin_alt5", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[6], "pin_alt5", GPIOS_COUNT);

	qdev_init_gpio_in_named(dev, gpio_input_alt6_handler, "pin_alt6", GPIOS_COUNT);
	qdev_init_gpio_out_named(dev, p->pins_out[7], "pin_alt6", GPIOS_COUNT);

	qdev_init_gpio_out_named(dev, &p->mon3_out, "MON3", 1);
	qdev_init_gpio_out_named(dev, &p->mon4_out, "MON4", 1);
}

static void gpio_reset(DeviceState *dev) {
	pmb887x_gpio_t *p = PMB887X_GPIO(dev);

	pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
	memset(p->mon_cr, 0, sizeof(p->mon_cr));

	for (int id = 0; id < GPIOS_COUNT; id++) {
		p->pins[id] = GPIO_PS_MANUAL | GPIO_DIR_IN | GPIO_ENAQ_ON | GPIO_PDPU_PULLDOWN | GPIO_PPEN_PUSHPULL;
		gpio_sync_pin_state(p, id);
	}

}

static const char *gpio_debug_pin_suffix(const DebugChannel *ch, uint64_t offset) {
	const pmb887x_gpio_t *p = container_of(ch, pmb887x_gpio_t, dbg);
	if (offset < GPIO_PIN0 || offset > GPIO_PIN113)
		return NULL;

	uint64_t pin = (offset - GPIO_PIN0) / 4;
	if (pin >= p->pin_names_count || !p->pin_names[pin][0])
		return NULL;
	return p->pin_names[pin];
}

static bool gpio_add_external_pulls(pmb887x_gpio_t *p, const uint32_t *pins, uint32_t count, bool level, Error **errp) {
	for (uint32_t i = 0; i < count; i++) {
		if (pins[i] >= GPIOS_COUNT) {
			error_setg(errp, "pull resistor pin %u is out of range", pins[i]);
			return false;
		}
		if (p->external_pull[pins[i]]) {
			error_setg(errp, "pin %u has both pullup and pulldown resistors", pins[i]);
			return false;
		}
		p->external_pull[pins[i]] = true;
		p->external_pull_level[pins[i]] = level;
	}
	return true;
}

static void gpio_realize(DeviceState *dev, Error **errp) {
	pmb887x_gpio_t *p = PMB887X_GPIO(dev);
	pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_gpio_regs);
	pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
	p->dbg.get_reg_suffix = gpio_debug_pin_suffix;

	if (!gpio_add_external_pulls(p, p->pullup_pins, p->pullup_pins_count, true, errp))
		return;
	if (!gpio_add_external_pulls(p, p->pulldown_pins, p->pulldown_pins_count, false, errp))
		return;

	pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
	for (int id = 0; id < GPIOS_COUNT; id++) {
		p->pins[id] = GPIO_PS_MANUAL | GPIO_DIR_IN | GPIO_ENAQ_ON | GPIO_PDPU_PULLDOWN | GPIO_PPEN_PUSHPULL;
		gpio_sync_pin_state(p, id);
	}
}

static const Property gpio_properties[] = {
	DEFINE_PROP_UINT32("revision", pmb887x_gpio_t, revision, 0),
	DEFINE_PROP_ARRAY("pin-names", pmb887x_gpio_t, pin_names_count, pin_names, qdev_prop_string, char *),
	DEFINE_PROP_ARRAY("pullup-pins", pmb887x_gpio_t, pullup_pins_count, pullup_pins, qdev_prop_uint32, uint32_t),
	DEFINE_PROP_ARRAY("pulldown-pins", pmb887x_gpio_t, pulldown_pins_count, pulldown_pins, qdev_prop_uint32, uint32_t),
};

static void gpio_class_init(ObjectClass *klass, const void *data) {
	DeviceClass *dc = DEVICE_CLASS(klass);
	device_class_set_props(dc, gpio_properties);
	device_class_set_legacy_reset(dc, gpio_reset);
	dc->realize = gpio_realize;
}

static const TypeInfo gpio_info = {
    .name          	= TYPE_PMB887X_GPIO,
    .parent        	= TYPE_SYS_BUS_DEVICE,
    .instance_size 	= sizeof(pmb887x_gpio_t),
    .instance_init 	= gpio_init,
    .class_init    	= gpio_class_init,
};

static void gpio_register_types(void) {
	type_register_static(&gpio_info);
}
type_init(gpio_register_types)
