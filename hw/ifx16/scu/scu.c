/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/module.h"
#include "regs.h"

#define TYPE_C166_SCU "c166-scu"
OBJECT_DECLARE_SIMPLE_TYPE(C166Scu, C166_SCU)

#define SCU_EXT_COUNT 8
#define SCU_EXT_FIELD_BITS 2

#define SCU_COMMAND0 0xAAAA
#define SCU_COMMAND1 0x5554
#define SCU_COMMAND_PASSWORD 0x9600
#define SCU_COMMAND_UNLOCK 0x8E00

/* A reset sequence of 4096 TCL. */
#define SCU_RSTCON_POWER_ON 0x0002

typedef struct ScuPin {
    C166Scu *scu;
    int n;
} ScuPin;

struct C166Scu {
    Ifx16Module parent_obj;

    qemu_irq irqs[SCU_EXT_COUNT];
    qemu_irq reset_request;
    ScuPin pins[SCU_EXT_COUNT];

    /* The levels of the inputs, one bit per interrupt. The input A is a pin, the input B another module. */
    uint8_t input_a;
    uint8_t input_b;
    uint8_t selected;

    uint16_t security;
    uint16_t exicon;
    uint16_t exisel;
    uint16_t syscon1;
    uint16_t rstcon;
};

/* External interrupts */

static bool scu_get_source(const C166Scu *p, int n) {
    bool a = extract32(p->input_a, n, 1);
    bool b = extract32(p->input_b, n, 1);

    switch (extract32(p->exisel, n * SCU_EXT_FIELD_BITS, SCU_EXT_FIELD_BITS)) {
        case SCU_EXISEL_EXI0SS_B:
            return b;
        case SCU_EXISEL_EXI0SS_A_OR_B:
            return a || b;
        case SCU_EXISEL_EXI0SS_A_AND_B:
            return a && b;
        default:
            return a;
    }
}

static void scu_update_source(C166Scu *p, int n) {
    bool was_active = extract32(p->selected, n, 1);
    bool is_active = scu_get_source(p, n);
    if (is_active == was_active)
        return;

    p->selected = deposit32(p->selected, n, 1, is_active);

    uint32_t edge_mode = extract32(p->exicon, n * SCU_EXT_FIELD_BITS, SCU_EXT_FIELD_BITS);
    uint32_t edge = is_active ? SCU_EXICON_EXI4ES_RISING_EDGE : SCU_EXICON_EXI4ES_FALLING_EDGE;
    if (edge_mode & (edge >> SCU_EXICON_EXI4ES_SHIFT))
        qemu_irq_pulse(p->irqs[n]);
}

static void scu_handle_input_a(void *opaque, int _n, int level) {
    ScuPin *pin = opaque;
    C166Scu *p = pin->scu;

    p->input_a = deposit32(p->input_a, pin->n, 1, !!level);
    scu_update_source(p, pin->n);
}

static void scu_handle_input_b(void *opaque, int n, int level) {
    C166Scu *p = opaque;

    p->input_b = deposit32(p->input_b, n, 1, !!level);
    scu_update_source(p, n);
}

/* Register protection */

static void scu_set_security_state(C166Scu *p, uint16_t state) {
    p->security = (p->security & ~SCU_SCUSLS_STATE) | state;
}

static bool scu_is_unlocked(const C166Scu *p) {
    switch (p->security & SCU_SCUSLS_SL) {
        case SCU_SCUSLS_SL_UNPROTECTED:
            return true;
        case SCU_SCUSLS_SL_LOW_PROTECTED:
            return (p->security & SCU_SCUSLS_STATE) == SCU_SCUSLS_STATE_UNLOCKED;
        default:
            return false;
    }
}

static void scu_execute_security_command(C166Scu *p, uint16_t command) {
    uint16_t state = p->security & SCU_SCUSLS_STATE;
    uint16_t inverse_password = ~p->security & SCU_SCUSLS_PASSWORD;
    bool is_low_protected = (p->security & SCU_SCUSLS_SL) == SCU_SCUSLS_SL_LOW_PROTECTED;

    scu_set_security_state(p, SCU_SCUSLS_STATE_WAIT_COMMAND0);
    switch (state) {
        case SCU_SCUSLS_STATE_WAIT_COMMAND0:
            if (command == SCU_COMMAND0) {
                scu_set_security_state(p, SCU_SCUSLS_STATE_WAIT_COMMAND1);
            } else if (is_low_protected && command == (SCU_COMMAND_UNLOCK | inverse_password)) {
                scu_set_security_state(p, SCU_SCUSLS_STATE_UNLOCKED);
            }
            break;
        case SCU_SCUSLS_STATE_WAIT_COMMAND1:
            if (command == SCU_COMMAND1)
                scu_set_security_state(p, SCU_SCUSLS_STATE_WAIT_COMMAND2);
            break;
        case SCU_SCUSLS_STATE_WAIT_COMMAND2:
            if (command == (SCU_COMMAND_PASSWORD | inverse_password))
                scu_set_security_state(p, SCU_SCUSLS_STATE_WAIT_COMMAND3);
            break;
        case SCU_SCUSLS_STATE_WAIT_COMMAND3:
            p->security = command & (SCU_SCUSLS_SL | SCU_SCUSLS_PASSWORD);
            break;
    }
}

