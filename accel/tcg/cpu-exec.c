/*
 *  emulator main execution loop
 *
 *  Copyright (c) 2003-2005 Fabrice Bellard
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qemu/qemu-print.h"
#include "qapi/error.h"
#include "qapi/type-helpers.h"
#include "hw/core/cpu.h"
#include "accel/tcg/cpu-loop.h"
#include "accel/tcg/memory-timing.h"
#include "accel/tcg/nested-cpu.h"
#ifdef CONFIG_TCG_WASM64
#include "tcg/wasm64/wasm64.h"
#endif
#include "accel/tcg/cpu-ops.h"
#include "accel/tcg/helper-retaddr.h"
#include "trace.h"
#include "disas/disas.h"
#include "exec/cpu-interrupt.h"
#include "exec/page-protection.h"
#include "exec/mmap-lock.h"
#include "exec/translation-block.h"
#include "tcg/tcg.h"
#include "tcg/startup.h"
#include "qemu/atomic.h"
#include "qemu/rcu.h"
#include "exec/log.h"
#include "qemu/main-loop.h"
#include "exec/icount.h"
#include "exec/replay-core.h"
#include "system/tcg.h"
#include "exec/helper-proto-common.h"
#include "tcg-accel-ops.h"
#include "tb-jmp-cache.h"
#include "tb-hash.h"
#include "tb-context.h"
#include "tb-internal.h"
#include "internal-common.h"
#if !defined(CONFIG_USER_ONLY)
#include "accel/tcg/iommu.h"
#ifdef CONFIG_TCG_WASM64
#include "accel/tcg/probe.h"
#include "accel/tcg/cpu-mmu-index.h"
#include "exec/tlb-flags.h"
#endif
#endif

/* -icount align implementation. */

typedef struct SyncClocks {
    int64_t diff_clk;
    int64_t last_cpu_icount;
    int64_t realtime_clock;
} SyncClocks;

#if !defined(CONFIG_USER_ONLY)
/* Allow the guest to have a max 3ms advance.
 * The difference between the 2 clocks could therefore
 * oscillate around 0.
 */
#define VM_CLOCK_ADVANCE 3000000
#define THRESHOLD_REDUCE 1.5
#define MAX_DELAY_PRINT_RATE 2000000000LL
#define MAX_NB_PRINTS 100

int64_t max_delay;
int64_t max_advance;

static void align_clocks(SyncClocks *sc, CPUState *cpu)
{
    int64_t cpu_icount;

    if (!icount_align_option) {
        return;
    }

    cpu_icount = cpu->icount_extra + cpu->neg.icount_decr.u16.low;
    sc->diff_clk += icount_to_ns(sc->last_cpu_icount - cpu_icount);
    sc->last_cpu_icount = cpu_icount;

    if (sc->diff_clk > VM_CLOCK_ADVANCE) {
#ifndef _WIN32
        struct timespec sleep_delay, rem_delay;
        sleep_delay.tv_sec = sc->diff_clk / 1000000000LL;
        sleep_delay.tv_nsec = sc->diff_clk % 1000000000LL;
        if (nanosleep(&sleep_delay, &rem_delay) < 0) {
            sc->diff_clk = rem_delay.tv_sec * 1000000000LL + rem_delay.tv_nsec;
        } else {
            sc->diff_clk = 0;
        }
#else
        Sleep(sc->diff_clk / SCALE_MS);
        sc->diff_clk = 0;
#endif
    }
}

static void print_delay(const SyncClocks *sc)
{
    static float threshold_delay;
    static int64_t last_realtime_clock;
    static int nb_prints;

    if (icount_align_option &&
        sc->realtime_clock - last_realtime_clock >= MAX_DELAY_PRINT_RATE &&
        nb_prints < MAX_NB_PRINTS) {
        if ((-sc->diff_clk / (float)1000000000LL > threshold_delay) ||
            (-sc->diff_clk / (float)1000000000LL <
             (threshold_delay - THRESHOLD_REDUCE))) {
            threshold_delay = (-sc->diff_clk / 1000000000LL) + 1;
            qemu_printf("Warning: The guest is now late by %.1f to %.1f seconds\n",
                        threshold_delay - 1,
                        threshold_delay);
            nb_prints++;
            last_realtime_clock = sc->realtime_clock;
        }
    }
}

static void init_delay_params(SyncClocks *sc, CPUState *cpu)
{
    if (!icount_align_option) {
        return;
    }
    sc->realtime_clock = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL_RT);
    sc->diff_clk = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - sc->realtime_clock;
    sc->last_cpu_icount
        = cpu->icount_extra + cpu->neg.icount_decr.u16.low;
    if (sc->diff_clk < max_delay) {
        max_delay = sc->diff_clk;
    }
    if (sc->diff_clk > max_advance) {
        max_advance = sc->diff_clk;
    }

    /* Print every 2s max if the guest is late. We limit the number
       of printed messages to NB_PRINT_MAX(currently 100) */
    print_delay(sc);
}
#else
static void align_clocks(SyncClocks *sc, const CPUState *cpu)
{
}

static void init_delay_params(SyncClocks *sc, const CPUState *cpu)
{
}
#endif /* CONFIG USER ONLY */

struct tb_desc {
    const TCGTBCPUState *s;
    CPUArchState *env;
    tb_page_addr_t page_addr0;
};

static bool tb_lookup_cmp(const void *p, const void *d)
{
    const TranslationBlock *tb = p;
    const struct tb_desc *desc = d;

    if ((tb_cflags(tb) & CF_PCREL || tb->pc == desc->s->pc) &&
        tb_page_addr0(tb) == desc->page_addr0 &&
        tb->cs_base == desc->s->cs_base &&
        tb->flags == desc->s->flags &&
        tb_cflags(tb) == desc->s->cflags) {
        /* check next page if needed */
        tb_page_addr_t tb_phys_page1 = tb_page_addr1(tb);
        if (tb_phys_page1 == -1) {
            return true;
        } else {
            tb_page_addr_t phys_page1;
            vaddr virt_page1;

            /*
             * We know that the first page matched, and an otherwise valid TB
             * encountered an incomplete instruction at the end of that page,
             * therefore we know that generating a new TB from the current PC
             * must also require reading from the next page -- even if the
             * second pages do not match, and therefore the resulting insn
             * is different for the new TB.  Therefore any exception raised
             * here by the faulting lookup is not premature.
             */
#ifndef CONFIG_USER_ONLY
            if (tb->is_page1_far) {
                void *host;

                /* The TB may leave before it reaches its far page */
                phys_page1 = get_page_addr_code_hostp_nofault(
                    desc->env, tb->page1_vaddr, &host);
                return tb_phys_page1 == phys_page1;
            }

            /* One page with a ram_offset: its physical pages belong together */
            if (((desc->page_addr0 ^ desc->s->pc) & ~TARGET_PAGE_MASK) &&
                !(tb_phys_page1 & ~TARGET_PAGE_MASK)) {
                return true;
            }
#endif
            virt_page1 = TARGET_PAGE_ALIGN(desc->s->pc);
#ifdef CONFIG_TCG_WASM64
            if (unlikely(tb->w64_inl & W64_INL_VPAGE1)) {
                /*
                 * Page 1 is an inlined callee's page (translation-block.h
                 * w64_inl), reached only after the instructions before
                 * the call ran - so a fault here would be premature: a
                 * page the guest has unmapped just makes this TB not
                 * match, and the retranslation will not inline from it.
                 */
                void *host;
                int fl;

                virt_page1 = (desc->s->pc & TARGET_PAGE_MASK) +
                             tb->w64_inl_vpage1;
                if (desc->s->pc <= UINT32_MAX) {
                    virt_page1 = (uint32_t)virt_page1;
                }
                fl = probe_access_flags(desc->env, virt_page1, 0,
                                        MMU_INST_FETCH,
                                        cpu_mmu_index(env_cpu(desc->env), true),
                                        true, &host, 0);
                if ((fl & (TLB_INVALID_MASK | TLB_MMIO)) || host == NULL) {
                    return false;
                }
            }

            /* One page with a ram_offset: its physical pages belong together */
            if (((desc->page_addr0 ^ desc->s->pc) & ~TARGET_PAGE_MASK) &&
                !(tb_phys_page1 & ~TARGET_PAGE_MASK)) {
                return true;
            }
#endif
            phys_page1 = get_page_addr_code(desc->env, virt_page1);
            if (tb_phys_page1 == phys_page1) {
                return true;
            }
        }
    }
    return false;
}

