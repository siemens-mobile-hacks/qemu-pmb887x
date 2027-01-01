/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The HiFi Audio Engine and the instructions of a T1050 that differ from later cores. */

#define T1050_PS_MASK 0x70FFF
#define T1050_INTENABLE_MASK 0x1F
#define T1050_EXCCAUSE_MASK 0x3F
#define T1050_DBREAKC_MASK 0xC000003F

#define QRST_OPCODE_MASK 0xFF000F
#define QRST_L32E 0x090000
#define QRST_RUR 0xE30000
#define QRST_WUR 0xF30000

#define HIFI_ADD_OPERATIONS 6

/* Widths of the user registers, 0 for those that do not exist */
static const uint8_t hifi_user_register_bits[HIFI_USER_REGISTERS] = {
    [HIFI_D0_L ... HIFI_C1_H] = 32,
    [HIFI_ACC_L] = 24,
    [HIFI_ACC_H] = 32,
    [HIFI_STATE] = 10,
    [HIFI_BIT_WORD] = 32,
    [HIFI_BITS_LEFT] = 6,
    [HIFI_BIT_ADDRESS] = 16,
    [HIFI_WORD_NEEDED] = 1,
    [HIFI_CODE] = 32,
    [HIFI_CODE_FOUND] = 1,
    [HIFI_WIDE_TABLE] = 1,
    [HIFI_LAST_CODE_WORD] = 16,
};

static const int8_t hifi_mac_pointer_steps[] = { -8, -4, -2, 0, 2, 4, 8 };

static bool hifi_has_insn(uint32_t insn) {
    uint32_t op1 = extract32(insn, 16, 4);

    switch (insn & QRST_OPCODE_MASK) {
    case QRST_RUR:
    case QRST_WUR:
        return true;
    }
    switch (extract32(insn, 0, 4)) {
    case 0:
        return op1 == HIFI_CUST0_OP1 || op1 == HIFI_CUST1_OP1;
    case HIFI_LSCI_OP0:
        return true;
    }
    return false;
}

static void gen_hifi_ld_ur(TCGv_i32 out, unsigned number) {
    tcg_gen_ld_i32(out, tcg_env, offsetof(CPUXtensaState, uregs[number]));
}

/* A load that ignores the low address bits and rotates the addressed byte to bit 0. */
static TCGv_i32 gen_hifi_ld_word(DisasContext *dc, TCGv_i32 address) {
    TCGv_i32 aligned = tcg_temp_new_i32();
    TCGv_i32 word = tcg_temp_new_i32();
    TCGv_i32 shift = tcg_temp_new_i32();

    tcg_gen_andi_i32(aligned, address, ~3);
    tcg_gen_qemu_ld_i32(word, aligned, dc->cring, MO_LEUL);
    tcg_gen_shli_i32(shift, address, 3);
    tcg_gen_andi_i32(shift, shift, 31);
    tcg_gen_rotr_i32(word, word, shift);
    return word;
}

static TCGv_i64 gen_hifi_ld_pair(DisasContext *dc, TCGv_i32 address) {
    TCGv_i32 aligned = tcg_temp_new_i32();
    TCGv_i32 shift = tcg_temp_new_i32();
    TCGv_i64 shift64 = tcg_temp_new_i64();
    TCGv_i64 pair = tcg_temp_new_i64();

    tcg_gen_andi_i32(aligned, address, ~7);
    tcg_gen_qemu_ld_i64(pair, aligned, dc->cring, MO_LEUQ);
    tcg_gen_shli_i32(shift, address, 3);
    tcg_gen_andi_i32(shift, shift, 63);
    tcg_gen_extu_i32_i64(shift64, shift);
    tcg_gen_rotr_i64(pair, pair, shift64);
    return pair;
}

static void gen_hifi_st(DisasContext *dc, TCGv_i32 value, TCGv_i32 address, MemOp mop) {
    TCGv_i32 aligned = tcg_temp_new_i32();

    tcg_gen_andi_i32(aligned, address, -memop_size(mop));
    tcg_gen_qemu_st_i32(value, aligned, dc->cring, mop);
}

