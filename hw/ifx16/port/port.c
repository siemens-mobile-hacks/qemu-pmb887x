/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "regs.h"

#define TYPE_PMB7850_PORT "pmb7850-port"
OBJECT_DECLARE_SIMPLE_TYPE(Pmb7850Port, PMB7850_PORT)

#define PORT_COUNT 9
#define PORT_PINS 16
#define PIN_COUNT (PORT_COUNT * PORT_PINS)
#define PIN(port, bit) ((port) * PORT_PINS + (bit))

/* The function 0 is the data register, the inputs of the modules see the pin with every function. */
#define PORT_FUNCTION_DATA 0
#define PORT_FUNCTION_INPUT 1

/* Measured after the boot ROM, which does not write the register: P6.12-P6.14 start with the function 1. */
#define P6ALT0_RESET_VALUE 0x7000

/* Measured: before EINIT the pull-ups do not depend on PADPU. */
#define PULL_UPS_BEFORE_EINIT PORT_PADPU_P3_10

#define PAD_CONTROL_PORT 3

typedef struct PortState {
    uint16_t data;
    uint16_t direction;
    /* The bits 0 and 1 of the function number of every pin. */
    uint16_t function[2];
} PortState;

struct Pmb7850Port {
    Ifx16Module parent_obj;

    PinPad *pads[PIN_COUNT];
    qemu_irq data_outputs[PIN_COUNT];
    qemu_irq open_drain_outputs[PORT_PINS];
    PortState ports[PORT_COUNT];
    uint16_t open_drain;
    uint16_t keypad_inputs;
    uint16_t pull_ups;
    bool is_init_ended;
};

static int port_get_function(const PortState *port, int bit) {
    return extract32(port->function[0], bit, 1) | (extract32(port->function[1], bit, 1) << 1);
}

static bool port_has_pull_up(const Pmb7850Port *p, int pin) {
    uint16_t pull_ups = p->is_init_ended ? p->pull_ups : PULL_UPS_BEFORE_EINIT;

    switch (pin) {
        case PIN(3, 6):
            return (pull_ups & PORT_PADPU_KP6) != 0;
        case PIN(3, 7):
            return (pull_ups & PORT_PADPU_KP7) != 0;
        case PIN(3, 8):
            return (pull_ups & PORT_PADPU_KP8) != 0;
        case PIN(3, 9):
            return (pull_ups & PORT_PADPU_KP9) != 0;
        case PIN(3, 10):
            return (pull_ups & PORT_PADPU_P3_10) != 0;
    }
    return false;
}

static bool port_is_module_input_enabled(const Pmb7850Port *p, int pin) {
    switch (pin) {
        case PIN(3, 6):
            return (p->keypad_inputs & PORT_PADIE_KP6) != 0;
        case PIN(3, 7):
            return (p->keypad_inputs & PORT_PADIE_KP7) != 0;
        case PIN(3, 8):
            return (p->keypad_inputs & PORT_PADIE_KP8) != 0;
        case PIN(3, 9):
            return (p->keypad_inputs & PORT_PADIE_KP9) != 0;
    }
    return true;
}

static void port_update_pin(Pmb7850Port *p, int index, int bit) {
    const PortState *port = &p->ports[index];
    int pin = PIN(index, bit);
    int function = port_get_function(port, bit);
    bool is_module_output = function != PORT_FUNCTION_DATA && pin_pad_has_output(p->pads[pin], function);
    PinPadSelection selection = {
        .input_alt = port_is_module_input_enabled(p, pin) ? PORT_FUNCTION_INPUT : PIN_PAD_NONE,
        .output_alt = function,
        .output_enable = is_module_output || extract32(port->direction, bit, 1),
        .pull = port_has_pull_up(p, pin) ? PIN_PAD_PULL_UP : PIN_PAD_PULL_NONE,
    };

    qemu_set_irq(p->data_outputs[pin], extract32(port->data, bit, 1));
    pin_pad_select(p->pads[pin], &selection);
}

