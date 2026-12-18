/* Copyright (c) 2026 Conte Audio Lab */
/* Chord mode (chord.h). A note's degree is the scale's step at or below it (a key outside the scale plays the degree
 * under it); the chord stacks scale steps from that degree, an octave being 7 steps. */
#include "chord.h"

#include "mx_libc.h"

const char *const CHORD_SCALE_NAME[CHORD_NSCALE] = {"MAJOR",     "MINOR",     "DORIAN",       "PHRYGIAN",
                                                    "LYDIAN",    "MIXOLYDIAN", "HARM MINOR",  "MEL MINOR",
                                                    "PARALLEL MAJ", "PARALLEL MIN"};
const char *const CHORD_TYPE_NAME[CHORD_NTYPE] = {"TRIAD", "SEVENTH", "NINTH", "ELEVENTH", "ADD 9",
                                                  "SIXTH", "SUS 2",   "SUS 4", "POWER",    "FOURTHS"};
const char *const CHORD_VOICING_NAME[CHORD_NVOICING] = {"CLOSE", "1ST INV", "2ND INV", "OPEN", "BASS", "AUTO"};

static const uint8_t SCALE[CHORD_NSCALE][7] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10},
    {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 11}, {0, 2, 3, 5, 7, 9, 11},
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10},
};

/* the steps a chord stacks from its degree; 0xFF ends it */
static const uint8_t SHAPE[CHORD_NTYPE][6] = {
    {0, 2, 4, 0xFF},       {0, 2, 4, 6, 0xFF}, {0, 2, 4, 6, 8, 0xFF}, {0, 2, 4, 6, 8, 10}, {0, 2, 4, 8, 0xFF},
    {0, 2, 4, 5, 0xFF},    {0, 1, 4, 0xFF},    {0, 3, 4, 0xFF},       {0, 4, 7, 0xFF},     {0, 3, 6, 0xFF},
};

void chord_defaults(chord_cfg_t *c)
{
    c->key = 0;
    c->scale = CHORD_MAJOR;
    c->type = CHORD_TRIAD;
    c->voicing = CHORD_CLOSE;
}

int chord_cfg_valid(const chord_cfg_t *c)
{
    return c->key < 12 && c->scale < CHORD_NSCALE && c->type < CHORD_NTYPE && c->voicing < CHORD_NVOICING;
}

static void sort(int *v, int n)
{
    int i, j;
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && v[j - 1] > v[j]; j--) {
            int t = v[j];
            v[j] = v[j - 1];
            v[j - 1] = t;
        }
}

static int mean(const int *v, int n)
{
    int i, s = 0;
    for (i = 0; i < n; i++)
        s += v[i];
    return (s + n / 2) / n;
}

static void raise_lowest(int *v, int n, int k)   /* the k lowest an octave up: the k-th inversion */
{
    int i;
    for (i = 0; i < k; i++)
        v[i] += 12;
    sort(v, n);
}

/* AUTO: of the inversions, an octave down or not, the one nearest the last chord (else where the key is) */
static void nearest(int *v, int n, int center, int note)
{
    int best[CHORD_MAX], w[CHORD_MAX], r, o, i, d, bd = 1 << 30;
    int target = center ? (center + note + 5) / 2 : note + 4;   /* led by the last chord, kept near the hand */
    for (r = 0; r < n; r++)
        for (o = -12; o <= 0; o += 12) {
            for (i = 0; i < n; i++)
                w[i] = v[i] + o;
            raise_lowest(w, n, r);
            d = mean(w, n) - target;
            d = d < 0 ? -d : d;
            if (d < bd) {
                bd = d;
                memcpy(best, w, sizeof(int) * (unsigned)n);
            }
        }
    memcpy(v, best, sizeof(int) * (unsigned)n);
}

