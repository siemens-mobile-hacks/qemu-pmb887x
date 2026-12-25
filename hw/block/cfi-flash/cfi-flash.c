/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <glib/gstdio.h>
#include "qapi/error.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/bitmap.h"
#include "qemu/aio-wait.h"
#include "system/runstate.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/block/block.h"
#include "system/block-backend.h"
#include "cfi-flash.h"

#define CFI_QUERY_MAGIC         0x595251
#define CFI_TYPICAL_TIMEOUTS    0x1F
#define CFI_DEVICE_SIZE         0x27
#define CFI_WRITE_BUFFER_SIZE   0x2A
#define CFI_ERASE_REGIONS       0x2C

#define CFI_FLASH_ROMD_THRESHOLD_MIN        42
#define CFI_FLASH_ROMD_THRESHOLD_MAX        (64 * 1024)
#define CFI_FLASH_ROMD_SHORT_PERIOD_NS      (1 * SCALE_MS)

#define CFI_FLASH_WRITEBACK_PAGE_SIZE       4096
#define CFI_FLASH_WRITEBACK_DELAY_MS        1000
#define CFI_FLASH_DURATION_PERCENT_MIN      72
#define CFI_FLASH_DURATION_PERCENT_SPREAD   17
#define CFI_FLASH_DURATION_SPREAD_HASH      2654435761U

#define CFI_FLASH_OTP_FACTORY_LOCK          BIT(0)

static const char CFI_FLASH_FACTORY_SERIAL[] = { 'Q', 'E', 'M', 'U', '-', 'C', 'F', 'I' };

typedef struct CFIFlashWrite CFIFlashWrite;

struct CFIFlashWrite {
    CFIFlashState *flash;
    QEMUIOVector qiov;
};

static void cfi_flash_save_file(
    CFIFlashState *flash,
    int *fd,
    const char *path,
    const void *data,
    size_t total_size,
    size_t offset,
    size_t size,
    const char *region
);

static void cfi_flash_romd_map(CFIFlashPart *p) {
    p->romd_since_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    memory_region_rom_device_set_romd(&p->mem, true);
}

static void cfi_flash_romd_unmap(CFIFlashPart *p) {
    int64_t romd_period_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->romd_since_ns;

    if (romd_period_ns < CFI_FLASH_ROMD_SHORT_PERIOD_NS) {
        p->romd_threshold = MIN(p->romd_threshold * 2, CFI_FLASH_ROMD_THRESHOLD_MAX);
    } else {
        p->romd_threshold = MAX(p->romd_threshold / 2, CFI_FLASH_ROMD_THRESHOLD_MIN);
    }
    memory_region_rom_device_set_romd(&p->mem, false);
}

static void cfi_flash_unmap_inactive_read_array(CFIFlashPart *p) {
    if (p->read_array)
        return;
    if (memory_region_is_romd(&p->mem))
        cfi_flash_romd_unmap(p);
    p->mmio_array_reads = 0;
}

void cfi_flash_part_leave_read_array(CFIFlashPart *p) {
    p->read_array = false;
    cfi_flash_unmap_inactive_read_array(p);
}

int64_t cfi_flash_operation_ns(CFIFlashState *flash, int64_t typical_ns) {
    uint32_t spread = (flash->timed_operations++ * CFI_FLASH_DURATION_SPREAD_HASH) >> 16;
    uint32_t percent = CFI_FLASH_DURATION_PERCENT_MIN + spread % CFI_FLASH_DURATION_PERCENT_SPREAD;
    return typical_ns * percent / 100;
}

CFIFlashBlock *cfi_flash_part_find_block(CFIFlashPart *p, uint32_t offset) {
    offset -= p->offset;
    for (uint32_t i = 0; i < p->blocks_n; i++) {
        CFIFlashBlock *blk = &p->blocks[i];
        if (offset >= blk->offset && offset < blk->offset + blk->size)
            return blk;
    }
    g_assert_not_reached();
}

CFIFlashBlock *cfi_flash_efa_find_block(CFIFlashState *flash, uint32_t efa_offset) {
    for (uint32_t i = 0; i < flash->efa_blocks_n; i++) {
        CFIFlashBlock *blk = &flash->efa_blocks[i];
        if (efa_offset >= blk->offset && efa_offset < blk->offset + blk->size)
            return blk;
    }
    return NULL;
}

uint32_t cfi_flash_find_sector_size(CFIFlashPart *p, uint32_t offset) {
    offset -= p->offset;

    for (uint32_t i = 0; i < p->info->erase_regions_count; i++) {
        const CFIFlashEraseRegion *region = &p->info->erase_regions[i];
        if (offset >= region->offset && offset < region->offset + region->size)
            return region->sector;
    }

    g_assert_not_reached();
}

static void cfi_flash_writeback_schedule(CFIFlashState *flash) {
    if (!timer_pending(flash->writeback_timer))
        timer_mod(flash->writeback_timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + CFI_FLASH_WRITEBACK_DELAY_MS);
}

