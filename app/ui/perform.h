/* Copyright (c) 2026 Conte Audio Lab */
/* What plays the board (ui/perform.c): the keys and MIDI in go through chord mode, then the arpeggiator, to the OS's
 * MIDI in; the sequencer plays beside them, in the key of what is played while it runs: the last key's, or with the
 * arpeggiator on the lowest one held's (its chord's root, in chord mode), so that the two change chord together. With
 * all three off MIDI passes as it came, its channel and release velocities kept. Portable: app.c gives it the notes,
 * the clocks and `send`.
 *
 * Threads: pf_run, pf_midi and pf_align are the render's (an interrupt on the main loop's core: it never sees a main
 * loop's write half done across pf_config's flag); the others are the main loop's, through a queue. */
#pragma once
#include <stdint.h>

#include "arp.h"
#include "chord.h"
#include "seq.h"

typedef struct {
    arp_cfg_t arp;                       /* its bpm is the instrument's tempo, the sequencer's too */
    seq_cfg_t seq;
    chord_cfg_t chord;
} pf_cfg_t;

typedef void (*pf_send_fn)(uint8_t st, uint8_t d1, uint8_t d2);   /* a channel message to the OS */

#define PF_QUEUE 256u
typedef struct {
    arp_t arp;
    seq_t seq;
    chord_t chord;
    uint32_t keys[4];                    /* the keys held for the arpeggiator, and the lowest at the last one struck */
    uint8_t lowest;
    pf_send_fn send;
    uint8_t channel;                     /* what chord mode, the arpeggiator and the sequencer play on (0..15) */
    pf_cfg_t next;                       /* pf_config's, for the render to take */
    volatile int next_ready;
    uint8_t q[PF_QUEUE][3];
    volatile uint32_t q_head, q_tail;
    /* the sequencer started or stopped by an external transport (MIDI's, Link's): counted, and which */
    volatile int transport_on;
    volatile uint32_t transport_n;
} perform_t;

void pf_defaults(pf_cfg_t *c);
int pf_cfg_valid(const pf_cfg_t *c);

/* the settings by number, for the editor page: the arpeggiator's, a track's four at PF_TRACK + 4 * track (steps,
 * pulses, rotate, note), the sequencer's clock and the chords' */
enum { PF_ARP_MODE, PF_ARP_RANGE, PF_TEMPO, PF_ARP_DIV, PF_ARP_GATE, PF_ARP_LATCH, PF_TRACK,
       PF_SEQ_DIV = PF_TRACK + 4 * SEQ_TRACKS, PF_SEQ_GATE, PF_KEY, PF_SCALE, PF_TYPE, PF_VOICING, PF_NFIELD };
int pf_get(const pf_cfg_t *c, int field);
int pf_set(pf_cfg_t *c, int field, int value);         /* 1 set; 0 out of its range, the settings as they were */

/* main loop */
void pf_init(perform_t *p, const pf_cfg_t *c, uint8_t channel, pf_send_fn send);
void pf_config(perform_t *p, const pf_cfg_t *c);       /* the settings from now on */
void pf_key(perform_t *p, int note, int velocity);     /* one of the FM-1's keys; velocity 0: released */
void pf_arp(perform_t *p, int on);                     /* on or off: what sounds ends first */
void pf_chord(perform_t *p, int on);
void pf_seq(perform_t *p, int on);
void pf_seq_octave(perform_t *p, int dir);
void pf_all_off(perform_t *p);                         /* every note let go, the sequencer stopped */

/* the render */
void pf_midi(perform_t *p, uint8_t st, uint8_t d1, uint8_t d2);   /* MIDI in, clock and transport included */
void pf_align(perform_t *p);                           /* the clocks counted from here (a bar line of Link's) */
void pf_run(perform_t *p, uint32_t samples);           /* a block: the queue, then the time passed */
