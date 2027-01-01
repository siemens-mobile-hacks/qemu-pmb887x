/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/timer/pwm-bus.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define TYPE_IFX_CAPCOM_KERNEL "ifx-capcom-kernel"
OBJECT_DECLARE_TYPE(IfxCapcomKernel, IfxCapcomKernelClass, IFX_CAPCOM_KERNEL)

#define CAPCOM_ID_BASE 0x5000
#define CAPCOM_TIMER_COUNT      2
#define CAPCOM_CHANNEL_COUNT    8

typedef struct IfxCapcomTimer IfxCapcomTimer;
typedef struct IfxCapcomPwm IfxCapcomPwm;

enum CapcomEvent {
    CAPCOM_EVENT_T0,
    CAPCOM_EVENT_T1,
    CAPCOM_EVENT_CC0,
    CAPCOM_EVENTS = CAPCOM_EVENT_CC0 + CAPCOM_CHANNEL_COUNT,
};

struct IfxCapcomTimer {
    uint16_t value;
    uint16_t reload;
    uint32_t frequency_hz;
    uint64_t fractional_tick;
    int64_t last_update_ns;
    bool is_running;
};

struct IfxCapcomPwm {
    uint64_t frequency_millihz;
    uint16_t duty_per_mille;
    bool is_enabled;
};

struct IfxCapcomKernel {
    SysBusDevice parent_obj;
    /* The class of the object: a checked cast on every register access is too slow. */
    const IfxCapcomKernelClass *klass;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;
    /* A software write of a timer compares its channels with the new value. */
    bool compares_timer_writes;
    QEMUTimer *event_timer;

    PWMBus *outputs[CAPCOM_CHANNEL_COUNT];
    uint32_t edge_pairs;

    IfxCapcomTimer timers[CAPCOM_TIMER_COUNT];
    IfxCapcomPwm pwm[CAPCOM_CHANNEL_COUNT];
    uint16_t compare[CAPCOM_CHANNEL_COUNT];
    bool period_fired[CAPCOM_CHANNEL_COUNT];
    uint32_t inputs;
    uint32_t sampled_inputs;

    uint32_t clock_hz;
    uint64_t prescaler_nanoclocks;
    int64_t prescaler_update_ns;

    uint32_t pisel;
    uint32_t t01con;
    uint32_t ccm[2];
    uint32_t out;
    uint32_t ioc;
    uint32_t sem;
    uint32_t see;
    uint32_t drm;
};

/* The device around the module kernel: its clock and interrupt requests. */
struct IfxCapcomKernelClass {
    SysBusDeviceClass parent_class;

    uint32_t (*get_clock_hz)(IfxCapcomKernel *p);
    void (*raise_event)(IfxCapcomKernel *p, enum CapcomEvent event);
    /* A new event would change nothing, so the kernel needs no wakeup for it. */
    bool (*is_event_pending)(IfxCapcomKernel *p, enum CapcomEvent event);
    uint32_t (*read)(IfxCapcomKernel *p, uint32_t offset);
    void (*write)(IfxCapcomKernel *p, uint32_t offset, uint32_t value);
};

extern const VMStateDescription vmstate_ifx_capcom_kernel;

uint32_t ifx_capcom_kernel_read(IfxCapcomKernel *p, uint32_t offset);
void ifx_capcom_kernel_write(IfxCapcomKernel *p, uint32_t offset, uint32_t value);
void ifx_capcom_kernel_reset(IfxCapcomKernel *p);
/* Follows a change of the clock. */
void ifx_capcom_kernel_update(IfxCapcomKernel *p);
