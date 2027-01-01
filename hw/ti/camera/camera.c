/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/sensor/camera-bus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_CAMERA "ti-camera"
OBJECT_DECLARE_SIMPLE_TYPE(TiCamera, TI_CAMERA)

/* SPRU684 Table 6: THRESHOLD resets to 1. */
#define CAMERA_MODE_RESET (1 << CAMERA_MODE_THRESHOLD_SHIFT)
/* SPRU684 Table 1 and SPRZ016F CMR_1: FOSCMOD bit 2 selects the 48-MHz source. */
#define CAMERA_FOSCMOD_48M 0x4
/* SPRU684 section 1.1.5: the FIFO holds 128 words of four bytes. */
#define CAMERA_FIFO_WORDS 128
#define CAMERA_WORD_BYTES 4
/* SPRU684 Table 10: PEAK_COUNTER has seven bits. */
#define CAMERA_PEAK_MAX CAMERA_PEAK_COUNTER_PEAK_COUNTER
/* A camera bus pixel is two bytes, one per PCLK. */
#define CAMERA_BYTES_PER_PIXEL 2
#define CAMERA_NO_EVENT INT64_MAX

struct TiCamera {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *mclk;
    Clock *dpll_clk;
    Clock *exclk;
    qemu_irq irq;
    qemu_irq dma_req;
    qemu_irq dpll_req;
    qemu_irq rstz;
    CameraBus *camera;
    QEMUTimer event_timer;
    bool is_held_in_reset;
    bool is_dpll_requested;

    uint32_t ctrlclock;
    uint32_t it_status;
    uint32_t mode;
    uint32_t gpio;
    uint32_t peak_counter;

    bool has_source;
    CameraSignals source;
    const uint8_t *source_data;
    int64_t frame_start_ns;
    int64_t synced_ns;
    bool is_autostart_armed;
    bool is_capturing;
    uint32_t next_word;

    uint32_t fifo[CAMERA_FIFO_WORDS];
    uint32_t fifo_head;
    uint32_t fifo_count;
};

/* SPRU684 Table 4: the interface runs on MCLK and latches CAM.D with CAM.LCLK once LCLK_EN lets it in. */
static bool camera_is_clocked(TiCamera *p) {
    uint32_t clocks = CAMERA_CTRLCLOCK_MCLK_EN | CAMERA_CTRLCLOCK_LCLK_EN;
    return (p->ctrlclock & clocks) == clocks && clock_get_hz(p->mclk);
}

/* SPRU684 section 1.1.3: the interface stands still while RAZ_FIFO is set. */
static bool camera_is_latching(TiCamera *p) {
    return p->has_source && camera_is_clocked(p) && !(p->mode & CAMERA_MODE_RAZ_FIFO);
}

static int64_t camera_pclk_ns(TiCamera *p, uint64_t pclks) {
    return p->frame_start_ns + muldiv64(pclks, NANOSECONDS_PER_SECOND, p->source.pclk_hz);
}

/* The PCLKs of the frame that have passed by @now_ns, exact against camera_pclk_ns(). */
static uint64_t camera_get_elapsed_pclks(TiCamera *p, int64_t now_ns) {
    uint64_t pclks = muldiv64(MAX(now_ns - p->frame_start_ns, 0), p->source.pclk_hz, NANOSECONDS_PER_SECOND);

    while (camera_pclk_ns(p, pclks + 1) <= now_ns)
        pclks++;
    return pclks;
}

static int64_t camera_line_ns(TiCamera *p, uint32_t line) {
    return camera_pclk_ns(p, (uint64_t) line * p->source.line_pclks);
}

/* SPRU684 section 1.1.1: an incomplete word at the end of a line is discarded. */
static uint32_t camera_get_line_words(TiCamera *p) {
    return p->source.active_width * CAMERA_BYTES_PER_PIXEL / CAMERA_WORD_BYTES;
}

/* SPRU684 section 1.1.1: CAM.D is valid only while CAM.VS and CAM.HS are high, so lines after CAM.VS falls are lost. */
static uint32_t camera_get_frame_words(TiCamera *p) {
    uint32_t vsync_lines = p->source.vsync_lines;
    uint32_t first_line = p->source.first_active_line;
    uint32_t latched_lines = vsync_lines > first_line ? MIN(vsync_lines - first_line, p->source.active_lines) : 0;

    return camera_get_line_words(p) * latched_lines;
}

