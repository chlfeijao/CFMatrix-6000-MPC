/* Copyright (c) 2026 Conte Audio Lab */
#include "pages.h"

#include "gfx.h"
#include "mx_libc.h"
#include "panel.h"

#define C_ROW RGB(22, 23, 24)
#define C_ROW_SEL RGB(58, 60, 64)
#define C_TEXT RGB(244, 246, 248)
#define C_GREY RGB(168, 171, 176)
#define C_DIM RGB(92, 95, 100)
#define C_BLUE RGB(24, 132, 228)
#define C_ORANGE RGB(255, 122, 0)
#define C_GREEN RGB(72, 255, 104)
#define TEXT_MAX 24

static const char *const DIV[ARP_NDIV] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};

static int limit(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void cat(char *d, const char *s)          /* d holds TEXT_MAX */
{
    int n = 0;
    while (d[n])
        n++;
    while (*s && n < TEXT_MAX - 1)
        d[n++] = *s++;
    d[n] = 0;
}

static void copy(char *d, const char *s)
{
    d[0] = 0;
    cat(d, s);
}

static void cat_int(char *d, int v)
{
    char r[12], t[13];
    int n = 0, k = 0;
    unsigned u = v < 0 ? (unsigned)-v : (unsigned)v;
    do
        r[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) != 0);
    if (v < 0)
        t[k++] = '-';
    while (n)
        t[k++] = r[--n];
    t[k] = 0;
    cat(d, t);
}

const char *pages_key_name(int note)
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return NAME[(note % 12 + 12) % 12];
}

static void note_name(char *d, int note)          /* C4 = 60 */
{
    cat(d, pages_key_name(note));
    cat_int(d, note / 12 - 1);
}

/* ------------------------------------------------------------------ the settings --- */
void pages_select(pages_t *g, int delta)
{
    static const uint8_t ROWS[NPAGE] = {1, NARPF, SEQ_ROWS, NCHORDF, NGLOBAL, 1};
    if (g->page == PAGE_PATCH) {
        patch_select(&g->patch, delta);
        return;
    }
    g->sel[g->page] = (uint8_t)limit(g->sel[g->page] + delta, 0, ROWS[g->page] - 1);
}

static void arp_turn(arp_cfg_t *c, int field, int d)
{
    switch (field) {
    case ARPF_MODE: c->mode = (uint8_t)limit(c->mode + d, 0, ARP_NMODE - 1); break;
    case ARPF_RANGE: c->range = (uint8_t)limit(c->range + d, 1, ARP_RANGE_MAX); break;
    case ARPF_TEMPO: c->bpm = (uint8_t)limit(c->bpm + d, ARP_BPM_MIN, ARP_BPM_MAX); break;
    case ARPF_DIV: c->div = (uint8_t)limit(c->div + d, 0, ARP_NDIV - 1); break;
    case ARPF_GATE: c->gate = (uint8_t)limit(c->gate + 5 * d, ARP_GATE_MIN, ARP_GATE_MAX); break;
    default: c->latch = d > 0; break;
    }
}

static void track_turn(seq_track_t *t, int field, int d)
{
    switch (field) {
    case SEQF_STEPS:
        t->steps = (uint8_t)limit(t->steps + d, 1, SEQ_STEPS_MAX);
        t->pulses = (uint8_t)limit(t->pulses, 0, t->steps);
        t->rotate = (uint8_t)limit(t->rotate, 0, t->steps - 1);
        break;
    case SEQF_PULSES: t->pulses = (uint8_t)limit(t->pulses + d, 0, t->steps); break;
    case SEQF_ROTATE: t->rotate = (uint8_t)((t->rotate + d % t->steps + t->steps) % t->steps); break;
    default: t->note = (uint8_t)limit(t->note + d, 0, 127); break;
    }
}

static void clock_turn(pf_cfg_t *c, int field, int d)
{
    switch (field) {
    case SEQC_TEMPO: arp_turn(&c->arp, ARPF_TEMPO, d); break;
    case SEQC_DIV: c->seq.div = (uint8_t)limit(c->seq.div + d, 0, ARP_NDIV - 1); break;
    case SEQC_GATE: c->seq.gate = (uint8_t)limit(c->seq.gate + 5 * d, ARP_GATE_MIN, ARP_GATE_MAX); break;
    default: break;
    }
}

