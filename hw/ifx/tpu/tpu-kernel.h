/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/ssi/three-wire-serial.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define TYPE_IFX_TPU_KERNEL "ifx-tpu-kernel"
OBJECT_DECLARE_TYPE(IfxTpuKernel, IfxTpuKernelClass, IFX_TPU_KERNEL)

#define TPU_RAM_WORDS 1024
#define TPU_RF_RAM_WORDS 512
#define TPU_TIMER_RAM_BASE TPU_RF_RAM_WORDS
#define TPU_COMPARE_COUNT 2
#define TPU_GP_COUNT 5
#define TPU_RFSSC_STROBE_COUNT 4U

enum TpuRequest {
    TPU_REQUEST_INT0,
    TPU_REQUEST_INT1,
    TPU_REQUEST_GP0,
    TPU_REQUEST_RFSSC = TPU_REQUEST_GP0 + TPU_GP_COUNT,
    TPU_REQUEST_COUNT,
};

enum TpuSignal {
    TPU_SIGNAL_EQON,
    TPU_SIGNAL_MONON,
    TPU_SIGNAL_SCON,
    TPU_SIGNAL_FCON,
    TPU_SIGNAL_RXON,
    TPU_SIGNAL_TXON,
    TPU_SIGNAL_CODON,
    TPU_SIGNAL_FRAME,
    TPU_SIGNAL_SYSMCU,
    TPU_SIGNAL_MONON2,
    TPU_SIGNAL_TPU14,
    TPU_SIGNAL_TPU15,
    TPU_SIGNAL_COUNT,
};

typedef struct IfxTpuConfig IfxTpuConfig;
typedef struct TpuEvent TpuEvent;
struct TpuEvent {
    uint16_t address;
    uint16_t control;
    uint16_t compare;
    uint16_t timer_bits_low;
};

struct IfxTpuKernel {
    SysBusDevice parent_obj;
    const IfxTpuKernelClass *klass;
    DebugChannel dbg;
    uint32_t module_id;
    const IfxTpuConfig *config;

    uint16_t ram[TPU_RAM_WORDS];
    uint32_t correction;
    uint32_t overflow;
    uint32_t offset;
    uint32_t param;
    uint32_t skip;
    uint32_t intr[TPU_COMPARE_COUNT];

    qemu_irq rfclk;
    qemu_irq rfdata;
    qemu_irq rfstr[TPU_RFSSC_STROBE_COUNT];
    qemu_irq signal_outputs[TPU_SIGNAL_COUNT];
    qemu_irq adctrig;
    ThreeWireSerialBus *rfssc_bus[TPU_RFSSC_STROBE_COUNT];
    Clock *gsm_clock;
    qemu_irq slpstart;
    uint16_t signals;

    uint32_t gsmclk1;
    uint32_t gsmclk2;
    uint32_t gsmclk3;

    uint32_t ceap;
    uint32_t eapt;
    uint32_t eapb;
    uint32_t next_eapt;
    uint32_t next_eapb;
    uint32_t tger;
    uint32_t next_tger;
    uint32_t rfcon1;
    uint32_t rfcon2;
    uint16_t rfssc_tb;
    bool rfssc_buffer_full;
    bool rfssc_shifting;
    bool rfssc_start_pending;
    bool rfssc_series;
    bool rfssc_series_burst;
    bool rfssc_strobe_asserted;
    uint8_t rfssc_strobe;
    uint32_t rfssc_series_index;
    uint32_t rfssc_series_limit;
    int64_t rfssc_deadline;
    QEMUTimer *rfssc_timer;
    uint32_t fade;

    uint32_t irq_fired;
    QEMUTimer *timer;

    bool enabled;
    uint32_t freq;
    uint32_t counter_input_hz;
    uint32_t reference_counter;
    uint32_t current_counter;
    uint32_t active_offset;
    int64_t start;
    uint64_t start_ticks;
    int64_t next;
    uint32_t frame_ticks;
    uint32_t next_frame_ticks;
    bool frame_corrected;
    TpuEvent event;
    bool event_pending;
    bool clock_stopped;
    int64_t stop_ns;
    int32_t timing_advance;
    uint32_t triggers;

    uint32_t L;
    uint32_t K;

    uint32_t unk;
};

/* The clock and the interrupt requests, which depend on how the chip connects the module. */
struct IfxTpuKernelClass {
    SysBusDeviceClass parent_class;

    uint32_t (*get_clock_hz)(IfxTpuKernel *p);
    bool (*is_enabled)(IfxTpuKernel *p);
    void (*raise_request)(IfxTpuKernel *p, enum TpuRequest request);
};

typedef struct TpuRegisterMap {
    uint32_t size;
    const DebugRegs *debug_regs;
    uint32_t (*read)(IfxTpuKernel *p, uint32_t offset, unsigned size);
    void (*write)(IfxTpuKernel *p, uint32_t offset, uint32_t value, unsigned size);
} TpuRegisterMap;

extern const TpuRegisterMap ifx_tpu_register_map_16;
extern const TpuRegisterMap ifx_tpu_register_map_32;

uint32_t ifx_tpu_kernel_read(IfxTpuKernel *p, uint32_t offset, unsigned size);
void ifx_tpu_kernel_write(IfxTpuKernel *p, uint32_t offset, uint32_t value, unsigned size);
void ifx_tpu_kernel_write_ram(IfxTpuKernel *p, uint32_t index, uint16_t value);
void ifx_tpu_kernel_realize(IfxTpuKernel *p);
void ifx_tpu_kernel_reset(IfxTpuKernel *p);
/* Follows a change of the clock or of the parameters. */
void ifx_tpu_kernel_update(IfxTpuKernel *p);
void ifx_tpu_kernel_advance_rfssc(IfxTpuKernel *p, int64_t now);
int64_t ifx_tpu_kernel_stop_clock(IfxTpuKernel *p);
void ifx_tpu_kernel_resume_clock(IfxTpuKernel *p, int64_t resume_ns);
