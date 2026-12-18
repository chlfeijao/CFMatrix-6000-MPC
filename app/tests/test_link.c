/* Copyright (c) 2026 Conte Audio Lab */
/* Ableton Link as MIDI clock (ui/link_clock.c) on a session's timeline of its own: the main loop scheduling every
 * 16 ms, the render taking what is due every 256 samples. 24 clocks a beat, on time, the first on a bar line aligning
 * the counts (no start while the session is stopped); a tempo change followed; the session's start on its next bar line
 * and stop soon after; let go and taken again; a session joined while it plays: aligned and started on its bar line. */
#include <stdio.h>

#include "link_clock.h"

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

/* the session: a straight line from (t_ref, ub_ref) at mpb us a beat */
static int64_t now_us, t_ref, ub_ref = 0;
static int32_t mpb = 500000;           /* 120 BPM */
static int sess_playing;
static int64_t sess_play_ub;

static int64_t tl_now(void) { return now_us; }
static int64_t tl_beat_at(int64_t us) { return ub_ref + (us - t_ref) * AJL_BEAT / mpb; }
static int64_t tl_time_at(int64_t ub) { return t_ref + (ub - ub_ref) * mpb / AJL_BEAT; }
static int64_t tl_phase(int64_t ub, int64_t q) { return ((ub % q) + q) % q; }
static uint32_t tl_t24(int64_t us) { return (uint32_t)(us * 24); }
static int tl_playing(void) { return sess_playing; }
static int64_t tl_play_beat(void) { return sess_play_ub; }
static const ajl_timeline_t TL = {tl_now, tl_beat_at, tl_time_at, tl_phase, tl_t24, tl_playing, tl_play_beat};

static void set_tempo(int32_t m)       /* the beat now kept */
{
    ub_ref = tl_beat_at(now_us);
    t_ref = now_us;
    mpb = m;
}

#define MAXEV 8192
static struct {
    int64_t due_us, got_us;            /* the clock's time; when the render took it */
    int flags;
} ev[MAXEV];
static int nev;

static ajl_clock_t lc;
static int follow = 1;
static int32_t lead24;                 /* the render's lead; below zero: past the clock's time (a later output) */

/* run for us microseconds: the main loop every 16 ms, a 256-sample block every 5805 us */
static void run(int64_t us)
{
    int64_t end = now_us + us, next_frame = now_us, next_block = now_us;
    while (now_us < end) {
        if (now_us >= next_frame) {
            ajl_schedule(&lc, &TL, follow);
            next_frame += 16000;
        }
        if (now_us >= next_block) {
            int f;
            uint32_t n24 = tl_t24(now_us);
            while ((f = ajl_due(&lc, n24, (uint32_t)lead24)) != 0) {
                if (nev < MAXEV) {
                    uint32_t i = (lc.tail - 1u) % AJL_RING;
                    ev[nev].due_us = (int64_t)(lc.t24[i] / 24u);
                    ev[nev].got_us = now_us;
                    ev[nev].flags = f;
                    nev++;
                }
            }
            next_block += 5805;
        }
        now_us += 100;
    }
}

