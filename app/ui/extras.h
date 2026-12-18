/* Copyright (c) 2026 Conte Audio Lab */
/* What a preset keeps beside its sound: the arpeggiator, the sequencer and the chords (ui/perform.h's settings) and
 * whether the arpeggiator and the chords are on. The sound stays in the original's 80-byte record, in the board's RAM;
 * the extras are a record of ours by the program's number, tied to the sound by its CRC-16: a sound written over by
 * something that knows nothing of them (another editor, an init boot) leaves them behind, and they are not used.
 * Portable: app.c keeps the banks in the flash and gives each program's record as it is chosen. */
#pragma once
#include <stdint.h>

#include "perform.h"

#define PX_SOUND_BYTES 80u               /* the original's record */
#define PX_PATCHES 100u                  /* a bank's; the RAM banks, 0 and 1, keep the player's extras */
enum { PX_ARP = 1, PX_CHORD = 4, PX_GONE = 0x20, PX_HAS = 0x40 };
/* flags: on, as app.c's extras_on; PX_HAS: there is a record; PX_GONE: the player took the sound's own away */

typedef struct {
    uint8_t flags, rsv;
    uint16_t crc;                        /* the sound's */
    uint8_t v[PF_NFIELD];                /* the settings by number (PF_*) */
} px_rec_t;

typedef struct {                         /* a bank, as the flash keeps it */
    uint32_t magic;
    px_rec_t rec[PX_PATCHES];
} px_bank_t;

typedef struct {                         /* the extras in use, or a preset's */
    pf_cfg_t cfg;
    uint8_t on;                          /* PX_ARP, PX_CHORD */
} px_set_t;

/* The player's own extras come back when a preset with extras is left for one without. `own` is what was in use on
 * reaching the program playing, so what was set up to be saved in it stays in it */
typedef struct {
    px_set_t own;
    uint8_t in_preset;                   /* the extras in use are a preset's, not the player's own */
} px_use_t;

void px_bank_init(px_bank_t *b);
int px_bank_valid(const px_bank_t *b, int bytes);    /* bytes: as many as the store gave */

void px_pack(px_rec_t *r, const px_set_t *s, const uint8_t *sound);
int px_unpack(const px_rec_t *r, const uint8_t *sound, px_set_t *s);   /* 0: none for this sound, *s as it was */
void px_remove(px_rec_t *r, const uint8_t *sound);
int px_removed(const px_rec_t *r, const uint8_t *sound);   /* px_remove's, for this sound */
int px_same(const px_set_t *a, const px_set_t *b);

void px_use_init(px_use_t *u, const px_set_t *own);
void px_arrive(px_use_t *u, const px_set_t *preset, px_set_t *live);   /* a program reached: its extras, or 0 none */
void px_taken(px_use_t *u);                          /* the extras in use went into a preset, or came from a file */
void px_leave(px_use_t *u, px_set_t *live);          /* the player's own again */
const px_set_t *px_own(const px_use_t *u, const px_set_t *live);
