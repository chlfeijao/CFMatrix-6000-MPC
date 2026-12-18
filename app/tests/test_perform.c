/* Copyright (c) 2026 Conte Audio Lab */
/* What plays the board (ui/perform.c): MIDI as it came with everything off, chords, the arpeggiator on its tempo and
 * on a clock, the sequencer with its transposition and transport, and no note left sounding by any switch. */
#include <stdio.h>
#include <string.h>

#include "perform.h"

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

static int held[16][128], ons;
static uint8_t last[3];

static void send(uint8_t st, uint8_t d1, uint8_t d2)
{
    last[0] = st, last[1] = d1, last[2] = d2;
    if ((st & 0xF0) == 0x90 && d2) {
        held[st & 15][d1] = 1;
        ons++;
    } else if ((st & 0xF0) == 0x80 || (st & 0xF0) == 0x90) {
        held[st & 15][d1] = 0;
    }
}

static int sounding(void)
{
    int c, n, k = 0;
    for (c = 0; c < 16; c++)
        for (n = 0; n < 128; n++)
            k += held[c][n];
    return k;
}

static perform_t p;
static pf_cfg_t cfg;

static void fresh(void)
{
    memset(held, 0, sizeof held);
    ons = 0;
    pf_defaults(&cfg);
    pf_init(&p, &cfg, 0, send);
    pf_run(&p, 256);
}

static void blocks(int n)
{
    while (n--)
        pf_run(&p, 256);
}

static void test_through(void)
{
    fresh();
    pf_midi(&p, 0x94, 60, 90);
    CHECK(last[0] == 0x94 && last[1] == 60 && last[2] == 90, "a note passes on its channel: %02X", last[0]);
    pf_midi(&p, 0x84, 60, 33);
    CHECK(last[0] == 0x84 && last[2] == 33, "its release velocity too: %02X %d", last[0], last[2]);
    pf_midi(&p, 0xE2, 1, 64);
    CHECK(last[0] == 0xE2, "the bender passes");
    pf_key(&p, 53, 100);
    blocks(1);
    CHECK(held[0][53] == 1, "a key plays on channel 1");
    pf_key(&p, 53, 0);
    blocks(1);
    CHECK(!sounding(), "and is let go");
}

static void test_chord(void)
{
    fresh();
    pf_chord(&p, 1);
    blocks(1);
    pf_midi(&p, 0x90, 60, 100);
    CHECK(held[0][60] && held[0][64] && held[0][67] && sounding() == 3, "C major on C: %d notes", sounding());
    pf_midi(&p, 0x80, 60, 0);
    CHECK(!sounding(), "the chord let go");
    pf_key(&p, 60, 100);
    blocks(1);
    pf_chord(&p, 0);
    blocks(1);
    CHECK(!sounding(), "chord mode off ends what it played");
    pf_midi(&p, 0x93, 70, 100);                  /* held from before chord mode */
    pf_chord(&p, 1);
    blocks(1);
    pf_midi(&p, 0x83, 70, 0);
    CHECK(!sounding(), "a note from before it ends on its own channel: %d", sounding());
}

static void test_arp(void)
{
    int before;
    fresh();
    pf_arp(&p, 1);
    blocks(1);
    pf_key(&p, 60, 100);
    pf_key(&p, 64, 100);
    blocks(344);                                 /* two seconds at 120 BPM */
    CHECK(ons >= 8 && sounding() <= 1, "it steps one note at a time: %d played, %d sounding", ons, sounding());
    pf_arp(&p, 0);
    blocks(2);
    CHECK(!sounding(), "off: silent");
    fresh();
    cfg.arp.latch = 1;
    pf_config(&p, &cfg);
    pf_arp(&p, 1);
    pf_key(&p, 60, 100);
    blocks(1);
    pf_key(&p, 60, 0);
    blocks(172);
    before = ons;
    blocks(172);
    CHECK(ons > before, "latched, it goes on with no key");
    cfg.arp.latch = 0;
    pf_config(&p, &cfg);
    blocks(172);
    before = ons;
    blocks(172);
    CHECK(ons == before && !sounding(), "latch off: the chord is let go");
}