/* A word is complete once the PCLK of its fourth byte has passed. */
static int64_t camera_word_ns(TiCamera *p, uint32_t word) {
    uint32_t line_words = camera_get_line_words(p);
    uint32_t line = p->source.first_active_line + word / line_words;
    uint64_t column = (uint64_t) (word % line_words + 1) * CAMERA_WORD_BYTES;

    return camera_pclk_ns(p, (uint64_t) line * p->source.line_pclks + column);
}

static int64_t camera_vsync_end_ns(TiCamera *p) {
    return camera_line_ns(p, p->source.vsync_lines);
}

/* CAM.HS of active line @line rises at the line start and falls after its active pixels. */
static int64_t camera_hsync_edge_ns(TiCamera *p, uint32_t line, bool is_rising) {
    uint64_t start = (uint64_t) (p->source.first_active_line + line) * p->source.line_pclks;
    uint64_t active_pclks = (uint64_t) p->source.active_width * CAMERA_BYTES_PER_PIXEL;

    return camera_pclk_ns(p, is_rising ? start : start + active_pclks);
}

/* The first active line whose CAM.HS edge comes after @after_ns, active_lines if none does. */
static uint32_t camera_find_hsync_edge(TiCamera *p, int64_t after_ns, bool is_rising) {
    uint64_t source_line = camera_get_elapsed_pclks(p, after_ns) / p->source.line_pclks;
    uint32_t line = 0;

    if (source_line > p->source.first_active_line)
        line = MIN(source_line - p->source.first_active_line, p->source.active_lines);
    while (line < p->source.active_lines && camera_hsync_edge_ns(p, line, is_rising) <= after_ns)
        line++;
    return line;
}

static bool camera_has_hsync_edge(TiCamera *p, int64_t from_ns, int64_t to_ns, bool is_rising) {
    uint32_t line = camera_find_hsync_edge(p, from_ns, is_rising);
    return line < p->source.active_lines && camera_hsync_edge_ns(p, line, is_rising) <= to_ns;
}

/* SPRU684 section 1.1.7: the CAM.HS and CAM.VS edges after @from_ns up to @to_ns set their status bits. */
static void camera_take_sync_edges(TiCamera *p, int64_t from_ns, int64_t to_ns) {
    int64_t vsync_end_ns = camera_vsync_end_ns(p);

    if (camera_has_hsync_edge(p, from_ns, to_ns, true))
        p->it_status |= CAMERA_IT_STATUS_H_UP;
    if (camera_has_hsync_edge(p, from_ns, to_ns, false))
        p->it_status |= CAMERA_IT_STATUS_H_DOWN;
    if (vsync_end_ns > from_ns && vsync_end_ns <= to_ns)
        p->it_status |= CAMERA_IT_STATUS_V_DOWN;
}

