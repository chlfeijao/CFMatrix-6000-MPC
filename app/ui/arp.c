/* Copyright (c) 2026 Conte Audio Lab */
/* The arpeggiator (arp.h). Its own tempo counts in whole samples: a step is due when the phase, growing by
 * bpm x (steps a beat) every sample, reaches 60 x ARP_RATE, so no rounding drifts the tempo. Under MIDI clock a step
 * falls every 24 / (steps a beat) clocks, counted from the first clock or the last MIDI start. */
#include "arp.h"

#define PERIOD (60u * ARP_RATE)

static const uint8_t STEPS_PER_BEAT[ARP_NDIV] = {1, 2, 3, 4, 6, 8};   /* 1/4 1/8 1/8T 1/16 1/16T 1/32 */

int arp_steps_per_beat(int div) { return STEPS_PER_BEAT[div >= 0 && div < ARP_NDIV ? div : ARP_DIV_16]; }

void arp_defaults(arp_cfg_t *c)
{
    c->mode = ARP_UP;
    c->range = 1;
    c->div = ARP_DIV_16;
    c->gate = 50;
    c->latch = 0;
    c->bpm = 120;
}

int arp_cfg_valid(const arp_cfg_t *c)
{
    return c->mode < ARP_NMODE && c->range >= 1 && c->range <= ARP_RANGE_MAX && c->div < ARP_NDIV
           && c->gate >= ARP_GATE_MIN && c->gate <= ARP_GATE_MAX && c->latch <= 1 && c->bpm >= ARP_BPM_MIN
           && c->bpm <= ARP_BPM_MAX;
}

void arp_init(arp_t *r, arp_emit_fn emit, void *ctx)
{
    uint8_t *p = (uint8_t *)r;
    uint32_t i;
    for (i = 0; i < sizeof *r; i++)
        p[i] = 0;
    arp_defaults(&r->cfg);
    r->emit = emit;
    r->ctx = ctx;
    r->sounding = -1;
    r->rnd = 0x2545F491u;
}

static void silence(arp_t *r)
{
    if (r->sounding >= 0) {
        r->emit(r->ctx, r->sounding, 0);
        r->sounding = -1;
    }
}

static int pattern_len(const arp_t *r)
{
    int l = r->n * r->cfg.range;
    return r->cfg.mode == ARP_UPDOWN && l > 1 ? 2 * l - 2 : l;
}

static uint32_t next_rnd(arp_t *r)
{
    uint32_t x = r->rnd;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return r->rnd = x;
}

/* step i of the pattern: the chord sorted low to high (or as played, ORDER), repeated an octave up `range` times */
static void pattern_note(arp_t *r, int i, int *note, int *vel)
{
    uint8_t n[ARP_MAXN], v[ARP_MAXN];
    int l = r->n * r->cfg.range, k, a, b;
    for (a = 0; a < r->n; a++) {
        n[a] = r->note[a];
        v[a] = r->vel[a];
    }
    if (r->cfg.mode != ARP_ORDER)
        for (a = 1; a < r->n; a++)
            for (b = a; b > 0 && n[b - 1] > n[b]; b--) {
                uint8_t t = n[b];
                n[b] = n[b - 1];
                n[b - 1] = t;
                t = v[b];
                v[b] = v[b - 1];
                v[b - 1] = t;
            }
    switch (r->cfg.mode) {
    case ARP_DOWN: k = l - 1 - i; break;
    case ARP_UPDOWN: k = i < l ? i : 2 * l - 2 - i; break;
    case ARP_RANDOM: k = (int)(next_rnd(r) % (uint32_t)l); break;
    default: k = i; break;
    }
    *note = n[k % r->n] + 12 * (k / r->n);
    while (*note > 127)
        *note -= 12;
    *vel = v[k % r->n];
}

static void step(arp_t *r)
{
    int len = pattern_len(r), note, vel;
    silence(r);
    if (!len)
        return;
    if (r->pos >= len)
        r->pos = 0;
    pattern_note(r, r->pos, &note, &vel);
    r->pos = (r->pos + 1) % len;
    r->emit(r->ctx, note, vel);
    r->sounding = note;
    if (r->ext) {
        uint32_t clock = r->clock_period ? r->clock_period : PERIOD / (24u * r->cfg.bpm);
        r->gate_left = clock * (24u / (uint32_t)arp_steps_per_beat(r->cfg.div)) * r->cfg.gate / 100u;
    }
}

