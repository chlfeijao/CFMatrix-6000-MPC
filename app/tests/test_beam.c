/* Copyright (c) 2026 Conte Audio Lab */
/* The power-on beam (ui/beam.c): every LED lights once, left to right, and the beam ends dark. */
#include <stdio.h>

#include "beam.h"

static int fails, checks;
#define CHECK(cond, ...)                                                                                              \
    do {                                                                                                              \
        checks++;                                                                                                     \
        if (!(cond)) {                                                                                                \
            fails++;                                                                                                  \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                               \
            printf(__VA_ARGS__);                                                                                      \
            printf("\n");                                                                                             \
        }                                                                                                             \
    } while (0)

#define NLED (BEAM_NB + BEAM_NKEYS)

static int lit(const beam_t *b, int led)
{
    return led < BEAM_NB ? (int)(b->lit_b >> led & 1u) : (int)(b->lit_k >> (led - BEAM_NB) & 1u);
}

static int any(const beam_t *b)
{
    return (b->lit_b | b->lit_k | b->mid_b | b->mid_k | b->dim_b | b->dim_k) != 0;
}

int main(void)
{
    int first[NLED], last[NLED], led, ms;
    beam_t b;
    for (led = 0; led < NLED; led++)
        first[led] = last[led] = -1;
    CHECK(beam_at(0, &b) && !any(&b), "the beam starts dark");
    for (ms = 0; ms < (int)BEAM_MS; ms++) {
        CHECK(beam_at((uint32_t)ms, &b), "running at %d ms", ms);
        for (led = 0; led < NLED; led++)
            if (lit(&b, led)) {
                if (first[led] < 0)
                    first[led] = ms;
                last[led] = ms;
            }
    }
    for (led = 0; led < NLED; led++)
        CHECK(first[led] >= 0 && last[led] - first[led] < 200, "LED %d lit once, briefly (%d .. %d ms)", led,
              first[led], last[led]);
    /* left to right: OCT- (button 12) and the lowest key before OCT+ (13), the keys in order, the right-hand buttons
     * column by column (FX and HOME together, GLO and REC last) */
    CHECK(first[BEAM_NB + 0] < first[13] && first[12] < first[13], "the left end first");
    for (led = BEAM_NB + 1; led < NLED; led++)
        CHECK(first[led] >= first[led - 1], "key %d after key %d", led - BEAM_NB, led - BEAM_NB - 1);
    CHECK(first[0] == first[6] && first[0] < first[5] && first[5] == first[11], "the buttons' columns in order");
    CHECK(!beam_at(BEAM_MS, &b) && !any(&b), "it ends dark");
    printf("test_beam: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
