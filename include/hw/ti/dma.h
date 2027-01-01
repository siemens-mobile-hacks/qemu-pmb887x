/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qom/object.h"

#define TYPE_TI_DMA "ti-dma"
OBJECT_DECLARE_SIMPLE_TYPE(TiDma, TI_DMA)

/*
 * SPRU674 section 4: the LCD channel of the system DMA feeds the FIFO of the LCD controller with 16-bit words
 * from the frame buffers.
 */

/**
 * ti_dma_lcd_start: Restart the LCD channel at the top address of frame buffer 1, as the LCD controller does
 * when it is enabled.
 */
void ti_dma_lcd_start(TiDma *p);

/**
 * ti_dma_lcd_read: Read the next @count words of the LCD channel into @data.
 */
void ti_dma_lcd_read(TiDma *p, uint16_t *data, size_t count);
