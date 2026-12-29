/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/audio/audio-router.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
#include "hw/core/irq.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"
#include "regs.h"

#define TYPE_PMB6812 "pmb6812"
OBJECT_DECLARE_SIMPLE_TYPE(PMB6812State, PMB6812)

#define PMB6812_REG_COUNT (UINT8_MAX + 1)
#define PMB6812_IDLE_BYTE 0xFF
#define PMB6812_PEC_POLYNOMIAL 0x07
#define PMB6812_SUPPLY_OHMS 0.1

/* The modes of LRFC, LRF1 and LRF3: on, or on while the input VCXOEN or LRF3EN is high. */
enum {
    PMB6812_RF_OFF,
    PMB6812_RF_VCXO,
    PMB6812_RF_VRF3,
    PMB6812_RF_ON,
};

enum PMB6812Regulator {
    PMB6812_VINT,
    PMB6812_VANA,
    PMB6812_VLBB1,
    PMB6812_VLBB2,
    PMB6812_SW,
    PMB6812_VSIM1,
    PMB6812_VSIM2,
    PMB6812_VMMC,
    PMB6812_VUSB,
    PMB6812_VRF1,
    PMB6812_VRF2,
    PMB6812_VRF3,
    PMB6812_VRFC,
    PMB6812_VRTC,
    PMB6812_REGULATOR_COUNT,
};

static const char *const pmb6812_regulator_names[PMB6812_REGULATOR_COUNT] = {
    [PMB6812_VINT] = "VINT",
    [PMB6812_VANA] = "VANA",
    [PMB6812_VLBB1] = "VLBB1",
    [PMB6812_VLBB2] = "VLBB2",
    [PMB6812_SW] = "SW",
    [PMB6812_VSIM1] = "VSIM1",
    [PMB6812_VSIM2] = "VSIM2",
    [PMB6812_VMMC] = "VMMC",
    [PMB6812_VUSB] = "VUSB",
    [PMB6812_VRF1] = "VRF1",
    [PMB6812_VRF2] = "VRF2",
    [PMB6812_VRF3] = "VRF3",
    [PMB6812_VRFC] = "VRFC",
    [PMB6812_VRTC] = "VRTC",
};

enum {
    PMB6812_WRITE_REG,
    PMB6812_WRITE_VALUE,
    PMB6812_WRITE_PEC,
};

static const int16_t PMB6812_AUDIO_GAIN_MB[] = {
    [PMB6812_AUDCTRL_AUDGAIN_MINUS_6DB >> PMB6812_AUDCTRL_AUDGAIN_SHIFT] = -600,
    [PMB6812_AUDCTRL_AUDGAIN_MINUS_1_2DB >> PMB6812_AUDCTRL_AUDGAIN_SHIFT] = -120,
    [PMB6812_AUDCTRL_AUDGAIN_PLUS_2_7DB >> PMB6812_AUDCTRL_AUDGAIN_SHIFT] = 270,
    [PMB6812_AUDCTRL_AUDGAIN_PLUS_6DB >> PMB6812_AUDCTRL_AUDGAIN_SHIFT] = 600,
};

static const uint8_t PMB6812_RESET_REGS[PMB6812_REG_COUNT] = {
    [PMB6812_PWCTRL1] = 0x17,
    [PMB6812_PWCTRL2] = 0x01,
    [PMB6812_PWCTRL3] = 0x03,
    [PMB6812_USBCTRL] = 0x06,
    [PMB6812_PWCTRL4] = 0x30,
    [PMB6812_PWCTRL5] = 0x3B,
    [PMB6812_PWCTRL6] = 0x03,
    [PMB6812_GEF1] = 0x38,
    [PMB6812_CHST] = 0x42,
};

struct PMB6812State {
    DeviceState parent_obj;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    DebugChannel dbg;
    AudioRouterInput audio_input;
    AudioLineBus *audio_output;
    AudioRouter router;
    PowerOutput supplies[PMB6812_REGULATOR_COUNT];
    bool is_vcxoen_high;
    bool is_lrf3en_high;
    qemu_irq pullup;
    qemu_irq intout;
    PowerInput vbus;
    bool vbh_frozen;
    uint8_t reg;
    uint8_t wcycle;
    uint8_t rcycle;
    uint8_t wr_val;
    uint8_t confirmation;
    uint8_t regs[PMB6812_REG_COUNT];
    bool confirmation_pending;
    bool on_level;
    bool lon_frozen;
};

