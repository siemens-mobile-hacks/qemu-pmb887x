/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/internal.h"

static void unknown_destroy(DspDevice *device) {
    (void) device;
}

static void unknown_reset(DspDevice *device) {
    (void) device;
}

static bool unknown_read(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t *value) {
    *value = 0;

    dsp_device_debug_io(device, offset, *value, false, pc);
    return true;
}

static bool unknown_write(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t value) {
    dsp_device_debug_io(device, offset, value, true, pc);
    return true;
}


static const DspDeviceOps unknown_ops = {
    .destroy = unknown_destroy,
    .reset = unknown_reset,
    .read = unknown_read,
    .write = unknown_write,
};

DspDevice *unknown_create(const IfxDspPeripheralConfig *config, const DebugChannel *parent) {
    return dsp_device_create(config, parent, &unknown_ops, NULL);
}