static TranslationBlock *tb_htable_lookup(CPUState *cpu,
                                          const TCGTBCPUState *s)
{
    tb_page_addr_t phys_pc;
    struct tb_desc desc;
    uint32_t h;

    desc.s = s;
    desc.env = cpu_env(cpu);
    phys_pc = get_page_addr_code(desc.env, s->pc);
    if (phys_pc == -1) {
        return NULL;
    }
    desc.page_addr0 = phys_pc;
    h = tb_hash_func(phys_pc, (s->cflags & CF_PCREL ? 0 : s->pc),
                     s->flags, s->cs_base, s->cflags);
    return qht_lookup_custom(&tb_ctx.htable, &desc, h, tb_lookup_cmp);
}

/**
 * tb_lookup:
 * @cpu: CPU that will execute the returned translation block
 * @pc: guest PC
 * @cs_base: arch-specific value associated with translation block
 * @flags: arch-specific translation block flags
 * @cflags: CF_* flags
 *
 * Look up a translation block inside the QHT using @pc, @cs_base, @flags and
 * @cflags. Uses @cpu's tb_jmp_cache. Might cause an exception, so have a
 * longjmp destination ready.
 *
 * Returns: an existing translation block or NULL.
 */
static inline TranslationBlock *tb_lookup(CPUState *cpu,
                                         const TCGTBCPUState *s)
{
    TranslationBlock *tb;
    CPUJumpCache *jc;
    uint32_t hash;

    /* we should never be trying to look up an INVALID tb */
    tcg_debug_assert(!(s->cflags & CF_INVALID));

    hash = tb_jmp_hash(s->pc, s->flags);
    jc = cpu->tb_jmp_cache;

    tb = qatomic_read(&jc->array[hash].tb);
    if (likely(tb &&
               jc->array[hash].pc == tb_jmp_cache_key(jc, s->pc) &&
               tb->cs_base == s->cs_base &&
               tb->flags == s->flags &&
               tb_cflags(tb) == s->cflags)) {
        goto hit;
    }

    tb = tb_htable_lookup(cpu, s);
    if (tb == NULL) {
        return NULL;
    }

    jc->array[hash].pc = tb_jmp_cache_key(jc, s->pc);
    qatomic_set(&jc->array[hash].tb, tb);

hit:
    /*
     * As long as tb is not NULL, the contents are consistent.  Therefore,
     * the virtual PC has to match for non-CF_PCREL translations.
     */
    assert((tb_cflags(tb) & CF_PCREL) || tb->pc == s->pc);
    return tb;
}

static void log_cpu_exec(vaddr pc, CPUState *cpu,
                         const TranslationBlock *tb)
{
    if (qemu_log_in_addr_range(pc)) {
        qemu_log_mask(CPU_LOG_EXEC,
                      "Trace %d: %p [%08" PRIx64
                      "/%016" VADDR_PRIx "/%08x/%08x] %s\n",
                      cpu->cpu_index, tb->tc.ptr, tb->cs_base, pc,
                      tb->flags, tb->cflags, lookup_symbol(pc));

        if (qemu_loglevel_mask(CPU_LOG_TB_CPU)) {
            FILE *logfile = qemu_log_trylock();
            if (logfile) {
                int flags = CPU_DUMP_CCOP;

                if (qemu_loglevel_mask(CPU_LOG_TB_FPU)) {
                    flags |= CPU_DUMP_FPU;
                }
                if (qemu_loglevel_mask(CPU_LOG_TB_VPU)) {
                    flags |= CPU_DUMP_VPU;
                }
                cpu_dump_state(cpu, logfile, flags);
                qemu_log_unlock(logfile);
            }
        }
    }
}

static bool check_for_breakpoints_slow(CPUState *cpu, vaddr pc,
                                       uint32_t *cflags)
{
    CPUBreakpoint *bp;
    bool match_page = false;

    /*
     * Singlestep overrides breakpoints.
     * This requirement is visible in the record-replay tests, where
     * we would fail to make forward progress in reverse-continue.
     *
     * TODO: gdb singlestep should only override gdb breakpoints,
     * so that one could (gdb) singlestep into the guest kernel's
     * architectural breakpoint handler.
     */
    if (cpu_single_stepping(cpu)) {
        return false;
    }

    QTAILQ_FOREACH(bp, &cpu->breakpoints, entry) {
        /*
         * If we have an exact pc match, trigger the breakpoint.
         * Otherwise, note matches within the page.
         */
        if (pc == bp->pc) {
            bool match_bp = false;

            if (bp->flags & BP_GDB) {
                match_bp = true;
            } else if (bp->flags & BP_CPU) {
#ifdef CONFIG_USER_ONLY
                g_assert_not_reached();
#else
                const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
                assert(tcg_ops->debug_check_breakpoint);
                match_bp = tcg_ops->debug_check_breakpoint(cpu);
#endif
            }

            if (match_bp) {
                cpu->exception_index = EXCP_DEBUG;
                return true;
            }
        } else if (((pc ^ bp->pc) & TARGET_PAGE_MASK) == 0) {
            match_page = true;
        }
    }

    /*
     * Within the same page as a breakpoint, single-step,
     * returning to helper_lookup_tb_ptr after each insn looking
     * for the actual breakpoint.
     *
     * TODO: Perhaps better to record all of the TBs associated
     * with a given virtual page that contains a breakpoint, and
     * then invalidate them when a new overlapping breakpoint is
     * set on the page.  Non-overlapping TBs would not be
     * invalidated, nor would any TB need to be invalidated as
     * breakpoints are removed.
     */
    if (match_page) {
        *cflags = (*cflags & ~CF_COUNT_MASK) | CF_NO_GOTO_TB | CF_BP_PAGE | 1;
    }
    return false;
}

static inline bool check_for_breakpoints(CPUState *cpu, vaddr pc,
                                         uint32_t *cflags)
{
    return unlikely(!QTAILQ_EMPTY(&cpu->breakpoints)) &&
        check_for_breakpoints_slow(cpu, pc, cflags);
}

#ifdef CONFIG_TCG_WASM64
/*
 * What a goto_ptr exit is handed (exec/translation-block.h): the target's
 * shared-table index, tagged, so the emitted dispatch tail-calls it without
 * reading the target TB's descriptor.  An uncompiled or evicted target
 * (fidx == 0) still goes to the C dispatcher, which wants the pointer.
 */
