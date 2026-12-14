/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "qemu/queue.h"
#include "timeout.h"

typedef struct BTVirtTimeout BTVirtTimeout;

struct BTVirtTimeout {
    QLIST_ENTRY(BTVirtTimeout) entry;
    QEMUTimer timer;
    uint32_t id;
    uint32_t interval_ms;
    int64_t deadline_ms;
    timeout_func_t callback;
    timeout_destroy_func_t destroy;
    void *data;
    bool running;
    bool removed;
};

static QLIST_HEAD(BTVirtTimeoutList, BTVirtTimeout) timeouts = QLIST_HEAD_INITIALIZER(timeouts);
static uint32_t next_id;

static void btvirt_timeout_free(BTVirtTimeout *t) {
    QLIST_REMOVE(t, entry);
    timer_del(&t->timer);
    timer_deinit(&t->timer);
    if (t->destroy)
        t->destroy(t->data);
    g_free(t);
}

static void btvirt_timeout_expire(void *opaque) {
    BTVirtTimeout *t = opaque;
    t->running = true;
    bool repeat = t->callback(t->data);
    t->running = false;
    if (!repeat || t->removed) {
        btvirt_timeout_free(t);
        return;
    }
    t->deadline_ms += MAX(t->interval_ms, 1u);
    timer_mod(&t->timer, t->deadline_ms);
}

unsigned int timeout_add(unsigned int interval_ms, timeout_func_t callback, void *data, timeout_destroy_func_t destroy) {
    BTVirtTimeout *t = g_new0(BTVirtTimeout, 1);
    t->id = ++next_id;
    if (!t->id)
        t->id = ++next_id;
    t->interval_ms = interval_ms;
    t->callback = callback;
    t->data = data;
    t->destroy = destroy;
    t->deadline_ms = qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + interval_ms;
    QLIST_INSERT_HEAD(&timeouts, t, entry);
    timer_init_ms(&t->timer, QEMU_CLOCK_VIRTUAL, btvirt_timeout_expire, t);
    timer_mod(&t->timer, t->deadline_ms);
    return t->id;
}

void timeout_remove(unsigned int id) {
    BTVirtTimeout *t;
    QLIST_FOREACH(t, &timeouts, entry) {
        if (t->id != id)
            continue;
        if (t->running) {
            t->removed = true;
        } else {
            btvirt_timeout_free(t);
        }
        return;
    }
}
