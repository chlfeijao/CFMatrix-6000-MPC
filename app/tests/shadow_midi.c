/* Copyright (c) 2026 Conte Audio Lab */
/* Our own operating system's MIDI, notes and turns against Oberheim's 1.11 (the player's ROM):
 *
 *   shadow_midi OS_ROM PATCH_ROM RAM_IMAGE SEED MESSAGES
 *
 * A random stream of messages goes to the ROM. Each time it has read all that came, engine/os.c reads the same bytes
 * on its own RAM, and what both leave must agree: the voices' notes, gates and velocities, the controllers, the edit
 * buffer, the master parameters, the stored patches, the program. Each time the ROM is about to choose the next voice,
 * ours chooses it on a copy of the board. */
#include <stdio.h>
#include <stdlib.h>

#include "mx_board.c"
#include "os.h"
#include "os_ram.h"

#define PC_DRAINED 0xC478u
#define PC_TURN 0x861Au
#define PC_VOICE 0x872Eu
#define PC_RUN 0x85E7u
#define PC_RESET 0x8003u

static mx_machine_t board, mine, copy;
static os_t os;
static uint8_t rom[MX_OS_BYTES], patches[MX_PATCH_BYTES];
static uint32_t rng, sent, fed, bad, turns;
static int slow;                         /* the last message makes 1.11 load a patch: some 0.2 s in which its queue may overflow */

static uint32_t rnd(uint32_t n)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (rng >> 8) % n;
}

static int read_file(const char *path, uint8_t *dst, size_t n)
{
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(dst, 1, n, f) : 0;
    if (f)
        fclose(f);
    return got == n;
}

static void put(const uint8_t *b, int n)
{
    int i;
    for (i = 0; i < n; i++)
        mx_midi_put(&board, b[i]);
    sent++;
}

static void put3(uint32_t a, uint32_t b, uint32_t c)
{
    uint8_t m[3] = {(uint8_t)a, (uint8_t)b, (uint8_t)c};
    put(m, (a & 0xE0) == 0xC0 ? 2 : 3);
}

static void put_patch(uint8_t op)            /* a patch of the ROM's, with a byte or two changed */
{
    uint8_t m[275] = {0xF0, 0x10, 0x06, op, (uint8_t)(op == 1 ? rnd(100) : 0)}, bytes[134] = {0};
    int i, sum = 0;
    os_unpack(patches + rnd(8) * 0x2000u + rnd(100) * 80u, bytes + 8);
    bytes[8] = (uint8_t)rnd(4);
    for (i = 0; i < 134; i++) {
        m[5 + 2 * i] = bytes[i] & 15;
        m[6 + 2 * i] = bytes[i] >> 4;
        sum += bytes[i];
    }
    m[273] = (uint8_t)((sum + (rnd(8) ? 0 : 1)) & 0x7F);   /* (now and then a wrong checksum) */
    m[274] = 0xF7;
    put(m, 275);
}

static void message(void)
{
    static const uint8_t CC[16] = {1, 2, 4, 7, 64, 121, 123, 124, 125, 126, 127, 31, 100, 101, 6, 64};
    const uint32_t ch = rnd(4) ? 0 : rnd(16), kind = rnd(100);
    slow = (kind >= 87 && kind < 89) || kind >= 93;
    if (kind < 45) {
        put3(0x90 | ch, 36 + rnd(14) * (1 + rnd(3)), rnd(128));
    } else if (kind < 75) {
        put3(0x80 | ch, 36 + rnd(14) * (1 + rnd(3)), rnd(128));
    } else if (kind < 87) {
        uint32_t n = CC[rnd(16)];
        if (n >= 121 && n <= 127 && (rnd(3) || (n == 123 && board.ram[OS_UNISON])))
            n = 64;
        slow = n >= 121;
        put3(0xB0 | ch, n, n == 100 ? rnd(3) : n == 101 ? 0 : n == 31 ? rnd(80) : rnd(128));
    } else if (kind < 89) {
        put3(0xC0 | ch, rnd(128), 0);
    } else if (kind < 91) {
        put3(0xD0 | ch, rnd(128), 0);
    } else if (kind < 93) {
        put3(0xE0 | ch, rnd(128), rnd(128));
    } else if (kind < 94) {
        uint8_t m[6] = {0xF0, 0x10, 0x06, 0x0A, (uint8_t)rnd(10), 0xF7};
        put(m, 6);
    } else if (kind < 95) {
        uint8_t m[5] = {0xF0, 0x10, 0x06, 0x0C, 0xF7};
        put(m, 5);
    } else if (kind < 97) {
        uint8_t m[7] = {0xF0, 0x10, 0x06, 0x06, (uint8_t)rnd(105), (uint8_t)rnd(128), 0xF7};
        m[4] = m[4] == 53 ? 54 : m[4];       /* (1.11 writes ENV 1's sustain over ENV 2's amplitude) */
        m[5] = m[4] == 48 ? m[5] & 3 : m[5];
        put(m, 7);
    } else if (kind < 98) {
        uint8_t m[9] = {0xF0, 0x10, 0x06, 0x0B, (uint8_t)rnd(11), (uint8_t)rnd(21), (uint8_t)rnd(128), (uint8_t)rnd(33), 0xF7};
        put(m, 9);
    } else {
        put_patch(rnd(2) ? 0x01 : 0x0D);
    }
}

