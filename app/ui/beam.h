/* Copyright (c) 2026 Conte Audio Lab */
/* The power-on beam: a band of light that crosses the panel's LEDs once, left to right (ui/beam.c). */
#pragma once
#include <stdint.h>

#define BEAM_NB 14            /* the buttons, in plat.h's order (B_FX .. B_OCTUP) */
#define BEAM_NKEYS 27         /* the keys, F3 .. G5 */
#define BEAM_MS 1100u         /* the crossing */

typedef struct {
    uint32_t lit_b, lit_k;    /* the head: lit */
    uint32_t mid_b, mid_k;    /* just behind it: the middle level */
    uint32_t dim_b, dim_k;    /* the tail: the glow */
} beam_t;

/* the lights `ms` after the start; 0 once the beam has crossed (out all dark) */
int beam_at(uint32_t ms, beam_t *out);
