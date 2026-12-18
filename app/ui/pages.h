/* Copyright (c) 2026 Conte Audio Lab */
/* The pages beside the main screen (ui/pages.c): ARP, SEQ, CHORD, GLOBAL and the patch's sections (ui/patch.c), their
 * settings turned and drawn in the main screen's language (ui/panel.h). Portable: app.c gives them the encoders and takes the settings changed. */
#pragma once
#include <stdint.h>

#include "patch.h"
#include "perform.h"

enum { PAGE_MAIN, PAGE_ARP, PAGE_SEQ, PAGE_CHORD, PAGE_GLOBAL, PAGE_PATCH, NPAGE };
enum { ARPF_MODE, ARPF_RANGE, ARPF_TEMPO, ARPF_DIV, ARPF_GATE, ARPF_LATCH, NARPF };
enum { SEQF_STEPS, SEQF_PULSES, SEQF_ROTATE, SEQF_NOTE };      /* a track's, on K1 .. K4 */
enum { SEQC_TEMPO, SEQC_DIV, SEQC_GATE };                      /* the clock row's, on K1 .. K3 */
#define SEQ_ROWS (SEQ_TRACKS + 1)
enum { CHORDF_KEY, CHORDF_SCALE, CHORDF_TYPE, CHORDF_VOICING, NCHORDF };
enum { GLOBAL_OCTAVE, GLOBAL_LINK, GLOBAL_PRESETS, GLOBAL_BLE, NGLOBAL };

/* Ableton Link as app.c finds it: off; on with no Wi-Fi network kept; looking for those kept; joining one; the last
 * join failed (link_why); joined and alone in its session; following a session with peers */
enum { LINK_OFF, LINK_NO_NET, LINK_SEARCHING, LINK_CONNECTING, LINK_FAILED, LINK_ALONE, LINK_FOLLOW };

typedef struct {
    int page;
    uint8_t sel[NPAGE];                  /* each page's row */
    pf_cfg_t cfg;
    int8_t octave;                       /* -2 .. +2 */
    uint8_t link;                        /* Ableton Link on */
    uint8_t ignore;                      /* the presets' extras are not used (ui/extras.h) */
    uint8_t ble;                         /* Bluetooth on */
    int arp_on, seq_on, chord_on;
    int link_state, link_peers, link_bpm10;
    char link_why[24];
    int ext;                             /* MIDI clock is coming */
    int seq_key, seq_octave;             /* the sequencer's transposition, and its step (the seq_t's count) */
    uint32_t seq_count;
    patch_t patch;
} pages_t;

void pages_select(pages_t *g, int delta);                    /* SEL / PARAMETER: the row */
int pages_turn(pages_t *g, int knob, int delta);             /* K1 .. K4 (0 .. 3), or -1 ALGO, the row's value:
                                                              * 1 a setting changed */
const char *pages_key_name(int note);                        /* "C" .. "B" */
void pages_value(const pages_t *g, char *name, char *value); /* the selected row in words (24 bytes each) */
void pages_draw(uint16_t *px, int y0, int h, const pages_t *g);