static void pmb6812_audio_update(PMB6812State *s) {
    uint8_t control = s->regs[PMB6812_AUDCTRL];
    bool enabled = (control & (PMB6812_AUDCTRL_AUDON | PMB6812_AUDCTRL_MUTE)) == PMB6812_AUDCTRL_AUDON;
    uint8_t gain = (control & PMB6812_AUDCTRL_AUDGAIN) >> PMB6812_AUDCTRL_AUDGAIN_SHIFT;

    audio_router_set_route(&s->router, 0, 0, enabled, PMB6812_AUDIO_GAIN_MB[gain]);
    audio_router_update(&s->router);
}

static void pmb6812_update_on_level(PMB6812State *s) {
    if (s->on_level) {
        s->regs[PMB6812_ISF] |= PMB6812_ISF_LON;
    } else {
        s->regs[PMB6812_ISF] &= ~PMB6812_ISF_LON;
    }
}

static void pmb6812_on_handler(void *opaque, int _n, int level) {
    PMB6812State *s = opaque;
    bool on_level = level != 0;

    if (s->on_level == on_level)
        return;

    s->on_level = on_level;
    if (!s->lon_frozen)
        pmb6812_update_on_level(s);
    if ((s->regs[PMB6812_INTCTRL2] & PMB6812_INTCTRL2_EION) != 0)
        s->lon_frozen = true;
}

static void pmb6812_update_vbh(PMB6812State *s) {
    bool enabled = s->regs[PMB6812_INTCTRL2] & PMB6812_INTCTRL2_EIVBH;
    bool high = power_input_is_on(&s->vbus) && (s->regs[PMB6812_USBCTRL] & PMB6812_USBCTRL_COMP2);
    bool previous = s->regs[PMB6812_ISF] & PMB6812_ISF_VBH;
    if (!enabled)
        s->vbh_frozen = false;
    if (!s->vbh_frozen && high != previous) {
        s->regs[PMB6812_ISF] ^= PMB6812_ISF_VBH;
        s->vbh_frozen = enabled;
    }
    bool rising = s->regs[PMB6812_INTCTRL1] & PMB6812_INTCTRL1_INTMD;
    qemu_set_irq(s->intout, s->vbh_frozen == rising);
}

static const PowerInputSpec pmb6812_vbus = {
    .name = "VBUS",
};

static void pmb6812_handle_vbus(PowerInput *input) {
    pmb6812_update_vbh(container_of(input, PMB6812State, vbus));
}

static int pmb6812_event(I2CTarget *target, enum i2c_event event) {
    PMB6812State *s = PMB6812(OBJECT(target));

    switch (event) {
        case I2C_START_SEND:
        case I2C_START_SEND_ASYNC:
            s->wcycle = 0;
            s->confirmation_pending = false;
            break;
        case I2C_START_RECV:
            s->wcycle = 0;
            s->rcycle = 0;
            break;
        case I2C_NACK:
        case I2C_FINISH:
            s->wcycle = 0;
            break;
    }

    return 0;
}

static uint8_t pmb6812_recv(I2CTarget *target) {
    PMB6812State *s = PMB6812(OBJECT(target));
    bool is_confirmation = s->rcycle == 0 && s->confirmation_pending;
    bool is_register = !is_confirmation && s->rcycle == 0 && s->reg >= PMB6812_GEF1 && s->reg <= PMB6812_GEF2;
    uint8_t data = PMB6812_IDLE_BYTE;

    if (is_confirmation) {
        data = s->confirmation;
    } else if (is_register) {
        data = s->regs[s->reg];
    }

    DEBUG_IO_READ(&s->dbg, s->reg, 1, data);
    if (is_confirmation)
        s->confirmation_pending = false;
    if (is_register && s->reg == PMB6812_ISF) {
        s->lon_frozen = false;
        pmb6812_update_on_level(s);
        if (s->vbh_frozen) {
            s->vbh_frozen = false;
            qemu_set_irq(s->intout, !(s->regs[PMB6812_INTCTRL1] & PMB6812_INTCTRL1_INTMD));
            pmb6812_update_vbh(s);
        }
    }
    s->rcycle++;

    return data;
}

