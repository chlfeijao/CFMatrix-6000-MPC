/* Copyright (c) 2026 Conte Audio Lab */
/* ui/romload.c on a flash of its own (NOR: a write only clears bits, an erase sets a sector): loads, whole and broken, of
 * both slots, with images that hold none of Oberheim's data: an OS with the CRC-32 of 1.11's, made here. */
#include <stdio.h>
#include <string.h>

#include "romload.h"

static uint8_t flash[RL_SIZE], os[RL_OS_BYTES], patches[RL_PATCH_BYTES];
static int broken, failed, checks;           /* broken: every write fails */

static const uint8_t *fl_read(uint32_t off) { return flash + off; }
static int fl_erase(uint32_t off)
{
    if (off % RL_SECTOR || off >= RL_SIZE)
        return -1;
    memset(flash + off, 0xFF, RL_SECTOR);
    return 0;
}
static int fl_write(uint32_t off, const void *src, uint32_t n)
{
    uint32_t i;
    if (broken || off + n > RL_SIZE)
        return -1;
    for (i = 0; i < n; i++)
        flash[off + i] &= ((const uint8_t *)src)[i];
    return 0;
}
static const rl_flash_t FL = {fl_read, fl_erase, fl_write};
static rl_t rl;

static void check(const char *what, long got, long want)
{
    checks++;
    if (got != want) {
        failed++;
        printf("FAIL %s: %ld, want %ld\n", what, got, want);
    }
}

/* the image's last four bytes such that its CRC-32 is `want` */
static void forge(uint8_t *image, uint32_t n, uint32_t want)
{
    uint32_t c = ~want, at = ~rl_crc32(0, image, n - 4u);
    int k;
    for (k = 0; k < 32; k++)
        c = c & 0x80000000u ? (c ^ 0xEDB88320u) << 1 | 1u : c << 1;
    c ^= at;
    for (k = 0; k < 4; k++)
        image[n - 4u + (uint32_t)k] = (uint8_t)(c >> (8 * k));
}

static int ev;
static uint32_t arg;
static int ask(const uint8_t *p, uint32_t n)      /* a frame's answer: its code (and arg, ev), -1 not the loader's */
{
    uint8_t out[RL_REPLY];
    int i;
    if (rl_sysex(&rl, p, n, out, &ev) != (int)RL_REPLY)
        return -1;
    for (arg = 0, i = 3; i >= 0; i--)
        arg = arg << 7 | out[5 + i];
    return out[4];
}

static void num7(uint8_t *p, uint32_t v, int n)
{
    while (n--) {
        *p++ = v & 0x7F;
        v >>= 7;
    }
}

static int command(uint8_t c, uint8_t slot)
{
    uint8_t f[6] = {0x7D, 0x44, 0x4D, 0x06, c, slot};
    return ask(f, c == 4 ? 5 : 6);
}

static int piece(const uint8_t *image, uint32_t off, uint32_t n)
{
    uint8_t f[400] = {0x7D, 0x44, 0x4D, 0x06, 0x02};
    uint32_t at = 11, i, k;
    num7(f + 5, off, 4);
    num7(f + 9, n, 2);
    for (i = 0; i < n; i += 7) {
        uint8_t *top = f + at++;
        for (k = 0; k < 7 && i + k < n; k++) {
            *top |= (uint8_t)((image[off + i + k] >> 7) << k);
            f[at++] = image[off + i + k] & 0x7F;
        }
    }
    return ask(f, at);
}

static int end(uint32_t crc)
{
    uint8_t f[10] = {0x7D, 0x44, 0x4D, 0x06, 0x03};
    num7(f + 5, crc, 5);
    return ask(f, sizeof f);
}

static int load(uint8_t slot, const uint8_t *image, uint32_t n, uint32_t upto, uint32_t crc)
{
    uint32_t off;
    int code = command(1, slot);
    for (off = 0; !code && off < upto; off += RL_CHUNK)
        code = piece(image, off, RL_CHUNK);
    return code || upto < n ? code : end(crc);
}

static uint32_t status(void) { return command(4, 0) == RL_OK ? arg : ~0u; }

