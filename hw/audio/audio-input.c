/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/audio/audio-input.h"
#include "hw/core/pin-group.h"

#define TYPE_AUDIO_INPUT_SOURCE_ENDPOINT "audio-input-source-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(AudioInputSourceEndpoint, AUDIO_INPUT_SOURCE_ENDPOINT)

#define AUDIO_INPUT_CHUNK_FRAMES 256

static const PinRole audio_input_roles[AUDIO_INPUT_PINS] = {
    { "FIRST", 0, PIN_ROLE_BIDIRECTIONAL, true },
    { "SECOND", 1, PIN_ROLE_BIDIRECTIONAL, true },
};

static const PinProtocol audio_input_protocol = {
    .name = "audio input",
    .roles = audio_input_roles,
    .roles_count = AUDIO_INPUT_PINS,
};

struct AudioInputBus {
    BusState parent_obj;
    uint32_t sample_rate_hz;
};

struct AudioInputSourceEndpoint {
    DeviceState parent_obj;
    AudioInputSourcePort *port;
};

AudioInputBus *audio_input_bus_init(DeviceState *parent, const char *name) {
    return AUDIO_INPUT_BUS(qbus_new(TYPE_AUDIO_INPUT_BUS, parent, name));
}

static void audio_input_ignore_level(void *_opaque, int _n, int _level) {
}

void audio_input_bus_add_pins(AudioInputBus *bus, const char *first, const char *second) {
    DeviceState *dev = BUS(bus)->parent;
    const char *straight[AUDIO_INPUT_PINS] = { first, second };
    const char *crossed[AUDIO_INPUT_PINS] = { second, first };
    g_autofree char *crossed_name = g_strdup_printf("%s.crossed", BUS(bus)->name);

    for (int i = 0; i < AUDIO_INPUT_PINS; i++)
        qdev_init_gpio_in_named(dev, audio_input_ignore_level, straight[i], 1);
    pin_group_add_bus(dev, BUS(bus)->name, &audio_input_protocol, straight, BUS(bus));
    pin_group_add_bus(dev, crossed_name, &audio_input_protocol, crossed, BUS(bus));
}

static DeviceState *audio_input_source_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    DeviceState *dev = qdev_new(TYPE_AUDIO_INPUT_SOURCE_ENDPOINT);

    AUDIO_INPUT_SOURCE_ENDPOINT(dev)->port = container_of(base, AudioInputSourcePort, parent);
    return dev;
}

void audio_input_source_port_init(AudioInputSourcePort *port, DeviceState *dev, const char *name, AudioInputSource *source) {
    port->source = source;
    port->klass = AUDIO_INPUT_SOURCE_GET_CLASS(source);
    qdev_init_bus_port(dev, &port->parent, name, TYPE_AUDIO_INPUT_BUS, audio_input_source_port_create_endpoint);
}

void audio_input_source_port_add_pins(AudioInputSourcePort *port, const char *first, const char *second) {
    DeviceState *dev = port->parent.dev;
    const char *pins[AUDIO_INPUT_PINS] = { first, second };

    for (int i = 0; i < AUDIO_INPUT_PINS; i++)
        qdev_init_gpio_out_named(dev, &port->pins[i], pins[i], 1);
    pin_group_add_port(dev, port->parent.name, &audio_input_protocol, pins, port->parent.name);
}

void audio_input_start(AudioInputBus *bus, uint32_t sample_rate_hz) {
    BusChild *kid;

    assert(sample_rate_hz != 0);
    bus->sample_rate_hz = sample_rate_hz;
    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioInputSourcePort *port = AUDIO_INPUT_SOURCE_ENDPOINT(kid->child)->port;

        port->klass->start(port, sample_rate_hz);
    }
}

void audio_input_stop(AudioInputBus *bus) {
    BusChild *kid;

    bus->sample_rate_hz = 0;
    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioInputSourcePort *port = AUDIO_INPUT_SOURCE_ENDPOINT(kid->child)->port;

        port->klass->stop(port);
    }
}

static void audio_input_add(int16_t *frames, const int16_t *source, size_t frame_count) {
    for (size_t i = 0; i < frame_count; i++) {
        frames[i] = MIN(MAX(frames[i] + source[i], INT16_MIN), INT16_MAX);
    }
}

void audio_input_read(AudioInputBus *bus, int16_t *frames, size_t frame_count) {
    BusChild *kid;

    memset(frames, 0, frame_count * sizeof(frames[0]));
    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioInputSourcePort *port = AUDIO_INPUT_SOURCE_ENDPOINT(kid->child)->port;

        for (size_t done = 0; done < frame_count;) {
            int16_t chunk[AUDIO_INPUT_CHUNK_FRAMES];
            size_t count = MIN(frame_count - done, ARRAY_SIZE(chunk));

            port->klass->read(port, chunk, count);
            audio_input_add(frames + done, chunk, count);
            done += count;
        }
    }
}

static void audio_input_source_endpoint_realize(DeviceState *dev, Error **_errp) {
    AudioInputBus *bus = AUDIO_INPUT_BUS(qdev_get_parent_bus(dev));
    AudioInputSourcePort *port = AUDIO_INPUT_SOURCE_ENDPOINT(dev)->port;

    if (bus->sample_rate_hz != 0) {
        port->klass->start(port, bus->sample_rate_hz);
    }
}

static void audio_input_source_endpoint_unrealize(DeviceState *dev) {
    AudioInputBus *bus = AUDIO_INPUT_BUS(qdev_get_parent_bus(dev));
    AudioInputSourcePort *port = AUDIO_INPUT_SOURCE_ENDPOINT(dev)->port;

    if (bus->sample_rate_hz != 0) {
        port->klass->stop(port);
    }
}

static void audio_input_source_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->bus_type = TYPE_AUDIO_INPUT_BUS;
    dc->realize = audio_input_source_endpoint_realize;
    dc->unrealize = audio_input_source_endpoint_unrealize;
}

static const TypeInfo audio_input_types[] = {
    {
        .name = TYPE_AUDIO_INPUT_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(AudioInputBus),
    },
    {
        .name = TYPE_AUDIO_INPUT_SOURCE_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AudioInputSourceEndpoint),
        .class_init = audio_input_source_endpoint_class_init,
    },
    {
        .name = TYPE_AUDIO_INPUT_SOURCE,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(AudioInputSourceClass),
    },
};

DEFINE_TYPES(audio_input_types)
