/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_UART_TIPB_SWITCH "ti-uart-tipb-switch"
OBJECT_DECLARE_SIMPLE_TYPE(TiUartTipbSwitch, TI_UART_TIPB_SWITCH)

#define SWITCH_UARTS 3
#define SWITCH_MPU_STEP (UART_TIPB_SWITCH_RHSW_ARM_CNF1 - UART_TIPB_SWITCH_RHSW_ARM_CNF0)
#define SWITCH_CNF_OFFSET 0
#define SWITCH_STA_OFFSET (UART_TIPB_SWITCH_RHSW_ARM_STA0 - UART_TIPB_SWITCH_RHSW_ARM_CNF0)
/*
 * SPRS197D Table 3-66: the DSP registers RHSW_DSP_CNFn and RHSW_DSP_STAn sit at DSP words 0xE400 + 0x10 * n and
 * 0xE402 + 0x10 * n, so the MPUI shows them 0x20 bytes apart. Their fields match the MPU ones (SPRU676 Tables 10-11).
 */
#define SWITCH_DSP_STEP 0x20
#define SWITCH_DSP_IO_SIZE 0x100
#define SWITCH_STA_RESET UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_NORMAL

typedef enum UartTipbSwitchSide {
    SWITCH_SIDE_MPU,
    SWITCH_SIDE_DSP,
} UartTipbSwitchSide;

struct TiUartTipbSwitch {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion dsp_mmio;
    DebugChannel dbg;
    /* The DSP view addresses the registers in other steps than the register table of dbg. */
    DebugChannel dsp_dbg;
    TiTipbPort tipb;
    TiTipbPort dsp_tipb;
    qemu_irq mpu_lock_lines[SWITCH_UARTS];
    qemu_irq dsp_lock_lines[SWITCH_UARTS];

    bool is_mpu_locked[SWITCH_UARTS];
    bool is_dsp_locked[SWITCH_UARTS];
    uint16_t status[SWITCH_UARTS];
};

static uint16_t uart_tipb_switch_read_cnf(TiUartTipbSwitch *p, int uart) {
    uint16_t value = 0;

    if (p->is_mpu_locked[uart])
        value |= UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK;
    if (p->is_dsp_locked[uart])
        value |= UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK;
    return value;
}

/*
 * SPRU676 sections 2.4 and 2.5: each side writes only its own lock bit, and the other side must unlock first. A lock
 * request while the other side holds the UART is refused and reported as a lock error.
 */
static void uart_tipb_switch_write_cnf(TiUartTipbSwitch *p, int uart, UartTipbSwitchSide side, uint16_t value) {
    bool *own = side == SWITCH_SIDE_MPU ? &p->is_mpu_locked[uart] : &p->is_dsp_locked[uart];
    bool *other = side == SWITCH_SIDE_MPU ? &p->is_dsp_locked[uart] : &p->is_mpu_locked[uart];
    uint16_t lock = side == SWITCH_SIDE_MPU ? UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK :
        UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK;
    bool is_lock_request = value & lock;

    if (is_lock_request && *other) {
        DEBUG_GUEST_ERROR(&p->dbg, "UART%d lock refused: the other bus holds it\n", uart + 1);
        p->status[uart] = (p->status[uart] | UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_BOTH_LCK_ERR) &
            ~UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ;
        return;
    }
    *own = is_lock_request;
    qemu_set_irq(p->mpu_lock_lines[uart], p->is_mpu_locked[uart]);
    qemu_set_irq(p->dsp_lock_lines[uart], p->is_dsp_locked[uart]);
}

/* SPRU676 Table 8: writing 0 to RHSW_ERR_NIRQ clears the error line and every status bit. */
static void uart_tipb_switch_write_sta(TiUartTipbSwitch *p, int uart, uint16_t value) {
    if (!(value & UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ))
        p->status[uart] = SWITCH_STA_RESET;
}

static uint64_t uart_tipb_switch_read(TiUartTipbSwitch *p, int uart, hwaddr reg) {
    if (uart >= SWITCH_UARTS)
        return 0;
    switch (reg) {
        case SWITCH_CNF_OFFSET:
            return uart_tipb_switch_read_cnf(p, uart);
        case SWITCH_STA_OFFSET:
            return p->status[uart];
        default:
            return 0;
    }
}

