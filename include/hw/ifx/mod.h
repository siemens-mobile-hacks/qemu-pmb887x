/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/irq.h"
#include "qemu/debug-regs.h"
#include "system/memory.h"

typedef struct IfxClcGuard IfxClcGuard;
typedef struct IfxClc IfxClc;
typedef struct IfxSrc IfxSrc;
typedef struct IfxSrb IfxSrb;
typedef struct IfxSrbExt IfxSrbExt;

enum IfxClcFlag {
    IFX_CLC_IGNORE_DISR = BIT(0),
    IFX_CLC_ABORT_READ_WHEN_OFF = BIT(1),
    IFX_CLC_ZERO_READ_WHEN_OFF = BIT(2),
    IFX_CLC_GATE_ON_RMC = BIT(3),
};

struct IfxClcGuard {
    IfxClc *clc;
    uint32_t flags;
    DebugChannel *dbg;
    MemoryRegion *mmio;
    const MemoryRegionOps *full_ops;
    void *full_opaque;
    MemoryRegionOps guarded_ops;
};

struct IfxClc {
    uint32_t value;
    Clock *clock;
    DeviceState *device;
    uint32_t frequency_hz;
    void (*callback)(void *);
    void *callback_opaque;
    IfxClcGuard guard;
    IfxClcGuard extra_guard;
    MemoryRegion *gated_mmio;
    uint64_t offset;
    uint32_t flags;
    bool sleeping;
};

struct IfxSrc {
    uint32_t value;
    qemu_irq irq;
    bool last_irq_state;
};

struct IfxSrb {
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

struct IfxSrbExt {
    IfxSrb *parent;
    uint32_t events;
    uint32_t imsc;
    uint32_t ris;
};

// Clock Control Register
void ifx_clc_init(IfxClc *reg, DeviceState *dev);
void ifx_clc_set_flags(IfxClc *reg, uint32_t flags);
void ifx_clc_pause_timer(QEMUTimer *timer, int64_t *remaining_ns);
bool ifx_clc_resume_timer(QEMUTimer *timer, int64_t *remaining_ns);
void ifx_clc_set_callback(IfxClc *reg, void (*callback)(void *), void *opaque);
uint8_t ifx_clc_get_rmc(IfxClc *reg);
uint8_t ifx_clc_is_enabled(IfxClc *reg);
uint32_t ifx_clc_get_input_hz(IfxClc *reg);
uint32_t ifx_clc_get_hz(IfxClc *reg);
uint32_t ifx_clc_get(IfxClc *reg);
void ifx_clc_set(IfxClc *reg, uint32_t value);
void ifx_clc_guard_mmio(IfxClc *reg, DebugChannel *dbg, MemoryRegion *mmio, uint64_t clc_offset);
void ifx_clc_guard_extra_mmio(IfxClc *reg, DebugChannel *dbg, MemoryRegion *mmio, uint32_t flags);
void ifx_clc_gate_mmio(IfxClc *reg, MemoryRegion *mmio);

// Service Routing Config
void ifx_src_init(IfxSrc *reg, qemu_irq irq);
void ifx_src_reset(IfxSrc *reg);
uint32_t ifx_src_get(IfxSrc *reg);
void ifx_src_set(IfxSrc *reg, uint32_t value);
void ifx_src_update(IfxSrc *reg, uint32_t clear, uint32_t set);

// Service Request Block
void ifx_srb_init(IfxSrb *reg, qemu_irq *irq, int irq_n);
void ifx_srb_destroy(IfxSrb *reg);
void ifx_srb_reset(IfxSrb *reg);
void ifx_srb_set_irq_router(IfxSrb *reg, void *opaque, int (*callback)(void *, int));
void ifx_srb_set_event_handler(IfxSrb *reg, void *opaque, void (*callback)(void *, uint32_t, int));

uint32_t ifx_srb_get_imsc(IfxSrb *reg);
uint32_t ifx_srb_get_mis(IfxSrb *reg);
uint32_t ifx_srb_get_ris(IfxSrb *reg);
uint32_t ifx_srb_get_dmae(IfxSrb *reg);
uint32_t ifx_srb_get_ris_dma(IfxSrb *reg);

void ifx_srb_set_imsc(IfxSrb *reg, uint32_t value);
void ifx_srb_set_icr(IfxSrb *reg, uint32_t value);
void ifx_srb_set_isr(IfxSrb *reg, uint32_t value);
void ifx_srb_set_dmae(IfxSrb *reg, uint32_t value);

// Service Request Block Extended
void ifx_srb_ext_init(IfxSrbExt *reg, IfxSrb *parent, uint32_t events);
void ifx_srb_ext_reset(IfxSrbExt *reg);

uint32_t ifx_srb_ext_get_imsc(IfxSrbExt *reg);
uint32_t ifx_srb_ext_get_mis(IfxSrbExt *reg);
uint32_t ifx_srb_ext_get_ris(IfxSrbExt *reg);

void ifx_srb_ext_set_imsc(IfxSrbExt *reg, uint32_t value);
void ifx_srb_ext_set_icr(IfxSrbExt *reg, uint32_t value);
void ifx_srb_ext_set_isr(IfxSrbExt *reg, uint32_t value);

void ifx_mod_debug_init(
    DebugChannel *ch,
    DeviceState *dev,
    MemoryRegion *mmio,
    const DebugRegs *regs
);
