/*
 * QEMU wasm display/input backend (for emscripten builds).
 *
 * A browser build has none of the host toolkits (no sdl/gtk/curses), so
 * this file gives the page in front of the emulator the display core
 * (ui/page.c) and this fork's features (ui/page-fork.c) as
 * EMSCRIPTEN_KEEPALIVE exports that are safe to call from the browser main
 * thread while QEMU runs on pthreads:
 *  - the staging framebuffer, read by JS directly from the wasm heap (a
 *    "dirty" flag guards redraws),
 *  - linux-keycode input into the core's key ring,
 *  - a quit request, and a pause that stops and starts the guest,
 *  - the accessory plugged into the phone,
 *  - the memory card, the microphone, the camera and the GSM relay link,
 *  - a network port on the GSM cell's hub, with a ring each way,
 *  - progress counters and the cell's state, read as racy snapshots or
 *    through a bottom half.
 *
 * Enable with: qemu-system-arm ... -display wasm
 */
#include "qemu/osdep.h"

#include <emscripten.h>

#include "qemu/atomic.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "net/hub.h"
#include "net/net.h"
#include "system/cpu-timers.h"
#include "system/runstate.h"
#include "ui/console.h"
#include "console-priv.h"
#include "page.h"
#include "page-fork.h"

/* ------------------------------------------------------------------ */
/* Framebuffer shared state (read by JS through exported accessors)    */
/* ------------------------------------------------------------------ */

/* Exported to JS: address of the staging buffer (wasm heap offset) */
EMSCRIPTEN_KEEPALIVE
uint8_t *wasm_fb_ptr(void)
{
    return page_fb.data;
}

EMSCRIPTEN_KEEPALIVE
int32_t wasm_fb_width(void)
{
    return page_fb.width;
}

EMSCRIPTEN_KEEPALIVE
int32_t wasm_fb_height(void)
{
    return page_fb.height;
}

EMSCRIPTEN_KEEPALIVE
int32_t wasm_fb_stride(void)
{
    return page_fb.stride;
}

/* Returns 1 (and clears the flag) when the framebuffer was updated. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_fb_take_dirty(void)
{
    return qatomic_xchg(&page_fb.dirty, 0);
}

/* Total number of blits performed (diagnostics/perf). */
EMSCRIPTEN_KEEPALIVE
uint64_t wasm_fb_updates(void)
{
    return page_fb.updates;
}

/* Guest instructions executed, counted by the wasm64 TB prologue. */
#ifndef wasm_guest_insns
uint64_t wasm_guest_insns;
#endif

/*
 * Guest instructions executed so far.  This is read from the JS main
 * thread while the vCPU runs, so it is a racy snapshot - adequate for the
 * 0.5-1 s progress meters that use it.
 */
EMSCRIPTEN_KEEPALIVE
uint64_t wasm_insns(void)
{
    return wasm_guest_insns;
}

/* vCPU idle entries: the page's halt rate and stall detector */
EMSCRIPTEN_KEEPALIVE
uint64_t wasm_halts(void)
{
    return qatomic_read(&wasm_vcpu_idle_count);
}