static inline const void *w64_dispatch_target(const TranslationBlock *tb)
{
    const uint32_t *desc = tb->tc.ptr;

    if (unlikely(desc[W64_TCP_FIDX / 4] == 0)) {
        return tb->tc.ptr;
    }
    return (const void *)(uintptr_t)(W64_TIDX_TAG | desc[W64_TCP_TIDX / 4]);
}

/*
 * The global next-TB cache (A2), keyed on the target PC: the per-TB slot
 * is monomorphic, and an interpreter's `ldr pc, [table, op, lsl #2]` goes
 * somewhere different almost every time.  It asks the jump cache's own
 * question (same size) against the key the per-TB slot uses (pc,
 * hflags.flags, thumb, condexec_bits, plus the generation for everything
 * else), without arm_get_tb_cpu_state or curr_cflags.  Its hash is its
 * own, a multiply and a shift, which the emitted probe can afford.
 *
 * The lookup helpers probe it first.  So does a function every batch
 * module carries (tcg/wasm64 w64_pcc_probe), which the goto_ptr exits
 * call instead of helper_lookup_tb_ptr_lc and which calls it on a miss:
 * one probe per module costs less translation and compile time than one
 * at every exit, and TurboFan inlines it into the hot TBs.
 *
 * Soundness is the per-TB slot's (helper_lookup_tb_ptr_lc below): the
 * generation retires the whole table at the same events.  A64, M-profile
 * and single-step never fill (arm_w64_lc_key).
 *
 * The entry is declared in exec/translation-block.h because the generated
 * code reads it too.  @cpu_index names the owner of a per-CPU generation
 * in a global table, and pads the entry to 32 bytes.
 */
#define W64_PCC_BITS TB_JMP_CACHE_BITS
#define W64_PCC_MUL 0x9e3779b1u
static struct W64PccEnt w64_pcc[1 << W64_PCC_BITS];
QEMU_BUILD_BUG_ON(sizeof(struct W64PccEnt) != 32);

static inline uint32_t w64_pcc_hash(uint32_t pc)
{
    return (pc * W64_PCC_MUL) >> (32 - W64_PCC_BITS);
}

const struct W64PccShape *w64_pcc_shape(void)
{
    static __thread struct W64PccShape shape;

    if (!shape.tab) {
        shape.mul = W64_PCC_MUL;
        shape.bits = W64_PCC_BITS;
        shape.helper = (const void *)HELPER(lookup_tb_ptr_lc);
        arm_w64_lc_key_layout(&shape);
        shape.tab = w64_pcc;
    }
    return &shape;
}

static inline const void *w64_pcc_get(CPUState *cpu, uint32_t gen,
                                      uint32_t key[3], uint32_t *pc_out)
{
    uint32_t pc;
    const struct W64PccEnt *e;

    if (!arm_w64_lc_key_pc(cpu, key, &pc)) {
        return NULL;
    }
    e = &w64_pcc[w64_pcc_hash(pc)];
    if (likely(e->pc == pc && e->gen == gen &&
               e->cpu_index == (uint32_t)cpu->cpu_index &&
               e->key32[0] == key[0] &&
               e->key32[1] == key[1] &&
               e->key32[2] == key[2])) {
        *pc_out = pc;
        return e->tc;
    }
    return NULL;
}

/*
 * A hit in either cache skips lookup_tb_for_ptr(), so neither may hold a
 * target that needs what it does besides the lookup: the memory-timing
 * fetch charge and the breakpoint check (tb_lookup_link_can_reuse()
 * refuses the same).  Only a compiled target is cached, because a hit
 * never comes back here to refill.
 */
static inline bool w64_may_cache(CPUState *cpu, const TCGTBCPUState *s,
                                 const void *target)
{
    return ((uintptr_t)target & W64_TIDX_TAG) &&
           s->cflags == cpu->tcg_cflags &&
           !(s->cflags & CF_MEMORY_TIMING) &&
           QTAILQ_EMPTY(&cpu->breakpoints);
}

/*
 * @gen is read before the lookup that produced @target, so an
 * invalidation racing with this fill leaves a stale stamp and the entry
 * is simply missed — never a stale target under a current stamp.  Same
 * ordering rule as the per-TB slot.
 */
static inline void w64_pcc_put(CPUState *cpu, TCGTBCPUState s, uint32_t gen,
                               const void *target)
{
    uint32_t key[3];
    struct W64PccEnt *e;

    if (!w64_may_cache(cpu, &s, target) || !arm_w64_lc_key(cpu, key)) {
        return;
    }
    e = &w64_pcc[w64_pcc_hash((uint32_t)s.pc)];
    e->pc = (uint32_t)s.pc;
    e->key32[0] = key[0];
    e->key32[1] = key[1];
    e->key32[2] = key[2];
    e->cpu_index = (uint32_t)cpu->cpu_index;
    e->tc = target;
    e->gen = gen;
}

#endif /* CONFIG_TCG_WASM64 */

/**
 * helper_lookup_tb_ptr: quick check for next tb
 * @env: current cpu state
 *
 * Look for an existing TB matching the current cpu state.
 * If found, return the code pointer.  If not found, return
 * the tcg epilogue so that we return into cpu_tb_exec.
 */
static TranslationBlock *lookup_tb_for_ptr(CPUState *cpu, TCGTBCPUState *s)
{
    TranslationBlock *tb;

    /*
     * By definition we've just finished a TB, so I/O is OK.
     * Avoid the possibility of calling cpu_io_recompile() if
     * a page table walk triggered by tb_lookup() calling
     * probe_access_internal() happens to touch an MMIO device.
     * The next TB, if we chain to it, will clear the flag again.
     */
    cpu->neg.can_do_io = true;

    *s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
    s->cflags = curr_cflags(cpu);

    if (check_for_breakpoints(cpu, s->pc, &s->cflags)) {
        cpu_loop_exit(cpu);
    }

    tb = tb_lookup(cpu, s);
    if (tb == NULL) {
        return NULL;
    }
    if (tb_cflags(tb) & CF_MEMORY_TIMING) {
        tcg_memory_timing_fetch(cpu, tb);
    }

    if (qemu_loglevel_mask(CPU_LOG_TB_CPU | CPU_LOG_EXEC)) {
        log_cpu_exec(s->pc, cpu, tb);
    }
    return tb;
}

#ifdef CONFIG_TCG_WASM64
static const void *w64_lookup_tb_ptr_miss(CPUState *cpu, uint32_t gen,
                                          TCGTBCPUState *s)
{
    TranslationBlock *tb = lookup_tb_for_ptr(cpu, s);
    const void *target;

    if (tb == NULL) {
        return tcg_code_gen_epilogue;
    }
    if (qemu_loglevel_mask(CPU_LOG_TB_CPU | CPU_LOG_EXEC)) {
        return tb->tc.ptr;  /* untagged: keeps every lookup in the log */
    }
    target = w64_dispatch_target(tb);
    w64_pcc_put(cpu, *s, gen, target);
    return target;
}
#endif

