/* Copyright (c) 2026 Conte Audio Lab */
/* The arpeggiator (ui/arp.c): its patterns, its tempo and gate in samples, LATCH, and MIDI clock. */
#include <stdio.h>
#include <string.h>

#include "arp.h"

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

#define MAXEV 4096
static struct {
    int note, vel;
    uint32_t t;
} ev[MAXEV];
static int nev;
static uint32_t now;

static void emit(void *ctx, int note, int vel)
{
    (void)ctx;
    if (nev < MAXEV) {
        ev[nev].note = note;
        ev[nev].vel = vel;
        ev[nev].t = now;
        nev++;
    }
}

static void run(arp_t *r, uint32_t samples)    /* in the app's 256-sample blocks */
{
    while (samples) {
        uint32_t n = samples < 256 ? samples : 256;
        arp_run(r, n);
        now += n;
        samples -= n;
    }
}

static void fresh(arp_t *r, int mode, int range)
{
    arp_init(r, emit, 0);
    r->cfg.mode = (uint8_t)mode;
    r->cfg.range = (uint8_t)range;
    arp_set_on(r, 1);
    nev = 0;
    now = 0;
}

/* the notes started, in order, into out; their count */
static int ons(int *out, int max)
{
    int i, k = 0;
    for (i = 0; i < nev && k < max; i++)
        if (ev[i].vel)
            out[k++] = ev[i].note;
    return k;
}

static int same(const int *a, const int *b, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}

static void chord(arp_t *r, const int *notes, int n)
{
    int i;
    for (i = 0; i < n; i++)
        arp_note(r, notes[i], 100);
}

static void test_patterns(void)
{
    static const int C[3] = {64, 60, 67};      /* played out of order */
    static const int UP[7] = {60, 64, 67, 60, 64, 67, 60};
    static const int DOWN[6] = {67, 64, 60, 67, 64, 60};
    static const int UPDOWN[7] = {60, 64, 67, 64, 60, 64, 67};
    static const int ORDER[6] = {64, 60, 67, 64, 60, 67};
    static const int UP2[7] = {60, 64, 67, 72, 76, 79, 60};
    arp_t r;
    int got[64], n, i, ok;
    uint32_t step = 60u * ARP_RATE / (120 * 4);   /* 1/16 at 120 BPM: 5512 (and a half) samples */

    fresh(&r, ARP_UP, 1);
    chord(&r, C, 3);
    run(&r, 6 * step + step / 2);
    n = ons(got, 64);
    CHECK(n == 7 && same(got, UP, 7), "UP: %d notes, %d %d %d %d", n, got[0], got[1], got[2], got[3]);
    CHECK(ev[0].t == 0 && ev[0].vel == 100, "the first note at once (%u), at its velocity", ev[0].t);
    fresh(&r, ARP_DOWN, 1);
    chord(&r, C, 3);
    run(&r, 5 * step + step / 2);
    n = ons(got, 64);
    CHECK(n == 6 && same(got, DOWN, 6), "DOWN");
    fresh(&r, ARP_UPDOWN, 1);
    chord(&r, C, 3);
    run(&r, 6 * step + step / 2);
    n = ons(got, 64);
    CHECK(n == 7 && same(got, UPDOWN, 7), "UP-DOWN: the ends once each (%d %d %d %d %d)", got[2], got[3], got[4],
          got[5], got[6]);
    fresh(&r, ARP_ORDER, 1);
    chord(&r, C, 3);
    run(&r, 5 * step + step / 2);
    n = ons(got, 64);
    CHECK(n == 6 && same(got, ORDER, 6), "ORDER: as played");
    fresh(&r, ARP_UP, 2);
    chord(&r, C, 3);
    run(&r, 6 * step + step / 2);
    n = ons(got, 64);
    CHECK(n == 7 && same(got, UP2, 7), "range 2: an octave up, then again from the bottom");
    fresh(&r, ARP_RANDOM, 2);
    chord(&r, C, 3);
    run(&r, 200 * step);
    n = ons(got, 64);
    for (ok = 1, i = 0; i < n; i++)
        ok &= got[i] == 60 || got[i] == 64 || got[i] == 67 || got[i] == 72 || got[i] == 76 || got[i] == 79;
    CHECK(n == 64 && ok, "RANDOM: only the chord's notes in its range");
    fresh(&r, ARP_UP, 4);
    arp_note(&r, 120, 90);
    run(&r, 4 * step);
    n = ons(got, 64);
    for (ok = 1, i = 0; i < n; i++)
        ok &= got[i] <= 127;
    CHECK(n == 4 && ok && got[1] == 120, "the octaves above 127 folded down (%d %d %d %d)", got[0], got[1], got[2],
          got[3]);
}