static void cfi_flash_part_mark_dirty(CFIFlashPart *p, uint32_t storage_offset, uint32_t size) {
    if (!p->flash->writable)
        return;

    uint32_t first_page = storage_offset / CFI_FLASH_WRITEBACK_PAGE_SIZE;
    uint32_t end_page = DIV_ROUND_UP(storage_offset + size, CFI_FLASH_WRITEBACK_PAGE_SIZE);
    bitmap_set(p->dirty_pages, first_page, end_page - first_page);
    cfi_flash_writeback_schedule(p->flash);
}

static void cfi_flash_side_file_mark_dirty(
    CFIFlashState *flash,
    CFIFlashDirtyRange *range,
    uint32_t offset,
    uint32_t size
) {
    if (!flash->writable)
        return;

    if (range->start == range->end) {
        range->start = offset;
        range->end = offset + size;
    } else {
        range->start = MIN(range->start, offset);
        range->end = MAX(range->end, offset + size);
    }
    cfi_flash_writeback_schedule(flash);
}

static void cfi_flash_side_file_save(
    CFIFlashState *flash,
    CFIFlashDirtyRange *range,
    int *fd,
    const char *path,
    const void *data,
    size_t total_size,
    const char *region
) {
    if (range->start == range->end)
        return;
    cfi_flash_save_file(flash, fd, path, data, total_size, range->start, range->end - range->start, region);
    *range = (CFIFlashDirtyRange) { };
}

static void cfi_flash_writeback_done(void *opaque, int ret) {
    CFIFlashWrite *write = opaque;
    CFIFlashState *flash = write->flash;
    g_free(write);
    flash->writeback_in_flight--;
    aio_wait_kick();
    if (ret < 0) {
        cfi_flash_error(flash, "Can't write to flash file: %d, %s", ret, strerror(-ret));
        exit(1);
    }
}

static void cfi_flash_part_writeback_start(CFIFlashPart *p) {
    uint32_t pages_n = DIV_ROUND_UP(p->size, CFI_FLASH_WRITEBACK_PAGE_SIZE);
    uint32_t page = find_first_bit(p->dirty_pages, pages_n);
    while (page < pages_n) {
        uint32_t end_page = find_next_zero_bit(p->dirty_pages, pages_n, page);
        bitmap_clear(p->dirty_pages, page, end_page - page);

        uint32_t storage_offset = page * CFI_FLASH_WRITEBACK_PAGE_SIZE;
        uint32_t size = MIN(end_page * CFI_FLASH_WRITEBACK_PAGE_SIZE, p->size) - storage_offset;
        CFIFlashWrite *write = g_new(CFIFlashWrite, 1);
        write->flash = p->flash;
        qemu_iovec_init_buf(&write->qiov, p->storage + storage_offset, size);
        p->flash->writeback_in_flight++;
        blk_aio_pwritev(p->flash->blk, p->flash->offset + p->offset + storage_offset, &write->qiov, 0,
            cfi_flash_writeback_done, write);

        page = find_next_bit(p->dirty_pages, pages_n, end_page);
    }
}

static void cfi_flash_writeback_start(CFIFlashState *flash) {
    for (uint32_t i = 0; i < flash->parts_n; i++)
        cfi_flash_part_writeback_start(flash->parts[i]);

    cfi_flash_side_file_save(flash, &flash->otp0_dirty, &flash->otp0_fd, flash->otp0_file, flash->otp0_data,
        flash->otp0.size, "OTP0");
    cfi_flash_side_file_save(flash, &flash->otp1_dirty, &flash->otp1_fd, flash->otp1_file, flash->otp1_data,
        flash->otp1.size, "OTP1");
    cfi_flash_side_file_save(flash, &flash->efa_dirty, &flash->efa_fd, flash->efa_file, flash->efa_storage,
        flash->efa_size, "EFA");
}

static void cfi_flash_writeback_expire(void *opaque) {
    CFIFlashState *flash = opaque;
    if (flash->writeback_in_flight > 0) {
        cfi_flash_writeback_schedule(flash);
        return;
    }
    cfi_flash_writeback_start(flash);
}

static void cfi_flash_vm_state_change(void *opaque, bool running, RunState _state) {
    CFIFlashState *flash = opaque;
    if (running)
        return;

    timer_del(flash->writeback_timer);
    AIO_WAIT_WHILE(NULL, flash->writeback_in_flight > 0);
    cfi_flash_writeback_start(flash);
    AIO_WAIT_WHILE(NULL, flash->writeback_in_flight > 0);
}

static void cfi_flash_data_write(CFIFlashPart *p, uint32_t offset, uint32_t value, uint32_t size) {
    uint8_t *data = p->storage;

    g_assert(offset >= p->offset && offset + size <= p->offset + p->size);
    offset -= p->offset;

    switch (size) {
        case 1:
            data[offset] &= value & 0xFF;
            break;

        case 2:
            data[offset] &= value & 0xFF;
            data[offset + 1] &= (value >> 8) & 0xFF;
            break;

        default:
            g_assert_not_reached();
    }

    cfi_flash_part_mark_dirty(p, offset, size);
}

