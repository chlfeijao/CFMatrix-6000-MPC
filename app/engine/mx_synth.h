/* Copyright (c) 2026 Conte Audio Lab */
/* The instrument: an operating system on the Matrix-1000's board, ours (engine/os.h) or the player's 1.11 ROM on the
 * 6809 (engine/mx_machine.h), at the board's own pace, block by block of audio, and six CEM3396 voices (engine/mx_cem.h) on the pin voltages and DCO periods it leaves. The voices'
 * controls are taken every MX_CTL samples. The voices render one block behind the board, on the controls it left
 * the block before (one block of latency: 5.8 ms at 256 frames), so that the second core, when there is one, renders
 * voices from the block's start, from the first up, while this one runs the board and then takes them from the last
 * down, until they meet: a longer board leaves more to the second core.
 *
 * Between the board and the chip, as matrixMachine.cpp of Retromulator (discoDSP) and MTRX-1K (GPR Music Project), GPL-3.0, does it: a new timer count is believed
 * once it has stayed (the OS rewrites a timer through a few counts to keep the phase), a count of 1 holds the
 * converter (the DCO's key click), and the waveshape voltage is worked back from the ramp height the OS means,
 * followed with a short lag, so the ramp has no dent at each pitch step. Wave select, sync and noise come from the
 * latches. The pitch: 4 MHz / count (rea.md "Hardware": what the OS's own calibration measures). */
#pragma once
#include <stdint.h>

#include "mx_cem.h"
#include "mx_machine.h"
#include "os.h"

#define MX_RATE 44100.0f
#define MX_CTL 8u                         /* samples between two looks at the board */
#define MX_MAX_BLOCK 256u
#define MX_DCO_CLOCK 4000000.0f           /* two discharges a timer period: the OS's calibration wants it (rea.md) */

typedef struct {
    int (*start)(void (*fn)(void *), void *arg);   /* the second core runs fn(arg): 1, or 0 (do it here) */
    int (*wait)(void);
    void (*sync)(void);                            /* a barrier between the cores' reads and writes, or 0 */
} mx_split_t;

typedef struct {
    uint16_t seen, target;
    uint32_t seen_for;
    float pitch, h1, h2, rtct;
    uint32_t range_hold;
} mx_dco_track_t;

typedef struct {
    mx_machine_t m;
    os_t os;                              /* ours, when there is no ROM (m.rom) */
    mx_cem_t voice[MX_NVOICES];
    mx_cem_ctl_t ctl[2][MX_MAX_BLOCK / MX_CTL][MX_NVOICES];   /* the board's [cur], the voices' [cur ^ 1] */
    float noise[2][MX_MAX_BLOCK];
    uint32_t cur, cur_n;                  /* the board's buffer; the frames in the other one (0: none yet) */
    float out[MX_NVOICES][MX_MAX_BLOCK];
    mx_dco_track_t dco[MX_NVOICES][2];
    float cv_k_ctl, cv_k_sample, height_k;
    float vintage, vintage_filter, res_comp, body, drive, low_state;
    uint32_t noise_state;
    float dc_in, dc_out, dc_coeff;
    uint32_t cycle_acc;
    uint64_t sample_cycle;
    uint8_t pulse;                        /* the calibration's comparator (PULSE) */
    const mx_split_t *split;
    uint32_t block_n, block_buf;          /* the voices' block: its frames and controls' buffer */
    volatile uint32_t lo, hi;             /* the voices not taken yet: lo .. hi - 1 (the second core takes lo) */
    volatile uint32_t want[2], turn;      /* the take's lock (claim in mx_synth.c) */
    volatile uint32_t done2;              /* the voices the second core finished */
    uint32_t voices_on;                   /* voices whose VCA is open, for the screens */
    uint32_t (*clock)(void);              /* a free-running clock for the timings below, or 0 */
    uint32_t t_board, t_voices, t_wait;   /* the last block: the board, this core's voices, the wait for the other */
    uint32_t t_run, t_ctl;                /* the board's part: the CPU, the CV network and the voices' controls */
    uint32_t steps, looks;                /* the last block's instructions and looks at the interrupt lines */
} mx_synth_t;

/* the board on these ROMs (rom 32 KiB, or 0: our own OS; patch 64 KiB or 0), its RAM as the caller left it in s->m.ram
 * (os_ram_power_on for one never used: with it neither OS has anything to calibrate) */
void mx_synth_init(mx_synth_t *s, const uint8_t *rom, const uint8_t *patch);
void mx_synth_split(mx_synth_t *s, const mx_split_t *split);
void mx_synth_start(mx_synth_t *s);               /* power on: the board reset, the voices cleared */
/* For the host's tools alone: 1.11's boot of a RAM never used, with its calibration, where the constants of engine/os.c
 * come from (tests/check_voices.py). It measures its voices: it opens one at a time, counts
 * the edges of their mix (PULSE, mx_machine.h) against its timer and keeps what it finds in its RAM, where every note
 * reads it: the ramp height of the wave converters, the pulse widths, the resonance and the filters' tuning. Without
 * it no pulse is heard and the waves are a tenth of their size. Some 30 s of the board: begin (the owner's manual's
 * reset, ENTER held at power on: the defaults loaded, then calibrated), then steps until 1 (done) or -1 (not done in
 * max_s of the board's time) */
void mx_init_boot_begin(mx_synth_t *s);
int mx_boot_step(mx_synth_t *s, uint32_t max_s);
/* n frames (n <= MX_MAX_BLOCK) of the mono mix into out, about +-1 */
void mx_synth_render(mx_synth_t *s, float *out, uint32_t n);
