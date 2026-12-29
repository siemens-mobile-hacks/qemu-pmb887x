/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/power/power-pin.h"
#include "qapi/error.h"

#define TYPE_POWER_SWITCH "power-switch"
#define TYPE_LDO "ldo"
OBJECT_DECLARE_SIMPLE_TYPE(PowerSwitch, POWER_SWITCH)

#define POWER_SWITCH_OHMS 0.1

struct PowerSwitch {
    DeviceState parent_obj;
    PinSupply *vin;
    PowerOutput vout;
    uint32_t voltage;
    uint32_t voltage_high;
    bool is_active_low;
    bool en;
    bool vsel;
};

static void power_switch_update(PowerSwitch *s) {
    uint32_t millivolts = pin_supply_get(s->vin);
    if (s->voltage)
        millivolts = MIN(millivolts, s->vsel && s->voltage_high ? s->voltage_high : s->voltage);
    power_output_set(&s->vout, s->en != s->is_active_low ? millivolts : 0);
}

static void power_switch_handle_vin(void *opaque, uint32_t _millivolts) {
    power_switch_update(opaque);
}

static void power_switch_handle_en(void *opaque, int _n, int level) {
    PowerSwitch *s = opaque;
    s->en = level != 0;
    power_switch_update(s);
}

static void ldo_handle_vsel(void *opaque, int _n, int level) {
    PowerSwitch *s = opaque;
    s->vsel = level != 0;
    power_switch_update(s);
}

static void ldo_init(Object *obj) {
    qdev_init_gpio_in_named(DEVICE(obj), ldo_handle_vsel, "VSEL", 1);
}

static void power_switch_init(Object *obj) {
    PowerSwitch *s = POWER_SWITCH(obj);
    s->vin = pin_supply_new_sink(DEVICE(obj), "VIN", power_switch_handle_vin, s);
    power_output_init(&s->vout, DEVICE(obj), "VOUT", POWER_SWITCH_OHMS);
    qdev_init_gpio_in_named(DEVICE(obj), power_switch_handle_en, "EN", 1);
}

static void ldo_realize(DeviceState *dev, Error **errp) {
    if (!POWER_SWITCH(dev)->voltage)
        error_setg(errp, "An LDO needs its output voltage in millivolts");
}

static const Property power_switch_properties[] = {
    DEFINE_PROP_BOOL("active-low", PowerSwitch, is_active_low, false),
};

static const Property ldo_properties[] = {
    DEFINE_PROP_UINT32("voltage", PowerSwitch, voltage, 0),
    DEFINE_PROP_UINT32("voltage-high", PowerSwitch, voltage_high, 0),
};

static void power_switch_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), power_switch_properties);
}

static void ldo_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->realize = ldo_realize;
    device_class_set_props(dc, ldo_properties);
}

static const TypeInfo regulator_types[] = {
    {
        .name = TYPE_POWER_SWITCH,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(PowerSwitch),
        .instance_init = power_switch_init,
        .class_init = power_switch_class_init,
    },
    {
        .name = TYPE_LDO,
        .parent = TYPE_POWER_SWITCH,
        .instance_init = ldo_init,
        .class_init = ldo_class_init,
    },
};

DEFINE_TYPES(regulator_types)
