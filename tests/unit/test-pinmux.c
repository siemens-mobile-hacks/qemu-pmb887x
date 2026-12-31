/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_TEST_MODULE "pinmux-test-module"
OBJECT_DECLARE_SIMPLE_TYPE(TestModule, TEST_MODULE)

#define TEST_LINES 3

struct TestModule {
    DeviceState parent_obj;
    qemu_irq out[TEST_LINES];
    int in[TEST_LINES];
    unsigned in_events[TEST_LINES];
    Clock *clock_out;
    qemu_irq level_and_clock_line;
    Clock *level_and_clock;
    Clock *clock_in;
};

static void test_module_handle_in(void *opaque, int n, int level) {
    TestModule *module = opaque;

    module->in[n] = level;
    module->in_events[n]++;
}

static void test_module_init(Object *obj) {
    TestModule *module = TEST_MODULE(obj);

    qdev_init_gpio_out_named(DEVICE(obj), module->out, "OUT", TEST_LINES);
    qdev_init_gpio_in_named(DEVICE(obj), test_module_handle_in, "IN", TEST_LINES);
    for (int i = 0; i < TEST_LINES; i++)
        module->in[i] = -1;
    module->clock_out = qdev_init_clock_out(DEVICE(obj), "CLKOUT");
    qdev_init_gpio_out_named(DEVICE(obj), &module->level_and_clock_line, "LEVEL_AND_CLOCK", 1);
    module->level_and_clock = qdev_init_clock_out(DEVICE(obj), "LEVEL_AND_CLOCK");
    module->clock_in = qdev_init_clock_in(DEVICE(obj), "CLKIN", NULL, NULL, 0);
}

static const TypeInfo test_module_info = {
    .name = TYPE_TEST_MODULE,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(TestModule),
    .instance_init = test_module_init,
};

#define TYPE_TEST_WAVEFORM "pinmux-test-waveform"
OBJECT_DECLARE_SIMPLE_TYPE(TestWaveform, TEST_WAVEFORM)

struct TestWaveform {
    DeviceState parent_obj;
    qemu_irq out;
    int level;
};

static int test_waveform_get_level(PinLevelSource *source, const char *line, int n, int64_t _now_ns) {
    return strcmp(line, "WAVE") == 0 && n == 0 ? TEST_WAVEFORM(source)->level : -1;
}

static void test_waveform_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &TEST_WAVEFORM(obj)->out, "WAVE", 1);
}

static void test_waveform_class_init(ObjectClass *klass, const void *_data) {
    PIN_LEVEL_SOURCE_CLASS(klass)->get_level = test_waveform_get_level;
}

static const TypeInfo test_waveform_info = {
    .name = TYPE_TEST_WAVEFORM,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(TestWaveform),
    .instance_init = test_waveform_init,
    .class_init = test_waveform_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_PIN_LEVEL_SOURCE },
        { NULL },
    },
};

enum TestAlt {
    ALT_UART = 0,
    ALT_EXTI = 3,
    ALT_TIMER = 4,
    ALT_CLOCK = 5,
    ALT_WAVEFORM = 6,
    ALT_LEVEL_AND_CLOCK = 7,
};

typedef struct TestChip TestChip;

struct TestChip {
    Object *owner;
    PinNetList *nets;
    PinNet *net;
    PinPad *pad;
    TestModule *soc;
    TestModule *peer;
};

static TestModule *test_module_new(void) {
    DeviceState *dev = qdev_new(TYPE_TEST_MODULE);

    qdev_realize(dev, NULL, &error_abort);
    return TEST_MODULE(dev);
}

/*
 * One pad with three functions: a UART output and input (ALT_UART), an
 * external interrupt input that idles high (ALT_EXTI) and a timer output
 * (ALT_TIMER), plus a clock output (ALT_CLOCK). The peer device sees the pad
 * net on its input 0 and its clock input, and can drive it through its
 * output 0.
 */
static void test_chip_init(TestChip *chip, bool peer_drives) {
    chip->owner = object_property_add_new_container(object_get_root(), "chip");
    chip->nets = pin_net_list_new(chip->owner, "nets");
    chip->soc = test_module_new();
    chip->peer = test_module_new();
    chip->pad = pin_pad_new(chip->owner, "USART0_RXD");
    pin_pad_add_function(chip->pad, ALT_UART, DEVICE(chip->soc), "OUT", 0, PIN_PAD_OUTPUT, -1, &error_abort);
    pin_pad_add_function(chip->pad, ALT_UART, DEVICE(chip->soc), "IN", 0, PIN_PAD_INPUT, 1, &error_abort);
    pin_pad_add_function(chip->pad, ALT_EXTI, DEVICE(chip->soc), "IN", 1, PIN_PAD_INPUT, 1, &error_abort);
    pin_pad_add_function(chip->pad, ALT_TIMER, DEVICE(chip->soc), "OUT", 1, PIN_PAD_OUTPUT, -1, &error_abort);
    pin_pad_add_function(chip->pad, ALT_CLOCK, DEVICE(chip->soc), "CLKOUT", 0, PIN_PAD_OUTPUT, -1, &error_abort);

    chip->net = pin_net_list_get(chip->nets, "USART0_RXD");
    pin_net_attach(chip->net, DEVICE(chip->pad), PIN_PAD_LINE, 0, &error_abort);
    pin_net_attach(chip->net, DEVICE(chip->peer), "IN", 0, &error_abort);
    pin_net_attach(chip->net, DEVICE(chip->peer), "CLKIN", 0, &error_abort);
    if (peer_drives)
        pin_net_attach(chip->net, DEVICE(chip->peer), "OUT", 0, &error_abort);
    pin_net_list_realize(chip->nets, &error_abort);
}