uint32_t cfi_flash_array_read(CFIFlashPart *p, uint32_t offset, uint32_t size) {
    uint32_t value = 0;
    offset -= p->offset;
    for (uint32_t i = 0; i < size; i++)
        value |= (uint32_t) p->storage[offset + i] << (i * 8);
    return value;
}

CFIFlashResult cfi_flash_program(CFIFlashPart *p, CFIFlashBlock *blk, uint32_t offset, uint32_t value, uint32_t size) {
    if (blk->protected)
        return CFI_FLASH_PROTECTED;
    cfi_flash_data_write(p, offset, value, size);
    return CFI_FLASH_OK;
}

CFIFlashResult cfi_flash_erase_block(CFIFlashPart *p, CFIFlashBlock *blk) {
    if (blk->protected)
        return CFI_FLASH_PROTECTED;
    memset(p->storage + blk->offset, 0xFF, blk->size);
    cfi_flash_part_mark_dirty(p, blk->offset, blk->size);
    return CFI_FLASH_OK;
}

bool cfi_flash_block_is_blank(CFIFlashPart *p, CFIFlashBlock *blk) {
    const uint8_t *data = p->storage + blk->offset;

    for (uint32_t i = 0; i < blk->size; i++) {
        if (data[i] != 0xFF)
            return false;
    }
    return true;
}

bool cfi_flash_query_read(CFIFlashPart *p, uint16_t index, uint32_t *value) {
    const CFIFlashChip *chip = p->flash->chip;

    if (index >= CFI_ADDR && index < CFI_ADDR + chip->cfi_size) {
        *value = chip->cfi[index - CFI_ADDR];
        DEBUG_LOG(&p->flash->dbg, "<%d> CFI %02X: %02X\n", p->n, index, *value);
        return true;
    }
    if (index >= p->flash->pri_addr && index < p->flash->pri_addr + chip->pri_size) {
        *value = chip->pri[index - p->flash->pri_addr];
        DEBUG_LOG(&p->flash->dbg, "<%d> PRI %02X: %02X\n", p->n, index - p->flash->pri_addr, *value);
        return true;
    }
    return false;
}

CFIFlashResult cfi_flash_efa_read(CFIFlashState *flash, uint32_t efa_offset, uint32_t size, uint32_t *value) {
    if (efa_offset + size > flash->efa_size)
        return CFI_FLASH_OUT_OF_RANGE;
    *value = lduw_le_p(flash->efa_storage + efa_offset);
    return CFI_FLASH_OK;
}

CFIFlashResult cfi_flash_efa_program(CFIFlashState *flash, uint32_t efa_offset, uint64_t value, uint32_t size) {
    CFIFlashBlock *blk = cfi_flash_efa_find_block(flash, efa_offset);

    if (!blk || efa_offset + size > flash->efa_size)
        return CFI_FLASH_OUT_OF_RANGE;
    if (blk->protected)
        return CFI_FLASH_PROTECTED;

    bool changed = false;
    for (uint32_t i = 0; i < size; i++) {
        uint8_t old_value = flash->efa_storage[efa_offset + i];
        uint8_t programmed_value = value >> (i * 8);
        uint8_t new_value = old_value & programmed_value;
        flash->efa_storage[efa_offset + i] = new_value;
        if (old_value != new_value)
            changed = true;
    }
    if (changed)
        cfi_flash_side_file_mark_dirty(flash, &flash->efa_dirty, efa_offset, size);
    return CFI_FLASH_OK;
}

CFIFlashResult cfi_flash_efa_erase_block(CFIFlashState *flash, CFIFlashBlock *blk) {
    if (blk->protected)
        return CFI_FLASH_PROTECTED;

    bool changed = false;
    for (uint32_t i = 0; i < blk->size; i++) {
        if (flash->efa_storage[blk->offset + i] != 0xFF) {
            changed = true;
            break;
        }
    }
    memset(flash->efa_storage + blk->offset, 0xFF, blk->size);
    if (changed)
        cfi_flash_side_file_mark_dirty(flash, &flash->efa_dirty, blk->offset, blk->size);
    return CFI_FLASH_OK;
}

void cfi_flash_otp_program(CFIFlashState *flash, uint16_t *otp_data, uint32_t data_index, uint16_t value) {
    uint16_t old_value = otp_data[data_index];

    otp_data[data_index] &= value;
    if (otp_data[data_index] == old_value)
        return;
    uint32_t data_offset = data_index * sizeof(otp_data[0]);
    if (otp_data == flash->otp0_data) {
        cfi_flash_side_file_mark_dirty(flash, &flash->otp0_dirty, data_offset, sizeof(otp_data[0]));
    } else {
        cfi_flash_side_file_mark_dirty(flash, &flash->otp1_dirty, data_offset, sizeof(otp_data[0]));
    }
}