const void *HELPER(lookup_tb_ptr)(CPUArchState *env)
{
#ifdef CONFIG_TCG_WASM64
    CPUState *cpu = env_cpu(env);
    uint32_t gen = qatomic_read(&cpu->neg.tb_key_gen);
    uint32_t key[3], pc;
    const void *target;
    TCGTBCPUState s;

    cpu->neg.can_do_io = true;
    /* The inline cache reads ARM registers. A nested Teak CPU has
     * its own TB key and a different environment layout. */
    if (cpu_is_in_device(cpu)) {
        TranslationBlock *tb = lookup_tb_for_ptr(cpu, &s);

        return tb ? w64_dispatch_target(tb) : tcg_code_gen_epilogue;
    }
    target = w64_pcc_get(cpu, gen, key, &pc);
    if (likely(target != NULL)) {
        return target;
    }
    return w64_lookup_tb_ptr_miss(cpu, gen, &s);
#else
    TCGTBCPUState s;
    TranslationBlock *tb = lookup_tb_for_ptr(env_cpu(env), &s);

    return tb ? tb->tc.ptr : tcg_code_gen_epilogue;
#endif
}

static bool tb_lookup_link_can_reuse(CPUState *cpu,
                                     const TranslationBlock *tb)
{
    if (!QTAILQ_EMPTY(&cpu->breakpoints)) {
        return false;
    }
    if (qemu_loglevel_mask(CPU_LOG_TB_CPU | CPU_LOG_EXEC)) {
        return false;
    }
    return !(tb_cflags(tb) & CF_MEMORY_TIMING);
}

const void *HELPER(lookup_tb_ptr_link)(CPUArchState *env, void *opaque)
{
    CPUState *cpu = env_cpu(env);
    TBLookupLink *link = opaque;
    uint64_t generation = qatomic_read(&tb_lookup_link_generation);
    TCGTBCPUState s;
    TranslationBlock *tb = lookup_tb_for_ptr(cpu, &s);

    if (tb == NULL) {
        return tcg_code_gen_epilogue;
    }
    if (tb_lookup_link_can_reuse(cpu, tb)) {
        link->generation = generation;
        link->code = tb->tc.ptr;
        link->pc = s.pc;
        link->cs_base = s.cs_base;
        link->flags = s.flags;
    }
    return tb->tc.ptr;
}

#ifdef CONFIG_TCG_WASM64
/*
 * Fill the per-TB slot for @cur, if every word the translator stamped
 * statically matches; the dynamic words take @cur's values.
 */
static void w64_lc_fill(struct W64LookupCache *lc, const uint32_t cur[3],
                        uint32_t pc, const void *target, uint32_t gen)
{
    for (int i = 0; i < 3; i++) {
        if (!(lc->dynmask & (1 << i)) && lc->key32[i] != cur[i]) {
            return;
        }
    }
    lc->pc = pc;
    for (int i = 0; i < 3; i++) {
        if (lc->dynmask & (1 << i)) {
            lc->key32[i] = cur[i];
        }
    }
    lc->tc = target;
    lc->gen = gen;
}

/*
 * helper_lookup_tb_ptr_lc: helper_lookup_tb_ptr for a TB whose goto_ptr
 * carries an inline next-TB cache (@slot = &tb->w64_lc of the calling
 * TB, see target/arm gen_goto_ptr).  The emitted code takes the cached
 * target when (pc, cpu->neg.tb_key_gen, dyn) all match and calls here
 * otherwise, which refills the slot.  A NULL @slot is an exit keyed
 * differently from the one its TB's slot serves: nothing to fill.
 *
 * Soundness: a slot stamped with generation G is valid for as long as
 * the jump-cache entry it was filled from would be — every event that
 * drops a jump-cache entry (tb_phys_invalidate, tcg_flush_jmp_cache,
 * tb_jmp_cache_clear_page) bumps the generation, and so does every
 * change of a target key input that neither the inline test nor the
 * static stamp covers (ARM: hflags.flags2, FPSCR.Len/Stride, FPEXC.EN;
 * the memory timing class, the breakpoint list), and so does every batch
 * module eviction, as the slots hold table indices.  The generation is
 * read BEFORE the lookup so that an invalidation racing with the fill
 * leaves a stale stamp, never a stale target.
 */
const void *HELPER(lookup_tb_ptr_lc)(CPUArchState *env, void *slot)
{
    CPUState *cpu = env_cpu(env);
    struct W64LookupCache *lc = slot;
    const void *target;
    uint32_t gen = qatomic_read(&cpu->neg.tb_key_gen);
    uint32_t cur[3], pc;
    TCGTBCPUState s;

    cpu->neg.can_do_io = true;
    target = w64_pcc_get(cpu, gen, cur, &pc);
    if (likely(target != NULL)) {
        /* the slot missed; without a refill it keeps missing */
        if (lc) {
            w64_lc_fill(lc, cur, pc, target, gen);
        }
        return target;
    }
    target = w64_lookup_tb_ptr_miss(cpu, gen, &s);
    if (lc && likely(w64_may_cache(cpu, &s, target)) &&
        arm_w64_lc_key(cpu, cur)) {
        w64_lc_fill(lc, cur, s.pc, target, gen);
    }
    return target;
}

void HELPER(tb_key_gen_bump)(CPUArchState *env)
{
    cpu_tb_key_gen_bump(env_cpu(env));
}
#endif /* CONFIG_TCG_WASM64 */

/* Return the current PC from CPU, which may be cached in TB. */
static vaddr log_pc(CPUState *cpu, const TranslationBlock *tb)
{
    if (tb_cflags(tb) & CF_PCREL) {
        return cpu->cc->get_pc(cpu);
    } else {
        return tb->pc;
    }
}

/* Execute a TB, and fix up the CPU state afterwards if necessary */
/*
 * Disable CFI checks.
 * TCG creates binary blobs at runtime, with the transformed code.
 * A TB is a blob of binary code, created at runtime and called with an
 * indirect function call. Since such function did not exist at compile time,
 * the CFI runtime has no way to verify its signature and would fail.
 * TCG is not considered a security-sensitive part of QEMU so this does not
 * affect the impact of CFI in environment with high security requirements
 */
static inline TranslationBlock * QEMU_DISABLE_CFI
cpu_tb_exec(CPUState *cpu, TranslationBlock *itb, int *tb_exit)
{
    uintptr_t ret;
    TranslationBlock *last_tb;
    const void *tb_ptr = itb->tc.ptr;

    if (qemu_loglevel_mask(CPU_LOG_TB_CPU | CPU_LOG_EXEC)) {
        log_cpu_exec(log_pc(cpu, itb), cpu, itb);
    }

    qemu_thread_jit_execute();
    ret = tcg_qemu_tb_exec(cpu_env(cpu), tb_ptr);
    cpu->neg.can_do_io = true;
    qemu_plugin_disable_mem_helpers(cpu);
    /*
     * TODO: Delay swapping back to the read-write region of the TB
     * until we actually need to modify the TB.  The read-only copy,
     * coming from the rx region, shares the same host TLB entry as
     * the code that executed the exit_tb opcode that arrived here.
     * If we insist on touching both the RX and the RW pages, we
     * double the host TLB pressure.
     */
    last_tb = tcg_splitwx_to_rw((void *)(ret & ~TB_EXIT_MASK));
    *tb_exit = ret & TB_EXIT_MASK;

    trace_exec_tb_exit(last_tb, *tb_exit);

    if (*tb_exit > TB_EXIT_IDX1) {
        /* We didn't start executing this TB (eg because the instruction
         * counter hit zero); we must restore the guest PC to the address
         * of the start of the TB.
         */
        const CPUClass *cc = cpu->cc;
        const TCGCPUOps *tcg_ops = cc->tcg_ops;

        if (tcg_ops->synchronize_from_tb) {
            tcg_ops->synchronize_from_tb(cpu, last_tb);
        } else {
            tcg_debug_assert(!(tb_cflags(last_tb) & CF_PCREL));
            assert(cc->set_pc);
            cc->set_pc(cpu, last_tb->pc);
        }
        if (qemu_loglevel_mask(CPU_LOG_EXEC)) {
            vaddr pc = log_pc(cpu, last_tb);
            if (qemu_log_in_addr_range(pc)) {
                qemu_log("Stopped execution of TB chain before %p [%016"
                         VADDR_PRIx "] %s\n",
                         last_tb->tc.ptr, pc, lookup_symbol(pc));
            }
        }
    } else {
        /*
         * If gdb single-step, and we haven't raised another exception,
         * raise a debug exception.  Single-step with another exception
         * is handled in cpu_handle_exception.
         */
        if (unlikely(cpu_single_stepping(cpu)) && cpu->exception_index == -1) {
            cpu->exception_index = EXCP_DEBUG;
            cpu_loop_exit(cpu);
        }
    }

    return last_tb;
}