/* SPRU684 Figures 4 and 5: the first byte lands in bits 31:24; ORDERCAMD swaps the bytes of each pair. */
static uint32_t camera_pack_word(TiCamera *p, const uint8_t *bytes) {
    if (p->mode & CAMERA_MODE_ORDERCAMD)
        return ((uint32_t) bytes[1] << 24) | (bytes[0] << 16) | (bytes[3] << 8) | bytes[2];
    return ((uint32_t) bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
}

/* SPRU684 sections 1.1.5 and 1.1.10: a word that finds the FIFO full is lost; FIFO_FULL flags the full FIFO. */
static void camera_push_word(TiCamera *p, uint32_t word) {
    if (p->fifo_count == CAMERA_FIFO_WORDS)
        return;
    p->fifo[(p->fifo_head + p->fifo_count) % CAMERA_FIFO_WORDS] = word;
    p->fifo_count++;
    p->peak_counter = MAX(p->peak_counter, MIN(p->fifo_count, CAMERA_PEAK_MAX));
    if (p->fifo_count == CAMERA_FIFO_WORDS)
        p->it_status |= CAMERA_IT_STATUS_FIFO_FULL;
}

/* Moves the words of the frame complete by @now_ns into the FIFO, or past it when @is_latched is false. */
static void camera_take_words(TiCamera *p, int64_t now_ns, bool is_latched) {
    uint32_t line_words = camera_get_line_words(p);
    uint32_t frame_words = camera_get_frame_words(p);
    size_t line_bytes = (size_t) p->source.active_width * CAMERA_BYTES_PER_PIXEL;
    uint64_t elapsed_pclks = camera_get_elapsed_pclks(p, now_ns);

    while (p->next_word < frame_words) {
        uint32_t line = p->next_word / line_words;
        uint64_t line_start = (uint64_t) (p->source.first_active_line + line) * p->source.line_pclks;
        if (elapsed_pclks < line_start + CAMERA_WORD_BYTES)
            return;

        uint32_t line_end = MIN((elapsed_pclks - line_start) / CAMERA_WORD_BYTES, line_words);
        if (is_latched) {
            const uint8_t *bytes = &p->source_data[line * line_bytes];
            for (uint32_t word = p->next_word % line_words; word < line_end; word++)
                camera_push_word(p, camera_pack_word(p, &bytes[word * CAMERA_WORD_BYTES]));
        }
        p->next_word = line * line_words + line_end;
        if (line_end < line_words)
            return;
    }
}

/* Takes the events of the frame up to @now_ns into the FIFO and the interrupt status. */
static void camera_sync(TiCamera *p, int64_t now_ns) {
    if (!p->has_source || now_ns <= p->synced_ns)
        return;

    bool is_latching = camera_is_latching(p);
    if (is_latching)
        camera_take_sync_edges(p, p->synced_ns, now_ns);
    camera_take_words(p, now_ns, is_latching && p->is_capturing);
    p->synced_ns = now_ns;
}

static bool camera_is_triggered(TiCamera *p) {
    uint32_t threshold = (p->mode & CAMERA_MODE_THRESHOLD) >> CAMERA_MODE_THRESHOLD_SHIFT;
    return p->fifo_count >= threshold;
}

static uint32_t camera_get_enabled_status(TiCamera *p) {
    uint32_t enabled = 0;

    if (p->mode & CAMERA_MODE_EN_V_UP)
        enabled |= CAMERA_IT_STATUS_V_UP;
    if (p->mode & CAMERA_MODE_EN_V_DOWN)
        enabled |= CAMERA_IT_STATUS_V_DOWN;
    if (p->mode & CAMERA_MODE_EN_H_UP)
        enabled |= CAMERA_IT_STATUS_H_UP;
    if (p->mode & CAMERA_MODE_EN_H_DOWN)
        enabled |= CAMERA_IT_STATUS_H_DOWN;
    if (p->mode & CAMERA_MODE_EN_FIFO_FULL)
        enabled |= CAMERA_IT_STATUS_FIFO_FULL;
    if (p->mode & CAMERA_MODE_EN_NIRQ)
        enabled |= CAMERA_IT_STATUS_DATA_TRANSFER;
    return enabled;
}

/* The next time after @now_ns that the trigger or a pending enabled interrupt can change on its own. */
static int64_t camera_get_next_event_ns(TiCamera *p, int64_t now_ns) {
    uint32_t pending = camera_get_enabled_status(p) & ~p->it_status;
    int64_t next_ns = CAMERA_NO_EVENT;

    if (!camera_is_latching(p))
        return next_ns;
    if (p->is_capturing && p->next_word < camera_get_frame_words(p)) {
        bool waits_for_trigger = !camera_is_triggered(p);
        bool waits_for_full = (pending & CAMERA_IT_STATUS_FIFO_FULL) && p->fifo_count < CAMERA_FIFO_WORDS;
        if (waits_for_trigger || waits_for_full)
            next_ns = camera_word_ns(p, p->next_word);
    }
    for (int i = 0; i < 2; i++) {
        bool is_rising = i == 0;
        uint32_t flag = is_rising ? CAMERA_IT_STATUS_H_UP : CAMERA_IT_STATUS_H_DOWN;
        uint32_t line = camera_find_hsync_edge(p, now_ns, is_rising);
        if ((pending & flag) && line < p->source.active_lines)
            next_ns = MIN(next_ns, camera_hsync_edge_ns(p, line, is_rising));
    }
    if ((pending & CAMERA_IT_STATUS_V_DOWN) && camera_vsync_end_ns(p) > now_ns)
        next_ns = MIN(next_ns, camera_vsync_end_ns(p));
    return next_ns;
}

/* SPRU684 sections 1.1.5 and 1.1.7: the trigger sets DATA_TRANSFER and, in the DMA mode, requests the DMA. */
static void camera_update(TiCamera *p) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    bool is_triggered = camera_is_triggered(p);

    if (is_triggered)
        p->it_status |= CAMERA_IT_STATUS_DATA_TRANSFER;
    qemu_set_irq(p->irq, (p->it_status & camera_get_enabled_status(p)) != 0);
    qemu_set_irq(p->dma_req, is_triggered && (p->mode & CAMERA_MODE_DMA));

    int64_t next_ns = camera_get_next_event_ns(p, now_ns);
    if (next_ns == CAMERA_NO_EVENT) {
        timer_del(&p->event_timer);
    } else {
        timer_mod(&p->event_timer, next_ns);
    }
}

