/* Copyright (c) 2026 Conte Audio Lab */
/* The Euclidean sequencer (ui/seq.c): its patterns, polymeter, tempo, gate, the ticks it hands on, and MIDI clock. */
#include <stdio.h>

#include "arp.h"
#include "seq.h"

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

#define MAXEV 8192
static struct {
    int note, vel;
    uint32_t t;
} ev[MAXEV];
static int nev, ticks_out;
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

static void tick_out(void *ctx)
{
    (void)ctx;
    ticks_out++;
}

static void run(seq_t *s, uint32_t samples, int bpm)
{
    while (samples) {
        uint32_t n = samples < 256 ? samples : 256;
        seq_run(s, n, bpm);
        now += n;
        samples -= n;
    }
}

static void fresh(seq_t *s)
{
    int t;
    seq_init(s, emit, tick_out, 0);
    for (t = 0; t < SEQ_TRACKS; t++)
        s->cfg.t[t].pulses = 0;
    nev = ticks_out = 0;
    now = 0;
}

static int ons(int note)
{
    int i, k = 0;
    for (i = 0; i < nev; i++)
        k += ev[i].vel && ev[i].note == note;
    return k;
}

static void pattern(const seq_track_t *t, char *out)
{
    int i;
    for (i = 0; i < t->steps; i++)
        out[i] = seq_hit(t, i) ? 'x' : '.';
    out[t->steps] = 0;
}

