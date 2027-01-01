/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <math.h>
#include "qemu/error-report.h"
#include "qemu/timer.h"
#include "cfi-flash.h"

#define CFI_OPERATION_PERMILLE                  1000
#define CFI_OPERATION_IDLE_SUSPENDS_MAX         16

typedef enum CFIFlashErasedWord CFIFlashErasedWord;

enum CFIFlashErasedWord {
    CFI_FLASH_ERASED_WORD_KEPT,
    CFI_FLASH_ERASED_WORD_PREPROGRAMMED,
    CFI_FLASH_ERASED_WORD_WEAK,
    CFI_FLASH_ERASED_WORD_DONE,
    CFI_FLASH_ERASED_WORD_COUNT,
};

void cfi_flash_violation(CFIFlashState *flash, const char *format, ...) {
    va_list args;
    va_start(args, format);
    g_autofree char *message = g_strdup_vprintf(format, args);
    va_end(args);

    DEBUG_GUEST_ERROR(&flash->dbg, "%s\n", message);
    if (flash->strict)
        error_report("%s: strict violation: %s", flash->name, message);
}

CFIFlashPart *cfi_flash_find_busy_part(CFIFlashState *flash) {
    for (uint32_t i = 0; i < flash->parts_n; i++) {
        if (flash->parts[i]->active)
            return flash->parts[i];
    }
    return NULL;
}

bool cfi_flash_has_unfinished_operation(const CFIFlashPart *p) {
    return p->active || p->program.is_suspended || p->erase.is_suspended;
}

static int64_t cfi_flash_random_ns(CFIFlashState *flash, int64_t min_ns, int64_t max_ns) {
    return min_ns + (max_ns - min_ns) * g_rand_double(flash->random);
}

static int64_t cfi_flash_duration_ns(CFIFlashState *flash, int64_t typical_ns) {
    return cfi_flash_random_ns(flash, typical_ns * flash->time_min / CFI_OPERATION_PERMILLE,
        typical_ns * flash->time_max / CFI_OPERATION_PERMILLE);
}

/* A buffer of a quarter of the size takes half of the time, as measured on Intel L18 and Spansion S29WS-N chips. */
int64_t cfi_flash_program_ns(CFIFlashState *flash, uint32_t words) {
    int64_t word_ns = (int64_t) flash->word_program_typical_us * SCALE_US;
    if (!flash->buffer_program_typical_us)
        return cfi_flash_duration_ns(flash, word_ns * words);

    double fill = (double) words / (flash->write_buffer_size / sizeof(uint16_t));
    int64_t buffer_ns = flash->buffer_program_typical_us * sqrt(fill) * SCALE_US;
    return cfi_flash_duration_ns(flash, words > 1 ? buffer_ns : MIN(buffer_ns, word_ns));
}

int64_t cfi_flash_erase_ns(CFIFlashState *flash, uint32_t blocks) {
    return cfi_flash_duration_ns(flash, (int64_t) blocks * flash->block_erase_typical_ms * SCALE_MS);
}

static bool cfi_operation_has_target(const CFIFlashOperation *op) {
    return op->words->len > 0 || op->blocks->len > 0;
}

/* A word belongs to a program when it lies in its write buffer. */
bool cfi_operation_contains(const CFIFlashPart *p, const CFIFlashOperation *op, uint32_t offset) {
    for (uint32_t i = 0; i < op->blocks->len; i++) {
        const CFIFlashBlock *blk = g_ptr_array_index(op->blocks, i);
        uint32_t start = p->offset + blk->offset;
        if (offset >= start && offset < start + blk->size)
            return true;
    }
    if (!op->words->len)
        return false;
    uint32_t page_size = MAX(p->flash->write_buffer_size, sizeof(uint32_t));
    uint32_t page = QEMU_ALIGN_DOWN(g_array_index(op->words, CFIFlashWord, 0).offset, page_size);
    return offset >= page && offset < page + page_size;
}

void cfi_operation_add_word(CFIFlashOperation *op, uint32_t offset, uint32_t value, uint32_t size) {
    CFIFlashWord word = { offset, value, size };
    g_array_append_val(op->words, word);
}

void cfi_operation_add_block(CFIFlashOperation *op, CFIFlashBlock *blk) {
    g_ptr_array_add(op->blocks, blk);
}

static void cfi_operation_clear(CFIFlashOperation *op) {
    g_array_set_size(op->words, 0);
    g_ptr_array_set_size(op->blocks, 0);
    op->is_suspended = false;
}

static void cfi_operation_commit(CFIFlashPart *p, CFIFlashOperation *op) {
    for (uint32_t i = 0; i < op->words->len; i++) {
        const CFIFlashWord *word = &g_array_index(op->words, CFIFlashWord, i);
        cfi_flash_array_program(p, word->offset, word->value, word->size);
    }
    for (uint32_t i = 0; i < op->blocks->len; i++) {
        CFIFlashBlock *blk = g_ptr_array_index(op->blocks, i);
        memset(p->storage + blk->offset, 0xFF, blk->size);
        blk->is_weak = false;
        cfi_flash_array_changed(p, blk->offset, blk->size);
    }
}