/* Applies the registers of the port to its pins that differ from the previous state. */
static void port_update_pins(Pmb7850Port *p, int index, const PortState *previous) {
    const PortState *port = &p->ports[index];
    uint32_t changed = (port->data ^ previous->data) | (port->direction ^ previous->direction) |
        (port->function[0] ^ previous->function[0]) | (port->function[1] ^ previous->function[1]);

    for (int bit = 0; bit < PORT_PINS; bit++) {
        if (changed & (1 << bit))
            port_update_pin(p, index, bit);
    }
}

static void port_update_all_pins(Pmb7850Port *p, int index) {
    for (int bit = 0; bit < PORT_PINS; bit++)
        port_update_pin(p, index, bit);
}

/* A pin with the direction of an output reads its latch, an input without a level reads as low. */
static uint16_t port_read_pins(Pmb7850Port *p, int index) {
    const PortState *port = &p->ports[index];
    uint16_t levels = port->data & port->direction;

    for (int bit = 0; bit < PORT_PINS; bit++) {
        if (!(port->direction & (1 << bit)) && pin_pad_get_level(p->pads[PIN(index, bit)]) > 0)
            levels |= 1 << bit;
    }
    return levels;
}

static int find_data_port(uint32_t offset) {
    switch (offset) {
        case PORT_P2:
            return 2;
        case PORT_P3:
            return 3;
        case PORT_P4:
            return 4;
        case PORT_P5:
            return 5;
        case PORT_P6:
            return 6;
        case PORT_P7:
            return 7;
        case PORT_P8:
            return 8;
    }
    return -1;
}

static int find_control_port(uint32_t offset) {
    switch (offset) {
        case PORT_DP2:
            return 2;
        case PORT_DP3:
        case PORT_P3ALT0:
        case PORT_P3ALT1:
            return 3;
        case PORT_DP4:
        case PORT_P4ALT0:
        case PORT_P4ALT1:
            return 4;
        case PORT_DP6:
        case PORT_P6ALT0:
        case PORT_P6ALT1:
            return 6;
        case PORT_DP7:
        case PORT_P7ALT0:
        case PORT_P7ALT1:
            return 7;
        case PORT_DP8:
        case PORT_P8ALT0:
        case PORT_P8ALT1:
            return 8;
    }
    return -1;
}

static uint16_t *find_control(PortState *port, uint32_t offset) {
    switch (offset) {
        case PORT_P3ALT0:
        case PORT_P4ALT0:
        case PORT_P6ALT0:
        case PORT_P7ALT0:
        case PORT_P8ALT0:
            return &port->function[0];
        case PORT_P3ALT1:
        case PORT_P4ALT1:
        case PORT_P6ALT1:
        case PORT_P7ALT1:
        case PORT_P8ALT1:
            return &port->function[1];
    }
    return &port->direction;
}

static void port_set_open_drain(Pmb7850Port *p, uint16_t value) {
    p->open_drain = value;
    for (int bit = 0; bit < PORT_PINS; bit++)
        qemu_set_irq(p->open_drain_outputs[bit], extract32(value, bit, 1));
}

static uint32_t port_read(Ifx16Module *module, uint32_t offset) {
    Pmb7850Port *p = PMB7850_PORT(module);

    switch (offset) {
        case PORT_PADIE:
            return p->keypad_inputs;
        case PORT_PADOD:
            return p->open_drain;
        case PORT_PADPU:
            return p->pull_ups;
    }

    int data_port = find_data_port(offset);
    if (data_port >= 0)
        return port_read_pins(p, data_port);

    int control_port = find_control_port(offset);
    return control_port >= 0 ? *find_control(&p->ports[control_port], offset) : 0;
}

