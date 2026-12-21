/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "brom.h"
#include "brom-data.h"

const uint8_t *pmb887x_brom_find(const Pmb887xChip *chip, uint32_t revision, size_t *size) {
    if (chip == &pmb8875_chip) {
        *size = sizeof(pmb8875_brom);
        return pmb8875_brom;
    }
    if (revision == 0) {
        *size = sizeof(pmb8876_brom_r0);
        return pmb8876_brom_r0;
    }
    if (revision >= 17) {
        *size = sizeof(pmb8876_brom_r17);
        return pmb8876_brom_r17;
    }
    *size = sizeof(pmb8876_brom_r16);
    return pmb8876_brom_r16;
}
