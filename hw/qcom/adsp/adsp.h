/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/qcom/mod.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_ADSP "qcom-adsp"
OBJECT_DECLARE_SIMPLE_TYPE(QcomAdsp, QCOM_ADSP)

typedef struct AdspFirmware AdspFirmware;

enum AdspIrq {
    ADSP_IRQ_INT0,
    ADSP_IRQ_INT1,
    ADSP_IRQ_COUNT,
};

enum AdspBank {
    ADSP_BANK_A,
    ADSP_BANK_B,
    ADSP_BANK_C,
    ADSP_BANK_PROGRAM,
    ADSP_BANK_COUNT,
};

struct QcomAdsp {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion banks[ADSP_BANK_COUNT];
    DebugChannel dbg;
    QcomClockGate clock_gate;
    Clock *clock;
    qemu_irq irqs[ADSP_IRQ_COUNT];
    DeviceState *adie;
    DeviceState *gsm_core;
    uint32_t reset;
    AdspFirmware *firmware;
};

/* The memories as the DSP sees them; @addr is an offset in the window of the module. */
void *adsp_get_memory(QcomAdsp *p, uint32_t addr, size_t size);
uint16_t adsp_read16(QcomAdsp *p, uint32_t addr);
uint32_t adsp_read32(QcomAdsp *p, uint32_t addr);
void adsp_write16(QcomAdsp *p, uint32_t addr, uint16_t value);