static void port_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    Pmb7850Port *p = PMB7850_PORT(module);

    switch (offset) {
        case PORT_PADIE:
            p->keypad_inputs = value;
            port_update_all_pins(p, PAD_CONTROL_PORT);
            return;
        case PORT_PADOD:
            port_set_open_drain(p, value);
            return;
        case PORT_PADPU:
            p->pull_ups = value;
            port_update_all_pins(p, PAD_CONTROL_PORT);
            return;
    }

    int data_port = find_data_port(offset);
    int index = data_port >= 0 ? data_port : find_control_port(offset);

    if (index < 0)
        return;

    PortState *port = &p->ports[index];
    PortState previous = *port;
    if (data_port >= 0) {
        port->data = value;
    } else {
        *find_control(port, offset) = value;
    }
    port_update_pins(p, index, &previous);
}

static void port_update_all(Pmb7850Port *p) {
    for (int index = 0; index < PORT_COUNT; index++)
        port_update_all_pins(p, index);
}

static void port_end_of_init(void *opaque, int _n, int level) {
    Pmb7850Port *p = opaque;

    if (!level)
        return;
    p->is_init_ended = true;
    port_update_all_pins(p, PAD_CONTROL_PORT);
}

static void port_reset_hold(Object *obj, ResetType _type) {
    Pmb7850Port *p = PMB7850_PORT(obj);

    memset(p->ports, 0, sizeof(p->ports));
    p->ports[6].function[0] = P6ALT0_RESET_VALUE;
    p->keypad_inputs = 0;
    p->pull_ups = 0;
    p->is_init_ended = false;
    port_set_open_drain(p, 0);
    port_update_all(p);
}

static int port_post_load(void *opaque, int _version_id) {
    port_update_all(opaque);
    return 0;
}

static void port_realize(DeviceState *dev, Error **_errp) {
    Pmb7850Port *p = PMB7850_PORT(dev);

    for (int pin = 0; pin < PIN_COUNT; pin++) {
        g_autofree char *name = g_strdup_printf("P%d_%d", pin / PORT_PINS, pin % PORT_PINS);

        p->pads[pin] = pin_pad_new(OBJECT(dev), name);
        pin_pad_add_function(p->pads[pin], PORT_FUNCTION_DATA, dev, "DATA", pin, PIN_PAD_OUTPUT, -1, &error_fatal);
    }
}

static void port_init(Object *obj) {
    Pmb7850Port *p = PMB7850_PORT(obj);

    qdev_init_gpio_out_named(DEVICE(obj), p->data_outputs, "DATA", PIN_COUNT);
    qdev_init_gpio_out_named(DEVICE(obj), p->open_drain_outputs, "OPEN_DRAIN", PORT_PINS);
    qdev_init_gpio_in_named(DEVICE(obj), port_end_of_init, "EINIT", 1);
}

static const VMStateDescription vmstate_port_state = {
    .name = "pmb7850-port/port",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(data, PortState),
        VMSTATE_UINT16(direction, PortState),
        VMSTATE_UINT16_ARRAY(function, PortState, 2),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_port = {
    .name = TYPE_PMB7850_PORT,
    .version_id = 3,
    .minimum_version_id = 3,
    .post_load = port_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT_ARRAY(ports, Pmb7850Port, PORT_COUNT, 1, vmstate_port_state, PortState),
        VMSTATE_UINT16(open_drain, Pmb7850Port),
        VMSTATE_UINT16(keypad_inputs, Pmb7850Port),
        VMSTATE_UINT16(pull_ups, Pmb7850Port),
        VMSTATE_BOOL(is_init_ended, Pmb7850Port),
        VMSTATE_END_OF_LIST()
    }
};

static void port_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_port_debug_regs;
    mc->read = port_read;
    mc->write = port_write;
    RESETTABLE_CLASS(oc)->phases.hold = port_reset_hold;
    DEVICE_CLASS(oc)->realize = port_realize;
    DEVICE_CLASS(oc)->vmsd = &vmstate_port;
}

static const TypeInfo port_type = {
    .name = TYPE_PMB7850_PORT,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(Pmb7850Port),
    .instance_init = port_init,
    .class_init = port_class_init,
};

static void port_register_types(void) {
    type_register_static(&port_type);
}

type_init(port_register_types)
