/*
 * Emscripten coroutine backend
 *
 * Copyright (C) 2006  Anthony Liguori <anthony@codemonkey.ws>
 * Copyright (C) 2011  Kevin Wolf <kwolf@redhat.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.0 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

/*
 * QEMU coroutines are asymmetric: a coroutine only ever returns control to
 * the coroutine that entered it.  This backend relies on that to keep
 * Asyncify away from the caller's stack.  Entering a coroutine is a nested
 * call that runs it on its own C stack, right on top of the caller's wasm
 * frames.  A yield unwinds only the coroutine's own frames, back to that
 * call, and re-entering the coroutine rewinds them on top of whatever stack
 * enters it next.
 *
 * The caller's frames are never unwound, so they need no Asyncify support:
 * a vCPU thread can enter a coroutine from a device access made by
 * translated code, whose wasm functions are not instrumented.  Only the
 * functions that can be on a coroutine's stack are: those annotated
 * coroutine_fn or coroutine_mixed_fn (scripts/wasm-asyncify-list.py).
 */

#include "qemu/osdep.h"
#include "qemu/coroutine_int.h"
#include "qemu/coroutine-tls.h"
#include "qemu/units.h"

#include <emscripten.h>
#include <emscripten/fiber.h>
#include <emscripten/stack.h>

#define COROUTINE_ASYNCIFY_STACK_SIZE (256 * KiB)

typedef struct CoroutineWasm {
    Coroutine base;
    void *stack;
    size_t stack_size;

    void *asyncify_stack;
    asyncify_data_t asyncify;

    /* C stack pointer of a suspended coroutine */
    uintptr_t stack_ptr;
    bool suspended;

    /* how the coroutine last gave control back to its caller */
    CoroutineAction action;
} CoroutineWasm;

/* compiler-rt: sets the C stack pointer (the counterpart of stackRestore) */
void _emscripten_stack_restore(uintptr_t sp);

QEMU_DEFINE_STATIC_CO_TLS(Coroutine *, current);
QEMU_DEFINE_STATIC_CO_TLS(CoroutineWasm *, leader);

/*
 * Runs or rewinds a coroutine through coroutine_wasm_run() and stops the
 * unwind of a coroutine that yielded, before control returns to C.
 */
EM_JS(void, coroutine_wasm_call,
      (CoroutineWasm *co, asyncify_data_t *rewind), {
    if (rewind) {
        Module.coroutineRewinding = true;
        _asyncify_start_rewind(rewind);
    }
    _coroutine_wasm_run(co);
    if (Module.coroutineUnwinding) {
        Module.coroutineUnwinding = false;
        _asyncify_stop_unwind();
    }
});

/*
 * Starts the unwind of the running coroutine, or completes the rewind that
 * resumes it.  This import is in ASYNCIFY_IMPORTS.
 */
EM_JS(void, coroutine_wasm_unwind, (asyncify_data_t *data), {
    if (Module.coroutineRewinding) {
        Module.coroutineRewinding = false;
        _asyncify_stop_rewind();
        return;
    }
    Module.coroutineUnwinding = true;
    _asyncify_start_unwind(data);
});

void EMSCRIPTEN_KEEPALIVE coroutine_fn coroutine_wasm_run(CoroutineWasm *co);

void coroutine_fn coroutine_wasm_run(CoroutineWasm *co)
{
    co->base.entry(co->base.entry_arg);
    co->action = COROUTINE_TERMINATE;
}

static void coroutine_wasm_resume(CoroutineWasm *co)
{
    uintptr_t caller_base = emscripten_stack_get_base();
    uintptr_t caller_end = emscripten_stack_get_end();
    uintptr_t caller_sp = emscripten_stack_get_current();
    void *stack_top = co->stack + co->stack_size;
    asyncify_data_t *rewind = NULL;
    uintptr_t sp = (uintptr_t)stack_top;

    if (co->suspended) {
        rewind = &co->asyncify;
        sp = co->stack_ptr;
        co->suspended = false;
    }

    emscripten_stack_set_limits(stack_top, co->stack);
    _emscripten_stack_restore(sp);
    coroutine_wasm_call(co, rewind);
    _emscripten_stack_restore(caller_sp);
    emscripten_stack_set_limits((void *)caller_base, (void *)caller_end);
}

static void coroutine_fn coroutine_wasm_suspend(CoroutineWasm *co)
{
    co->stack_ptr = emscripten_stack_get_current();
    co->suspended = true;
    co->asyncify.stack_ptr = co->asyncify_stack;
    co->asyncify.stack_limit = co->asyncify_stack +
                               COROUTINE_ASYNCIFY_STACK_SIZE;
    coroutine_wasm_unwind(&co->asyncify);
}

Coroutine *qemu_coroutine_new(void)
{
    CoroutineWasm *co = g_new0(CoroutineWasm, 1);

    co->stack_size = COROUTINE_STACK_SIZE;
    co->stack = qemu_alloc_stack(&co->stack_size);
    co->asyncify_stack = g_malloc(COROUTINE_ASYNCIFY_STACK_SIZE);

    return &co->base;
}

void qemu_coroutine_delete(Coroutine *co_)
{
    CoroutineWasm *co = DO_UPCAST(CoroutineWasm, base, co_);

    qemu_free_stack(co->stack, co->stack_size);
    g_free(co->asyncify_stack);
    g_free(co);
}

CoroutineAction coroutine_mixed_fn qemu_coroutine_switch(Coroutine *from_,
                                                         Coroutine *to_,
                                                         CoroutineAction action)
{
    CoroutineWasm *from = DO_UPCAST(CoroutineWasm, base, from_);
    CoroutineWasm *to = DO_UPCAST(CoroutineWasm, base, to_);

    set_current(to_);
    if (action == COROUTINE_ENTER) {
        coroutine_wasm_resume(to);
        set_current(from_);
        return to->action;
    }

    /* A yield: @from is the running coroutine and @to entered it. */
    from->action = action;
    coroutine_wasm_suspend(from);
    return COROUTINE_ENTER;
}

Coroutine *qemu_coroutine_self(void)
{
    Coroutine *self = get_current();

    if (!self) {
        CoroutineWasm *leaderp = get_leader();

        if (!leaderp) {
            leaderp = g_new0(CoroutineWasm, 1);
            set_leader(leaderp);
        }
        self = &leaderp->base;
        set_current(self);
    }
    return self;
}

bool qemu_in_coroutine(void)
{
    Coroutine *self = get_current();

    return self && self->caller;
}
