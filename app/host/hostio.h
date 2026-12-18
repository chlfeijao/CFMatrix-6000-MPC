/* Copyright (c) 2026 Conte Audio Lab */
/* The host tools' files: WAV and PNG writers. */
#pragma once
#include <stdint.h>

int wav_write(const char *path, const float *x, uint32_t n, uint32_t rate);         /* mono 16-bit */
int wav_write_lr(const char *path, const float *l, const float *r, uint32_t n, uint32_t rate);   /* stereo */
int png_write_rgb565(const char *path, const uint16_t *px, int w, int h, int scale);
