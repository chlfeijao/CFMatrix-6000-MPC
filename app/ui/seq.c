/* Copyright (c) 2026 Conte Audio Lab */
/* The Euclidean sequencer (seq.h). A track of n steps and k pulses plays on step i when (i x k) mod n < k: the
 * pulses as evenly spread as whole steps allow (Bresenham's line; a rotation of Bjorklund's pattern), the first on
 * step 0. ROTATE r starts the pattern r steps later. */
#include "seq.h"

#include "arp.h"

#define PERIOD (60u * ARP_RATE)
#define VELOCITY 100

void seq_defaults(seq_cfg_t *c)
{
    static const seq_track_t T[SEQ_TRACKS] = {{16, 4, 0, 36}, {16, 3, 2, 48}, {12, 5, 0, 55}, {16, 0, 0, 60}};
    int i;
    for (i = 0; i < SEQ_TRACKS; i++)
        c->t[i] = T[i];
    c->div = ARP_DIV_16;
    c->gate = 50;
}

int seq_cfg_valid(const seq_cfg_t *c)
{
    int i;
    for (i = 0; i < SEQ_TRACKS; i++) {
        const seq_track_t *t = &c->t[i];
        if (t->steps < 1 || t->steps > SEQ_STEPS_MAX || t->pulses > t->steps || t->rotate >= t->steps || t->note > 127)
            return 0;
    }
    return c->div < ARP_NDIV && c->gate >= ARP_GATE_MIN && c->gate <= ARP_GATE_MAX;
}

int seq_hit(const seq_track_t *t, int step)
{
    int n = t->steps, i;
    if (n < 1 || step < 0 || step >= n)
        return 0;
    i = (step + n - t->rotate % n) % n;
    return (i * t->pulses) % n < t->pulses;
}

void seq_init(seq_t *s, seq_emit_fn emit, seq_tick_fn tick_out, void *ctx)
{
    uint8_t *p = (uint8_t *)s;
    uint32_t i;
    for (i = 0; i < sizeof *s; i++)
        p[i] = 0;
    seq_defaults(&s->cfg);
    s->emit = emit;
    s->tick_out = tick_out;
    s->ctx = ctx;
    for (i = 0; i < SEQ_TRACKS; i++)
        s->sounding[i] = -1;
}

static void silence(seq_t *s, int t)
{
    if (s->sounding[t] >= 0) {
        s->emit(s->ctx, s->sounding[t], 0);
        s->sounding[t] = -1;
    }
}

static void silence_all(seq_t *s)
{
    int t;
    for (t = 0; t < SEQ_TRACKS; t++)
        silence(s, t);
}

static void step(seq_t *s, int bpm)
{
    uint32_t per = 24u / (uint32_t)arp_steps_per_beat(s->cfg.div), len;
    int t, note;
    len = s->ext && s->clock_period ? s->clock_period * per : PERIOD / ((uint32_t)bpm * 24u) * per;
    for (t = 0; t < SEQ_TRACKS; t++) {
        const seq_track_t *k = &s->cfg.t[t];
        if (!seq_hit(k, (int)(s->count % k->steps)))
            continue;
        silence(s, t);
        note = k->note + s->key + 12 * s->octave;
        while (note > 127)
            note -= 12;
        while (note < 0)
            note += 12;
        s->emit(s->ctx, note, VELOCITY);
        s->sounding[t] = note;
        s->gate_left[t] = len * s->cfg.gate / 100u;
    }
    s->count++;
}

static void tick(seq_t *s, int bpm)
{
    if (s->ticks % (24 / arp_steps_per_beat(s->cfg.div)) == 0)
        step(s, bpm);
    s->ticks = (s->ticks + 1) % 24;
}

void seq_set_running(seq_t *s, int on)
{
    silence_all(s);
    s->running = on != 0;
    s->ticks = 0;
    s->count = 0;
    s->key = s->octave = 0;
    s->phase = 0;
    s->restart = s->running;                       /* the first tick (and step) at once */
}

void seq_run(seq_t *s, uint32_t samples, int bpm)
{
    int t;
    if (s->since_clock < ARP_EXT_TIMEOUT)
        s->since_clock += samples;
    if (s->ext && s->since_clock >= ARP_EXT_TIMEOUT) {
        s->ext = 0;
        s->clock_period = 0;
    }
    if (s->cfg.gate < ARP_GATE_MAX)
        for (t = 0; t < SEQ_TRACKS; t++)
            if (s->sounding[t] >= 0) {
                if (samples >= s->gate_left[t])
                    silence(s, t);
                else
                    s->gate_left[t] -= samples;
            }
    if (!s->running || s->ext)
        return;
    if (s->restart) {
        s->restart = 0;
        tick(s, bpm);
        if (s->tick_out)
            s->tick_out(s->ctx);
    }
    s->phase += samples * (uint32_t)bpm * 24u;
    while (s->phase >= PERIOD) {
        s->phase -= PERIOD;
        tick(s, bpm);
        if (s->tick_out)
            s->tick_out(s->ctx);
    }
}

void seq_clock(seq_t *s)
{
    if (s->ext && s->since_clock > 0 && s->since_clock < ARP_EXT_TIMEOUT)
        s->clock_period = s->since_clock;
    s->ext = 1;
    s->since_clock = 0;
    if (s->running)
        tick(s, 120);
}

void seq_start(seq_t *s)
{
    s->ticks = 0;
    s->count = 0;
}

void seq_stop(seq_t *s) { silence_all(s); }

void seq_key(seq_t *s, int note) { s->key = note % 12; }

void seq_octave(seq_t *s, int dir)
{
    int o = s->octave + dir;
    if (o >= -SEQ_OCTAVE_MAX && o <= SEQ_OCTAVE_MAX)
        s->octave = o;
}
