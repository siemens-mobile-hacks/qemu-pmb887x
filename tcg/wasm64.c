/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * WebAssembly backend with forked TCI, based on tci.c
 *
 * Copyright (c) 2009, 2011, 2016 Stefan Weil
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "tcg/tcg.h"
#include "tcg/tcg-ldst.h"
#include "tcg/helper-info.h"
#include <ffi.h>
#include <emscripten.h>
#include "tcg-internal.h"
#include "wasm64.h"

/* TBs executed more than this value will be compiled to wasm */
#define INSTANTIATE_NUM 1500

/* TBs executed this many times join a batch, see BATCH_TB_MAX */
#define STAGE_NUM 1

#define EM_JS_PRE(ret, name, args, body...) EM_JS(ret, name, args, body)

#define DEC_PTR(p) bigintToI53Checked(p)
#define ENC_PTR(p) BigInt(p)
#if defined(WASM64_MEMORY64_2)
#define ENC_WASM_TABLE_IDX(i) Number(i)
#else
#define ENC_WASM_TABLE_IDX(i) i
#endif

/*
 * Compiles the module of a batch and stores the function table index of the
 * function of each TB, exported as "0", "1"..., to funcs.
 */
EM_JS_PRE(void, instantiate_batch, (void *wasm_begin,
                                    int wasm_size,
                                    void *helpers,
                                    int helper_num,
                                    void *funcs,
                                    int func_num),
{
    const memory_v = new DataView(HEAP8.buffer);
    const wasm = HEAP8.subarray(DEC_PTR(wasm_begin),
                                DEC_PTR(wasm_begin) + wasm_size);
    var helper = {};
    for (var i = 0; i < helper_num; i++) {
        const idx = memory_v.getBigInt64(DEC_PTR(helpers) + i * 8, true);
        helper[i] = wasmTable.get(ENC_WASM_TABLE_IDX(idx));
    }
    const mod = new WebAssembly.Module(new Uint8Array(wasm));
    const inst = new WebAssembly.Instance(mod, {
            "env" : {
                "memory" : wasmMemory,
                "table" : wasmTable,
            },
            "helper" : helper,
    });

    for (var i = 0; i < func_num; i++) {
        const func = addFunction(inst.exports[i], 'ii');
        memory_v.setBigInt64(DEC_PTR(funcs) + i * 8, BigInt(func), true);
    }
});

__thread uintptr_t tci_tb_ptr;

static void tci_args_l(uint32_t insn, const void *tb_ptr, void **l0)
{
    int diff = sextract32(insn, 12, 20);
    *l0 = diff ? (void *)tb_ptr + diff : NULL;
}

static void tci_args_r(uint32_t insn, TCGReg *r0)
{
    *r0 = extract32(insn, 8, 4);
}

static void tci_args_nl(uint32_t insn, const void *tb_ptr,
                        uint8_t *n0, void **l1)
{
    *n0 = extract32(insn, 8, 4);
    *l1 = sextract32(insn, 12, 20) + (void *)tb_ptr;
}

static void tci_args_rl(uint32_t insn, const void *tb_ptr,
                        TCGReg *r0, void **l1)
{
    *r0 = extract32(insn, 8, 4);
    *l1 = sextract32(insn, 12, 20) + (void *)tb_ptr;
}

static void tci_args_rr(uint32_t insn, TCGReg *r0, TCGReg *r1)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
}

static void tci_args_ri(uint32_t insn, TCGReg *r0, tcg_target_ulong *i1)
{
    *r0 = extract32(insn, 8, 4);
    *i1 = sextract32(insn, 12, 20);
}

static void tci_args_rrm(uint32_t insn, TCGReg *r0,
                         TCGReg *r1, MemOpIdx *m2)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *m2 = extract32(insn, 16, 16);
}

static void tci_args_rrr(uint32_t insn, TCGReg *r0, TCGReg *r1, TCGReg *r2)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
}

static void tci_args_rrs(uint32_t insn, TCGReg *r0, TCGReg *r1, int32_t *i2)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *i2 = sextract32(insn, 16, 16);
}

static void tci_args_rrbb(uint32_t insn, TCGReg *r0, TCGReg *r1,
                          uint8_t *i2, uint8_t *i3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *i2 = extract32(insn, 16, 6);
    *i3 = extract32(insn, 22, 6);
}

static void tci_args_rrrc(uint32_t insn,
                          TCGReg *r0, TCGReg *r1, TCGReg *r2, TCGCond *c3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *c3 = extract32(insn, 20, 4);
}

static void tci_args_rrrrrc(uint32_t insn, TCGReg *r0, TCGReg *r1,
                            TCGReg *r2, TCGReg *r3, TCGReg *r4, TCGCond *c5)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *r3 = extract32(insn, 20, 4);
    *r4 = extract32(insn, 24, 4);
    *c5 = extract32(insn, 28, 4);
}

