/* Copyright (c) 2026 Conte Audio Lab */
/* M-Vave Matrix 6000 for the FM-1: the app's half of the contract with fm1-base (its template's app.h, MPL-2.0
 * platform). This directory is the fm1-base app: base/tools/build.py app (see README.md). */
#pragma once
#include <stdint.h>
#include "plat.h"

/* the flash erased in windows of about 1 ms with the sound on between them: presets are saved while the sequencer plays */
#ifndef FM1B_ERASE_SLICED
#define FM1B_ERASE_SLICED 1
#endif
#define APP_NAME "MATRIX 6000"
#define NEXT_VERSION "0.1"               /* what a development build is on the way to: shown as "0.1 DEV" */
#define APP_SPLASH_RGB RGB(28, 118, 204)
#define APP_SPLASH                       /* the boot screen, after the owner's drawing (ui/splash.c) */
void app_splash(void);
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_BLE_AT_BOOT (!app_ble_off())   /* Bluetooth at power-on: as SAVE on GLOBAL kept it */
int app_ble_off(void);
#define APP_SYSEX                        /* the Matrix-1000's SysEx over USB, to and from its OS, and ours */
int app_sysex(const uint8_t *p, uint32_t n);
#define APP_CPU_KHZ                      /* plat_cpu_khz (the development speed test) */
#define APP_LOG                          /* the development readout over USB-MIDI (F0 7D 4C 47 F7) */
void app_log(void (*line)(const char *t));

/* the store: the settings, the panel calibration and Bluetooth's pairings (the platform's). The board's RAM, the
 * Matrix-1000's battery-backed 32 KiB, is kept outside the store in the data area as two copies (app.c RAM_A,
 * RAM_B). The Wi-Fi networks kept (the platform's: Ableton Link's network), then the presets' extras, a RAM bank each
 * (ui/extras.h), came after the others: an object's number and place never change, or an update would lose it */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_WIFI, OBJ_EXTRAS_0, OBJ_EXTRAS_1, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xCA000u, 0xC2000u, 0xC4000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks (fm1-base host/plat_host.c "expect"): booted, boot, kept, saves, program, named, voices, bufferN, octave, volume, page, arp,
 * seq, chord, link, bpm */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