int main(void)
{
    int i, starts = 0, first = -1;
    int64_t bar;
    int64_t spacing;
    ajl_init(&lc);
    now_us = t_ref = 1234567;          /* (not on a beat) */
    ub_ref = 1700000;

    /* following: the first clock on the next bar line, aligning, not starting (the session is stopped); 24 a beat,
     * each at its time */
    run(4000000);
    CHECK(lc.active, "following");
    CHECK(nev > 0 && ev[0].flags == (AJL_CLOCK | AJL_ALIGN), "the first clock aligns, nothing started (flags %d)",
          nev ? ev[0].flags : -1);
    CHECK(nev > 0 && tl_phase(tl_beat_at(ev[0].due_us), AJL_QUANTUM) < 2 ||
              tl_phase(tl_beat_at(ev[0].due_us), AJL_QUANTUM) > AJL_QUANTUM - 2,
          "the first clock on a bar line (phase %lld)", (long long)tl_phase(tl_beat_at(ev[0].due_us), AJL_QUANTUM));
    for (i = 0; i < nev; i++)
        starts += (ev[i].flags & (AJL_START | AJL_ALIGN)) != 0;
    CHECK(starts == 1, "one alignment, no start (%d)", starts);
    for (i = 1; i < nev; i++) {
        spacing = ev[i].due_us - ev[i - 1].due_us;
        if (spacing < 20832 || spacing > 20835)
            break;
    }
    CHECK(i == nev, "24 clocks a beat at 120 BPM: 20833 us apart (clock %d: %lld)", i,
          (long long)(i < nev ? ev[i].due_us - ev[i - 1].due_us : 0));
    for (i = 0; i < nev; i++)
        if (ev[i].got_us < ev[i].due_us || ev[i].got_us - ev[i].due_us > 5900)
            break;
    CHECK(i == nev, "each taken in the block it falls due in (clock %d)", i);
    {   /* (about 2 s of clocks after a bar line at most 2 s away: 48 a second) */
        int64_t span = ev[nev - 1].due_us - ev[0].due_us;
        CHECK(nev - 1 == (int)((span + 10416) / 20833), "no clock lost: %d in %lld us", nev, (long long)span);
    }

    /* a tempo change: 100 BPM, 25000 us apart from the next clock scheduled after it */
    nev = 0;
    set_tempo(600000);
    run(3000000);
    CHECK(nev > 100, "clocks at 100 BPM (%d)", nev);
    for (i = 6; i < nev; i++)          /* (the first few were scheduled before the change) */
        if (ev[i].due_us - ev[i - 1].due_us < 24998 || ev[i].due_us - ev[i - 1].due_us > 25002)
            break;
    CHECK(i == nev, "25000 us apart at 100 BPM (clock %d)", i);

    /* the session starts mid-bar (Live's play pressed between bar lines): a start on the next bar line, where Live
     * starts its clips, nothing before */
    nev = 0;
    sess_play_ub = tl_beat_at(now_us) + AJL_BEAT;
    sess_play_ub -= tl_phase(sess_play_ub, AJL_BEAT);
    if (tl_phase(sess_play_ub, AJL_QUANTUM) == 0)
        sess_play_ub += AJL_BEAT;
    bar = sess_play_ub - tl_phase(sess_play_ub, AJL_QUANTUM) + AJL_QUANTUM;
    sess_playing = 1;
    run(4000000);
    for (i = 0; i < nev; i++)
        if (ev[i].flags & AJL_START) {
            first = i;
            break;
        }
    CHECK(first >= 0, "a start when the session starts");
    CHECK(first >= 0 && tl_beat_at(ev[first].due_us) + 2 >= bar && tl_beat_at(ev[first].due_us) <= bar + 2,
          "on the next bar line (%lld, the bar %lld, pressed at %lld)",
          first >= 0 ? (long long)tl_beat_at(ev[first].due_us) : -1, (long long)bar, (long long)sess_play_ub);

    /* it stops: a stop on the next clock scheduled (those already in the ring first: AJL_AHEAD_US at most), then
     * clocks go on (tempo kept) */
    nev = 0;
    sess_playing = 0;
    {
        int64_t at = now_us;
        run(1000000);
        for (i = 0; i < nev && !(ev[i].flags & AJL_STOP); i++)
            ;
        CHECK(i < nev && ev[i].got_us - at <= AJL_AHEAD_US + 16000 + 5900, "a stop soon (%lld us)",
              i < nev ? (long long)(ev[i].got_us - at) : -1);
    }
    CHECK(nev > 30, "clocks go on after the stop (%d)", nev);

    /* let go: no more clocks once the ring plays out, and not active */
    follow = 0;
    run(200000);
    nev = 0;
    run(1000000);
    CHECK(!lc.active && nev == 0, "let go: nothing (%d clocks, active %d)", nev, lc.active);

    /* taken again: a bar line, aligned (the session stopped: no start) */
    follow = 1;
    run(4500000);
    CHECK(nev > 0 && ev[0].flags == (AJL_CLOCK | AJL_ALIGN), "taken again: aligned first (flags %d)",
          nev ? ev[0].flags : -1);
    CHECK(nev > 0 && tl_phase(tl_beat_at(ev[0].due_us) + 1, AJL_QUANTUM) < 3, "on a bar line");

    /* the timeline jumps (another session's phase taken): again from a bar line, aligned */
    nev = 0;
    ub_ref += 2500000;
    run(4500000);
    starts = 0;
    for (i = 0; i < nev; i++)
        starts += (ev[i].flags & AJL_ALIGN) != 0;
    CHECK(starts == 1, "a jump: aligned again (%d)", starts);

    /* a session joined while it plays: its bar line aligned and started at once */
    follow = 0;
    run(200000);
    sess_playing = 1;
    sess_play_ub = tl_beat_at(now_us) - 3 * AJL_BEAT;
    follow = 1;
    nev = 0;
    run(4500000);
    CHECK(nev > 0 && ev[0].flags == (AJL_CLOCK | AJL_ALIGN | AJL_START), "joined playing: aligned and started (flags %d)",
          nev ? ev[0].flags : -1);
    CHECK(nev > 0 && tl_phase(tl_beat_at(ev[0].due_us) + 1, AJL_QUANTUM) < 3, "on its bar line");

    /* a lead below zero (GLOBAL's LINK OFFSET past the lead): each clock taken after its time, not before */
    lead24 = -24 * 8000;
    run(500000);
    nev = 0;
    run(2000000);
    for (i = 0; i < nev; i++)
        if (ev[i].got_us - ev[i].due_us < 8000 || ev[i].got_us - ev[i].due_us > 8000 + 5900)
            break;
    CHECK(nev > 30 && i == nev, "8 ms later: each in the first block 8 ms past its time (clock %d of %d)", i, nev);

    printf("test_link: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
