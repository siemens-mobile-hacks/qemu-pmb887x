/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_PINMUX_H
#define HW_CORE_PINMUX_H

#include "hw/core/qdev.h"
#include "qemu/notify.h"

/*
 * A pin pad is a package ball whose GPIO line "PAD" connects to a pin net.
 * The SoC registers the functions of the pad under alternate numbers it
 * chooses, then selects one input and one output function at run time.
 * The selected output function drives the pad while the output is enabled;
 * otherwise the pad applies its pull resistor. An output function is low
 * until its device sets the line, and an enabled alternate without a
 * function drives the pad low. The net level reaches the selected input
 * function, and every other input function sees its own idle level.
 * Functions see nothing before the first pin_pad_select(); each selection
 * sends every input function its level again.
 */

#define TYPE_PIN_PAD "pin-pad"
OBJECT_DECLARE_SIMPLE_TYPE(PinPad, PIN_PAD)

/*
 * A device whose output line carries a waveform described on a bus, without
 * an event per edge, reports the line level at a virtual time. A pad driven
 * by such a line reads that level instead of the net level. The same holds
 * for a pad that is not driven and whose selected input line receives such a
 * waveform.
 */
#define TYPE_PIN_LEVEL_SOURCE "pin-level-source"

typedef struct PinLevelSource PinLevelSource;
typedef struct PinLevelSourceClass PinLevelSourceClass;

DECLARE_CLASS_CHECKERS(PinLevelSourceClass, PIN_LEVEL_SOURCE, TYPE_PIN_LEVEL_SOURCE)
#define PIN_LEVEL_SOURCE(obj) INTERFACE_CHECK(PinLevelSource, (obj), TYPE_PIN_LEVEL_SOURCE)

struct PinLevelSourceClass {
    InterfaceClass parent_class;
    /* Returns -1 when @line[@n] is an ordinary output. */
    int (*get_level)(PinLevelSource *source, const char *line, int n, int64_t now_ns);
    /* Optional. Returns -1 when no waveform reaches the input @line[@n]. */
    int (*get_input_level)(PinLevelSource *source, const char *line, int n, int64_t now_ns);
};

#define PIN_PAD_LINE "PAD"
#define PIN_PAD_NONE (-1)

enum PinPadPull {
    PIN_PAD_PULL_NONE,
    PIN_PAD_PULL_UP,
    PIN_PAD_PULL_DOWN,
};

#define PIN_PAD_INPUT (1u << 0)
#define PIN_PAD_OUTPUT (1u << 1)

typedef struct PinPadSelection PinPadSelection;

struct PinPadSelection {
    int input_alt;
    int output_alt;
    bool output_enable;
    enum PinPadPull pull;
};

/**
 * pin_pad_new: create a realized pad called @name as a child of @owner.
 */
PinPad *pin_pad_new(Object *owner, const char *name);

/**
 * pin_pad_add_function: connect GPIO line @line[@n] of @dev as function @alt.
 *
 * @directions is PIN_PAD_INPUT, PIN_PAD_OUTPUT or both, and the line must
 * exist in each of them. An output may also be the clock output @line of
 * @dev (with @n 0), instead of the GPIO line or in addition to it: the pad's
 * own clock output PIN_PAD_LINE then follows it while the function drives the
 * pad, and is off otherwise. The input sees @idle_level while the function is
 * not selected, or nothing when @idle_level is negative.
 */
bool pin_pad_add_function(
    PinPad *pad,
    int alt,
    DeviceState *dev,
    const char *line,
    int n,
    unsigned directions,
    int idle_level,
    Error **errp
);

/**
 * pin_pad_select: apply a new input and output selection to @pad.
 *
 * The pad drives its net again even when its level did not change, so a
 * selection made before the net was wired reaches the net at the next one.
 */
void pin_pad_select(PinPad *pad, const PinPadSelection *selection);

/* Whether the function @alt drives the pad when it is selected. */
bool pin_pad_has_output(PinPad *pad, int alt);

/**
 * pin_pad_get_level: the level at @pad, -1 while undefined.
 *
 * While a pin level source drives the pad or receives its input, the level is
 * the one it reports for the current virtual time; otherwise it is the level
 * of the net.
 */
int pin_pad_get_level(PinPad *pad);

const PinPadSelection *pin_pad_get_selection(PinPad *pad);

typedef void PinPadFunctionFunc(PinPad *pad, int alt, DeviceState *dev, const char *line, int n, void *opaque);

/**
 * pin_pad_foreach_function: call @func for every function of @pad.
 */
void pin_pad_foreach_function(PinPad *pad, PinPadFunctionFunc *func, void *opaque);

/**
 * pin_pad_add_notifier: call @notifier with @pad after every selection.
 */
void pin_pad_add_notifier(PinPad *pad, Notifier *notifier);

#endif
