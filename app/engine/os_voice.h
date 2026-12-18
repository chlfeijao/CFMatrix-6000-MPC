/* Copyright (c) 2026 Conte Audio Lab */
/* Conte Audio Lab's own operating system for the Matrix-1000's board, the voices' part: a patch compiled once, then
 * run for one voice at a time: the LFOs, the ramps, the envelopes, the tracking generator, the portamento, and the
 * modulated destinations that become the voice chip's control voltages and the DCOs' counts. It behaves as Oberheim's
 * 1.11 does (docs/rea.md in the research repository; tests/shadow.c runs both on the same state), and it carries
 * none of its code or data: the tables come from laws of our own (tools/gen_os_tables.py).
 *
 * The state is in the board's RAM at the addresses 1.11 uses, so the panel, the page, the patches and the master
 * parameters are the same under either system. */
#pragma once
#include <stdint.h>

#include "mx_machine.h"

#define OS_PITCHES 129
typedef struct {
    uint16_t count[OS_PITCHES];          /* a DCO's timer count, by semitone */
    uint16_t height[OS_PITCHES];         /* the wave converter's voltage, by semitone */
    uint16_t lfo_step[64];               /* the LFO's phase step a run, by speed */
    uint16_t glide[64];                  /* the portamento's step, by rate */
    uint8_t rate[64];                    /* the envelopes' and ramps' rates */
    uint8_t curve[64];                   /* the envelopes' delay, and the amounts of the modulations of modulators */
    uint8_t amount[3][64];               /* the amounts on the pitch, the waveshape, everything else */
    uint8_t detune[32];                  /* DCO 2's detune */
} os_tables_t;
extern const os_tables_t OS_TABLES;

/* how a stored patch is packed: bytes 8 to 133, each in its bits (negative: signed), and where each bit is (the
 * record's byte x 8 + bit, the lowest first; OS_NOT_STORED none) */
#define OS_FIELDS 126
#define OS_NOT_STORED 0xFFFFu
extern const int8_t OS_FIELD_BITS[OS_FIELDS];
extern const uint16_t OS_FIELD_AT[];

typedef struct {
    uint16_t at;                         /* the source's address, from the voice's block when per_voice */
    uint8_t per_voice, is_signed, negative, wide;   /* wide: an envelope's 16 bits */
    uint8_t amount, shift;
} os_tap_t;

#define OS_MAX_TAPS 28
typedef struct { uint8_t first, n; } os_taps_t;      /* a run of os_program_t.tap */

typedef struct {
    uint8_t on, index, speed, amplitude;
    uint16_t retrigger, sample_at;
    uint8_t sample_per_voice;
    os_taps_t speed_mod, amp_mod;
} os_lfo_t;

typedef struct {
    uint8_t on, flags, sustain, amplitude, trigger;
    uint8_t time[4];                     /* delay, attack, decay, release */
    os_taps_t time_mod[4], amp_mod;
} os_env_t;

typedef struct { uint8_t on, trigger; uint16_t step; } os_ramp_t;

typedef struct {
    uint16_t base, offset;
    uint8_t source, levers;              /* source 0 fixed, 1 the keys, 2 the portamento; levers 1 bend, 2 vibrato */
    os_taps_t mod;
} os_pitch_t;

typedef struct { uint16_t base; os_taps_t mod; uint8_t off; } os_dest_t;

typedef struct {
    os_tap_t tap[2 * OS_MAX_TAPS];
    uint8_t n_taps, tap_cost[4];         /* the voltages' wide, narrow and fine ones; the modulators' (os.c turn_cycles) */
    os_lfo_t lfo[2], vibrato;
    os_ramp_t ramp[2];
    os_env_t env[3];
    struct { uint8_t on, is_signed, per_voice, point[5]; uint16_t at; } track;
    struct { uint8_t on, mode, legato, rate, base; os_taps_t mod; } glide;
    os_pitch_t dco[2], vcf;
    os_dest_t shape[2], width[2], fm, resonance, mix, vca1, vca2;
    uint8_t click[2], unison;
    int8_t detune2;                      /* DCO 2's detune and the master tune, in 1/64 semitones */
} os_program_t;

/* what a patch's and the master's bytes in the RAM become; also the board's global latches (wave select, sync, noise) */
void os_compile(mx_machine_t *m, const os_tables_t *t, os_program_t *prog);
/* one run of voice v's program: its modulators, its control voltages and its DCOs */
void os_voice_run(mx_machine_t *m, const os_tables_t *t, const os_program_t *prog, int v);
/* the master vibrato's step, after each voice's program (it runs in that voice's block) */
void os_vibrato_run(mx_machine_t *m, const os_tables_t *t, const os_program_t *prog, int v);
