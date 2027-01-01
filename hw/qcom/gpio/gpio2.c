/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qapi/error.h"
#include "system/debug-channel.h"

#include "gpio-bank.h"
#include "gpio2-regs.h"

#define TYPE_QCOM_GPIO2 "qcom-gpio2"
OBJECT_DECLARE_SIMPLE_TYPE(QcomGpio2, QCOM_GPIO2)

#define GPIO2_BANKS 2

struct QcomGpio2 {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq irq;

    GpioBank banks[GPIO2_BANKS];

    uint8_t *reset_pulls;
    uint32_t reset_pulls_count;
};

static void gpio2_update_irq(DeviceState *dev) {
    QcomGpio2 *p = QCOM_GPIO2(dev);
    bool is_pending = false;

    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++)
        is_pending |= gpio_bank_has_pending_int(&p->banks[i]);
    qemu_set_irq(p->irq, is_pending);
}

/* KEYSENSE0_N and KEYSENSE1_N are GPIO62 and GPIO63, KEYSENSE2_N to KEYSENSE4_N are GPIO46 to GPIO48. */
static uint32_t gpio2_get_keysense(const QcomGpio2 *p) {
    uint32_t rows_0_1 = extract32(p->banks[1].in, 62 - 55, 2);
    uint32_t rows_2_4 = extract32(p->banks[0].in, 46 - 39, 3);

    return (rows_0_1 | (rows_2_4 << 2)) << GPIO2_KEYSENSE_KEYSENSE_N_SHIFT;
}

static uint32_t gpio2_read(QcomGpio2 *p, hwaddr haddr) {
    switch (haddr) {
        case GPIO2_INT_EN_2 ... GPIO2_INT_EN_3:
            return p->banks[(haddr - GPIO2_INT_EN_2) / 4].int_en;
        case GPIO2_INT_POLARITY_2 ... GPIO2_INT_POLARITY_3:
            return p->banks[(haddr - GPIO2_INT_POLARITY_2) / 4].int_polarity;
        case GPIO2_INT_CLEAR_2 ... GPIO2_INT_CLEAR_3:
            return 0;
        case GPIO2_INT_STATUS_2 ... GPIO2_INT_STATUS_3:
            return p->banks[(haddr - GPIO2_INT_STATUS_2) / 4].int_status;
        case GPIO2_OE_2 ... GPIO2_OE_3:
            return p->banks[(haddr - GPIO2_OE_2) / 4].oe;
        case GPIO2_OUT_2 ... GPIO2_OUT_3:
            return p->banks[(haddr - GPIO2_OUT_2) / 4].out;
        case GPIO2_IN_2 ... GPIO2_IN_3:
            return p->banks[(haddr - GPIO2_IN_2) / 4].in;
        case GPIO2_INT_DETECT_CTL_2 ... GPIO2_INT_DETECT_CTL_3:
            return p->banks[(haddr - GPIO2_INT_DETECT_CTL_2) / 4].int_detect_ctl;
        case GPIO2_PULL_EN_2 ... GPIO2_PULL_EN_3:
            return p->banks[(haddr - GPIO2_PULL_EN_2) / 4].pull_en;
        case GPIO2_PULL_SEL_2 ... GPIO2_PULL_SEL_3:
            return p->banks[(haddr - GPIO2_PULL_SEL_2) / 4].pull_sel;
        case GPIO2_KEYSENSE:
            return gpio2_get_keysense(p);
        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            return 0;
    }
}

static uint64_t gpio2_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    return gpio2_read(opaque, haddr & ~3) >> ((haddr & 3) * 8);
}

static void gpio2_io_write(void *opaque, hwaddr haddr, uint64_t io_value, unsigned size) {
    QcomGpio2 *p = opaque;
    hwaddr reg = haddr & ~3;
    uint32_t value = io_value;

    if (size < 4)
        value = deposit32(gpio2_read(p, reg), (haddr & 3) * 8, size * 8, io_value);

    switch (reg) {
        case GPIO2_INT_EN_2 ... GPIO2_INT_EN_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_INT_EN_2) / 4];
            gpio_bank_set_int_control(bank, &bank->int_en, value);
            break;
        }

        case GPIO2_INT_POLARITY_2 ... GPIO2_INT_POLARITY_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_INT_POLARITY_2) / 4];
            gpio_bank_set_int_control(bank, &bank->int_polarity, value);
            break;
        }

        case GPIO2_INT_CLEAR_2 ... GPIO2_INT_CLEAR_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_INT_CLEAR_2) / 4];
            gpio_bank_clear_int(bank, value);
            break;
        }

        case GPIO2_OE_2 ... GPIO2_OE_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_OE_2) / 4];
            gpio_bank_set_pad_control(bank, &bank->oe, value);
            break;
        }

        case GPIO2_OUT_2 ... GPIO2_OUT_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_OUT_2) / 4];
            gpio_bank_set_out(bank, value);
            break;
        }

        case GPIO2_INT_DETECT_CTL_2 ... GPIO2_INT_DETECT_CTL_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_INT_DETECT_CTL_2) / 4];
            gpio_bank_set_int_control(bank, &bank->int_detect_ctl, value);
            break;
        }

        case GPIO2_PULL_EN_2 ... GPIO2_PULL_EN_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_PULL_EN_2) / 4];
            gpio_bank_set_pad_control(bank, &bank->pull_en, value);
            break;
        }

        case GPIO2_PULL_SEL_2 ... GPIO2_PULL_SEL_3: {
            GpioBank *bank = &p->banks[(reg - GPIO2_PULL_SEL_2) / 4];
            gpio_bank_set_pad_control(bank, &bank->pull_sel, value);
            break;
        }

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08X\n", reg, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read = gpio2_io_read,
    .write = gpio2_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void gpio2_init(Object *obj) {
    QcomGpio2 *p = QCOM_GPIO2(obj);

    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_QCOM_GPIO2, GPIO2_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
}

static void gpio2_reset(DeviceState *dev) {
    QcomGpio2 *p = QCOM_GPIO2(dev);

    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++)
        gpio_bank_reset(&p->banks[i], p->reset_pulls);
}

static void gpio2_realize(DeviceState *dev, Error **errp) {
    QcomGpio2 *p = QCOM_GPIO2(dev);

    if (p->reset_pulls_count != GPIO_CHIP_PINS) {
        error_setg(errp, "%s: reset-pulls needs %d pins", TYPE_QCOM_GPIO2, GPIO_CHIP_PINS);
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &qcom_gpio2_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);

    gpio_bank_init(&p->banks[0], dev, "BANK2", 39, 16, gpio2_update_irq);
    gpio_bank_init(&p->banks[1], dev, "BANK3", 55, 12, gpio2_update_irq);
}

static const Property gpio2_properties[] = {
    DEFINE_PROP_ARRAY("reset-pulls", QcomGpio2, reset_pulls_count, reset_pulls, qdev_prop_uint8, uint8_t),
};

static void gpio2_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, gpio2_properties);
    device_class_set_legacy_reset(dc, gpio2_reset);
    dc->realize = gpio2_realize;
}

static const TypeInfo gpio2_types[] = {
    {
        .name = TYPE_QCOM_GPIO2,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomGpio2),
        .instance_init = gpio2_init,
        .class_init = gpio2_class_init,
    },
};

DEFINE_TYPES(gpio2_types)
