/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_MOD_H
#define HW_IFX16_MOD_H

#include "hw/core/clock.h"
#include "hw/core/sysbus.h"
#include "qemu/debug-regs.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

/* Registers lie above the memory that is visible at the same addresses. */
#define IFX16_REGISTER_PRIORITY 2

#define TYPE_IFX16_MODULE "ifx16-module"
OBJECT_DECLARE_TYPE(Ifx16Module, Ifx16ModuleClass, IFX16_MODULE)

struct Ifx16Module {
    SysBusDevice parent_obj;
    DebugChannel dbg;
};

typedef struct Ifx16Window {
    char *name;
    uint32_t size;
} Ifx16Window;

/*
 * A module with 16-bit registers. Offsets are positions in its register map;
 * the SoC places every register at its own address.
 */
struct Ifx16ModuleClass {
    SysBusDeviceClass parent_class;

    const DebugRegs *regs;
    uint32_t (*read)(Ifx16Module *module, uint32_t offset);
    void (*write)(Ifx16Module *module, uint32_t offset, uint32_t value);
    /*
     * Without it every register is a window of its own, named after the register
     * table. The name is allocated for the caller.
     */
    Ifx16Window (*get_window)(uint32_t offset);
};

/* With clears_other_byte a byte write to a register zeroes its other byte, otherwise it keeps it. */
void ifx16_module_map(
    Ifx16Module *module,
    MemoryRegion *space,
    uint32_t offset,
    uint32_t addr,
    bool clears_other_byte
);

/*
 * Places one register of a module with an ordinary register map at its own address. The owner must not be the module.
 */
void ifx16_map_register(
    Object *owner,
    MemoryRegion *registers,
    MemoryRegion *space,
    uint32_t offset,
    uint32_t addr,
    bool clears_other_byte
);

typedef void Ifx16CounterOverflow(void *opaque);

/* The free-running divider of a module clock, computed from the virtual time. */
typedef struct Ifx16Prescaler {
    const Clock *clock;
    int64_t start;
    uint64_t start_cycles;
} Ifx16Prescaler;

extern const VMStateDescription vmstate_ifx16_prescaler;

void ifx16_prescaler_reset(Ifx16Prescaler *prescaler);
/* Counts the cycles of the old period. The owner calls it for ClockPreUpdate of the clock. */
void ifx16_prescaler_rebase(Ifx16Prescaler *prescaler);

/* A 16-bit counter of the pulses of a prescaler. Counters with a common prescaler count at the same moments. */
typedef struct Ifx16Counter {
    const Ifx16Prescaler *prescaler;
    QEMUTimer *timer;
    Ifx16CounterOverflow *overflow;
    void *opaque;

    uint32_t divider;
    uint16_t count;
    bool is_running;
    bool is_down;
    /* The number of the prescaler pulse at which count was valid. */
    uint64_t start_pulse;
} Ifx16Counter;

extern const VMStateDescription vmstate_ifx16_counter;

void ifx16_counter_init(
    Ifx16Counter *counter,
    const Ifx16Prescaler *prescaler,
    Ifx16CounterOverflow *overflow,
    void *opaque
);
void ifx16_counter_configure(Ifx16Counter *counter, uint32_t divider, bool is_running, bool is_down);
uint16_t ifx16_counter_get(const Ifx16Counter *counter);
void ifx16_counter_set(Ifx16Counter *counter, uint16_t count);
/* For the overflow callback: the counter goes on from count without losing the pulses since the overflow. */
void ifx16_counter_reload(Ifx16Counter *counter, uint16_t count);
/* The owner calls it for ClockUpdate of the clock. */
void ifx16_counter_schedule(Ifx16Counter *counter);

#endif