static void differ(const char *what, int a, int theirs, int ours)
{
    uint32_t i;
    if (bad++ >= 25)
        return;
    printf("%s %04X: 1.11 %02X, ours %02X, omni %d mono %d mode %d, after", what, a + 0x6000, theirs, ours, board.ram[OS_OMNI],
           board.ram[OS_MONO], board.ram[OS_EDIT + 8]);
    for (i = fed < 18 ? 0 : fed - 18; i < fed; i++)
        printf(" %02X", board.rx[i & (MX_RX_RING - 1)]);
    printf("\n    1.11's notes");
    for (i = 0; i < 6; i++)
        printf(" %02X/%02X/%X", board.ram[0x1DB2 + 5 * i], board.ram[0x1DB3 + 5 * i], board.ram[0x1DB5 + 5 * i]);
    printf(" last %d; ours", (board.ram[0x1E6F] << 8 | board.ram[0x1E70]) ? ((board.ram[0x1E6F] << 8 | board.ram[0x1E70]) - 0x7DB2) / 5 : -1);
    for (i = 0; i < 6; i++)
        printf(" %02X/%02X/%X", os.note[i].note, os.note[i].on, os.note[i].channel);
    printf(" last %d; bytes 1.11 lost %u\n", os.last, board.acia.lost);
}

static void compare(const char *what, int from, int n)
{
    int a;
    for (a = from; a < from + n; a++)
        if (board.ram[a] != mine.ram[a]) {
            differ(what, a, board.ram[a], mine.ram[a]);
            mine.ram[a] = board.ram[a];      /* (each difference once) */
        }
}

#define NO_NOTE_YET 0xFF
static void drained(void)
{
    const uint8_t *q = board.ram + OS_AT(0x7993);   /* its queue of 512 bytes: where it reads, where it writes */
    const uint32_t waiting = ((uint32_t)(q[2] << 8 | q[3]) - (uint32_t)(q[0] << 8 | q[1])) & 511u;
    uint32_t to = board.rx_tail - (board.acia.sr & SR_RDRF ? 1u : 0u) - waiting;
    int v;
    if (fed == to)
        return;
    /* three things of 1.11's that ours does not do: after a program change a unison does not play the note it played
     * before it; the edit after a change of keyboard mode stops the notes again; a unison's other five voices go on
     * after All Notes Off (message) */
    for (v = 0; v < 6 && !board.ram[OS_AT(0x7DB3) + 5 * v]; v++)
        ;
    if (v == 6)
        board.ram[OS_AT(0x7E7A)] = NO_NOTE_YET;
    memcpy(mine.ram + OS_LEVER2, board.ram + OS_LEVER2, 6);   /* (the levers as the last turn took them) */
    mine.rx_head = mine.rx_tail = 0;
    for (; fed != to; fed++)
        os_midi_byte(&os, &mine, board.rx[fed & (MX_RX_RING - 1)]);
    compare("edit buffer", OS_EDIT + 5, 129);
    compare("master", OS_MASTER, 172);
    for (v = 0; v < 6; v++) {
        int at = (int)OS_VOICE(v);
        compare("release velocity", at + VB_REL_VEL, 1);
        compare("note", at + VB_NOTE, 2);
        compare("velocity", at + VB_VEL, 1);
    }
    compare("controller", OS_AT(0x7A3B), 0x7AB3 - 0x7A3B);
    compare("pedal 2's gate", OS_AT(0x7231), 1);
    compare("program", OS_AT(0x7AD7), 2);
    compare("voice channel", OS_AT(0x7C43), 6);
    compare("bank 0", 0x2000, 8000);
    compare("bank 1", 0x4000, 8000);
}