static void camera_handle_event_timer(void *opaque) {
    TiCamera *p = opaque;

    camera_sync(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    camera_update(p);
}

/* SPRU684 sections 1.1.2 and 1.1.3: RAZ_FIFO empties the FIFO, clears FIFO_FULL and PEAK_COUNTER, arms autostart. */
static void camera_reset_fifo(TiCamera *p) {
    p->fifo_head = 0;
    p->fifo_count = 0;
    p->peak_counter = 0;
    p->it_status &= ~CAMERA_IT_STATUS_FIFO_FULL;
    p->is_capturing = false;
    p->is_autostart_armed = true;
}

/* SPRU684 Table 1: CAM.EXCLK divides the 12-MHz clock by 1 or 2, or the 48-MHz clock by 2, 5 or 6. */
static uint64_t camera_get_exclk_hz(TiCamera *p) {
    if (!(p->ctrlclock & CAMERA_CTRLCLOCK_CAMEXCLK_EN))
        return 0;

    uint64_t mclk_hz = (p->ctrlclock & CAMERA_CTRLCLOCK_MCLK_EN) ? clock_get_hz(p->mclk) : 0;
    uint64_t dpll_hz = clock_get_hz(p->dpll_clk);
    uint32_t foscmod = p->ctrlclock & CAMERA_CTRLCLOCK_FOSCMOD;
    switch (foscmod) {
        case CAMERA_CTRLCLOCK_FOSCMOD_CLK_12MHZ:
            return mclk_hz;
        case CAMERA_CTRLCLOCK_FOSCMOD_CLK_6MHZ:
            return mclk_hz / 2;
        case CAMERA_CTRLCLOCK_FOSCMOD_CLK_9_6MHZ:
            return dpll_hz / 5;
        case CAMERA_CTRLCLOCK_FOSCMOD_CLK_24MHZ:
            return dpll_hz / 2;
        case CAMERA_CTRLCLOCK_FOSCMOD_CLK_8MHZ:
            return dpll_hz / 6;
        default:
            DEBUG_UNIMP(&p->dbg, "FOSCMOD %u has no documented ratio\n", foscmod);
            return 0;
    }
}

static void camera_update_exclk(TiCamera *p) {
    uint64_t hz = camera_get_exclk_hz(p);

    if (clock_get_hz(p->exclk) != hz)
        clock_update_hz(p->exclk, hz);
}

/*
 * SPRU684 section 1.1.6 and SPRZ016F CMR_1: DPLL_EN or FOSCMOD bit 2 requests the 48-MHz clock of the ULPD. The
 * request is dropped only while the 12-MHz clock runs, so clearing it together with MCLK_EN leaves it set.
 */
static void camera_update_dpll_request(TiCamera *p) {
    bool needs_dpll = (p->ctrlclock & CAMERA_CTRLCLOCK_DPLL_EN) || (p->ctrlclock & CAMERA_FOSCMOD_48M);
    bool can_release = (p->ctrlclock & CAMERA_CTRLCLOCK_MCLK_EN) && clock_get_hz(p->mclk);

    if (needs_dpll)
        p->is_dpll_requested = true;
    else if (can_release)
        p->is_dpll_requested = false;
    qemu_set_irq(p->dpll_req, p->is_dpll_requested);
}

static void camera_write_ctrlclock(TiCamera *p, uint32_t value) {
    p->ctrlclock = value;
    camera_update_dpll_request(p);
    camera_update_exclk(p);
}

static void camera_write_mode(TiCamera *p, uint32_t value) {
    p->mode = value;
    if (value & CAMERA_MODE_RAZ_FIFO)
        camera_reset_fifo(p);
}

static void camera_write_gpio(TiCamera *p, uint32_t value) {
    p->gpio = value;
    qemu_set_irq(p->rstz, value & CAMERA_GPIO_CAM_RST);
}

/* SPRU684 section 1.1.7: reading IT_STATUS clears it and the interrupt. */
static uint32_t camera_read_it_status(TiCamera *p) {
    uint32_t status = p->it_status;

    p->it_status = 0;
    return status;
}

/* SPRU684 section 1.1.1: VSTATUS and HSTATUS give the levels of CAM.VS and CAM.HS. */
static uint32_t camera_read_status(TiCamera *p, int64_t now_ns) {
    if (!p->has_source)
        return 0;

    uint32_t status = now_ns < camera_vsync_end_ns(p) ? CAMERA_STATUS_VSTATUS : 0;
    uint32_t line = camera_find_hsync_edge(p, now_ns, false);
    bool is_hsync_high = line < p->source.active_lines && camera_hsync_edge_ns(p, line, true) <= now_ns;
    if (is_hsync_high)
        status |= CAMERA_STATUS_HSTATUS;
    return status;
}

/* A CAMDATA read acknowledges the DMA request and takes the oldest word; the trigger raises the request again. */
static uint32_t camera_read_camdata(TiCamera *p) {
    qemu_irq_lower(p->dma_req);
    if (!p->fifo_count)
        return 0;

    uint32_t word = p->fifo[p->fifo_head];
    p->fifo_head = (p->fifo_head + 1) % CAMERA_FIFO_WORDS;
    p->fifo_count--;
    return word;
}

static uint64_t camera_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiCamera *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t value;

    camera_sync(p, now_ns);
    switch (addr) {
        case CAMERA_CTRLCLOCK:
            return p->ctrlclock;
        case CAMERA_IT_STATUS:
            value = camera_read_it_status(p);
            camera_update(p);
            return value;
        case CAMERA_MODE:
            return p->mode;
        case CAMERA_STATUS:
            return camera_read_status(p, now_ns);
        case CAMERA_CAMDATA:
            value = camera_read_camdata(p);
            camera_update(p);
            return value;
        case CAMERA_GPIO:
            return p->gpio;
        case CAMERA_PEAK_COUNTER:
            return p->peak_counter;
        default:
            return 0;
    }
}