/* Guest virtual clock in ns (diagnostics: boot progress). */
EMSCRIPTEN_KEEPALIVE
int64_t wasm_vclock(void)
{
    return qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

/*
 * 1 while the guest is still in its vcpu-timers-bank window: it catches up
 * on time lost to the host, so v/wall below 1 is not yet "slow".
 */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_clock_banked(void)
{
    return cpu_clock_banked();
}

/* ------------------------------------------------------------------ */
/* Key input                                                           */
/* ------------------------------------------------------------------ */

/* Exported to JS: enqueue a key event (linux keycode), for the guest now. */
EMSCRIPTEN_KEEPALIVE
void wasm_send_key(uint32_t lnx, int32_t down)
{
    page_key_push(lnx, down, -1, 0);
}

/*
 * Exported to JS: enqueue a key event for when @after_us of guest time
 * has passed since the edge queued before it went to the guest (see
 * page_key_pump).
 */
EMSCRIPTEN_KEEPALIVE
void wasm_send_key_after(uint32_t lnx, int32_t down, uint32_t after_us)
{
    page_key_push(lnx, down, (int64_t)after_us * 1000, 0);
}

/* Exported to JS: edges queued and not yet handed to the guest. */
EMSCRIPTEN_KEEPALIVE
uint32_t wasm_keys_queued(void)
{
    return page_keys_queued();
}

/* Exported to JS: the guest time (ns) the last edge was handed over. */
EMSCRIPTEN_KEEPALIVE
int64_t wasm_key_last_at(void)
{
    return qatomic_read(&page_keys.last_at);
}

/* ------------------------------------------------------------------ */
/* Quit: thread-safe shutdown request                                  */
/* ------------------------------------------------------------------ */

/* set at quit: a pause request from then on is dropped (wasm_pause_bh) */
static int pause_quit;

EMSCRIPTEN_KEEPALIVE
void wasm_quit(void)
{
    qatomic_set_mb(&pause_quit, 1);
    page_quit();
}

/* ------------------------------------------------------------------ */
/* Pause: stop and start the guest, as QMP's stop and cont do          */
/* ------------------------------------------------------------------ */

/*
 * vm_stop() and vm_start() need the BQL and the main loop, and the page
 * calls from its own thread.  So the page leaves its latest wish here and
 * a bottom half acts on it: however the calls interleave, the guest ends
 * up as the last one asked.
 */
static int pause_wanted;
static int pause_held;      /* stopped by wasm_pause(), so it may start it */

static void wasm_pause_bh(void *opaque)
{
    static bool busy;

    /*
     * vm_stop() drains the block layer, and while it waits the main loop
     * runs its bottom halves: this one again, if the page changed its mind
     * meanwhile.  A start from in there would leave the guest running with
     * pause_held set, so the inner call leaves the new wish to this loop,
     * which reads it again once vm_stop() returns.
     */
    if (busy) {
        return;
    }
    busy = true;
    /*
     * After a quit, qemu_cleanup() drains the block layer too.  A guest
     * started from there would run on while its devices are torn down.
     */
    while (!qatomic_read(&pause_quit)) {
        if (qatomic_read(&pause_wanted) && runstate_is_running()) {
            vm_stop(RUN_STATE_PAUSED);
            qatomic_set(&pause_held, 1);
        } else if (!qatomic_read(&pause_wanted) && pause_held) {
            qatomic_set(&pause_held, 0);
            if (runstate_check(RUN_STATE_PAUSED)) {
                vm_start();
            }
        } else {
            break;
        }
    }
    busy = false;
}

/*
 * Exported to JS: stop (1) or start (0) the guest; 0 while there is no
 * machine yet or after wasm_quit(), else 1.  It acts later, on the main
 * loop: a guest not running then is left alone, and 0 starts only a guest
 * that this stopped.
 */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_pause(int32_t on)
{
    if (!page_machine_ready() || qatomic_read(&pause_quit)) {
        return 0;
    }
    qatomic_set(&pause_wanted, !!on);
    aio_bh_schedule_oneshot(qemu_get_aio_context(), wasm_pause_bh, NULL);
    return 1;
}

/* Exported to JS: 1 while the guest is stopped by wasm_pause(). */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_paused(void)
{
    return qatomic_read(&pause_held);
}

/* ------------------------------------------------------------------ */
/* Accessory: what is plugged into the phone's system connector        */
/* ------------------------------------------------------------------ */

/*
 * The page writes a profile name of the board's accessory-connector into
 * this buffer and calls wasm_accessory_plug(), which copies it at once, so
 * the page may reuse the buffer (page_accessory_plug).
 */
static char accessory_name[PAGE_ACCESSORY_NAME_MAX];

EMSCRIPTEN_KEEPALIVE
char *wasm_accessory_buf(void)
{
    return accessory_name;
}

EMSCRIPTEN_KEEPALIVE
void wasm_accessory_plug(void)
{
    page_accessory_plug(accessory_name);
}

/* ------------------------------------------------------------------ */
/* Memory card: eject / insert the SD image                            */
/* ------------------------------------------------------------------ */

/*
 * WASM PORT (removable): the page ejects with wasm_card_eject(), waits
 * until wasm_card_done() has counted it, reads or rewrites the MEMFS file,
 * writes its path into wasm_card_buf() and calls wasm_card_insert()
 * (page_card_* in ui/page-fork.c).
 */
static char card_path[PAGE_CARD_PATH_MAX];

EMSCRIPTEN_KEEPALIVE
char *wasm_card_buf(void)
{
    return card_path;
}

/* write commands the card answered so far: changes when the phone writes */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_card_writes(void)
{
    return qatomic_read(&pmb887x_card_writes);
}

/*
 * what the firmware knows of the card (card-assist.c): 0 in (read again
 * after the last insert), 1 out, 2 going out (the firmware has not seen the
 * removal yet), 3 reading (inserted, the firmware has not read it yet), 4 not
 * seen (the assist gave up telling the firmware)
 */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_card_state(void)
{
    return qatomic_read(&pmb887x_card_state);
}

/* operations finished so far (eject and insert count one each) */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_card_done(void)
{
    return qatomic_read(&page_card_done);
}

EMSCRIPTEN_KEEPALIVE
void wasm_card_eject(void)
{
    page_card_eject();
}

/* wasm_card_unmount_state(): see page_card_unmount */
EMSCRIPTEN_KEEPALIVE
void wasm_card_unmount(void)
{
    page_card_unmount();
}

EMSCRIPTEN_KEEPALIVE
int32_t wasm_card_unmount_state(void)
{
    return qatomic_read(&pmb887x_card_unmount_state);
}

EMSCRIPTEN_KEEPALIVE
void wasm_card_insert(void)
{
    page_card_insert(card_path);
}

/* ------------------------------------------------------------------ */
/* Network: the page's port on the GSM cell's hub                      */
/* ------------------------------------------------------------------ */

/*
 * WASM PORT (removable): a browser gives slirp no sockets, so the page runs
 * the IP side itself. It boots the cell with "-netdev hubport,id=net0,
 * hubid=0" and calls wasm_net_attach(), which adds the page as a second port
 * of hub 0. Frames the hub delivers here wait in net_out until the JS thread
 * takes them with wasm_net_take(); frames the page hands over with
 * wasm_net_put() wait in net_in for a bottom half that sends them under the
 * BQL. Both rings have one producer and one consumer, like the key ring.
 */
#define NET_FRAME_MAX 1600
#define NET_RING_SIZE 64        /* power of two */

typedef struct {
    struct {
        uint16_t len;
        uint8_t data[NET_FRAME_MAX];
    } slot[NET_RING_SIZE];
    unsigned int head;
    unsigned int tail;
} WasmNetRing;

static WasmNetRing net_out, net_in;
static uint8_t net_buf[NET_FRAME_MAX];  /* the page's staging buffer */
static NetClientState *net_nc;
static QEMUBH *net_bh;
static int net_ready;

static bool net_ring_push(WasmNetRing *r, const uint8_t *data, size_t len)
{
    unsigned int tail = qatomic_read(&r->tail);

    if (len > NET_FRAME_MAX ||
        tail - qatomic_load_acquire(&r->head) >= NET_RING_SIZE) {
        return false;
    }
    r->slot[tail & (NET_RING_SIZE - 1)].len = len;
    memcpy(r->slot[tail & (NET_RING_SIZE - 1)].data, data, len);
    qatomic_store_release(&r->tail, tail + 1);
    return true;
}

static size_t net_ring_pop(WasmNetRing *r, uint8_t *out)
{
    unsigned int head = qatomic_read(&r->head);
    size_t len;

    if (qatomic_load_acquire(&r->tail) == head) {
        return 0;
    }
    len = r->slot[head & (NET_RING_SIZE - 1)].len;
    memcpy(out, r->slot[head & (NET_RING_SIZE - 1)].data, len);
    qatomic_store_release(&r->head, head + 1);
    return len;
}

static ssize_t wasm_net_receive(NetClientState *nc, const uint8_t *buf,
                                size_t size)
{
    net_ring_push(&net_out, buf, size);
    return size;
}

static NetClientInfo wasm_net_info = {
    .type = NET_CLIENT_DRIVER_NONE,
    .size = sizeof(NetClientState),
    .receive = wasm_net_receive,
};

static void wasm_net_bh(void *opaque)
{
    uint8_t frame[NET_FRAME_MAX];
    size_t len;

    while ((len = net_ring_pop(&net_in, frame))) {
        qemu_send_packet(net_nc, frame, len);
    }
}

static void wasm_net_attach_bh(void *opaque)
{
    if (net_nc) {
        return;
    }
    net_nc = qemu_new_net_client(&wasm_net_info, NULL, "wasm", "wasm-net");
    net_hub_add_port(0, NULL, net_nc);
    net_bh = qemu_bh_new(wasm_net_bh, NULL);
    qatomic_store_release(&net_ready, 1);
}

/* Exported to JS: 0 while there is no machine yet (see page_key_push). */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_net_attach(void)
{
    if (!page_machine_ready()) {
        return 0;
    }
    aio_bh_schedule_oneshot(qemu_get_aio_context(), wasm_net_attach_bh, NULL);
    return 1;
}

EMSCRIPTEN_KEEPALIVE
uint8_t *wasm_net_buf(void)
{
    return net_buf;
}

/* Exported to JS: the next frame for the page, copied to net_buf; 0 if none. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_net_take(void)
{
    return net_ring_pop(&net_out, net_buf);
}

/* Exported to JS: send the frame of @len bytes in net_buf; 0 if dropped. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_net_put(int32_t len)
{
    if (!qatomic_load_acquire(&net_ready) || len <= 0 ||
        !net_ring_push(&net_in, net_buf, len)) {
        return 0;
    }
    qemu_bh_schedule(net_bh);
    return 1;
}

/* Exported to JS: GSM_BTS_MS_* bits; 0 before the machine or with no cell. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_gsm_state(void)
{
    return page_gsm_state();
}

/* ------------------------------------------------------------------ */
/* GSM relay: the cell's link to the PC relay, through the page        */
/* ------------------------------------------------------------------ */

/*
 * The "wasm-gsm" chardev and its byte rings are in ui/page-fork.c; the
 * page moves the bytes through relay_buf.
 */
#define RELAY_BUF_SIZE  4096    /* the page's staging buffer */

static uint8_t relay_buf[RELAY_BUF_SIZE];

/* Exported to JS: 1 once the machine has the chardev, else 0. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_gsmrelay_ready(void)
{
    return page_machine_ready() && page_relay_ready() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE
uint8_t *wasm_gsmrelay_buf(void)
{
    return relay_buf;
}

/* Exported to JS: the page's link to the relay is up (1) or down (0). */
EMSCRIPTEN_KEEPALIVE
void wasm_gsmrelay_open(int32_t open)
{
    page_relay_open(open);
}

/* Exported to JS: bytes for the relay copied to relay_buf, 0 if none. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_gsmrelay_take(void)
{
    return page_relay_take(relay_buf, sizeof(relay_buf));
}

/* Exported to JS: hand the cell @len bytes of relay_buf; returns how many fit. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_gsmrelay_put(int32_t len)
{
    if (len <= 0 || len > RELAY_BUF_SIZE) {
        return 0;
    }
    return page_relay_put(relay_buf, len);
}

static uint8_t bt_buf[RELAY_BUF_SIZE];

/* Exported to JS: 1 once the machine has the chardev, else 0. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_bt_ready(void)
{
    return page_machine_ready() && page_bt_ready() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE
uint8_t *wasm_bt_buf(void)
{
    return bt_buf;
}

/* Exported to JS: the page's link to the gateway is up (1) or down (0). */
EMSCRIPTEN_KEEPALIVE
void wasm_bt_open(int32_t open)
{
    page_bt_open(open);
}

/* Exported to JS: bytes for the gateway copied to bt_buf, 0 if none. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_bt_take(void)
{
    return page_bt_take(bt_buf, sizeof(bt_buf));
}

/* Exported to JS: hand the controller @len bytes of bt_buf; returns how many fit. */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_bt_put(int32_t len)
{
    if (len <= 0 || len > RELAY_BUF_SIZE) {
        return 0;
    }
    return page_bt_put(bt_buf, len);
}

/* ------------------------------------------------------------------ */
/* Microphone: the page's getUserMedia into the phone's mic ADC        */
/* ------------------------------------------------------------------ */

/*
 * WASM PORT (removable): the page captures the microphone at 8 kHz
 * (site/mic.js), writes signed 16-bit samples to mic_buf and calls
 * wasm_mic_put(); the input lines (hw/audio/audio-input.c) take
 * them as the mic ADC's input (hw/audio/page-mic.c). Nothing put = silence, as before.
 */

#define MIC_BUF_SAMPLES 2048
static int16_t mic_buf[MIC_BUF_SAMPLES];

EMSCRIPTEN_KEEPALIVE
int16_t *wasm_mic_buf(void)
{
    return mic_buf;
}

/*
 * Exported to JS: hand the ADC @count samples of mic_buf; returns how many it
 * kept. 0 = the mic stopped: what it queued is dropped.
 */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_mic_put(int32_t count)
{
    if (count < 0 || count > MIC_BUF_SAMPLES) {
        return 0;
    }
    return page_mic_put(mic_buf, count);
}

/* ------------------------------------------------------------------ */
/* Camera: the page's getUserMedia as the phone's (ui/page-camera.c)   */
/* ------------------------------------------------------------------ */

/* PAGE_CAMERA_* bits */
EMSCRIPTEN_KEEPALIVE
int32_t wasm_camera_state(void)
{
    return page_camera_state();
}

/* where a picture's RGB triplets go, or NULL; wasm_camera_put() sends it */
EMSCRIPTEN_KEEPALIVE
uint8_t *wasm_camera_buf(int32_t width, int32_t height)
{
    return width > 0 && height > 0 ? page_camera_buf(width, height) : NULL;
}

EMSCRIPTEN_KEEPALIVE
void wasm_camera_put(void)
{
    page_camera_put();
}

/* ------------------------------------------------------------------ */
/* DisplayChangeListener                                               */
/* ------------------------------------------------------------------ */

/*
 * WASM PORT FAST PATH (removable): the refresh as a timer of the virtual
 * clock, where the vCPU thread runs those (qemu_virtual_timers_on_vcpu).
 * The display's refresh timer runs on the main loop under the BQL, which
 * the vCPU takes thousands of times a second: on a phone, whose scheduler
 * keeps the main loop on a slow core, the vCPU waited out every refresh
 * (3.3 % of its time on a Pixel 8 Pro, and the wake after it).  On its
 * own thread the refresh meets nobody.  It follows guest time, so a
 * guest at half speed is also polled half as often.
 *
 * Remove: this timer and wasm_vcpu_dcl_ops; wasm_dcl_ops serves alone.
 */
static QEMUTimer *wasm_refresh_timer;
static int wasm_refresh_interval = PAGE_REFRESH_INTERVAL_MIN;

static void wasm_refresh_vcpu(void *opaque)
{
    DisplayChangeListener *dcl = opaque;

    /*
     * An update wakes the screendumps waiting for one, and a coroutine
     * cannot run on this thread: while one waits, the main loop's bottom
     * half (qemu_console_co_wait_update) does the update.
     */
    if (qemu_co_queue_empty(&dcl->con->dump_queue)) {
        wasm_refresh_interval = page_refresh_poll(dcl, wasm_refresh_interval);
    }
    timer_mod(wasm_refresh_timer,
              qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + wasm_refresh_interval);
}

static const DisplayChangeListenerOps wasm_dcl_ops = {
    .dpy_name             = "wasm",
    .dpy_refresh          = page_refresh,
    .dpy_gfx_update       = page_gfx_update,
    .dpy_gfx_switch       = page_gfx_switch,
};

/* no dpy_refresh: the display then runs no refresh timer for it */
static const DisplayChangeListenerOps wasm_vcpu_dcl_ops = {
    .dpy_name             = "wasm",
    .dpy_gfx_update       = page_gfx_update,
    .dpy_gfx_switch       = page_gfx_switch,
};

static DisplayChangeListener wasm_dcl;

static void wasm_display_init(DisplayState *ds, DisplayOptions *opts)
{
    QemuConsole *con;

    page_core_init();

    /* listen on the first (graphic) console: the phone LCD */
    con = qemu_console_lookup_by_index(0);
    if (!con) {
        error_report("wasm display: no console found");
        exit(1);
    }
    if (qemu_virtual_timers_on_vcpu) {
        qemu_console_register_listener(con, &wasm_dcl, &wasm_vcpu_dcl_ops);
        wasm_refresh_timer = timer_new_ms(QEMU_CLOCK_VIRTUAL,
                                          wasm_refresh_vcpu, &wasm_dcl);
        timer_mod(wasm_refresh_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL));
        return;
    }
    qemu_console_register_listener(con, &wasm_dcl, &wasm_dcl_ops);
    qemu_console_listener_set_refresh(&wasm_dcl, PAGE_REFRESH_INTERVAL_MIN);
}

static QemuDisplay qemu_display_wasm = {
    .type   = DISPLAY_TYPE_WASM,
    .init   = wasm_display_init,
};

static void register_wasm_display(void)
{
    qemu_display_register(&qemu_display_wasm);
}
type_init(register_wasm_display);
