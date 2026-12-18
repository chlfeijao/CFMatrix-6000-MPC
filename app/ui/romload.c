/* Copyright (c) 2026 Conte Audio Lab */
/* The player's ROMs in the flash: the loader's frames and the region's checks. See romload.h. */
#include "romload.h"

#include "mx_libc.h"

#define HEAD 16u
static const uint8_t MAGIC[8] = {'M', 'T', 'X', '6', 'R', 'O', 'M', '1'};
static const uint32_t SLOT_AT[RL_NSLOT] = {RL_HEADS, RL_HEADS + RL_OS_BYTES};
static const uint32_t SLOT_SIZE[RL_NSLOT] = {RL_OS_BYTES, RL_PATCH_BYTES};

/* the OS versions this firmware runs, by their CRC-32: it reads and writes the OS's RAM at 1.11's addresses */
static const uint32_t OS_KNOWN[] = {0x0B56BF5Cu};

uint32_t rl_crc32(uint32_t c, const uint8_t *p, uint32_t n)
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    c = ~c;
    while (n--) {
        c ^= *p++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

static int os_known(uint32_t crc)
{
    uint32_t i;
    for (i = 0; i < sizeof OS_KNOWN / sizeof OS_KNOWN[0]; i++)
        if (OS_KNOWN[i] == crc)
            return 1;
    return 0;
}

static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

const uint8_t *rl_image(const rl_flash_t *fl, int slot)
{
    const uint8_t *head = fl->read((uint32_t)slot * HEAD), *image = fl->read(SLOT_AT[slot]);
    if (!head || !image || memcmp(head, MAGIC, sizeof MAGIC) != 0 || le32(head + 8) != SLOT_SIZE[slot])
        return 0;
    if (rl_crc32(0, image, SLOT_SIZE[slot]) != le32(head + 12) || (slot == RL_OS && !os_known(le32(head + 12))))
        return 0;
    return image;
}

void rl_init(rl_t *r, const rl_flash_t *fl, uint32_t builtin)
{
    memset(r, 0, sizeof *r);
    r->fl = fl;
    r->builtin = builtin;
}

uint32_t rl_total(const rl_t *r) { return SLOT_SIZE[r->slot]; }

/* a slot's head erased: its sector, with the others' written back */
static int head_clear(const rl_flash_t *fl, int slot)
{
    uint8_t heads[RL_NSLOT * HEAD];
    const uint8_t *at = fl->read(0);
    if (!at)
        return RL_FLASH;
    memcpy(heads, at, sizeof heads);
    memset(heads + (uint32_t)slot * HEAD, 0xFF, HEAD);
    return fl->erase(0) || fl->write(0, heads, sizeof heads) ? RL_FLASH : RL_OK;
}

static uint32_t num7(const uint8_t *p, int n)     /* n bytes of 7 bits, low first */
{
    uint32_t v = 0;
    int i;
    for (i = n - 1; i >= 0; i--)
        v = v << 7 | (p[i] & 0x7Fu);
    return v;
}

static int reply(uint8_t *out, int code, uint32_t arg)
{
    int i;
    out[0] = 0x7D, out[1] = 0x44, out[2] = 0x4D, out[3] = 0x06;
    out[4] = (uint8_t)code;
    for (i = 0; i < 4; i++)
        out[5 + i] = (uint8_t)(arg >> (7 * i) & 0x7Fu);
    return RL_REPLY;
}

/* 7 bytes packed in 8: the first holds their top bits (bit i: byte i's), then their low 7 bits */
static uint32_t unpack(const uint8_t *src, uint32_t n_src, uint8_t *dst, uint32_t max)
{
    uint32_t got = 0, i;
    while (n_src > 0) {
        uint32_t k = n_src - 1u < 7u ? n_src - 1u : 7u;
        for (i = 0; i < k && got < max; i++)
            dst[got++] = (uint8_t)((src[1 + i] & 0x7Fu) | ((src[0] >> i & 1u) << 7));
        src += k + 1u;
        n_src -= k + 1u;
    }
    return got;
}

static int data(rl_t *r, const uint8_t *p, uint32_t n)
{
    uint8_t buf[RL_CHUNK];
    uint32_t off, len;
    if (n < 6u)
        return RL_BAD_FRAME;
    off = num7(p, 4);
    len = num7(p + 4, 2);
    if (len == 0 || len > RL_CHUNK || unpack(p + 6, n - 6u, buf, len) != len)
        return RL_BAD_FRAME;
    if (off != r->next || off + len > rl_total(r))
        return RL_OUT_OF_ORDER;
    for (; r->erased < off + len; r->erased += RL_SECTOR)      /* (erased as the data comes) */
        if (r->fl->erase(SLOT_AT[r->slot] + r->erased))
            return RL_FLASH;
    if (r->fl->write(SLOT_AT[r->slot] + off, buf, len))
        return RL_FLASH;
    r->next += len;
    return RL_OK;
}

static int finish(rl_t *r, uint32_t crc)
{
    uint8_t head[HEAD];
    const uint8_t *image = r->fl->read(SLOT_AT[r->slot]);
    if (r->next != rl_total(r))
        return RL_OUT_OF_ORDER;
    if (!image || rl_crc32(0, image, rl_total(r)) != crc)
        return RL_CRC;
    if (r->slot == RL_OS && !os_known(crc))
        return RL_NOT_OS;
    memcpy(head, MAGIC, sizeof MAGIC);
    put32(head + 8, rl_total(r));
    put32(head + 12, crc);
    return r->fl->write((uint32_t)r->slot * HEAD, head, sizeof head) ? RL_FLASH : RL_OK;
}

static uint32_t status(const rl_t *r)
{
    uint32_t bits = r->builtin << RL_NSLOT;
    int s;
    for (s = 0; s < RL_NSLOT; s++)
        if (rl_image(r->fl, s))
            bits |= 1u << s;
    return bits;
}

int rl_sysex(rl_t *r, const uint8_t *p, uint32_t n, uint8_t *out, int *ev)
{
    int code;
    *ev = RL_EV_NONE;
    if (n < 5u || p[0] != 0x7D || p[1] != 0x44 || p[2] != 0x4D || p[3] != 0x06)
        return -1;
    switch (p[4]) {
    case 0x01:
    case 0x05:
        if (n != 6u || p[5] >= RL_NSLOT)
            return reply(out, RL_BAD_FRAME, 0);
        r->slot = p[5];
        r->next = r->erased = 0;
        code = head_clear(r->fl, r->slot);
        r->receiving = p[4] == 0x01 && code == RL_OK;
        *ev = r->receiving ? RL_EV_STOP : RL_EV_DONE;
        return reply(out, code, 0);
    case 0x02:
        if (!r->receiving)
            return reply(out, RL_IDLE_NOW, 0);
        code = data(r, p + 5, n - 5u);
        if (code == RL_FLASH) {
            r->receiving = 0;
            *ev = RL_EV_DONE;
        }
        return reply(out, code, r->next);
    case 0x03:
        if (!r->receiving || n != 10u)
            return reply(out, r->receiving ? RL_BAD_FRAME : RL_IDLE_NOW, 0);
        code = finish(r, num7(p + 5, 5));
        r->receiving = 0;
        *ev = RL_EV_DONE;
        return reply(out, code, r->next);
    case 0x04:
        return reply(out, RL_OK, status(r));
    default:
        return reply(out, RL_BAD_FRAME, 0);
    }
}