static void test_chip_cleanup(TestChip *chip) {
    object_unparent(chip->owner);
    object_unref(OBJECT(chip->soc));
    object_unref(OBJECT(chip->peer));
}

static void test_select(TestChip *chip, int input_alt, int output_alt, bool output_enable, enum PinPadPull pull) {
    PinPadSelection selection = {
        .input_alt = input_alt,
        .output_alt = output_alt,
        .output_enable = output_enable,
        .pull = pull,
    };

    pin_pad_select(chip->pad, &selection);
}

static void test_selected_output(void) {
    TestChip chip;
    test_chip_init(&chip, false);

    test_select(&chip, PIN_PAD_NONE, ALT_UART, true, PIN_PAD_PULL_NONE);
    qemu_set_irq(chip.soc->out[0], 1);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    qemu_set_irq(chip.soc->out[1], 0);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    qemu_set_irq(chip.soc->out[0], 0);
    g_assert_cmpint(chip.peer->in[0], ==, 0);

    test_select(&chip, PIN_PAD_NONE, ALT_TIMER, true, PIN_PAD_PULL_NONE);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    qemu_set_irq(chip.soc->out[1], 1);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    test_chip_cleanup(&chip);
}

static void test_unconnected_alternate(void) {
    TestChip chip;
    test_chip_init(&chip, false);

    test_select(&chip, PIN_PAD_NONE, PIN_PAD_NONE, true, PIN_PAD_PULL_UP);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    test_select(&chip, PIN_PAD_NONE, ALT_EXTI, true, PIN_PAD_PULL_UP);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    test_select(&chip, PIN_PAD_NONE, ALT_UART, true, PIN_PAD_PULL_UP);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    test_chip_cleanup(&chip);
}

static void test_output_disable_pull(void) {
    TestChip chip;
    test_chip_init(&chip, false);

    qemu_set_irq(chip.soc->out[0], 0);
    test_select(&chip, PIN_PAD_NONE, ALT_UART, true, PIN_PAD_PULL_UP);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    test_select(&chip, PIN_PAD_NONE, ALT_UART, false, PIN_PAD_PULL_UP);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    test_select(&chip, PIN_PAD_NONE, ALT_UART, false, PIN_PAD_PULL_DOWN);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    test_chip_cleanup(&chip);
}

static void test_input_routing(void) {
    TestChip chip;
    test_chip_init(&chip, true);

    g_assert_cmpint(chip.soc->in_events[0], ==, 0);
    test_select(&chip, ALT_UART, PIN_PAD_NONE, false, PIN_PAD_PULL_NONE);
    g_assert_cmpint(chip.soc->in[1], ==, 1);
    qemu_set_irq(chip.peer->out[0], 0);
    g_assert_cmpint(chip.soc->in[0], ==, 0);
    g_assert_cmpint(chip.soc->in[1], ==, 1);

    test_select(&chip, ALT_EXTI, PIN_PAD_NONE, false, PIN_PAD_PULL_NONE);
    g_assert_cmpint(chip.soc->in[0], ==, 1);
    g_assert_cmpint(chip.soc->in[1], ==, 0);
    qemu_set_irq(chip.peer->out[0], 1);
    g_assert_cmpint(chip.soc->in[1], ==, 1);
    g_assert_cmpint(chip.soc->in[0], ==, 1);
    test_chip_cleanup(&chip);
}

static void test_reselect_resends(void) {
    TestChip chip;
    test_chip_init(&chip, true);

    qemu_set_irq(chip.peer->out[0], 0);
    test_select(&chip, ALT_UART, PIN_PAD_NONE, false, PIN_PAD_PULL_NONE);
    unsigned events = chip.soc->in_events[0];
    test_select(&chip, ALT_UART, PIN_PAD_NONE, false, PIN_PAD_PULL_NONE);
    g_assert_cmpint(chip.soc->in_events[0], ==, events + 1);
    g_assert_cmpint(chip.soc->in[0], ==, 0);
    test_chip_cleanup(&chip);
}

static void test_clock_function(void) {
    TestChip chip;
    test_chip_init(&chip, false);

    clock_update_hz(chip.soc->clock_out, 13000000);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 0);
    test_select(&chip, PIN_PAD_NONE, ALT_CLOCK, true, PIN_PAD_PULL_NONE);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 13000000);
    clock_update_hz(chip.soc->clock_out, 26000000);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 26000000);
    test_select(&chip, PIN_PAD_NONE, ALT_CLOCK, false, PIN_PAD_PULL_NONE);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 0);
    test_select(&chip, PIN_PAD_NONE, ALT_UART, true, PIN_PAD_PULL_NONE);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 0);
    test_chip_cleanup(&chip);
}

