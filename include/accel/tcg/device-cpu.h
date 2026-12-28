/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ACCEL_TCG_DEVICE_CPU_H
#define ACCEL_TCG_DEVICE_CPU_H

#include "hw/core/cpu.h"

/**
 * TCGDeviceCPUOps: events that a CPU raises from its own cycle count
 * @get_cycles_to_event: cycles from CPUState::neg.cycle_count to the next
 *   event, 0 if it is due
 * @run_events: handles the events that are due; called in the thread of the
 *   CPU, with or without the BQL
 */
typedef struct TCGDeviceCPUOps {
    uint32_t (*get_cycles_to_event)(CPUState *cpu);
    void (*run_events)(CPUState *cpu);
} TCGDeviceCPUOps;

/**
 * tcg_device_cpu_new: Give a CPU inside a device its own thread and clock
 * @cpu: a CPU before cpu_common_realize()
 *
 * The architecture of the CPU may differ from the architecture of the
 * machine, and the CPU may be realized before the vCPU of the machine.
 * MachineClass::tcg_device_cpus reserves its TCG context.  gdb does not see it.
 * CPUState::cluster_index must be set, and no other CPU may have the same one:
 * the translated code belongs to this CPU alone.
 *
 * The CPU counts cycles.  Its clock turns the virtual time into a cycle number,
 * and the CPU executes blocks until it reaches that number.  It follows with a
 * short delay, and no other CPU ever waits until it catches up.  Only its own
 * events wake it from a halt: an interrupt from outside would come with a
 * cycle count that stands still since the halt.
 */
void tcg_device_cpu_new(CPUState *cpu, const TCGDeviceCPUOps *ops);

/**
 * tcg_device_cpu_init: Create the thread
 * @cpu: a CPU after cpu_common_realize(), used instead of qemu_init_vcpu()
 *
 * The CPU stands still until tcg_device_cpu_start().
 */
void tcg_device_cpu_init(CPUState *cpu);

/**
 * tcg_device_cpu_set_period: Change the clock at the current virtual time
 * @period: in units of 2^-32 ns as in clock_get(), 0 for a stopped clock
 *
 * Called with the BQL held.
 */
void tcg_device_cpu_set_period(CPUState *cpu, uint64_t period);

/* Continue from the current virtual time.  Called with the BQL held. */
void tcg_device_cpu_start(CPUState *cpu);

/**
 * tcg_device_cpu_stop: Freeze the CPU together with its cycle count
 *
 * Called with the BQL held.  When it returns, the CPU has left its generated
 * code and its state does not change, unless another thread has started it
 * again; the BQL may have been released meanwhile.  A call from the thread of
 * a device CPU does not wait: the CPU stops at the end of the running block.
 */
void tcg_device_cpu_stop(CPUState *cpu);

/**
 * tcg_device_cpu_get_access_ns: The virtual time of the running device access
 *
 * A device CPU executes in slices behind the virtual clock, so its accesses
 * belong to the time that its cycle count has reached.  For every other thread
 * this is the current virtual time.
 */
int64_t tcg_device_cpu_get_access_ns(void);

#endif