static uint64_t cfi_flash_io_read(void *opaque, hwaddr part_offset, uint32_t size) {
    CFIFlashPart *p = opaque;
    uint32_t offset = p->offset + part_offset;

    if (!p->read_array)
        return p->flash->cmdset->read(p, offset, size);

    uint32_t value = cfi_flash_array_read(p, offset, size);
    if (++p->mmio_array_reads > p->romd_threshold)
        cfi_flash_romd_map(p);
    return value;
}

static void cfi_flash_io_write(void *opaque, hwaddr part_offset, uint64_t value, uint32_t size) {
    CFIFlashPart *p = opaque;
    uint32_t offset = p->offset + part_offset;

    if (size == sizeof(uint32_t)) {
        hwaddr step = memory_bus_port_get_write_step(&p->flash->bus_port, offset);
        p->flash->cmdset->write(p, offset, extract64(value, 0, 16), sizeof(uint16_t));
        p->flash->cmdset->write(p, offset + step, extract64(value, 16, 16), sizeof(uint16_t));
    } else {
        p->flash->cmdset->write(p, offset, value, size);
    }
    cfi_flash_unmap_inactive_read_array(p);
}

static uint64_t cfi_flash_io_unaligned_read(void *opaque, hwaddr offset, uint32_t size) {
    // Native read
    if (size == 2 && (offset & 0x1) == 0)
        return cfi_flash_io_read(opaque, offset, 2);

    // Unaligned read
    uint32_t value = 0;
    if ((offset & 0x1) == 0) {
        for (uint32_t i = 0; i < size; i += 2)
            value |= cfi_flash_io_read(opaque, offset + i, 2) << (i * 8);
    } else {
        value |= (cfi_flash_io_read(opaque, offset - 1, 2) >> 8) & 0xFF;
        for (uint32_t i = 1; i < size; i += 2)
            value |= cfi_flash_io_read(opaque, offset + i + 1, 2) << (i * 8);
    }

    if (size < sizeof(value))
        value &= (1U << (size * 8)) - 1;
    // CFIFlashPart *p = (CFIFlashPart *) opaque;
    // DEBUG_LOG(&p->flash->dbg, "<%d> unaligned %08"PRIX64"[%d] = %08"PRIX64"\n", p->n, p->flash->offset + offset, size, value);
    return value;
}

static const MemoryRegionOps io_ops = {
    .read           = cfi_flash_io_unaligned_read,
    .write          = cfi_flash_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN
};

static bool fill_data_from_hex(uint8_t *dst, size_t max_size, const char *src_hex) {
    if (!src_hex)
        return true;

    size_t length = strlen(src_hex);

    if (!length)
        return true;

    if (length % 2 != 0)
        return false;

    if (length > max_size * 2)
        return false;

    for (size_t i = 0; i < length; i += 2) {
        uint8_t tmp[2];

        for (size_t j = 0; j < 2; j++) {
            char c = src_hex[i + j];
            if (c >= 'A' && c <= 'F') {
                tmp[j] = (c - 'A') + 0x0A;
            } else if (c >= 'a' && c <= 'f') {
                tmp[j] = (c - 'a') + 0x0A;
            } else if (c >= '0' && c <= '9') {
                tmp[j] = c - '0';
            } else {
                // Invalid hex
                return false;
            }
        }

        dst[i / 2] = (tmp[0] << 4) | tmp[1];
    }

    return true;
}

static void cfi_flash_load_file(CFIFlashState *flash, const char *path, void *data, size_t size, const char *region) {
    if (!path || !path[0])
        return;

    g_autofree char *contents = NULL;
    g_autoptr(GError) error = NULL;
    size_t contents_size = 0;
    if (!g_file_get_contents(path, &contents, &contents_size, &error)) {
        if (g_error_matches(error, G_FILE_ERROR, G_FILE_ERROR_NOENT))
            return;
        cfi_flash_error(flash, "Can't read %s file %s: %s", region, path, error->message);
        exit(1);
    }
    if (!contents_size)
        return;
    if (contents_size != size) {
        cfi_flash_error(flash, "Invalid %s file size: %s is %zu bytes, expected %zu",
            region, path, contents_size, size);
        exit(1);
    }

    memcpy(data, contents, size);
    DEBUG_LOG(&flash->dbg, "loaded %s from %s\n", region, path);
}

