/* Copyright (c) 2026 Conte Audio Lab */
/* The arpeggiator (ui/arp.c): the notes held, played one at a time at a tempo of its own or at MIDI clock's.
 * Portable and audio-thread only: the app (ui/aj_app.c) feeds it the notes and the clock, runs it once a block and
 * gets its notes back through `emit`. Our own design, after the DW-8000's (UP, DOWN, UP-DOWN, an octave range,
 * LATCH), with ORDER and RANDOM, a tempo and a gate added. */
#pragma once
#include <stdint.h>

enum { ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_ORDER, ARP_RANDOM, ARP_NMODE };
enum { ARP_DIV_4, ARP_DIV_8, ARP_DIV_8T, ARP_DIV_16, ARP_DIV_16T, ARP_DIV_32, ARP_NDIV };
#define ARP_RANGE_MAX 4        /* octaves */
#define ARP_BPM_MIN 40
#define ARP_BPM_MAX 240
#define ARP_GATE_MIN 10        /* % of a step */
#define ARP_GATE_MAX 100
#define ARP_MAXN 16            /* notes in the chord */
#define ARP_RATE 44100u        /* the samples arp_run counts */
#define ARP_EXT_TIMEOUT (ARP_RATE / 2u)   /* MIDI clock this long silent: the arpeggiator's own tempo again */

typedef struct {
    uint8_t mode, range, div, gate, latch;
    uint8_t bpm;               /* ARP_BPM_MIN..ARP_BPM_MAX (fits a byte) */
} arp_cfg_t;

typedef void (*arp_emit_fn)(void *ctx, int note, int velocity);   /* velocity 0: note off */

typedef struct {
    arp_cfg_t cfg;
    int on;
    arp_emit_fn emit;
    void *ctx;
    uint8_t note[ARP_MAXN], vel[ARP_MAXN], down[ARP_MAXN];   /* the chord in the order played; keys still held */
    int n, held;
    int pos;                   /* the next step in the pattern */
    int sounding;              /* the note playing, -1 none */
    uint32_t phase;            /* the step's progress: + bpm x steps a beat a sample, a step at 60 x ARP_RATE */
    int restart;               /* the first note of a new chord: play it at once */
    uint32_t rnd;
    int ext;                   /* following MIDI clock */
    uint32_t since_clock, clock_period, gate_left;
    int clocks;
} arp_t;

void arp_init(arp_t *r, arp_emit_fn emit, void *ctx);
void arp_defaults(arp_cfg_t *c);
int arp_cfg_valid(const arp_cfg_t *c);
void arp_set_on(arp_t *r, int on);              /* off: the note playing stops and the chord is let go */
void arp_set_latch(arp_t *r, int latch);        /* off with no key held: the latched chord is let go */
void arp_note(arp_t *r, int note, int velocity);   /* velocity 0: released */
void arp_clear(arp_t *r);                       /* all notes off, the chord let go */
void arp_run(arp_t *r, uint32_t samples);       /* the time passed: the steps due, the gates ended */
void arp_clock(arp_t *r);                       /* MIDI timing clock (24 a beat) */
void arp_start(arp_t *r);                       /* MIDI start / continue: the pattern from its first step */
void arp_stop(arp_t *r);                        /* MIDI stop: the note playing stops */
void arp_free(arp_t *r);                        /* the clock it followed stopped: its own tempo again, at once */
int arp_steps_per_beat(int div);