static void gen_hifi_get_code_bit(DisasContext *dc, TCGv_i32 table_address, TCGv_i32 last_code) {
    TCGv_i32 aligned = tcg_temp_new_i32();
    TCGv_i32 half = tcg_temp_new_i32();

    tcg_gen_andi_i32(aligned, table_address, ~1);
    tcg_gen_qemu_ld_i32(half, aligned, dc->cring, MO_LEUW);
    gen_helper_hifi_get_code_bit(tcg_env, table_address, half, last_code);
}

static void gen_hifi_load_bit_word(DisasContext *dc, TCGv_i32 base, TCGv_i32 offset) {
    TCGLabel *skip = gen_new_label();
    TCGv_i32 is_needed = tcg_temp_new_i32();
    TCGv_i32 address = tcg_temp_new_i32();

    gen_hifi_ld_ur(is_needed, HIFI_WORD_NEEDED);
    tcg_gen_brcondi_i32(TCG_COND_EQ, is_needed, 0, skip);
    tcg_gen_add_i32(address, base, offset);
    tcg_gen_st_i32(gen_hifi_ld_word(dc, address), tcg_env, offsetof(CPUXtensaState, uregs[HIFI_BIT_WORD]));
    gen_set_label(skip);
}

static void gen_hifi_walk_tree(DisasContext *dc, TCGv_i32 pointer) {
    TCGv_i32 address = tcg_temp_new_i32();
    TCGv_i32 node;

    tcg_gen_ld_i32(address, tcg_env, offsetof(CPUXtensaState, hifi_tree_offset));
    tcg_gen_add_i32(address, address, pointer);
    node = gen_hifi_ld_word(dc, address);
    tcg_gen_ext16u_i32(node, node);
    tcg_gen_mov_i32(pointer, address);
    gen_helper_hifi_walk_tree(tcg_env, node);
}

static void gen_hifi_get_symbol(TCGv_i32 out) {
    TCGv_i32 offset = tcg_temp_new_i32();

    tcg_gen_ld_i32(offset, tcg_env, offsetof(CPUXtensaState, hifi_symbol_offset));
    gen_hifi_ld_ur(out, HIFI_CODE);
    tcg_gen_add_i32(out, out, offset);
}

static bool translate_hifi_cust0(DisasContext *dc, uint32_t insn) {
    uint32_t operation = extract32(insn, 20, 4);
    uint32_t r = extract32(insn, 12, 4);
    uint32_t s = extract32(insn, 8, 4);
    uint32_t t = extract32(insn, 4, 4);
    bool has_two_operands = operation == HIFI_CUST0_GET_CODE_BIT || operation == HIFI_CUST0_LOAD_BIT_WORD;

    if (operation < HIFI_CUST0_GET_CODE_BIT || operation > HIFI_CUST0_BIT_STATE ||
        (operation == HIFI_CUST0_GET_CODE_BIT && r != 0) ||
        (operation == HIFI_CUST0_SHIFT_ACC && (t & 1)) ||
        (operation == HIFI_CUST0_BIT_STATE && r > 1)) {
        return false;
    }
    if (!gen_window_check(dc, has_two_operands ? BIT(s) | BIT(t) : BIT(s)))
        return true;

    switch (operation) {
    case HIFI_CUST0_GET_CODE_BIT:
        gen_hifi_get_code_bit(dc, cpu_R[s], cpu_R[t]);
        break;
    case HIFI_CUST0_LOAD_BIT_WORD:
        gen_hifi_load_bit_word(dc, cpu_R[s], cpu_R[t]);
        break;
    case HIFI_CUST0_GET_BIT:
        dc->written_registers |= BIT(s);
        gen_helper_hifi_get_bit(cpu_R[s], tcg_env);
        break;
    case HIFI_CUST0_WALK_TREE:
        gen_hifi_walk_tree(dc, cpu_R[s]);
        break;
    case HIFI_CUST0_BIT_STATE:
        if (r == 0) {
            dc->written_registers |= BIT(s);
            gen_hifi_get_symbol(cpu_R[s]);
        } else {
            tcg_gen_st_i32(tcg_constant_i32(0), tcg_env, offsetof(CPUXtensaState, hifi_tree_offset));
        }
        break;
    default:
        gen_helper_hifi_shift(tcg_env, tcg_constant_i32(insn), cpu_R[s]);
        break;
    }
    return true;
}

