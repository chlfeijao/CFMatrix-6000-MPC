/* Copyright (c) 2026 Conte Audio Lab */
#include "extras.h"

#include "mx_libc.h"

#define MAGIC 0x3158584Du                /* "MXX1" */
typedef char record_is_32_bytes[(sizeof(px_rec_t) == 32u && sizeof(px_bank_t) == 4u + 32u * PX_PATCHES) ? 1 : -1];

static uint16_t crc16(const uint8_t *p, uint32_t n)   /* CCITT, from FFFF */
{
    uint32_t c = 0xFFFFu;
    int k;
    while (n--)
        for (c ^= (uint32_t)*p++ << 8, k = 0; k < 8; k++)
            c = (c & 0x8000u ? c << 1 ^ 0x1021u : c << 1) & 0xFFFFu;
    return (uint16_t)c;
}

void px_bank_init(px_bank_t *b)
{
    memset(b, 0, sizeof *b);
    b->magic = MAGIC;
}

int px_bank_valid(const px_bank_t *b, int bytes) { return bytes == (int)sizeof *b && b->magic == MAGIC; }

void px_pack(px_rec_t *r, const px_set_t *s, const uint8_t *sound)
{
    int f;
    r->flags = (uint8_t)(PX_HAS | (s->on & (PX_ARP | PX_CHORD)));
    r->rsv = 0;
    r->crc = crc16(sound, PX_SOUND_BYTES);
    for (f = 0; f < PF_NFIELD; f++)
        r->v[f] = (uint8_t)pf_get(&s->cfg, f);
}

int px_unpack(const px_rec_t *r, const uint8_t *sound, px_set_t *s)
{
    px_set_t got;
    int f;
    if (!(r->flags & PX_HAS) || r->crc != crc16(sound, PX_SOUND_BYTES))
        return 0;
    pf_defaults(&got.cfg);
    for (f = 0; f < PF_NFIELD; f++)      /* (a track's steps come before what must fit them) */
        if (!pf_set(&got.cfg, f, r->v[f]))
            return 0;
    got.on = r->flags & (PX_ARP | PX_CHORD);
    *s = got;
    return 1;
}

void px_remove(px_rec_t *r, const uint8_t *sound)
{
    memset(r, 0, sizeof *r);
    r->flags = PX_GONE;
    r->crc = crc16(sound, PX_SOUND_BYTES);
}

int px_removed(const px_rec_t *r, const uint8_t *sound)
{
    return (r->flags & PX_GONE) != 0 && r->crc == crc16(sound, PX_SOUND_BYTES);
}

int px_same(const px_set_t *a, const px_set_t *b)
{
    int f;
    for (f = 0; f < PF_NFIELD; f++)
        if (pf_get(&a->cfg, f) != pf_get(&b->cfg, f))
            return 0;
    return a->on == b->on;
}

void px_use_init(px_use_t *u, const px_set_t *own)
{
    u->own = *own;
    u->in_preset = 0;
}

void px_arrive(px_use_t *u, const px_set_t *preset, px_set_t *live)
{
    if (!u->in_preset)
        u->own = *live;
    else if (!preset)
        *live = u->own;
    if (preset)
        *live = *preset;
    u->in_preset = preset != 0;
}

void px_taken(px_use_t *u) { u->in_preset = 1; }

void px_leave(px_use_t *u, px_set_t *live)
{
    if (u->in_preset)
        *live = u->own;
    u->in_preset = 0;
}

const px_set_t *px_own(const px_use_t *u, const px_set_t *live) { return u->in_preset ? &u->own : live; }