static uint8_t pmb6812_pec(uint8_t address_write, uint8_t reg, uint8_t value) {
    const uint8_t bytes[] = { address_write, reg, value };
    uint8_t crc = 0;

    for (size_t i = 0; i < ARRAY_SIZE(bytes); i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < BITS_PER_BYTE; bit++)
            crc = (crc & BIT(7)) ? (crc << 1) ^ PMB6812_PEC_POLYNOMIAL : (crc << 1);
    }

    return crc;
}

static void pmb6812_usb_update(PMB6812State *s) {
    uint8_t control = s->regs[PMB6812_USBCTRL];

    qemu_set_irq(s->pullup, (control & PMB6812_USBCTRL_PULLUP) == PMB6812_USBCTRL_PULLUP_PULLUP);
}

static bool pmb6812_is_rf_regulator_on(const PMB6812State *s, uint8_t mode) {
    switch (mode) {
        case PMB6812_RF_VCXO:
            return s->is_vcxoen_high;
        case PMB6812_RF_VRF3:
            return s->is_lrf3en_high;
        case PMB6812_RF_ON:
            return true;
        default:
            return false;
    }
}

static uint32_t pmb6812_get_voltage(const PMB6812State *s, enum PMB6812Regulator regulator) {
    static const uint16_t sdbb_mv[] = { 1500, 1800, 1860, 1920 };
    static const uint16_t vrf1_mv[] = { 2850, 2700, 2500, 0 };
    uint8_t pwctrl1 = s->regs[PMB6812_PWCTRL1];
    uint8_t pwctrl3 = s->regs[PMB6812_PWCTRL3];
    uint8_t pwctrl4 = s->regs[PMB6812_PWCTRL4];
    uint8_t pwctrl5 = s->regs[PMB6812_PWCTRL5];
    uint8_t pwctrl6 = s->regs[PMB6812_PWCTRL6];
    uint8_t lbbmd = pwctrl1 & PMB6812_PWCTRL1_LBBMD;
    uint32_t lbb_mv = pwctrl1 & PMB6812_PWCTRL1_LBBV_1V65 ? 1650 : 1500;

    if (regulator == PMB6812_VRTC)
        return 2110;
    if (s->regs[PMB6812_RESCTRL] & PMB6812_RESCTRL_ALLOFF)
        return 0;

    switch (regulator) {
        case PMB6812_VINT:
            return 2720;
        case PMB6812_VANA:
            return pwctrl1 & PMB6812_PWCTRL1_LANAMD ? 2650 : 0;
        case PMB6812_VLBB1: {
            bool is_following = lbbmd == PMB6812_PWCTRL1_LBBMD_LBB1_VCXO_LBB2_ON;
            return lbbmd == PMB6812_PWCTRL1_LBBMD_ON || (is_following && s->is_vcxoen_high) ? lbb_mv : 0;
        }
        case PMB6812_VLBB2:
            return lbbmd != PMB6812_PWCTRL1_LBBMD_OFF ? lbb_mv : 0;
        case PMB6812_SW:
            return sdbb_mv[s->regs[PMB6812_PWCTRL2] & PMB6812_PWCTRL2_VSEL];
        case PMB6812_VSIM1:
            if ((pwctrl5 & PMB6812_PWCTRL5_LSIMMD) == PMB6812_PWCTRL5_LSIMMD_OFF)
                return 0;
            return pwctrl5 & PMB6812_PWCTRL5_LSIMV_1V8 ? 1800 : 2850;
        case PMB6812_VSIM2: {
            uint8_t mode = pwctrl5 & PMB6812_PWCTRL5_LSIM2MD;
            if (mode == PMB6812_PWCTRL5_LSIM2MD_OFF || mode == PMB6812_PWCTRL5_LSIM2MD_OFF_ALT)
                return 0;
            return pwctrl5 & PMB6812_PWCTRL5_LSIM2V_1V8 ? 1800 : 2850;
        }
        case PMB6812_VMMC:
            if ((pwctrl6 & PMB6812_PWCTRL6_LMMCMD) == PMB6812_PWCTRL6_LMMCMD_OFF)
                return 0;
            return pwctrl6 & PMB6812_PWCTRL6_LMMCV_1V8 ? 1800 : 2850;
        case PMB6812_VUSB:
            return s->regs[PMB6812_USBCTRL] & PMB6812_USBCTRL_LUSBMD ? 3100 : 0;
        case PMB6812_VRF1: {
            uint8_t mode = (pwctrl4 & PMB6812_PWCTRL4_LRF1MD) >> PMB6812_PWCTRL4_LRF1MD_SHIFT;
            uint8_t voltage = (pwctrl4 & PMB6812_PWCTRL4_LRF1V) >> PMB6812_PWCTRL4_LRF1V_SHIFT;
            return pmb6812_is_rf_regulator_on(s, mode) ? vrf1_mv[voltage] : 0;
        }
        case PMB6812_VRF2: {
            uint8_t mode = pwctrl3 & PMB6812_PWCTRL3_LRF2MD;
            bool is_on = mode == PMB6812_PWCTRL3_LRF2MD_ON ||
                (mode == PMB6812_PWCTRL3_LRF2MD_VCXO && s->is_vcxoen_high);
            uint32_t voltage = pwctrl3 & PMB6812_PWCTRL3_LRF2V_2V7 ? 2700 : 2500;
            return is_on ? voltage : 0;
        }
        case PMB6812_VRF3: {
            uint8_t mode = (pwctrl3 & PMB6812_PWCTRL3_LRF3MD) >> PMB6812_PWCTRL3_LRF3MD_SHIFT;
            uint32_t voltage = pwctrl3 & PMB6812_PWCTRL3_LRF3V_1V8 ? 1800 : 2650;
            return pmb6812_is_rf_regulator_on(s, mode) ? voltage : 0;
        }
        case PMB6812_VRFC: {
            uint8_t mode = (pwctrl4 & PMB6812_PWCTRL4_LRFCMD) >> PMB6812_PWCTRL4_LRFCMD_SHIFT;
            return pmb6812_is_rf_regulator_on(s, mode) ? 1500 : 0;
        }
        default:
            g_assert_not_reached();
    }
}

