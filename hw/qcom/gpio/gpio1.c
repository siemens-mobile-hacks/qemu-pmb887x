/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qapi/error.h"
#include "system/debug-channel.h"

#include "gpio-bank.h"
#include "gpio1-regs.h"

#define TYPE_QCOM_GPIO1 "qcom-gpio1"
OBJECT_DECLARE_SIMPLE_TYPE(QcomGpio1, QCOM_GPIO1)

#define GPIO1_BANKS 3
#define GPIO_CHIP_BANKS 5

struct QcomGpio1 {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq irq;

    GpioBank banks[GPIO1_BANKS];
    uint32_t gp_mn_mdiv;
    uint32_t gp_mn_ndiv;
    uint32_t gp_mn_duty;
    uint32_t pad_ctl[GPIO_CHIP_BANKS];

    uint8_t *reset_pulls;
    uint32_t reset_pulls_count;
};

static void gpio1_update_irq(DeviceState *dev) {
    QcomGpio1 *p = QCOM_GPIO1(dev);
    bool is_pending = false;

    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++)
        is_pending |= gpio_bank_has_pending_int(&p->banks[i]);
    qemu_set_irq(p->irq, is_pending);
}

static uint32_t gpio1_read(QcomGpio1 *p, hwaddr haddr) {
    switch (haddr) {
        case GPIO1_INT_EN_0 ... GPIO1_INT_EN_4:
            return p->banks[(haddr - GPIO1_INT_EN_0) / 4].int_en;
        case GPIO1_INT_POLARITY_0 ... GPIO1_INT_POLARITY_4:
            return p->banks[(haddr - GPIO1_INT_POLARITY_0) / 4].int_polarity;
        case GPIO1_INT_CLEAR_0 ... GPIO1_INT_CLEAR_4:
            return 0;
        case GPIO1_INT_STATUS_0 ... GPIO1_INT_STATUS_4:
            return p->banks[(haddr - GPIO1_INT_STATUS_0) / 4].int_status;
        case GPIO1_OE_0 ... GPIO1_OE_4:
            return p->banks[(haddr - GPIO1_OE_0) / 4].oe;
        case GPIO1_OUT_0 ... GPIO1_OUT_4:
            return p->banks[(haddr - GPIO1_OUT_0) / 4].out;
        case GPIO1_IN_0 ... GPIO1_IN_4:
            return p->banks[(haddr - GPIO1_IN_0) / 4].in;
        case GPIO1_FUNC_SEL_0 ... GPIO1_FUNC_SEL_4:
            return p->banks[(haddr - GPIO1_FUNC_SEL_0) / 4].func_sel;
        case GPIO1_INT_DETECT_CTL_0 ... GPIO1_INT_DETECT_CTL_4:
            return p->banks[(haddr - GPIO1_INT_DETECT_CTL_0) / 4].int_detect_ctl;
        case GPIO1_PULL_EN_0 ... GPIO1_PULL_EN_4:
            return p->banks[(haddr - GPIO1_PULL_EN_0) / 4].pull_en;
        case GPIO1_PULL_SEL_0 ... GPIO1_PULL_SEL_4:
            return p->banks[(haddr - GPIO1_PULL_SEL_0) / 4].pull_sel;
        case GPIO1_GP_MN_CLK_MDIV:
            return p->gp_mn_mdiv;
        case GPIO1_GP_MN_CLK_NDIV:
            return p->gp_mn_ndiv;
        case GPIO1_GP_MN_CLK_DUTY:
            return p->gp_mn_duty;
        case GPIO1_PAD_CTL_0 ... GPIO1_PAD_CTL_4:
            return p->pad_ctl[(haddr - GPIO1_PAD_CTL_0) / 4];
        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            return 0;
    }
}

static uint64_t gpio1_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    return gpio1_read(opaque, haddr & ~3) >> ((haddr & 3) * 8);
}