static int streq(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static void test_patterns(void)
{
    seq_track_t t = {8, 3, 0, 60};
    char p[40];
    int n, k, i, hits, ok = 1;
    pattern(&t, p);
    CHECK(streq(p, "x..x..x."), "E(3,8): %s", p);
    t.pulses = 5;
    pattern(&t, p);
    CHECK(streq(p, "x.x.xx.x"), "E(5,8): %s", p);
    t.rotate = 1;
    t.pulses = 3;
    pattern(&t, p);
    CHECK(streq(p, ".x..x..x"), "E(3,8) turned by 1: %s", p);
    t.steps = 16;
    t.pulses = 4;
    t.rotate = 0;
    pattern(&t, p);
    CHECK(streq(p, "x...x...x...x..."), "E(4,16): %s", p);
    for (n = 1; n <= SEQ_STEPS_MAX; n++)
        for (k = 0; k <= n; k++) {
            t.steps = (uint8_t)n;
            t.pulses = (uint8_t)k;
            t.rotate = (uint8_t)(k % n);
            for (hits = 0, i = 0; i < n; i++)
                hits += seq_hit(&t, i);
            ok &= hits == k;
        }
    CHECK(ok, "every length and count: exactly PULSES hits a cycle");
}

static void test_running(void)
{
    seq_t s;
    int i, gates = 0;
    uint32_t step = 60u * ARP_RATE / (120 * 4);   /* sixteenths at 120 BPM */
    fresh(&s);
    s.cfg.t[0] = (seq_track_t){16, 4, 0, 36};
    s.cfg.t[1] = (seq_track_t){12, 3, 0, 48};
    seq_set_running(&s, 1);
    run(&s, 48 * step + step * 3 / 4, 120);       /* 48 steps: 3 cycles of 16, 4 of 12 */
    CHECK(s.count == 49, "%u steps in 48 sixteenths (and the first)", s.count);
    CHECK(ons(36) == 13 && ons(48) == 13, "polymeter: 16/4 and 12/3 each on every fourth step (%d, %d)", ons(36),
          ons(48));
    CHECK(ev[0].t == 0 && ev[0].note == 36 && ev[0].vel == 100, "the first step at once");
    for (i = 0; i < nev; i++)
        if (ev[i].vel && ev[i].note == 36)
            for (int j = i + 1; j < nev; j++)
                if (ev[j].note == 36) {
                    uint32_t len = ev[j].t - ev[i].t;
                    gates += !ev[j].vel && len + 256 >= step / 2 && len <= step / 2 + 256;
                    break;
                }
    CHECK(gates == 13, "gate 50%%: each note off half a step on, to a block (%d of 13)", gates);
    CHECK(ticks_out >= 6 * 48 && ticks_out <= 6 * 48 + 6, "24 ticks a beat handed on (%d)", ticks_out);
    seq_set_running(&s, 0);
    CHECK(s.sounding[0] < 0 && s.sounding[1] < 0, "stopped: silent");
    nev = 0;
    run(&s, 10 * step, 120);
    CHECK(nev == 0, "stopped: nothing plays");
    fresh(&s);
    s.cfg.t[0] = (seq_track_t){1, 1, 0, 60};
    seq_set_running(&s, 1);
    run(&s, 60u * ARP_RATE, 90);
    CHECK(ons(60) == 361, "a minute of sixteenths at 90: %d (360 and the first)", ons(60));
}

static void test_clock(void)
{
    seq_t s;
    int i;
    uint32_t clock = ARP_RATE * 60u / (100u * 24u);
    fresh(&s);
    s.cfg.t[0] = (seq_track_t){4, 4, 0, 60};
    seq_clock(&s);
    CHECK(s.ext, "MIDI clock noticed while stopped");
    seq_set_running(&s, 1);
    run(&s, 1000, 120);
    CHECK(nev == 0 && ticks_out == 0, "under MIDI clock no step and no tick of its own");
    seq_start(&s);
    for (i = 0; i < 24; i++) {
        seq_clock(&s);
        run(&s, clock, 120);
    }
    CHECK(ons(60) == 4, "sixteenths under MIDI clock: a step every 6 clocks (%d in a beat)", ons(60));
    seq_stop(&s);
    CHECK(s.sounding[0] < 0, "MIDI stop: silent");
    run(&s, ARP_EXT_TIMEOUT + 256, 120);
    CHECK(!s.ext && ticks_out > 0, "the clock gone: its own tempo again, its ticks handed on");
}

static void test_transpose(void)
{
    seq_t s;
    uint32_t step = 60u * ARP_RATE / (120 * 4);
    fresh(&s);
    s.cfg.t[0] = (seq_track_t){2, 2, 0, 36};
    s.cfg.t[1] = (seq_track_t){2, 2, 0, 43};
    seq_set_running(&s, 1);
    run(&s, step / 2, 120);
    seq_key(&s, 74);                              /* a D, in any octave: two semitones up */
    run(&s, step, 120);
    CHECK(ons(38) == 1 && ons(45) == 1, "a key moves every track: D plays C2, G2 as D2, A2 (%d, %d)", ons(38),
          ons(45));
    seq_octave(&s, -1);
    run(&s, step, 120);
    CHECK(ons(26) == 1 && ons(33) == 1, "OCT-: an octave down, still in D (%d, %d)", ons(26), ons(33));
    seq_key(&s, 55);                              /* a G above: the octave stays */
    run(&s, step, 120);
    CHECK(ons(31) == 1 && ons(38) == 2, "a G: seven up from C, in the octave OCT chose (%d, %d)", ons(31), ons(38));
    for (int i = 0; i < 10; i++)
        seq_octave(&s, 1);
    CHECK(s.octave == SEQ_OCTAVE_MAX, "OCT+: up to four octaves, no further (%d)", s.octave);
    s.cfg.t[0].note = 120;
    run(&s, step, 120);
    CHECK(ev[nev - 1].note <= 127 && ev[nev - 2].note <= 127, "past 127: folded down by octaves");
    seq_set_running(&s, 0);
    seq_set_running(&s, 1);
    CHECK(s.key == 0 && s.octave == 0, "a new start plays as written");
}

static void test_defaults(void)
{
    seq_cfg_t c;
    seq_defaults(&c);
    CHECK(seq_cfg_valid(&c), "the defaults are valid");
    c.t[2].pulses = (uint8_t)(c.t[2].steps + 1);
    CHECK(!seq_cfg_valid(&c), "more pulses than steps refused");
}

int main(void)
{
    test_patterns();
    test_running();
    test_clock();
    test_transpose();
    test_defaults();
    printf("test_seq: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
