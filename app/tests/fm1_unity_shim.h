/* Copyright (c) 2026 Conte Audio Lab */
/* For a syntax check of app.c outside fm1-base's unity build (tests/check_app.sh): what the unity build has in scope
 * before app.c (device/gfx.c, announce.c, lib/touch.h), declared from their documented interfaces. */
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "touch.h"
typedef struct felucca_font felucca_font_t;
extern const felucca_font_t FONT_B, FONT_XS;
#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu
extern uint16_t pal[5];
#define C_GRAY pal[2]
extern uint16_t cv_px[];
void cv_begin(uint32_t w, uint32_t h, uint16_t bg);
void cv_blit(uint32_t x, uint32_t y);
void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
int32_t cv_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c);
uint16_t swap16(uint32_t c);
void palette_set(uint32_t i);
void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c);
int ann_on(void);
void ann_say(const char *s, int a, int b);
void ann_tick(uint32_t ms);
#define ANN_NOW 1
#ifndef FM1B_BUILD
#define FM1B_BUILD 0u      /* the build id fm1-base's build passes with -D */
#endif
