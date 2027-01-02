/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/power/power-pin.h"
#include "hw/ssi/ssi-port.h"
#include "system/debug-channel.h"

#define TYPE_S1D13716 "s1d13716"
OBJECT_DECLARE_SIMPLE_TYPE(S1D13716State, S1D13716)

#define S1D13716_REG_COUNT (UINT16_MAX + 1)

/*
 * 0x40 <REG_L> <REG_H>  select reg
 * 0xC0                  read reg value
 * 0x80 <VALUE>          write reg value
 */
enum {
    S1D13716_CMD_SELECT_REG = 0x40,
    S1D13716_CMD_WRITE_REG = 0x80,
    S1D13716_CMD_READ_REG = 0xC0,
};

struct S1D13716State {
    DeviceState parent_obj;
    SSITargetPort ssi_port;
    DebugChannel dbg;
    SSIBus *bus;
    PowerInput corevdd;
    PowerInput hiovdd;

    uint8_t regs[S1D13716_REG_COUNT];

    uint32_t wcycle;
    uint8_t cmd;
    uint16_t reg;

    bool cs_app;
    bool cs_lcd;
    bool is_command;

    qemu_irq int_out;
    qemu_irq nscs_out;
    qemu_irq srs_out;
    qemu_irq lcdsclk_out;
    qemu_irq sdo_out;
};

static uint32_t s1d13716_transfer(SSITarget *target, uint32_t in) {
    /* WASM PORT FAST PATH (removable): per transferred byte; only S1D13716
     * targets have this transfer, so the checked cast is skipped */
    S1D13716State *s = (S1D13716State *)target;
    uint32_t response = 0;

    if (!power_input_is_on(&s->corevdd) || !power_input_is_on(&s->hiovdd))
        return 0;
    if (!s->cs_app && s->cs_lcd)
        return ssi_transfer(s->bus, in);

    if (s->is_command) {
        s->cmd = in;
        s->wcycle = 0;
        return 0;
    }

    switch (s->cmd) {
        case S1D13716_CMD_SELECT_REG:
            if (s->wcycle == 0) {
                s->reg |= in & 0xFF;
                s->wcycle++;
            } else if (s->wcycle == 1) {
                s->reg |= (in & 0xFF) << BITS_PER_BYTE;
                s->wcycle = 0;
            }
            break;

        case S1D13716_CMD_WRITE_REG:
            s->regs[s->reg] = in;
            DEBUG_LOG(&s->dbg, "write reg %04X = %02X\n", s->reg, in);
            break;

        case S1D13716_CMD_READ_REG:
            response = s->regs[s->reg];
            DEBUG_LOG(&s->dbg, "read reg %04X = %02X\n", s->reg, response);
            break;
    }

    return response;
}

/*
 * WASM PORT FAST PATH (removable): pass-through is the display stream, so the
 * whole block goes to the LCD.  Anything addressed to the chip's own
 * registers goes word by word.
 */
static void s1d13716_transfer_block(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count) {
    S1D13716State *s = (S1D13716State *)target;

    if (!s->cs_app && s->cs_lcd) {
        ssi_transfer_block(s->bus, tx, rx, count);
        return;
    }
    for (size_t i = 0; i < count; i++) {
        uint32_t reply = s1d13716_transfer(target, tx[i]);
        if (rx)
            rx[i] = reply;
    }
}

static void s1d13716_transfer_bytes(SSITarget *target, const uint8_t *tx, size_t count) {
    S1D13716State *s = (S1D13716State *)target;

    if (!s->cs_app && s->cs_lcd) {
        ssi_transfer_bytes(s->bus, tx, count);
        return;
    }
    for (size_t i = 0; i < count; i++)
        s1d13716_transfer(target, tx[i]);
}

static void s1d13716_rs_handler(void *opaque, int _n, int level) {
    S1D13716State *s = S1D13716(opaque);

    s->is_command = level == 0;
    qemu_set_irq(s->srs_out, level);
}

static void s1d13716_ncs_app_handler(void *opaque, int _n, int level) {
    S1D13716(opaque)->cs_app = level == 0;
}

