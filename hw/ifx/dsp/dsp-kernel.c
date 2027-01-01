/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/cpu.h"
#include "qapi/error.h"
#include "hw/core/qdev-properties.h"
#include "system/runstate.h"

#include "hw/ifx/dsp/runtime.h"

#include "dsp-kernel.h"
#include "dsp-rom.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/mod-regs.h"

#define DSP_SYNC_PERIOD_NS  (100 * SCALE_US)
#define DSP_RESET_START_CYCLES  512
#define DSP_RUN_CYCLES      16384
#define DSP_ID_BASE 0xF022C000

typedef struct DspEvents DspEvents;

struct DspEvents {
    uint16_t interrupts;
    uint16_t output_events;
    uint16_t outputs;
};

static void dsp_update_active_output(IfxDspKernel *p) {
    bool active = dsp_runtime_is_running(p->runtime) && !dsp_runtime_is_idle(p->runtime);

    qemu_set_irq(p->active_output, active);
}

/* The MCU sees the interrupts of a slice after it, together with the state they announce. */
static void dsp_latch_mcu_event(void *opaque, int id, int level) {
    IfxDspKernel *p = opaque;

    if (level)
        p->mcu_events |= BIT(id);
}

static void dsp_take_events(IfxDspKernel *p, DspEvents *events) {
    events->interrupts = p->mcu_events;
    p->mcu_events = 0;
    events->output_events = dsp_runtime_take_output_events(p->runtime);
    events->outputs = dsp_runtime_get_outputs(p->runtime);
}

static void dsp_publish_events(IfxDspKernel *p, const DspEvents *events) {
    uint16_t interrupts = (events->interrupts & MAKE_64BIT_MASK(0, IFX_DSP_MCU_INT_COUNT));

    for (size_t i = 0; i < ARRAY_SIZE(p->mcu_interrupts); i++)
        if ((interrupts & BIT(i)) != 0)
            qemu_irq_pulse(p->mcu_interrupts[i]);

    for (size_t i = 0; i < ARRAY_SIZE(p->outputs); i++)
        if ((events->output_events & BIT(i)) != 0)
            qemu_set_irq(p->outputs[i], (events->outputs & BIT(i)) != 0);
}

static void dsp_account_time(IfxDspKernel *p) {
    int64_t now = MAX(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), p->sync_time_ns);
    uint64_t elapsed = now - p->sync_time_ns;
    uint64_t scaled_cycles = elapsed * p->clocks.core_hz + p->cycle_remainder;
    uint64_t elapsed_cycles = scaled_cycles / NANOSECONDS_PER_SECOND;

    p->sync_time_ns = now;
    if (p->cycle_debt >= elapsed_cycles) {
        p->cycle_debt -= elapsed_cycles;
    } else {
        p->pending_cycles += elapsed_cycles - p->cycle_debt;
        p->cycle_debt = 0;
    }
    p->cycle_remainder = scaled_cycles % NANOSECONDS_PER_SECOND;
}

static int64_t dsp_get_position_ns(IfxDspKernel *p) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (p->clocks.core_hz == 0)
        return now;
    return now - muldiv64(p->pending_cycles, NANOSECONDS_PER_SECOND, p->clocks.core_hz) +
        muldiv64(p->cycle_debt, NANOSECONDS_PER_SECOND, p->clocks.core_hz);
}

static void dsp_sync(IfxDspKernel *p) {
    DspEvents events = {};

    dsp_account_time(p);
    if (!p->vm_running || p->clocks.core_hz == 0)
        return;

    size_t remaining_cycles = p->pending_cycles;
    size_t peripheral_cycles = 0;

    p->pending_cycles = 0;
    /*
     * Account every elapsed cycle in peripherals, but do not let a
     * polling program monopolize the main loop while catching up.
     * The core gets a complete maximum-frequency sync slice. Independent
     * peripherals can advance in bulk without making it carry their backlog.
     */
    bool core_catchup = dsp_runtime_needs_core_catchup(p->runtime);

    if (remaining_cycles > DSP_RUN_CYCLES) {
        if (core_catchup) {
            p->pending_cycles += remaining_cycles - DSP_RUN_CYCLES;
        } else {
            peripheral_cycles = remaining_cycles - DSP_RUN_CYCLES;
        }
        remaining_cycles = DSP_RUN_CYCLES;
    }
    if (peripheral_cycles != 0)
        dsp_runtime_advance_idle(p->runtime, peripheral_cycles);
    p->syncing = true;
    while (remaining_cycles != 0 && dsp_runtime_is_running(p->runtime)) {
        if (dsp_runtime_is_idle(p->runtime)) {
            remaining_cycles -= dsp_runtime_advance_idle_until_event(p->runtime, remaining_cycles);
            continue;
        }

        bool deferred;
        size_t executed = dsp_runtime_run(p->runtime, remaining_cycles, &deferred);

        if (executed > remaining_cycles) {
            p->cycle_debt += executed - remaining_cycles;
            remaining_cycles = 0;
        } else {
            remaining_cycles -= executed;
        }
        if (executed == 0 && !deferred && dsp_runtime_is_idle(p->runtime))
            continue;
        if (executed == 0 || deferred || p->comm_transition_pending) {
            p->pending_cycles += remaining_cycles;
            remaining_cycles = 0;
            break;
        }
    }
    dsp_runtime_advance_idle(p->runtime, remaining_cycles);
    p->syncing = false;
    dsp_runtime_commit_transmit(p->runtime, p->transmit_until_ns);

    p->comm_status = dsp_runtime_get_comm(p->runtime);
    dsp_update_active_output(p);
    dsp_take_events(p, &events);
    dsp_publish_events(p, &events);
}