static void scu_end_of_init(void *opaque, int _n, int level) {
    C166Scu *p = opaque;

    if (level)
        p->security = (p->security & SCU_SCUSLS_PASSWORD) | SCU_SCUSLS_SL_WRITE_PROTECTED;
}

/* Registers */

static uint32_t scu_read(Ifx16Module *module, uint32_t offset) {
    C166Scu *p = C166_SCU(module);

    switch (offset) {
        case SCU_SCUSLS:
            return p->security;
        case SCU_EXICON:
            return p->exicon;
        case SCU_EXISEL:
            return p->exisel;
        case SCU_SYSCON1:
            return p->syscon1;
        case SCU_RSTCON:
            return p->rstcon;
    }
    return 0;
}

static void scu_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Scu *p = C166_SCU(module);

    if (offset == SCU_SCUSLC) {
        scu_execute_security_command(p, value);
        return;
    }

    /* A write of any other register ends the command sequence. */
    bool is_unlocked = scu_is_unlocked(p);
    scu_set_security_state(p, SCU_SCUSLS_STATE_WAIT_COMMAND0);
    switch (offset) {
        case SCU_EXICON:
            p->exicon = value;
            break;
        case SCU_EXISEL:
            p->exisel = value;
            for (int i = 0; i < SCU_EXT_COUNT; i++)
                scu_update_source(p, i);
            break;
        case SCU_SYSCON1:
            if (is_unlocked)
                p->syscon1 = value;
            break;
        case SCU_RSTCON:
            if (is_unlocked)
                p->rstcon = value;
            break;
    }
}

static void scu_handle_reset_pin(void *opaque, int _n, int level) {
    C166Scu *p = opaque;

    qemu_set_irq(p->reset_request, level);
}

static void scu_reset_hold(Object *obj, ResetType _type) {
    C166Scu *p = C166_SCU(obj);

    p->security = 0;
    p->exicon = 0;
    p->exisel = 0;
    p->syscon1 = 0;
    p->rstcon = SCU_RSTCON_POWER_ON;
    p->selected = p->input_a;
}

static void scu_init(Object *obj) {
    C166Scu *p = C166_SCU(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_out_named(dev, p->irqs, "irq", SCU_EXT_COUNT);
    for (int i = 0; i < SCU_EXT_COUNT; i++) {
        g_autofree char *name = g_strdup_printf("EXA%d", i);

        p->pins[i] = (ScuPin) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, scu_handle_input_a, &p->pins[i], name, 1);
    }
    qdev_init_gpio_in_named(dev, scu_handle_input_b, "EXB", SCU_EXT_COUNT);
    qdev_init_gpio_in_named(dev, scu_end_of_init, "EINIT", 1);
    qdev_init_gpio_in_named(dev, scu_handle_reset_pin, "RESET", 1);
    qdev_init_gpio_out_named(dev, &p->reset_request, "RESET_REQUEST", 1);
}

static const VMStateDescription vmstate_scu = {
    .name = TYPE_C166_SCU,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT8(input_a, C166Scu),
        VMSTATE_UINT8(input_b, C166Scu),
        VMSTATE_UINT8(selected, C166Scu),
        VMSTATE_UINT16(security, C166Scu),
        VMSTATE_UINT16(exicon, C166Scu),
        VMSTATE_UINT16(exisel, C166Scu),
        VMSTATE_UINT16(syscon1, C166Scu),
        VMSTATE_UINT16(rstcon, C166Scu),
        VMSTATE_END_OF_LIST()
    }
};

static void scu_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_scu_debug_regs;
    mc->read = scu_read;
    mc->write = scu_write;
    RESETTABLE_CLASS(oc)->phases.hold = scu_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_scu;
}

static const TypeInfo scu_type = {
    .name = TYPE_C166_SCU,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Scu),
    .instance_init = scu_init,
    .class_init = scu_class_init,
};

static void scu_register_types(void) {
    type_register_static(&scu_type);
}

type_init(scu_register_types)