/* a note's degree, the one at or below it, and the tonic under it */
static int degree(const chord_cfg_t *c, int note, int *tonic)
{
    const uint8_t *sc = SCALE[c->scale < CHORD_NSCALE ? c->scale : 0];
    int par = c->scale == CHORD_PAR_MAJOR || c->scale == CHORD_PAR_MINOR, deg = 6;
    int rel = par ? 0 : ((note - c->key) % 12 + 12) % 12;
    while (sc[deg] > rel)
        deg--;
    *tonic = note - rel;
    return deg;
}

int chord_root(const chord_cfg_t *c, int note)
{
    int tonic, deg = degree(c, note, &tonic);
    return tonic + SCALE[c->scale < CHORD_NSCALE ? c->scale : 0][deg];
}

int chord_build(const chord_cfg_t *c, int note, int center, uint8_t *out)
{
    const uint8_t *sc = SCALE[c->scale < CHORD_NSCALE ? c->scale : 0];
    const uint8_t *sh = SHAPE[c->type < CHORD_NTYPE ? c->type : 0];
    int tonic, deg = degree(c, note, &tonic), v[CHORD_MAX], n = 0, i, k = 0;
    for (i = 0; i < 6 && sh[i] != 0xFF; i++) {
        int d = deg + sh[i];
        v[n++] = tonic + 12 * (d / 7) + sc[d % 7];
    }
    switch (c->voicing) {
    case CHORD_INV1: raise_lowest(v, n, 1); break;
    case CHORD_INV2: raise_lowest(v, n, n > 2 ? 2 : 1); break;
    case CHORD_OPEN:                               /* every other note from the second an octave up */
        for (i = 1; i < n; i += 2)
            v[i] += 12;
        sort(v, n);
        break;
    case CHORD_BASS:
        v[n] = v[0] - 12;
        n++;
        sort(v, n);
        break;
    case CHORD_AUTO: nearest(v, n, center, note); break;
    default: break;
    }
    for (i = 0; i < n; i++)
        if (v[i] >= 0 && v[i] <= 127 && (k == 0 || v[i] != out[k - 1]))
            out[k++] = (uint8_t)v[i];
    return k;
}

void chord_init(chord_t *ch, chord_emit_fn emit, void *ctx)
{
    memset(ch, 0, sizeof *ch);
    chord_defaults(&ch->cfg);
    ch->emit = emit;
    ch->ctx = ctx;
}

static void release(chord_t *ch, int note)
{
    int i;
    for (i = 0; i < ch->n[note]; i++) {
        int o = ch->out[note][i];
        if (ch->count[o] && !--ch->count[o])
            ch->emit(ch->ctx, o, 0);
    }
    ch->n[note] = 0;
}

void chord_note(chord_t *ch, int note, int velocity)
{
    int i, k;
    if (note < 0 || note > 127)
        return;
    if (ch->n[note])                               /* what this note started ends first (its off, or a repeat) */
        release(ch, note);
    else if (!velocity)
        ch->emit(ch->ctx, note, 0);                /* a note from before this started */
    if (!velocity)
        return;
    if (ch->on) {
        k = chord_build(&ch->cfg, note, ch->center, ch->out[note]);
        if (ch->cfg.voicing == CHORD_AUTO && k) {
            int s = 0;
            for (i = 0; i < k; i++)
                s += ch->out[note][i];
            ch->center = (s + k / 2) / k;
        }
    } else {
        ch->out[note][0] = (uint8_t)note;
        k = 1;
    }
    ch->n[note] = (uint8_t)k;
    for (i = 0; i < k; i++) {
        int o = ch->out[note][i];
        if (ch->count[o]++)                        /* held by another chord too: struck again */
            ch->emit(ch->ctx, o, 0);
        ch->emit(ch->ctx, o, velocity);
    }
}

void chord_clear(chord_t *ch)
{
    int i;
    for (i = 0; i < 128; i++)
        if (ch->n[i])
            release(ch, i);
    memset(ch->count, 0, sizeof ch->count);
    ch->center = 0;
}