static bool tci_compare32(uint32_t u0, uint32_t u1, TCGCond condition)
{
    bool result = false;
    int32_t i0 = u0;
    int32_t i1 = u1;
    switch (condition) {
    case TCG_COND_EQ:
        result = (u0 == u1);
        break;
    case TCG_COND_NE:
        result = (u0 != u1);
        break;
    case TCG_COND_LT:
        result = (i0 < i1);
        break;
    case TCG_COND_GE:
        result = (i0 >= i1);
        break;
    case TCG_COND_LE:
        result = (i0 <= i1);
        break;
    case TCG_COND_GT:
        result = (i0 > i1);
        break;
    case TCG_COND_LTU:
        result = (u0 < u1);
        break;
    case TCG_COND_GEU:
        result = (u0 >= u1);
        break;
    case TCG_COND_LEU:
        result = (u0 <= u1);
        break;
    case TCG_COND_GTU:
        result = (u0 > u1);
        break;
    default:
        g_assert_not_reached();
    }
    return result;
}

static bool tci_compare64(uint64_t u0, uint64_t u1, TCGCond condition)
{
    bool result = false;
    int64_t i0 = u0;
    int64_t i1 = u1;
    switch (condition) {
    case TCG_COND_EQ:
        result = (u0 == u1);
        break;
    case TCG_COND_NE:
        result = (u0 != u1);
        break;
    case TCG_COND_LT:
        result = (i0 < i1);
        break;
    case TCG_COND_GE:
        result = (i0 >= i1);
        break;
    case TCG_COND_LE:
        result = (i0 <= i1);
        break;
    case TCG_COND_GT:
        result = (i0 > i1);
        break;
    case TCG_COND_LTU:
        result = (u0 < u1);
        break;
    case TCG_COND_GEU:
        result = (u0 >= u1);
        break;
    case TCG_COND_LEU:
        result = (u0 <= u1);
        break;
    case TCG_COND_GTU:
        result = (u0 > u1);
        break;
    default:
        g_assert_not_reached();
    }
    return result;
}

static uint64_t tci_qemu_ld(CPUArchState *env, uint64_t taddr,
                            MemOpIdx oi, const void *tb_ptr)
{
    MemOp mop = get_memop(oi);
    uintptr_t ra = (uintptr_t)tb_ptr;

    switch (mop & MO_SSIZE) {
    case MO_UB:
        return helper_ldub_mmu(env, taddr, oi, ra);
    case MO_SB:
        return helper_ldsb_mmu(env, taddr, oi, ra);
    case MO_UW:
        return helper_lduw_mmu(env, taddr, oi, ra);
    case MO_SW:
        return helper_ldsw_mmu(env, taddr, oi, ra);
    case MO_UL:
        return helper_ldul_mmu(env, taddr, oi, ra);
    case MO_SL:
        return helper_ldsl_mmu(env, taddr, oi, ra);
    case MO_UQ:
        return helper_ldq_mmu(env, taddr, oi, ra);
    default:
        g_assert_not_reached();
    }
}

static void tci_qemu_st(CPUArchState *env, uint64_t taddr, uint64_t val,
                        MemOpIdx oi, const void *tb_ptr)
{
    MemOp mop = get_memop(oi);
    uintptr_t ra = (uintptr_t)tb_ptr;

    switch (mop & MO_SIZE) {
    case MO_UB:
        helper_stb_mmu(env, taddr, val, oi, ra);
        break;
    case MO_UW:
        helper_stw_mmu(env, taddr, val, oi, ra);
        break;
    case MO_UL:
        helper_stl_mmu(env, taddr, val, oi, ra);
        break;
    case MO_UQ:
        helper_stq_mmu(env, taddr, val, oi, ra);
        break;
    default:
        g_assert_not_reached();
    }
}

static __thread int thread_idx;

static inline int32_t get_counter_local(void *tb_ptr)
{
    return get_counter(tb_ptr, thread_idx);
}

static inline void set_counter_local(void *tb_ptr, int v)
{
    set_counter(tb_ptr, thread_idx, v);
}

static inline struct WasmInstanceInfo *get_info_local(void *tb_ptr)
{
    return get_info(tb_ptr, thread_idx);
}

static inline void set_info_local(void *tb_ptr, struct WasmInstanceInfo *info)
{
    set_info(tb_ptr, thread_idx, info);
}

/*
 * inc_counter increments the execution counter in the specified TB.
 * If the counter reaches the limit, it returns true otherwise returns false.
 */
static inline bool inc_counter(void *tb_ptr)
{
    int32_t counter = get_counter_local(tb_ptr);
    if ((counter >= 0) && (counter < INSTANTIATE_NUM)) {
        set_counter_local(tb_ptr, counter + 1);
    } else {
        return true; /* enter to wasm TB */
    }
    return false;
}

/*
 * A helper may run TCG code of another CPU model (a device emulating a DSP),
 * so tcg_qemu_tb_exec() nests: each call keeps its context in its own frame.
 * A longjmp out of the outermost call leaves ctx at a dead frame, which the
 * next call replaces before any use.
 */
