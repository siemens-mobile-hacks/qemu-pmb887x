/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/i2c/i2c.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"
#include "regs.h"

#define TYPE_D0951BA "d0951ba"
OBJECT_DECLARE_SIMPLE_TYPE(D0951BAState, D0951BA)

#define D0951BA_SUPPLY_OHMS 0.1

/* Read back before the first write. */
#define D0951BA_POWER1_RESET \
    (D0951BA_POWER1_MEM | D0951BA_POWER1_VIBRA | D0951BA_POWER1_RAM | D0951BA_POWER1_AUX)

typedef struct D0951BASupply D0951BASupply;

struct D0951BASupply {
    const char *name;
    uint32_t millivolts;
};

static const D0951BASupply d0951ba_supplies[] = {
    [D0951BA_POWER1_USB_SHIFT] = { "SOF_VDD_USB", 3100 },
    [D0951BA_POWER1_MEM_SHIFT] = { "SOF_VDD_MEM", 1800 },
    [D0951BA_POWER1_MMC_SHIFT] = { "SOF_VDD_MMC", 3000 },
    [D0951BA_POWER1_BLUETOOTH_SHIFT] = { "SOF_VDD_BT", 2650 },
    [D0951BA_POWER1_VIBRA_SHIFT] = { "SOF_VDD_IO", 2850 },
    [D0951BA_POWER1_MMI_SHIFT] = { "SOF_VDD_MMI", 15000 },
    [D0951BA_POWER1_RAM_SHIFT] = { "SOF_VDD_SDRAM", 2500 },
    [D0951BA_POWER1_AUX_SHIFT] = { "SOF_VDD_FLASH", 2850 },
};

struct D0951BAState {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    PowerOutput supplies[ARRAY_SIZE(d0951ba_supplies)];

    uint8_t reg;
    bool is_reg_selected;

    uint8_t power1;
    uint8_t power2;
    uint8_t backlight;
    uint8_t keylight;
    uint8_t dimming;
};

static void d0951ba_update_supplies(D0951BAState *s) {
    for (size_t i = 0; i < ARRAY_SIZE(s->supplies); i++)
        power_output_set(&s->supplies[i], s->power1 & BIT(i) ? d0951ba_supplies[i].millivolts : 0);
}

/* Unverified: the register pointer advances after every data byte. */
static uint8_t d0951ba_recv(I2CTarget *target) {
    D0951BAState *s = D0951BA(OBJECT(target));
    uint8_t value;

    switch (s->reg) {
        case D0951BA_POWER1:
            value = s->power1;
            break;
        case D0951BA_POWER2:
            value = s->power2;
            break;
        case D0951BA_BACKLIGHT:
            value = s->backlight;
            break;
        case D0951BA_KEYLIGHT:
            value = s->keylight;
            break;
        case D0951BA_DIMMING:
            value = s->dimming;
            break;
        default:
            value = 0;
            break;
    }
    DEBUG_IO_READ(&s->dbg, s->reg, 1, value);
    s->reg++;
    return value;
}

static void d0951ba_write_reg(D0951BAState *s, uint8_t value) {
    DEBUG_IO_WRITE(&s->dbg, s->reg, 1, value);
    switch (s->reg) {
        case D0951BA_POWER1:
            s->power1 = value;
            d0951ba_update_supplies(s);
            break;
        case D0951BA_POWER2:
            s->power2 = value;
            break;
        case D0951BA_BACKLIGHT:
            s->backlight = value;
            break;
        case D0951BA_KEYLIGHT:
            s->keylight = value;
            break;
        case D0951BA_DIMMING:
            s->dimming = value;
            break;
    }
}

static int d0951ba_send(I2CTarget *target, uint8_t data) {
    D0951BAState *s = D0951BA(OBJECT(target));

    if (!s->is_reg_selected) {
        s->reg = data;
        s->is_reg_selected = true;
        return 0;
    }
    d0951ba_write_reg(s, data);
    s->reg++;
    return 0;
}

static int d0951ba_event(I2CTarget *target, enum i2c_event _event) {
    D0951BA(OBJECT(target))->is_reg_selected = false;
    return 0;
}

static void d0951ba_reset(DeviceState *dev) {
    D0951BAState *s = D0951BA(dev);

    s->reg = 0;
    s->is_reg_selected = false;
    s->power1 = D0951BA_POWER1_RESET;
    s->power2 = 0;
    s->backlight = 0;
    s->keylight = 0;
    s->dimming = 0;
    d0951ba_update_supplies(s);
}

static void d0951ba_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device_regs(&D0951BA(dev)->dbg, dev, &d0951ba_debug_regs);
}

static const Property d0951ba_properties[] = {
    DEFINE_PROP_UINT32("addr", D0951BAState, i2c_address, D0951BA_I2C_ADDR),
};

static void d0951ba_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    D0951BAState *s = D0951BA(obj);

    for (size_t i = 0; i < ARRAY_SIZE(s->supplies); i++)
        power_output_init(&s->supplies[i], dev, d0951ba_supplies[i].name, D0951BA_SUPPLY_OHMS);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "TWI_CLK", "TWI_DATA");
}

static void d0951ba_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *target_class = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, d0951ba_properties);
    dc->realize = d0951ba_realize;
    device_class_set_legacy_reset(dc, d0951ba_reset);
    target_class->event = d0951ba_event;
    target_class->recv = d0951ba_recv;
    target_class->send = d0951ba_send;
}

static const TypeInfo d0951ba_info = {
    .name = TYPE_D0951BA,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(D0951BAState),
    .instance_init = d0951ba_init,
    .class_init = d0951ba_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_I2C_TARGET },
        { NULL },
    },
};

static void d0951ba_register_types(void) {
    type_register_static(&d0951ba_info);
}

type_init(d0951ba_register_types)