static void gpio1_io_write(void *opaque, hwaddr haddr, uint64_t io_value, unsigned size) {
    QcomGpio1 *p = opaque;
    hwaddr reg = haddr & ~3;
    uint32_t value = io_value;

    if (size < 4)
        value = deposit32(gpio1_read(p, reg), (haddr & 3) * 8, size * 8, io_value);

    switch (reg) {
        case GPIO1_INT_EN_0 ... GPIO1_INT_EN_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_INT_EN_0) / 4];
            gpio_bank_set_int_control(bank, &bank->int_en, value);
            break;
        }

        case GPIO1_INT_POLARITY_0 ... GPIO1_INT_POLARITY_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_INT_POLARITY_0) / 4];
            gpio_bank_set_int_control(bank, &bank->int_polarity, value);
            break;
        }

        case GPIO1_INT_CLEAR_0 ... GPIO1_INT_CLEAR_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_INT_CLEAR_0) / 4];
            gpio_bank_clear_int(bank, value);
            break;
        }

        case GPIO1_OE_0 ... GPIO1_OE_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_OE_0) / 4];
            gpio_bank_set_pad_control(bank, &bank->oe, value);
            break;
        }

        case GPIO1_OUT_0 ... GPIO1_OUT_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_OUT_0) / 4];
            gpio_bank_set_out(bank, value);
            break;
        }

        case GPIO1_FUNC_SEL_0 ... GPIO1_FUNC_SEL_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_FUNC_SEL_0) / 4];
            gpio_bank_set_pad_control(bank, &bank->func_sel, value);
            break;
        }

        case GPIO1_INT_DETECT_CTL_0 ... GPIO1_INT_DETECT_CTL_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_INT_DETECT_CTL_0) / 4];
            gpio_bank_set_int_control(bank, &bank->int_detect_ctl, value);
            break;
        }

        case GPIO1_PULL_EN_0 ... GPIO1_PULL_EN_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_PULL_EN_0) / 4];
            gpio_bank_set_pad_control(bank, &bank->pull_en, value);
            break;
        }

        case GPIO1_PULL_SEL_0 ... GPIO1_PULL_SEL_4: {
            GpioBank *bank = &p->banks[(reg - GPIO1_PULL_SEL_0) / 4];
            gpio_bank_set_pad_control(bank, &bank->pull_sel, value);
            break;
        }

        case GPIO1_GP_MN_CLK_MDIV:
            p->gp_mn_mdiv = value;
            break;

        case GPIO1_GP_MN_CLK_NDIV:
            p->gp_mn_ndiv = value;
            break;

        case GPIO1_GP_MN_CLK_DUTY:
            p->gp_mn_duty = value;
            break;

        case GPIO1_PAD_CTL_0 ... GPIO1_PAD_CTL_4:
            p->pad_ctl[(reg - GPIO1_PAD_CTL_0) / 4] = value;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08X\n", reg, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read = gpio1_io_read,
    .write = gpio1_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void gpio1_init(Object *obj) {
    QcomGpio1 *p = QCOM_GPIO1(obj);

    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_QCOM_GPIO1, GPIO1_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
}

static void gpio1_reset(DeviceState *dev) {
    QcomGpio1 *p = QCOM_GPIO1(dev);

    p->gp_mn_mdiv = 0;
    p->gp_mn_ndiv = 0;
    p->gp_mn_duty = 0;
    memset(p->pad_ctl, 0, sizeof(p->pad_ctl));
    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++)
        gpio_bank_reset(&p->banks[i], p->reset_pulls);
}

static void gpio1_realize(DeviceState *dev, Error **errp) {
    QcomGpio1 *p = QCOM_GPIO1(dev);

    if (p->reset_pulls_count != GPIO_CHIP_PINS) {
        error_setg(errp, "%s: reset-pulls needs %d pins", TYPE_QCOM_GPIO1, GPIO_CHIP_PINS);
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &qcom_gpio1_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);

    gpio_bank_init(&p->banks[0], dev, "BANK0", 0, 32, gpio1_update_irq);
    gpio_bank_init(&p->banks[1], dev, "BANK1", 32, 7, gpio1_update_irq);
    gpio_bank_init(&p->banks[2], dev, "BANK4", 67, 32, gpio1_update_irq);
}

static const Property gpio1_properties[] = {
    DEFINE_PROP_ARRAY("reset-pulls", QcomGpio1, reset_pulls_count, reset_pulls, qdev_prop_uint8, uint8_t),
};

static void gpio1_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, gpio1_properties);
    device_class_set_legacy_reset(dc, gpio1_reset);
    dc->realize = gpio1_realize;
}

static const TypeInfo gpio1_types[] = {
    {
        .name = TYPE_QCOM_GPIO1,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomGpio1),
        .instance_init = gpio1_init,
        .class_init = gpio1_class_init,
    },
};

DEFINE_TYPES(gpio1_types)
