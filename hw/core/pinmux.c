/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/split-irq.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qemu/timer.h"

typedef struct PinPadFunction PinPadFunction;

struct PinPadFunction {
    int alt;
    DeviceState *dev;
    char *line;
    int n;
    qemu_irq input;
    int idle_level;
    bool has_output;
    uint8_t output_level;
    Clock *clock;
    PinLevelSource *level_source;
};

struct PinPad {
    DeviceState parent_obj;
    char *name;
    qemu_irq pad;
    PinNet *net;
    Clock *clock;
    GArray *functions;
    GPtrArray *outputs;
    PinPadSelection selection;
    NotifierList notifiers;
    int net_level;
    int driven_level;
};

static void pin_pad_function_clear(gpointer data) {
    PinPadFunction *function = data;

    g_free(function->line);
}

static PinPadFunction *pin_pad_find_output(PinPad *pad, int alt) {
    for (guint i = 0; i < pad->functions->len; i++) {
        PinPadFunction *function = &g_array_index(pad->functions, PinPadFunction, i);

        if (function->has_output && function->alt == alt)
            return function;
    }
    return NULL;
}

static PinPadFunction *pin_pad_find_input(PinPad *pad, int alt) {
    for (guint i = 0; i < pad->functions->len; i++) {
        PinPadFunction *function = &g_array_index(pad->functions, PinPadFunction, i);

        if (function->input && function->alt == alt)
            return function;
    }
    return NULL;
}

static int pin_pad_get_pull_level(PinPad *pad) {
    switch (pad->selection.pull) {
        case PIN_PAD_PULL_UP:
            return PIN_NET_WEAK_HIGH;
        case PIN_PAD_PULL_DOWN:
            return PIN_NET_WEAK_LOW;
        case PIN_PAD_PULL_NONE:
            return PIN_NET_RELEASED;
    }
    g_assert_not_reached();
}

static int pin_pad_get_drive_level(PinPad *pad) {
    if (!pad->selection.output_enable || pad->selection.output_alt == PIN_PAD_NONE)
        return pin_pad_get_pull_level(pad);

    PinPadFunction *output = pin_pad_find_output(pad, pad->selection.output_alt);
    if (!output)
        return PIN_NET_LOW;
    if (output->output_level == PIN_NET_RELEASED)
        return pin_pad_get_pull_level(pad);
    return output->output_level;
}

static PinPadFunction *pin_pad_get_driving_output(PinPad *pad) {
    if (!pad->selection.output_enable)
        return NULL;
    return pin_pad_find_output(pad, pad->selection.output_alt);
}

static void pin_pad_update_clock(PinPad *pad) {
    PinPadFunction *output = pin_pad_get_driving_output(pad);
    bool driving = output && output->clock;

    clock_update(pad->clock, driving ? clock_get(output->clock) : 0);
}

static void pin_pad_handle_function_clock(void *opaque, ClockEvent _event) {
    pin_pad_update_clock(opaque);
}

static void pin_pad_update_drive(PinPad *pad, bool force) {
    int level = pin_pad_get_drive_level(pad);

    if (level == pad->driven_level && !force)
        return;
    pad->driven_level = level;
    qemu_set_irq(pad->pad, level);
}

static void pin_pad_send_input(PinPad *pad, PinPadFunction *function) {
    if (!function->input)
        return;
    if (function->alt == pad->selection.input_alt) {
        if (pad->net_level >= 0)
            qemu_set_irq(function->input, pad->net_level);
    } else if (function->idle_level >= 0) {
        qemu_set_irq(function->input, function->idle_level);
    }
}

static void pin_pad_handle_net(void *opaque, int _n, int level) {
    PinPad *pad = opaque;

    pad->net_level = level;
    for (guint i = 0; i < pad->functions->len; i++) {
        PinPadFunction *function = &g_array_index(pad->functions, PinPadFunction, i);

        if (function->input && function->alt == pad->selection.input_alt)
            qemu_set_irq(function->input, level);
    }
}

static void pin_pad_handle_output(void *opaque, int n, int level) {
    PinPad *pad = opaque;

    assert(level >= PIN_NET_LOW && level <= PIN_NET_RELEASED);
    g_array_index(pad->functions, PinPadFunction, n).output_level = level;
    pin_pad_update_drive(pad, false);
}

bool pin_pad_add_function(
    PinPad *pad,
    int alt,
    DeviceState *dev,
    const char *line,
    int n,
    unsigned directions,
    int idle_level,
    Error **errp
) {
    bool has_input = directions & PIN_PAD_INPUT;
    bool has_output = directions & PIN_PAD_OUTPUT;
    PinPadFunction function = {
        .alt = alt,
        .dev = dev,
        .n = n,
        .idle_level = idle_level,
        .has_output = has_output,
        .output_level = PIN_NET_LOW,
    };

    if (has_input && !qdev_has_gpio_in_named(dev, line, n)) {
        error_setg(errp, "Device '%s' has no input GPIO line '%s[%d]' for pad '%s'",
            object_get_typename(OBJECT(dev)), line, n, pad->name);
        return false;
    }
    bool has_gpio_output = has_output && qdev_has_gpio_out_named(dev, line, n);
    bool is_clock_output = false;
    Clock *clock = has_output && n == 0 ? qdev_find_clock(dev, line, &is_clock_output) : NULL;

    if (has_output && !has_gpio_output && !is_clock_output) {
        error_setg(errp, "Device '%s' has no output GPIO line or clock '%s[%d]' for pad '%s'",
            object_get_typename(OBJECT(dev)), line, n, pad->name);
        return false;
    }
    if (is_clock_output) {
        function.clock = clock_new(OBJECT(pad), "function-clock[*]");
        clock_set_source(function.clock, clock);
        clock_set_callback(function.clock, pin_pad_handle_function_clock, pad, ClockUpdate);
    }
    if (has_input)
        function.input = qdev_get_gpio_in_named(dev, line, n);
    if (object_dynamic_cast(OBJECT(dev), TYPE_PIN_LEVEL_SOURCE))
        function.level_source = PIN_LEVEL_SOURCE(dev);
    function.line = g_strdup(line);
    g_array_append_val(pad->functions, function);
    if (has_gpio_output) {
        qemu_irq output = qemu_allocate_irq(pin_pad_handle_output, pad, pad->functions->len - 1);

        g_ptr_array_add(pad->outputs, output);
        split_irq_connect_gpio_out(dev, line, n, output);
    }
    return true;
}

