/* Copyright (c) 2026 Conte Audio Lab */
/* Our own operating system's voices against Oberheim's 1.11 (the player's ROM), step by step on the same state:
 *
 *   shadow OS_ROM PATCH_ROM BANK0.syx BANK1.syx RAM_IMAGE FIRST LAST [SECONDS]
 *
 * The ROM plays each factory patch FIRST..LAST (from 1000 on: a patch shuffled from them, the master parameters too)
 * under a random performance. Each time it is about to run a voice, the
 * whole board is copied, engine/os_voice.c runs that voice on the copy, the ROM runs it on the board, and the two are
 * compared: the voice's block, the converter's codes, hold capacitors and pins, the DCOs' counts and ranges. The
 * tables are the ROM's here, so every bit must agree; tests/test_os_tables.c compares ours with them. */
#include <stdio.h>
#include <stdlib.h>

#include "mx_board.c"
#include "os_ram.h"
#include "os_voice.h"

#define PC_RUN 0x85E7u
#define PC_VOICE 0x872Eu
#define PC_VOICE_DONE 0x8731u
#define PC_VIBRATO 0x873Cu
#define PC_VIBRATO_DONE 0x8741u

static mx_machine_t board, copy;
static os_tables_t tab;
static uint8_t rom[MX_OS_BYTES], patches[MX_PATCH_BYTES], banks[2][32768];
static size_t bank_size[2];
static uint32_t rng = 0x2468ACE1u;

typedef struct { uint32_t n; char first[160]; } miss_t;
static miss_t by_ram[0x2000], by_cv[MX_NCV], by_pin[MX_NCV], by_dco[12], by_latch[3];
static uint32_t steps, bad_steps, patch_bad, cut;

static uint32_t rnd(uint32_t n)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (rng >> 8) % n;
}

static size_t read_file(const char *path, uint8_t *dst, size_t n)
{
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(dst, 1, n, f) : 0;
    if (f)
        fclose(f);
    return got;
}

static uint16_t word(unsigned a) { return (uint16_t)(rom[a - 0x8000u] << 8 | rom[a - 0x7FFFu]); }

static void rom_tables(void)
{
    int i;
    for (i = 0; i < OS_PITCHES; i++) {
        tab.count[i] = word(0xA652u + 2u * (unsigned)i);
        tab.height[i] = word(0xA752u + 2u * (unsigned)i);
    }
    for (i = 0; i < 64; i++) {
        tab.lfo_step[i] = word(0xAA1Cu + 2u * (unsigned)i);
        tab.glide[i] = word(0xAB1Cu + 2u * (unsigned)i);
        tab.rate[i] = rom[0x2A9C + i];
        tab.curve[i] = rom[0x2ADC + i];
        tab.amount[0][i] = rom[0x295C + i];
        tab.amount[1][i] = rom[0x299C + i];
        tab.amount[2][i] = rom[0x29DC + i];
    }
    for (i = 0; i < 32; i++)
        tab.detune[i] = rom[0x2BBB + i];
}

/* one instruction of the board, interrupts looked at as mx_run does */
static void step(void)
{
    if (board.cpu.cycles >= board.line_at)
        lines(&board);
    m6809_exec(&board.cpu);
}

/* to an address; 0 when a new engine run starts first */
static int run_to(uint16_t pc)
{
    do {
        step();
        if (board.cpu.pc == PC_RUN)
            return 0;
    } while (board.cpu.pc != pc);
    return 1;
}

static void miss(miss_t *m, const char *what, int program, int v, uint32_t want, uint32_t got)
{
    if (!m->n++)
        snprintf(m->first, sizeof m->first, "%s: patch %d voice %d step %u: 1.11 %04X, ours %04X", what, program, v, steps, want, got);
}

