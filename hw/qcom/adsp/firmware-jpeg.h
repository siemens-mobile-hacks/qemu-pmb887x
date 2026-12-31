/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

typedef struct AdspJpegDecoder AdspJpegDecoder;

/*
 * The program that turns the quantized coefficients of a JPEG picture into pixels.
 * The ARM decodes the Huffman codes and passes the picture strip by strip.
 */
AdspJpegDecoder *adsp_jpeg_decoder_new(QcomAdsp *dsp);
void adsp_jpeg_decoder_free(AdspJpegDecoder *decoder);

void adsp_jpeg_decoder_start(AdspJpegDecoder *decoder);
void adsp_jpeg_decoder_stop(AdspJpegDecoder *decoder);
void adsp_jpeg_decoder_execute_command(AdspJpegDecoder *decoder, uint16_t command, const uint16_t *params);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void adsp_jpeg_decoder_pause(AdspJpegDecoder *decoder);
void adsp_jpeg_decoder_resume(AdspJpegDecoder *decoder);