static __thread struct WasmContext *ctx;

static uintptr_t tcg_qemu_tb_exec_tci(CPUArchState *env)
{
    uint32_t *tb_ptr = get_tci_ptr(ctx->tb_ptr);
    tcg_target_ulong regs[TCG_TARGET_NB_REGS];
    uint64_t stack[(TCG_STATIC_CALL_ARGS_SIZE + TCG_STATIC_FRAME_SIZE)
                   / sizeof(uint64_t)];

    regs[TCG_AREG0] = (tcg_target_ulong)env;
    regs[TCG_REG_CALL_STACK] = (uintptr_t)stack;

    for (;;) {
        uint32_t insn;
        TCGOpcode opc;
        TCGReg r0, r1, r2, r3, r4;
        tcg_target_ulong t1;
        uint8_t pos, len;
        TCGCond condition;
        uint32_t tmp32;
        uint64_t taddr;
        MemOpIdx oi;
        int32_t ofs;
        void *ptr;

        insn = *tb_ptr++;
        opc = extract32(insn, 0, 8);

        switch (opc) {
        case INDEX_op_call:
            {
                void *call_slots[MAX_CALL_IARGS];
                ffi_cif *cif;
                void *func;
                unsigned i, s, n;

                tci_args_nl(insn, tb_ptr, &len, &ptr);
                func = ((void **)ptr)[0];
                cif = ((void **)ptr)[1];

                n = cif->nargs;
                for (i = s = 0; i < n; ++i) {
                    ffi_type *t = cif->arg_types[i];
                    call_slots[i] = &stack[s];
                    s += DIV_ROUND_UP(t->size, 8);
                }

                /* Helper functions may need to access the "return address" */
                tci_tb_ptr = (uintptr_t)tb_ptr;
                ffi_call(cif, func, stack, call_slots);
            }

            switch (len) {
            case 0: /* void */
                break;
            case 1: /* uint32_t */
                /*
                 * The result winds up "left-aligned" in the stack[0] slot.
                 * Note that libffi has an odd special case in that it will
                 * always widen an integral result to ffi_arg.
                 */
                if (sizeof(ffi_arg) == 8) {
                    regs[TCG_REG_R0] = (uint32_t)stack[0];
                } else {
                    regs[TCG_REG_R0] = *(uint32_t *)stack;
                }
                break;
            case 2: /* uint64_t */
                memcpy(&regs[TCG_REG_R0], stack, 8);
                break;
            case 3: /* Int128 */
                memcpy(&regs[TCG_REG_R0], stack, 16);
                break;
            default:
                g_assert_not_reached();
            }
            break;
        case INDEX_op_and:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] & regs[r2];
            break;
        case INDEX_op_or:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] | regs[r2];
            break;
        case INDEX_op_xor:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] ^ regs[r2];
            break;
        case INDEX_op_add:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] + regs[r2];
            break;
        case INDEX_op_sub:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] - regs[r2];
            break;
        case INDEX_op_mul:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] * regs[r2];
            break;
        case INDEX_op_extract:
            tci_args_rrbb(insn, &r0, &r1, &pos, &len);
            regs[r0] = extract64(regs[r1], pos, len);
            break;
        case INDEX_op_sextract:
            tci_args_rrbb(insn, &r0, &r1, &pos, &len);
            regs[r0] = sextract64(regs[r1], pos, len);
            break;
        case INDEX_op_shl:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] << (regs[r2] % TCG_TARGET_REG_BITS);
            break;
        case INDEX_op_shr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] >> (regs[r2] % TCG_TARGET_REG_BITS);
            break;
        case INDEX_op_sar:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ((tcg_target_long)regs[r1]
                        >> (regs[r2] % TCG_TARGET_REG_BITS));
            break;
        case INDEX_op_neg:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = -regs[r1];
            break;
        case INDEX_op_setcond:
            tci_args_rrrc(insn, &r0, &r1, &r2, &condition);
            regs[r0] = tci_compare64(regs[r1], regs[r2], condition);
            break;
        case INDEX_op_movcond:
            tci_args_rrrrrc(insn, &r0, &r1, &r2, &r3, &r4, &condition);
            tmp32 = tci_compare64(regs[r1], regs[r2], condition);
            regs[r0] = regs[tmp32 ? r3 : r4];
            break;
        case INDEX_op_tci_setcond32:
            tci_args_rrrc(insn, &r0, &r1, &r2, &condition);
            regs[r0] = tci_compare32(regs[r1], regs[r2], condition);
            break;
        case INDEX_op_tci_movcond32:
            tci_args_rrrrrc(insn, &r0, &r1, &r2, &r3, &r4, &condition);
            tmp32 = tci_compare32(regs[r1], regs[r2], condition);
            regs[r0] = regs[tmp32 ? r3 : r4];
            break;
        case INDEX_op_mov:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = regs[r1];
            break;
        case INDEX_op_tci_movi:
            tci_args_ri(insn, &r0, &t1);
            regs[r0] = t1;
            break;
        case INDEX_op_tci_movl:
            tci_args_rl(insn, tb_ptr, &r0, &ptr);
            regs[r0] = *(tcg_target_ulong *)ptr;
            break;
        case INDEX_op_ld:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(tcg_target_ulong *)ptr;
            break;
        case INDEX_op_ld8u:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(uint8_t *)ptr;
            break;
        case INDEX_op_ld8s:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(int8_t *)ptr;
            break;
        case INDEX_op_ld16u:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(uint16_t *)ptr;
            break;
        case INDEX_op_ld16s:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(int16_t *)ptr;
            break;
        case INDEX_op_st:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(tcg_target_ulong *)ptr = regs[r0];
            break;
        case INDEX_op_st8:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(uint8_t *)ptr = regs[r0];
            break;
        case INDEX_op_st16:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(uint16_t *)ptr = regs[r0];
            break;
        case INDEX_op_ld32u:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(uint32_t *)ptr;
            break;
        case INDEX_op_ld32s:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(int32_t *)ptr;
            break;
        case INDEX_op_st32:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(uint32_t *)ptr = regs[r0];
            break;
        case INDEX_op_divs:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int64_t)regs[r1] / (int64_t)regs[r2];
            break;
        case INDEX_op_divu:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint64_t)regs[r1] / (uint64_t)regs[r2];
            break;
        case INDEX_op_rems:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int64_t)regs[r1] % (int64_t)regs[r2];
            break;
        case INDEX_op_remu:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint64_t)regs[r1] % (uint64_t)regs[r2];
            break;
        case INDEX_op_tci_divs32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int32_t)regs[r1] / (int32_t)regs[r2];
            break;
        case INDEX_op_tci_divu32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint32_t)regs[r1] / (uint32_t)regs[r2];
            break;
        case INDEX_op_tci_rems32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int32_t)regs[r1] % (int32_t)regs[r2];
            break;
        case INDEX_op_tci_remu32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint32_t)regs[r1] % (uint32_t)regs[r2];
            break;
        case INDEX_op_ctpop:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = ctpop64(regs[r1]);
            break;
        case INDEX_op_clz:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] ? clz64(regs[r1]) : regs[r2];
            break;
        case INDEX_op_ctz:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] ? ctz64(regs[r1]) : regs[r2];
            break;
        case INDEX_op_tci_clz32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = regs[r1];
            regs[r0] = tmp32 ? clz32(tmp32) : regs[r2];
            break;
        case INDEX_op_tci_ctz32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = regs[r1];
            regs[r0] = tmp32 ? ctz32(tmp32) : regs[r2];
            break;
        case INDEX_op_rotl:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = rol64(regs[r1], regs[r2] & 63);
            break;
        case INDEX_op_rotr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ror64(regs[r1], regs[r2] & 63);
            break;
        case INDEX_op_tci_rotl32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = rol32(regs[r1], regs[r2] & 31);
            break;
        case INDEX_op_tci_rotr32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ror32(regs[r1], regs[r2] & 31);
            break;
        case INDEX_op_br:
            /* Unlike exit_tb, offset 0 is the next instruction */
            tb_ptr = (void *)tb_ptr + sextract32(insn, 12, 20);
            continue;
        case INDEX_op_brcond:
            tci_args_rl(insn, tb_ptr, &r0, &ptr);
            if (regs[r0]) {
                tb_ptr = ptr;
            }
            break;
        case INDEX_op_exit_tb:
            tci_args_l(insn, tb_ptr, &ptr);
            ctx->tb_ptr = 0;
            return (uintptr_t)ptr;
        case INDEX_op_goto_tb:
            tci_args_l(insn, tb_ptr, &ptr);
            if (tb_ptr != *(void **)ptr) {
                tb_ptr = *(void **)ptr;
                ctx->tb_ptr = tb_ptr;
                if (inc_counter(tb_ptr)) {
                    return 0; /* enter to wasm TB */
                }
                tb_ptr = get_tci_ptr(tb_ptr);
            }
            break;
        case INDEX_op_goto_ptr:
            tci_args_r(insn, &r0);
            ptr = (void *)regs[r0];
            if (!ptr) {
                ctx->tb_ptr = 0;
                return 0;
            }
            tb_ptr = ptr;
            ctx->tb_ptr = tb_ptr;
            if (inc_counter(tb_ptr)) {
                return 0; /* enter to wasm TB */
            }
            tb_ptr = get_tci_ptr(tb_ptr);
            break;
        case INDEX_op_qemu_ld:
            tci_args_rrm(insn, &r0, &r1, &oi);
            taddr = regs[r1];
            regs[r0] = tci_qemu_ld(env, taddr, oi, tb_ptr);
            break;
        case INDEX_op_tci_qemu_ld_rrr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            taddr = regs[r1];
            oi = regs[r2];
            regs[r0] = tci_qemu_ld(env, taddr, oi, tb_ptr);
            break;
        case INDEX_op_qemu_st:
            tci_args_rrm(insn, &r0, &r1, &oi);
            taddr = regs[r1];
            tci_qemu_st(env, taddr, regs[r0], oi, tb_ptr);
            break;
        case INDEX_op_tci_qemu_st_rrr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            taddr = regs[r1];
            oi = regs[r2];
            tci_qemu_st(env, taddr, regs[r0], oi, tb_ptr);
            break;
        case INDEX_op_mb:
            /* Ensure ordering for all kinds */
            smp_mb();
            break;
        default:
            g_assert_not_reached();
        }
    }
}

