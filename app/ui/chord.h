/* Copyright (c) 2026 Conte Audio Lab */
/* Chord mode (ui/chord.c): one key, a whole chord. A key and a scale give each key its degree; the chord is that
 * degree's, stacked in the scale (a triad, a seventh, ... fourths), then voiced. The PARALLEL scales give every key
 * the same shape on its own root. Portable and audio-thread only: the app (ui/aj_app.c) feeds it the keys' notes and
 * gets the chord's back through `emit`; off, a note passes as itself. */
#pragma once
#include <stdint.h>

enum { CHORD_MAJOR, CHORD_MINOR, CHORD_DORIAN, CHORD_PHRYGIAN, CHORD_LYDIAN, CHORD_MIXOLYDIAN, CHORD_HARM_MINOR,
       CHORD_MEL_MINOR, CHORD_PAR_MAJOR, CHORD_PAR_MINOR, CHORD_NSCALE };
enum { CHORD_TRIAD, CHORD_SEVENTH, CHORD_NINTH, CHORD_ELEVENTH, CHORD_ADD9, CHORD_SIXTH, CHORD_SUS2, CHORD_SUS4,
       CHORD_POWER, CHORD_FOURTHS, CHORD_NTYPE };
enum { CHORD_CLOSE, CHORD_INV1, CHORD_INV2, CHORD_OPEN, CHORD_BASS, CHORD_AUTO, CHORD_NVOICING };
#define CHORD_MAX 7            /* notes a chord: an eleventh's six, and the bass under it */

typedef struct {
    uint8_t key;               /* the tonic, 0 C .. 11 B */
    uint8_t scale, type, voicing;
} chord_cfg_t;

typedef void (*chord_emit_fn)(void *ctx, int note, int velocity);   /* velocity 0: note off */

typedef struct {
    chord_cfg_t cfg;
    int on;
    uint8_t n[128];            /* the notes each note in sounds (0: none held) */
    uint8_t out[128][CHORD_MAX];
    uint8_t count[128];        /* the chords holding each note out */
    int center;                /* AUTO: where the last chord sat (its mean note), 0 none yet */
    chord_emit_fn emit;
    void *ctx;
} chord_t;

extern const char *const CHORD_SCALE_NAME[CHORD_NSCALE];
extern const char *const CHORD_TYPE_NAME[CHORD_NTYPE];
extern const char *const CHORD_VOICING_NAME[CHORD_NVOICING];

void chord_defaults(chord_cfg_t *c);
int chord_cfg_valid(const chord_cfg_t *c);
int chord_root(const chord_cfg_t *c, int note);        /* the root of the chord a note plays, the degree's */
/* the chord a note plays: its notes, low to high, into out (CHORD_MAX); returns how many. center: AUTO's last mean */
int chord_build(const chord_cfg_t *c, int note, int center, uint8_t *out);
void chord_init(chord_t *ch, chord_emit_fn emit, void *ctx);
void chord_note(chord_t *ch, int note, int velocity);   /* velocity 0: off (what that note started ends) */
void chord_clear(chord_t *ch);                         /* every note it sounds off */
