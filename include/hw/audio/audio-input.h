/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_AUDIO_AUDIO_INPUT_H
#define HW_AUDIO_AUDIO_INPUT_H

#include "hw/core/bus-port.h"
#include "qom/object.h"

/*
 * An input line carries mono analog audio from its sources to the converter
 * that owns the bus. The converter samples the line at its own rate and
 * time: it starts the sources with that rate and reads one frame per sample
 * clock. Sources on one line add up; a line without a source reads zero.
 *
 * A line is a pair of wires, connected straight or crossed. In pin nets the
 * pins of the converter are GPIO inputs and the pins of a source are GPIO
 * outputs. They only name the pins and carry no level.
 */
#define AUDIO_INPUT_PINS 2

#define TYPE_AUDIO_INPUT_BUS "audio-input-bus"
OBJECT_DECLARE_SIMPLE_TYPE(AudioInputBus, AUDIO_INPUT_BUS)
#define TYPE_AUDIO_INPUT_SOURCE "audio-input-source"

typedef struct AudioInputSource AudioInputSource;
typedef struct AudioInputSourceClass AudioInputSourceClass;
typedef struct AudioInputSourcePort AudioInputSourcePort;

DECLARE_CLASS_CHECKERS(AudioInputSourceClass, AUDIO_INPUT_SOURCE, TYPE_AUDIO_INPUT_SOURCE)
#define AUDIO_INPUT_SOURCE(obj) INTERFACE_CHECK(AudioInputSource, (obj), TYPE_AUDIO_INPUT_SOURCE)

struct AudioInputSourceClass {
    InterfaceClass parent_class;
    void (*start)(AudioInputSourcePort *port, uint32_t sample_rate_hz);
    void (*stop)(AudioInputSourcePort *port);
    void (*read)(AudioInputSourcePort *port, int16_t *frames, size_t frame_count);
};

struct AudioInputSourcePort {
    QDevBusPort parent;
    qemu_irq pins[AUDIO_INPUT_PINS];
    AudioInputSource *source;
    AudioInputSourceClass *klass;
};

AudioInputBus *audio_input_bus_init(DeviceState *parent, const char *name);
void audio_input_bus_add_pins(AudioInputBus *bus, const char *first, const char *second);
void audio_input_source_port_init(AudioInputSourcePort *port, DeviceState *dev, const char *name, AudioInputSource *source);
void audio_input_source_port_add_pins(AudioInputSourcePort *port, const char *first, const char *second);
void audio_input_start(AudioInputBus *bus, uint32_t sample_rate_hz);
void audio_input_stop(AudioInputBus *bus);
void audio_input_read(AudioInputBus *bus, int16_t *frames, size_t frame_count);

#endif