/*
 * TBs are compiled in batches: a TB joins the open batch when it has run
 * STAGE_NUM times, and the batch becomes one Wasm module when one of its TBs
 * has run INSTANTIATE_NUM times or when it is full.
 */
#define BATCH_TB_MAX 256

/*
 * The maximum number of instances that can exist simultaneously
 *
 * If this limit is reached and a new instance is required, older instances are
 * removed to allow creation of new ones without exceeding the browser's limit.
 */
#define MAX_INSTANCES 1024

struct WasmBatch {
    int num;

    /* tcg_region_reset_count when the first TB joined */
    unsigned int region_reset_count;

    struct WasmInstanceInfo info[BATCH_TB_MAX];
};

static int instances_global;

/* The compiled batches from begin, followed by the open batch at end */
#define BATCHES_BUF_MAX (MAX_INSTANCES + 1)

static __thread struct WasmBatch *batches;
static __thread int batches_begin;
static __thread int batches_end;

static int compiled_batch_num(void)
{
    return (batches_end - batches_begin + BATCHES_BUF_MAX) % BATCHES_BUF_MAX;
}

/*
 * Removes the functions of the older half of the batches.  The engine frees
 * an instance when the garbage collector finds it unreachable; the vCPU
 * thread does not wait for that, as it runs inside an RCU read-side
 * critical section where it must not yield to the event loop.
 */