/* what 1.11 keeps for itself: its stack, its running code's scratch, the MIDI ring the interrupt fills */
static int compared(int a, int v)
{
    int in = a - v * 0x300;
    if (a >= 0x1800)
        return 0;
    if (a < 0x1200)
        return in >= 0x0B && in < 0x2B8 && in != 0x19 && in != 0x1A && in != 0x2E && in != 0x2F && !(in >= 0x35 && in <= 0x38);
    return a != 0x1215 && !(a >= 0x1593);
}

static void compare(int program, int v)
{
    char what[40];
    uint32_t before = 0, i;
    static uint32_t total;
    int a, n;
    before = total;
    for (a = 0; a < 0x2000; a++)
        if (board.ram[a] != copy.ram[a] && compared(a, v)) {
            if (a < 0x1200)
                snprintf(what, sizeof what, "block +%02X", a - v * 0x300);
            else
                snprintf(what, sizeof what, "ram %04X", a + 0x6000);
            miss(&by_ram[a < 0x1200 ? a - v * 0x300 : a], what, program, v, board.ram[a], copy.ram[a]);
            total++;
        }
    for (a = 0; a < MX_NCV; a++) {
        if (board.cv_code[a] != copy.cv_code[a]) {
            snprintf(what, sizeof what, "cv %d (%d)", a, a < 48 ? a & 7 : a);
            miss(&by_cv[a < 48 ? a & 7 : a < 54 ? 48 : 54], what, program, v, board.cv_code[a], copy.cv_code[a]);
            total++;
        } else if (board.pin[a] != copy.pin[a] || board.hold[a] != copy.hold[a]) {
            snprintf(what, sizeof what, "pin %d (%d)", a, a < 48 ? a & 7 : a);
            miss(&by_pin[a < 48 ? a & 7 : a < 54 ? 48 : 54], what, program, v, (uint32_t)(board.pin[a] * 1000), (uint32_t)(copy.pin[a] * 1000));
            total++;
        }
    }
    for (i = 0; i < 12; i++) {
        uint16_t want = mx_dco_count(&board, (int)i % 6, (int)i / 6), got = mx_dco_count(&copy, (int)i % 6, (int)i / 6);
        if (want != got) {
            miss(&by_dco[i / 6], i < 6 ? "count 1" : "count 2", program, v, want, got);
            total++;
        }
    }
    for (n = 0; n < 2; n++)
        if (board.lat259[n] != copy.lat259[n]) {
            miss(&by_latch[n], "latch", program, v, board.lat259[n], copy.lat259[n]);
            total++;
        }
    if (board.vctl != copy.vctl) {
        miss(&by_latch[2], "vctl", program, v, board.vctl, copy.vctl);
        total++;
    }
    if (total != before) {
        bad_steps++;
        patch_bad++;
    }
}

static void put(const uint8_t *b, int n)
{
    while (n--)
        mx_midi_put(&board, *b++);
}

static void put3(int a, int b, int c)
{
    uint8_t m[3] = {(uint8_t)a, (uint8_t)b, (uint8_t)c};
    put(m, (a & 0xE0) == 0xC0 ? 2 : 3);
}

static void play_for(float s)
{
    uint64_t to = board.cpu.cycles + (uint64_t)(s * (float)MX_CLOCK_HZ);
    while (board.cpu.cycles < to)
        step();
}

static void choose(int program)
{
    if (program >= 200) {
        uint8_t bank[6] = {0xF0, 0x10, 0x06, 0x0A, (uint8_t)(program / 100), 0xF7};
        put(bank, 6);
        put3(0xC0, program % 100, 0);
    } else {                                 /* the bank's dump holds 275 bytes a patch: op 1, its number, ... */
        const uint8_t *d = banks[program / 100];
        size_t at, n = bank_size[program / 100];
        for (at = 0; at + 275 <= n; at++)
            if (d[at] == 0xF0 && d[at + 1] == 0x10 && d[at + 3] == 1 && d[at + 4] == program % 100) {
                uint8_t m[275];
                memcpy(m, d + at, 275);
                m[3] = 0x0D;                 /* into the edit buffer */
                m[4] = 0;
                put(m, 275);
                return;
            }
        fprintf(stderr, "shadow: patch %d is not in its bank\n", program);
        exit(1);
    }
}