static void pmb6812_supplies_update(PMB6812State *s) {
    for (size_t i = 0; i < PMB6812_REGULATOR_COUNT; i++) {
        uint32_t millivolts = pmb6812_get_voltage(s, i);

        if (pin_supply_get(s->supplies[i].supply) == millivolts)
            continue;
        DEBUG_LOG(&s->dbg, "supply %s: %u mV\n", pmb6812_regulator_names[i], millivolts);
        power_output_set(&s->supplies[i], millivolts);
    }
}

static void pmb6812_handle_vcxoen(void *opaque, int _n, int level) {
    PMB6812State *s = opaque;

    s->is_vcxoen_high = level != 0;
    pmb6812_supplies_update(s);
}

static void pmb6812_handle_lrf3en(void *opaque, int _n, int level) {
    PMB6812State *s = opaque;

    s->is_lrf3en_high = level != 0;
    pmb6812_supplies_update(s);
}

static void pmb6812_write_reg(PMB6812State *s) {
    DEBUG_IO_WRITE(&s->dbg, s->reg, 1, s->wr_val);
    s->regs[s->reg] = s->wr_val;

    if (s->reg == PMB6812_INTCTRL2) {
        if ((s->wr_val & PMB6812_INTCTRL2_EION) == 0)
            s->lon_frozen = false;
        if (!s->lon_frozen)
            pmb6812_update_on_level(s);
    }
    if (s->reg == PMB6812_USBCTRL)
        pmb6812_usb_update(s);
    if (s->reg == PMB6812_USBCTRL || s->reg == PMB6812_INTCTRL1 || s->reg == PMB6812_INTCTRL2)
        pmb6812_update_vbh(s);
    pmb6812_supplies_update(s);
    if (s->reg == PMB6812_AUDCTRL)
        pmb6812_audio_update(s);
}