static void remove_old_instances(void)
{
    int num = compiled_batch_num() / 2;

    for (int i = 0; i < num; i++) {
        struct WasmBatch *batch = &batches[batches_begin];

        for (int j = 0; j < batch->num; j++) {
            EM_ASM({ removeFunction($0); }, batch->info[j].tb_func);
            batch->info[j].tb_ptr = NULL;
        }
        batch->num = 0;
        batches_begin = (batches_begin + 1) % BATCHES_BUF_MAX;
    }
    qatomic_sub(&instances_global, num);
}

static bool can_add_instance(void)
{
    return qatomic_read(&instances_global) < MAX_INSTANCES;
}

static wasm_tb_func get_instance_from_tb(void *tb_ptr)
{
    struct WasmInstanceInfo *elm = get_info_local(tb_ptr);
    if (elm == NULL) {
        return NULL;
    }
    if (elm->tb_ptr != tb_ptr) {
        /*
         * This TB was instantiated before, but its batch has been removed or
         * dropped: it joins a batch again like a new TB.
         */
        set_counter_local(tb_ptr, 0);
        set_info_local(tb_ptr, NULL);
        return NULL;
    }
    return elm->tb_func;
}

static void drop_open_batch(void)
{
    struct WasmBatch *batch = &batches[batches_end];

    for (int i = 0; i < batch->num; i++) {
        batch->info[i].tb_ptr = NULL;
    }
    batch->num = 0;
}

enum WasmSection {
    WASM_SECTION_CUSTOM = 0x00,
    WASM_SECTION_TYPE = 0x01,
    WASM_SECTION_IMPORT = 0x02,
    WASM_SECTION_FUNCTION = 0x03,
    WASM_SECTION_EXPORT = 0x07,
    WASM_SECTION_CODE = 0x0a,
};

static void wasm_out8(GByteArray *buf, uint8_t v)
{
    g_byte_array_append(buf, &v, 1);
}

static void wasm_out_leb128(GByteArray *buf, uint32_t v)
{
    do {
        uint8_t b = v & 0x7f;

        v >>= 7;
        wasm_out8(buf, v ? (b | 0x80) : b);
    } while (v);
}

static void wasm_out_name(GByteArray *buf, const char *name)
{
    size_t len = strlen(name);

    wasm_out_leb128(buf, len);
    g_byte_array_append(buf, (const guint8 *)name, len);
}

static void wasm_out_section(GByteArray *mod, enum WasmSection id,
                             GByteArray *sec)
{
    wasm_out8(mod, id);
    wasm_out_leb128(mod, sec->len);
    g_byte_array_append(mod, sec->data, sec->len);
}

/* Size of a Wasm function type: 0x60, params and results of one byte each */
static int wasm_func_type_size(const uint8_t *type)
{
    int params = type[1];

    return 2 + params + 1 + type[2 + params];
}

enum WasmBatchType {
    TB_TYPE_IDX,
    HELPER_TYPE_IDX_START,
};

