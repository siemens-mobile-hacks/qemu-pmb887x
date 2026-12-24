/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_MCBSP "ti-mcbsp"
OBJECT_DECLARE_SIMPLE_TYPE(TiMcbsp, TI_MCBSP)

#define MCBSP_INTERRUPTS 3
#define MCBSP_REGS (MCBSP_IO_SIZE / 2)
/* SPRU592E Figure 12-6: SRGR1.CLKGDV and SRGR2.CLKSM reset to 1. */
#define MCBSP_SRGR1_RESET 0x0001
#define MCBSP_SRGR2_RESET 0x2000

enum McbspPin {
    MCBSP_PIN_CLKX,
    MCBSP_PIN_FSX,
    MCBSP_PIN_DX,
    MCBSP_PIN_CLKR,
    MCBSP_PIN_FSR,
    MCBSP_PIN_DR,
    MCBSP_PIN_CLKS,
    MCBSP_PINS,
};

static const char *const mcbsp_pin_names[MCBSP_PINS] = {
    [MCBSP_PIN_CLKX] = "CLKX",
    [MCBSP_PIN_FSX] = "FSX",
    [MCBSP_PIN_DX] = "DX",
    [MCBSP_PIN_CLKR] = "CLKR",
    [MCBSP_PIN_FSR] = "FSR",
    [MCBSP_PIN_DR] = "DR",
    [MCBSP_PIN_CLKS] = "CLKS",
};

typedef struct TiMcbspLine TiMcbspLine;

struct TiMcbspLine {
    TiMcbsp *mcbsp;
    enum McbspPin pin;
};

struct TiMcbsp {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    qemu_irq interrupts[MCBSP_INTERRUPTS];
    qemu_irq pins[MCBSP_PINS];
    TiMcbspLine inputs[MCBSP_PINS];

    uint16_t regs[MCBSP_REGS];
    uint8_t pin_levels;
    bool is_held_in_reset;
};

/* SPRU592E section 9.1: the transmitter pins are general-purpose I/O while XRST = 0 and XIOEN = 1. */
static bool mcbsp_is_tx_gpio(TiMcbsp *p) {
    return !(p->regs[MCBSP_SPCR2 / 2] & MCBSP_SPCR2_XRST) && (p->regs[MCBSP_PCR0 / 2] & MCBSP_PCR0_XIOEN);
}

/* SPRU592E section 9.1: the receiver pins are general-purpose I/O while RRST = 0 and RIOEN = 1. */
static bool mcbsp_is_rx_gpio(TiMcbsp *p) {
    return !(p->regs[MCBSP_SPCR1 / 2] & MCBSP_SPCR1_RRST) && (p->regs[MCBSP_PCR0 / 2] & MCBSP_PCR0_RIOEN);
}

static int mcbsp_get_gpio_output(uint16_t pcr, uint16_t mode, uint16_t value) {
    if (!(pcr & mode))
        return PIN_NET_RELEASED;
    return !!(pcr & value);
}

/* SPRU592E Table 9-1: the output value of each general-purpose output pin and the bit that selects it. */
static void mcbsp_update_pins(TiMcbsp *p) {
    uint16_t pcr = p->regs[MCBSP_PCR0 / 2];
    int levels[MCBSP_PINS];

    for (int i = 0; i < MCBSP_PINS; i++)
        levels[i] = PIN_NET_RELEASED;
    if (mcbsp_is_tx_gpio(p)) {
        levels[MCBSP_PIN_CLKX] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_CLKXM, MCBSP_PCR0_CLKXP);
        levels[MCBSP_PIN_FSX] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_FSXM, MCBSP_PCR0_FSXP);
        levels[MCBSP_PIN_DX] = !!(pcr & MCBSP_PCR0_DXSTAT);
    }
    if (mcbsp_is_rx_gpio(p)) {
        levels[MCBSP_PIN_CLKR] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_CLKRM, MCBSP_PCR0_CLKRP);
        levels[MCBSP_PIN_FSR] = mcbsp_get_gpio_output(pcr, MCBSP_PCR0_FSRM, MCBSP_PCR0_FSRP);
    }
    for (int i = 0; i < MCBSP_PINS; i++)
        qemu_set_irq(p->pins[i], levels[i]);
}

static uint16_t mcbsp_read_pin_bit(TiMcbsp *p, uint16_t pcr, enum McbspPin pin, uint16_t bit) {
    return (pcr & ~bit) | (extract32(p->pin_levels, pin, 1) ? bit : 0);
}