static void cfi_flash_save_file(
    CFIFlashState *flash,
    int *fd,
    const char *path,
    const void *data,
    size_t total_size,
    size_t offset,
    size_t size,
    const char *region
) {
    if (!path || !path[0] || !flash->writable)
        return;

    if (*fd < 0) {
        Error *error = NULL;
        *fd = qemu_create(path, O_WRONLY, 0644, &error);
        if (*fd < 0) {
            cfi_flash_error(flash, "Can't open %s file %s: %s", region, path, error_get_pretty(error));
            error_free(error);
            exit(1);
        }
        // The file may not exist yet, so materialize the whole region once.
        offset = 0;
        size = total_size;
    }

    if (lseek(*fd, offset, SEEK_SET) == (off_t) -1 ||
        qemu_write_full(*fd, (const uint8_t *) data + offset, size) != (ssize_t) size) {
        cfi_flash_error(flash, "Can't write %s file %s: %s", region, path, strerror(errno));
        exit(1);
    }
    DEBUG_LOG(&flash->dbg, "saved %s to %s [%08zX...%08zX]\n", region, path, offset, offset + size - 1);
}

static void cfi_flash_validate_region_file(
    CFIFlashState *flash,
    const char *path,
    bool has_region,
    const char *region
) {
    if (has_region || !path || !path[0])
        return;

    GStatBuf st;
    if (g_stat(path, &st) == 0 && st.st_size > 0) {
        cfi_flash_error(flash, "%s file %s has data, but this flash has no %s region", region, path, region);
        exit(1);
    }
}

static void cfi_flash_init_efa(CFIFlashState *flash) {
    for (uint32_t i = 0; i < flash->efa_erase_regions_n; i++) {
        const CFIFlashEraseRegion *region = &flash->efa_erase_regions[i];
        flash->efa_size += region->size;
        flash->efa_blocks_n += region->size / region->sector;
    }

    if (!flash->efa_size)
        return;

    flash->efa_storage = g_malloc(flash->efa_size);
    memset(flash->efa_storage, 0xFF, flash->efa_size);
    flash->efa_blocks = g_new0(CFIFlashBlock, flash->efa_blocks_n);

    uint32_t block_id = 0;
    for (uint32_t i = 0; i < flash->efa_erase_regions_n; i++) {
        const CFIFlashEraseRegion *region = &flash->efa_erase_regions[i];
        uint32_t blocks = region->size / region->sector;
        for (uint32_t j = 0; j < blocks; j++) {
            CFIFlashBlock *blk = &flash->efa_blocks[block_id++];
            blk->offset = region->offset + j * region->sector;
            blk->size = region->sector;
        }
    }

    DEBUG_LOG(&flash->dbg, "EFA 0x00000000 ... 0x%08X\n", flash->efa_size - 1);
}

static void cfi_flash_init_part(CFIFlashState *flash, const CFIFlashChipPart *part_info) {
    CFIFlashPart *p = g_malloc0(flash->cmdset->part_size);
    p->n = flash->parts_n;
    flash->parts = g_renew(CFIFlashPart *, flash->parts, flash->parts_n + 1);
    flash->parts[flash->parts_n++] = p;
    p->flash = flash;
    p->offset = part_info->offset;
    p->size = part_info->size;
    p->info = part_info;
    p->read_array = true;
    p->romd_threshold = CFI_FLASH_ROMD_THRESHOLD_MIN;

    char *name = g_strdup_printf("cfi-flash[%s][%d]", p->flash->name, p->n);
    memory_region_init_rom_device(&p->mem, OBJECT(p->flash->dev), &io_ops, p, name, p->size, NULL);
    memory_region_rom_device_set_romd(&p->mem, true);
    memory_region_add_subregion(&flash->mmio, p->offset, &p->mem);
    g_free(name);

    p->storage = memory_region_get_ram_ptr(&p->mem);
    p->dirty_pages = bitmap_new(DIV_ROUND_UP(p->size, CFI_FLASH_WRITEBACK_PAGE_SIZE));

    DEBUG_LOG(&p->flash->dbg, "<%d> hw partition 0x%08X ... 0x%08X\n",
        p->n, p->flash->offset + p->offset, p->flash->offset + p->offset + p->size - 1);

    if (flash->blk) {
        int ret = blk_pread(flash->blk, flash->offset + p->offset, p->size, p->storage, 0);
        if (ret < 0) {
            cfi_flash_error(flash, "failed to read the initial flash content [offset=%08X, size=%08X]",
                flash->offset + p->offset, p->size);
            exit(1);
        }
    } else {
        memset(p->storage, 0xFF, p->size);
    }

    p->blocks_n = 0;
    for (uint32_t i = 0; i < p->info->erase_regions_count; i++)
        p->blocks_n += p->info->erase_regions[i].size / p->info->erase_regions[i].sector;

    p->blocks = g_new0(CFIFlashBlock, p->blocks_n);

    uint32_t block_id = 0;
    uint32_t block_offset = 0;

    for (uint32_t i = 0; i < p->info->erase_regions_count; i++) {
        const CFIFlashEraseRegion *region = &p->info->erase_regions[i];
        uint32_t sectors = region->size / region->sector;
        for (uint32_t j = 0; j < sectors; j++) {
            p->blocks[block_id].offset = block_offset;
            p->blocks[block_id].size = region->sector;
            block_offset += region->sector;
            block_id++;
        }
    }
}