static void test_seq(void)
{
    int before, i;
    fresh();
    pf_seq(&p, 1);
    blocks(344);
    CHECK(ons > 4, "it plays: %d", ons);
    pf_key(&p, 62, 100);
    blocks(2);
    CHECK(p.seq.key == 2, "a key transposes it: %d", p.seq.key);
    pf_midi(&p, 0xFC, 0, 0);
    CHECK(p.transport_n == 1 && !p.transport_on && !p.seq.running, "MIDI stop stops it and says so");
    CHECK(!sounding(), "silent once stopped");
    pf_midi(&p, 0xFA, 0, 0);
    CHECK(p.transport_n == 2 && p.transport_on && p.seq.running, "MIDI start starts it");
    before = ons;
    for (i = 0; i < 96; i++) {                   /* a bar of clock at 120 BPM */
        pf_midi(&p, 0xF8, 0, 0);
        pf_run(&p, 919);
    }
    CHECK(ons > before, "on MIDI clock");
    pf_all_off(&p);
    blocks(1);
    CHECK(!sounding() && !p.seq.running, "all off: silent and stopped");
    CHECK(last[0] == 0xB0 && last[1] == 123, "and the OS told");
}

static void test_follow(void)            /* with the arpeggiator on, the sequencer goes with what is held */
{
    fresh();
    pf_arp(&p, 1);
    pf_seq(&p, 1);
    blocks(2);
    CHECK(p.seq.key == 0, "nothing held: as written");
    pf_key(&p, 69, 100);
    pf_key(&p, 65, 100);
    pf_key(&p, 72, 100);
    blocks(2);
    CHECK(p.seq.key == 5 && p.arp.n == 3, "the lowest note held: %d, the arpeggio's %d", p.seq.key, p.arp.n);
    pf_key(&p, 65, 0);
    blocks(2);
    CHECK(p.seq.key == 5, "a key let go changes nothing: %d", p.seq.key);
    pf_key(&p, 69, 0);
    pf_key(&p, 72, 0);
    pf_key(&p, 74, 100);
    blocks(2);
    CHECK(p.seq.key == 2, "a new chord, higher: %d", p.seq.key);
    pf_midi(&p, 0x90, 67, 90);
    CHECK(p.seq.key == 7, "from MIDI too: %d", p.seq.key);
    fresh();                                     /* latched, then PLAY: in the chord's key from its first step */
    cfg.arp.latch = 1;
    pf_config(&p, &cfg);
    pf_arp(&p, 1);
    pf_key(&p, 67, 100);
    pf_key(&p, 67, 0);
    blocks(2);
    pf_seq(&p, 1);
    blocks(1);
    CHECK(p.seq.key == 7, "started under a latched chord: %d", p.seq.key);
    pf_midi(&p, 0xFA, 0, 0);
    CHECK(p.seq.key == 7, "by MIDI start too: %d", p.seq.key);
    cfg.arp.latch = 0;
    pf_config(&p, &cfg);
    blocks(1);
    pf_seq(&p, 0);
    pf_seq(&p, 1);
    blocks(1);
    CHECK(p.seq.key == 0, "nothing latched any more: as written, %d", p.seq.key);
    fresh();                                     /* chords: their root, whatever the key and the voicing */
    cfg.chord.scale = CHORD_MINOR;
    cfg.chord.type = CHORD_SEVENTH;
    cfg.chord.voicing = CHORD_INV2;
    pf_config(&p, &cfg);
    pf_chord(&p, 1);
    pf_arp(&p, 1);
    pf_seq(&p, 1);
    pf_key(&p, 68, 100);
    blocks(2);
    CHECK(p.seq.key == 8, "the chord on A flat: %d", p.seq.key);
    pf_key(&p, 68, 0);
    pf_key(&p, 64, 100);
    blocks(2);
    CHECK(p.seq.key == 3, "a key outside the scale plays the degree under it: %d", p.seq.key);
    pf_all_off(&p);
    blocks(1);
    CHECK(!sounding(), "all off: silent");
}