static void uart_tipb_switch_write(TiUartTipbSwitch *p, int uart, hwaddr reg, UartTipbSwitchSide side, uint16_t value) {
    if (uart >= SWITCH_UARTS)
        return;
    switch (reg) {
        case SWITCH_CNF_OFFSET:
            uart_tipb_switch_write_cnf(p, uart, side, value);
            break;
        case SWITCH_STA_OFFSET:
            uart_tipb_switch_write_sta(p, uart, value);
            break;
        default:
            break;
    }
}

static uint64_t uart_tipb_switch_io_read(void *opaque, hwaddr addr, unsigned _size) {
    return uart_tipb_switch_read(opaque, addr / SWITCH_MPU_STEP, addr % SWITCH_MPU_STEP);
}

static void uart_tipb_switch_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    uart_tipb_switch_write(opaque, addr / SWITCH_MPU_STEP, addr % SWITCH_MPU_STEP, SWITCH_SIDE_MPU, value);
}

static uint64_t uart_tipb_switch_dsp_io_read(void *opaque, hwaddr addr, unsigned _size) {
    return uart_tipb_switch_read(opaque, addr / SWITCH_DSP_STEP, addr % SWITCH_DSP_STEP);
}

static void uart_tipb_switch_dsp_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    uart_tipb_switch_write(opaque, addr / SWITCH_DSP_STEP, addr % SWITCH_DSP_STEP, SWITCH_SIDE_DSP, value);
}

static const MemoryRegionOps uart_tipb_switch_io_ops = {
    .read = uart_tipb_switch_io_read,
    .write = uart_tipb_switch_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static const MemoryRegionOps uart_tipb_switch_dsp_io_ops = {
    .read = uart_tipb_switch_dsp_io_read,
    .write = uart_tipb_switch_dsp_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void uart_tipb_switch_init(Object *obj) {
    TiUartTipbSwitch *p = TI_UART_TIPB_SWITCH(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &uart_tipb_switch_io_ops, p, TYPE_TI_UART_TIPB_SWITCH,
        UART_TIPB_SWITCH_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    memory_region_init_io(&p->dsp_mmio, obj, &uart_tipb_switch_dsp_io_ops, p, TYPE_TI_UART_TIPB_SWITCH "-dsp",
        SWITCH_DSP_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->dsp_mmio);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    ti_tipb_port_init(&p->dsp_tipb, &p->dsp_mmio, &p->dsp_dbg);
    qdev_init_gpio_out_named(dev, p->mpu_lock_lines, "MPU_LOCK", SWITCH_UARTS);
    qdev_init_gpio_out_named(dev, p->dsp_lock_lines, "DSP_LOCK", SWITCH_UARTS);
}

static void uart_tipb_switch_realize(DeviceState *dev, Error **_errp) {
    TiUartTipbSwitch *p = TI_UART_TIPB_SWITCH(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_uart_tipb_switch_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    debug_channel_init_device(&p->dsp_dbg, dev);
    debug_channel_attach_mr(&p->dsp_dbg, &p->dsp_mmio, 0);
    ti_tipb_port_realize(&p->tipb);
    ti_tipb_port_realize(&p->dsp_tipb);
}

/* SPRS197D Table 3-66 and SPRU676 Tables 7-8: every UART starts locked by the MPU. */
static void uart_tipb_switch_reset_hold(Object *obj, ResetType _type) {
    TiUartTipbSwitch *p = TI_UART_TIPB_SWITCH(obj);

    for (int i = 0; i < SWITCH_UARTS; i++) {
        p->is_mpu_locked[i] = true;
        p->is_dsp_locked[i] = false;
        p->status[i] = SWITCH_STA_RESET;
        qemu_irq_raise(p->mpu_lock_lines[i]);
        qemu_irq_lower(p->dsp_lock_lines[i]);
    }
}

static void uart_tipb_switch_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = uart_tipb_switch_realize;
    RESETTABLE_CLASS(klass)->phases.hold = uart_tipb_switch_reset_hold;
}

static const TypeInfo uart_tipb_switch_types[] = {
    {
        .name = TYPE_TI_UART_TIPB_SWITCH,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiUartTipbSwitch),
        .instance_init = uart_tipb_switch_init,
        .class_init = uart_tipb_switch_class_init,
    },
};

DEFINE_TYPES(uart_tipb_switch_types)
