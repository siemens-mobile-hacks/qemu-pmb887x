/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/audio/audio-line.h"
#include "hw/core/pin-group.h"

#define TYPE_AUDIO_LINE_SINK_ENDPOINT "audio-line-sink-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(AudioLineSinkEndpoint, AUDIO_LINE_SINK_ENDPOINT)

#define AUDIO_LINE_SOURCE_STREAMS 64

static const PinRole audio_line_roles[AUDIO_LINE_PINS] = {
    { "FIRST", 0, PIN_ROLE_BIDIRECTIONAL, true },
    { "SECOND", 1, PIN_ROLE_BIDIRECTIONAL, true },
};

static const PinProtocol audio_line_protocol = {
    .name = "audio line",
    .roles = audio_line_roles,
    .roles_count = AUDIO_LINE_PINS,
};

typedef struct AudioLineStream {
    bool started;
    AudioLineFormat format;
    bool gain_set;
    int gain_mb;
} AudioLineStream;

struct AudioLineBus {
    BusState parent_obj;
    GArray *streams;
};

struct AudioLineSinkEndpoint {
    DeviceState parent_obj;
    AudioLineSinkInput *input;
};

AudioLineBus *audio_line_bus_init(DeviceState *parent, const char *name)
{
    return AUDIO_LINE_BUS(qbus_new(TYPE_AUDIO_LINE_BUS, parent, name));
}

static void audio_line_ignore_level(void *_opaque, int _n, int _level)
{
}

void audio_line_bus_add_pins(AudioLineBus *bus, const char *first, const char *second)
{
    DeviceState *dev = BUS(bus)->parent;
    const char *straight[AUDIO_LINE_PINS] = { first, second };
    const char *crossed[AUDIO_LINE_PINS] = { second, first };
    g_autofree char *crossed_name = g_strdup_printf("%s.crossed", BUS(bus)->name);

    for (int i = 0; i < AUDIO_LINE_PINS; i++) {
        qdev_init_gpio_in_named(dev, audio_line_ignore_level, straight[i], 1);
    }
    pin_group_add_bus(dev, BUS(bus)->name, &audio_line_protocol, straight, BUS(bus));
    pin_group_add_bus(dev, crossed_name, &audio_line_protocol, crossed, BUS(bus));
}

static DeviceState *audio_line_sink_port_create_endpoint(QDevBusPort *base,
                                                         Error **_errp)
{
    DeviceState *dev = qdev_new(TYPE_AUDIO_LINE_SINK_ENDPOINT);

    AUDIO_LINE_SINK_ENDPOINT(dev)->input = container_of(base, AudioLineSinkInput, parent);
    return dev;
}

void audio_line_sink_port_init(AudioLineSinkPort *port, DeviceState *dev,
                               const char *name, AudioLineSink *sink)
{
    port->sink = sink;
    port->klass = AUDIO_LINE_SINK_GET_CLASS(sink);
    for (int i = 0; i < AUDIO_LINE_SOURCES; i++) {
        g_autofree char *input_name = i ? g_strdup_printf("%s.%d", name, i) : g_strdup(name);

        port->inputs[i].port = port;
        qdev_init_bus_port(dev, &port->inputs[i].parent, input_name, TYPE_AUDIO_LINE_BUS,
                           audio_line_sink_port_create_endpoint);
    }
}

void audio_line_sink_port_add_pins(AudioLineSinkPort *port, const char *first, const char *second)
{
    DeviceState *dev = port->inputs[0].parent.dev;
    const char *pins[AUDIO_LINE_PINS] = { first, second };
    const char *ports[AUDIO_LINE_SOURCES];

    for (int i = 0; i < AUDIO_LINE_PINS; i++) {
        qdev_init_gpio_out_named(dev, &port->pins[i], pins[i], 1);
    }
    for (int i = 0; i < AUDIO_LINE_SOURCES; i++) {
        ports[i] = port->inputs[i].parent.name;
    }
    pin_group_add_shared_port(dev, ports[0], &audio_line_protocol, pins, ports, AUDIO_LINE_SOURCES);
}

static AudioLineSinkInput *audio_line_child_get_input(BusChild *kid)
{
    return AUDIO_LINE_SINK_ENDPOINT(kid->child)->input;
}

static unsigned audio_line_input_get_stream(AudioLineSinkInput *input, unsigned stream)
{
    assert(stream < AUDIO_LINE_SOURCE_STREAMS);
    return (input - input->port->inputs) * AUDIO_LINE_SOURCE_STREAMS + stream;
}

static AudioLineStream *audio_line_get_stream(AudioLineBus *bus,
                                              unsigned stream)
{
    if (stream >= bus->streams->len) {
        g_array_set_size(bus->streams, stream + 1);
    }
    return &g_array_index(bus->streams, AudioLineStream, stream);
}