static void drop_chord(arp_t *r)
{
    silence(r);
    r->n = r->held = 0;
    r->pos = 0;
    r->restart = 0;
}

void arp_clear(arp_t *r) { drop_chord(r); }

void arp_set_on(arp_t *r, int on)
{
    drop_chord(r);
    r->on = on != 0;
}

static void remove_at(arp_t *r, int i)
{
    for (; i + 1 < r->n; i++) {
        r->note[i] = r->note[i + 1];
        r->vel[i] = r->vel[i + 1];
        r->down[i] = r->down[i + 1];
    }
    r->n--;
}

void arp_set_latch(arp_t *r, int latch)
{
    int i;
    r->cfg.latch = latch != 0;
    if (latch)
        return;
    for (i = r->n - 1; i >= 0; i--)
        if (!r->down[i])
            remove_at(r, i);
    if (!r->n)
        drop_chord(r);
}

void arp_note(arp_t *r, int note, int velocity)
{
    int i;
    for (i = 0; i < r->n && r->note[i] != note; i++)
        ;
    if (velocity > 0) {
        if (r->cfg.latch && r->held == 0 && r->n)  /* the first key after letting go: a new chord */
            drop_chord(r), i = 0;
        if (i == r->n) {
            if (r->n == ARP_MAXN)
                return;
            r->note[r->n] = (uint8_t)note;
            r->down[r->n] = 0;
            if (++r->n == 1) {
                r->pos = 0;
                r->restart = 1;
            }
        }
        r->vel[i] = (uint8_t)velocity;
        if (!r->down[i]) {
            r->down[i] = 1;
            r->held++;
        }
        return;
    }
    if (i == r->n || !r->down[i])
        return;
    r->down[i] = 0;
    r->held--;
    if (!r->cfg.latch) {
        remove_at(r, i);
        if (!r->n)
            drop_chord(r);
    }
}

void arp_run(arp_t *r, uint32_t samples)
{
    uint32_t gate_end;
    if (r->since_clock < ARP_EXT_TIMEOUT)
        r->since_clock += samples;
    if (r->ext && r->since_clock >= ARP_EXT_TIMEOUT) {
        r->ext = 0;
        r->clock_period = 0;
    }
    if (!r->on)
        return;
    if (r->ext) {                                  /* the steps come with the clock: only the gate here */
        r->restart = 0;
        if (r->sounding >= 0 && r->cfg.gate < ARP_GATE_MAX) {
            if (samples >= r->gate_left)
                silence(r);
            else
                r->gate_left -= samples;
        }
        return;
    }
    if (r->restart) {
        r->restart = 0;
        r->phase = 0;
        step(r);
    }
    if (!r->n)
        return;
    gate_end = PERIOD / 100u * r->cfg.gate;
    r->phase += samples * r->cfg.bpm * (uint32_t)arp_steps_per_beat(r->cfg.div);
    while (r->phase >= PERIOD) {
        r->phase -= PERIOD;
        step(r);
    }
    if (r->cfg.gate < ARP_GATE_MAX && r->phase >= gate_end)
        silence(r);
}

void arp_clock(arp_t *r)
{
    int per = 24 / arp_steps_per_beat(r->cfg.div);
    if (r->ext && r->since_clock > 0 && r->since_clock < ARP_EXT_TIMEOUT)
        r->clock_period = r->since_clock;
    if (!r->ext) {
        r->ext = 1;
        r->clocks = 0;
    }
    r->since_clock = 0;
    if (r->on && r->n && r->clocks % per == 0)
        step(r);
    r->clocks = (r->clocks + 1) % 24;
}

void arp_start(arp_t *r)
{
    r->clocks = 0;
    r->pos = 0;
}

void arp_stop(arp_t *r) { silence(r); }

void arp_free(arp_t *r)
{
    r->ext = 0;
    r->clock_period = 0;
    r->since_clock = ARP_EXT_TIMEOUT;
    r->restart = r->n > 0;
}