static const uint8_t batch_header[] = {
    0x0, 0x61, 0x73, 0x6d, /* magic */
    0x01, 0x0, 0x0, 0x0,   /* version */
};

static const uint8_t batch_fixed_types[] = {
    0x60, 0x01, PTR_TYPE, 0x01, PTR_TYPE, /* TB_TYPE_IDX: TB function */
};

static const uint8_t batch_memory_import[] = {
    0x03, 0x65, 0x6e, 0x76,                   /* module: "env" */
    0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, /* name: "memory" */
#if defined(WASM64_MEMORY64_2)
    /* 32bit memory is used for Emscripten's "-sMEMORY64=2" configuration. */
    0x02, 0x03,                               /* shared mem */
    0x00, 0x80, 0x80, 0x04,                   /* min: 0, max: 65536 pages */
#else
    /*
     * 64bit memory is used for Emscripten's "-sMEMORY64=1" configuration.
     * Note: the maximum 64bit memory size of the engine implementations is
     * limited to 262144 pages(16GiB)
     * https://webassembly.github.io/memory64/js-api/#limits
     */
    0x02, 0x07,                               /* shared mem(64bit) */
    0x00, 0x80, 0x80, 0x10,                   /* min: 0, max: 262144 pages */
#endif
};

/* The function table, which TBs tail-call each other through */
static const uint8_t batch_table_import[] = {
    0x03, 0x65, 0x6e, 0x76,                   /* module: "env" */
    0x05, 0x74, 0x61, 0x62, 0x6c, 0x65,       /* name: "table" */
#if defined(WASM64_MEMORY64_2)
    0x01, 0x70, 0x00, 0x00,                   /* funcref table, min: 0 */
#else
    0x01, 0x70, 0x04, 0x00,                   /* funcref table64, min: 0 */
#endif
};

/*
 * The helpers and the helper types of a batch, each listed once.
 */
struct WasmBatchLink {
    GHashTable *helper_idx;     /* table index of a helper -> helper number */
    GArray *helpers;            /* helper number -> table index */
    GArray *helper_types;       /* helper number -> type number */
    GHashTable *type_idx;       /* GBytes of a type -> type number + 1 */
    GByteArray *types;
    int type_num;
};

static int batch_link_type(struct WasmBatchLink *link, const uint8_t *type)
{
    int size = wasm_func_type_size(type);
    g_autoptr(GBytes) key = g_bytes_new(type, size);
    int idx = GPOINTER_TO_INT(g_hash_table_lookup(link->type_idx, key));

    if (idx) {
        return idx - 1;
    }
    g_byte_array_append(link->types, type, size);
    g_hash_table_insert(link->type_idx, g_bytes_ref(key),
                        GINT_TO_POINTER(link->type_num + 1));
    return link->type_num++;
}

static int batch_link_helper(struct WasmBatchLink *link, intptr_t func,
                             const uint8_t *type)
{
    gpointer value;
    int idx, type_idx;

    if (g_hash_table_lookup_extended(link->helper_idx, (gpointer)func,
                                     NULL, &value)) {
        return GPOINTER_TO_INT(value);
    }
    idx = link->helpers->len;
    type_idx = batch_link_type(link, type);
    g_array_append_val(link->helpers, func);
    g_array_append_val(link->helper_types, type_idx);
    g_hash_table_insert(link->helper_idx, (gpointer)func, GINT_TO_POINTER(idx));
    return idx;
}

static uint32_t read_fixed_leb128(const uint8_t *p)
{
    uint32_t v = 0;

    for (int i = 0; i < WASM_CALL_FIXUP_SIZE; i++) {
        v |= (uint32_t)(p[i] & 0x7f) << (i * 7);
    }
    return v;
}

/*
 * Appends the body of the TB with its helper calls linked to the batch,
 * returns the offset of the body in code
 */
static uint32_t batch_link_body(struct WasmBatchLink *link, GByteArray *code,
                                struct WasmTBHeader *h)
{
    const uint8_t *type = h->type_ptr;
    g_autofree int *helper_map = g_new(int, h->import_num);
    uint8_t *body;

    for (int i = 0; i < h->import_num; i++) {
        helper_map[i] = batch_link_helper(link, h->import_ptr[i], type);
        type += wasm_func_type_size(type);
    }

    wasm_out_leb128(code, h->body_size);
    g_byte_array_append(code, h->body_ptr, h->body_size);
    body = code->data + code->len - h->body_size;

    for (int i = 0; i < h->call_fixup_num; i++) {
        uint32_t ofs;
        uint8_t *p;
        int local;

        memcpy(&ofs, (uint8_t *)h->call_fixup_ptr + i * sizeof(ofs),
               sizeof(ofs));
        p = body + ofs;
        local = read_fixed_leb128(p);
        write_fixed_leb128(p, helper_map[local]);
    }
    return body - code->data;
}

/*
 * Links each goto_tb site of the TB whose target slot holds another TB of
 * the batch to the function of that TB, and every other site to the TB
 * itself with a header that never matches.
 */
