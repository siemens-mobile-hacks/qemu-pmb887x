/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/internal.h"

static uint64_t unknown_read(void *opaque, hwaddr address, unsigned _size) {
    dsp_peripheral_debug_io(opaque, address / sizeof(uint16_t), 0, false);
    return 0;
}

static void unknown_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    dsp_peripheral_debug_io(opaque, address / sizeof(uint16_t), value, true);
}

static const MemoryRegionOps unknown_mmio_ops = {
    .read = unknown_read,
    .write = unknown_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void unknown_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &unknown_mmio_ops;
}

static const TypeInfo unknown_info = {
    .name = TYPE_IFX_DSP_UNKNOWN,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(DspPeripheral),
    .class_init = unknown_class_init,
};

static void unknown_register_types(void) {
    type_register_static(&unknown_info);
}
type_init(unknown_register_types)