static void dsp_sync_on_cpu(CPUState *_cpu, run_on_cpu_data data) {
    IfxDspKernel *p = data.host_ptr;

    p->sync_queued = false;
    if (!p->comm_transition_pending)
        dsp_sync(p);
}

void ifx_dsp_kernel_schedule_sync(IfxDspKernel *p) {
    if (!p->vm_running || p->clocks.core_hz == 0 || p->syncing || p->sync_queued)
        return;

    p->sync_queued = true;
    async_run_on_cpu(p->cpu, dsp_sync_on_cpu, RUN_ON_CPU_HOST_PTR(p));
}

void ifx_dsp_kernel_sync_access(IfxDspKernel *p) {
    p->comm_transition_pending = false;
    if (current_cpu == p->cpu) {
        dsp_sync(p);
    } else {
        ifx_dsp_kernel_schedule_sync(p);
    }
}

void ifx_dsp_kernel_sync_ram_access(IfxDspKernel *p) {
    p->comm_transition_pending = false;
    dsp_account_time(p);
    if (p->pending_cycles != 0)
        ifx_dsp_kernel_sync_access(p);
}

static void dsp_arm_sync_timer(IfxDspKernel *p) {
    p->sync_deadline_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + DSP_SYNC_PERIOD_NS;
    timer_mod(p->sync_timer, p->sync_deadline_ns);
}

static void dsp_sync_timer(void *opaque) {
    IfxDspKernel *p = opaque;

    /*
     * Timers run in deadline order, so every TPU event before this deadline,
     * including a CODON edge that starts the modulator, has been applied.
     */
    p->transmit_until_ns = p->sync_deadline_ns;
    ifx_dsp_kernel_sync_access(p);
    if (p->vm_running && p->clocks.core_hz != 0)
        dsp_arm_sync_timer(p);
}

static void dsp_update_timer(IfxDspKernel *p) {
    if (p->vm_running && p->clocks.core_hz != 0) {
        dsp_arm_sync_timer(p);
    } else {
        timer_del(p->sync_timer);
    }
}

void ifx_dsp_kernel_set_clocks(IfxDspKernel *p, const DspClocks *clocks) {
    if (memcmp(clocks, &p->clocks, sizeof(*clocks)) != 0) {
        p->comm_transition_pending = false;
        dsp_sync(p);
    }
    p->clocks = *clocks;
    dsp_runtime_set_clocks(p->runtime, &p->clocks, dsp_get_position_ns(p));
    dsp_runtime_set_clock_divider(p->runtime, 1);
    dsp_update_active_output(p);
    dsp_update_timer(p);
    ifx_dsp_kernel_schedule_sync(p);
}

void ifx_dsp_kernel_set_ms_clock_hz(IfxDspKernel *p, uint32_t clock_hz) {
    dsp_account_time(p);
    dsp_runtime_set_ms_clock_hz(p->runtime, clock_hz);
    ifx_dsp_kernel_schedule_sync(p);
}

static void dsp_vm_state_change(void *opaque, bool running, RunState _state) {
    IfxDspKernel *p = opaque;

    dsp_account_time(p);
    p->vm_running = running;
    dsp_update_timer(p);
    ifx_dsp_kernel_schedule_sync(p);
}

static void dsp_notify_activity(void *opaque) {
    IfxDspKernel *p = opaque;

    dsp_runtime_wake(p->runtime);
    dsp_update_active_output(p);
    ifx_dsp_kernel_schedule_sync(p);
}

