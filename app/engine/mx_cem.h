/* SPDX-License-Identifier: GPL-3.0-only */
/* One Curtis CEM3396 voice, from its pin voltages: two wave converters (a timing capacitor discharged once a DCO
 * period, its ramp through the sloped shaper, saw to triangle, and the pulse comparator), sync, noise, the balance mix,
 * the 4-pole low-pass VCF with resonance and audio-rate FM from converter A, the log and linear VCAs.
 *
 * Ported to C, 2026, by Conte Audio Lab from cem3396.cpp of Retromulator, by discoDSP (George Reales), GPL-3.0, as MTRX-1K
 * (GPR Music Project, GPL-3.0) carries it: its converters
 * with cubic B-spline BLEP and BLAMP corrections at every discharge, corner and edge, its zero-delay-feedback ladder
 * with the input stage saturating, its VCA curves. Changes: single precision throughout (the FM-1's FPU is single),
 * libm replaced by engine/mx_math.h, the per-sample control smoothing left to the caller. */
#pragma once
#include <stdint.h>

typedef struct {
    float period_a, period_b;    /* seconds between discharge pulses, 0 = stopped */
    uint8_t hold_a, hold_b;      /* no pulses arrive: the capacitor charges on */
    float rtct_a, rtct_b;        /* conversion resistance times timing capacitor */
    float ws_a, ws_b;            /* waveshape (V/I) inputs, volts */
    float pw_a, pw_b;            /* pulse comparator inputs, volts */
    uint8_t sloped_a, sloped_b;  /* wave select */
    uint8_t noise_b;             /* converter B's capacitor driven by the noise */
    uint8_t sync;                /* bit 0: B's falling edge discharges A; bit 1: it restarts A's timer */
    float res_comp;
    float balance, freq, resonance, mod, log_gain, lin_gain;   /* volts */
} mx_cem_ctl_t;

typedef struct {
    float phase, offset, last_ramp, duty;
    int held;
} mx_conv_t;

typedef struct {
    float rate, inv_rate;
    mx_conv_t a, b;
    float hist_a[3], hist_b[3];
    float s[4];
    float damp, damp_inv;
    float comp_low, comp_low2;
    float log_gain, lin_gain;    /* the two gain pins' own RC (1 MOhm, 1 nF) */
    float logv_at, logv;         /* the log VCA's gain for the last log_gain it was worked out at */
    float cv_k, noise_gain;
    int init;
} mx_cem_t;

void mx_cem_init(mx_cem_t *c, float rate);
void mx_cem_reset(mx_cem_t *c);
/* n samples (MX_CTL at most, by the caller's choice) under one set of controls: what the controls alone fix is worked
 * out once, the rest sample by sample, as one sample at a time would */
void mx_cem_block(mx_cem_t *c, const mx_cem_ctl_t *in, const float *noise, float *out, uint32_t n);