int main(void)
{
    uint8_t other[4] = {0x7D, 0x44, 0x4D, 0x05};
    uint32_t i, os_crc, patch_crc;
    for (i = 0; i < sizeof os; i++)
        os[i] = (uint8_t)(i * 7u + (i >> 8));
    for (i = 0; i < sizeof patches; i++)
        patches[i] = (uint8_t)(i * 13u + (i >> 9));
    forge(os, sizeof os, 0x0B56BF5Cu);
    os_crc = rl_crc32(0, os, sizeof os);
    patch_crc = rl_crc32(0, patches, sizeof patches);
    check("zlib's CRC-32", (long)rl_crc32(0, (const uint8_t *)"123456789", 9), 0xCBF43926L);
    check("the forged OS's", (long)os_crc, 0x0B56BF5CL);

    memset(flash, 0x5A, sizeof flash);               /* whatever was there before */
    rl_init(&rl, &FL, 1u << RL_PATCH);
    check("another message", ask(other, 4), -1);
    check("nothing loaded, the patches built in", (long)status(), 8);
    check("data with no load begun", piece(os, 0, 256), RL_IDLE_NOW);
    check("a slot there is not", command(1, 2), RL_BAD_FRAME);

    check("the OS", load(RL_OS, os, sizeof os, sizeof os, os_crc), RL_OK);
    check("then the app starts again", ev, RL_EV_DONE);
    check("the status", (long)status(), 9);
    check("the OS read back", rl_image(&FL, RL_OS) && !memcmp(rl_image(&FL, RL_OS), os, sizeof os), 1);
    check("the patches", load(RL_PATCH, patches, sizeof patches, sizeof patches, patch_crc), RL_OK);
    check("the patches read back", rl_image(&FL, RL_PATCH) && !memcmp(rl_image(&FL, RL_PATCH), patches, sizeof patches), 1);
    check("beside the OS", (long)status(), 11);

    check("a begin silences", (command(1, RL_PATCH), ev), RL_EV_STOP);
    check("a load begun leaves the other slot", (long)status(), 9);
    check("a first piece", piece(patches, 0, 256), RL_OK);
    check("a piece skipped", piece(patches, 512, 256), RL_OUT_OF_ORDER);
    check("the one wanted", (long)arg, 256);
    check("the load goes on from there", piece(patches, 256, 256), RL_OK);
    check("a piece again", piece(patches, 256, 256), RL_OUT_OF_ORDER);
    check("was taken already", (long)arg, 512);
    check("an end too soon", end(patch_crc), RL_OUT_OF_ORDER);
    check("ends it", piece(patches, 512, 256), RL_IDLE_NOW);

    check("a load cut short", load(RL_OS, os, sizeof os, 0x4000, 0), RL_OK);
    check("leaves none", (long)status(), 8);
    check("a wrong CRC", load(RL_OS, os, sizeof os, sizeof os, os_crc ^ 1u), RL_CRC);
    check("leaves none either", (long)status(), 8);
    check("loaded again", load(RL_OS, os, sizeof os, sizeof os, os_crc), RL_OK);
    os[100] ^= 1;
    check("another OS", load(RL_OS, os, sizeof os, sizeof os, rl_crc32(0, os, sizeof os)), RL_NOT_OS);
    check("is not kept", (long)status(), 8);
    os[100] ^= 1;

    check("both again", load(RL_OS, os, sizeof os, sizeof os, os_crc) + load(RL_PATCH, patches, sizeof patches,
                                                                          sizeof patches, patch_crc), 0);
    check("the OS removed", command(5, RL_OS), RL_OK);
    check("the app starts again", ev, RL_EV_DONE);
    check("the patches stay", (long)status(), 10);
    flash[RL_HEADS + RL_OS_BYTES + 5000u] ^= 4;
    check("a worn bit: no patches", (long)status(), 8);
    broken = 1;
    check("a flash that does not write", load(RL_OS, os, sizeof os, sizeof os, os_crc), RL_FLASH);
    check("starts again", ev, RL_EV_DONE);
    if (failed) {
        printf("%d of %d failed\n", failed, checks);
        return 1;
    }
    printf("test_romload: %d checks passed\n", checks);
    return 0;
}