static bool hifi_is_cust1_legal(uint32_t operation, uint32_t r, uint32_t s, uint32_t t) {
    switch (operation) {
    case HIFI_CUST1_ARITHMETIC:
        return r == 0 && s == 0 && t <= HIFI_ARITHMETIC_SATURATE_ACC;
    case HIFI_CUST1_TRANSFER:
        return (r == 0 && t <= HIFI_TRANSFER_MAX) || (r == 1 && t == HIFI_TRANSFER_MAX);
    case HIFI_CUST1_LOAD_ACC:
        return !(t & 3);
    case HIFI_CUST1_ADD:
        return r < HIFI_ADD_OPERATIONS && !(s & 3) && t == 0;
    }
    return true;
}

static void gen_hifi_transfer(uint32_t operation, TCGv_i32 ar, bool is_signed_max) {
    switch (operation) {
    case HIFI_TRANSFER_ACC_TO_AR:
        gen_helper_hifi_get_acc(ar, tcg_env);
        break;
    case HIFI_TRANSFER_AR_TO_ACC:
        gen_helper_hifi_set_acc(tcg_env, ar);
        break;
    case HIFI_TRANSFER_MAX:
        gen_helper_hifi_max(ar, tcg_env, ar, tcg_constant_i32(is_signed_max));
        break;
    }
}

static void gen_hifi_store(DisasContext *dc, uint32_t operation, uint32_t t, TCGv_i32 address) {
    TCGv_i32 value = tcg_temp_new_i32();

    switch (operation) {
    case HIFI_CUST1_STORE_HALF_UPDATE:
    case HIFI_CUST1_STORE_HALF:
        gen_hifi_ld_ur(value, t & 7);
        gen_hifi_st(dc, value, address, MO_LEUW);
        break;
    case HIFI_CUST1_STORE_WORD_UPDATE:
    case HIFI_CUST1_STORE_WORD:
        gen_helper_hifi_get_store_word(value, tcg_env, tcg_constant_i32(t));
        gen_hifi_st(dc, value, address, MO_LEUL);
        break;
    case HIFI_CUST1_STORE_PAIR_UPDATE:
    case HIFI_CUST1_STORE_PAIR: {
        uint32_t low = t & 4 ? HIFI_D0_L : (t & 3) * 2;
        TCGv_i32 high_value = tcg_temp_new_i32();
        TCGv_i32 aligned = tcg_temp_new_i32();
        TCGv_i64 pair = tcg_temp_new_i64();

        gen_hifi_ld_ur(value, low);
        gen_hifi_ld_ur(high_value, low + 1);
        tcg_gen_concat_i32_i64(pair, value, high_value);
        tcg_gen_andi_i32(aligned, address, ~7);
        tcg_gen_qemu_st_i64(pair, aligned, dc->cring, MO_LEUQ);
        break;
    }
    case HIFI_CUST1_STORE_ACC_HALF:
        gen_helper_hifi_get_acc(value, tcg_env);
        tcg_gen_shri_i32(value, value, 16);
        gen_hifi_st(dc, value, address, MO_LEUW);
        break;
    case HIFI_CUST1_STORE_ACC_WORD:
        gen_helper_hifi_get_store_acc_word(value, tcg_env);
        gen_hifi_st(dc, value, address, MO_LEUL);
        break;
    }
}

static bool hifi_has_pointer_update(uint32_t operation, uint32_t t) {
    switch (operation) {
    case HIFI_CUST1_STORE_HALF:
    case HIFI_CUST1_STORE_WORD:
    case HIFI_CUST1_STORE_PAIR:
        return false;
    case HIFI_CUST1_STORE_HALF_UPDATE:
    case HIFI_CUST1_STORE_WORD_UPDATE:
    case HIFI_CUST1_STORE_PAIR_UPDATE:
    case HIFI_CUST1_STORE_ACC_HALF:
    case HIFI_CUST1_STORE_ACC_WORD:
        return true;
    }
    return t & 4;
}

