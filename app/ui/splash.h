/* Copyright (c) 2026 Conte Audio Lab */
/* The boot screen (fm1-base's APP_SPLASH), after the owner's drawing: the blue bar, the M-Vave Matrix 6000 lettering,
 * the matrix's diagram and the boot's state. */
#pragma once
#include <stdint.h>

enum { SPLASH_BOOTING, SPLASH_READY, SPLASH_LOADING };
#define SPLASH_STATE_Y 196               /* the rows from here down are all that the state changes */

/* rows y0 .. y0 + h - 1 into px (GFX_W wide); progress 0 .. 256 fills the bar while booting or loading; version "1.0", 8
 * characters at most */
void splash_draw(uint16_t *px, int y0, int h, int state, int progress, const char *version);
