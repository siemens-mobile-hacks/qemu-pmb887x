/*
 * Port Control Logic
 * */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "cpu.h"

#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/gpio.h"
#include "hw/arm/pmb887x/mod.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"

#define TYPE_PMB887X_GPIO   "pmb887x-gpio"
#define PMB887X_GPIO(obj)   OBJECT_CHECK(pmb887x_gpio_t, (obj), TYPE_PMB887X_GPIO)

#define GPIOS_COUNT ((GPIO_PIN113 - GPIO_PIN0) / 4 + 1)

typedef struct pmb887x_gpio_t pmb887x_gpio_t;

struct pmb887x_gpio_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    pmb887x_clc_reg_t clc;
    uint32_t pins[GPIOS_COUNT];
    uint32_t mon_cr[4];

    PinPad *pads[GPIOS_COUNT];
    qemu_irq manual_out[GPIOS_COUNT];

    qemu_irq mon3_out;
    qemu_irq mon4_out;

    char **pin_names;
    uint32_t pin_names_count;
    uint32_t *pin_reset;
    uint32_t pin_reset_count;
};

/* Pad function numbers are the IS/OS field values: ALT0..ALT6 are 1..7. */
#define GPIO_FUNCTION_MANUAL    0

static int gpio_get_output_alt(uint32_t pin) {
    if ((pin & GPIO_PS) == GPIO_PS_MANUAL)
        return GPIO_FUNCTION_MANUAL;
    if ((pin & GPIO_OS) == GPIO_OS_NONE)
        return PIN_PAD_NONE;
    return (pin & GPIO_OS) >> GPIO_OS_SHIFT;
}

static enum PinPadPull gpio_get_pull(uint32_t pin) {
    switch (pin & GPIO_PDPU) {
        case GPIO_PDPU_PULLUP:
            return PIN_PAD_PULL_UP;
        case GPIO_PDPU_PULLDOWN:
            return PIN_PAD_PULL_DOWN;
        default:
            return PIN_PAD_PULL_NONE;
    }
}

static PinPadSelection gpio_get_selection(uint32_t pin) {
    bool manual = (pin & GPIO_PS) == GPIO_PS_MANUAL;
    bool manual_output = (pin & GPIO_DIR) == GPIO_DIR_OUT;
    bool output_enabled = (pin & GPIO_ENAQ) == GPIO_ENAQ_OUTPUT_ENABLED;

    return (PinPadSelection) {
        .input_alt = (pin & GPIO_IS) == GPIO_IS_NONE ? PIN_PAD_NONE : (pin & GPIO_IS) >> GPIO_IS_SHIFT,
        .output_alt = gpio_get_output_alt(pin),
        .output_enable = output_enabled && (!manual || manual_output),
        .pull = gpio_get_pull(pin),
    };
}


static void gpio_sync_pin_state(pmb887x_gpio_t *p, int id) {
    PinPadSelection selection = gpio_get_selection(p->pins[id]);

    qemu_set_irq(p->manual_out[id], (p->pins[id] & GPIO_DATA) == GPIO_DATA_HIGH);
    pin_pad_select(p->pads[id], &selection);
}

void pmb887x_gpio_add_function(
    DeviceState *dev,
    int pin,
    int alt,
    DeviceState *module,
    const char *line,
    int n,
    unsigned directions,
    enum pmb887x_gpio_pull pull
) {
    pmb887x_gpio_t *p = PMB887X_GPIO(dev);
    int idle_level;
    switch (pull) {
        case PMB887X_GPIO_PULL_UP:
            idle_level = 1;
            break;
        case PMB887X_GPIO_PULL_DOWN:
            idle_level = 0;
            break;
        case PMB887X_GPIO_PULL_NONE:
            idle_level = -1;
            break;
    }
    pin_pad_add_function(p->pads[pin], alt + 1, module, line, n, directions, idle_level, &error_fatal);
}

static uint64_t gpio_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    pmb887x_gpio_t *p = opaque;

    uint64_t value = 0;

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
            if ((value & GPIO_DIR) == GPIO_DIR_IN) {
                value &= ~GPIO_DATA;
                value |= pin_pad_get_level(p->pads[id]) > 0 ? GPIO_DATA_HIGH : GPIO_DATA_LOW;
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

static void gpio_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    pmb887x_gpio_t *p = opaque;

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
    .read           = gpio_io_read,
    .write          = gpio_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 4,
        .max_access_size    = 4
    }
};

static void gpio_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    pmb887x_gpio_t *p = PMB887X_GPIO(obj);
    pmb887x_clc_init(&p->clc, dev);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-gpio", GPIO_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    DEBUG_LOG(&p->dbg, "gpio count: %d\n", GPIOS_COUNT);

    qdev_init_gpio_out_named(dev, p->manual_out, "MANUAL", GPIOS_COUNT);

    qdev_init_gpio_out_named(dev, &p->mon3_out, "MON3", 1);
    qdev_init_gpio_out_named(dev, &p->mon4_out, "MON4", 1);
}

static void gpio_reset(DeviceState *dev) {
    pmb887x_gpio_t *p = PMB887X_GPIO(dev);

    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    memset(p->mon_cr, 0, sizeof(p->mon_cr));

    for (uint32_t id = 0; id < GPIOS_COUNT; id++) {
        if (id < p->pin_reset_count) {
            p->pins[id] = p->pin_reset[id];
        } else {
            p->pins[id] = GPIO_PS_MANUAL | GPIO_DIR_IN | GPIO_ENAQ_ON | GPIO_PDPU_PULLDOWN | GPIO_PPEN_PUSHPULL;
        }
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

static void gpio_realize(DeviceState *dev, Error **errp) {
    pmb887x_gpio_t *p = PMB887X_GPIO(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_gpio_regs);
    pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    p->dbg.get_reg_suffix = gpio_debug_pin_suffix;

    for (int id = 0; id < GPIOS_COUNT; id++) {
        g_autofree char *name = g_strdup_printf("pad[%d]", id);
        p->pads[id] = pin_pad_new(OBJECT(dev), name);
        pin_pad_add_function(p->pads[id], GPIO_FUNCTION_MANUAL, dev, "MANUAL", id, PIN_PAD_OUTPUT, -1, &error_fatal);
    }

    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    for (int id = 0; id < GPIOS_COUNT; id++) {
        p->pins[id] = GPIO_PS_MANUAL | GPIO_DIR_IN | GPIO_ENAQ_ON | GPIO_PDPU_PULLDOWN | GPIO_PPEN_PUSHPULL;
        gpio_sync_pin_state(p, id);
    }
}

static const Property gpio_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_gpio_t, revision, 0),
    DEFINE_PROP_ARRAY("pin-names", pmb887x_gpio_t, pin_names_count, pin_names, qdev_prop_string, char *),
    DEFINE_PROP_ARRAY("pin-reset", pmb887x_gpio_t, pin_reset_count, pin_reset, qdev_prop_uint32, uint32_t),
};

static void gpio_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, gpio_properties);
    device_class_set_legacy_reset(dc, gpio_reset);
    dc->realize = gpio_realize;
}

static const TypeInfo gpio_info = {
    .name           = TYPE_PMB887X_GPIO,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_gpio_t),
    .instance_init  = gpio_init,
    .class_init     = gpio_class_init,
};

static void gpio_register_types(void) {
    type_register_static(&gpio_info);
}
type_init(gpio_register_types)
