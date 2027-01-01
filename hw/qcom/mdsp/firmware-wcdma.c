/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/qcom/stmr.h"
#include "qemu/timer.h"

#include "firmware-wcdma.h"

#define WCDMA_COMMAND_DELAY_NS (20 * SCALE_US)
#define WCDMA_SEARCH_DELAY_NS (10 * SCALE_MS)

/* Shared memory of the module, offsets in the window of the DSP. */
#define WCDMA_CELL_AGC_REF_COUNT 0x000CEC
#define WCDMA_CELL_RX_AGC_0 0x000CEE
#define WCDMA_CELL_READY 0x001F86
#define WCDMA_CELL_IS_ACTIVE 0x002020
#define WCDMA_CELL_HPQ_TASK 0x2015BC
#define WCDMA_CELL_LPQ_TASK 0x201662
#define WCDMA_CELL_HPQ_RESULT 0x201802
#define WCDMA_CELL_LPQ_RESULT 0x201984
#define WCDMA_CELL_COMMAND 0x201D5E
#define WCDMA_CELL_PARAMETERS 0x201D60
#define WCDMA_CELL_LPQ_DONE 0x201E90
#define WCDMA_CELL_RX_AGC_1 0x201EEE
#define WCDMA_CELL_VERSION 0x2026E6

#define WCDMA_VERSION 0x0509
/* The bottom of the scale: -106 dBm in steps of 1/12 dB. */
#define WCDMA_RX_AGC_MIN (-512)
#define WCDMA_LIST_RESULT_WORDS 12

enum WcdmaCommand {
    WCDMA_CMD_SEARCH_STEP_1 = 0x01,
    WCDMA_CMD_SEARCH_STEP_2 = 0x02,
    WCDMA_CMD_SEARCH_STEP_3 = 0x03,
    WCDMA_CMD_SEARCH_LIST = 0x04,
    WCDMA_CMD_SEARCH_ABORT = 0x05,
    WCDMA_CMD_CONFIGURE_FINGERS = 0x08,
    WCDMA_CMD_SLEEP = 0x11,
    WCDMA_CMD_START_AGC = 0x12,
};

/* The parameter of a search command. */
enum WcdmaQueueId {
    WCDMA_QUEUE_LPQ = 1,
    WCDMA_QUEUE_HPQ = 2,
};

typedef struct WcdmaQueue WcdmaQueue;

/* A search queue: it holds one task at a time. */
struct WcdmaQueue {
    MdspWcdma *wcdma;
    QEMUTimer *timer;
    enum MdspIrq irq;
    uint32_t task;
    uint32_t result;
    int max_list_tasks;
    bool is_pending;
    bool is_list;
};

struct MdspWcdma {
    QcomMdsp *dsp;
    QEMUTimer *command_timer;
    bool is_active;
    bool is_command_pending;
    WcdmaQueue hpq;
    WcdmaQueue lpq;
};

/* A search step finds nothing, a list has a result without energy for every task. */
static void wcdma_write_search_result(WcdmaQueue *queue) {
    QcomMdsp *dsp = queue->wcdma->dsp;
    int results_count = queue->is_list ? mdsp_read16(dsp, queue->task) : 0;

    if (results_count > queue->max_list_tasks) {
        DEBUG_GUEST_ERROR(&dsp->dbg, "WCDMA search list with %d tasks\n", results_count);
        results_count = 0;
    }
    for (int i = 0; i < results_count * WCDMA_LIST_RESULT_WORDS; i++)
        mdsp_write16(dsp, queue->result + 2 + i * 2, 0);
    mdsp_write16(dsp, queue->result, results_count);
}

static void wcdma_finish_search(void *opaque) {
    WcdmaQueue *queue = opaque;
    MdspWcdma *wcdma = queue->wcdma;

    queue->is_pending = false;
    wcdma_write_search_result(queue);
    if (queue == &wcdma->lpq)
        mdsp_write16(wcdma->dsp, WCDMA_CELL_LPQ_DONE, 1);
    qemu_irq_pulse(wcdma->dsp->irqs[queue->irq]);
}

static void wcdma_schedule_search(WcdmaQueue *queue) {
    timer_mod_ns(queue->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + WCDMA_SEARCH_DELAY_NS);
}

static void wcdma_start_search(MdspWcdma *wcdma, uint16_t queue_id, bool is_list) {
    WcdmaQueue *queue;

    switch (queue_id) {
        case WCDMA_QUEUE_LPQ:
            queue = &wcdma->lpq;
            break;
        case WCDMA_QUEUE_HPQ:
            queue = &wcdma->hpq;
            break;
        default:
            DEBUG_UNIMP(&wcdma->dsp->dbg, "WCDMA search in the queue %04X\n", queue_id);
            return;
    }
    queue->is_pending = true;
    queue->is_list = is_list;
    wcdma_schedule_search(queue);
}

static void wcdma_abort_search(WcdmaQueue *queue) {
    queue->is_pending = false;
    timer_del(queue->timer);
}