static void chord_turn(chord_cfg_t *c, int field, int d)
{
    switch (field) {
    case CHORDF_KEY: c->key = (uint8_t)(((c->key + d) % 12 + 12) % 12); break;
    case CHORDF_SCALE: c->scale = (uint8_t)limit(c->scale + d, 0, CHORD_NSCALE - 1); break;
    case CHORDF_TYPE: c->type = (uint8_t)limit(c->type + d, 0, CHORD_NTYPE - 1); break;
    default: c->voicing = (uint8_t)limit(c->voicing + d, 0, CHORD_NVOICING - 1); break;
    }
}

int pages_turn(pages_t *g, int knob, int delta)
{
    int row = g->sel[g->page];
    switch (g->page) {
    case PAGE_ARP:
        if (knob >= 0)
            return 0;                             /* (the knobs stay the patch's there) */
        arp_turn(&g->cfg.arp, row, delta);
        return 1;
    case PAGE_SEQ:
        if (row < SEQ_TRACKS)
            track_turn(&g->cfg.seq.t[row], knob < 0 ? SEQF_PULSES : knob, delta);
        else
            clock_turn(&g->cfg, knob < 0 ? SEQC_TEMPO : knob, delta);
        return 1;
    case PAGE_CHORD:
        if (knob >= 0)
            g->sel[PAGE_CHORD] = (uint8_t)knob;
        chord_turn(&g->cfg.chord, g->sel[PAGE_CHORD], delta);
        return 1;
    case PAGE_GLOBAL:
        if (knob >= 0)
            return 0;
        if (row == GLOBAL_OCTAVE)
            g->octave = (int8_t)limit(g->octave + delta, -2, 2);
        else if (row == GLOBAL_LINK)
            g->link = delta > 0;
        else if (row == GLOBAL_BLE)
            g->ble = delta > 0;
        else
            g->ignore = delta < 0;
        return 1;
    default: return 0;
    }
}

/* ------------------------------------------------------------------ the settings in words --- */
static void tempo_text(const pages_t *g, char *v)
{
    if (g->link_state == LINK_FOLLOW) {
        cat(v, "LINK");
    } else if (g->ext) {
        cat(v, "CLOCK");
    } else {
        cat_int(v, g->cfg.arp.bpm);
    }
}

static const char *const ARP_ROW[NARPF] = {"MODE", "RANGE", "TEMPO", "DIV", "GATE", "LATCH"};

static void arp_text(const pages_t *g, int field, char *v)
{
    static const char *const MODE[ARP_NMODE] = {"UP", "DOWN", "UPDOWN", "ORDER", "RANDOM"};
    const arp_cfg_t *c = &g->cfg.arp;
    v[0] = 0;
    switch (field) {
    case ARPF_MODE: cat(v, MODE[c->mode]); break;
    case ARPF_RANGE: cat_int(v, c->range); cat(v, " OCT"); break;
    case ARPF_TEMPO: tempo_text(g, v); break;
    case ARPF_DIV: cat(v, DIV[c->div]); break;
    case ARPF_GATE: cat_int(v, c->gate); break;
    default: cat(v, c->latch ? "ON" : "OFF"); break;
    }
}

static const char *const CHORD_ROW[NCHORDF] = {"KEY", "SCALE", "CHORD", "VOICING"};

static const char *chord_text(const chord_cfg_t *c, int field)
{
    switch (field) {
    case CHORDF_KEY: return c->scale == CHORD_PAR_MAJOR || c->scale == CHORD_PAR_MINOR ? "ANY" : pages_key_name(c->key);
    case CHORDF_SCALE: return CHORD_SCALE_NAME[c->scale];
    case CHORDF_TYPE: return CHORD_TYPE_NAME[c->type];
    default: return CHORD_VOICING_NAME[c->voicing];
    }
}

static const char *const GLOBAL_ROW[NGLOBAL] = {"OCTAVE", "ABLETON LINK", "PRESET EXTRAS", "BLUETOOTH"};

static void link_text(const pages_t *g, char *v)
{
    static const char *const STATE[] = {"OFF", "NO NETWORK", "SEARCHING", "CONNECTING", "FAILED", "ON"};
    v[0] = 0;
    if (g->link && g->link_state == LINK_FOLLOW) {
        cat_int(v, g->link_peers);
        cat(v, g->link_peers == 1 ? " PEER" : " PEERS");
    } else if (g->link) {
        cat(v, g->link_state == LINK_OFF ? "ON" : STATE[g->link_state]);
    } else {
        cat(v, STATE[LINK_OFF]);
    }
}