static void s1d13716_ncs_lcd_handler(void *opaque, int _n, int level) {
    S1D13716State *s = S1D13716(opaque);

    s->cs_lcd = level == 0;
    qemu_set_irq(s->nscs_out, level);
}

static void s1d13716_nreset_handler(void *opaque, int _n, int level) {
    S1D13716State *s = S1D13716(opaque);

    if (level != 0)
        return;

    DEBUG_LOG(&s->dbg, "reset!\n");
    s->wcycle = 0;
    s->cmd = 0;
}

/* S1D13715 Hardware Functional Specification, tables 6-1 and 6-2: the same supplies as in the S1D13716 brief. */
static const PowerInputSpec s1d13716_corevdd = {
    .name = "COREVDD",
    .min_mv = 1650,
    .max_mv = 1950,
    .absolute_max_mv = 2500,
};

static const PowerInputSpec s1d13716_hiovdd = {
    .name = "HIOVDD",
    .min_mv = 2750,
    .max_mv = 3250,
    .absolute_max_mv = 4000,
};

static void s1d13716_handle_supply(PowerInput *input) {
    S1D13716State *s = S1D13716(input->dev);

    if (power_input_is_on(input))
        return;
    memset(s->regs, 0, sizeof(s->regs));
    s->reg = 0;
    s->wcycle = 0;
    s->cmd = 0;
}

static void s1d13716_realize(DeviceState *dev, Error **_errp) {
    S1D13716State *s = S1D13716(dev);

    debug_channel_init_device(&s->dbg, dev);
    qdev_init_gpio_in_named(dev, s1d13716_rs_handler, "RS", 1);
    qdev_init_gpio_in_named(dev, s1d13716_ncs_app_handler, "NCS_APP", 1);
    qdev_init_gpio_in_named(dev, s1d13716_ncs_lcd_handler, "NCS_LCD", 1);
    qdev_init_gpio_in_named(dev, s1d13716_nreset_handler, "NRESET", 1);
    qdev_init_gpio_out_named(dev, &s->int_out, "INT", 1);
    qdev_init_gpio_out_named(dev, &s->nscs_out, "NSCS", 1);
    qdev_init_gpio_out_named(dev, &s->srs_out, "SRS", 1);
}

static void s1d13716_unrealize(DeviceState *dev) {
    debug_channel_cleanup(&S1D13716(dev)->dbg);
}

static void s1d13716_init(Object *obj) {
    S1D13716State *s = S1D13716(obj);

    static const char *const lcd_lines[SSI_SERIAL_PINS] = {
        [SSI_SERIAL_PIN_SCLK] = "LCDSCLK",
        [SSI_SERIAL_PIN_MTSR] = "SDO",
    };

    s->bus = ssi_create_bus(DEVICE(obj), "LCD");
    power_input_init(&s->corevdd, DEVICE(obj), &s1d13716_corevdd, s1d13716_handle_supply);
    power_input_init(&s->hiovdd, DEVICE(obj), &s1d13716_hiovdd, s1d13716_handle_supply);
    qdev_init_gpio_out_named(DEVICE(obj), &s->lcdsclk_out, "LCDSCLK", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->sdo_out, "SDO", 1);
    pin_group_add_bus(DEVICE(obj), "LCD", &ssi_serial_pin_protocol, lcd_lines, BUS(s->bus));
    ssi_target_port_init(&s->ssi_port, DEVICE(obj), "SSI", SSI_TARGET(obj));
    ssi_target_port_add_serial_pins(&s->ssi_port, "HSCLK", "HSDI", "HSDO");
}

static void s1d13716_class_init(ObjectClass *klass, const void *_data) {
    SSITargetClass *k = SSI_TARGET_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = s1d13716_realize;
    dc->unrealize = s1d13716_unrealize;
    k->transfer = s1d13716_transfer;
    k->transfer_block = s1d13716_transfer_block;
    k->transfer_bytes = s1d13716_transfer_bytes;
}

static const TypeInfo s1d13716_info = {
    .name = TYPE_S1D13716,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(S1D13716State),
    .instance_init = s1d13716_init,
    .class_init = s1d13716_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_SSI_TARGET },
        { NULL },
    },
};

static void s1d13716_register_types(void) {
    type_register_static(&s1d13716_info);
}
type_init(s1d13716_register_types)