static void wcdma_start_agc(MdspWcdma *wcdma) {
    QcomMdsp *dsp = wcdma->dsp;

    mdsp_write16(dsp, WCDMA_CELL_AGC_REF_COUNT, qcom_stmr_get_ref_count(dsp->stmr));
    mdsp_write16(dsp, WCDMA_CELL_RX_AGC_0, WCDMA_RX_AGC_MIN);
    mdsp_write16(dsp, WCDMA_CELL_RX_AGC_1, WCDMA_RX_AGC_MIN);
}

static void wcdma_execute_command(void *opaque) {
    MdspWcdma *wcdma = opaque;
    QcomMdsp *dsp = wcdma->dsp;
    uint16_t command = mdsp_read16(dsp, WCDMA_CELL_COMMAND);
    uint16_t parameter = mdsp_read16(dsp, WCDMA_CELL_PARAMETERS);

    wcdma->is_command_pending = false;
    DEBUG_LOG(&dsp->dbg, "WCDMA command %02X, parameter %04X\n", command, parameter);
    switch (command) {
        case WCDMA_CMD_SEARCH_STEP_1:
        case WCDMA_CMD_SEARCH_STEP_2:
        case WCDMA_CMD_SEARCH_STEP_3:
        case WCDMA_CMD_SEARCH_LIST:
            wcdma_start_search(wcdma, parameter, command == WCDMA_CMD_SEARCH_LIST);
            break;
        case WCDMA_CMD_SEARCH_ABORT:
            wcdma_abort_search(&wcdma->hpq);
            wcdma_abort_search(&wcdma->lpq);
            break;
        case WCDMA_CMD_CONFIGURE_FINGERS:
            break;
        case WCDMA_CMD_SLEEP:
            mdsp_write16(dsp, WCDMA_CELL_IS_ACTIVE, 0);
            break;
        case WCDMA_CMD_START_AGC:
            wcdma_start_agc(wcdma);
            break;
        default:
            DEBUG_UNIMP(&dsp->dbg, "WCDMA command %02X\n", command);
            break;
    }
    mdsp_write16(dsp, WCDMA_CELL_COMMAND, 0);
    qemu_irq_pulse(dsp->irqs[MDSP_IRQ_INT0]);
}

static void wcdma_schedule_command(MdspWcdma *wcdma) {
    timer_mod_ns(wcdma->command_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + WCDMA_COMMAND_DELAY_NS);
}

static void wcdma_init_queue(MdspWcdma *wcdma, WcdmaQueue *queue) {
    queue->wcdma = wcdma;
    queue->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, wcdma_finish_search, queue);
}

MdspWcdma *mdsp_wcdma_new(QcomMdsp *dsp) {
    MdspWcdma *wcdma = g_new0(MdspWcdma, 1);

    wcdma->dsp = dsp;
    wcdma->command_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, wcdma_execute_command, wcdma);
    wcdma->hpq = (WcdmaQueue) {
        .irq = MDSP_IRQ_INT2, .task = WCDMA_CELL_HPQ_TASK, .result = WCDMA_CELL_HPQ_RESULT, .max_list_tasks = 16,
    };
    wcdma->lpq = (WcdmaQueue) {
        .irq = MDSP_IRQ_INT1, .task = WCDMA_CELL_LPQ_TASK, .result = WCDMA_CELL_LPQ_RESULT, .max_list_tasks = 41,
    };
    wcdma_init_queue(wcdma, &wcdma->hpq);
    wcdma_init_queue(wcdma, &wcdma->lpq);
    return wcdma;
}

void mdsp_wcdma_free(MdspWcdma *wcdma) {
    timer_free(wcdma->command_timer);
    timer_free(wcdma->hpq.timer);
    timer_free(wcdma->lpq.timer);
    g_free(wcdma);
}

void mdsp_wcdma_start(MdspWcdma *wcdma) {
    wcdma->is_active = true;
    mdsp_write16(wcdma->dsp, WCDMA_CELL_VERSION, WCDMA_VERSION);
    mdsp_write16(wcdma->dsp, WCDMA_CELL_READY, 1);
}

void mdsp_wcdma_stop(MdspWcdma *wcdma) {
    timer_del(wcdma->command_timer);
    wcdma_abort_search(&wcdma->hpq);
    wcdma_abort_search(&wcdma->lpq);
    wcdma->is_active = false;
    wcdma->is_command_pending = false;
}

void mdsp_wcdma_pause(MdspWcdma *wcdma) {
    timer_del(wcdma->command_timer);
    timer_del(wcdma->hpq.timer);
    timer_del(wcdma->lpq.timer);
}

void mdsp_wcdma_resume(MdspWcdma *wcdma) {
    if (wcdma->is_command_pending)
        wcdma_schedule_command(wcdma);
    if (wcdma->hpq.is_pending)
        wcdma_schedule_search(&wcdma->hpq);
    if (wcdma->lpq.is_pending)
        wcdma_schedule_search(&wcdma->lpq);
}

void mdsp_wcdma_handle_command_interrupt(MdspWcdma *wcdma) {
    if (!wcdma->is_active) {
        DEBUG_UNIMP(&wcdma->dsp->dbg, "WCDMA command without the WCDMA module\n");
        return;
    }
    wcdma->is_command_pending = true;
    wcdma_schedule_command(wcdma);
}