static void global_text(const pages_t *g, int field, char *v)
{
    if (field == GLOBAL_LINK) {
        link_text(g, v);
    } else if (field == GLOBAL_PRESETS) {
        copy(v, g->ignore ? "OFF" : "ON");
    } else if (field == GLOBAL_BLE) {
        copy(v, g->ble ? "ON" : "OFF");
    } else {
        copy(v, g->octave < 0 ? "" : "+");
        cat_int(v, g->octave);
    }
}

void pages_value(const pages_t *g, char *name, char *value)
{
    int row = g->sel[g->page];
    name[0] = value[0] = 0;
    switch (g->page) {
    case PAGE_ARP:
        copy(name, ARP_ROW[row]);
        arp_text(g, row, value);
        break;
    case PAGE_SEQ:
        if (row < SEQ_TRACKS) {
            const seq_track_t *t = &g->cfg.seq.t[row];
            char l[2] = {(char)('A' + row), 0};
            copy(name, l);
            cat_int(value, t->steps);
            cat(value, "/");
            cat_int(value, t->pulses);
            cat(value, " ");
            note_name(value, t->note);
        } else {
            tempo_text(g, name);
            copy(value, DIV[g->cfg.seq.div]);
        }
        break;
    case PAGE_CHORD:
        copy(name, CHORD_ROW[row]);
        copy(value, chord_text(&g->cfg.chord, row));
        break;
    case PAGE_GLOBAL:
        copy(name, row == GLOBAL_LINK ? "LINK" : row == GLOBAL_PRESETS ? "PRESETS" : GLOBAL_ROW[row]);
        global_text(g, row, value);
        break;
    case PAGE_PATCH: patch_value(&g->patch, name, value); break;
    default: break;
    }
}

/* ------------------------------------------------------------------ drawing --- */
#define BODY_Y 96
#define BODY_H (GFX_H - BODY_Y - 4)

static void row_box(int y, int h, int sel)
{
    gfx_rect(8, y, 224, h, sel ? C_ROW_SEL : C_ROW);
    panel_led(13, y + (h - 8) / 2, sel);
}

static void row(int y, int h, const char *name, const char *value, int sel)
{
    if (!gfx_band_hits(y, h))
        return;
    row_box(y, h, sel);
    gfx_text(28, y + (h - 7) / 2, name, sel ? C_TEXT : C_GREY, 1);
    gfx_text_right(226, y + (h - 14) / 2, value, sel ? C_ORANGE : C_TEXT, 2);
}

static void draw_arp(const pages_t *g)
{
    static const char *const NAME[NARPF] = {"MODE", "RANGE", "TEMPO", "DIVISION", "GATE %", "LATCH"};
    char v[TEXT_MAX];
    int i;
    for (i = 0; i < NARPF; i++) {
        arp_text(g, i, v);
        row(BODY_Y + 5 + i * 22, 20, NAME[i], v, i == g->sel[PAGE_ARP]);
    }
}

static void draw_track(const pages_t *g, int i, int y)
{
    const seq_track_t *t = &g->cfg.seq.t[i];
    int sel = i == g->sel[PAGE_SEQ], w = 196 / t->steps, now = -1, s;
    char v[TEXT_MAX] = {(char)('A' + i), 0};
    if (!gfx_band_hits(y, 27))
        return;
    w = w > 14 ? 14 : w;
    if (g->seq_on && g->seq_count)
        now = (int)((g->seq_count - 1u) % t->steps);
    gfx_rect(8, y, 224, 27, sel ? C_ROW_SEL : C_ROW);
    panel_led(13, y + 9, sel);
    gfx_text(28, y + 3, v, sel ? C_TEXT : C_GREY, 1);
    v[0] = 0;
    cat_int(v, t->steps);
    cat(v, "/");
    cat_int(v, t->pulses);
    cat(v, "  ROT ");
    cat_int(v, t->rotate);
    gfx_text(42, y + 3, v, sel ? C_TEXT : C_GREY, 1);
    v[0] = 0;
    note_name(v, t->note);
    gfx_text_right(226, y + 3, v, sel ? C_ORANGE : C_TEXT, 1);
    for (s = 0; s < t->steps; s++) {
        int hit = seq_hit(t, s);
        uint16_t c = s == now ? (hit ? C_TEXT : C_ORANGE) : hit ? C_BLUE : C_DIM;
        gfx_rect(28 + s * w, hit || s == now ? y + 13 : y + 21, w - 1, hit || s == now ? 11 : 3, c);
    }
}

