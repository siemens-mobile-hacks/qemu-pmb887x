/*
 * QEMU physical memory interfaces (target independent).
 *
 *  Copyright (c) 2003 Fabrice Bellard
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef QEMU_SYSTEM_PHYSMEM_H
#define QEMU_SYSTEM_PHYSMEM_H

#include "exec/hwaddr.h"
#include "system/ramlist.h"

/**
 * physical_memory_map: Map guest physical memory region into host virtual
 *                      address.
 *
 * Map a memory region from the legacy global #address_space_memory address
 * space. May return %NULL and set *@plen to zero(0), if resources needed to
 * perform the mapping are exhausted.
 *
 * @addr: address within that address space
 * @len: pointer to length of buffer; updated on return
 * @is_write: whether the translation operation is for write
 */
void *physical_memory_map(hwaddr addr, hwaddr *plen, bool is_write);

/**
 * physical_memory_unmap: Unmaps a memory region previously mapped by
 *                        physical_memory_map()
 *
 * @buffer: host pointer as returned by physical_memory_map()
 * @len: buffer length as returned by physical_memory_map()
 * @is_write: whether the translation operation is for write
 * @access_len: amount of data actually transferred
 */
void physical_memory_unmap(void *buffer, hwaddr len,
                           bool is_write, hwaddr access_len);

/**
 * physical_memory_read: Read from the legacy global address space.
 *
 * This function access the legacy global #address_space_memory address
 * space and does not say whether the operation succeeded or failed.
 *
 * @addr: address within the legacy global address space
 * @buf: buffer with the data transferred
 * @len: length of the data transferred
 */
void physical_memory_read(hwaddr addr, void *buf, hwaddr len);

/**
 * physical_memory_write: Write to the legacy global address space.
 *
 * This function access the legacy global #address_space_memory address
 * space and does not say whether the operation succeeded or failed.
 *
 * @addr: address within the legacy global address space
 * @buf: buffer with the data transferred
 * @len: the number of bytes to write
 */
void physical_memory_write(hwaddr addr, const void *buf, hwaddr len);

#define DIRTY_CLIENTS_ALL     ((1 << DIRTY_MEMORY_NUM) - 1)
#define DIRTY_CLIENTS_NOCODE  (DIRTY_CLIENTS_ALL & ~(1 << DIRTY_MEMORY_CODE))

bool physical_memory_get_dirty_flag(ram_addr_t addr, unsigned client);

bool physical_memory_is_clean(ram_addr_t addr);

uint8_t physical_memory_range_includes_clean(ram_addr_t start,
                                             ram_addr_t length,
                                             uint8_t mask);

void physical_memory_set_dirty_flag(ram_addr_t addr, unsigned client);

void physical_memory_set_dirty_range(ram_addr_t start, ram_addr_t length,
                                     uint8_t mask);

/*
 * Contrary to physical_memory_sync_dirty_bitmap() this function returns
 * the number of dirty pages in @bitmap passed as argument. On the other hand,
 * physical_memory_sync_dirty_bitmap() returns newly dirtied pages that
 * weren't set in the global migration bitmap.
 */
uint64_t physical_memory_set_dirty_lebitmap(unsigned long *bitmap,
                                            ram_addr_t start,
                                            ram_addr_t pages);

void physical_memory_dirty_bits_cleared(ram_addr_t start, ram_addr_t length);

uint64_t physical_memory_test_and_clear_dirty(ram_addr_t start,
                                              ram_addr_t length,
                                              unsigned client,
                                              unsigned long *bmap);

typedef struct PhysMemWriteGuard {
    ram_addr_t start;
    ram_addr_t length;
    void (*fn)(void *opaque);
    void *opaque;
    QLIST_ENTRY(PhysMemWriteGuard) next;
} PhysMemWriteGuard;

/**
 * physical_memory_guard_writes: call a function before writes to RAM
 * @guard: zero-initialized or previously used guard of the caller
 * @as: address space of the range
 * @addr: first byte of the range in @as
 * @length: length of the range
 * @fn: called before a CPU store or a device write into the range lands,
 *      once: the guard is removed first
 * @opaque: argument of @fn
 *
 * The DIRTY_MEMORY_GUARD bits of the pages of the range are cleared, so CPU
 * stores to them take the TLB notdirty slow path; this walks the TLBs only if
 * a page was dirty.  Writes through a pointer from address_space_map() or
 * probe_access*(), address_space_st*(), the cached and the ROM write paths
 * are not seen.  Called with the BQL held.
 *
 * Returns: false, leaving @guard removed, without qemu_virtual_timers_on_vcpu,
 * while a guard callback runs (the write that fired it lands only after the
 * callback), or when the range is empty or not directly writable RAM of one
 * fixed-size RAMBlock.
 */
bool physical_memory_guard_writes(PhysMemWriteGuard *guard, AddressSpace *as,
                                  hwaddr addr, hwaddr length,
                                  void (*fn)(void *opaque), void *opaque);

/**
 * physical_memory_unguard_writes: remove a write guard
 * @guard: the guard
 *
 * Leaves the dirty bits as they are: a store then dirties its page on the
 * slow path without calling anything.
 */
void physical_memory_unguard_writes(PhysMemWriteGuard *guard);

/**
 * physical_memory_handle_write_guards: fire the guards a write reaches
 * @addr: the first byte of the write
 * @length: the length of the write
 *
 * Calls the write guards that the write reaches, with the BQL held.
 *
 * Returns: whether another guard still covers a page of the write: a CPU
 * store then must not mark the page dirty for DIRTY_MEMORY_GUARD.
 */
bool physical_memory_handle_write_guards(ram_addr_t addr, ram_addr_t length);

DirtyBitmapSnapshot *
physical_memory_snapshot_and_clear_dirty(MemoryRegion *mr, hwaddr offset,
                                         hwaddr length, unsigned client);

bool physical_memory_snapshot_get_dirty(DirtyBitmapSnapshot *snap,
                                        ram_addr_t start,
                                        ram_addr_t length);
int ram_block_rebind(Error **errp);

#endif