/* 0: 1.11's stack ran over its state (its timer's interrupts pile up under a load like this), and it is lost */
static int turn(void)
{
    int a, v, pages = 0;
    const int next = board.ram[OS_AT(0x7228)] << 8 | board.ram[OS_AT(0x7229)];
    if (next < 0x7531 || next > 0x7536)
        return 0;
    board.ram[OS_AT(0x7A07)] = board.ram[OS_AT(0x7A0A)] = board.ram[OS_EDIT + 8];   /* (drained) */
    for (a = 0x1531; a < 0x1537; a++)
        for (v = 0; v < 6; v++)
            pages |= board.ram[a] == 0x60 + 3 * v ? 1 << v : 0;
    if (pages != 0x3F)
        return 1;                            /* (its timer cut the turn before this one as it wrote the list) */
    copy = board;
    os_turn_prepare(&copy);
    v = os_turn_voice(&copy);
    do {
        if (board.cpu.cycles >= board.line_at)
            lines(&board);
        m6809_exec(&board.cpu);
        if (board.cpu.pc == PC_RUN)
            return 1;
    } while (board.cpu.pc != PC_VOICE);
    turns++;
    if (v != (board.cpu.dp - 0x60) / 3)
        differ("voice", 0, (board.cpu.dp - 0x60) / 3, v);
    for (a = 0; a < 0x1593; a++)             /* ($7216, $722A, $7538: 1.11's own counters) */
        if (a != 0x1216 && a != 0x122A && !(a >= 0x1538 && a < 0x153E) && board.ram[a] != copy.ram[a])
            differ("turn", a, board.ram[a], copy.ram[a]);
    return 1;
}

int main(int argc, char **argv)
{
    uint32_t n;
    uint64_t next = 0;
    if (argc < 6 || !read_file(argv[1], rom, sizeof rom) || !read_file(argv[2], patches, sizeof patches)
        || !read_file(argv[3], board.ram, sizeof board.ram)) {
        fprintf(stderr, "usage: shadow_midi OS_ROM PATCH_ROM RAM_IMAGE SEED MESSAGES\n");
        return 2;
    }
    rng = (uint32_t)(atoi(argv[4]) + 1) * 2654435761u;
    n = (uint32_t)atoi(argv[5]);
    board.ram[OS_OMNI] = (uint8_t)rnd(2);
    mx_machine_init(&board, rom, patches);
    mx_machine_reset(&board);
    while (board.cpu.cycles < 2 * MX_CLOCK_HZ) {
        if (board.cpu.cycles >= board.line_at)
            lines(&board);
        m6809_exec(&board.cpu);
    }
    mx_machine_init(&mine, rom, patches);
    memcpy(mine.ram, board.ram, sizeof mine.ram);
    os_start(&os, &mine);
    memcpy(mine.ram, board.ram, sizeof mine.ram);
    while (sent < n || board.rx_tail != board.rx_head) {
        if (board.cpu.cycles >= next && sent < n) {
            message();
            next = board.cpu.cycles + (slow ? 1000000u : rnd(3) ? rnd(60000) : 0);
            if (board.rx_head - board.rx_tail > 100)
                next = board.cpu.cycles + 1000000u;
        }
        if (board.cpu.cycles >= board.line_at)
            lines(&board);
        m6809_exec(&board.cpu);
        if (board.cpu.pc == PC_DRAINED)
            drained();
        else if (board.cpu.pc == PC_RESET || (board.cpu.pc == PC_TURN && !turn())) {
            printf("1.11 crashed after message %u\n", sent);
            break;
        }
    }
    printf("%u messages, %u turns, %u differences\n", sent, turns, bad);
    return bad != 0 || !turns;
}
