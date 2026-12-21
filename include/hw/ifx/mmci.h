/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "qemu/osdep.h"
#include "hw/ifx/mod.h"

struct IfxMmci;

void ifx_mmci_clc_guard_mci(struct IfxMmci *p, DebugChannel *dbg, MemoryRegion *mci_mmio);