static void test_tempo_and_gate(void)
{
    static const int C[1] = {60};
    arp_t r;
    int i, offs = 0, steps = 0;
    fresh(&r, ARP_UP, 1);
    chord(&r, C, 1);
    run(&r, 60u * ARP_RATE);                      /* a minute at 120 BPM in sixteenths: 480 steps */
    for (i = 0; i < nev; i++)
        steps += ev[i].vel != 0;
    CHECK(steps == 481, "a minute of sixteenths at 120: %d steps (480 and the first)", steps);
    for (i = 0; i + 1 < nev && !ev[i].vel; i++)
        ;
    for (i = 0; i + 1 < nev; i++)
        if (ev[i].vel && !ev[i + 1].vel) {
            uint32_t len = ev[i + 1].t - ev[i].t;
            offs += len >= 2756 - 256 && len <= 2756 + 256;
        }
    CHECK(offs >= 470, "gate 50%%: each note off half a step on, to a block (%d of 480)", offs);
    fresh(&r, ARP_UP, 1);
    r.cfg.gate = ARP_GATE_MAX;
    chord(&r, C, 1);
    run(&r, 5 * 5513);
    for (i = 1; i < nev; i += 2)
        CHECK(!ev[i].vel && ev[i + 1].vel && ev[i].t == ev[i + 1].t, "gate 100%%: legato, the off with the next on");
    fresh(&r, ARP_UP, 1);
    r.cfg.div = ARP_DIV_8T;
    r.cfg.bpm = 90;
    chord(&r, C, 1);
    run(&r, 60u * ARP_RATE);
    for (steps = 0, i = 0; i < nev; i++)
        steps += ev[i].vel != 0;
    CHECK(steps == 271, "eighth triplets at 90: %d steps in a minute (270 and the first)", steps);
}

static void test_latch(void)
{
    static const int C[3] = {60, 64, 67};
    arp_t r;
    int got[64], n;
    fresh(&r, ARP_UP, 1);
    chord(&r, C, 3);
    run(&r, 6000);
    arp_note(&r, 60, 0);
    arp_note(&r, 64, 0);
    arp_note(&r, 67, 0);
    CHECK(r.sounding < 0 && r.n == 0, "LATCH off: letting go stops it");
    fresh(&r, ARP_UP, 1);
    arp_set_latch(&r, 1);
    chord(&r, C, 3);
    arp_note(&r, 60, 0);
    arp_note(&r, 64, 0);
    arp_note(&r, 67, 0);
    run(&r, 4 * 5513);
    n = ons(got, 64);
    CHECK(n == 5 && r.n == 3, "LATCH on: the chord plays on without the keys (%d notes)", n);
    arp_note(&r, 72, 100);
    CHECK(r.n == 1 && r.note[0] == 72, "LATCH: the next key after letting go starts a new chord");
    arp_note(&r, 76, 100);
    CHECK(r.n == 2, "LATCH: keys added while one is held join it");
    arp_note(&r, 72, 0);
    arp_set_latch(&r, 0);
    CHECK(r.n == 1 && r.note[0] == 76, "LATCH off: only the keys still held stay");
    arp_set_on(&r, 0);
    CHECK(r.sounding < 0 && r.n == 0 && !r.on, "off: silent, the chord let go");
}

static void test_clock(void)
{
    static const int C[2] = {60, 64};
    arp_t r;
    int i, got[64], n;
    uint32_t clock = ARP_RATE * 60u / (100u * 24u);   /* 100 BPM: 1102 samples a clock */
    fresh(&r, ARP_UP, 1);
    arp_clock(&r);
    CHECK(r.ext, "MIDI clock: followed from its first tick");
    chord(&r, C, 2);
    run(&r, 50);
    CHECK(nev == 0, "under MIDI clock a new chord waits for the next step");
    for (i = 0; i < 6 * 4; i++) {
        run(&r, clock);
        arp_clock(&r);
    }
    n = ons(got, 64);
    CHECK(n == 4 && got[0] == 60 && got[1] == 64, "sixteenths: a step every 6 clocks (%d steps in 24)", n);
    CHECK(ev[1].vel == 0 && ev[1].t - ev[0].t >= 6 * clock / 2 - 256 && ev[1].t - ev[0].t <= 6 * clock / 2 + 256,
          "the gate from the clock's period (%u)", ev[1].t - ev[0].t);
    arp_stop(&r);
    CHECK(r.sounding < 0, "MIDI stop: silent");
    arp_start(&r);
    nev = 0;
    arp_clock(&r);
    n = ons(got, 64);
    CHECK(n == 1 && got[0] == 60, "MIDI start: from the first step on the next clock");
    run(&r, ARP_EXT_TIMEOUT + 256);
    CHECK(!r.ext, "the clock gone half a second: its own tempo again");
}

int main(void)
{
    test_patterns();
    test_tempo_and_gate();
    test_latch();
    test_clock();
    printf("test_arp: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
