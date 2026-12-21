#pragma once
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/irq.h"
#include "qemu/debug-regs.h"
#include "system/memory.h"

typedef struct pmb887x_clc_guard_t pmb887x_clc_guard_t;
typedef struct pmb887x_clc_reg_t pmb887x_clc_reg_t;
typedef struct pmb887x_src_reg_t pmb887x_src_reg_t;
typedef struct pmb887x_srb_reg_t pmb887x_srb_reg_t;
typedef struct pmb887x_srb_ext_reg_t pmb887x_srb_ext_reg_t;

enum pmb887x_clc_flag_t {
    PMB887X_CLC_IGNORE_DISR = BIT(0),
    PMB887X_CLC_ABORT_READ_WHEN_OFF = BIT(1),
    PMB887X_CLC_ZERO_READ_WHEN_OFF = BIT(2),
    PMB887X_CLC_GATE_ON_RMC = BIT(3),
};

struct pmb887x_clc_guard_t {
    pmb887x_clc_reg_t *clc;
    uint32_t flags;
    DebugChannel *dbg;
    MemoryRegion *mmio;
    const MemoryRegionOps *full_ops;
    void *full_opaque;
    MemoryRegionOps guarded_ops;
};

struct pmb887x_clc_reg_t {
    uint32_t value;
    Clock *clock;
    DeviceState *device;
    uint32_t frequency_hz;
    void (*callback)(void *);
    void *callback_opaque;
    pmb887x_clc_guard_t guard;
    pmb887x_clc_guard_t extra_guard;
    uint64_t offset;
    uint32_t flags;
    bool sleeping;
};

struct pmb887x_src_reg_t {
    uint32_t value;
    qemu_irq irq;
    bool last_irq_state;
};

struct pmb887x_srb_reg_t {
    qemu_irq *irq;
    int irq_n;
    bool *last_irq_state;
    uint32_t *irq_events;

    uint32_t last_state;
    uint32_t imsc;
    uint32_t ris;
    uint32_t dmae;

    int (*irq_router)(void *, int);
    void *irq_router_opaque;

    void (*event_handler)(void *, uint32_t, int);
    void *event_handler_opaque;
};

struct pmb887x_srb_ext_reg_t {
    pmb887x_srb_reg_t *parent;
    uint32_t events;
    uint32_t imsc;
    uint32_t ris;
};

// Clock Control Register
void pmb887x_clc_init(pmb887x_clc_reg_t *reg, DeviceState *dev);
void pmb887x_clc_set_flags(pmb887x_clc_reg_t *reg, uint32_t flags);
void pmb887x_clc_pause_timer(QEMUTimer *timer, int64_t *remaining_ns);
bool pmb887x_clc_resume_timer(QEMUTimer *timer, int64_t *remaining_ns);
void pmb887x_clc_set_callback(pmb887x_clc_reg_t *reg, void (*callback)(void *), void *opaque);
uint8_t pmb887x_clc_get_rmc(pmb887x_clc_reg_t *reg);
uint8_t pmb887x_clc_is_enabled(pmb887x_clc_reg_t *reg);
uint32_t pmb887x_clc_get_input_hz(pmb887x_clc_reg_t *reg);
uint32_t pmb887x_clc_get_hz(pmb887x_clc_reg_t *reg);
uint32_t pmb887x_clc_get(pmb887x_clc_reg_t *reg);
void pmb887x_clc_set(pmb887x_clc_reg_t *reg, uint32_t value);
void pmb887x_clc_guard_mmio(pmb887x_clc_reg_t *reg, DebugChannel *dbg, MemoryRegion *mmio, uint64_t clc_offset);
void pmb887x_clc_guard_extra_mmio(pmb887x_clc_reg_t *reg, DebugChannel *dbg, MemoryRegion *mmio, uint32_t flags);

// Service Routing Config
void pmb887x_src_init(pmb887x_src_reg_t *reg, qemu_irq irq);
void pmb887x_src_reset(pmb887x_src_reg_t *reg);
uint32_t pmb887x_src_get(pmb887x_src_reg_t *reg);
void pmb887x_src_set(pmb887x_src_reg_t *reg, uint32_t value);
void pmb887x_src_update(pmb887x_src_reg_t *reg, uint32_t clear, uint32_t set);

// Service Request Block
void pmb887x_srb_init(pmb887x_srb_reg_t *reg, qemu_irq *irq, int irq_n);
void pmb887x_srb_destroy(pmb887x_srb_reg_t *reg);
void pmb887x_srb_reset(pmb887x_srb_reg_t *reg);
void pmb887x_srb_set_irq_router(pmb887x_srb_reg_t *reg, void *opaque, int (*callback)(void *, int));
void pmb887x_srb_set_event_handler(pmb887x_srb_reg_t *reg, void *opaque, void (*callback)(void *, uint32_t, int));

uint32_t pmb887x_srb_get_imsc(pmb887x_srb_reg_t *reg);
uint32_t pmb887x_srb_get_mis(pmb887x_srb_reg_t *reg);
uint32_t pmb887x_srb_get_ris(pmb887x_srb_reg_t *reg);
uint32_t pmb887x_srb_get_dmae(pmb887x_srb_reg_t *reg);
uint32_t pmb887x_srb_get_ris_dma(pmb887x_srb_reg_t *reg);

void pmb887x_srb_set_imsc(pmb887x_srb_reg_t *reg, uint32_t value);
void pmb887x_srb_set_icr(pmb887x_srb_reg_t *reg, uint32_t value);
void pmb887x_srb_set_isr(pmb887x_srb_reg_t *reg, uint32_t value);
void pmb887x_srb_set_dmae(pmb887x_srb_reg_t *reg, uint32_t value);

// Service Request Block Extended
void pmb887x_srb_ext_init(pmb887x_srb_ext_reg_t *reg, pmb887x_srb_reg_t *parent, uint32_t events);
void pmb887x_srb_ext_reset(pmb887x_srb_ext_reg_t *reg);

uint32_t pmb887x_srb_ext_get_imsc(pmb887x_srb_ext_reg_t *reg);
uint32_t pmb887x_srb_ext_get_mis(pmb887x_srb_ext_reg_t *reg);
uint32_t pmb887x_srb_ext_get_ris(pmb887x_srb_ext_reg_t *reg);

void pmb887x_srb_ext_set_imsc(pmb887x_srb_ext_reg_t *reg, uint32_t value);
void pmb887x_srb_ext_set_icr(pmb887x_srb_ext_reg_t *reg, uint32_t value);
void pmb887x_srb_ext_set_isr(pmb887x_srb_ext_reg_t *reg, uint32_t value);

void pmb887x_mod_debug_init(
    DebugChannel *ch,
    DeviceState *dev,
    MemoryRegion *mmio,
    const DebugRegs *regs
);