/* An access either uses the pointer and moves it afterwards, or adds the offset to the address only. */
static void gen_hifi_access(DisasContext *dc, uint32_t insn) {
    uint32_t operation = extract32(insn, 20, 4);
    uint32_t t = extract32(insn, 4, 4);
    TCGv_i32 pointer = cpu_R[extract32(insn, 8, 4)];
    int offset = sextract32(insn, 12, 4) * 4 + (t & 8 ? 2 : 0);
    bool has_update = hifi_has_pointer_update(operation, t);
    TCGv_i32 address = tcg_temp_new_i32();

    tcg_gen_addi_i32(address, pointer, has_update ? 0 : offset);
    if (operation >= HIFI_CUST1_STORE_HALF_UPDATE) {
        gen_hifi_store(dc, operation, t, address);
    } else if (operation == HIFI_CUST1_LOAD_ACC) {
        gen_helper_hifi_load_acc(tcg_env, gen_hifi_ld_pair(dc, address));
    } else {
        uint32_t low = (operation - HIFI_CUST1_LOAD_D0) * 2;

        gen_helper_hifi_load(tcg_env, tcg_constant_i32(low), tcg_constant_i32(t & 3), gen_hifi_ld_pair(dc, address));
    }
    if (has_update)
        tcg_gen_addi_i32(pointer, pointer, offset);
}

static bool translate_hifi_cust1(DisasContext *dc, uint32_t insn) {
    uint32_t operation = extract32(insn, 20, 4);
    uint32_t r = extract32(insn, 12, 4);
    uint32_t s = extract32(insn, 8, 4);
    uint32_t t = extract32(insn, 4, 4);

    if (!hifi_is_cust1_legal(operation, r, s, t))
        return false;
    if (operation != HIFI_CUST1_ADD && !gen_window_check(dc, BIT(s)))
        return true;

    switch (operation) {
    case HIFI_CUST1_ARITHMETIC:
        gen_helper_hifi_arithmetic(tcg_env, tcg_constant_i32(t));
        break;
    case HIFI_CUST1_TRANSFER:
        dc->written_registers |= BIT(s);
        gen_hifi_transfer(t, cpu_R[s], r == 1);
        break;
    case HIFI_CUST1_ADD:
        gen_helper_hifi_add(tcg_env, tcg_constant_i32(r), tcg_constant_i32(extract32(s, 3, 1)));
        break;
    default:
        gen_hifi_access(dc, insn);
        break;
    }
    return true;
}

/*
 * An LSCI multiplication with bits 7:5 of its immediate and bit 0 of t set drops the loaded value. Measured on a T1050:
 * it takes as long as the access to the address in s.
 */
static bool hifi_mac_uses_load(uint32_t insn) {
    return extract32(insn, 21, 3) != 7 || !extract32(insn, 4, 1);
}

static void gen_hifi_mac(DisasContext *dc, uint32_t insn) {
    uint32_t step = extract32(insn, 5, 3);
    TCGv_i32 pointer = cpu_R[extract32(insn, 8, 4)];

    if (!hifi_mac_uses_load(insn)) {
        gen_hifi_ld_word(dc, pointer);
        gen_helper_hifi_mac(tcg_env, tcg_constant_i32(insn));
        return;
    }
    gen_helper_hifi_mac_load(tcg_env, tcg_constant_i32(insn), gen_hifi_ld_pair(dc, pointer));
    tcg_gen_addi_i32(pointer, pointer, step < ARRAY_SIZE(hifi_mac_pointer_steps) ? hifi_mac_pointer_steps[step] : 256);
}

static bool translate_hifi_lsci(DisasContext *dc, uint32_t insn) {
    uint32_t operation = extract32(insn, 12, 4);
    uint32_t s = extract32(insn, 8, 4);
    uint32_t t = extract32(insn, 4, 4);
    TCGv_i32 address, value;

    if (operation > HIFI_LSCI_MAC_LAST && operation != HIFI_LSCI_UNPACK && operation != HIFI_LSCI_PACK)
        return false;
    if (!gen_window_check(dc, operation > HIFI_LSCI_MAC_LAST ? BIT(s) | BIT(t) : BIT(s)))
        return true;
    if (operation <= HIFI_LSCI_MAC_LAST) {
        gen_hifi_mac(dc, insn);
        return true;
    }

    address = tcg_temp_new_i32();
    tcg_gen_addi_i32(address, cpu_R[s], extract32(insn, 18, 4));
    if (operation == HIFI_LSCI_UNPACK) {
        dc->written_registers |= BIT(t);
        gen_helper_hifi_unpack(cpu_R[t], tcg_env, tcg_constant_i32(HIFI_D0_L + extract32(insn, 22, 2)),
                               gen_hifi_ld_word(dc, address));
    } else {
        value = tcg_temp_new_i32();
        gen_helper_hifi_pack(value, tcg_env, tcg_constant_i32(HIFI_C0_L + extract32(insn, 22, 2)), cpu_R[t]);
        gen_hifi_st(dc, value, address, MO_LEUW);
    }
    return true;
}