void cfi_query_skip(CFIQueryReader *r, uint32_t bytes) {
    if (r->pos > r->size || bytes > r->size - r->pos) {
        r->overrun = true;
        r->pos = r->size;
        return;
    }
    r->pos += bytes;
}

uint32_t cfi_query_read_le(CFIQueryReader *r, uint32_t bytes) {
    uint32_t start = r->pos;
    cfi_query_skip(r, bytes);
    if (r->overrun)
        return 0;

    uint32_t value = 0;
    for (uint32_t i = 0; i < bytes; i++)
        value |= (uint32_t) r->data[start + i] << (i * 8);
    return value;
}

static bool cfi_flash_decode_device_size(const CFIFlashChip *chip, uint32_t *size) {
    CFIQueryReader r = { .data = chip->cfi, .size = chip->cfi_size, .pos = CFI_DEVICE_SIZE - CFI_ADDR };
    uint32_t size_shift = cfi_query_read_le(&r, 1);
    if (r.overrun || size_shift >= 32)
        return false;

    *size = 1U << size_shift;
    return true;
}

static bool cfi_flash_decode_cfi(CFIFlashState *flash) {
    const CFIFlashChip *chip = flash->chip;
    CFIQueryReader r = { .data = chip->cfi, .size = chip->cfi_size };

    uint32_t magic = cfi_query_read_le(&r, 3);
    flash->algorithm = cfi_query_read_le(&r, 2);
    flash->pri_addr = cfi_query_read_le(&r, 2);
    r.pos = CFI_TYPICAL_TIMEOUTS - CFI_ADDR;
    uint32_t word_program_shift = cfi_query_read_le(&r, 1);
    uint32_t buffer_program_shift = cfi_query_read_le(&r, 1);
    uint32_t block_erase_shift = cfi_query_read_le(&r, 1);
    r.pos = CFI_WRITE_BUFFER_SIZE - CFI_ADDR;
    uint32_t write_buffer_shift = cfi_query_read_le(&r, 2);
    r.pos = CFI_ERASE_REGIONS - CFI_ADDR;
    uint32_t regions_n = cfi_query_read_le(&r, 1);
    if (r.overrun || magic != CFI_QUERY_MAGIC) {
        cfi_flash_error(flash, "invalid CFI query");
        return false;
    }
    if (!cfi_flash_decode_device_size(chip, &flash->size)) {
        cfi_flash_error(flash, "invalid CFI device size");
        return false;
    }
    if (word_program_shift >= 32 || buffer_program_shift >= 32 || block_erase_shift >= 32 ||
        write_buffer_shift >= 32) {
        cfi_flash_error(flash, "invalid CFI typical timeout or write buffer size");
        return false;
    }
    flash->word_program_typical_us = word_program_shift ? 1U << word_program_shift : 0;
    flash->buffer_program_typical_us = buffer_program_shift ? 1U << buffer_program_shift : 0;
    flash->block_erase_typical_ms = block_erase_shift ? 1U << block_erase_shift : 0;
    flash->write_buffer_size = write_buffer_shift ? 1U << write_buffer_shift : 0;

    flash->cfi_erase_regions = g_new(CFIFlashEraseRegion, regions_n);
    flash->cfi_erase_regions_n = regions_n;
    uint64_t regions_size = 0;
    for (uint32_t i = 0; i < regions_n; i++) {
        uint32_t blocks = cfi_query_read_le(&r, 2) + 1;
        uint32_t sector = cfi_query_read_le(&r, 2) * CFI_ERASE_SECTOR_UNIT;
        uint64_t size = (uint64_t) blocks * sector;
        flash->cfi_erase_regions[i] = (CFIFlashEraseRegion) { regions_size, size, sector };
        regions_size += size;
    }
    if (r.overrun) {
        cfi_flash_error(flash, "truncated CFI erase block regions");
        return false;
    }
    if (regions_size != flash->size) {
        cfi_flash_error(flash, "CFI erase block regions cover 0x%"PRIX64" bytes, device size is 0x%08X",
            regions_size, flash->size);
        return false;
    }
    return true;
}

static const CFIFlashCommandSet *cfi_flash_get_cmdset(uint16_t algorithm) {
    switch (algorithm) {
        case P_ID_INTEL_EXT:
        case P_ID_INTEL_STD:
        case P_ID_INTEL_PERFORMANCE:
            return &cfi_flash_intel_cmdset;
        case P_ID_AMD_STD:
            return &cfi_flash_amd_cmdset;
        default:
            return NULL;
    }
}

static bool cfi_flash_attach_drive(CFIFlashState *flash, Error **errp) {
    bool writable = blk_supports_write_perm(flash->blk);
    uint64_t perm = BLK_PERM_CONSISTENT_READ | (writable ? BLK_PERM_WRITE : 0);
    if (blk_set_perm(flash->blk, perm, BLK_PERM_ALL, errp) < 0)
        return false;

    int64_t drive_size = blk_getlength(flash->blk);
    if ((int64_t) flash->offset + flash->size > drive_size) {
        error_setg(errp, "drive size is 0x%08"PRIX64", the flash takes 0x%08X...0x%08X",
            drive_size, flash->offset, flash->offset + flash->size - 1);
        return false;
    }

    flash->writable = writable;
    return true;
}

