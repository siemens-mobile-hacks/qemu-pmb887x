/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_GPU_ATI_DSP_MODULES_H
#define HW_GPU_ATI_DSP_MODULES_H

#include "hw/core/cpu.h"
#include "hw/core/qdev.h"
#include "system/debug-channel.h"
#include "system/memory.h"

#define ATI_DSP_CHIP_MEMORY_SIZE 0x1000000
/* Every window has the size of the chip memory. */
#define ATI_DSP_WINDOW_SHIFT 24

/*
 * The modules of the register block. Every module exposes one region with 32-bit registers. Accesses come from the host
 * with the BQL and from the core without it.
 */

/*
 * Run control and host interrupts.
 *
 * Lines: input RESET; inputs EVENT, one for each of enum AtiDspEvent; output STALL, high while the core may not run;
 * output INT; output REARM, a pulse when a memory event may be raised again.
 */
#define TYPE_ATI_DSP_CTRL "ati-dsp-ctrl"
OBJECT_DECLARE_SIMPLE_TYPE(AtiDspCtrl, ATI_DSP_CTRL)

/* In the order of the INT_STATUS bits */
enum AtiDspEvent {
    ATI_DSP_EVENT_UNMAPPED_ACCESS,
    ATI_DSP_EVENT_MEMORY_READ,
    ATI_DSP_EVENT_MEMORY_WRITE,
    /* A bus access that never completes */
    ATI_DSP_EVENT_BUS_HANG,
    ATI_DSP_EVENTS,
};

struct AtiDspCtrl {
    DeviceState parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq stall_out;
    qemu_irq int_out;
    qemu_irq rearm_out;
    uint8_t index;

    bool is_in_reset;
    bool is_hung;
    uint32_t unk00;
    uint32_t int_enable;
    uint32_t int_status;
    uint32_t doorbell;
    uint32_t run;
    uint32_t unk1c;
};

/* Whether the next event of this kind changes nothing. May be called without the BQL. */
bool ati_dsp_ctrl_ignores_event(AtiDspCtrl *ctrl, enum AtiDspEvent event);
/* May be called without the BQL */
bool ati_dsp_ctrl_has_event(AtiDspCtrl *ctrl, enum AtiDspEvent event);

#define TYPE_ATI_DSP_MAILBOX "ati-dsp-mailbox"
OBJECT_DECLARE_SIMPLE_TYPE(AtiDspMailbox, ATI_DSP_MAILBOX)

#define ATI_DSP_MAILBOXES 8

struct AtiDspMailbox {
    DeviceState parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t words[ATI_DSP_MAILBOXES];
};

/* Windows between the core and the chip memory. Line: output UPDATE, a pulse when a window has moved. */
#define TYPE_ATI_DSP_PMB "ati-dsp-pmb"
OBJECT_DECLARE_SIMPLE_TYPE(AtiDspPmb, ATI_DSP_PMB)

enum AtiDspWindow {
    ATI_DSP_WINDOW_CACHE0,
    ATI_DSP_WINDOW_CACHE1,
    ATI_DSP_WINDOW_CACHE2,
    ATI_DSP_WINDOW_CACHE3,
    ATI_DSP_WINDOW_NONCACHE0,
    ATI_DSP_WINDOW_NONCACHE1,
    ATI_DSP_WINDOWS,
};

struct AtiDspPmb {
    DeviceState parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq update_out;
    uint32_t offsets[ATI_DSP_WINDOWS];
    uint32_t sizes[ATI_DSP_WINDOWS];
    uint32_t access_delay;
};

enum AtiDspWindow ati_dsp_pmb_get_window(uint32_t bus_address);
/* The next two may be called without the BQL. */
uint32_t ati_dsp_pmb_get_base(AtiDspPmb *pmb, enum AtiDspWindow window);
/* The chip memory behind an address on the bus of the core */
uint32_t ati_dsp_pmb_get_chip_address(AtiDspPmb *pmb, uint32_t bus_address);

#define TYPE_ATI_DSP_SEMAPHORE "ati-dsp-semaphore"
OBJECT_DECLARE_SIMPLE_TYPE(AtiDspSemaphore, ATI_DSP_SEMAPHORE)

#define ATI_DSP_SEMAPHORES 16

struct AtiDspSemaphore {
    DeviceState parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t locked[ATI_DSP_SEMAPHORES];
};

/* The trace port of the core. Links: cpu, pmb. Line: input RESET. */
#define TYPE_ATI_DSP_DEBUG "ati-dsp-debug"
OBJECT_DECLARE_SIMPLE_TYPE(AtiDspDebug, ATI_DSP_DEBUG)

struct AtiDspDebug {
    DeviceState parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    CPUState *cpu;
    AtiDspPmb *pmb;
    AddressSpace *chip_as;
    uint8_t index;
    bool is_in_reset;
    uint32_t unk3c;
    uint32_t read_count;
};

#endif
