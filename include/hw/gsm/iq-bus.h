/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/bus-port.h"
#include "hw/core/qdev.h"
#include "qom/object.h"

/*
 * The I/Q interface has two differential pairs. A board may invert both pairs,
 * which only turns the carrier phase by 180 degrees. Inverting one pair or
 * swapping I and Q mirrors the spectrum, so such wiring is rejected. In pin
 * nets the pins of the bus owner are GPIO inputs and the pins of a source are
 * GPIO outputs. They only name the pins and carry no level.
 */
#define IQ_BUS_PINS 4

#define TYPE_IQ_BUS "iq-bus"
#define TYPE_IQ_SOURCE "iq-source"

typedef struct IQSample IQSample;
typedef struct IQSource IQSource;
typedef struct IQSourceClass IQSourceClass;
typedef struct IQSourcePort IQSourcePort;

OBJECT_DECLARE_SIMPLE_TYPE(IQBus, IQ_BUS)

#define IQ_SOURCE(obj) INTERFACE_CHECK(IQSource, (obj), TYPE_IQ_SOURCE)
DECLARE_CLASS_CHECKERS(IQSourceClass, IQ_SOURCE, TYPE_IQ_SOURCE)

struct IQSample {
    int16_t i;
    int16_t q;
};

struct IQSourceClass {
    InterfaceClass parent_class;
    IQSample (*read)(IQSource *source, int64_t timestamp, uint64_t sample_index);
    void (*transmit)(IQSource *source, int64_t timestamp, bool symbol);
    void (*transmit_until)(IQSource *source, int64_t timestamp);
};

struct IQSourcePort {
    QDevBusPort parent;
    qemu_irq pins[IQ_BUS_PINS];
    IQSource *source;
};

void iq_bus_add_pins(IQBus *bus, const char *i, const char *ix, const char *q, const char *qx);

void iq_source_port_init(IQSourcePort *port, DeviceState *dev, const char *name, IQSource *source);
void iq_source_port_add_pins(IQSourcePort *port, const char *i, const char *ix, const char *q, const char *qx);

bool iq_bus_has_source(const IQBus *bus);
/* timestamp is the virtual time of the requested sample. */
IQSample iq_bus_read(IQBus *bus, int64_t timestamp, uint64_t sample_index);
/* symbol is the GMSK modulator input bit that starts at virtual time timestamp. */
void iq_bus_transmit(IQBus *bus, int64_t timestamp, bool symbol);
/* The transmitter will send no more symbols that start before virtual time timestamp. */
void iq_bus_transmit_until(IQBus *bus, int64_t timestamp);