static uint16_t cfi_operation_interrupt_erase(CFIFlashState *flash, uint16_t value) {
    switch ((CFIFlashErasedWord) g_rand_int_range(flash->random, 0, CFI_FLASH_ERASED_WORD_COUNT)) {
        case CFI_FLASH_ERASED_WORD_PREPROGRAMMED:
            return 0;
        case CFI_FLASH_ERASED_WORD_WEAK:
            return value | g_rand_int(flash->random);
        case CFI_FLASH_ERASED_WORD_DONE:
            return UINT16_MAX;
        default:
            return value;
    }
}

static void cfi_operation_interrupt(CFIFlashPart *p, CFIFlashOperation *op) {
    CFIFlashState *flash = p->flash;

    for (uint32_t i = 0; i < op->words->len; i++) {
        const CFIFlashWord *word = &g_array_index(op->words, CFIFlashWord, i);
        cfi_flash_array_program(p, word->offset, word->value | g_rand_int(flash->random), word->size);
    }
    for (uint32_t i = 0; i < op->blocks->len; i++) {
        CFIFlashBlock *blk = g_ptr_array_index(op->blocks, i);
        for (uint32_t offset = blk->offset; offset < blk->offset + blk->size; offset += sizeof(uint16_t)) {
            uint8_t *data = p->storage + offset;
            stw_le_p(data, cfi_operation_interrupt_erase(flash, lduw_le_p(data)));
        }
        blk->is_weak = true;
        cfi_flash_array_changed(p, blk->offset, blk->size);
    }
}

static bool cfi_operation_has_bad_block(const CFIFlashPart *p, const CFIFlashOperation *op) {
    for (uint32_t i = 0; i < op->blocks->len; i++) {
        const CFIFlashBlock *blk = g_ptr_array_index(op->blocks, i);
        if (blk->is_bad)
            return true;
    }
    return cfi_operation_contains(p, op, p->flash->bad_block);
}

static bool cfi_operation_programs_weak_block(CFIFlashPart *p, const CFIFlashOperation *op) {
    return op->words->len && cfi_flash_part_find_block(p, g_array_index(op->words, CFIFlashWord, 0).offset)->is_weak;
}

static bool cfi_operation_is_nth(uint32_t count, uint32_t period) {
    return period && count % period == 0;
}

void cfi_flash_schedule_power_cut(CFIFlashState *flash) {
    if (flash->power_cut_operations)
        flash->next_power_cut += g_rand_int_range(flash->random, 1, flash->power_cut_operations + 1);
}

static CFIFlashOutcome cfi_operation_choose_outcome(CFIFlashPart *p, const CFIFlashOperation *op) {
    CFIFlashState *flash = p->flash;

    if (!cfi_operation_has_target(op))
        return CFI_FLASH_OUTCOME_DONE;

    bool is_erase = op == &p->erase;
    uint32_t count = is_erase ? ++flash->erase_count : ++flash->program_count;
    uint32_t total = flash->erase_count + flash->program_count;
    if (total == flash->hang_operation)
        return CFI_FLASH_OUTCOME_HANG;
    if (total == flash->next_power_cut) {
        cfi_flash_schedule_power_cut(flash);
        return CFI_FLASH_OUTCOME_POWER_CUT;
    }
    if (cfi_operation_is_nth(count, is_erase ? flash->fail_erase : flash->fail_program))
        return CFI_FLASH_OUTCOME_FAILED;
    if (is_erase ? cfi_operation_has_bad_block(p, op) : cfi_operation_programs_weak_block(p, op))
        return CFI_FLASH_OUTCOME_FAILED;
    return CFI_FLASH_OUTCOME_DONE;
}

static void cfi_operation_run(CFIFlashPart *p, CFIFlashOperation *op, int64_t setup_ns) {
    p->active = op;
    p->is_suspending = false;
    p->operation_end_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + setup_ns + op->remaining_ns;
    if (op->outcome != CFI_FLASH_OUTCOME_HANG)
        timer_mod(p->operation_timer, p->operation_end_ns);
}

void cfi_operation_start(CFIFlashPart *p, CFIFlashOperation *op, int64_t duration_ns) {
    op->remaining_ns = duration_ns;
    op->idle_suspends = 0;
    op->outcome = cfi_operation_choose_outcome(p, op);
    if (op->outcome == CFI_FLASH_OUTCOME_POWER_CUT)
        op->remaining_ns = cfi_flash_random_ns(p->flash, 0, duration_ns);
    cfi_operation_run(p, op, 0);
}

void cfi_operation_extend(CFIFlashPart *p, int64_t duration_ns) {
    CFIFlashOperation *op = p->active;

    op->remaining_ns += duration_ns;
    if (op->outcome == CFI_FLASH_OUTCOME_DONE && cfi_operation_has_bad_block(p, op))
        op->outcome = CFI_FLASH_OUTCOME_FAILED;
    cfi_operation_run(p, op, 0);
}