static void cpu_exec_enter(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

    if (tcg_ops->cpu_exec_enter) {
        tcg_ops->cpu_exec_enter(cpu);
    }
}

static void cpu_exec_exit(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

    if (tcg_ops->cpu_exec_exit) {
        tcg_ops->cpu_exec_exit(cpu);
    }
}

static void cpu_exec_longjmp_cleanup(CPUState *cpu)
{
    /* Non-buggy compilers preserve this; assert the correct value. */
    g_assert(cpu == current_cpu);
#ifdef CONFIG_TCG_WASM64
    w64_exec_unwound();
#endif

#ifdef CONFIG_USER_ONLY
    clear_helper_retaddr();
    if (have_mmap_lock()) {
        mmap_unlock();
    }
#else
    /*
     * For softmmu, a tlb_fill fault during translation will land here,
     * and we need to release any page locks held.  In system mode we
     * have one tcg_ctx per thread, so we know it was this cpu doing
     * the translation.
     *
     * Alternative 1: Install a cleanup to be called via an exception
     * handling safe longjmp.  It seems plausible that all our hosts
     * support such a thing.  We'd have to properly register unwind info
     * for the JIT for EH, rather that just for GDB.
     *
     * Alternative 2: Set and restore cpu->jmp_env in tb_gen_code to
     * capture the cpu_loop_exit longjmp, perform the cleanup, and
     * jump again to arrive here.
     */
    if (tcg_ctx->gen_tb) {
        tb_unlock_pages(tcg_ctx->gen_tb);
        tcg_ctx->gen_tb = NULL;
    }
#endif
    if (bql_locked()) {
        bql_unlock();
    }
    assert_no_pages_locked();
}

void cpu_exec_step_atomic(CPUState *cpu)
{
    TranslationBlock *tb;
    int tb_exit;

    if (sigsetjmp(cpu->jmp_env, 0) == 0) {
        start_exclusive();
        g_assert(cpu == current_cpu);
        g_assert(!cpu->running);
        cpu->running = true;

        TCGTBCPUState s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
        s.cflags = curr_cflags(cpu);

        /* Execute in a serial context. */
        s.cflags &= ~CF_PARALLEL;
        /* After 1 insn, return and release the exclusive lock. */
        s.cflags |= CF_NO_GOTO_TB | CF_NO_GOTO_PTR |
                    CF_NOIRQ | CF_STEP_ATOMIC | 1;

        /*
         * No need to check_for_breakpoints here.
         * We only arrive in cpu_exec_step_atomic after beginning execution
         * of an insn that includes an atomic operation we can't handle.
         * Any breakpoint for this insn will have been recognized earlier.
         */

        tb = tb_lookup(cpu, &s);
        if (tb == NULL) {
            mmap_lock();
            tb = tb_gen_code(cpu, s);
            mmap_unlock();
        }

        cpu_exec_enter(cpu);
        /* execute the generated code */
        trace_exec_tb(tb, s.pc);
        cpu_tb_exec(cpu, tb, &tb_exit);
        cpu_exec_exit(cpu);
    } else {
        cpu_exec_longjmp_cleanup(cpu);
    }

    /*
     * As we start the exclusive region before codegen we must still
     * be in the region if we longjump out of either the codegen or
     * the execution.
     */
    g_assert(cpu_in_exclusive_context(cpu));
    cpu->running = false;
    end_exclusive();
}

void tb_set_jmp_target(TranslationBlock *tb, int n, uintptr_t addr)
{
    /*
     * Get the rx view of the structure, from which we find the
     * executable code address, and tb_target_set_jmp_target can
     * produce a pc-relative displacement to jmp_target_addr[n].
     */
    const TranslationBlock *c_tb = tcg_splitwx_to_rx(tb);
    uintptr_t offset = tb->jmp_insn_offset[n];
    uintptr_t jmp_rx = (uintptr_t)tb->tc.ptr + offset;
    uintptr_t jmp_rw = jmp_rx - tcg_splitwx_diff;

#ifdef CONFIG_TCG_WASM64
    /*
     * The wasm64 chain reads this slot and tail-calls the shared table, so
     * hold the target's table index here (tagged, exec/translation-block.h)
     * instead of its descriptor address: the chain then touches nothing of
     * the target, where it used to load fidx and tidx out of a cache line
     * that only the dispatch ever reads.  tb_reset_jump's own address is a
     * wasm64 heap pointer, below 2 GB, so a reset slot reads as "not
     * linked" with no second test.
     *
     * A chain is only ever *taken* after the target has run once through
     * the dispatcher (tb_add_jump is immediately followed by executing the
     * target), so its table entry is live by then.  The one thing that can
     * unregister it afterwards is batch eviction, which unlinks the
     * incoming jumps itself (tcg/wasm64/wasm64.c).
     */
    if (addr != (uintptr_t)tb->tc.ptr + tb->jmp_reset_offset[n]) {
        addr = (uintptr_t)(W64_TIDX_TAG |
                           ((const uint32_t *)addr)[W64_TCP_TIDX / 4]);
    }
#endif
    tb->jmp_target_addr[n] = addr;
    tb_target_set_jmp_target(c_tb, n, jmp_rx, jmp_rw);
}

static inline void tb_add_jump(TranslationBlock *tb, int n,
                               TranslationBlock *tb_next)
{
    uintptr_t old;
    /* wasm64: dropped at every TLB flush (tb_unlink_inlined) */
    bool inl = tb_w64_inl_link_begin(tb_next);

    qemu_thread_jit_write();
    assert(n < ARRAY_SIZE(tb->jmp_list_next));
    qemu_spin_lock(&tb_next->jmp_lock);

    /* make sure the destination TB is valid */
    if (tb_next->cflags & CF_INVALID) {
        goto out_unlock_next;
    }
#ifdef CONFIG_TCG_WASM64
    /*
     * The wasm64 chain tail-calls the target's shared-table entry, which
     * exists only once the target has a module.  Until the interpreter
     * tier there was no way for a target to run without one, so linking
     * here was always safe; now it is not.  Leave the pair unlinked --
     * jmp_dest stays NULL, so the next exit through this edge links it
     * once the target has been compiled.
     */
    if (((const uint32_t *)tb_next->tc.ptr)[W64_TCP_FIDX / 4] == 0) {
        goto out_unlock_next;
    }
#endif
    /* Atomically claim the jump destination slot only if it was NULL */
    old = qatomic_cmpxchg(&tb->jmp_dest[n], (uintptr_t)NULL,
                          (uintptr_t)tb_next);
    if (old) {
        goto out_unlock_next;
    }

    /* patch the native jump address */
    tb_set_jmp_target(tb, n, (uintptr_t)tb_next->tc.ptr);

    /* add in TB jmp list */
    tb_w64_inl_link_add(inl, tb_next);
    tb->jmp_list_next[n] = tb_next->jmp_list_head;
    tb_next->jmp_list_head = (uintptr_t)tb | n;

    qemu_spin_unlock(&tb_next->jmp_lock);
    tb_w64_inl_link_end(inl);

    if (tcg_cross_page_links && (((tb->pc ^ tb_next->pc) & TARGET_PAGE_MASK) ||
                                 tb_next->is_page1_far)) {
        tb_record_cross_page_jump(tb, n);
    }

    qemu_log_mask(CPU_LOG_EXEC, "Linking TBs %p index %d -> %p\n",
                  tb->tc.ptr, n, tb_next->tc.ptr);
    return;

 out_unlock_next:
    qemu_spin_unlock(&tb_next->jmp_lock);
    tb_w64_inl_link_end(inl);
}

