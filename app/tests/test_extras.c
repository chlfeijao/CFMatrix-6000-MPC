/* Copyright (c) 2026 Conte Audio Lab */
/* A preset's extras (ui/extras.c): every setting there and back, the records that must not be used (another sound's, none,
 * damaged), and the player's own extras across presets with and without. */
#include <stdio.h>
#include <string.h>

#include "extras.h"

static int checks, fails;
#define CHECK(c, ...)                                  \
    do {                                               \
        checks++;                                      \
        if (!(c)) {                                    \
            fails++;                                   \
            printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                       \
            printf("\n");                              \
        }                                              \
    } while (0)

static uint8_t sound[PX_SOUND_BYTES];

static px_set_t with(int tempo, uint8_t on)      /* the defaults at a tempo */
{
    px_set_t s;
    pf_defaults(&s.cfg);
    pf_set(&s.cfg, PF_TEMPO, tempo);
    s.on = on;
    return s;
}

static int tempo(const px_set_t *s) { return pf_get(&s->cfg, PF_TEMPO); }

static void records(void)
{
    static const uint8_t V[PF_NFIELD] = {3, 4, 171, 5, 85, 1, 32, 32, 31, 127, 1, 0, 0, 0, 12, 5, 11, 99, 7, 7, 6, 60, 1, 35,
                                         9, 6, 4, 5};
    px_set_t s = with(120, PX_ARP | PX_CHORD), back;
    px_rec_t r, damaged;
    px_bank_t b;
    int f;
    for (f = 0; f < PF_NFIELD; f++)
        CHECK(pf_set(&s.cfg, f, V[f]), "setting %d takes %d", f, V[f]);
    px_pack(&r, &s, sound);
    memset(&back, 0, sizeof back);
    CHECK(px_unpack(&r, sound, &back), "a record of this sound");
    for (f = 0; f < PF_NFIELD; f++)
        CHECK(pf_get(&back.cfg, f) == V[f], "setting %d: %d, want %d", f, pf_get(&back.cfg, f), V[f]);
    CHECK(back.on == (PX_ARP | PX_CHORD) && px_same(&s, &back), "on: %d", back.on);
    back = with(77, 0);
    sound[79] ^= 1;
    CHECK(!px_unpack(&r, sound, &back) && tempo(&back) == 77, "another sound's record is not used");
    sound[79] ^= 1;
    for (f = 0; f < PF_NFIELD; f++) {
        damaged = r;
        damaged.v[f] = 255;
        CHECK(!px_unpack(&damaged, sound, &back), "setting %d out of its range", f);
    }
    s.on = 0;
    CHECK(!px_same(&s, &back), "not the same");
    px_bank_init(&b);
    CHECK(px_bank_valid(&b, sizeof b) && !px_bank_valid(&b, -1) && !px_bank_valid(&b, 100), "a bank's length");
    for (f = 0; f < (int)PX_PATCHES; f++)
        CHECK(!px_unpack(&b.rec[f], sound, &back), "a new bank has no extras, %d", f);
    b.magic ^= 1;
    CHECK(!px_bank_valid(&b, sizeof b), "another object");
}

static void presets(void)
{
    const px_set_t a = with(90, PX_ARP), b = with(150, PX_CHORD);
    px_set_t live = with(120, 0);
    px_use_t u;
    px_use_init(&u, &live);
    px_arrive(&u, 0, &live);
    CHECK(tempo(&live) == 120, "a preset without extras changes nothing");
    pf_set(&live.cfg, PF_TEMPO, 125);            /* the player's own changed, between presets without extras */
    px_arrive(&u, 0, &live);
    CHECK(tempo(&live) == 125 && px_own(&u, &live) == &live, "and what is changed there stays");
    px_arrive(&u, &a, &live);
    CHECK(px_same(&live, &a) && u.in_preset, "a preset's extras");
    live.on = 0;                                 /* changed there, not saved */
    px_arrive(&u, &b, &live);
    CHECK(px_same(&live, &b) && tempo(px_own(&u, &live)) == 125, "another's, the player's own still kept");
    px_arrive(&u, 0, &live);
    CHECK(tempo(&live) == 125 && !live.on && !u.in_preset, "the player's own again");

    live = with(200, PX_ARP);                    /* set up on a preset without extras, then saved in it */
    px_taken(&u);
    CHECK(tempo(&live) == 200 && tempo(px_own(&u, &live)) == 125, "saved: in use as they are");
    px_arrive(&u, 0, &live);
    CHECK(tempo(&live) == 125 && !live.on, "what was saved in a preset stays in it");

    px_arrive(&u, &a, &live);
    px_leave(&u, &live);
    CHECK(tempo(&live) == 125 && !u.in_preset, "the presets' extras off: the player's own");
    pf_set(&live.cfg, PF_TEMPO, 60);
    px_leave(&u, &live);
    CHECK(tempo(&live) == 60, "off already: nothing changes");
}

int main(void)
{
    int i;
    for (i = 0; i < (int)PX_SOUND_BYTES; i++)
        sound[i] = (uint8_t)(i * 7);
    records();
    presets();
    printf("extras: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