static bool translate_hifi_user_register(DisasContext *dc, uint32_t insn) {
    bool is_read = (insn & QRST_OPCODE_MASK) == QRST_RUR;
    uint32_t number = is_read ? extract32(insn, 4, 8) : extract32(insn, 8, 8);
    uint32_t ar = is_read ? extract32(insn, 12, 4) : extract32(insn, 4, 4);
    TCGv_i32 value;

    if (!gen_window_check(dc, BIT(ar)))
        return true;
    if (number >= HIFI_USER_REGISTERS || hifi_user_register_bits[number] == 0)
        return false;
    if (is_read) {
        dc->written_registers |= BIT(ar);
        gen_hifi_ld_ur(cpu_R[ar], number);
        return true;
    }
    value = tcg_temp_new_i32();
    tcg_gen_extract_i32(value, cpu_R[ar], 0, hifi_user_register_bits[number]);
    tcg_gen_st_i32(value, tcg_env, offsetof(CPUXtensaState, uregs[number]));
    return true;
}

#ifndef CONFIG_USER_ONLY
/* Measured on a T1050 with its code in the instruction cache, beyond the first cycle of an instruction */
#define T1050_HIFI_ARITHMETIC_CYCLES 1
#define T1050_JUMP_CYCLES 3
/* Code from uncached memory, averaged over the instructions of a fetch */
#define T1050_UNCACHED_FETCH_CYCLES 5

#define T1050_REGION_BYPASS 2

static bool t1050_is_uncached(const xtensa_tlb_entry *regions, uint32_t address) {
    return regions[address >> 29].attr == T1050_REGION_BYPASS;
}

static bool t1050_is_jump(uint32_t insn) {
    switch (extract32(insn, 0, 4)) {
    case 0:
        /* ret, retw, jx, callx, rfe */
        return !(insn & 0xFFF000) ? extract32(insn, 7, 1) : (insn & 0xFFF000) == 0x003000;
    case 5:
        return true;
    case 6:
        return extract32(insn, 4, 2) == 0;
    case 13:
        return (insn & 0xF0EF) == 0xF00D;
    }
    return false;
}

static bool t1050_is_hifi_load(uint32_t insn) {
    uint32_t operation = extract32(insn, 20, 4);

    if (extract32(insn, 16, 4) == HIFI_CUST0_OP1) {
        return operation == HIFI_CUST0_GET_CODE_BIT || operation == HIFI_CUST0_LOAD_BIT_WORD ||
            operation == HIFI_CUST0_WALK_TREE;
    }
    return operation == HIFI_CUST1_LOAD_ACC ||
        (operation >= HIFI_CUST1_LOAD_D0 && operation <= HIFI_CUST1_LOAD_C1);
}

/* Whether the instruction loads from memory at the address register in its field s */
static bool t1050_is_load(uint32_t insn) {
    uint32_t op1 = extract32(insn, 16, 4);
    uint32_t r = extract32(insn, 12, 4);

    switch (extract32(insn, 0, 4)) {
    case 0:
        if (op1 == HIFI_CUST0_OP1 || op1 == HIFI_CUST1_OP1)
            return t1050_is_hifi_load(insn);
        return (insn & QRST_OPCODE_MASK) == QRST_L32E;
    case 2:
        /* l8ui, l16ui, l32i, l16si */
        return r <= 2 || r == 9;
    case HIFI_LSCI_OP0:
        return r != HIFI_LSCI_PACK;
    case 8:
        return true;
    }
    return false;
}

static bool t1050_is_slow_hifi(uint32_t insn) {
    uint32_t operation = extract32(insn, 20, 4);

    if (extract32(insn, 0, 4) != 0)
        return false;
    switch (extract32(insn, 16, 4)) {
    case HIFI_CUST0_OP1:
        return operation >= HIFI_CUST0_SHIFT_D0_TO_C0 && operation <= HIFI_CUST0_SHIFT_ACC;
    case HIFI_CUST1_OP1:
        return operation == HIFI_CUST1_ADD;
    }
    return false;
}

