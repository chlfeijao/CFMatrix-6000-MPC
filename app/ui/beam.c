/* Copyright (c) 2026 Conte Audio Lab */
/* The power-on beam. Each LED has its place across the panel, left to right, in the units of fm1-base's panel
 * drawing (web/fm1panel.js: 1000 wide); a head moves across at a steady speed, and an LED is lit as it passes,
 * then fades through the middle level and the glow behind it. */
#include "beam.h"

#define HEAD_AHEAD 20         /* units: lit from just before the head reaches an LED */
#define LIT_BEHIND 30         /* lit until the head is this far past it, */
#define MID_BEHIND 110        /* then the middle level, */
#define DIM_BEHIND 230        /* then the glow, then dark */
#define START (-HEAD_AHEAD - 20)
#define END (1000 + DIM_BEHIND)

/* the buttons' centres: OCT- and OCT+ left of the screen, the two rows of six right of it */
static const int16_t BUTTON_X[BEAM_NB] = {
    609, 672, 735, 798, 861, 924,   /* FX SEL ENV LFO EDIT GLO */
    609, 672, 735, 798, 861, 924,   /* HOME SAVE ARP SEQ PLAY REC */
    113, 211,                       /* OCT- OCT+ */
};

/* the keys' centres: sixteen white keys 56.5 apart from 76, each black key between its two neighbours */
static int key_x(int k)
{
    static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    int i;
    for (i = 0; i < 16; i++)
        if (WHITE[i] == k)
            return 76 + i * 113 / 2;
    for (i = 0; i < 15; i++)
        if (WHITE[i] < k && k < WHITE[i + 1])
            return 76 + i * 113 / 2 + 113 / 4;
    return -1000;
}

/* which level an LED `behind` units behind the head shows: 3 lit, 2 middle, 1 glow, 0 dark */
static int level(int behind)
{
    if (behind < -HEAD_AHEAD)
        return 0;
    if (behind <= LIT_BEHIND)
        return 3;
    if (behind <= MID_BEHIND)
        return 2;
    return behind <= DIM_BEHIND ? 1 : 0;
}

static void put(int lvl, uint32_t bit, uint32_t *lit, uint32_t *mid, uint32_t *dim)
{
    if (lvl == 3)
        *lit |= bit;
    else if (lvl == 2)
        *mid |= bit;
    else if (lvl == 1)
        *dim |= bit;
}

int beam_at(uint32_t ms, beam_t *out)
{
    int head, i;
    out->lit_b = out->lit_k = out->mid_b = out->mid_k = out->dim_b = out->dim_k = 0;
    if (ms >= BEAM_MS)
        return 0;
    head = START + (END - START) * (int)ms / (int)BEAM_MS;   /* (fits: 1290 * 1100) */
    for (i = 0; i < BEAM_NB; i++)
        put(level(head - BUTTON_X[i]), 1u << i, &out->lit_b, &out->mid_b, &out->dim_b);
    for (i = 0; i < BEAM_NKEYS; i++)
        put(level(head - key_x(i)), 1u << i, &out->lit_k, &out->mid_k, &out->dim_k);
    return 1;
}
