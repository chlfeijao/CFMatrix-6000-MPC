/* Copyright (c) 2026 Conte Audio Lab */
/* The Euclidean sequencer (ui/seq.c): four tracks, each spreading PULSES notes as evenly as they go over STEPS steps,
 * turned by ROTATE, on a note of its own. Each track loops its own length (polymeter). It counts 24 ticks a beat, at
 * the instrument's tempo or at MIDI clock's, and while it runs on its own tempo it hands its ticks on (`tick_out`) so
 * that the arpeggiator plays in time with it. While it runs a key sets the pattern's key (C plays it as written;
 * the key's octave does not count) and OCT- / OCT+ its octave. Portable and audio-thread only, as the
 * arpeggiator. */
#pragma once
#include <stdint.h>

#define SEQ_TRACKS 4
#define SEQ_STEPS_MAX 32
#define SEQ_OCTAVE_MAX 4      /* octaves either way */

typedef struct {
    uint8_t steps, pulses, rotate, note;   /* 1..32, 0..steps, 0..steps-1, MIDI note */
} seq_track_t;

typedef struct {
    seq_track_t t[SEQ_TRACKS];
    uint8_t div, gate;                     /* the arpeggiator's divisions (arp.h); % of a step */
} seq_cfg_t;

typedef void (*seq_emit_fn)(void *ctx, int note, int velocity);   /* velocity 0: note off */
typedef void (*seq_tick_fn)(void *ctx);

typedef struct {
    seq_cfg_t cfg;
    int running;
    seq_emit_fn emit;
    seq_tick_fn tick_out;
    void *ctx;
    uint32_t phase;            /* + bpm x 24 a sample; a tick at 60 x ARP_RATE */
    int ticks;                 /* within the beat, 0..23 */
    int restart;               /* just started: the first tick at once */
    uint32_t count;            /* steps played since the start: track t is on step count % steps */
    int key, octave;           /* the transposition: key 0..11 semitones up from C, octave -4..+4 (0, 0 at a start) */
    int sounding[SEQ_TRACKS];  /* -1 none */
    uint32_t gate_left[SEQ_TRACKS];
    int ext;                   /* MIDI clock is coming (tracked running or not) */
    uint32_t since_clock, clock_period;
} seq_t;

void seq_init(seq_t *s, seq_emit_fn emit, seq_tick_fn tick_out, void *ctx);
void seq_defaults(seq_cfg_t *c);
int seq_cfg_valid(const seq_cfg_t *c);
int seq_hit(const seq_track_t *t, int step);    /* whether a track plays on its step 0..steps-1 */
void seq_set_running(seq_t *s, int on);         /* on: from the first step at once; off: silent */
void seq_run(seq_t *s, uint32_t samples, int bpm);
void seq_clock(seq_t *s);                       /* MIDI timing clock */
void seq_start(seq_t *s);                       /* MIDI start / continue: from the first step */
void seq_stop(seq_t *s);                        /* MIDI stop: the notes playing stop */
void seq_key(seq_t *s, int note);               /* a key: the pattern in its key from the next step on */
void seq_octave(seq_t *s, int dir);             /* the pattern an octave up (+1) or down (-1), within the limit */