bool pin_pad_has_output(PinPad *pad, int alt) {
    return pin_pad_find_output(pad, alt) != NULL;
}

void pin_pad_select(PinPad *pad, const PinPadSelection *selection) {
    pad->selection = *selection;
    pin_pad_update_drive(pad, true);
    pin_pad_update_clock(pad);
    for (guint i = 0; i < pad->functions->len; i++)
        pin_pad_send_input(pad, &g_array_index(pad->functions, PinPadFunction, i));
    notifier_list_notify(&pad->notifiers, pad);
}

const PinPadSelection *pin_pad_get_selection(PinPad *pad) {
    return &pad->selection;
}

void pin_pad_foreach_function(PinPad *pad, PinPadFunctionFunc *func, void *opaque) {
    for (guint i = 0; i < pad->functions->len; i++) {
        PinPadFunction *function = &g_array_index(pad->functions, PinPadFunction, i);

        func(pad, function->alt, function->dev, function->line, function->n, opaque);
    }
}

void pin_pad_add_notifier(PinPad *pad, Notifier *notifier) {
    notifier_list_add(&pad->notifiers, notifier);
}

static int pin_pad_get_waveform_level(PinPad *pad) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    PinPadFunction *output = pin_pad_get_driving_output(pad);

    if (output && output->level_source) {
        PinLevelSourceClass *klass = PIN_LEVEL_SOURCE_GET_CLASS(output->level_source);

        return klass->get_level(output->level_source, output->line, output->n, now_ns);
    }

    if (pad->selection.output_enable)
        return -1;

    PinPadFunction *input = pin_pad_find_input(pad, pad->selection.input_alt);
    if (input && input->level_source) {
        PinLevelSourceClass *klass = PIN_LEVEL_SOURCE_GET_CLASS(input->level_source);
        int level = klass->get_input_level ?
            klass->get_input_level(input->level_source, input->line, input->n, now_ns) : -1;

        if (level >= 0)
            return level;
    }
    return pad->net ? pin_net_get_waveform_level(pad->net, now_ns) : -1;
}

int pin_pad_get_level(PinPad *pad) {
    int level = pin_pad_get_waveform_level(pad);

    return level >= 0 ? level : pad->net_level;
}

bool pin_pad_attach(PinPad *pad, PinNet *net, Error **errp) {
    if (!pin_net_attach(net, DEVICE(pad), PIN_PAD_LINE, 0, errp))
        return false;
    pad->net = net;
    return true;
}

PinPad *pin_pad_new(Object *owner, const char *name) {
    DeviceState *dev = qdev_new(TYPE_PIN_PAD);
    PinPad *pad = PIN_PAD(dev);

    pad->name = g_strdup(name);
    object_property_add_child(owner, name, OBJECT(dev));
    qdev_realize_and_unref(dev, NULL, &error_abort);
    return pad;
}

static void pin_pad_init(Object *obj) {
    PinPad *pad = PIN_PAD(obj);
    DeviceState *dev = DEVICE(obj);

    pad->functions = g_array_new(false, true, sizeof(PinPadFunction));
    g_array_set_clear_func(pad->functions, pin_pad_function_clear);
    pad->outputs = g_ptr_array_new_with_free_func((GDestroyNotify) qemu_free_irq);
    notifier_list_init(&pad->notifiers);
    pad->selection = (PinPadSelection) {
        .input_alt = PIN_PAD_NONE,
        .output_alt = PIN_PAD_NONE,
        .pull = PIN_PAD_PULL_NONE,
    };
    pad->net_level = -1;
    pad->driven_level = -1;
    qdev_init_gpio_out_named(dev, &pad->pad, PIN_PAD_LINE, 1);
    pad->clock = qdev_init_clock_out(dev, PIN_PAD_LINE);
    qdev_init_gpio_in_named(dev, pin_pad_handle_net, PIN_PAD_LINE, 1);
}

static void pin_pad_finalize(Object *obj) {
    PinPad *pad = PIN_PAD(obj);

    g_ptr_array_free(pad->outputs, true);
    g_array_free(pad->functions, true);
    g_free(pad->name);
}

static const TypeInfo pin_pad_types[] = {
    {
        .name = TYPE_PIN_PAD,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(PinPad),
        .instance_init = pin_pad_init,
        .instance_finalize = pin_pad_finalize,
    },
};

DEFINE_TYPES(pin_pad_types)