#ifndef CONFIG_USER_ONLY
static bool cpu_poll_while_halted(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

    if (tcg_ops->poll_during_halt) {
        tcg_ops->poll_during_halt(cpu);
    }

    if (!cpu_has_work(cpu)) {
        return false;
    }

    if (tcg_ops->leaving_halt) {
        tcg_ops->leaving_halt(cpu);
    }

    cpu->halted = 0; /* allow execution */

    return true;
}
#endif /* !CONFIG_USER_ONLY */

static inline void cpu_handle_debug_exception(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
    CPUWatchpoint *wp;

    if (!cpu->watchpoint_hit) {
        QTAILQ_FOREACH(wp, &cpu->watchpoints, entry) {
            wp->flags &= ~BP_WATCHPOINT_HIT;
        }
    }

    if (tcg_ops->debug_excp_handler) {
        tcg_ops->debug_excp_handler(cpu);
    }
}

static inline bool cpu_handle_exception(CPUState *cpu, int *excp)
{
    if (cpu->exception_index < 0) {
#ifndef CONFIG_USER_ONLY
        if (replay_has_exception()
            && cpu->neg.icount_decr.u16.low + cpu->icount_extra == 0) {
            /* Execute just one insn to trigger exception pending in the log */
            cpu->cflags_next_tb = (curr_cflags(cpu) & ~CF_USE_ICOUNT)
                | CF_NOIRQ | 1;
        }
#endif
        return false;
    }

    if (cpu->exception_index >= EXCP_INTERRUPT) {
        /* exit request from the cpu execution loop */
        *excp = cpu->exception_index;
        if (*excp == EXCP_DEBUG) {
            cpu_handle_debug_exception(cpu);
        }
        cpu->exception_index = -1;
        return true;
    }

#if defined(CONFIG_USER_ONLY)
    /*
     * If user mode only, we simulate a fake exception which will be
     * handled outside the cpu execution loop.
     */
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
    if (tcg_ops->fake_user_interrupt) {
        tcg_ops->fake_user_interrupt(cpu);
    }
    *excp = cpu->exception_index;
    cpu->exception_index = -1;
    return true;
#else
    if (replay_exception()) {
        const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

        bql_lock();
        tcg_ops->do_interrupt(cpu);
        bql_unlock();
        cpu->exception_index = -1;

        if (unlikely(cpu_single_stepping(cpu))) {
            /*
             * After processing the exception, ensure an EXCP_DEBUG is
             * raised when single-stepping so that GDB doesn't miss the
             * next instruction.
             */
            *excp = EXCP_DEBUG;
            cpu_handle_debug_exception(cpu);
            return true;
        }
    } else if (!replay_has_interrupt()) {
        /* give a chance to iothread in replay mode */
        *excp = EXCP_INTERRUPT;
        return true;
    }
#endif

    return false;
}

void tcg_kick_vcpu_thread(CPUState *cpu)
{
    /*
     * Ensure cpu_exec will see the reason why the exit request was set.
     * FIXME: this is not always needed.  Other accelerators instead
     * read interrupt_request and set exit_request on demand from the
     * CPU thread; see kvm_arch_pre_run() for example.
     */
    qatomic_store_release(&cpu->exit_request, true);

    /* Ensure cpu_exec will see the exit request after TCG has exited.  */
    qatomic_store_release(&cpu->neg.icount_decr.u16.high, -1);
}

static inline bool cpu_cycle_budget_expired(CPUState *cpu)
{
    return (cpu->tcg_cflags & CF_COUNT_CYCLES) &&
           (int32_t)(cpu->neg.cycle_limit - cpu->neg.cycle_count) <= 0;
}

static inline bool icount_exit_request(CPUState *cpu)
{
    if (!icount_enabled()) {
        return false;
    }
    if (cpu->cflags_next_tb != -1 && !(cpu->cflags_next_tb & CF_USE_ICOUNT)) {
        return false;
    }
    return cpu->neg.icount_decr.u16.low + cpu->icount_extra == 0;
}

static inline bool cpu_handle_interrupt(CPUState *cpu,
                                        TranslationBlock **last_tb)
{
    /*
     * If we have requested custom cflags with CF_NOIRQ we should
     * skip checking here. Any pending interrupts will get picked up
     * by the next TB we execute under normal cflags.
     */
    if (cpu->cflags_next_tb != -1 && cpu->cflags_next_tb & CF_NOIRQ) {
        return false;
    }

    /* Clear the interrupt flag now since we're processing
     * cpu->interrupt_request and cpu->exit_request.
     * Ensure zeroing happens before reading cpu->exit_request or
     * cpu->interrupt_request (see also store-release in
     * tcg_kick_vcpu_thread())
     */
    qatomic_set_mb(&cpu->neg.icount_decr.u16.high, 0);

#ifdef CONFIG_USER_ONLY
    assert(!cpu_test_interrupt(cpu, ~0));
#else
    if (unlikely(cpu_test_interrupt(cpu, ~0))) {
        bql_lock();
        if (cpu_test_interrupt(cpu, CPU_INTERRUPT_DEBUG)) {
            cpu_reset_interrupt(cpu, CPU_INTERRUPT_DEBUG);
            cpu->exception_index = EXCP_DEBUG;
            bql_unlock();
            return true;
        }
        if (replay_mode == REPLAY_MODE_PLAY && !replay_has_interrupt()) {
            /* Do nothing */
        } else if (cpu_test_interrupt(cpu, CPU_INTERRUPT_HALT)) {
            replay_interrupt();
            cpu_reset_interrupt(cpu, CPU_INTERRUPT_HALT);
            cpu->halted = 1;
            cpu->exception_index = EXCP_HLT;
            bql_unlock();
            return true;
        } else {
            const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
            int interrupt_request = cpu->interrupt_request;

            if (cpu_test_interrupt(cpu, CPU_INTERRUPT_RESET)) {
                replay_interrupt();
                tcg_ops->cpu_exec_reset(cpu);
                bql_unlock();
                return true;
            }

            if (unlikely(cpu->singlestep_flags & SSTEP_NOIRQ)) {
                /* Mask out external interrupts for this step. */
                interrupt_request &= ~CPU_INTERRUPT_SSTEP_MASK;
            }

            /*
             * The target hook has 3 exit conditions:
             * False when the interrupt isn't processed,
             * True when it is, and we should restart on a new TB,
             * and via longjmp via cpu_loop_exit.
             */
            if (tcg_ops->cpu_exec_interrupt(cpu, interrupt_request)) {
                if (!tcg_ops->need_replay_interrupt ||
                    tcg_ops->need_replay_interrupt(interrupt_request)) {
                    replay_interrupt();
                }
                /*
                 * After processing the interrupt, ensure an EXCP_DEBUG is
                 * raised when single-stepping so that GDB doesn't miss the
                 * next instruction.
                 */
                if (unlikely(cpu_single_stepping(cpu))) {
                    cpu->exception_index = EXCP_DEBUG;
                    bql_unlock();
                    return true;
                }
                cpu->exception_index = -1;
                *last_tb = NULL;
            }
        }
        if (cpu_test_interrupt(cpu, CPU_INTERRUPT_EXITTB)) {
            cpu_reset_interrupt(cpu, CPU_INTERRUPT_EXITTB);
            /* ensure that no TB jump will be modified as
               the program flow was changed */
            *last_tb = NULL;
        }

        /* If we exit via cpu_loop_exit/longjmp it is reset in cpu_exec */
        bql_unlock();
    }
#endif /* !CONFIG_USER_ONLY */

    /*
     * Finally, check if we need to exit to the main loop.
     * The corresponding store-release is in cpu_exit.
     */
    if (unlikely(qatomic_load_acquire(&cpu->exit_request)) ||
        icount_exit_request(cpu) || cpu_cycle_budget_expired(cpu)) {
#ifndef CONFIG_USER_ONLY
        if (cpu_cycle_budget_expired(cpu) && qemu_virtual_timers_on_vcpu &&
            !cpu->device_cpu &&
            cpu->exception_index == -1 && tcg_vcpu_timers_continue_exec(cpu)) {
            *last_tb = NULL;
            return false;
        }
#endif /* !CONFIG_USER_ONLY */
        if (cpu->exception_index == -1) {
            cpu->exception_index = EXCP_INTERRUPT;
        }
        return true;
    }

    return false;
}