static void test_full(void)
{
    uint32_t i;
    fresh();
    for (i = 0; i < PF_QUEUE + 51u; i++)         /* (the last one kept is a note on) */
        pf_key(&p, 60, (int)(i & 1u));
    blocks(1);
    CHECK(p.q_head == p.q_tail && sounding() == 1, "a full queue keeps the first, in order: %d", sounding());
    pf_key(&p, 60, 0);
    blocks(1);
    CHECK(!sounding(), "and takes the next ones again");
}

static void test_fields(void)            /* the settings by number, as the editor page has them */
{
    static const struct { int field, lo, hi; } SPAN[] = {
        {PF_ARP_MODE, 0, ARP_NMODE - 1}, {PF_ARP_RANGE, 1, ARP_RANGE_MAX}, {PF_TEMPO, ARP_BPM_MIN, ARP_BPM_MAX},
        {PF_ARP_DIV, 0, ARP_NDIV - 1}, {PF_ARP_GATE, ARP_GATE_MIN, ARP_GATE_MAX}, {PF_ARP_LATCH, 0, 1},
        {PF_TRACK, 1, SEQ_STEPS_MAX}, {PF_TRACK + 4 * 3 + 3, 0, 127}, {PF_SEQ_DIV, 0, ARP_NDIV - 1},
        {PF_SEQ_GATE, ARP_GATE_MIN, ARP_GATE_MAX}, {PF_KEY, 0, 11}, {PF_SCALE, 0, CHORD_NSCALE - 1},
        {PF_TYPE, 0, CHORD_NTYPE - 1}, {PF_VOICING, 0, CHORD_NVOICING - 1}};
    pf_cfg_t c, was;
    uint32_t i;
    int f;
    pf_defaults(&c);
    for (i = 0; i < sizeof SPAN / sizeof SPAN[0]; i++) {
        f = SPAN[i].field;
        CHECK(pf_set(&c, f, SPAN[i].lo) && pf_get(&c, f) == SPAN[i].lo, "field %d at its lowest", f);
        CHECK(pf_set(&c, f, SPAN[i].hi) && pf_get(&c, f) == SPAN[i].hi, "field %d at its highest", f);
        was = c;
        CHECK(!pf_set(&c, f, SPAN[i].lo - 1) && !pf_set(&c, f, SPAN[i].hi + 1) && !pf_set(&c, f, SPAN[i].lo + 256),
              "field %d past its range", f);
        CHECK(!memcmp(&c, &was, sizeof c), "field %d kept", f);
    }
    f = PF_TRACK + 4;                    /* the second track: 16 steps, 9 pulses, turned by 12; then 8 steps */
    CHECK(pf_set(&c, f, 16) && pf_set(&c, f + 1, 9) && pf_set(&c, f + 2, 12), "a track");
    CHECK(pf_set(&c, f, 8) && pf_get(&c, f + 1) == 8 && pf_get(&c, f + 2) == 7, "a shorter track");
    CHECK(!pf_set(&c, f + 1, 9) && !pf_set(&c, f + 2, 8), "more than its steps");
    CHECK(c.seq.t[1].steps == 8 && pf_cfg_valid(&c), "the second track's");
    for (f = 0; f < PF_NFIELD; f++) {    /* every number its own setting */
        int g, v = pf_get(&c, f), other = 0;
        pf_cfg_t d = c;
        if (!pf_set(&d, f, v + 1) && !pf_set(&d, f, v - 1))
            CHECK(0, "field %d does not move", f);
        for (g = 0; g < PF_NFIELD; g++)
            other += g != f && pf_get(&d, g) != pf_get(&c, g);
        CHECK(!other || (f >= PF_TRACK && f < PF_SEQ_DIV && (f - PF_TRACK) % 4 == 0), "field %d moves %d others", f, other);
    }
    CHECK(!pf_set(&c, PF_NFIELD, 1) && !pf_set(&c, -1, 1), "no such field");
}

int main(void)
{
    test_fields();
    test_through();
    test_chord();
    test_arp();
    test_seq();
    test_follow();
    test_full();
    printf("test_perform: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