static void camera_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiCamera *p = opaque;

    if (p->is_held_in_reset)
        return;
    camera_sync(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    switch (addr) {
        case CAMERA_CTRLCLOCK:
            camera_write_ctrlclock(p, value);
            break;
        case CAMERA_MODE:
            camera_write_mode(p, value);
            break;
        case CAMERA_GPIO:
            camera_write_gpio(p, value);
            break;
        case CAMERA_PEAK_COUNTER:
            p->peak_counter = value;
            break;
    }
    camera_update(p);
}

static const MemoryRegionOps camera_io_ops = {
    .read = camera_io_read,
    .write = camera_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void camera_handle_clock(void *opaque, ClockEvent _event) {
    TiCamera *p = opaque;

    camera_sync(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    camera_update_dpll_request(p);
    camera_update_exclk(p);
    camera_update(p);
}

/*
 * SPRU684 sections 1.1.2 and 1.1.7: a frame starts at the rising edge of CAM.VS, which sets V_UP and starts an armed
 * capture. The previous frame has ended by then. Section 1.1.1: CAM.D must be latched opposite the edge the sensor
 * launches it on; what the interface captures otherwise is not documented, so the model latches the data anyway.
 */
static void camera_handle_frame(void *opaque, const CameraFrame *frame) {
    TiCamera *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    camera_sync(p, now_ns);
    p->has_source = true;
    p->source = frame->signals;
    p->source_data = frame->data;
    p->frame_start_ns = now_ns;
    p->synced_ns = now_ns;
    p->next_word = 0;
    if (camera_is_latching(p)) {
        bool is_latched_on_falling = p->ctrlclock & CAMERA_CTRLCLOCK_POLCLK;
        if (is_latched_on_falling != frame->signals.is_data_valid_on_falling_pclk)
            DEBUG_GUEST_ERROR(&p->dbg, "POLCLK latches CAM.D on the edge where the sensor changes it\n");
        p->it_status |= CAMERA_IT_STATUS_V_UP;
        if (p->is_autostart_armed) {
            p->is_autostart_armed = false;
            p->is_capturing = true;
        }
    }
    camera_update(p);
}

static void camera_handle_source_stop(void *opaque) {
    TiCamera *p = opaque;

    camera_sync(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    p->has_source = false;
    camera_update(p);
}

static const CameraReceiverOps camera_receiver_ops = {
    .frame = camera_handle_frame,
    .stop = camera_handle_source_stop,
};

/* SPRU684 Tables 4-10 and Table 2: every field resets to 0 except THRESHOLD (1). */
static void camera_reset(TiCamera *p) {
    p->ctrlclock = 0;
    p->it_status = 0;
    p->mode = CAMERA_MODE_RESET;
    camera_reset_fifo(p);
    p->is_dpll_requested = false;
    camera_write_gpio(p, 0);
    camera_update_dpll_request(p);
    camera_update_exclk(p);
    camera_update(p);
}

/* SPRU678A Table 14: ARM_RSTCT2.PER_EN releases MPUPER_nRST of the MPU TIPB peripherals. */
static void camera_handle_nreset(void *opaque, int _n, int level) {
    TiCamera *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        camera_reset(p);
}

/* The camera signals travel as camera bus frames; the pad lines only route them. */
static void camera_handle_pin(void *_opaque, int _n, int _level) {
}

static void camera_init_pins(TiCamera *p, DeviceState *dev) {
    static const char *const lines[CAMERA_SIGNALS] = {
        "LCLK", "HS", "VS", "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
    };
    const char *roles[CAMERA_PINS] = { NULL };

    for (int i = 0; i < CAMERA_SIGNALS; i++) {
        qdev_init_gpio_in_named(dev, camera_handle_pin, lines[i], 1);
        roles[CAMERA_PIN_RECEIVER + i] = lines[i];
    }
    pin_group_add_bus(dev, "CAMERA", &camera_pin_protocol, roles, BUS(p->camera));
}

static void camera_init(Object *obj) {
    TiCamera *p = TI_CAMERA(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &camera_io_ops, p, TYPE_TI_CAMERA, CAMERA_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->mclk = qdev_init_clock_in(dev, "MCLK", camera_handle_clock, p, ClockUpdate);
    p->dpll_clk = qdev_init_clock_in(dev, "DPLL_CLK", camera_handle_clock, p, ClockUpdate);
    p->exclk = qdev_init_clock_out(dev, "EXCLK");
    qdev_init_gpio_out_named(dev, &p->dpll_req, "DPLL_REQ", 1);
    qdev_init_gpio_out_named(dev, &p->dma_req, "DMA_REQ", 1);
    qdev_init_gpio_out_named(dev, &p->rstz, "RSTZ", 1);
    qdev_init_gpio_in_named(dev, camera_handle_nreset, "NRESET", 1);
    p->camera = camera_bus_init(dev, "CAMERA", &camera_receiver_ops, p);
    camera_init_pins(p, dev);
    timer_init_ns(&p->event_timer, QEMU_CLOCK_VIRTUAL, camera_handle_event_timer, p);
}

static void camera_realize(DeviceState *dev, Error **_errp) {
    TiCamera *p = TI_CAMERA(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_camera_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void camera_reset_hold(Object *obj, ResetType _type) {
    camera_reset(TI_CAMERA(obj));
}

static void camera_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = camera_realize;
    RESETTABLE_CLASS(klass)->phases.hold = camera_reset_hold;
}

static const TypeInfo camera_types[] = {
    {
        .name = TYPE_TI_CAMERA,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiCamera),
        .instance_init = camera_init,
        .class_init = camera_class_init,
    },
};

DEFINE_TYPES(camera_types)