static void cfi_flash_init_bus_port(CFIFlashState *flash) {
    static const char *const data_lines[MEMORY_BUS_DATA_LINES] = {
        "DQ0", "DQ1", "DQ2", "DQ3", "DQ4", "DQ5", "DQ6", "DQ7",
        "DQ8", "DQ9", "DQ10", "DQ11", "DQ12", "DQ13", "DQ14", "DQ15",
    };
    static const char *const address_lines[MEMORY_BUS_MAX_ADDRESS_LINES] = {
        "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7",
        "A8", "A9", "A10", "A11", "A12", "A13", "A14", "A15",
        "A16", "A17", "A18", "A19", "A20", "A21", "A22", "A23",
        "A24", "A25", "A26", "A27", "A28", "A29", "A30", "A31",
    };
    const MemoryBusPins pins = {
        .select = "CE",
        .write_enable = "WE",
        .output_enable = "OE",
        .data_lines = data_lines,
        .address_lines = address_lines,
        .address_lines_count = ctz64(memory_region_size(&flash->mmio) / sizeof(uint16_t)),
    };

    memory_bus_port_init(&flash->bus_port, flash->dev, "BUS", &flash->mmio, &pins);
}

static void cfi_flash_realize(DeviceState *dev, Error **errp) {
    CFIFlashState *flash = CFI_FLASH(dev);
    debug_channel_init_device(&flash->dbg, dev);
    flash->dev = dev;
    flash->name = dev->id;
    flash->otp0_fd = -1;
    flash->otp1_fd = -1;
    flash->efa_fd = -1;

    const CFIFlashChip *chip = cfi_flash_find_chip(flash->vid, flash->pid);
    if (!chip) {
        cfi_flash_error(flash, "unimplemented %04X:%04X:%04X:%04X", flash->vid, flash->pid[0], flash->pid[1],
            flash->pid[2]);
        exit(1);
    }

    flash->chip = chip;
    if (!cfi_flash_decode_cfi(flash))
        exit(1);
    flash->cmdset = cfi_flash_get_cmdset(flash->algorithm);
    if (!flash->cmdset) {
        cfi_flash_error(flash, "unsupported CFI command set %04X", flash->algorithm);
        exit(1);
    }
    if (!flash->cmdset->decode_pri(flash))
        exit(1);
    cfi_flash_validate_region_file(flash, flash->otp0_file, flash->otp0.size, "OTP0");
    cfi_flash_validate_region_file(flash, flash->otp1_file, flash->otp1.size, "OTP1");
    cfi_flash_validate_region_file(flash, flash->efa_file, flash->efa_erase_regions_n, "EFA");
    if (flash->blk && !cfi_flash_attach_drive(flash, errp))
        return;
    if (flash->writable) {
        flash->writeback_timer = timer_new_ms(QEMU_CLOCK_REALTIME, cfi_flash_writeback_expire, flash);
        qemu_add_vm_change_state_handler(cfi_flash_vm_state_change, flash);
    }

    DEBUG_LOG(&flash->dbg, "FLASH %04X:%04X:%04X:%04X, 0x%08X ... 0x%08X\n",
        flash->vid, flash->pid[0], flash->pid[1], flash->pid[2], flash->offset, flash->offset + flash->size - 1);

    char *mmio_name = g_strdup_printf("cfi-flash[%s]", flash->name);
    memory_region_init(&flash->mmio, OBJECT(flash->dev), mmio_name, flash->size);
    memory_region_set_fetch_kind(&flash->mmio, MEMORY_FETCH_NOR_FLASH);
    g_free(mmio_name);

    // OTP0
    if (flash->otp0.size > 0) {
        flash->otp0_data = g_new(uint16_t, flash->otp0.size / 2);
        memset(flash->otp0_data, 0xFF, flash->otp0.size);
        uint8_t *otp0_payload = (uint8_t *) flash->otp0_data + flash->otp0.lock_size;
        uint32_t otp0_payload_size = flash->otp0.size - flash->otp0.lock_size;
        if (flash->otp0.lock_size)
            flash->otp0_data[0] = (uint16_t) ~CFI_FLASH_OTP_FACTORY_LOCK;
        memcpy(otp0_payload, CFI_FLASH_FACTORY_SERIAL, MIN(sizeof(CFI_FLASH_FACTORY_SERIAL), flash->otp0.factory_size));

        if (!fill_data_from_hex(otp0_payload, otp0_payload_size, flash->hex_otp0_data)) {
            cfi_flash_error(flash, "Invalid OTP0 hex data: %s [max_size=%u, len=%zu]",
                flash->hex_otp0_data, otp0_payload_size, strlen(flash->hex_otp0_data) / 2);
            exit(1);
        }
    }

    // OTP1
    if (flash->otp1.size > 0) {
        flash->otp1_data = g_new(uint16_t, flash->otp1.size / 2);
        memset(flash->otp1_data, 0xFF, flash->otp1.size);

        uint8_t *otp1_payload = (uint8_t *) flash->otp1_data + flash->otp1.lock_size;
        uint32_t otp1_payload_size = flash->otp1.size - flash->otp1.lock_size;
        if (!fill_data_from_hex(otp1_payload, otp1_payload_size, flash->hex_otp1_data)) {
            cfi_flash_error(flash, "Invalid OTP1 hex data: %s [max_size=%u, len=%zu]",
                flash->hex_otp1_data, otp1_payload_size, strlen(flash->hex_otp1_data) / 2);
            exit(1);
        }
    }

    if (flash->otp0.size)
        cfi_flash_load_file(flash, flash->otp0_file, flash->otp0_data, flash->otp0.size, "OTP0");
    if (flash->otp1.size)
        cfi_flash_load_file(flash, flash->otp1_file, flash->otp1_data, flash->otp1.size, "OTP1");

    // Init hw partitions
    cfi_flash_init_efa(flash);
    if (flash->efa_size)
        cfi_flash_load_file(flash, flash->efa_file, flash->efa_storage, flash->efa_size, "EFA");
    for (uint32_t i = 0; i < flash->chip_parts_n; i++)
        cfi_flash_init_part(flash, &flash->chip_parts[i]);
    flash->cmdset->init(flash);

    sysbus_init_mmio(SYS_BUS_DEVICE(flash->dev), &flash->mmio);
    cfi_flash_init_bus_port(flash);
}