static int pmb6812_send(I2CTarget *target, uint8_t data) {
    PMB6812State *s = PMB6812(OBJECT(target));

    switch (s->wcycle++) {
        case PMB6812_WRITE_REG:
            s->reg = data;
            return 0;
        case PMB6812_WRITE_VALUE:
            s->wr_val = data;
            return 0;
        case PMB6812_WRITE_PEC: {
            uint8_t expect = pmb6812_pec(s->i2c_address << 1, s->reg, s->wr_val);
            s->confirmation_pending = true;
            if (data != expect) {
                s->confirmation = ~data;
                DEBUG_GUEST_ERROR(&s->dbg, "bad CRC on write reg=0x%02X val=0x%02X: got 0x%02X expected 0x%02X\n",
                    s->reg, s->wr_val, data, expect);
                return 1;
            }

            s->confirmation = data;
            pmb6812_write_reg(s);
            return 0;
        }
        default:
            /* The device does not support continued writes. */
            return 1;
    }
}

static void pmb6812_reset(DeviceState *dev) {
    PMB6812State *s = PMB6812(dev);

    s->reg = 0;
    s->wcycle = 0;
    s->rcycle = 0;
    s->confirmation = 0;
    s->confirmation_pending = false;
    s->lon_frozen = false;
    memcpy(s->regs, PMB6812_RESET_REGS, sizeof(PMB6812_RESET_REGS));
    pmb6812_update_on_level(s);
    pmb6812_usb_update(s);
    pmb6812_supplies_update(s);
    pmb6812_update_vbh(s);
    audio_router_reset(&s->router);
    pmb6812_audio_update(s);
}

static void pmb6812_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device_regs(&PMB6812(dev)->dbg, dev, &pmb6812_debug_regs);
    pmb6812_reset(dev);
}

static void pmb6812_unrealize(DeviceState *dev) {
    debug_channel_cleanup(&PMB6812(dev)->dbg);
}

static void pmb6812_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    PMB6812State *s = PMB6812(obj);

    power_input_init(&s->vbus, dev, &pmb6812_vbus, pmb6812_handle_vbus);
    qdev_init_gpio_out_named(dev, &s->intout, "INTOUT", 1);
    for (size_t i = 0; i < PMB6812_REGULATOR_COUNT; i++)
        power_output_init(&s->supplies[i], dev, pmb6812_regulator_names[i], PMB6812_SUPPLY_OHMS);
    qdev_init_gpio_in_named(dev, pmb6812_handle_vcxoen, "VCXOEN", 1);
    qdev_init_gpio_in_named(dev, pmb6812_handle_lrf3en, "LRF3EN", 1);
    qdev_init_gpio_out_named(dev, &s->pullup, "PULLUP", 1);
    qdev_init_gpio_in_named(dev, pmb6812_on_handler, "ON", 1);
    s->audio_output = audio_line_bus_init(dev, "OUT");
    audio_line_bus_add_pins(s->audio_output, "AUOP", "AUON");
    audio_router_init(&s->router, &s->audio_output, 1, 1, &s->dbg);
    audio_router_input_init(&s->audio_input, dev, "IN", &s->router, 0);
    audio_line_sink_port_add_pins(&s->audio_input.port, "AUIP", "AUIN");
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "SCL", "SDA");
}

static void pmb6812_finalize(Object *obj) {
    audio_router_cleanup(&PMB6812(obj)->router);
}

static const Property pmb6812_properties[] = {
    DEFINE_PROP_UINT32("addr", PMB6812State, i2c_address, 0),
};

static void pmb6812_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *k = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, pmb6812_properties);
    device_class_set_legacy_reset(dc, pmb6812_reset);
    dc->realize = pmb6812_realize;
    dc->unrealize = pmb6812_unrealize;
    k->event = pmb6812_event;
    k->recv = pmb6812_recv;
    k->send = pmb6812_send;
    audio_router_sink_class_init(AUDIO_LINE_SINK_CLASS(klass));
}

static const TypeInfo pmb6812_info = {
    .name = TYPE_PMB6812,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(PMB6812State),
    .instance_init = pmb6812_init,
    .instance_finalize = pmb6812_finalize,
    .class_init = pmb6812_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_I2C_TARGET },
        { TYPE_AUDIO_LINE_SINK },
        { NULL },
    },
};

static void pmb6812_register_types(void) {
    type_register_static(&pmb6812_info);
}
type_init(pmb6812_register_types)