/*
 * The costs are fixed when the instruction is translated, so that they take no time later. A load counts as one from
 * the kind of memory that its base register points to now; a register that the TB itself sets counts as a pointer to
 * cached memory. The callbacks of device registers replace this cost by theirs.
 */
static void t1050_count_cycles(CPUXtensaState *env, DisasContext *dc, uint32_t insn) {
    const XtensaCPU *cpu = env_archcpu(env);
    uint32_t base = extract32(insn, 8, 4);
    uint32_t cycles = 0;

    if (t1050_is_uncached(env->itlb[0], dc->pc))
        cycles += T1050_UNCACHED_FETCH_CYCLES;
    if (t1050_is_jump(insn)) {
        cycles += T1050_JUMP_CYCLES;
    } else if (t1050_is_slow_hifi(insn)) {
        cycles += T1050_HIFI_ARITHMETIC_CYCLES;
    } else if (cpu->device_ops && t1050_is_load(insn) && !(dc->written_registers & BIT(base)) &&
               t1050_is_uncached(env->dtlb[0], env->regs[base])) {
        cycles += cpu->device_ops->uncached_load_cycles;
        tcg_set_insn_start_param(dc->base.insn_start, XTENSA_INSN_START_ACCESS_CYCLES,
                                 cpu->device_ops->uncached_load_cycles);
    }
    translator_count_cycles(&dc->base, cycles, false);
}
#endif

static bool translate_hifi_insn(DisasContext *dc, uint32_t insn) {
    if (extract32(insn, 0, 4) == HIFI_LSCI_OP0)
        return translate_hifi_lsci(dc, insn);
    switch (extract32(insn, 16, 4)) {
    case HIFI_CUST0_OP1:
        return translate_hifi_cust0(dc, insn);
    case HIFI_CUST1_OP1:
        return translate_hifi_cust1(dc, insn);
    }
    return translate_hifi_user_register(dc, insn);
}

bool xtensa_t1050_translate_insn(CPUXtensaState *env, DisasContext *dc, uint32_t code) {
#ifndef CONFIG_USER_ONLY
    t1050_count_cycles(env, dc, code);
#endif
    if (!hifi_has_insn(code))
        return false;

    dc->op_flags = 0;
    if (!translate_hifi_insn(dc, code)) {
        gen_exception_cause(dc, ILLEGAL_INSTRUCTION_CAUSE);
        return true;
    }
    if (dc->base.is_jmp == DISAS_NEXT)
        gen_check_loop_end(dc, 0);
    dc->pc = dc->base.pc_next;
    return true;
}

static void translate_t1050_retw(DisasContext *dc, const OpcodeArg arg[], const uint32_t par[]) {
    gen_helper_t1050_test_underflow_retw(tcg_env, tcg_constant_i32(dc->pc));
    translate_retw(dc, arg, par);
}

/* SAR has six bits here; the ISA leaves the result of sll and sra with a SAR above 32 undefined. */
static void translate_t1050_sll(DisasContext *dc, const OpcodeArg arg[], const uint32_t par[]) {
    if (dc->sar_m32_5bit) {
        tcg_gen_shl_i32(arg[0].out, arg[1].in, dc->sar_m32);
    } else {
        TCGv_i64 value = tcg_temp_new_i64();
        TCGv_i64 amount = tcg_temp_new_i64();

        tcg_gen_extu_i32_i64(value, arg[1].in);
        tcg_gen_shli_i64(value, value, 32);
        tcg_gen_extu_i32_i64(amount, cpu_SR[SAR]);
        tcg_gen_shr_i64(value, value, amount);
        tcg_gen_extrl_i64_i32(arg[0].out, value);
    }
}

static void translate_t1050_sra(DisasContext *dc, const OpcodeArg arg[], const uint32_t par[]) {
    if (dc->sar_5bit) {
        tcg_gen_sar_i32(arg[0].out, arg[1].in, cpu_SR[SAR]);
    } else {
        TCGv_i64 value = tcg_temp_new_i64();
        TCGv_i64 amount = tcg_temp_new_i64();

        tcg_gen_ext_i32_i64(value, arg[1].in);
        tcg_gen_extu_i32_i64(amount, cpu_SR[SAR]);
        tcg_gen_shr_i64(value, value, amount);
        tcg_gen_extrl_i64_i32(arg[0].out, value);
    }
}

