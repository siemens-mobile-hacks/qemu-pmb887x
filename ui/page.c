/*
 * The core of -display page: what a transport of the page protocol needs
 * from QEMU, whatever carries the bytes.
 *  - the console, copied into an XRGB8888 staging buffer and polled at an
 *    adaptive rate,
 *  - key edges, queued in a ring and handed to the guest under the BQL, by
 *    a bottom half or by a virtual-clock timer that spaces them in guest
 *    time,
 *  - a quit request,
 *  - the accessory plugged into the board's connector, set by a bottom half.
 *
 * ui/page-ipc.c is the transport over a chardev, a byte stream.  It calls
 * from the main loop; the ring and the atomics are for a transport that
 * calls from a thread of its own.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"

#include <pixman.h>

#include "qemu/atomic.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "hw/misc/phone/accessory-connector.h"
#include "qapi/error.h"
#include "qom/object.h"
#include "system/runstate-action.h"
#include "system/runstate.h"
#include "ui/console.h"
#include "ui/input.h"
#include "ui/surface.h"
#include "page.h"

PageFb page_fb;

static void page_fb_resize(int width, int height)
{
    g_free(page_fb.data);
    page_fb.data = NULL;
    page_fb.width = width;
    page_fb.height = height;
    page_fb.stride = width * 4;
    page_fb.data = g_malloc0_n(width, height * 4);
    qatomic_set(&page_fb.dirty, 1);
}

static void page_fb_blit(DisplaySurface *surface, int x, int y, int w, int h)
{
    pixman_image_t *dst;

    if (!page_fb.data || !surface || !surface->image) {
        return;
    }
    if (x < 0 || y < 0 || w <= 0 || h <= 0 ||
        x + w > surface_width(surface) || y + h > surface_height(surface) ||
        surface_width(surface) != page_fb.width ||
        surface_height(surface) != page_fb.height) {
        return;
    }

    dst = pixman_image_create_bits(PIXMAN_x8r8g8b8, page_fb.width,
                                   page_fb.height,
                                   (uint32_t *)page_fb.data,
                                   page_fb.stride);
    if (!dst) {
        return;
    }

    pixman_image_composite(PIXMAN_OP_SRC, surface->image, NULL, dst,
                           x, y, 0, 0, x, y, w, h);
    pixman_image_unref(dst);

    page_fb.updates++;
    qatomic_set(&page_fb.dirty, 1);
}

void page_gfx_update(DisplayChangeListener *dcl, int x, int y, int w, int h)
{
    DisplaySurface *surface = qemu_console_surface(dcl->con);

    page_fb_blit(surface, x, y, w, h);
}

void page_gfx_switch(DisplayChangeListener *dcl,
                     struct DisplaySurface *new_surface)
{
    if (!new_surface) {
        return;
    }
    if (page_fb.width != surface_width(new_surface) ||
        page_fb.height != surface_height(new_surface)) {
        page_fb_resize(surface_width(new_surface), surface_height(new_surface));
    }
    page_fb_blit(new_surface, 0, 0, surface_width(new_surface),
                 surface_height(new_surface));
}

void page_refresh(DisplayChangeListener *dcl)
{
    int interval = page_refresh_poll(dcl, dcl->update_interval);

    if (interval != dcl->update_interval) {
        qemu_console_listener_set_refresh(dcl, interval);
    }
}

PageKeys page_keys;

static QEMUBH *key_bh;
static QEMUTimer *key_timer;

/*
 * A transport may push keys from a thread of its own, one that must not
 * wait for the BQL, and qemu_input_event_send_key_linux() needs the BQL.
 * So the pusher fills a lock-free ring, and the bottom half, or the timer
 * below, empties it.  Both hold the BQL, so the ring has one consumer at a
 * time whichever thread the timer fires on (the vCPU's with
 * vcpu-timers=on).
 */

/*
 * An edge with a spacing waits on a QEMU_CLOCK_VIRTUAL timer until that
 * much guest time has passed since the edge before it.  A UI types a
 * letter as taps a few tens of ms apart, and how fast the guest runs
 * against the UI's clock varies with the host.  If the UI timed the edges
 * and they were handed over as they came, a late one would shorten a hold
 * or a gap, and the firmware would miss it.  An edge that arrives late
 * still goes out at once; the ones after it keep their spacing from it.
 */