/* SPRU592E Table 9-1: the input value of each general-purpose input pin and the bit it is read from. */
static uint16_t mcbsp_read_pcr(TiMcbsp *p) {
    uint16_t pcr = p->regs[MCBSP_PCR0 / 2];
    bool is_tx_gpio = mcbsp_is_tx_gpio(p);
    bool is_rx_gpio = mcbsp_is_rx_gpio(p);

    if (is_tx_gpio && !(pcr & MCBSP_PCR0_CLKXM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_CLKX, MCBSP_PCR0_CLKXP);
    if (is_tx_gpio && !(pcr & MCBSP_PCR0_FSXM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_FSX, MCBSP_PCR0_FSXP);
    if (is_rx_gpio && !(pcr & MCBSP_PCR0_CLKRM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_CLKR, MCBSP_PCR0_CLKRP);
    if (is_rx_gpio && !(pcr & MCBSP_PCR0_FSRM))
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_FSR, MCBSP_PCR0_FSRP);
    if (is_rx_gpio)
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_DR, MCBSP_PCR0_DRSTAT);
    if (is_tx_gpio && is_rx_gpio)
        pcr = mcbsp_read_pin_bit(p, pcr, MCBSP_PIN_CLKS, MCBSP_PCR0_CLKSSTAT);
    return pcr;
}

static uint64_t mcbsp_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiMcbsp *p = opaque;

    switch (addr) {
        case MCBSP_DRR2:
        case MCBSP_DRR1:
        case MCBSP_DXR2:
        case MCBSP_DXR1:
            return 0;
        case MCBSP_PCR0:
            return mcbsp_read_pcr(p);
        default:
            return p->regs[addr / 2];
    }
}

static void mcbsp_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiMcbsp *p = opaque;

    if (p->is_held_in_reset)
        return;
    switch (addr) {
        case MCBSP_DRR2:
        case MCBSP_DRR1:
        case MCBSP_DXR2:
        case MCBSP_DXR1:
            break;
        case MCBSP_SPCR2:
        case MCBSP_SPCR1:
        case MCBSP_PCR0:
            p->regs[addr / 2] = value;
            mcbsp_update_pins(p);
            break;
        default:
            p->regs[addr / 2] = value;
            break;
    }
}

static const MemoryRegionOps mcbsp_io_ops = {
    .read = mcbsp_io_read,
    .write = mcbsp_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void mcbsp_handle_pin(void *opaque, int _n, int level) {
    TiMcbspLine *line = opaque;
    TiMcbsp *p = line->mcbsp;

    p->pin_levels = deposit32(p->pin_levels, line->pin, 1, level == 1);
}

/* SPRU592E Figure 12-6 and chapter 12: every other register resets to 0. */
static void mcbsp_reset(TiMcbsp *p) {
    memset(p->regs, 0, sizeof(p->regs));
    p->regs[MCBSP_SRGR1 / 2] = MCBSP_SRGR1_RESET;
    p->regs[MCBSP_SRGR2 / 2] = MCBSP_SRGR2_RESET;
    mcbsp_update_pins(p);
}

/* SPRU678A Tables 14 and 22: MPUPER_nRST or DSPPER_nRST resets the module. */
static void mcbsp_handle_nreset(void *opaque, int _n, int level) {
    TiMcbsp *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        mcbsp_reset(p);
}

static void mcbsp_init(Object *obj) {
    TiMcbsp *p = TI_MCBSP(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &mcbsp_io_ops, p, TYPE_TI_MCBSP, MCBSP_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < MCBSP_INTERRUPTS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->interrupts[i]);
    for (int i = 0; i < MCBSP_PINS; i++) {
        p->inputs[i] = (TiMcbspLine) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, mcbsp_handle_pin, &p->inputs[i], mcbsp_pin_names[i], 1);
        qdev_init_gpio_out_named(dev, &p->pins[i], mcbsp_pin_names[i], 1);
    }
    qdev_init_gpio_in_named(dev, mcbsp_handle_nreset, "NRESET", 1);
}

static void mcbsp_realize(DeviceState *dev, Error **_errp) {
    TiMcbsp *p = TI_MCBSP(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_mcbsp_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void mcbsp_reset_hold(Object *obj, ResetType _type) {
    mcbsp_reset(TI_MCBSP(obj));
}

static void mcbsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = mcbsp_realize;
    RESETTABLE_CLASS(klass)->phases.hold = mcbsp_reset_hold;
}

static const TypeInfo mcbsp_types[] = {
    {
        .name = TYPE_TI_MCBSP,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiMcbsp),
        .instance_init = mcbsp_init,
        .class_init = mcbsp_class_init,
    },
};

DEFINE_TYPES(mcbsp_types)
