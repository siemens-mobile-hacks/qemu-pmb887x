#pragma once
#include "qemu/osdep.h"
#include "hw/arm/pmb887x/mod.h"

struct pmb887x_mmci_t;

void pmb887x_mmci_clc_guard_mci(struct pmb887x_mmci_t *p, DebugChannel *dbg, MemoryRegion *mci_mmio);