static inline void cpu_loop_exec_tb(CPUState *cpu, TranslationBlock *tb,
                                    vaddr pc, TranslationBlock **last_tb,
                                    int *tb_exit)
{
    trace_exec_tb(tb, pc);
    tb = cpu_tb_exec(cpu, tb, tb_exit);
    if (*tb_exit != TB_EXIT_REQUESTED) {
        *last_tb = tb;
        return;
    }

    *last_tb = NULL;
    if (cpu_loop_exit_requested(cpu)) {
        /* Something asked us to stop executing chained TBs; just
         * continue round the main loop. Whatever requested the exit
         * will also have set something else (eg exit_request or
         * interrupt_request) which will be handled by
         * cpu_handle_interrupt.  cpu_handle_interrupt will also
         * clear cpu->icount_decr.u16.high.
         */
        return;
    }

    if (cpu_cycle_budget_expired(cpu)) {
        return;
    }

    /* The TB does not fit, see DisasContextBase::fit_cycle_limit. */
    if (tb_cflags(tb) & CF_COUNT_CYCLES) {
        uint32_t end = cpu->neg.cycle_count + tb->cycles;

        if ((int32_t)(cpu->cycle_limit_max - end) >= 0) {
            cpu->neg.cycle_limit = end;
        } else if (cpu->cycle_limit_exact) {
            cpu->cflags_next_tb = curr_cflags(cpu) | 1;
        } else {
            cpu->exception_index = EXCP_CYCLE_LIMIT;
        }
        return;
    }

    /* Instruction counter expired.  */
    assert(icount_enabled());
#ifndef CONFIG_USER_ONLY
    /* Ensure global icount has gone forward */
    icount_update(cpu);
    /* Refill decrementer and continue execution.  */
    int32_t insns_left = MIN(0xffff, cpu->icount_budget);
    cpu->neg.icount_decr.u16.low = insns_left;
    cpu->icount_extra = cpu->icount_budget - insns_left;

    /*
     * If the next tb has more instructions than we have left to
     * execute we need to ensure we find/generate a TB with exactly
     * insns_left instructions in it.
     */
    if (insns_left > 0 && insns_left < tb->icount)  {
        assert(insns_left <= CF_COUNT_MASK);
        assert(cpu->icount_extra == 0);
        cpu->cflags_next_tb = (tb->cflags & ~CF_COUNT_MASK) | insns_left;
    }
#endif
}

/* main execution loop */

static int __attribute__((noinline))
cpu_exec_loop(CPUState *cpu, SyncClocks *sc)
{
    int excp;

    /* if an exception is pending, we execute it here */
    while (!cpu_handle_exception(cpu, &excp)) {
        TranslationBlock *last_tb = NULL;
        int tb_exit = 0;

        while (!cpu_handle_interrupt(cpu, &last_tb)) {
            TranslationBlock *tb;

#ifndef CONFIG_USER_ONLY
            /*
             * A BQL this thread is holding only because bql_unlock_mmio()
             * deferred the release (system/cpus.c) is given back here as
             * soon as another thread asks for it.  One atomic load, which
             * on x86 is a plain one; the release itself is rare.
             */
            if (unlikely(bql_wanted_by_other())) {
                bql_release_lazy();
            }
#endif

            TCGTBCPUState s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
            s.cflags = cpu->cflags_next_tb;

            /*
             * When requested, use an exact setting for cflags for the next
             * execution.  This is used for icount, precise smc, and stop-
             * after-access watchpoints.  Since this request should never
             * have CF_INVALID set, -1 is a convenient invalid value that
             * does not require tcg headers for cpu_common_reset.
             */
            if (s.cflags == -1) {
                s.cflags = curr_cflags(cpu);
            } else {
                cpu->cflags_next_tb = -1;
            }

            if (check_for_breakpoints(cpu, s.pc, &s.cflags)) {
                break;
            }

            tb = tb_lookup(cpu, &s);
            if (tb == NULL) {
                CPUJumpCache *jc;
                uint32_t h;

                mmap_lock();
                tb = tb_gen_code(cpu, s);
                mmap_unlock();

                /*
                 * We add the TB in the virtual pc hash table
                 * for the fast lookup
                 */
                h = tb_jmp_hash(s.pc, s.flags);
                jc = cpu->tb_jmp_cache;
                jc->array[h].pc = tb_jmp_cache_key(jc, s.pc);
                qatomic_set(&jc->array[h].tb, tb);
            }
            if (tb_cflags(tb) & CF_MEMORY_TIMING) {
                tcg_memory_timing_fetch(cpu, tb);
            }

#ifndef CONFIG_USER_ONLY
            /*
             * We don't take care of direct jumps when address mapping
             * changes in system emulation.  So it's not safe to make a
             * direct jump to a TB spanning two pages because the mapping
             * for the second page can change.
             */
            if (tb_page_addr1(tb) != -1) {
#ifdef CONFIG_TCG_WASM64
                /*
                 * Unless the second page is an inlined callee's
                 * (translation-block.h w64_inl): those chains are dropped
                 * whenever the mapping may have changed
                 * (tb_unlink_inlined, from tcg_flush_jmp_cache and
                 * tb_jmp_cache_clear_page), which is what makes a
                 * direct jump into the TB safe.
                 */
                if (!tb->w64_inl)
#endif
                last_tb = NULL;
            }
#endif
            /* A TB must not jump into code timed for another memory class. */
            if (last_tb &&
                ((tb_cflags(last_tb) ^ tb_cflags(tb)) & CF_MEMORY_TIMING)) {
                last_tb = NULL;
            }
            /* See if we can patch the calling TB. */
            if (last_tb) {
                tb_add_jump(last_tb, tb_exit, tb);
            }

            cpu_loop_exec_tb(cpu, tb, s.pc, &last_tb, &tb_exit);

            /* The TB ended with an exception: take it before interrupts */
            if (unlikely(cpu->exception_index >= 0)) {
                break;
            }

            /* Try to align the host and virtual clocks
               if the guest is in advance */
            align_clocks(sc, cpu);
        }
    }
    return excp;
}

