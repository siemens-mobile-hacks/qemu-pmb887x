/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/gsm/iq-bus.h"
#include "hw/qcom/mod.h"
#include "hw/ssi/sbi-bus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_MDSP "qcom-mdsp"
OBJECT_DECLARE_SIMPLE_TYPE(QcomMdsp, QCOM_MDSP)

typedef struct MdspFirmware MdspFirmware;

enum MdspIrq {
    MDSP_IRQ_INT0,
    MDSP_IRQ_INT1,
    MDSP_IRQ_INT2,
    MDSP_IRQ_INT3,
    MDSP_IRQ_INT4,
    MDSP_IRQ_INT5,
    MDSP_IRQ_COUNT,
};

enum MdspBank {
    MDSP_BANK_A,
    MDSP_BANK_B,
    MDSP_BANK_C,
    MDSP_BANK_PROGRAM,
    MDSP_BANK_COUNT,
};

struct QcomMdsp {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion banks[MDSP_BANK_COUNT];
    DebugChannel dbg;
    QcomClockGate clock_gate;
    Clock *clock;
    SbiBus *sbi;
    IQBus *rx_bus;
    IQBus *tx_bus;
    DeviceState *stmr;
    DeviceState *gsm_core;
    qemu_irq irqs[MDSP_IRQ_COUNT];
    uint32_t reset;
    MdspFirmware *firmware;
};

/* The memories as the DSP sees them; @addr is an offset in the window of the module. */
void *mdsp_get_memory(QcomMdsp *p, uint32_t addr, size_t size);
uint16_t mdsp_read16(QcomMdsp *p, uint32_t addr);
uint32_t mdsp_read32(QcomMdsp *p, uint32_t addr);
void mdsp_write16(QcomMdsp *p, uint32_t addr, uint16_t value);
void mdsp_write32(QcomMdsp *p, uint32_t addr, uint32_t value);
