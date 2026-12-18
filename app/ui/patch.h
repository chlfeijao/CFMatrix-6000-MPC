/* Copyright (c) 2026 Conte Audio Lab */
/* The patch's parameters on the FM-1: the sections EDIT, ENV, LFO and FX open, their values turned, the SysEx that
 * tells the OS, and their drawing. Portable: app.c keeps the values equal to the OS's edit buffer. */
#pragma once
#include <stdint.h>

#define PATCH_N 134                      /* the SysEx's bytes, 0-7 the name (which the instrument does not keep) */
#define PATCH_FIRST 8
#define PATCH_MATRIX 104                 /* ten connections of source, amount, destination */
#define PATCH_MODS 10
#define PATCH_ENV1_DECAY 52
#define PATCH_ENV1_SUSTAIN 53
#define PATCH_ENV2_DELAY 59

/* EDIT steps through the first five, ENV and LFO through theirs */
enum { PG_DCO1, PG_DCO2, PG_VCF, PG_VOICE, PG_TRACK, PG_ENV1, PG_ENV2, PG_ENV3, PG_LFO1, PG_LFO2, PG_MATRIX, NPG };

typedef struct {
    uint8_t group;                       /* PG_ */
    uint8_t row[NPG];                    /* each one's chosen row */
    int8_t v[PATCH_N];                   /* the values, signed ones as such */
    char name[16];                       /* the patch's number and name, for the heading's bar */
} patch_t;

void patch_select(patch_t *p, int delta);                    /* SELECT: the row */
/* K1 .. K4 (0 .. 3: the section's first four rows; in the matrix the row's source, amount, destination) or -1 ALGO
 * (the row's value): the byte to tell the OS about (a connection by its first), or -1 nothing changed */
int patch_turn(patch_t *p, int knob, int delta);
/* the SysEx for that byte into m (9 bytes hold it), and its length. ENV 1's sustain has none: the 1.11 OS takes its
 * parameter 53 for ENV 2's amplitude. Its byte goes into the edit buffer by hand, and this message (ENV 1's decay, as it
 * is) makes the OS take it up */
int patch_message(const patch_t *p, int byte, uint8_t *m);
uint32_t patch_pace(int byte);               /* ms to leave the OS for an edit of it */
void patch_value(const patch_t *p, char *name, char *value); /* the chosen row in words (24 bytes each) */
const char *patch_title(const patch_t *p);
void patch_draw(const patch_t *p, int y, int h);             /* the rows, into the band gfx_band set */
