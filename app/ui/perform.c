/* Copyright (c) 2026 Conte Audio Lab */
#include "perform.h"

#include "mx_libc.h"

enum { Q_KEY, Q_ARP, Q_CHORD, Q_SEQ, Q_OCTAVE, Q_ALL_OFF };

void pf_defaults(pf_cfg_t *c)
{
    memset(c, 0, sizeof *c);
    arp_defaults(&c->arp);
    seq_defaults(&c->seq);
    chord_defaults(&c->chord);
}

int pf_cfg_valid(const pf_cfg_t *c)
{
    return arp_cfg_valid(&c->arp) && seq_cfg_valid(&c->seq) && chord_cfg_valid(&c->chord);
}

static uint8_t *field_at(pf_cfg_t *c, int field)
{
    if (field >= PF_TRACK && field < PF_SEQ_DIV) {
        seq_track_t *t = &c->seq.t[(field - PF_TRACK) / 4];
        uint8_t *const AT[4] = {&t->steps, &t->pulses, &t->rotate, &t->note};
        return AT[(field - PF_TRACK) % 4];
    }
    switch (field) {
    case PF_ARP_MODE: return &c->arp.mode;
    case PF_ARP_RANGE: return &c->arp.range;
    case PF_TEMPO: return &c->arp.bpm;
    case PF_ARP_DIV: return &c->arp.div;
    case PF_ARP_GATE: return &c->arp.gate;
    case PF_ARP_LATCH: return &c->arp.latch;
    case PF_SEQ_DIV: return &c->seq.div;
    case PF_SEQ_GATE: return &c->seq.gate;
    case PF_KEY: return &c->chord.key;
    case PF_SCALE: return &c->chord.scale;
    case PF_TYPE: return &c->chord.type;
    case PF_VOICING: return &c->chord.voicing;
    default: return 0;
    }
}

int pf_get(const pf_cfg_t *c, int field)
{
    pf_cfg_t copy = *c;
    const uint8_t *at = field_at(&copy, field);
    return at ? *at : 0;
}

int pf_set(pf_cfg_t *c, int field, int value)
{
    pf_cfg_t to = *c;
    uint8_t *at = field_at(&to, field);
    if (!at || value < 0 || value > 255)
        return 0;
    *at = (uint8_t)value;
    if (field >= PF_TRACK && field < PF_SEQ_DIV && (field - PF_TRACK) % 4 == 0 && value) {   /* a shorter track */
        seq_track_t *t = &to.seq.t[(field - PF_TRACK) / 4];
        t->pulses = t->pulses > t->steps ? t->steps : t->pulses;
        t->rotate = t->rotate >= t->steps ? (uint8_t)(t->steps - 1u) : t->rotate;
    }
    if (!pf_cfg_valid(&to))
        return 0;
    *c = to;
    return 1;
}

/* ------------------------------------------------------------------ the render --- */
static void to_os(void *ctx, int note, int velocity)
{
    perform_t *p = ctx;
    p->send((uint8_t)((velocity ? 0x90 : 0x80) | p->channel), (uint8_t)note, (uint8_t)(velocity ? velocity : 64));
}

static void from_chord(void *ctx, int note, int velocity)
{
    perform_t *p = ctx;
    if (p->arp.on)
        arp_note(&p->arp, note, velocity);
    else
        to_os(p, note, velocity);
}

static void seq_tick(void *ctx) { arp_clock(&((perform_t *)ctx)->arp); }   /* the arpeggiator in time with it */

static void in_chord_key(perform_t *p)       /* the sequencer in the key of what the arpeggiator plays */
{
    if (p->seq.running && p->arp.on && p->arp.n)
        seq_key(&p->seq, p->chord.on ? chord_root(&p->chord.cfg, p->lowest) : p->lowest);
}

static void route(perform_t *p, int note, int velocity)
{
    uint8_t n = 0;
    note &= 127;
    if (!p->arp.on) {
        if (p->seq.running && velocity)
            seq_key(&p->seq, note);
        else
            chord_note(&p->chord, note, velocity);
        return;
    }
    chord_note(&p->chord, note, velocity);
    if (!velocity) {
        p->keys[note >> 5] &= ~(1u << (note & 31));
        return;
    }
    p->keys[note >> 5] |= 1u << (note & 31);
    while (!(p->keys[n >> 5] >> (n & 31) & 1u))
        n++;
    p->lowest = n;
    in_chord_key(p);
}

static void let_go(perform_t *p)
{
    chord_clear(&p->chord);
    arp_clear(&p->arp);
    memset(p->keys, 0, sizeof p->keys);
}