static void dsp_notify_comm(void *opaque, uint16_t flags, bool set) {
    IfxDspKernel *p = opaque;
    DEBUG_LOG(&p->dbg, "comm: flags=%04X set=%u pc=%05X time=%" PRId64 "\n", flags, set,
        dsp_runtime_get_pc(p->runtime), qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    if (set) {
        p->comm_status |= flags;
    } else {
        p->comm_status &= (uint16_t) ~flags;
    }
    p->comm_transition_pending = true;
    dsp_runtime_request_reschedule(p->runtime);
    if (p->vm_running && p->clocks.core_hz != 0)
        dsp_arm_sync_timer(p);
}

static void dsp_reset_internal_state(IfxDspKernel *p) {
    dsp_runtime_reset(p->runtime);
    p->mcu_events = 0;
    p->comm_status = 0;
    p->comm_transition_pending = false;
    p->pending_cycles = 0;
    p->cycle_debt = 0;
    p->cycle_remainder = 0;
    p->sync_time_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    dsp_runtime_set_position(p->runtime, p->sync_time_ns);
    for (size_t i = 0; i < ARRAY_SIZE(p->outputs); i++)
        qemu_irq_lower(p->outputs[i]);
    dsp_update_active_output(p);
    p->trace_boot_mode = true;
}

static void dsp_reset_input(void *opaque, int _id, int level) {
    IfxDspKernel *p = opaque;

    if (!level)
        return;

    dsp_reset_internal_state(p);
    if (p->vm_running && p->clocks.core_hz != 0) {
        /* Let the reset vector start before the MCU resumes. */
        p->pending_cycles = DSP_RESET_START_CYCLES;
        dsp_runtime_set_position(p->runtime, dsp_get_position_ns(p));
        dsp_sync(p);
    } else {
        ifx_dsp_kernel_schedule_sync(p);
    }
}

void ifx_dsp_kernel_request(IfxDspKernel *p, size_t index) {
    dsp_runtime_set_request(p->runtime, index, true);
    p->comm_transition_pending = false;
    dsp_update_active_output(p);
    ifx_dsp_kernel_schedule_sync(p);
}

void ifx_dsp_kernel_set_input(IfxDspKernel *p, size_t index, bool level) {
    p->comm_transition_pending = false;
    dsp_runtime_set_input(p->runtime, index, level);
    ifx_dsp_kernel_schedule_sync(p);
}

static void dsp_handle_gsm_input(void *opaque, int _n, int level) {
    const DspGsmInput *input = opaque;
    IfxDspKernel *p = input->dsp;

    ifx_dsp_kernel_sync_access(p);
    dsp_runtime_set_gsm_signal(p->runtime, input->signal, level != 0);
    ifx_dsp_kernel_schedule_sync(p);
}

uint16_t ifx_dsp_kernel_get_flags(IfxDspKernel *p) {
    if (!p->comm_transition_pending) {
        ifx_dsp_kernel_sync_access(p);
        return p->comm_status;
    }

    p->comm_transition_pending = false;
    ifx_dsp_kernel_schedule_sync(p);
    return p->comm_status;
}

void ifx_dsp_kernel_set_flags(IfxDspKernel *p, uint16_t flags) {
    dsp_runtime_set_comm(p->runtime, flags);
    p->comm_status |= flags;
}

void ifx_dsp_kernel_clear_flags(IfxDspKernel *p, uint16_t flags) {
    dsp_runtime_clear_comm(p->runtime, flags);
    p->comm_status &= (uint16_t) ~flags;
}

static void dsp_init(Object *obj) {
    static const char *const GSM_INPUT_NAMES[] = {
        [IFX_DSP_GSM_SIGNAL_EQON] = "EQON",
        [IFX_DSP_GSM_SIGNAL_MONON] = "MONON",
        [IFX_DSP_GSM_SIGNAL_SCON] = "SCON",
        [IFX_DSP_GSM_SIGNAL_FCON] = "FCON",
        [IFX_DSP_GSM_SIGNAL_RXON] = "RXON",
        [IFX_DSP_GSM_SIGNAL_TXON] = "TXON",
        [IFX_DSP_GSM_SIGNAL_CODON] = "CODON",
        [IFX_DSP_GSM_SIGNAL_FRAME] = "FRAME",
        [IFX_DSP_GSM_SIGNAL_SYSMCU] = "SYSMCU",
        [IFX_DSP_GSM_SIGNAL_MONON2] = "MONON2",
        [IFX_DSP_GSM_SIGNAL_TPU14] = "TPU14",
        [IFX_DSP_GSM_SIGNAL_TPU15] = "TPU15",
    };
    IfxDspKernel *p = IFX_DSP_KERNEL(obj);

    qdev_init_gpio_in_named(DEVICE(obj), dsp_reset_input, "MODULE_RESET", 1);
    qdev_init_gpio_out_named(DEVICE(obj), p->mcu_interrupts, "TOMCU", ARRAY_SIZE(p->mcu_interrupts));
    for (size_t i = 0; i < IFX_DSP_GSM_SIGNAL_COUNT; i++) {
        p->gsm_inputs[i] = (DspGsmInput) { p, i };
        qdev_init_gpio_in_named_with_opaque(DEVICE(obj), dsp_handle_gsm_input, &p->gsm_inputs[i],
            GSM_INPUT_NAMES[i], 1);
    }
    qdev_init_gpio_out_named(DEVICE(obj), &p->active_output, "ACTIVE", 1);
}

void ifx_dsp_kernel_reset(IfxDspKernel *p) {
    p->clocks = (DspClocks) {};
    dsp_runtime_set_clocks(p->runtime, &p->clocks, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    dsp_update_active_output(p);
    dsp_update_timer(p);
    dsp_reset_internal_state(p);
}

static const Property dsp_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxDspKernel, module_id, DSP_ID_BASE),
    DEFINE_PROP_UINT32("rom-version", IfxDspKernel, rom_version, 0),
    DEFINE_PROP_UINT16("hardware-version", IfxDspKernel, hardware_version, 0),
    DEFINE_PROP_UINT16("default-rom-version", IfxDspKernel, default_rom_version, 0),
    DEFINE_PROP_LINK("cpu", IfxDspKernel, cpu, TYPE_CPU, CPUState *),
};

