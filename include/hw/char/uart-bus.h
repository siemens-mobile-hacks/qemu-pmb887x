/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev.h"

#define UART_BAUD_AUTO 0

#define TYPE_UART_BUS "uart-bus"
OBJECT_DECLARE_SIMPLE_TYPE(UARTBus, UART_BUS)

#define TYPE_UART_DEVICE "uart-device"
OBJECT_DECLARE_TYPE(UARTDevice, UARTDeviceClass, UART_DEVICE)

struct UARTBus {
    BusState parent_obj;
    int64_t (*rx_frame_ns)(DeviceState *controller);
    void (*rx_start)(DeviceState *controller, uint8_t byte, int64_t frame_end_ns);
    void (*receive)(DeviceState *controller, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
};

struct UARTDevice {
    DeviceState parent_obj;
};

struct UARTDeviceClass {
    DeviceClass parent_class;
    void (*accept_input)(UARTDevice *dev);
    void (*receive)(UARTDevice *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
};

void uart_bus_accept_input(UARTBus *bus);
void uart_start_frame(UARTDevice *dev, uint8_t byte, int64_t frame_end_ns);
void uart_send(UARTDevice *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
void uart_bus_send(UARTBus *bus, uint8_t byte, uint32_t baud, int64_t frame_end_ns);

enum UARTPin {
    UART_PIN_TXD,
    UART_PIN_RXD,
    UART_PIN_RTS,
    UART_PIN_CTS,
    UART_PINS,
};

extern const PinProtocol uart_pin_protocol;

/* One line carries the data of both sides in turn. */
enum UARTSingleWirePin {
    UART_SINGLE_WIRE_PIN_CONTROLLER,
    UART_SINGLE_WIRE_PIN_DEVICE,
    UART_SINGLE_WIRE_PINS,
};

extern const PinProtocol uart_single_wire_pin_protocol;

/* Whether a receiver set to @rx_baud reads the frames of a sender at @tx_baud. */
bool uart_is_baud_compatible(uint32_t rx_baud, uint32_t tx_baud);

/*
 * A UART port connects a device to a UART bus through a bus port. Bytes
 * from the bus reach the device only while the port carries the direction
 * to the port, and bytes from the device reach the bus only while it
 * carries the direction to the bus.
 */
typedef struct UARTPort UARTPort;
typedef struct UARTPortOps UARTPortOps;

struct UARTPortOps {
    void (*receive)(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
};

struct UARTPort {
    QDevBusPort port;
    const UARTPortOps *ops;
};

void uart_port_init(DeviceState *dev, UARTPort *port, const char *name, const UARTPortOps *ops);
void uart_port_start_frame(UARTPort *port, uint8_t byte, int64_t frame_end_ns);
void uart_port_send(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
