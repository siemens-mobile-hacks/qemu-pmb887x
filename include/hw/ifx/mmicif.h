/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"
#include "hw/core/qdev.h"

#define TYPE_IFX_MMICIF "ifx-mmicif"

#define TYPE_IFX_MMICIF_BUS "ifx-mmicif-bus"
OBJECT_DECLARE_SIMPLE_TYPE(IfxMmicifBus, IFX_MMICIF_BUS)

#define TYPE_IFX_MMICIF_DEVICE "ifx-mmicif-device"
OBJECT_DECLARE_TYPE(IfxMmicifDevice, IfxMmicifDeviceClass, IFX_MMICIF_DEVICE)

struct IfxMmicifDevice {
    DeviceState parent_obj;
};

struct IfxMmicifDeviceClass {
    DeviceClass parent_class;
    bool (*config_read)(IfxMmicifDevice *dev, uint8_t index, uint8_t *value);
    bool (*config_write)(IfxMmicifDevice *dev, uint8_t index, uint8_t value);
    bool (*read)(IfxMmicifDevice *dev, uint32_t address, uint32_t *value);
    bool (*write)(IfxMmicifDevice *dev, uint32_t address, uint32_t value);
};

bool ifx_mmicif_bus_config_read(IfxMmicifBus *bus, uint8_t index, uint8_t *value);
bool ifx_mmicif_bus_config_write(IfxMmicifBus *bus, uint8_t index, uint8_t value);
bool ifx_mmicif_bus_read(IfxMmicifBus *bus, uint32_t address, uint32_t *value);
bool ifx_mmicif_bus_write(IfxMmicifBus *bus, uint32_t address, uint32_t value);
