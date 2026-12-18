/* Copyright (c) 2026 Conte Audio Lab */
/* Ableton Link as MIDI clock: see link_clock.h. */
#include "link_clock.h"

#define CLOCKS 24
#define LATE_UB AJL_BEAT                /* the timeline jumped this far from the clocks: start again on a bar */

void ajl_init(ajl_clock_t *lc)
{
    lc->head = lc->tail = 0;
    lc->active = 0;
    lc->beat_ub = -1;
    lc->k = 0;
    lc->playing = 0;
    lc->start_ub = -1;
    lc->stop = 0;
    lc->align = 0;
    lc->clocks = 0;
}

static int64_t clock_ub(const ajl_clock_t *lc)
{
    return lc->beat_ub + (int64_t)(lc->k * 125000 / 3);   /* k x 1,000,000 / 24 */
}

/* the first clock: on the next bar line, aligned, and started if the session plays */
static void begin(ajl_clock_t *lc, const ajl_timeline_t *tl, int64_t ub)
{
    lc->beat_ub = ub - tl->phase(ub, AJL_QUANTUM) + AJL_QUANTUM;
    lc->k = 0;
    lc->align = 1;
    lc->playing = tl->playing();
    lc->start_ub = lc->playing ? lc->beat_ub : -1;
    lc->stop = 0;
    lc->active = 1;
}

void ajl_schedule(ajl_clock_t *lc, const ajl_timeline_t *tl, int follow)
{
    int64_t now, ub;
    int p;
    if (!follow || (ub = tl->beat_at(now = tl->now())) < 0) {
        lc->active = 0;
        lc->beat_ub = -1;
        return;
    }
    if (lc->beat_ub < 0 || clock_ub(lc) < ub - LATE_UB || clock_ub(lc) > ub + AJL_QUANTUM + LATE_UB)
        begin(lc, tl, ub);
    p = tl->playing();
    if (p != lc->playing) {
        lc->playing = p;
        if (p) {          /* on the bar line it took effect at, else the next one: where Live starts its clips */
            int64_t at = tl->play_beat(), next = lc->k ? lc->beat_ub + AJL_BEAT : lc->beat_ub;
            int64_t on = at - tl->phase(at, AJL_QUANTUM);
            if (on < at)
                on += AJL_QUANTUM;
            while (on < next)
                on += AJL_QUANTUM;
            lc->start_ub = on;
        } else {
            lc->stop = 1;
            lc->start_ub = -1;
        }
    }
    while (lc->head - lc->tail < AJL_RING) {
        int64_t t = tl->time_at(clock_ub(lc));
        uint32_t i = lc->head % AJL_RING;
        uint8_t f = AJL_CLOCK;
        if (t - now > AJL_AHEAD_US)
            break;
        if (lc->align) {
            f |= AJL_ALIGN;
            lc->align = 0;
        }
        if (lc->stop) {
            f |= AJL_STOP;
            lc->stop = 0;
        }
        if (lc->k == 0 && lc->start_ub >= 0 && lc->beat_ub >= lc->start_ub) {
            f |= AJL_START;
            lc->start_ub = -1;
        }
        lc->t24[i] = tl->t24(t);
        lc->flags[i] = f;
        lc->head = lc->head + 1u;                  /* (the entry first: the render reads up to head) */
        lc->clocks++;
        if (++lc->k == CLOCKS) {
            lc->k = 0;
            lc->beat_ub += AJL_BEAT;
        }
    }
}

int ajl_due(ajl_clock_t *lc, uint32_t now24, uint32_t lead24)
{
    uint32_t i;
    int f;
    if (lc->tail == lc->head)
        return 0;
    i = lc->tail % AJL_RING;
    if ((int32_t)(now24 + lead24 - lc->t24[i]) < 0)
        return 0;
    f = lc->flags[i];
    lc->tail = lc->tail + 1u;
    return f;
}
