/* Copyright (c) 2026 Conte Audio Lab */
/* Conte Audio Lab's own operating system for the Matrix-1000's board, in place of the 6809 and its ROM: the engine's
 * runs, the assignment of notes to voices, MIDI and the System Exclusive, the programs. The voices' part is
 * engine/os_voice.h. It behaves as Oberheim's 1.11 does (docs/rea.md in the research repository; tests/shadow.c),
 * and keeps its state at the same addresses of the board's RAM (engine/os_ram.h): a RAM kept under one runs under
 * the other. Left out: the group of several units, the panel's menus, the calibration (the voices here are always
 * the same: what it would find is known). */
#pragma once
#include <stdint.h>

#include "mx_machine.h"
#include "os_voice.h"

#define OS_SYSEX_MAX 352u                /* the longest message taken: the master parameters, 172 bytes in halves */

#define OS_ASKS 8

typedef struct { uint8_t note, on, channel, velocity; } os_note_t;

typedef struct {
    os_program_t prog;
    uint8_t seen[OS_FIELDS + 10];        /* the patch's and the master's bytes it was compiled from */
    uint8_t mode;                        /* that patch's keyboard mode */
    /* the notes: one entry a voice */
    os_note_t note[MX_NVOICES];
    uint8_t last, unison_note;
    /* MIDI in */
    uint8_t status, have, data[2];
    uint8_t in_sysex;
    uint16_t sysex_n;
    uint8_t sysex[OS_SYSEX_MAX];
    uint8_t param, rpn[2];               /* what the data entry controllers change */
    uint8_t sensing;
    uint64_t byte_at, quiet_at;          /* when the next byte may arrive, and when active sensing gives up */
    /* the dumps asked for, sent a message at a time */
    struct { uint8_t kind, number; } asked[OS_ASKS];
    uint32_t asked_n;
    uint64_t dump_at;
    /* the engine */
    uint8_t pass;
    uint64_t due;                        /* the cycle of the next voice's turn */
} os_t;

void os_ram_power_on(mx_machine_t *m);   /* a RAM never used: the master parameters as from the factory, plain patches */
void os_start(os_t *o, mx_machine_t *m);                 /* power on, the RAM kept */
void os_run(os_t *o, mx_machine_t *m, uint64_t until);   /* to that cycle */

/* its parts, for tests/shadow.c */
void os_turn_prepare(mx_machine_t *m);                   /* each voice's notes as its next turn takes them */
int os_turn_voice(mx_machine_t *m);                      /* the voice whose turn it is, with its controllers */
void os_midi_byte(os_t *o, mx_machine_t *m, uint8_t b);
void os_unpack(const uint8_t *record, uint8_t *bytes);   /* 80 bytes <-> bytes 8 to 133 of a patch */
void os_pack(const uint8_t *bytes, uint8_t *record);
