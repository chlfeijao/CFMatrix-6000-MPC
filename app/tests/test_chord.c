/* Copyright (c) 2026 Conte Audio Lab */
/* Chord mode (ui/chord.c): the chords of each degree, keys outside the scale, the shapes, the voicings, the parallel
 * scales, and the notes held and let go (a note shared by two chords, chord mode switched while held). */
#include <stdio.h>
#include <string.h>

#include "chord.h"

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

static int on[128];                                /* the notes sounding, as the synth would hold them */
static int strikes;

static void emit(void *ctx, int note, int vel)
{
    (void)ctx;
    if (vel) {
        on[note] = 1;
        strikes++;
    } else {
        on[note] = 0;
    }
}

static int sounding(void)
{
    int i, n = 0;
    for (i = 0; i < 128; i++)
        n += on[i];
    return n;
}

static int same(const uint8_t *got, int n, const int *want, int m)
{
    int i;
    if (n != m)
        return 0;
    for (i = 0; i < n; i++)
        if (got[i] != want[i])
            return 0;
    return 1;
}

static int build(int key, int scale, int type, int voicing, int note, uint8_t *out)
{
    chord_cfg_t c = {(uint8_t)key, (uint8_t)scale, (uint8_t)type, (uint8_t)voicing};
    return chord_build(&c, note, 0, out);
}

static void test_degrees(void)
{
    uint8_t o[CHORD_MAX];
    int n;
    static const int C[] = {60, 64, 67}, Dm[] = {62, 65, 69}, Bdim[] = {71, 74, 77}, G7[] = {67, 71, 74, 77};
    static const int Am_in_A[] = {57, 60, 64}, Fsm_in_D[] = {66, 69, 73};
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, C, 3), "C major, the I: C E G");
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 62, o);
    CHECK(same(o, n, Dm, 3), "C major, the ii: D F A");
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 71, o);
    CHECK(same(o, n, Bdim, 3), "C major, the vii: B D F");
    n = build(0, CHORD_MAJOR, CHORD_SEVENTH, CHORD_CLOSE, 67, o);
    CHECK(same(o, n, G7, 4), "C major, the V7: G B D F");
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 61, o);
    CHECK(same(o, n, C, 3), "C# is outside C major: the degree under it, C");
    n = build(9, CHORD_MINOR, CHORD_TRIAD, CHORD_CLOSE, 57, o);
    CHECK(same(o, n, Am_in_A, 3), "A minor, the i: A C E");
    n = build(2, CHORD_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 66, o);
    CHECK(same(o, n, Fsm_in_D, 3), "D major, the iii: F# A C#");
}

static void test_shapes(void)
{
    uint8_t o[CHORD_MAX];
    int n;
    static const int sus4[] = {60, 65, 67}, sus2[] = {60, 62, 67}, power[] = {60, 67, 72}, add9[] = {60, 64, 67, 74};
    static const int ninth[] = {60, 64, 67, 71, 74}, fourths[] = {62, 67, 72}, eleventh[] = {60, 64, 67, 71, 74, 77};
    n = build(0, CHORD_MAJOR, CHORD_SUS4, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, sus4, 3), "sus 4");
    n = build(0, CHORD_MAJOR, CHORD_SUS2, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, sus2, 3), "sus 2");
    n = build(0, CHORD_MAJOR, CHORD_POWER, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, power, 3), "power: root, fifth, octave");
    n = build(0, CHORD_MAJOR, CHORD_ADD9, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, add9, 4), "add 9");
    n = build(0, CHORD_MAJOR, CHORD_NINTH, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, ninth, 5), "the I's ninth: maj9");
    n = build(0, CHORD_MAJOR, CHORD_ELEVENTH, CHORD_CLOSE, 60, o);
    CHECK(same(o, n, eleventh, 6), "eleventh: six notes");
    n = build(0, CHORD_MAJOR, CHORD_FOURTHS, CHORD_CLOSE, 62, o);
    CHECK(same(o, n, fourths, 3), "fourths in the scale: D G C");
}