static void batch_link_jumps(struct WasmBatch *batch, int idx, uint8_t *body,
                             uint32_t func_idx_start)
{
    struct WasmTBHeader *h = batch->info[idx].tb_ptr;

    for (int i = 0; i < h->jmp_fixup_num; i++) {
        struct WasmJmpFixup *fixup = &h->jmp_fixups[i];
        void *target = (void *)qatomic_read(fixup->slot);
        uintptr_t header = 0;
        int func = idx;

        for (int j = 0; j < batch->num; j++) {
            if (j != idx && batch->info[j].tb_ptr == target) {
                header = (uintptr_t)target;
                func = j;
                break;
            }
        }
        write_fixed_sleb128_64(body + fixup->header_ofs, header);
        write_fixed_leb128(body + fixup->func_ofs, func_idx_start + func);
    }
}

/*
 * Writes the branch hinting custom section, which marks the hinted if
 * instructions of the TBs as likely taken.
 */
static void wasm_out_branch_hints(GByteArray *mod, struct WasmBatch *batch,
                                  uint32_t func_idx_start)
{
    g_autoptr(GByteArray) sec = g_byte_array_new();
    int funcs = 0;

    for (int i = 0; i < batch->num; i++) {
        struct WasmTBHeader *h = batch->info[i].tb_ptr;

        funcs += h->hint_num > 0;
    }
    if (!funcs) {
        return;
    }

    wasm_out_name(sec, "metadata.code.branch_hint");
    wasm_out_leb128(sec, funcs);
    for (int i = 0; i < batch->num; i++) {
        struct WasmTBHeader *h = batch->info[i].tb_ptr;

        if (!h->hint_num) {
            continue;
        }
        wasm_out_leb128(sec, func_idx_start + i);
        wasm_out_leb128(sec, h->hint_num);
        for (int j = 0; j < h->hint_num; j++) {
            uint32_t ofs;

            memcpy(&ofs, (uint8_t *)h->hint_ptr + j * sizeof(ofs), sizeof(ofs));
            wasm_out_leb128(sec, ofs);
            wasm_out_leb128(sec, 1);
            wasm_out8(sec, 1);
        }
    }
    wasm_out_section(mod, WASM_SECTION_CUSTOM, sec);
}

static GByteArray *build_batch_module(struct WasmBatch *batch,
                                      struct WasmBatchLink *link)
{
    g_autoptr(GByteArray) code = g_byte_array_new();
    g_autoptr(GByteArray) sec = g_byte_array_new();
    GByteArray *mod = g_byte_array_new();
    uint32_t body_ofs[BATCH_TB_MAX];
    uint32_t func_idx_start;

    wasm_out_leb128(code, batch->num);
    for (int i = 0; i < batch->num; i++) {
        body_ofs[i] = batch_link_body(link, code, batch->info[i].tb_ptr);
    }
    func_idx_start = link->helpers->len;
    for (int i = 0; i < batch->num; i++) {
        batch_link_jumps(batch, i, code->data + body_ofs[i], func_idx_start);
    }

    g_byte_array_append(mod, batch_header, sizeof(batch_header));

    wasm_out_leb128(sec, HELPER_TYPE_IDX_START + link->type_num);
    g_byte_array_append(sec, batch_fixed_types, sizeof(batch_fixed_types));
    g_byte_array_append(sec, link->types->data, link->types->len);
    wasm_out_section(mod, WASM_SECTION_TYPE, sec);

    g_byte_array_set_size(sec, 0);
    /* memory, table and the helpers */
    wasm_out_leb128(sec, 2 + link->helpers->len);
    g_byte_array_append(sec, batch_memory_import, sizeof(batch_memory_import));
    g_byte_array_append(sec, batch_table_import, sizeof(batch_table_import));
    for (int i = 0; i < link->helpers->len; i++) {
        char name[16];

        snprintf(name, sizeof(name), "%d", i);
        wasm_out_name(sec, "helper");
        wasm_out_name(sec, name);
        wasm_out8(sec, 0x00);
        wasm_out_leb128(sec, HELPER_TYPE_IDX_START +
                        g_array_index(link->helper_types, int, i));
    }
    wasm_out_section(mod, WASM_SECTION_IMPORT, sec);

    g_byte_array_set_size(sec, 0);
    wasm_out_leb128(sec, batch->num);
    for (int i = 0; i < batch->num; i++) {
        wasm_out_leb128(sec, TB_TYPE_IDX);
    }
    wasm_out_section(mod, WASM_SECTION_FUNCTION, sec);

    g_byte_array_set_size(sec, 0);
    wasm_out_leb128(sec, batch->num);
    for (int i = 0; i < batch->num; i++) {
        char name[16];

        snprintf(name, sizeof(name), "%d", i);
        wasm_out_name(sec, name);
        wasm_out8(sec, 0x00);
        wasm_out_leb128(sec, link->helpers->len + i);
    }
    wasm_out_section(mod, WASM_SECTION_EXPORT, sec);

