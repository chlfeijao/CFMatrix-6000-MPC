/* Copyright (c) 2026 Conte Audio Lab */
/* The player's ROMs in the flash (ui/romload.c): the OS ROM of their own Matrix-1000 and, if they have it, its patch
 * ROM (banks 2 to 9), received over SysEx from the editor page, checked, and read in place at each start. No Oberheim
 * data ships with a release: each player loads their own.
 *
 * The flash region, RL_SIZE bytes from the platform's base:
 *   0x00000  the heads, one of 16 bytes a slot, written last, once the rest checks out: "MTX6ROM1", size, CRC-32
 *   0x01000  the OS ROM, 32 KiB
 *   0x09000  the patch ROM, 64 KiB
 *
 * The frames, the bytes between F0 and F7: 7D 44 4D 06, then a command:
 *   01 SLOT                  begin a slot (RL_OS, RL_PATCH): what it held is gone; the sound stops
 *   02 OFF*4 N*2 DATA        N bytes (at most RL_CHUNK) at OFF, in order, 7 bytes packed in 8 (numbers: 7 bits a
 *                            byte, low first)
 *   03 CRC*5                 end: the image's CRC-32 (zlib's); checked against the flash, then the head written
 *   04                       status
 *   05 SLOT                  remove a slot's image
 * Each answered with 7D 44 4D 06 CODE ARG*4: RL_OK and the next offset wanted (begin, data), or an error. Status:
 * a bit a slot loaded, and from bit RL_NSLOT a bit a slot the build carries. */
#pragma once
#include <stdint.h>

enum { RL_OS, RL_PATCH, RL_NSLOT };
#define RL_HEADS 0x1000u
#define RL_OS_BYTES (32u * 1024u)
#define RL_PATCH_BYTES (64u * 1024u)
#define RL_SIZE (RL_HEADS + RL_OS_BYTES + RL_PATCH_BYTES)
#define RL_SECTOR 0x1000u
#define RL_CHUNK 256u
#define RL_REPLY 9u

enum { RL_OK, RL_BAD_FRAME, RL_OUT_OF_ORDER, RL_FLASH, RL_CRC, RL_NOT_OS, RL_IDLE_NOW };
enum { RL_EV_NONE, RL_EV_STOP, RL_EV_DONE };     /* what the app must do after a frame: silence; start again */

/* the region, offsets from its start: read in place (0: unreadable), a 4 KiB sector erased, bytes written (0 = done) */
typedef struct {
    const uint8_t *(*read)(uint32_t off);
    int (*erase)(uint32_t off);
    int (*write)(uint32_t off, const void *src, uint32_t n);
} rl_flash_t;

typedef struct {
    const rl_flash_t *fl;
    uint32_t builtin;              /* a bit a slot the build carries (for the status) */
    int receiving, slot;
    uint32_t next, erased;         /* the next offset wanted; the slot erased below this */
} rl_t;

void rl_init(rl_t *r, const rl_flash_t *fl, uint32_t builtin);
/* a SysEx frame (the bytes between F0 and F7): -1 not a loader frame; else its answer's length in out (RL_REPLY
 * bytes, F0 and F7 not included), and *ev what the app must do */
int rl_sysex(rl_t *r, const uint8_t *p, uint32_t n, uint8_t *out, int *ev);
/* a slot's image in the flash, or 0: none, torn, or an OS this firmware does not run */
const uint8_t *rl_image(const rl_flash_t *fl, int slot);
uint32_t rl_total(const rl_t *r);                          /* the size of the slot being received */
uint32_t rl_crc32(uint32_t crc, const uint8_t *p, uint32_t n);   /* zlib's */