static void seq_switch(perform_t *p, int on)
{
    seq_set_running(&p->seq, on);
    in_chord_key(p);
    if (!on && !p->seq.ext && p->arp.ext)        /* the arpeggiator followed the sequencer: its own tempo again */
        arp_free(&p->arp);
}

static void transport(perform_t *p, int on)
{
    seq_set_running(&p->seq, on);
    in_chord_key(p);
    p->transport_on = on;
    p->transport_n = p->transport_n + 1u;
}

void pf_midi(perform_t *p, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t kind = st & 0xF0;
    switch (st) {
    case 0xF8:
        arp_clock(&p->arp);
        seq_clock(&p->seq);
        return;
    case 0xFA:
    case 0xFB:
        arp_start(&p->arp);
        transport(p, 1);
        return;
    case 0xFC:
        arp_stop(&p->arp);
        transport(p, 0);
        return;
    default: break;
    }
    if (st < 0x80 || st >= 0xF0)
        return;
    if (kind == 0x90 || kind == 0x80) {
        int on = kind == 0x90 && d2;
        if ((on && !p->arp.on && !p->chord.on && !p->seq.running) || (!on && !p->arp.on && !p->chord.n[d1 & 0x7F]))
            p->send(st, d1, d2);                 /* as it came: nothing of ours plays it, or started it */
        else
            route(p, d1, on ? d2 : 0);
        return;
    }
    if (kind == 0xB0 && (d1 == 120 || d1 == 123))
        let_go(p);
    p->send(st, d1, d2);
}

void pf_align(perform_t *p)
{
    arp_start(&p->arp);
    seq_start(&p->seq);
}

void pf_run(perform_t *p, uint32_t samples)
{
    if (p->next_ready) {
        uint8_t latch = p->next.arp.latch, was = p->arp.cfg.latch;
        p->arp.cfg = p->next.arp;
        p->arp.cfg.latch = was;
        if (latch != was)
            arp_set_latch(&p->arp, latch);
        p->seq.cfg = p->next.seq;
        p->chord.cfg = p->next.chord;
        p->next_ready = 0;
    }
    while (p->q_tail != p->q_head) {
        const uint8_t *c = p->q[p->q_tail % PF_QUEUE];
        switch (c[0]) {
        case Q_KEY: route(p, c[1], c[2]); break;
        case Q_ARP:
            let_go(p);
            arp_set_on(&p->arp, c[1]);
            break;
        case Q_CHORD:
            let_go(p);
            p->chord.on = c[1];
            break;
        case Q_SEQ: seq_switch(p, c[1]); break;
        case Q_OCTAVE: seq_octave(&p->seq, c[1] - 1); break;
        default:
            let_go(p);
            seq_switch(p, 0);
            p->send((uint8_t)(0xB0 | p->channel), 123, 0);
            break;
        }
        p->q_tail = p->q_tail + 1u;
    }
    seq_run(&p->seq, samples, p->arp.cfg.bpm);
    arp_run(&p->arp, samples);
}

/* ------------------------------------------------------------------ the main loop --- */
static void push(perform_t *p, uint8_t type, int a, int b)
{
    uint32_t h = p->q_head;
    uint8_t *c = p->q[h % PF_QUEUE];
    if (h - p->q_tail >= PF_QUEUE)               /* the render is stopped: nothing would play it */
        return;
    c[0] = type;
    c[1] = (uint8_t)a;
    c[2] = (uint8_t)b;
    p->q_head = h + 1u;
}

void pf_init(perform_t *p, const pf_cfg_t *c, uint8_t channel, pf_send_fn send)
{
    memset(p, 0, sizeof *p);
    p->send = send;
    p->channel = channel;
    arp_init(&p->arp, to_os, p);
    seq_init(&p->seq, to_os, seq_tick, p);
    chord_init(&p->chord, from_chord, p);
    pf_config(p, c);
}

void pf_config(perform_t *p, const pf_cfg_t *c)
{
    p->next_ready = 0;
    p->next = *c;
    p->next_ready = 1;
}

void pf_key(perform_t *p, int note, int velocity) { push(p, Q_KEY, note, velocity); }
void pf_arp(perform_t *p, int on) { push(p, Q_ARP, on, 0); }
void pf_chord(perform_t *p, int on) { push(p, Q_CHORD, on, 0); }
void pf_seq(perform_t *p, int on) { push(p, Q_SEQ, on, 0); }
void pf_seq_octave(perform_t *p, int dir) { push(p, Q_OCTAVE, dir + 1, 0); }
void pf_all_off(perform_t *p) { push(p, Q_ALL_OFF, 0, 0); }