bool ifx_dsp_kernel_realize(IfxDspKernel *p, Error **errp) {
    const IfxDspRom *rom;

    g_assert((p->module_id & ~MOD_ID_REV) == DSP_ID_BASE);
    p->config = ifx_dsp_config_find(p->hardware_version);
    if (p->config == NULL) {
        error_setg(errp, "DSP hardware version %04X is not supported", p->hardware_version);
        return false;
    }
    if (p->cpu == NULL) {
        error_setg(errp, "DSP CPU link is not set");
        return false;
    }

    if (p->rom_version == 0)
        p->rom_version = p->default_rom_version;

    rom = ifx_dsp_rom_find(p->rom_version);
    if (rom == NULL) {
        error_setg(errp, "DSP MASK ROM version %04X is not embedded", p->rom_version);
        return false;
    }

    p->ports.mcu_irqs = qemu_allocate_irqs(dsp_latch_mcu_event, p, IFX_DSP_MCU_INT_COUNT);
    p->runtime = dsp_runtime_create(OBJECT(p), p->cpu, p->config, rom->program_rom, rom->data_rom,
        p, dsp_notify_activity, dsp_notify_comm, &p->ports, &p->dbg, errp);
    if (p->runtime == NULL) {
        qemu_free_irqs(p->ports.mcu_irqs, IFX_DSP_MCU_INT_COUNT);
        return false;
    }

    p->sync_timer = timer_new_full(NULL, QEMU_CLOCK_VIRTUAL, SCALE_NS, QEMU_TIMER_ATTR_EXACT, dsp_sync_timer, p);
    p->sync_time_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    p->vmstate = qdev_add_vm_change_state_handler(DEVICE(p), dsp_vm_state_change, NULL, p);
    dsp_reset_internal_state(p);
    DEBUG_LOG(&p->dbg, "core initialized: dsp=%s id=%08X rom_version=%04X\n", p->config->name, p->module_id, p->rom_version);
    return true;
}

static void dsp_unrealize(DeviceState *dev) {
    IfxDspKernel *p = IFX_DSP_KERNEL(dev);

    qemu_del_vm_change_state_handler(p->vmstate);
    p->vmstate = NULL;
    timer_del(p->sync_timer);
    run_on_cpu(p->cpu, dsp_sync_on_cpu, RUN_ON_CPU_HOST_PTR(p));
    timer_free(p->sync_timer);
    p->sync_timer = NULL;

    dsp_runtime_destroy(p->runtime);
    p->runtime = NULL;
    qemu_free_irqs(p->ports.mcu_irqs, IFX_DSP_MCU_INT_COUNT);
}

static void dsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, dsp_properties);
    dc->unrealize = dsp_unrealize;
}

static const TypeInfo dsp_info = {
    .name           = TYPE_IFX_DSP_KERNEL,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(IfxDspKernel),
    .instance_init  = dsp_init,
    .abstract       = true,
    .class_init     = dsp_class_init,
};

static void dsp_register_types(void) {
    type_register_static(&dsp_info);
}
type_init(dsp_register_types)