/* each byte's bits as the Matrix-1000 stores them, negative a signed one (tools/patch.py) */
static const int8_t BITS[134] = {
    6, 6, 6, 6, 6, 6, 6, 6, 2, 6, 6, 6, 2, 2, 6, 6, 6, 2, 3, -6, 6, 2, 1, 2, 1, 2, 7, 6, 2, 2, 6, 6, 6, 2, 1, 6, 2,
    1, 3, 5, 5, 6, 6, 2, 1, 3, 5, 5, 6, 3, 6, 6, 6, 6, 6, 6, 2, 2, 3, 6, 6, 6, 6, 6, 6, 2, 2, 3, 6, 6, 6, 6, 6, 6,
    2, 2, 5, 6, 6, 6, 6, 6, 6, 2, 6, 2, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, -7, 5,
    -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5, 5, -7, 5
};

/* a patch nobody made: each byte from some patch of banks 0 and 1, or any value its bits hold; and the master
 * parameters the voices read */
static void invent(void)
{
    uint8_t m[275] = {0xF0, 0x10, 0x06, 0x0D, 0x00};
    int i, sum = 0;
    for (i = 0; i < 134; i++) {
        const uint8_t *d = banks[rnd(2)] + 6 + 275u * rnd(100) + 5 + 2 * i;
        int n = BITS[i] < 0 ? -BITS[i] : BITS[i], v = rnd(8) ? d[0] | d[1] << 4 : (int)rnd(256);
        v &= (1 << n) - 1;
        if (BITS[i] < 0 && v >> (n - 1))
            v = v == 1 << (n - 1) ? 0 : v - (1 << n);
        if (i == 76 || i == 40 || i == 47 || (i >= 104 && (i - 104) % 3 == 0))
            v %= 21;                         /* (a source) */
        m[5 + 2 * i] = v & 15;
        m[6 + 2 * i] = v >> 4 & 15;
        sum += v & 255;
    }
    m[273] = sum & 0x7F;
    m[274] = 0xF7;
    board.ram[OS_TUNE] = (uint8_t)((int)rnd(127) - 63);
    board.ram[OS_VIBRATO] = (uint8_t)rnd(64);
    board.ram[OS_VIBRATO + 1] = (uint8_t)rnd(3);
    board.ram[OS_VIBRATO + 2] = (uint8_t)rnd(64);
    board.ram[OS_VIBRATO + 3] = (uint8_t)rnd(6);     /* (the sampled waves 6 and 7 read an address never set) */
    board.ram[OS_VIBRATO + 4] = (uint8_t)rnd(64);
    board.ram[OS_VIBRATO + 5] = (uint8_t)rnd(3);
    board.ram[OS_VIBRATO + 6] = (uint8_t)rnd(64);
    board.ram[OS_BEND_RANGE] = (uint8_t)(1 + rnd(24));
    board.ram[OS_VOLUME_INV] = rnd(8) ? 0 : 0xFF;
    put(m, 275);
}

/* something a player does */
static uint8_t held[128];
static void perform(void)
{
    static const uint8_t CC[8] = {1, 2, 4, 7, 64, 65, 11, 12};
    int note, k;
    switch (rnd(10)) {
    case 0: case 1: case 2: case 3:
        note = 24 + (int)rnd(80);
        put3(0x90, note, 1 + (int)rnd(127));
        held[note] = 1;
        break;
    case 4: case 5: case 6:
        for (k = (int)rnd(128), note = 0; note < 128 && !held[(k + note) & 127]; note++)
            ;
        if (note < 128) {
            put3(0x80, (k + note) & 127, (int)rnd(128));
            held[(k + note) & 127] = 0;
        }
        break;
    case 7:
        put3(0xE0, (int)rnd(128), (int)rnd(128));
        break;
    case 8:
        put3(0xD0, (int)rnd(128), 0);
        break;
    default:
        put3(0xB0, CC[rnd(8)], (int)rnd(128));
        break;
    }
}

