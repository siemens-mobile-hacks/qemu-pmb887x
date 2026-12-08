/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TCG_WASM_H
#define TCG_WASM_H

/*
 * WasmContext is a data shared among QEMU and wasm modules.
 */
struct WasmContext {
    /*
     * Pointer to the TB to be executed.
     */
    void *tb_ptr;

    /*
     * Pointer to the tci_tb_ptr variable.
     */
    void *tci_tb_ptr;

    /*
     * Buffer to store 128bit return value on call.
     */
    void *buf128;

    /*
     * Pointer to the CPUArchState struct.
     */
    CPUArchState *env;

    /*
     * Pointer to a stack array.
     */
    uint64_t *stack;

    /*
     * Flag indicating whether the TB starts from its beginning(1) or resumes
     * from unwind_save when Asyncify rewinds it(0).
     */
    uint32_t do_init;

    /*
     * The registers and the block index of the TB that Asyncify unwinds,
     * restored when it is rewound.
     */
    uint64_t unwind_save[TCG_TARGET_NB_REGS + 1];

    /*
     * Index of this thread in the per-thread arrays of a TB header.
     */
    uint32_t thread_idx;

    /*
     * Whether this call runs inside a TB of an outer tcg_qemu_tb_exec().
     */
    bool nested;
};

/* Instantiated Wasm function of a TB */
typedef uintptr_t (*wasm_tb_func)(struct WasmContext *);

/* Wasm value type of a pointer */
#define PTR_TYPE 0x7e

/* Function index of the Asyncify status check, imported before the helpers */
#define CHECK_UNWINDING_IDX 0

/* Function index of the first helper */
#define WASM_HELPER_IDX_START 1

/* Width of the function index of a helper call, patched by the batch */
#define WASM_CALL_FIXUP_SIZE 5

static inline void write_fixed_leb128(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < WASM_CALL_FIXUP_SIZE - 1; i++) {
        p[i] = 0x80 | ((v >> (i * 7)) & 0x7f);
    }
    p[WASM_CALL_FIXUP_SIZE - 1] = v >> ((WASM_CALL_FIXUP_SIZE - 1) * 7);
}

/* Size of the fixed-size header constant of a directly linked goto_tb */
#define WASM_JMP_HEADER_SIZE 10

static inline void write_fixed_sleb128_64(uint8_t *p, int64_t v)
{
    for (int i = 0; i < WASM_JMP_HEADER_SIZE - 1; i++) {
        p[i] = 0x80 | ((v >> (i * 7)) & 0x7f);
    }
    /* bits 63..69: the sign bit, extended */
    p[WASM_JMP_HEADER_SIZE - 1] = (v >> 63) & 0x7f;
}

/*
 * A goto_tb site that a batch links directly: when the jump target slot
 * holds the header at header_ofs in the body, the TB tail-calls the function
 * at func_ofs.  Unlinked sites hold header 0, which no slot holds.
 */
struct WasmJmpFixup {
    uintptr_t *slot;
    uint32_t header_ofs;
    uint32_t func_ofs;
};

static inline uintptr_t call_wasm_tb(wasm_tb_func f, struct WasmContext *ctx)
{
    ctx->do_init = 1; /* a fresh entry (rewinding skips this) */
    return f(ctx);
}

/*
 * WasmInstanceInfo holds the relationship between TB and Wasm instance.
 */
struct WasmInstanceInfo {
    void *tb_ptr;
    wasm_tb_func tb_func;
};

/*
 * A TB of the Wasm backend starts from a header which contains pointers for
 * each data stored in the following region in the TB.
 */
struct WasmTBHeader {
    /*
     * Pointer to the region containing TCI instructions.
     */
    void *tci_ptr;

    /*
     * Body of the Wasm function of the TB: local declarations and code.
     */
    void *body_ptr;
    int body_size;

    /*
     * Offsets in the body of the WASM_CALL_FIXUP_SIZE-byte function indices
     * of the helper calls, each holding WASM_HELPER_IDX_START plus the index
     * of the helper in import_ptr.
     */
    void *call_fixup_ptr;
    int call_fixup_num;

    /*
     * The goto_tb sites, one per TranslationBlock.jmp_target_addr, with
     * offsets in the body.
     */
    struct WasmJmpFixup jmp_fixups[2];
    int jmp_fixup_num;

    /*
     * Wasm function types of the helpers, in the order of import_ptr.
     */
    void *type_ptr;

    /*
     * Function table indices of the helpers.
     */
    intptr_t *import_ptr;
    int import_num;

    /*
     * Counter holds how many times the TB is executed before the instantiation
     * for each thread.
     */
    int32_t *counter_ptr;

    /*
     * Pointer to the instance information on each thread.
     */
    struct WasmInstanceInfo **info_ptr;
};

static inline void *get_tci_ptr(void *tb_ptr)
{
    return ((struct WasmTBHeader *)tb_ptr)->tci_ptr;
}

static inline int32_t get_counter(void *tb_ptr, int idx)
{
    return ((struct WasmTBHeader *)tb_ptr)->counter_ptr[idx];
}

static inline void set_counter(void *tb_ptr, int idx, int v)
{
    ((struct WasmTBHeader *)tb_ptr)->counter_ptr[idx] = v;
}

static inline struct WasmInstanceInfo *get_info(void *tb_ptr, int idx)
{
    return ((struct WasmTBHeader *)tb_ptr)->info_ptr[idx];
}

static inline void set_info(void *tb_ptr, int idx,
                            struct WasmInstanceInfo *info)
{
    ((struct WasmTBHeader *)tb_ptr)->info_ptr[idx] = info;
}

#endif