static void cfi_flash_device_reset(DeviceState *dev) {
    CFIFlashState *flash = CFI_FLASH(dev);

    flash->cmdset->reset(flash);
    for (uint32_t i = 0; i < flash->parts_n; i++) {
        CFIFlashPart *p = flash->parts[i];
        p->mmio_array_reads = 0;
        p->romd_threshold = CFI_FLASH_ROMD_THRESHOLD_MIN;
        cfi_flash_romd_map(p);
    }
}

void cfi_flash_error(CFIFlashState *flash, const char *format, ...) {
    g_autoptr(GString) s = g_string_new("");

    va_list args;
    va_start(args, format);
    g_string_append_vprintf(s, format, args);
    va_end(args);

    error_report("%s: %s", flash->name, s->str);
}

static const Property cfi_flash_properties[] = {
    DEFINE_PROP_DRIVE("drive", CFIFlashState, blk),
    DEFINE_PROP_UINT32("offset", CFIFlashState, offset, 0),

    DEFINE_PROP_UINT16("vid", CFIFlashState, vid, 0),
    DEFINE_PROP_UINT16("pid", CFIFlashState, pid[0], 0),
    DEFINE_PROP_UINT16("pid2", CFIFlashState, pid[1], 0),
    DEFINE_PROP_UINT16("pid3", CFIFlashState, pid[2], 0),
    DEFINE_PROP_BOOL("dyb-protected", CFIFlashState, dyb_protected, false),
    DEFINE_PROP_STRING("otp0-file", CFIFlashState, otp0_file),
    DEFINE_PROP_STRING("otp1-file", CFIFlashState, otp1_file),
    DEFINE_PROP_STRING("efa-file", CFIFlashState, efa_file),

    /* OTP0 Initial Data */
    DEFINE_PROP_STRING("otp0-data", CFIFlashState, hex_otp0_data),

    /* OTP1 Initial Data */
    DEFINE_PROP_STRING("otp1-data", CFIFlashState, hex_otp1_data),
};

static void cfi_flash_get_size(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    CFIFlashState *flash = CFI_FLASH(obj);
    const CFIFlashChip *chip = cfi_flash_find_chip(flash->vid, flash->pid);
    if (!chip) {
        error_setg(errp, "unimplemented %04X:%04X:%04X:%04X", flash->vid, flash->pid[0], flash->pid[1],
            flash->pid[2]);
        return;
    }

    uint32_t size;
    if (!cfi_flash_decode_device_size(chip, &size)) {
        error_setg(errp, "invalid CFI device size");
        return;
    }
    visit_type_uint32(v, name, &size, errp);
}

static void cfi_flash_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, cfi_flash_properties);
    device_class_set_legacy_reset(dc, cfi_flash_device_reset);
    dc->realize = cfi_flash_realize;
    set_bit(DEVICE_CATEGORY_STORAGE, dc->categories);
    object_class_property_add(klass, "size", "uint32", &uint32_type_info, cfi_flash_get_size, NULL, NULL, NULL);
}

static const TypeInfo cfi_flash_info = {
    .name           = TYPE_CFI_FLASH,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(CFIFlashState),
    .class_init     = cfi_flash_class_init,
};

static void cfi_flash_register_types(void) {
    type_register_static(&cfi_flash_info);
}
type_init(cfi_flash_register_types)