    wasm_out_branch_hints(mod, batch, func_idx_start);
    wasm_out_section(mod, WASM_SECTION_CODE, code);
    return mod;
}

/*
 * Compiles the open batch and opens the next one.  Returns false if the
 * batch cannot be compiled now: its TBs keep running on TCI.
 */
static bool close_batch(void)
{
    struct WasmBatch *batch = &batches[batches_end];
    int next = (batches_end + 1) % BATCHES_BUF_MAX;
    struct WasmBatchLink link;
    wasm_tb_func funcs[BATCH_TB_MAX];

    if (!can_add_instance() || next == batches_begin) {
        remove_old_instances();
        if (!can_add_instance()) {
            return false;
        }
    }

    link = (struct WasmBatchLink) {
        .helper_idx = g_hash_table_new(NULL, NULL),
        .helpers = g_array_new(false, false, sizeof(intptr_t)),
        .helper_types = g_array_new(false, false, sizeof(int)),
        .type_idx = g_hash_table_new_full(g_bytes_hash, g_bytes_equal,
                                          (GDestroyNotify)g_bytes_unref,
                                          NULL),
        .types = g_byte_array_new(),
    };
    g_autoptr(GByteArray) mod = build_batch_module(batch, &link);
    instantiate_batch(mod->data, mod->len, link.helpers->data,
                      link.helpers->len, funcs, batch->num);
    g_hash_table_destroy(link.helper_idx);
    g_array_free(link.helpers, true);
    g_array_free(link.helper_types, true);
    g_hash_table_destroy(link.type_idx);
    g_byte_array_free(link.types, true);

    for (int i = 0; i < batch->num; i++) {
        batch->info[i].tb_func = funcs[i];
    }
    qatomic_inc(&instances_global);

    batches_end = next;
    batches[batches_end].num = 0;
    return true;
}

/* Puts the TB in the open batch, returns NULL if it cannot be compiled */
static struct WasmInstanceInfo *stage_tb(void *tb_ptr)
{
    struct WasmBatch *batch = &batches[batches_end];
    unsigned int reset_count = qatomic_read(&tcg_region_reset_count);
    struct WasmInstanceInfo *info;

    if (batch->num > 0 && batch->region_reset_count != reset_count) {
        drop_open_batch();
    }
    if (batch->num == BATCH_TB_MAX) {
        if (!close_batch()) {
            return NULL;
        }
        batch = &batches[batches_end];
    }
    if (batch->num == 0) {
        batch->region_reset_count = reset_count;
    }

    info = &batch->info[batch->num++];
    info->tb_ptr = tb_ptr;
    info->tb_func = NULL;
    set_info_local(tb_ptr, info);
    return info;
}

static int thread_idx_max;

static void init_wasm(void)
{
    thread_idx = qatomic_fetch_inc(&thread_idx_max);
    batches = g_new0(struct WasmBatch, BATCHES_BUF_MAX);
}

static __thread bool initdone;

static uintptr_t tcg_qemu_tb_exec_loop(void)
{
    while (true) {
        uintptr_t res;
        wasm_tb_func tb_func = get_instance_from_tb(ctx->tb_ptr);
        if (tb_func) {
            res = tb_func(ctx);
        } else {
            struct WasmInstanceInfo *info = get_info_local(ctx->tb_ptr);
            bool is_hot = inc_counter(ctx->tb_ptr);

            if (!info && get_counter_local(ctx->tb_ptr) >= STAGE_NUM) {
                info = stage_tb(ctx->tb_ptr);
            }
            if (info && is_hot && close_batch()) {
                res = info->tb_func(ctx);
            } else {
                res = tcg_qemu_tb_exec_tci(ctx->env);
            }
        }
        if (!ctx->tb_ptr) {
            return res;
        }
    }
}

uintptr_t tcg_qemu_tb_exec(CPUArchState *env, const void *v_tb_ptr)
{
    QEMU_UNINITIALIZED uint64_t stack[(TCG_STATIC_CALL_ARGS_SIZE +
                                       TCG_STATIC_FRAME_SIZE) /
                                      sizeof(uint64_t)];
    QEMU_UNINITIALIZED uint64_t buf128[2] QEMU_ALIGNED(16);
    struct WasmContext context = {
        .tb_ptr = (void *)v_tb_ptr,
        .tci_tb_ptr = &tci_tb_ptr,
        .buf128 = buf128,
        .env = env,
        .stack = stack,
    };
    struct WasmContext *outer = ctx;
    uintptr_t outer_tci_tb_ptr = tci_tb_ptr;
    uintptr_t res;

    if (!initdone) {
        init_wasm();
        initdone = true;
    }
    context.thread_idx = thread_idx;
    ctx = &context;
    res = tcg_qemu_tb_exec_loop();
    ctx = outer;
    tci_tb_ptr = outer_tci_tb_ptr;
    return res;
}
