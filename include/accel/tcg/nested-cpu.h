/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ACCEL_TCG_NESTED_CPU_H
#define ACCEL_TCG_NESTED_CPU_H

#include "hw/core/cpu.h"

/**
 * tcg_nested_cpu_init: Prepare a CPU that has no thread of its own
 * @cpu: a CPU after cpu_common_realize(), used instead of qemu_init_vcpu()
 *
 * CPUState::runner, the realized vCPU whose thread executes @cpu, is set
 * before cpu_common_realize().  The CPU gets its own TCG context, so its
 * architecture may differ from the architecture of the runner.  The CPU stays
 * stopped for the generic vCPU loops, and gdb does not see it.
 */
void tcg_nested_cpu_init(CPUState *cpu);

/**
 * cpu_exec_nested: Execute a CPU inside its runner
 * @cpu: a CPU prepared by tcg_nested_cpu_init()
 *
 * Runs in the thread of the runner, also from its MMIO handlers and timers,
 * with the BQL held throughout.  Returns when the cycle count of @cpu reaches
 * its limit, on an exit request, or on an exception.  Virtual time belongs to
 * the runner and does not advance.
 *
 * Returns: -1 for the cycle limit or an exit request, otherwise the exception
 * index.  EXCP_INTERRUPT means that the code buffer is full: the caller has to
 * return to the loop of the runner, which flushes it, before it tries again.
 */
int cpu_exec_nested(CPUState *cpu);

#endif
