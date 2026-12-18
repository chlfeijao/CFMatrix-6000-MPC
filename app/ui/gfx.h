/* Copyright (c) 2026 Conte Audio Lab */
/* Band drawing for the 240 x 240 screen (ui/gfx.c). */
#pragma once
#include <stdint.h>

#define GFX_W 240
#define GFX_H 240
#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

void gfx_band(uint16_t *px, int y0, int h);   /* draw into rows y0 .. y0 + h - 1 of px (GFX_W wide) */
int gfx_band_hits(int y, int h);               /* rows y .. y + h - 1 touch the band */
void gfx_pixel(int x, int y, uint16_t c);
void gfx_rect(int x, int y, int w, int h, uint16_t c);
void gfx_frame(int x, int y, int w, int h, uint16_t c);
void gfx_line(int x0, int y0, int x1, int y1, uint16_t c);
uint16_t gfx_mix(uint16_t a, uint16_t b, int t256);
int gfx_text(int x, int y, const char *s, uint16_t c, int scale);   /* 5 x 7 glyphs, 6 x scale a character */
void gfx_lcd(int x, int y, const char *s, int n, uint16_t on, uint16_t off, int dot);   /* n LCD cells */
int gfx_text_w(const char *s, int scale);
void gfx_text_center(int cx, int y, const char *s, uint16_t c, int scale);
void gfx_text_right(int rx, int y, const char *s, uint16_t c, int scale);
void gfx_seg7(int x, int y, int w, int h, int glyph, uint16_t on, uint16_t off);   /* glyph 0..9, '-', ' ' */
