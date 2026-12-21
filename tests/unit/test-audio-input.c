/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/audio/audio-input.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_TEST_BUS_OWNER "test-bus-owner"
#define TYPE_TEST_INPUT_SOURCE "test-input-source"

OBJECT_DECLARE_SIMPLE_TYPE(TestInputSource, TEST_INPUT_SOURCE)

struct TestInputSource {
    DeviceState parent_obj;
    AudioInputSourcePort port;
    uint32_t sample_rate_hz;
    int16_t sample;
};

static void test_source_start(AudioInputSourcePort *port, uint32_t sample_rate_hz) {
    container_of(port, TestInputSource, port)->sample_rate_hz = sample_rate_hz;
}

static void test_source_stop(AudioInputSourcePort *port) {
    container_of(port, TestInputSource, port)->sample_rate_hz = 0;
}

static void test_source_read(AudioInputSourcePort *port, int16_t *frames, size_t frame_count) {
    TestInputSource *source = container_of(port, TestInputSource, port);

    for (size_t i = 0; i < frame_count; i++) {
        frames[i] = source->sample;
    }
}

static void test_source_init(Object *obj) {
    TestInputSource *source = TEST_INPUT_SOURCE(obj);

    audio_input_source_port_init(&source->port, DEVICE(obj), "OUT", AUDIO_INPUT_SOURCE(obj));
}

static void test_source_class_init(ObjectClass *oc, const void *_data) {
    AudioInputSourceClass *k = AUDIO_INPUT_SOURCE_CLASS(oc);

    k->start = test_source_start;
    k->stop = test_source_stop;
    k->read = test_source_read;
}

static const TypeInfo test_types[] = {
    {
        .name = TYPE_TEST_BUS_OWNER,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(DeviceState),
    },
    {
        .name = TYPE_TEST_INPUT_SOURCE,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestInputSource),
        .instance_init = test_source_init,
        .class_init = test_source_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_AUDIO_INPUT_SOURCE },
            { }
        },
    },
};

static DeviceState *test_owner_create(AudioInputBus **bus) {
    DeviceState *owner = qdev_new(TYPE_TEST_BUS_OWNER);

    qdev_realize(owner, NULL, &error_fatal);
    *bus = audio_input_bus_init(owner, "IN");
    return owner;
}

static TestInputSource *test_source_create(AudioInputBus *bus, int16_t sample) {
    TestInputSource *source = TEST_INPUT_SOURCE(qdev_new(TYPE_TEST_INPUT_SOURCE));

    source->sample = sample;
    object_property_set_link(OBJECT(source), "port.OUT", OBJECT(bus), &error_fatal);
    qdev_realize(DEVICE(source), NULL, &error_fatal);
    return source;
}

static void test_object_destroy(Object *obj) {
    object_unparent(obj);
    object_unref(obj);
}

static void test_late_source(void) {
    AudioInputBus *bus;
    DeviceState *owner = test_owner_create(&bus);

    audio_input_start(bus, 16000);
    TestInputSource *source = test_source_create(bus, 0);
    g_assert_cmpuint(source->sample_rate_hz, ==, 16000);

    audio_input_stop(bus);
    g_assert_cmpuint(source->sample_rate_hz, ==, 0);
    test_object_destroy(OBJECT(source));
    test_object_destroy(OBJECT(owner));
}

static void test_sources_add(void) {
    AudioInputBus *bus;
    DeviceState *owner = test_owner_create(&bus);
    int16_t frames[300];

    audio_input_read(bus, frames, ARRAY_SIZE(frames));
    g_assert_cmpint(frames[0], ==, 0);

    TestInputSource *first = test_source_create(bus, 20000);
    TestInputSource *second = test_source_create(bus, -5000);
    audio_input_read(bus, frames, ARRAY_SIZE(frames));
    g_assert_cmpint(frames[0], ==, 15000);
    g_assert_cmpint(frames[ARRAY_SIZE(frames) - 1], ==, 15000);

    second->sample = 20000;
    audio_input_read(bus, frames, 1);
    g_assert_cmpint(frames[0], ==, INT16_MAX);
    test_object_destroy(OBJECT(second));
    test_object_destroy(OBJECT(first));
    test_object_destroy(OBJECT(owner));
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    type_register_static_array(test_types, ARRAY_SIZE(test_types));
    object_property_add_new_container(object_property_add_new_container(object_get_root(), "machine"), "unattached");

    g_test_add_func("/audio/input/late-source", test_late_source);
    g_test_add_func("/audio/input/sources-add", test_sources_add);
    return g_test_run();
}