static void test_voicings(void)
{
    uint8_t o[CHORD_MAX];
    int n;
    static const int inv1[] = {64, 67, 72}, inv2[] = {67, 72, 76}, open[] = {60, 67, 76}, bass[] = {48, 60, 64, 67};
    static const int pm[] = {63, 67, 70}, pmin[] = {63, 66, 70};
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_INV1, 60, o);
    CHECK(same(o, n, inv1, 3), "first inversion: E G C");
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_INV2, 60, o);
    CHECK(same(o, n, inv2, 3), "second inversion: G C E");
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_OPEN, 60, o);
    CHECK(same(o, n, open, 3), "open: C G E");
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_BASS, 60, o);
    CHECK(same(o, n, bass, 4), "bass: the root an octave under");
    n = build(5, CHORD_PAR_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 63, o);
    CHECK(same(o, n, pm, 3), "parallel major: every key its own major triad (the key does not count)");
    n = build(0, CHORD_PAR_MINOR, CHORD_TRIAD, CHORD_CLOSE, 63, o);
    CHECK(same(o, n, pmin, 3), "parallel minor: Eb Gb Bb");
    {   /* AUTO: C then F, near each other (F's second inversion C F A, not F A C a fourth up) */
        chord_cfg_t c = {0, CHORD_MAJOR, CHORD_TRIAD, CHORD_AUTO};
        int center, f;
        n = chord_build(&c, 60, 0, o);
        center = (o[0] + o[1] + o[2]) / 3;
        f = chord_build(&c, 65, center, o);
        CHECK(f == 3 && o[0] >= 57 && o[2] <= 72, "AUTO keeps F near C: %d %d %d", o[0], o[1], o[2]);
    }
    n = build(0, CHORD_MAJOR, CHORD_TRIAD, CHORD_CLOSE, 125, o);
    CHECK(n >= 1 && o[n - 1] <= 127, "notes past 127 left out");
}

static void test_holding(void)
{
    chord_t ch;
    chord_init(&ch, emit, 0);
    memset(on, 0, sizeof on);
    chord_note(&ch, 60, 100);
    CHECK(sounding() == 1 && on[60], "off: a note is itself");
    chord_note(&ch, 60, 0);
    CHECK(sounding() == 0, "and ends");
    ch.on = 1;
    chord_note(&ch, 60, 100);
    CHECK(sounding() == 3 && on[60] && on[64] && on[67], "on: C E G");
    chord_note(&ch, 64, 100);                      /* E minor: E G B, G and E shared */
    CHECK(sounding() == 4 && on[71], "a second chord: C E G B sounding");
    chord_note(&ch, 60, 0);
    CHECK(sounding() == 3 && !on[60] && on[64] && on[67] && on[71], "C let go: E G B, the shared notes kept");
    ch.on = 0;
    chord_note(&ch, 64, 0);
    CHECK(sounding() == 0, "turned off while held: its release still ends the chord");
    ch.on = 1;
    strikes = 0;
    chord_note(&ch, 62, 100);
    chord_note(&ch, 62, 100);                      /* struck again (MIDI): the chord again, nothing left over */
    chord_note(&ch, 62, 0);
    CHECK(sounding() == 0 && strikes == 6, "a repeated note: struck twice, all ended");
    chord_note(&ch, 67, 100);
    chord_clear(&ch);
    CHECK(sounding() == 0, "clear: every note off");
    chord_note(&ch, 67, 0);
    CHECK(sounding() == 0, "a release after clear does nothing");
}

static void test_defaults(void)
{
    chord_cfg_t c;
    chord_defaults(&c);
    CHECK(chord_cfg_valid(&c), "the defaults are valid");
    c.type = CHORD_NTYPE;
    CHECK(!chord_cfg_valid(&c), "an unknown type refused");
    memset(&c, 0, sizeof c);
    CHECK(chord_cfg_valid(&c), "all zero (settings saved before chord mode) is valid: C major triads");
}

int main(void)
{
    test_degrees();
    test_shapes();
    test_voicings();
    test_holding();
    test_defaults();
    printf("test_chord: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