void audio_line_start(AudioLineBus *bus, unsigned stream,
                      const AudioLineFormat *format)
{
    AudioLineStream *state = audio_line_get_stream(bus, stream);
    BusChild *kid;

    assert(format->sample_rate_hz != 0 && format->channels != 0);
    state->started = true;
    state->format = *format;
    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioLineSinkInput *input = audio_line_child_get_input(kid);
        AudioLineSinkPort *port = input->port;

        port->klass->start(port, audio_line_input_get_stream(input, stream), format);
    }
}

void audio_line_stop(AudioLineBus *bus, unsigned stream)
{
    BusChild *kid;

    audio_line_get_stream(bus, stream)->started = false;
    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioLineSinkInput *input = audio_line_child_get_input(kid);
        AudioLineSinkPort *port = input->port;

        port->klass->stop(port, audio_line_input_get_stream(input, stream));
    }
}

void audio_line_set_gain(AudioLineBus *bus, unsigned stream, int gain_mb)
{
    AudioLineStream *state = audio_line_get_stream(bus, stream);
    BusChild *kid;

    state->gain_set = true;
    state->gain_mb = gain_mb;
    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioLineSinkInput *input = audio_line_child_get_input(kid);
        AudioLineSinkPort *port = input->port;

        port->klass->set_gain(port, audio_line_input_get_stream(input, stream), gain_mb);
    }
}

void audio_line_write(AudioLineBus *bus, unsigned stream,
                      const int16_t *frames, size_t frame_count)
{
    BusChild *kid;

    QTAILQ_FOREACH(kid, &BUS(bus)->children, sibling) {
        AudioLineSinkInput *input = audio_line_child_get_input(kid);
        AudioLineSinkPort *port = input->port;

        port->klass->write(port, audio_line_input_get_stream(input, stream), frames, frame_count);
    }
}

static void audio_line_bus_instance_init(Object *obj)
{
    AUDIO_LINE_BUS(obj)->streams = g_array_new(false, true,
                                               sizeof(AudioLineStream));
}

static void audio_line_bus_finalize(Object *obj)
{
    g_array_free(AUDIO_LINE_BUS(obj)->streams, true);
}

static void audio_line_sink_endpoint_realize(DeviceState *dev, Error **_errp)
{
    AudioLineBus *bus = AUDIO_LINE_BUS(qdev_get_parent_bus(dev));
    AudioLineSinkInput *input = AUDIO_LINE_SINK_ENDPOINT(dev)->input;
    AudioLineSinkPort *port = input->port;
    AudioLineSinkClass *klass = port->klass;

    for (unsigned stream = 0; stream < bus->streams->len; stream++) {
        AudioLineStream *state = &g_array_index(bus->streams, AudioLineStream,
                                                stream);
        unsigned sink_stream = audio_line_input_get_stream(input, stream);

        if (state->gain_set) {
            klass->set_gain(port, sink_stream, state->gain_mb);
        }
        if (state->started) {
            klass->start(port, sink_stream, &state->format);
        }
    }
}

static void audio_line_sink_endpoint_unrealize(DeviceState *dev)
{
    AudioLineBus *bus = AUDIO_LINE_BUS(qdev_get_parent_bus(dev));
    AudioLineSinkInput *input = AUDIO_LINE_SINK_ENDPOINT(dev)->input;
    AudioLineSinkPort *port = input->port;
    AudioLineSinkClass *klass = port->klass;

    for (unsigned stream = 0; stream < bus->streams->len; stream++) {
        AudioLineStream *state = &g_array_index(bus->streams, AudioLineStream,
                                                stream);
        unsigned sink_stream = audio_line_input_get_stream(input, stream);

        if (state->started) {
            klass->stop(port, sink_stream);
        }
        if (state->gain_set) {
            klass->set_gain(port, sink_stream, 0);
        }
    }
}

static void audio_line_sink_endpoint_class_init(ObjectClass *klass,
                                                const void *_data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->bus_type = TYPE_AUDIO_LINE_BUS;
    dc->realize = audio_line_sink_endpoint_realize;
    dc->unrealize = audio_line_sink_endpoint_unrealize;
}

static const TypeInfo audio_line_types[] = {
    {
        .name = TYPE_AUDIO_LINE_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(AudioLineBus),
        .instance_init = audio_line_bus_instance_init,
        .instance_finalize = audio_line_bus_finalize,
    },
    {
        .name = TYPE_AUDIO_LINE_SINK_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AudioLineSinkEndpoint),
        .class_init = audio_line_sink_endpoint_class_init,
    },
    {
        .name = TYPE_AUDIO_LINE_SINK,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(AudioLineSinkClass),
    },
};

DEFINE_TYPES(audio_line_types)