static void translate_t1050_rtlb0(DisasContext *dc, const OpcodeArg arg[], const uint32_t par[]) {
    tcg_gen_movi_i32(arg[0].out, 0);
}

static void translate_t1050_wsr_dbreakc(DisasContext *dc, const OpcodeArg arg[], const uint32_t par[]) {
#ifndef CONFIG_USER_ONLY
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_andi_i32(value, arg[0].in, T1050_DBREAKC_MASK);
    gen_helper_wsr_dbreakc(tcg_env, tcg_constant_i32(par[0] - DBREAKC), value);
#endif
}

static void translate_t1050_xsr_dbreakc(DisasContext *dc, const OpcodeArg arg[], const uint32_t par[]) {
    TCGv_i32 old = tcg_temp_new_i32();

    tcg_gen_mov_i32(old, cpu_SR[par[0]]);
    translate_t1050_wsr_dbreakc(dc, arg, par);
    tcg_gen_mov_i32(arg[0].out, old);
}

#define T1050_MASKED_SR(reg, number, mask, flags) \
    { \
        .name = "wsr." reg, \
        .translate = translate_wsr_mask, \
        .par = (const uint32_t[]){ number, 0, mask }, \
        .op_flags = XTENSA_OP_PRIVILEGED | (flags), \
    }, { \
        .name = "xsr." reg, \
        .translate = translate_xsr_mask, \
        .par = (const uint32_t[]){ number, 0, mask }, \
        .op_flags = XTENSA_OP_PRIVILEGED | (flags), \
    }

#define T1050_DBREAKC(reg, number) \
    { \
        .name = "wsr." reg, \
        .translate = translate_t1050_wsr_dbreakc, \
        .par = (const uint32_t[]){ number }, \
        .op_flags = XTENSA_OP_PRIVILEGED, \
    }, { \
        .name = "xsr." reg, \
        .translate = translate_t1050_xsr_dbreakc, \
        .par = (const uint32_t[]){ number }, \
        .op_flags = XTENSA_OP_PRIVILEGED, \
    }

static const XtensaOpcodeOps t1050_ops[] = {
    {
        /* The call has already checked the registers of the new window. */
        .name = "entry",
        .translate = translate_entry,
        .test_exceptions = test_exceptions_entry,
        .op_flags = XTENSA_OP_EXIT_TB_M1 | XTENSA_OP_SYNC_REGISTER_WINDOW,
    }, {
        .name = (const char * const[]) {
            "retw", "retw.n", NULL,
        },
        .translate = translate_t1050_retw,
        .test_exceptions = test_exceptions_retw,
        .op_flags = XTENSA_OP_NAME_ARRAY,
    }, {
        /* The program may have changed the instructions that follow. */
        .name = "isync",
        .translate = translate_nop,
        .op_flags = XTENSA_OP_EXIT_TB_0,
    }, {
        .name = "sll",
        .translate = translate_t1050_sll,
    }, {
        .name = "sra",
        .translate = translate_t1050_sra,
    }, {
        .name = (const char * const[]) {
            "rdtlb0", "ritlb0", NULL,
        },
        .translate = translate_t1050_rtlb0,
        .op_flags = XTENSA_OP_PRIVILEGED | XTENSA_OP_NAME_ARRAY,
    },
    T1050_MASKED_SR("eps2", EPS2, T1050_PS_MASK, 0),
    T1050_MASKED_SR("eps3", EPS2 + 1, T1050_PS_MASK, 0),
    T1050_MASKED_SR("eps4", EPS2 + 2, T1050_PS_MASK, 0),
    T1050_MASKED_SR("exccause", EXCCAUSE, T1050_EXCCAUSE_MASK, 0),
    T1050_MASKED_SR("intenable", INTENABLE, T1050_INTENABLE_MASK, XTENSA_OP_EXIT_TB_0 | XTENSA_OP_CHECK_INTERRUPTS),
    T1050_MASKED_SR("ps", PS, T1050_PS_MASK, XTENSA_OP_EXIT_TB_M1 | XTENSA_OP_CHECK_INTERRUPTS),
    T1050_DBREAKC("dbreakc0", DBREAKC),
    T1050_DBREAKC("dbreakc1", DBREAKC + 1),
};

const XtensaOpcodeTranslators xtensa_t1050_opcodes = {
    .num_opcodes = ARRAY_SIZE(t1050_ops),
    .opcode = t1050_ops,
};