static void page_key_pump(void *opaque)
{
    bool handed = false;

    /* the input layer drops keys for a stopped guest, so they wait here */
    if (!runstate_is_running() && !runstate_check(RUN_STATE_SUSPENDED)) {
        return;
    }
    while (qatomic_load_acquire(&page_keys.tail) != page_keys.head) {
        unsigned int i = page_keys.head & (PAGE_KEY_RING_SIZE - 1);
        int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

        if (page_keys.ring[i].after >= 0 &&
            page_keys.last_at + page_keys.ring[i].after > now) {
            timer_mod(key_timer, page_keys.last_at + page_keys.ring[i].after);
            return;
        }
        qemu_input_event_send_key_linux(NULL, page_keys.ring[i].lnx,
                                        page_keys.ring[i].down);
        qatomic_set(&page_keys.last_at, now);
        qatomic_set(&page_keys.seq_handed, page_keys.ring[i].seq);
        qatomic_store_release(&page_keys.head, page_keys.head + 1);
        handed = true;
    }
    if (handed && page_keys.drained_bh) {
        qemu_bh_schedule(page_keys.drained_bh);
    }
}

static void page_key_bh(void *opaque)
{
    /* an edge waiting on the timer holds back the ones behind it */
    if (!timer_pending(key_timer)) {
        page_key_pump(NULL);
    }
}

static void page_vm_state_change(void *opaque, bool running, RunState state)
{
    int64_t now;

    if (!running) {
        return;
    }
    /*
     * A loadvm can take guest time back past the last edge.  Spaced from
     * there, the next edge, and a timer armed for it, would wait as long
     * as the clock went back, so the spacing starts again from now.
     */
    now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (page_keys.last_at > now) {
        qatomic_set(&page_keys.last_at, now);
        timer_del(key_timer);
    }
    qemu_bh_schedule(key_bh);
}

void page_key_push(uint32_t lnx, bool down, int64_t after, uint32_t seq)
{
    unsigned int tail, head;
    /*
     * A transport on a thread of its own can push a key before
     * page_core_init() has made the bottom half.  There is no guest to
     * take it yet, so it is dropped.
     */
    if (!page_machine_ready()) {
        return;
    }

    tail = qatomic_read(&page_keys.tail);
    head = qatomic_read(&page_keys.head);

    if (tail - head >= PAGE_KEY_RING_SIZE) {
        return;
    }
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].lnx = lnx;
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].down = down;
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].seq = seq;
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].after = after;
    /* release: the consumer must see the slot before it sees the new tail */
    qatomic_store_release(&page_keys.tail, tail + 1);

    qemu_bh_schedule(key_bh);
}

void page_quit(void)
{
    /* the host ends the run as QMP's quit does, -no-shutdown or not */
    shutdown_action = SHUTDOWN_ACTION_POWEROFF;
    qemu_system_shutdown_request(SHUTDOWN_CAUSE_HOST_QMP_QUIT);
}

/*
 * @opaque is the profile name, copied by page_accessory_plug().  The
 * connector itself unplugs the old accessory for a moment before it plugs
 * another, so setting the property is all it takes.
 */
static void page_accessory_bh(void *opaque)
{
    g_autofree char *name = opaque;
    Object *connector = object_resolve_path_type("", TYPE_ACCESSORY_CONNECTOR,
                                                 NULL);
    Error *err = NULL;

    if (!connector) {
        error_report("page: the board has no accessory connector");
        return;
    }
    if (!object_property_set_str(connector, "accessory", name, &err)) {
        error_report_err(err);
    }
}

void page_accessory_plug(const char *name)
{
    /* nothing to plug into before the machine exists */
    if (!page_machine_ready()) {
        return;
    }
    aio_bh_schedule_oneshot(qemu_get_aio_context(), page_accessory_bh,
                            g_strndup(name, PAGE_ACCESSORY_NAME_MAX - 1));
}

const PageFeatures *page_features;

void page_core_init(void)
{
    key_bh = qemu_bh_new(page_key_bh, NULL);
    key_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, page_key_pump, NULL);
    qemu_add_vm_change_state_handler(page_vm_state_change, NULL);
    /* release: pairs with the acquire in page_machine_ready() */
    qatomic_store_release(&page_keys.ready, 1);
}
