/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_MICROWIRE "ti-microwire"
OBJECT_DECLARE_SIMPLE_TYPE(TiMicrowire, TI_MICROWIRE)

enum MicrowireChipSelect {
    MICROWIRE_CS0,
    MICROWIRE_CS3,
    MICROWIRE_CHIP_SELECTS,
};

struct TiMicrowire {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    qemu_irq irq_tx;
    qemu_irq irq_rx;
    qemu_irq cs[MICROWIRE_CHIP_SELECTS];
    bool is_held_in_reset;

    uint16_t csr;
    uint16_t sr1;
    uint16_t sr2;
    uint16_t sr3;
    uint16_t sr4;
    uint16_t sr5;
};

/* SPRU686 Tables 4-6: CS_CMD drives the chip-select of the INDEX device to its CSxCS_LVL, the others stay inactive. */
static bool microwire_get_cs_level(TiMicrowire *p, enum MicrowireChipSelect cs) {
    uint16_t index = p->csr & MICROWIRE_CSR_INDEX;
    bool is_selected = index == (cs == MICROWIRE_CS3 ? MICROWIRE_CSR_INDEX_CS3 : MICROWIRE_CSR_INDEX_CS0);
    bool active_level = cs == MICROWIRE_CS3 ? (p->sr2 & MICROWIRE_SR2_CS3CS_LVL) : (p->sr1 & MICROWIRE_SR1_CS0CS_LVL);
    bool is_active = is_selected && (p->csr & MICROWIRE_CSR_CS_CMD);

    return is_active ? active_level : !active_level;
}

static void microwire_update_cs(TiMicrowire *p) {
    for (int i = 0; i < MICROWIRE_CHIP_SELECTS; i++)
        qemu_set_irq(p->cs[i], microwire_get_cs_level(p, i));
}

static void microwire_write_csr(TiMicrowire *p, uint16_t value) {
    if (value & MICROWIRE_CSR_START)
        DEBUG_UNIMP(&p->dbg, "serial transfers are not modelled\n");
    p->csr = value & ~MICROWIRE_CSR_START;
    microwire_update_cs(p);
}

static uint64_t microwire_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiMicrowire *p = opaque;

    switch (addr) {
        case MICROWIRE_CSR:
            return p->csr;
        case MICROWIRE_SR1:
            return p->sr1;
        case MICROWIRE_SR2:
            return p->sr2;
        case MICROWIRE_SR3:
            return p->sr3;
        case MICROWIRE_SR4:
            return p->sr4;
        case MICROWIRE_SR5:
            return p->sr5;
        default:
            return 0;
    }
}

static void microwire_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiMicrowire *p = opaque;

    if (p->is_held_in_reset)
        return;
    switch (addr) {
        case MICROWIRE_TDR:
            DEBUG_UNIMP(&p->dbg, "serial transfers are not modelled\n");
            break;
        case MICROWIRE_CSR:
            microwire_write_csr(p, value);
            break;
        case MICROWIRE_SR1:
            p->sr1 = value;
            microwire_update_cs(p);
            break;
        case MICROWIRE_SR2:
            p->sr2 = value;
            microwire_update_cs(p);
            break;
        case MICROWIRE_SR3:
            p->sr3 = value;
            break;
        case MICROWIRE_SR4:
            p->sr4 = value;
            break;
        case MICROWIRE_SR5:
            p->sr5 = value;
            break;
    }
}

static const MemoryRegionOps microwire_io_ops = {
    .read = microwire_io_read,
    .write = microwire_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

/* SPRU686 Tables 4-9: the CSR flags, the CSxCS_LVL bits and SR3-SR5 reset to 0; the undefined fields read 0 too. */
static void microwire_reset(TiMicrowire *p) {
    p->csr = 0;
    p->sr1 = 0;
    p->sr2 = 0;
    p->sr3 = 0;
    p->sr4 = 0;
    p->sr5 = 0;
    microwire_update_cs(p);
}

/* SPRU678A Table 14: ARM_RSTCT2.PER_EN releases MPUPER_nRST of the MPU TIPB peripherals. */
static void microwire_handle_nreset(void *opaque, int _n, int level) {
    TiMicrowire *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        microwire_reset(p);
}

static void microwire_init(Object *obj) {
    TiMicrowire *p = TI_MICROWIRE(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &microwire_io_ops, p, TYPE_TI_MICROWIRE, MICROWIRE_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_tx);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_rx);
    qdev_init_gpio_out_named(dev, &p->cs[MICROWIRE_CS0], "CS0", 1);
    qdev_init_gpio_out_named(dev, &p->cs[MICROWIRE_CS3], "CS3", 1);
    qdev_init_gpio_in_named(dev, microwire_handle_nreset, "NRESET", 1);
}

static void microwire_realize(DeviceState *dev, Error **_errp) {
    TiMicrowire *p = TI_MICROWIRE(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_microwire_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void microwire_reset_hold(Object *obj, ResetType _type) {
    microwire_reset(TI_MICROWIRE(obj));
}

static void microwire_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = microwire_realize;
    RESETTABLE_CLASS(klass)->phases.hold = microwire_reset_hold;
}

static const TypeInfo microwire_types[] = {
    {
        .name = TYPE_TI_MICROWIRE,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiMicrowire),
        .instance_init = microwire_init,
        .class_init = microwire_class_init,
    },
};

DEFINE_TYPES(microwire_types)
