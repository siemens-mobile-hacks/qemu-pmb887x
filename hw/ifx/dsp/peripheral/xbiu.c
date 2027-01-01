/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "system/memory.h"

/* Measured on hardware for the internal memory of the MCU, independent of the clocks of the DSP. */
#define XBIU_TRANSFER_NS    600

typedef struct IfxDspXbiu IfxDspXbiu;

struct IfxDspXbiu {
    DspPeripheral peripheral;
    MemoryRegion *mcu_memory;
    AddressSpace mcu_as;
    bool is_busy;
    int64_t end_ns;
    uint16_t instruction;
    uint32_t address;
    uint16_t write_data;
    uint16_t read_data;
};

#define TYPE_IFX_DSP_XBIU   "ifx-dsp-xbiu"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspXbiu, IFX_DSP_XBIU)

static void xbiu_transfer(IfxDspXbiu *p) {
    switch (p->instruction) {
        /* The byte instruction writes the whole word too, measured on hardware. */
        case TEAK_XBIU_CTRL_INSTR_BYTE_WRITE:
        case TEAK_XBIU_CTRL_INSTR_WORD_WRITE:
            address_space_stw_le(&p->mcu_as, p->address, p->write_data, MEMTXATTRS_UNSPECIFIED, NULL);
            break;

        case TEAK_XBIU_CTRL_INSTR_WORD_READ:
            p->read_data = address_space_lduw_le(&p->mcu_as, p->address, MEMTXATTRS_UNSPECIFIED, NULL);
            break;
    }
}

static void xbiu_update(DspPeripheral *peripheral) {
    IfxDspXbiu *p = container_of(peripheral, IfxDspXbiu, peripheral);

    if (!p->is_busy || dsp_time_get_ns(peripheral->time) < p->end_ns)
        return;
    p->is_busy = false;
    timer_del(peripheral->background_timer);
    xbiu_transfer(p);
}

static void xbiu_start(IfxDspXbiu *p) {
    p->is_busy = true;
    p->end_ns = dsp_time_get_ns(p->peripheral.time) + XBIU_TRANSFER_NS;
    dsp_peripheral_set_timer(p->peripheral.background_timer, p->end_ns);
}

static uint64_t xbiu_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspXbiu *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    xbiu_update(&p->peripheral);
    switch (offset) {
        case TEAK_XBIU_CTRL:
            value = p->instruction | (p->is_busy ? TEAK_XBIU_CTRL_RQACK : 0);
            break;

        case TEAK_XBIU_SD_ADDRL:
            value = p->address;
            break;

        case TEAK_XBIU_SD_ADDRH:
            value = p->address >> 16;
            break;

        case TEAK_XBIU_DATA_R:
            value = p->read_data;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void xbiu_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspXbiu *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    xbiu_update(&p->peripheral);
    switch (offset) {
        case TEAK_XBIU_CTRL:
            p->instruction = value & TEAK_XBIU_CTRL_INSTR;
            if (value & TEAK_XBIU_CTRL_RQACK)
                xbiu_start(p);
            break;

        case TEAK_XBIU_SD_ADDRL:
            p->address = deposit32(p->address, 0, 16, value);
            break;

        case TEAK_XBIU_SD_ADDRH:
            p->address = deposit32(p->address, 16, 8, value);
            break;

        case TEAK_XBIU_DATA_W:
            p->write_data = value;
            break;
    }
}

static const MemoryRegionOps xbiu_mmio_ops = {
    .read = xbiu_read,
    .write = xbiu_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void xbiu_realize(DspPeripheral *peripheral) {
    IfxDspXbiu *p = container_of(peripheral, IfxDspXbiu, peripheral);

    address_space_init(&p->mcu_as, p->mcu_memory, "ifx-dsp-xbiu");
}

static void xbiu_unrealize(DspPeripheral *peripheral) {
    address_space_destroy(&container_of(peripheral, IfxDspXbiu, peripheral)->mcu_as);
}

static void xbiu_reset(DeviceState *dev) {
    IfxDspXbiu *p = IFX_DSP_XBIU(dev);

    p->is_busy = false;
    timer_del(p->peripheral.background_timer);
    p->instruction = 0;
    p->address = 0;
    p->write_data = 0;
    p->read_data = 0;
}

static const Property xbiu_properties[] = {
    DEFINE_PROP_LINK("mcu-memory", IfxDspXbiu, mcu_memory, TYPE_MEMORY_REGION, MemoryRegion *),
};

static void xbiu_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &xbiu_mmio_ops;
    class->update = xbiu_update;
    class->realize = xbiu_realize;
    class->unrealize = xbiu_unrealize;
    device_class_set_props(DEVICE_CLASS(klass), xbiu_properties);
    device_class_set_legacy_reset(DEVICE_CLASS(klass), xbiu_reset);
}

static const TypeInfo xbiu_info = {
    .name = TYPE_IFX_DSP_XBIU,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspXbiu),
    .class_init = xbiu_class_init,
};

static void xbiu_register_types(void) {
    type_register_static(&xbiu_info);
}
type_init(xbiu_register_types)
