/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

#define UART_BAUD_AUTO 0

#define TYPE_UART_BUS "uart-bus"
OBJECT_DECLARE_SIMPLE_TYPE(UARTBus, UART_BUS)

#define TYPE_UART_DEVICE "uart-device"
OBJECT_DECLARE_TYPE(UARTDevice, UARTDeviceClass, UART_DEVICE)

struct UARTBus {
    BusState parent_obj;
    int64_t (*rx_frame_ns)(DeviceState *controller);
    void (*rx_start)(DeviceState *controller);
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
void uart_start_frame(UARTDevice *dev);
void uart_send(UARTDevice *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
void uart_bus_send(UARTBus *bus, uint8_t byte, uint32_t baud, int64_t frame_end_ns);