static void test_level_and_clock_function(void) {
    TestChip chip;
    test_chip_init(&chip, false);
    pin_pad_add_function(chip.pad, ALT_LEVEL_AND_CLOCK, DEVICE(chip.soc), "LEVEL_AND_CLOCK", 0, PIN_PAD_OUTPUT, -1,
        &error_abort);
    test_select(&chip, PIN_PAD_NONE, ALT_LEVEL_AND_CLOCK, true, PIN_PAD_PULL_NONE);

    qemu_set_irq(chip.soc->level_and_clock_line, 1);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 0);
    clock_update_hz(chip.soc->level_and_clock, 13000000);
    g_assert_cmpint(chip.peer->in[0], ==, 1);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 13000000);
    qemu_set_irq(chip.soc->level_and_clock_line, 0);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    g_assert_cmpuint(clock_get_hz(chip.peer->clock_in), ==, 13000000);
    test_chip_cleanup(&chip);
}

static void test_level_source(void) {
    TestChip chip;
    test_chip_init(&chip, false);
    DeviceState *dev = qdev_new(TYPE_TEST_WAVEFORM);
    TestWaveform *waveform = TEST_WAVEFORM(dev);

    qdev_realize(dev, NULL, &error_abort);
    pin_pad_add_function(chip.pad, ALT_WAVEFORM, dev, "WAVE", 0, PIN_PAD_OUTPUT, -1, &error_abort);

    waveform->level = 1;
    test_select(&chip, PIN_PAD_NONE, ALT_WAVEFORM, true, PIN_PAD_PULL_NONE);
    g_assert_cmpint(chip.peer->in[0], ==, 0);
    g_assert_cmpint(pin_pad_get_level(chip.pad), ==, 1);
    waveform->level = 0;
    g_assert_cmpint(pin_pad_get_level(chip.pad), ==, 0);

    test_select(&chip, PIN_PAD_NONE, ALT_WAVEFORM, false, PIN_PAD_PULL_UP);
    g_assert_cmpint(pin_pad_get_level(chip.pad), ==, 1);

    qemu_set_irq(chip.soc->out[0], 0);
    test_select(&chip, PIN_PAD_NONE, ALT_UART, true, PIN_PAD_PULL_UP);
    g_assert_cmpint(pin_pad_get_level(chip.pad), ==, 0);
    test_chip_cleanup(&chip);
    object_unref(OBJECT(dev));
}

static void test_net_level_source(void) {
    Object *owner = object_property_add_new_container(object_get_root(), "waveform");
    PinNetList *nets = pin_net_list_new(owner, "nets");
    PinNet *net = pin_net_list_get(nets, "PWM");
    PinPad *pad = pin_pad_new(owner, "PAD");
    DeviceState *dev = qdev_new(TYPE_TEST_WAVEFORM);
    TestWaveform *waveform = TEST_WAVEFORM(dev);

    qdev_realize(dev, NULL, &error_abort);
    pin_net_attach(net, dev, "WAVE", 0, &error_abort);
    pin_pad_attach(pad, net, &error_abort);
    pin_net_list_realize(nets, &error_abort);
    qemu_set_irq(waveform->out, 0);

    waveform->level = 1;
    g_assert_cmpint(pin_net_get_level(net), ==, 0);
    g_assert_cmpint(pin_pad_get_level(pad), ==, 1);

    waveform->level = -1;
    g_assert_cmpint(pin_pad_get_level(pad), ==, 0);
    qemu_set_irq(waveform->out, 1);
    g_assert_cmpint(pin_pad_get_level(pad), ==, 1);

    object_unparent(owner);
    object_unref(OBJECT(dev));
}

static void test_missing_line(void) {
    TestChip chip;
    test_chip_init(&chip, false);
    Error *err = NULL;

    g_assert_false(pin_pad_add_function(chip.pad, ALT_UART, DEVICE(chip.soc), "NONE", 0, PIN_PAD_INPUT, -1, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "USART0_RXD"));
    error_free(err);
    test_chip_cleanup(&chip);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    object_property_add_new_container(object_property_add_new_container(object_get_root(), "machine"), "unattached");
    type_register_static(&test_module_info);
    type_register_static(&test_waveform_info);

    g_test_add_func("/pinmux/selected-output", test_selected_output);
    g_test_add_func("/pinmux/output-disable-pull", test_output_disable_pull);
    g_test_add_func("/pinmux/unconnected-alternate", test_unconnected_alternate);
    g_test_add_func("/pinmux/input-routing", test_input_routing);
    g_test_add_func("/pinmux/reselect-resends", test_reselect_resends);
    g_test_add_func("/pinmux/clock-function", test_clock_function);
    g_test_add_func("/pinmux/level-and-clock-function", test_level_and_clock_function);
    g_test_add_func("/pinmux/level-source", test_level_source);
    g_test_add_func("/pinmux/net-level-source", test_net_level_source);
    g_test_add_func("/pinmux/missing-line", test_missing_line);
    return g_test_run();
}
