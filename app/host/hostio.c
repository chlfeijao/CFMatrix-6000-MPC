/* Copyright (c) 2026 Conte Audio Lab */
/* The host tools' files: 16-bit WAV and RGB565 framebuffers as PNG (stored deflate blocks: no zlib). */
#include "hostio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put16(FILE *f, uint32_t v)
{
    fputc((int)(v & 0xFF), f);
    fputc((int)(v >> 8 & 0xFF), f);
}

static void put32(FILE *f, uint32_t v)
{
    put16(f, v & 0xFFFF);
    put16(f, v >> 16);
}

static void put_sample(FILE *f, float x)
{
    float v = x * 32767.0f;
    int s = v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v;
    put16(f, (uint32_t)(uint16_t)(int16_t)s);
}

/* one channel (r 0) or two, interleaved */
static int wav_write_ch(const char *path, const float *l, const float *r, uint32_t n, uint32_t rate)
{
    FILE *f = fopen(path, "wb");
    uint32_t i, ch = r ? 2 : 1;
    if (!f)
        return -1;
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + 2 * ch * n);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, ch);
    put32(f, rate);
    put32(f, rate * 2 * ch);
    put16(f, 2 * ch);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, 2 * ch * n);
    for (i = 0; i < n; i++) {
        put_sample(f, l[i]);
        if (r)
            put_sample(f, r[i]);
    }
    return fclose(f);
}

int wav_write(const char *path, const float *x, uint32_t n, uint32_t rate) { return wav_write_ch(path, x, 0, n, rate); }

int wav_write_lr(const char *path, const float *l, const float *r, uint32_t n, uint32_t rate)
{
    return wav_write_ch(path, l, r, n, rate);
}

static uint32_t crc_table[256];

static uint32_t crc32_update(uint32_t c, const uint8_t *p, size_t n)
{
    size_t i;
    if (!crc_table[1]) {
        uint32_t k, b;
        for (k = 0; k < 256; k++) {
            uint32_t v = k;
            for (b = 0; b < 8; b++)
                v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            crc_table[k] = v;
        }
    }
    for (i = 0; i < n; i++)
        c = crc_table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c;
}

static void be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n)
{
    uint8_t h[8];
    uint32_t c;
    be32(h, n);
    memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n)
        fwrite(data, 1, n, f);
    c = crc32_update(0xFFFFFFFFu, h + 4, 4);
    c = crc32_update(c, data, n) ^ 0xFFFFFFFFu;
    be32(h, c);
    fwrite(h, 1, 4, f);
}

int png_write_rgb565(const char *path, const uint16_t *px, int w, int h, int scale)
{
    int W = w * scale, H = h * scale, x, y;
    size_t row = (size_t)W * 3 + 1, raw_n = row * (size_t)H, blocks = (raw_n + 65534) / 65535;
    size_t z_n = 2 + raw_n + blocks * 5 + 4, i, at = 0;
    uint8_t *raw = malloc(raw_n), *z = malloc(z_n), ihdr[13];
    uint32_t a = 1, b = 0;
    FILE *f;
    if (!raw || !z) {
        free(raw);
        free(z);
        return -1;
    }
    for (y = 0; y < H; y++) {
        uint8_t *r = raw + (size_t)y * row;
        r[0] = 0;
        for (x = 0; x < W; x++) {
            uint16_t c = px[(y / scale) * w + x / scale];
            r[1 + 3 * x] = (uint8_t)((c >> 11 & 31) * 255 / 31);
            r[2 + 3 * x] = (uint8_t)((c >> 5 & 63) * 255 / 63);
            r[3 + 3 * x] = (uint8_t)((c & 31) * 255 / 31);
        }
    }
    z[at++] = 0x78;
    z[at++] = 0x01;
    for (i = 0; i < raw_n; i += 65535) {
        size_t n = raw_n - i < 65535 ? raw_n - i : 65535;
        z[at++] = i + n >= raw_n;
        z[at++] = (uint8_t)(n & 0xFF);
        z[at++] = (uint8_t)(n >> 8);
        z[at++] = (uint8_t)(~n & 0xFF);
        z[at++] = (uint8_t)(~n >> 8 & 0xFF);
        memcpy(z + at, raw + i, n);
        at += n;
    }
    for (i = 0; i < raw_n; i++) {
        a = (a + raw[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    be32(z + at, b << 16 | a);
    at += 4;
    f = fopen(path, "wb");
    if (!f) {
        free(raw);
        free(z);
        return -1;
    }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(ihdr, (uint32_t)W);
    be32(ihdr + 4, (uint32_t)H);
    ihdr[8] = 8;
    ihdr[9] = 2;
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);
    chunk(f, "IDAT", z, (uint32_t)at);
    chunk(f, "IEND", 0, 0);
    free(raw);
    free(z);
    return fclose(f);
}