static int cpu_exec_setjmp(CPUState *cpu, SyncClocks *sc)
{
    /* Prepare setjmp context for exception handling. */
    if (unlikely(sigsetjmp(cpu->jmp_env, 0) != 0)) {
        cpu_exec_longjmp_cleanup(cpu);
    }

    return cpu_exec_loop(cpu, sc);
}

int cpu_exec(CPUState *cpu)
{
    int excp;
    SyncClocks sc = { 0 };

    /* replay_interrupt may need current_cpu */
    current_cpu = cpu;

#ifndef CONFIG_USER_ONLY
    if (cpu->halted) {
        if (!cpu_poll_while_halted(cpu)) {
            return EXCP_HALTED;
        }
        assert(!cpu->halted);
    }
#endif

    RCU_READ_LOCK_GUARD();
    cpu_exec_enter(cpu);

    /*
     * Calculate difference between guest clock and host clock.
     * This delay includes the delay of the last cycle, so
     * what we have to do is sleep until it is 0. As for the
     * advance/delay we gain here, we try to fix it next time.
     */
    init_delay_params(&sc, cpu);

    excp = cpu_exec_setjmp(cpu, &sc);

    cpu_exec_exit(cpu);
    return excp;
}

#ifndef CONFIG_USER_ONLY
static bool cpu_nested_must_exit(CPUState *cpu, TranslationBlock **last_tb)
{
    if (cpu->cflags_next_tb != -1 && cpu->cflags_next_tb & CF_NOIRQ) {
        return false;
    }

    qatomic_set_mb(&cpu->neg.icount_decr.u16.high, 0);
    if (cpu_test_interrupt(cpu, ~0) &&
        cpu->cc->tcg_ops->cpu_exec_interrupt(cpu, cpu->interrupt_request)) {
        cpu->exception_index = -1;
        *last_tb = NULL;
    }
    return qatomic_load_acquire(&cpu->exit_request) ||
           cpu_cycle_budget_expired(cpu);
}

static void __attribute__((noinline)) cpu_exec_nested_loop(CPUState *cpu)
{
    TranslationBlock *last_tb = NULL;
    int tb_exit = 0;

    while (cpu->exception_index < 0 && !cpu_nested_must_exit(cpu, &last_tb)) {
        TCGTBCPUState s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
        TranslationBlock *tb;

        s.cflags = cpu->cflags_next_tb;
        if (s.cflags == -1) {
            s.cflags = curr_cflags(cpu);
        } else {
            cpu->cflags_next_tb = -1;
        }

        tb = tb_lookup(cpu, &s);
        if (tb == NULL) {
            tb = tb_gen_code(cpu, s);
        }
        if (tb_page_addr1(tb) != -1 && !tb->is_page1_far) {
            last_tb = NULL;
        }
        if (last_tb) {
            tb_add_jump(last_tb, tb_exit, tb);
        }
        cpu_loop_exec_tb(cpu, tb, s.pc, &last_tb, &tb_exit);
    }
}

int cpu_exec_nested(CPUState *cpu)
{
    TCGContext *runner_ctx = tcg_ctx;
    int excp;

    g_assert(bql_locked() && qemu_cpu_is_self(cpu->runner));
    process_queued_cpu_work(cpu);

    RCU_READ_LOCK_GUARD();
    tcg_ctx = cpu->own_tcg_ctx;
#ifdef CONFIG_TCG_WASM64
    W64ExecState runner_state = w64_exec_save();
#endif
    if (unlikely(sigsetjmp(cpu->jmp_env, 0) != 0)) {
#ifdef CONFIG_TCG_WASM64
        /* Only the nested execution unwound. The parent helper can
         * still fault or resume an interpreted ARM TB. */
        w64_exec_restore(runner_state);
#endif
        /* A TLB fault during translation leaves its pages locked. */
        if (tcg_ctx->gen_tb) {
            tb_unlock_pages(tcg_ctx->gen_tb);
            tcg_ctx->gen_tb = NULL;
        }
        assert_no_pages_locked();
    }
    cpu_exec_nested_loop(cpu);
    tcg_ctx = runner_ctx;

    qatomic_set(&cpu->exit_request, false);
    excp = cpu->exception_index;
    cpu->exception_index = -1;
    return excp;
}

void tcg_nested_cpu_init(CPUState *cpu)
{
    CPUState *runner = cpu->runner;
    TCGContext *thread_ctx = tcg_ctx;

    g_assert(runner->created && !runner->runner);
    *cpu->thread = *runner->thread;
    cpu->thread_id = runner->thread_id;
    cpu->neg.can_do_io = true;
    cpu->stopped = true;
    if (!cpu->as) {
        cpu_address_space_init(cpu, 0, "cpu-memory", cpu->memory);
    }
    tcg_cflags_set(cpu, (cpu->cluster_index << CF_CLUSTER_SHIFT) |
                        CF_COUNT_CYCLES);

    cpu->own_tcg_ctx = tcg_context_new_empty();
    tcg_ctx = cpu->own_tcg_ctx;
    cpu->cc->tcg_ops->initialize();
    tcg_ctx = thread_ctx;
    cpu->created = true;
}
#endif /* !CONFIG_USER_ONLY */

bool tcg_exec_realizefn(CPUState *cpu, Error **errp)
{
    static bool tcg_target_initialized;

    if (!tcg_target_initialized && !cpu_is_in_device(cpu)) {
        /* Check mandatory TCGCPUOps handlers */
        const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
#ifndef CONFIG_USER_ONLY
        assert(tcg_ops->cpu_exec_interrupt);
        assert(tcg_ops->cpu_exec_reset);
        assert(tcg_ops->pointer_wrap);
#endif /* !CONFIG_USER_ONLY */
        assert(tcg_ops->translate_code);
        assert(tcg_ops->get_tb_cpu_state);
        assert(tcg_ops->mmu_index);
        tcg_ops->initialize();
        tcg_target_initialized = true;
    }

    /*
     * A pc-relative TB runs at any virtual address that maps its code, so a
     * direct link to another page would be wrong for all but one of them.
     */
    if (tcg_cross_page_links) {
        cpu->tcg_cflags &= ~CF_PCREL;
    }

    /* Pick up one-insn-per-tb and -d nochain from the command line. */
    tcg_update_cflags(cpu);

    cpu->tb_jmp_cache = g_new0(CPUJumpCache, 1);
    tlb_init(cpu);
#ifndef CONFIG_USER_ONLY
    tcg_iommu_init_notifier_list(cpu);
#endif /* !CONFIG_USER_ONLY */
    /* qemu_plugin_vcpu_init_hook delayed until cpu_index assigned. */

    return true;
}

/* undo the initializations in reverse order */
void tcg_exec_unrealizefn(CPUState *cpu)
{
#ifndef CONFIG_USER_ONLY
    tcg_iommu_free_notifier_list(cpu);
#endif /* !CONFIG_USER_ONLY */

    tlb_destroy(cpu);
    g_free_rcu(cpu->tb_jmp_cache, rcu);
}