static void draw_seq(const pages_t *g)
{
    int i, y = BODY_Y + 5 + SEQ_TRACKS * 29, sel = g->sel[PAGE_SEQ] == SEQ_TRACKS;
    char v[TEXT_MAX];
    for (i = 0; i < SEQ_TRACKS; i++)
        draw_track(g, i, BODY_Y + 4 + i * 29);
    if (!gfx_band_hits(y, 16))
        return;
    row_box(y, 15, sel);
    v[0] = 0;
    tempo_text(g, v);
    cat(v, "  ");
    cat(v, DIV[g->cfg.seq.div]);
    cat(v, "  ");
    cat_int(v, g->cfg.seq.gate);
    cat(v, "%");
    gfx_text(28, y + 4, v, sel ? C_ORANGE : C_TEXT, 1);
    copy(v, "KEY ");
    cat(v, pages_key_name(g->seq_key));
    if (g->seq_octave) {
        cat(v, g->seq_octave > 0 ? " OCT+" : " OCT");
        cat_int(v, g->seq_octave);
    }
    gfx_text_right(226, y + 4, v, C_GREY, 1);
}

static void draw_chord(const pages_t *g)
{
    static const char *const KNOB[NCHORDF] = {"K1 KEY", "K2 SCALE", "K3 CHORD", "K4 VOICING"};
    int i;
    for (i = 0; i < NCHORDF; i++)
        row(BODY_Y + 5 + i * 33, 31, KNOB[i], chord_text(&g->cfg.chord, i), i == g->sel[PAGE_CHORD]);
}

static void draw_global(const pages_t *g)
{
    char v[TEXT_MAX];
    int i;
    for (i = 0; i < NGLOBAL; i++) {
        global_text(g, i, v);
        row(BODY_Y + 3 + i * 27, 25, GLOBAL_ROW[i], v, i == g->sel[PAGE_GLOBAL]);
    }
    if (!gfx_band_hits(BODY_Y + 112, 26) || !g->link)
        return;
    if (g->link_state == LINK_FOLLOW || g->link_state == LINK_ALONE) {
        v[0] = 0;
        cat_int(v, g->link_bpm10 / 10);
        cat(v, ".");
        cat_int(v, g->link_bpm10 % 10);
        cat(v, " BPM");
        gfx_text_center(GFX_W / 2, BODY_Y + 117, v, C_GREEN, 2);
    } else if (g->link_state == LINK_FAILED) {
        gfx_text_center(GFX_W / 2, BODY_Y + 117, g->link_why, C_ORANGE, 1);
    } else if (g->link_state == LINK_NO_NET) {
        gfx_text_center(GFX_W / 2, BODY_Y + 113, "JOIN A WI-FI NETWORK", C_GREY, 1);
        gfx_text_center(GFX_W / 2, BODY_Y + 125, "FROM THE EDITOR PAGE", C_GREY, 1);
    }
}

void pages_draw(uint16_t *px, int y0, int h, const pages_t *g)
{
    static const char *const TITLE[NPAGE] = {"", "ARPEGGIO", "SEQUENCER", "CHORDS", "GLOBAL", ""};
    const char *bar = g->page == PAGE_ARP ? (g->arp_on ? "ON" : "OFF") : g->page == PAGE_SEQ
                      ? (g->seq_on ? "PLAY" : "STOP") : g->page == PAGE_CHORD ? (g->chord_on ? "ON" : "OFF") : g->page == PAGE_PATCH
                      ? g->patch.name : "SETTINGS";
    char name[TEXT_MAX], value[TEXT_MAX], text[TEXT_MAX];
    int n = 0;
    pages_value(g, name, value);
    copy(text, name);
    cat(text, g->page == PAGE_SEQ && g->sel[PAGE_SEQ] == SEQ_TRACKS ? "  " : ": ");
    cat(text, value);
    while (text[n])
        n++;
    gfx_band(px, y0, h);
    gfx_rect(0, y0, GFX_W, h, PANEL_C_BG);
    if (gfx_band_hits(0, BODY_Y))
        panel_head(g->page == PAGE_PATCH ? patch_title(&g->patch) : TITLE[g->page], bar, n > PANEL_DISPLAY_LEN ? value : text);
    if (!gfx_band_hits(BODY_Y, BODY_H))
        return;
    panel_section(4, BODY_Y, 232, BODY_H);
    switch (g->page) {
    case PAGE_ARP: draw_arp(g); break;
    case PAGE_SEQ: draw_seq(g); break;
    case PAGE_CHORD: draw_chord(g); break;
    case PAGE_PATCH: patch_draw(&g->patch, BODY_Y + 5, BODY_H - 6); break;
    default: draw_global(g); break;
    }
}
