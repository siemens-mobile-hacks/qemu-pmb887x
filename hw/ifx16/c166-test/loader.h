/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_C166_TEST_LOADER_H
#define HW_IFX16_C166_TEST_LOADER_H

#include "system/memory.h"

/*
 * Loads an ELF or Intel HEX image into the external RAM. Data segments of an
 * ELF also go to the data space, where internal memory can hide the RAM.
 */
bool c166_test_load_image(const char *filename, MemoryRegion *ram, Error **errp);

#endif
