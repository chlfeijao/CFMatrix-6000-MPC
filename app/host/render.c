/* Copyright (c) 2026 Conte Audio Lab */
/* Render notes through the instrument, on our own OS (OS_ROM -) or the player's ROM, for listening and for the tests:
 *
 *   render OS_ROM|- PATCH_ROM|- PROGRAM NOTES SECONDS OUT.wav [RAM_IN|- [RAM_OUT]]
 *
 * Boots the OS (with a ROM and no RAM image, the init boot first), selects PROGRAM (0-999: bank / 100, then a program
 * change), holds the notes (comma-separated MIDI numbers) for SECONDS and lets them go for one more second, and
 * writes the mono mix. Prints the time the board and the voices took against real time. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hostio.h"
#include "mx_synth.h"

static mx_synth_t synth;

static int load(const char *path, uint8_t *dst, size_t n)
{
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(dst, 1, n, f) : 0;
    if (f)
        fclose(f);
    return got == n;
}

static void put(const uint8_t *b, int n)
{
    int k;
    for (k = 0; k < n; k++)
        mx_midi_put(&synth.m, b[k]);
}

#define BLOCKS(f) (((uint32_t)(f) + MX_MAX_BLOCK - 1u) / MX_MAX_BLOCK * MX_MAX_BLOCK)

static void render(float *out, uint32_t frames)
{
    uint32_t i;
    for (i = 0; i < frames; i += MX_MAX_BLOCK)
        mx_synth_render(&synth, out + i, frames - i < MX_MAX_BLOCK ? frames - i : MX_MAX_BLOCK);
}

int main(int argc, char **argv)
{
    static uint8_t rom[MX_OS_BYTES], patch[MX_PATCH_BYTES];
    int have_os, have_patch, program, notes[16], nn = 0, k;
    float seconds;
    /* (whole blocks: the voices run a block behind the board, as long as its blocks keep their length) */
    uint32_t frames, settle = BLOCKS(1.0f * MX_RATE), held, i;
    float *out;
    char *p, disp[8];
    clock_t t0;
    float peak = 0.0f;
    if (argc < 7) {
        fprintf(stderr, "usage: render OS_ROM|- PATCH_ROM|- PROGRAM NOTES SECONDS OUT.wav [RAM_IN|- [RAM_OUT]]\n");
        return 2;
    }
    have_os = strcmp(argv[1], "-") != 0;
    if (have_os && !load(argv[1], rom, sizeof rom)) {
        fprintf(stderr, "render: %s is not a 32 KiB OS ROM\n", argv[1]);
        return 1;
    }
    have_patch = strcmp(argv[2], "-") && load(argv[2], patch, sizeof patch);
    program = atoi(argv[3]);
    for (p = strtok(argv[4], ","); p && nn < 16; p = strtok(NULL, ","))
        notes[nn++] = atoi(p);
    seconds = (float)atof(argv[5]);
    mx_synth_init(&synth, have_os ? rom : NULL, have_patch ? patch : NULL);
    if (argc > 7 && strcmp(argv[7], "-")) {
        if (!load(argv[7], synth.m.ram, sizeof synth.m.ram)) {
            fprintf(stderr, "render: %s is not a 32 KiB RAM image\n", argv[7]);
            return 1;
        }
    } else if (!have_os) {
        os_ram_power_on(&synth.m);
    } else {
        mx_ram_power_on(&synth.m);
        t0 = clock();
        int r;
        mx_init_boot_begin(&synth);
        while ((r = mx_boot_step(&synth, 120)) == 0)
            ;
        if (r < 0) {
            fprintf(stderr, "render: the init boot did not end\n");
            return 1;
        }
        printf("init boot: %.1f s of the board in %.2f s\n", (double)synth.m.cpu.cycles / MX_CLOCK_HZ,
               (double)(clock() - t0) / CLOCKS_PER_SEC);
    }
    mx_synth_start(&synth);
    held = BLOCKS(seconds * MX_RATE);
    frames = held + 2 * settle;
    out = calloc(frames + 2u * settle, sizeof *out);
    t0 = clock();
    render(out, settle);                     /* the boot */
    {
        uint8_t bank[6] = {0xF0, 0x10, 0x06, 0x0A, (uint8_t)(program / 100), 0xF7};
        uint8_t pc[2] = {0xC0, (uint8_t)(program % 100)};
        put(bank, 6);
        put(pc, 2);
    }
    render(out + settle, settle);           /* the program change stalls the engine ~0.2 s */
    for (k = 0; k < nn; k++) {
        uint8_t on[3] = {0x90, (uint8_t)notes[k], 100};
        put(on, 3);
    }
    render(out + 2 * settle, held);
    for (k = 0; k < nn; k++) {
        uint8_t off[3] = {0x80, (uint8_t)notes[k], 64};
        put(off, 3);
    }
    render(out + 2 * settle + held, settle);
    printf("rendered %.1f s in %.2f s\n", (double)(frames + settle) / (double)MX_RATE, (double)(clock() - t0) / CLOCKS_PER_SEC);
    for (i = 0; i < frames + settle; i++)
        if (out[i] > peak || -out[i] > peak)
            peak = out[i] > 0 ? out[i] : -out[i];
    mx_display(&synth.m, disp);
    printf("display [%s], peak %.3f, engine runs %u, MIDI lost %u\n", disp, (double)peak, synth.m.runs, synth.m.acia.lost);
    if (wav_write(argv[6], out + settle, frames, (uint32_t)MX_RATE) != 0)
        return 1;
    if (argc > 8) {
        FILE *f = fopen(argv[8], "wb");
        if (!f || fwrite(synth.m.ram, 1, sizeof synth.m.ram, f) != sizeof synth.m.ram)
            return 1;
        fclose(f);
    }
    return 0;
}
