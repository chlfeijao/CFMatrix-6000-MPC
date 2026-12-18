/* Copyright (c) 2026 Conte Audio Lab */
/* The main screen, in the language of the owner's editor drawing: section titles on blue bars, the green segment
 * display, knobs with their scales, red LEDs. Drawn from a mainscr_t, in parts so that a change redraws only its own. */
#pragma once
#include <stdint.h>

#define PANEL_DISPLAY_LEN 13             /* the display's characters */
typedef struct {
    char display[PANEL_DISPLAY_LEN + 2]; /* (a point takes no place of its own) */
    const char *title;                   /* over the display */
    const char *bar;                     /* on its blue bar */
    struct {
        const char *name;
        int16_t value, lo, hi;
    } knob[4];
    int8_t turned;                       /* the knob being turned, -1 none */
    uint8_t voices;                      /* a bit a sounding voice */
    int8_t octave;
    uint8_t load;                        /* per cent */
    uint8_t ble;                         /* Bluetooth connected */
} mainscr_t;

enum { PANEL_HEAD = 1, PANEL_KNOBS = 2, PANEL_FOOT = 4, PANEL_ALL = 7 };
#define PANEL_KNOBS_Y 96                 /* the parts' first rows: the head's is 0, the foot ends the screen */
#define PANEL_FOOT_Y 208

/* the pieces the other pages share (ui/pages.c), into the band gfx_band set: the top part (a title, its blue bar, the
 * green display) and a section's frame */
#define PANEL_C_BG 0x10A2u
void panel_head(const char *title, const char *bar, const char *text);
void panel_section(int x, int y, int w, int h);
void panel_led(int x, int y, int on);    /* red, 8 x 8 */

int panel_changed(const mainscr_t *a, const mainscr_t *b);          /* the parts that differ, PANEL_ bits */
void panel_draw(uint16_t *px, int y0, int h, const mainscr_t *p); /* rows y0 .. y0 + h - 1 into px (GFX_W wide) */
