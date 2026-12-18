/* Copyright (c) 2026 Conte Audio Lab */
/* The instrument's own presets: two banks of a hundred, their names, and the extras a preset may come with
 * (ui/extras.h). Made by tools/gen_presets.py from presets/. Both go into the board's RAM, where the player writes over
 * them: 0 has the sounds it comes with, 1 is the player's. The player's patch ROM adds banks 2 to 9. */
#pragma once
#include <stdint.h>

#include "extras.h"

#define MX_RECORD_BYTES PX_SOUND_BYTES
#define MX_BANK_PATCHES PX_PATCHES
#define MX_BANK_WINDOW 0x2000u           /* a bank's place in the patch ROM and in the RAM */
#define MX_RAM_BANKS 2u
#define MX_OWN_BANKS 2u
#define MX_OWN (MX_OWN_BANKS * MX_BANK_PATCHES)
#define MX_BANKS 10u                     /* with the player's patch ROM */
#define MX_PATCHES (MX_BANKS * MX_BANK_PATCHES)
#define MX_NAME_LEN 8u                   /* a preset's, at most */

#define MX_OWN_SETTINGS 12u
typedef struct {                         /* the extras a preset comes with: what differs from pf_defaults */
    uint16_t preset;
    uint8_t on, n;                       /* PX_ARP, PX_CHORD; the settings given */
    uint8_t set[MX_OWN_SETTINGS][2];     /* (PF_*, value) */
} mx_own_extras_t;

extern const uint8_t MX_PRESET[MX_OWN][MX_RECORD_BYTES];
extern const char MX_PRESET_NAME[MX_OWN][MX_NAME_LEN + 1u];
extern const char MX_BANK_NAME[MX_OWN_BANKS][16];
extern const mx_own_extras_t MX_PRESET_EXTRAS[];      /* ended by preset MX_OWN */

int mx_own_extras(uint32_t preset, px_set_t *s);      /* 0: it comes with none, *s as it was */
/* our banks past the RAM's as a patch ROM's image, 64 KiB; the banks there are not, silent */
void mx_own_window(uint8_t *image, uint32_t bytes);