static void check(int program, float seconds)
{
    os_program_t prog;
    uint64_t end = board.cpu.cycles + (uint64_t)(seconds * (float)MX_CLOCK_HZ), next = board.cpu.cycles;
    while (board.cpu.cycles < end) {
        int vib, v;
        step();
        if (board.cpu.cycles >= next) {
            perform();
            next = board.cpu.cycles + 20000u + rnd(200000);
        }
        if (board.cpu.pc != PC_VOICE && board.cpu.pc != PC_VIBRATO)
            continue;
        vib = board.cpu.pc == PC_VIBRATO;
        v = (board.cpu.dp - 0x60) / 3;
        copy = board;
        os_compile(&copy, &tab, &prog);
        if (vib)
            os_vibrato_run(&copy, &tab, &prog, v);
        else
            os_voice_run(&copy, &tab, &prog, v);
        if (!run_to(vib ? PC_VIBRATO_DONE : PC_VOICE_DONE)) {
            cut++;
            continue;
        }
        steps++;
        compare(program, v);
    }
}

static void describe(int program)
{
    const int8_t *b = (const int8_t *)board.ram + OS_EDIT;
    int i;
    printf("patch %03d: %u steps differ; mode %d;", program, patch_bad, b[8]);
    for (i = 9; i < 104; i++)
        printf(" %d:%d", i, b[i]);
    printf(" matrix");
    for (i = 104; i < 134; i += 3)
        if (b[i] && b[i + 1] && b[i + 2])
            printf(" %d*%d>%d", b[i], b[i + 1], b[i + 2]);
    printf("\n");
}

static int report(const miss_t *m, int n)
{
    int i, any = 0;
    for (i = 0; i < n; i++)
        if (m[i].n) {
            printf("%8u x  %s\n", m[i].n, m[i].first);
            any = 1;
        }
    return any;
}

int main(int argc, char **argv)
{
    int p, first, last, i, bad;
    float seconds;
    if (argc < 8 || read_file(argv[1], rom, sizeof rom) != sizeof rom || read_file(argv[2], patches, sizeof patches) != sizeof patches) {
        fprintf(stderr, "usage: shadow OS_ROM PATCH_ROM BANK0.syx BANK1.syx RAM_IMAGE FIRST LAST [SECONDS]\n");
        return 2;
    }
    for (i = 0; i < 2; i++)
        bank_size[i] = read_file(argv[3 + i], banks[i], sizeof banks[i]);
    if (read_file(argv[5], board.ram, sizeof board.ram) != sizeof board.ram) {
        fprintf(stderr, "shadow: no RAM image\n");
        return 2;
    }
    first = atoi(argv[6]);
    last = atoi(argv[7]);
    seconds = argc > 8 ? (float)atof(argv[8]) : 2.0f;
    rom_tables();
    mx_machine_init(&board, rom, patches);
    mx_machine_reset(&board);
    play_for(1.0f);
    for (p = first; p <= last; p++) {
        patch_bad = 0;
        rng = (uint32_t)(p + 1) * 2654435761u;
        put3(0xB0, 123, 0);
        memset(held, 0, sizeof held);
        if (p >= 1000)
            invent();
        else
            choose(p);
        play_for(0.5f);
        check(p, seconds);
        if (patch_bad)
            describe(p);
    }
    printf("%u steps, %u differ, %u cut by a new run\n", steps, bad_steps, cut);
    bad = report(by_ram, 0x2000);
    bad |= report(by_cv, MX_NCV);
    bad |= report(by_pin, MX_NCV);
    bad |= report(by_dco, 12);
    bad |= report(by_latch, 3);
    return bad || !steps;
}