void cfi_operation_cancel(CFIFlashPart *p) {
    timer_del(p->operation_timer);
    cfi_operation_clear(p->active);
    p->active = NULL;
}

void cfi_operation_suspend(CFIFlashPart *p) {
    CFIFlashState *flash = p->flash;
    CFIFlashOperation *op = p->active;
    if (p->is_suspending || op->outcome == CFI_FLASH_OUTCOME_HANG)
        return;

    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t remaining_ns = p->operation_end_ns - now_ns;
    int64_t latency_ns = cfi_flash_random_ns(flash, flash->suspend_min_ns, flash->suspend_max_ns);
    if (remaining_ns <= latency_ns)
        return;

    if (remaining_ns < op->remaining_ns) {
        op->remaining_ns = remaining_ns;
        op->idle_suspends = 0;
    } else if (++op->idle_suspends == CFI_OPERATION_IDLE_SUSPENDS_MAX && flash->strict) {
        cfi_flash_violation(flash, "<%d> %u suspends in a row leave the operation no time to advance", p->n,
            op->idle_suspends);
    }
    p->is_suspending = true;
    timer_mod(p->operation_timer, now_ns + latency_ns);
}

void cfi_operation_resume(CFIFlashPart *p, CFIFlashOperation *op) {
    const CFIFlashCommandSet *cmdset = p->flash->cmdset;

    op->is_suspended = false;
    cfi_operation_run(p, op, op == &p->erase ? cmdset->erase_resume_ns : cmdset->program_resume_ns);
}

void cfi_flash_finish_operations(CFIFlashState *flash) {
    for (uint32_t i = 0; i < flash->parts_n; i++) {
        CFIFlashPart *p = flash->parts[i];
        timer_del(p->operation_timer);
        cfi_operation_commit(p, &p->program);
        cfi_operation_commit(p, &p->erase);
        cfi_operation_clear(&p->program);
        cfi_operation_clear(&p->erase);
        p->active = NULL;
        p->is_suspending = false;
    }
}

void cfi_flash_interrupt_operations(CFIFlashState *flash) {
    for (uint32_t i = 0; i < flash->parts_n; i++) {
        CFIFlashPart *p = flash->parts[i];
        cfi_operation_interrupt(p, &p->program);
        cfi_operation_interrupt(p, &p->erase);
        cfi_operation_clear(&p->program);
        cfi_operation_clear(&p->erase);
    }
}

static void cfi_operation_expire(void *opaque) {
    CFIFlashPart *p = opaque;
    CFIFlashState *flash = p->flash;
    CFIFlashOperation *op = p->active;

    if (p->is_suspending) {
        DEBUG_LOG(&flash->dbg, "<%d> operation suspended, %"PRId64" ns left\n", p->n, op->remaining_ns);
        p->active = NULL;
        p->is_suspending = false;
        op->is_suspended = true;
        flash->cmdset->operation_suspended(p, op);
        return;
    }
    if (op->outcome == CFI_FLASH_OUTCOME_POWER_CUT) {
        DEBUG_LOG(&flash->dbg, "<%d> power cut during an operation\n", p->n);
        cfi_flash_interrupt_operations(flash);
        cfi_flash_reset_chip(flash, true);
        return;
    }

    bool is_failed = op->outcome == CFI_FLASH_OUTCOME_FAILED;
    DEBUG_LOG(&flash->dbg, "<%d> operation %s\n", p->n, is_failed ? "failed" : "finished");
    if (is_failed) {
        cfi_operation_interrupt(p, op);
    } else {
        cfi_operation_commit(p, op);
    }
    cfi_operation_clear(op);
    p->active = NULL;
    flash->cmdset->operation_finished(p, op, is_failed);
}

/* Status reads belong to the operation address, any other read of the busy partition expects data. */
void cfi_flash_check_read(CFIFlashPart *p, uint32_t offset) {
    const CFIFlashOperation *active = p->active;
    if (active) {
        bool is_status_read = !p->read_array &&
            (!cfi_operation_has_target(active) || cfi_operation_contains(p, active, offset));
        if (!is_status_read)
            cfi_flash_violation(p->flash, "<%d> data read at %08X from a busy partition", p->n, offset);
        return;
    }
    if (!p->read_array)
        return;

    bool is_suspended_target = (
        (p->erase.is_suspended && cfi_operation_contains(p, &p->erase, offset)) ||
        (p->program.is_suspended && cfi_operation_contains(p, &p->program, offset))
    );
    if (is_suspended_target)
        cfi_flash_violation(p->flash, "<%d> data read at %08X from a suspended operation", p->n, offset);
}

static void cfi_operation_init(CFIFlashOperation *op) {
    op->words = g_array_new(false, false, sizeof(CFIFlashWord));
    op->blocks = g_ptr_array_new();
}

void cfi_flash_part_init_operations(CFIFlashPart *p) {
    cfi_operation_init(&p->program);
    cfi_operation_init(&p->erase);
    p->operation_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, cfi_operation_expire, p);
}
