/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_AUDIO_AUDIO_LINE_H
#define HW_AUDIO_AUDIO_LINE_H

#include "hw/core/bus-port.h"
#include "qom/object.h"

/*
 * A line connects one audio output to the inputs attached to it. Sources
 * routed to the same output stay separate streams; the host audio backend
 * mixes them.
 *
 * A line is a pair of wires: a differential signal or the left and right
 * channel. The pins of a pair may be connected straight or crossed; crossing
 * does not swap the channels. In pin nets the pins of the output are GPIO
 * inputs and the pins of a sink are GPIO outputs. They only name the pins and
 * carry no level. Up to AUDIO_LINE_SOURCES outputs may share a net.
 */
#define AUDIO_LINE_PINS 2
#define AUDIO_LINE_SOURCES 2

#define TYPE_AUDIO_LINE_BUS "audio-line-bus"
OBJECT_DECLARE_SIMPLE_TYPE(AudioLineBus, AUDIO_LINE_BUS)
#define TYPE_AUDIO_LINE_SINK "audio-line-sink"

typedef struct AudioLineSink AudioLineSink;
typedef struct AudioLineSinkClass AudioLineSinkClass;
typedef struct AudioLineSinkInput AudioLineSinkInput;
typedef struct AudioLineSinkPort AudioLineSinkPort;
typedef struct AudioLineFormat AudioLineFormat;

DECLARE_CLASS_CHECKERS(AudioLineSinkClass, AUDIO_LINE_SINK,
                       TYPE_AUDIO_LINE_SINK)
#define AUDIO_LINE_SINK(obj) \
    INTERFACE_CHECK(AudioLineSink, (obj), TYPE_AUDIO_LINE_SINK)

struct AudioLineFormat {
    uint32_t sample_rate_hz;
    uint32_t channels;
    bool burst;
    uint32_t packet_ms;
    uint32_t buffer_ms;
};

struct AudioLineSinkClass {
    InterfaceClass parent_class;
    void (*start)(AudioLineSinkPort *port, unsigned stream,
                  const AudioLineFormat *format);
    void (*stop)(AudioLineSinkPort *port, unsigned stream);
    void (*set_gain)(AudioLineSinkPort *port, unsigned stream, int gain_mb);
    void (*write)(AudioLineSinkPort *port, unsigned stream,
                  const int16_t *frames, size_t frame_count);
};

struct AudioLineSinkInput {
    QDevBusPort parent;
    AudioLineSinkPort *port;
};

struct AudioLineSinkPort {
    AudioLineSinkInput inputs[AUDIO_LINE_SOURCES];
    qemu_irq pins[AUDIO_LINE_PINS];
    AudioLineSink *sink;
    AudioLineSinkClass *klass;
};

AudioLineBus *audio_line_bus_init(DeviceState *parent, const char *name);
void audio_line_bus_add_pins(AudioLineBus *bus, const char *first, const char *second);
void audio_line_sink_port_init(AudioLineSinkPort *port, DeviceState *dev,
                               const char *name, AudioLineSink *sink);
void audio_line_sink_port_add_pins(AudioLineSinkPort *port, const char *first, const char *second);
void audio_line_start(AudioLineBus *bus, unsigned stream,
                      const AudioLineFormat *format);
void audio_line_stop(AudioLineBus *bus, unsigned stream);
void audio_line_set_gain(AudioLineBus *bus, unsigned stream, int gain_mb);
void audio_line_write(AudioLineBus *bus, unsigned stream,
                      const int16_t *frames, size_t frame_count);

#endif
