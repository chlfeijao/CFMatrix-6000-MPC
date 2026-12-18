/* Copyright (c) 2026 Conte Audio Lab */
#include "patch.h"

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
#define TEXT_MAX 24

/* ------------------------------------------------------------------ the parameters --- */
enum { S_NUM, S_SIGNED, S_ONOFF, S_WAVE1, S_WAVE2, S_LEVERS, S_KEYB, S_SYNC, S_KEYMODE, S_LAG, S_TRIG, S_ENVTRIG, S_ENVMODE,
       S_ENVLFO, S_LFOWAVE, S_LFOTRIG, S_SOURCE };
typedef struct {
    const char *name;
    uint8_t byte, param;                 /* in the SysEx's order; the OS's number for a remote edit */
    int8_t lo, hi;
    uint8_t show;                        /* S_ */
} row_t;

static const char *const SOURCE[21] = {"OFF", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "VIBRATO", "RAMP 1", "RAMP 2",
    "KEYBOARD", "PORTA", "TRACKING", "GATE", "VELOCITY", "REL VEL", "PRESSURE", "PEDAL 1", "PEDAL 2", "BENDER",
    "MOD WHEEL", "LEVER 3"};
static const char *const DESTINATION[33] = {"OFF", "DCO1 FREQ", "DCO1 PW", "DCO1 SHAPE", "DCO2 FREQ", "DCO2 PW", "DCO2 SHAPE",
    "MIX", "VCF FM", "VCF FREQ", "VCF RES", "VCA 1", "VCA 2", "ENV1 DELAY", "ENV1 ATT", "ENV1 DECAY", "ENV1 REL", "ENV1 LEVEL",
    "ENV2 DELAY", "ENV2 ATT", "ENV2 DECAY", "ENV2 REL", "ENV2 LEVEL", "ENV3 DELAY", "ENV3 ATT", "ENV3 DECAY", "ENV3 REL",
    "ENV3 LEVEL", "LFO1 SPEED", "LFO1 LEVEL", "LFO2 SPEED", "LFO2 LEVEL", "PORTA TIME"};

static const char *word(int show, int v)         /* a setting's name, or 0: a number */
{
    static const char *const ONOFF[] = {"OFF", "ON"};
    static const char *const WAVE[] = {"OFF", "PULSE", "SAW", "PULSE+SAW", "NOISE", "PUL+NOISE", "SAW+NOISE", "ALL"};
    static const char *const LEVERS[] = {"OFF", "BENDER", "VIBRATO", "BOTH"};
    static const char *const KEYB[] = {"OFF", "PORTA", "KEYBOARD", "BOTH"};
    static const char *const SYNC[] = {"OFF", "SOFT", "MEDIUM", "HARD"};
    static const char *const KEYMODE[] = {"REASSIGN", "ROTATE", "UNISON", "ROB"};
    static const char *const LAG[] = {"SPEED", "TIME", "EXPO", "EXPO 2"};
    static const char *const TRIG[] = {"SINGLE", "MULTI", "EXT", "EXT GATED"};
    static const char *const ENVTRIG[] = {"SINGLE", "S RESET", "MULTI", "M RESET", "EXT", "E RESET", "EXT M", "EXT M RST"};
    static const char *const ENVMODE[] = {"NORMAL", "DADR", "FREE RUN", "DADR FREE"};
    static const char *const ENVLFO[] = {"OFF", "GATED", "LFO 1", "LFO GATED"};
    static const char *const LFOWAVE[] = {"TRIANGLE", "SAW UP", "SAW DOWN", "SQUARE", "RANDOM", "NOISE", "SAMPLED"};
    static const char *const LFOTRIG[] = {"FREE", "SINGLE", "MULTI", "EXT"};
    static const struct {
        const char *const *t;
        int n;
    } WORDS[] = {
        [S_ONOFF] = {ONOFF, 2}, [S_WAVE1] = {WAVE, 4}, [S_WAVE2] = {WAVE, 8}, [S_LEVERS] = {LEVERS, 4}, [S_KEYB] = {KEYB, 4},
        [S_SYNC] = {SYNC, 4}, [S_KEYMODE] = {KEYMODE, 4}, [S_LAG] = {LAG, 4}, [S_TRIG] = {TRIG, 4}, [S_ENVTRIG] = {ENVTRIG, 8},
        [S_ENVMODE] = {ENVMODE, 4}, [S_ENVLFO] = {ENVLFO, 4}, [S_LFOWAVE] = {LFOWAVE, 7}, [S_LFOTRIG] = {LFOTRIG, 4},
        [S_SOURCE] = {SOURCE, 21}};
    return show > S_SIGNED && v >= 0 && v < WORDS[show].n ? WORDS[show].t[v] : 0;
}

static const row_t DCO1[] = {
    {"FREQ", 9, 0, 0, 63, S_NUM}, {"SHAPE", 10, 5, 0, 63, S_NUM}, {"WIDTH", 11, 3, 0, 63, S_NUM}, {"WAVES", 13, 6, 0, 3, S_WAVE1},
    {"LFO1 PITCH", 86, 1, -63, 63, S_SIGNED}, {"LFO2 WIDTH", 87, 4, -63, 63, S_SIGNED}, {"SYNC", 25, 2, 0, 3, S_SYNC},
    {"LEVERS", 12, 7, 0, 3, S_LEVERS}, {"PORTAMENTO", 21, 8, 0, 1, S_ONOFF}, {"CLICK", 22, 9, 0, 1, S_ONOFF}};
static const row_t DCO2[] = {
    {"FREQ", 14, 10, 0, 63, S_NUM}, {"SHAPE", 15, 15, 0, 63, S_NUM}, {"WIDTH", 16, 13, 0, 63, S_NUM},
    {"DETUNE", 19, 12, -31, 31, S_SIGNED}, {"WAVES", 18, 16, 0, 7, S_WAVE2}, {"LFO1 PITCH", 88, 11, -63, 63, S_SIGNED},
    {"LFO2 WIDTH", 89, 14, -63, 63, S_SIGNED}, {"LEVERS", 17, 17, 0, 3, S_LEVERS}, {"KEYBOARD", 23, 18, 0, 3, S_KEYB},
    {"CLICK", 24, 19, 0, 1, S_ONOFF}};
static const row_t VCF[] = {
    {"FREQ", 26, 21, 0, 127, S_NUM}, {"RESONANCE", 27, 24, 0, 63, S_NUM}, {"ENV 1", 90, 22, -63, 63, S_SIGNED},
    {"FM", 30, 30, 0, 63, S_NUM}, {"PRESSURE", 91, 23, -63, 63, S_SIGNED}, {"KEYBOARD", 29, 26, 0, 3, S_KEYB},
    {"LEVERS", 28, 25, 0, 3, S_LEVERS}, {"FM BY ENV 3", 100, 31, -63, 63, S_SIGNED}, {"FM BY PRESS", 101, 32, -63, 63, S_SIGNED}};
static const row_t VOICE[] = {
    {"MIX", 20, 20, 0, 63, S_NUM}, {"VCA 1", 31, 27, 0, 63, S_NUM}, {"VCA1 VEL", 92, 28, -63, 63, S_SIGNED},
    {"VCA2 ENV 2", 93, 29, -63, 63, S_SIGNED}, {"KEY MODE", 8, 48, 0, 3, S_KEYMODE}, {"PORTAMENTO", 32, 44, 0, 63, S_NUM},
    {"PORTA VEL", 99, 45, -63, 63, S_SIGNED}, {"PORTA MODE", 33, 46, 0, 3, S_LAG}, {"LEGATO", 34, 47, 0, 1, S_ONOFF}};
static const row_t TRACK[] = {
    {"RAMP 1", 82, 40, 0, 63, S_NUM}, {"RAMP1 TRIG", 83, 41, 0, 3, S_TRIG}, {"RAMP 2", 84, 42, 0, 63, S_NUM},
    {"RAMP2 TRIG", 85, 43, 0, 3, S_TRIG}, {"TRACKING", 76, 33, 0, 20, S_SOURCE}, {"POINT 1", 77, 34, 0, 63, S_NUM},
    {"POINT 2", 78, 35, 0, 63, S_NUM}, {"POINT 3", 79, 36, 0, 63, S_NUM}, {"POINT 4", 80, 37, 0, 63, S_NUM},
    {"POINT 5", 81, 38, 0, 63, S_NUM}};
static const row_t ENV1[] = {
    {"ATTACK", 51, 51, 0, 63, S_NUM}, {"DECAY", 52, 52, 0, 63, S_NUM},
    {"SUSTAIN", 53, 53, 0, 63, S_NUM}, {"RELEASE", 54, 54, 0, 63, S_NUM}, {"DELAY", 50, 50, 0, 63, S_NUM},
    {"LEVEL", 55, 55, 0, 63, S_NUM}, {"VELOCITY", 94, 56, -63, 63, S_SIGNED}, {"TRIGGER", 49, 57, 0, 7, S_ENVTRIG},
    {"MODE", 57, 58, 0, 3, S_ENVMODE}, {"LFO TRIG", 56, 59, 0, 3, S_ENVLFO}};
static const row_t ENV2[] = {
    {"ATTACK", 60, 61, 0, 63, S_NUM}, {"DECAY", 61, 62, 0, 63, S_NUM},
    {"SUSTAIN", 62, 63, 0, 63, S_NUM}, {"RELEASE", 63, 64, 0, 63, S_NUM}, {"DELAY", 59, 60, 0, 63, S_NUM},
    {"LEVEL", 64, 65, 0, 63, S_NUM}, {"VELOCITY", 95, 66, -63, 63, S_SIGNED}, {"TRIGGER", 58, 67, 0, 7, S_ENVTRIG},
    {"MODE", 66, 68, 0, 3, S_ENVMODE}, {"LFO TRIG", 65, 69, 0, 3, S_ENVLFO}};
static const row_t ENV3[] = {
    {"ATTACK", 69, 71, 0, 63, S_NUM}, {"DECAY", 70, 72, 0, 63, S_NUM},
    {"SUSTAIN", 71, 73, 0, 63, S_NUM}, {"RELEASE", 72, 74, 0, 63, S_NUM}, {"DELAY", 68, 70, 0, 63, S_NUM},
    {"LEVEL", 73, 75, 0, 63, S_NUM}, {"VELOCITY", 96, 76, -63, 63, S_SIGNED}, {"TRIGGER", 67, 77, 0, 7, S_ENVTRIG},
    {"MODE", 75, 78, 0, 3, S_ENVMODE}, {"LFO TRIG", 74, 79, 0, 3, S_ENVLFO}};
static const row_t LFO1[] = {
    {"SPEED", 35, 80, 0, 63, S_NUM}, {"LEVEL", 41, 84, 0, 63, S_NUM},
    {"WAVE", 38, 82, 0, 6, S_LFOWAVE}, {"TRIGGER", 36, 86, 0, 3, S_LFOTRIG}, {"SPEED PRES", 102, 81, -63, 63, S_SIGNED},
    {"LEVEL RMP1", 97, 85, -63, 63, S_SIGNED}, {"RETRIGGER", 39, 83, 0, 31, S_NUM}, {"LAG", 37, 87, 0, 1, S_ONOFF},
    {"SAMPLES", 40, 88, 0, 20, S_SOURCE}};
static const row_t LFO2[] = {
    {"SPEED", 42, 90, 0, 63, S_NUM}, {"LEVEL", 48, 94, 0, 63, S_NUM},
    {"WAVE", 45, 92, 0, 6, S_LFOWAVE}, {"TRIGGER", 43, 96, 0, 3, S_LFOTRIG}, {"SPEED KEYB", 103, 91, -63, 63, S_SIGNED},
    {"LEVEL RMP2", 98, 95, -63, 63, S_SIGNED}, {"RETRIGGER", 46, 93, 0, 31, S_NUM}, {"LAG", 44, 97, 0, 1, S_ONOFF},
    {"SAMPLES", 47, 98, 0, 20, S_SOURCE}};

#define ROWS(t) {t, sizeof(t) / sizeof((t)[0])}
static const struct {
    const row_t *row;
    uint8_t n;
} GROUP[NPG] = {ROWS(DCO1), ROWS(DCO2), ROWS(VCF), ROWS(VOICE), ROWS(TRACK), ROWS(ENV1), ROWS(ENV2), ROWS(ENV3), ROWS(LFO1),
                ROWS(LFO2), {0, PATCH_MODS}};

static int limit(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void patch_select(patch_t *p, int delta)
{
    p->row[p->group] = (uint8_t)limit(p->row[p->group] + delta, 0, GROUP[p->group].n - 1);
}

static int matrix_turn(patch_t *p, int field, int delta)
{
    int at = PATCH_MATRIX + 3 * p->row[PG_MATRIX];
    int8_t *m = p->v + at;                       /* source, amount, destination */
    int8_t was[3] = {m[0], m[1], m[2]};
    if (field == 0)
        m[0] = (int8_t)limit(m[0] + delta, 0, 20);
    else if (!m[0])
        return -1;                               /* nothing connected: K1 first */
    else if (field == 1)
        m[1] = (int8_t)limit(m[1] + delta, -63, 63);
    else
        m[2] = (int8_t)limit(m[2] + delta, 1, 32);
    if (!m[0])
        m[1] = m[2] = 0;
    else if (!m[2])
        m[2] = 1;
    return was[0] != m[0] || was[1] != m[1] || was[2] != m[2] ? at : -1;
}

int patch_turn(patch_t *p, int knob, int delta)
{
    const row_t *r;
    int8_t v;
    if (p->group == PG_MATRIX)
        return knob > 2 ? -1 : matrix_turn(p, knob < 0 ? 1 : knob, delta);
    if (knob >= 0)
        p->row[p->group] = (uint8_t)knob;
    r = &GROUP[p->group].row[p->row[p->group]];
    v = (int8_t)limit(p->v[r->byte] + delta, r->lo, r->hi);
    if (v == p->v[r->byte])
        return -1;
    p->v[r->byte] = v;
    return r->byte;
}

static int param_of(int byte)                    /* the OS's number, or -1 */
{
    int g, i;
    for (g = 0; g < PG_MATRIX; g++)
        for (i = 0; i < GROUP[g].n; i++)
            if (GROUP[g].row[i].byte == byte)
                return GROUP[g].row[i].param;
    return -1;
}

int patch_message(const patch_t *p, int byte, uint8_t *m)
{
    int n = 0, param;
    m[n++] = 0xF0;
    m[n++] = 0x10;
    m[n++] = 0x06;
    if (byte >= PATCH_MATRIX) {
        int k = (byte - PATCH_MATRIX) / 3, at = PATCH_MATRIX + 3 * k;
        m[n++] = 0x0B;
        m[n++] = (uint8_t)k;
        m[n++] = (uint8_t)p->v[at];
        m[n++] = (uint8_t)(p->v[at + 1] & 0x7F);
        m[n++] = (uint8_t)p->v[at + 2];
    } else {
        if (byte == PATCH_ENV1_SUSTAIN)
            byte = PATCH_ENV1_DECAY;
        param = param_of(byte);
        if (param < 0)
            return 0;
        m[n++] = 0x06;
        m[n++] = (uint8_t)param;
        m[n++] = (uint8_t)(p->v[byte] & 0x7F);
    }
    m[n++] = 0xF7;
    return n;
}

/* the OS compiles a voice's modulations again for these (98 to 114 ms with six notes held, measured in the simulator);
 * the others take it 27 ms at most */
uint32_t patch_pace(int byte)
{
    static const uint8_t COMPILED[] = {12, 13, 17, 18, 21, 22, 23, 24, 28, 29, 31, 33, 34};
    uint32_t i;
    if (byte >= 86)                              /* the fixed modulations and the matrix, but VCA 2's amount */
        return byte == 93 ? 30u : 130u;
    for (i = 0; i < sizeof COMPILED; i++)
        if (COMPILED[i] == byte)
            return 130u;
    return 30u;
}

/* ------------------------------------------------------------------ in words --- */
static void copy(char *d, const char *s)
{
    int n = 0;
    while (s[n] && n < TEXT_MAX - 1) {
        d[n] = s[n];
        n++;
    }
    d[n] = 0;
}

static void number(char *d, int v, int sign)
{
    char r[4];
    int n = 0, k = 0, u = v < 0 ? -v : v;
    if (v < 0 || (sign && v > 0))
        d[k++] = v < 0 ? '-' : '+';
    do
        r[n++] = (char)('0' + u % 10);
    while ((u /= 10) != 0);
    while (n)
        d[k++] = r[--n];
    d[k] = 0;
}

static void row_text(const patch_t *p, const row_t *r, char *t)
{
    const char *w = word(r->show, p->v[r->byte]);
    if (w)
        copy(t, w);
    else
        number(t, p->v[r->byte], r->show == S_SIGNED);
}

void patch_value(const patch_t *p, char *name, char *value)
{
    int i = p->row[p->group];
    if (p->group == PG_MATRIX) {
        copy(name, "MOD ");
        number(name + 4, i + 1, 0);
        if (p->v[PATCH_MATRIX + 3 * i])
            number(value, p->v[PATCH_MATRIX + 3 * i + 1], 1);
        else
            copy(value, "OFF");
        return;
    }
    copy(name, GROUP[p->group].row[i].name);
    row_text(p, &GROUP[p->group].row[i], value);
}

const char *patch_title(const patch_t *p)
{
    static const char *const TITLE[NPG] = {"DCO 1", "DCO 2", "VCF", "VOICE", "RAMPS", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2",
                                           "MATRIX"};
    return TITLE[p->group];
}

/* ------------------------------------------------------------------ drawing --- */
#define ROW_H 22
#define CURVE_H 44

static void box(int y, int sel)
{
    gfx_rect(8, y, 224, ROW_H - 2, sel ? C_ROW_SEL : C_ROW);
    panel_led(13, y + 6, sel);
}

static void draw_row(const patch_t *p, int i, int y)
{
    const row_t *r = &GROUP[p->group].row[i];
    int sel = i == p->row[p->group];
    char t[TEXT_MAX];
    box(y, sel);
    if (i < 4) {
        t[0] = 'K';
        t[1] = (char)('1' + i);
        t[2] = 0;
        gfx_text(28, y + 7, t, C_BLUE, 1);
    }
    gfx_text(44, y + 7, r->name, sel ? C_TEXT : C_GREY, 1);
    row_text(p, r, t);
    gfx_text_right(226, y + 3, t, sel ? C_ORANGE : C_TEXT, 2);
}

static void draw_mod(const patch_t *p, int i, int y)
{
    const int8_t *m = p->v + PATCH_MATRIX + 3 * i;
    int sel = i == p->row[PG_MATRIX], on = m[0] != 0;
    char t[TEXT_MAX];
    box(y, sel);
    number(t, i + 1, 0);
    gfx_text(28, y + 7, t, C_BLUE, 1);
    gfx_text(44, y + 7, m[0] >= 0 && m[0] < 21 ? SOURCE[m[0]] : "?", on ? C_TEXT : C_DIM, 1);
    if (!on)
        return;
    number(t, m[1], 1);
    gfx_text_right(148, y + 3, t, sel ? C_ORANGE : C_TEXT, 2);
    gfx_text_right(226, y + 7, m[2] >= 0 && m[2] < 33 ? DESTINATION[m[2]] : "?", C_TEXT, 1);
}

/* the envelope's shape: delay, attack, decay, a held sustain, release, the times wider when they are short */
static void draw_curve(const patch_t *p, int y, int h)
{
    const row_t *r = GROUP[p->group].row;        /* attack, decay, sustain, release, delay, level */
    int a = p->v[r[0].byte], d = p->v[r[1].byte], s = p->v[r[2].byte], e = p->v[r[3].byte], l = p->v[r[4].byte];
    int total = a + d + e + l, top = y + 4 + (h - 10) * (63 - p->v[r[5].byte]) / 126, foot = y + h - 4;
    int hold = foot - (foot - top) * s / 63, x[6], k;
    uint16_t c = p->group == PG_ENV1 ? C_BLUE : C_ORANGE;
    if (total < 90)
        total = 90;
    gfx_rect(8, y, 224, h, RGB(8, 9, 10));
    x[0] = 14;
    x[1] = x[0] + l * 160 / total;
    x[2] = x[1] + 3 + a * 160 / total;
    x[3] = x[2] + 3 + d * 160 / total;
    x[4] = x[3] + 30;
    x[5] = x[4] + 3 + e * 160 / total;
    {
        const int py[6] = {foot, foot, top, hold, hold, foot};
        for (k = 0; k < 5; k++) {
            gfx_line(x[k], py[k], x[k + 1], py[k + 1], c);
            gfx_line(x[k], py[k] + 1, x[k + 1], py[k + 1] + 1, c);
        }
        for (k = 1; k < 6; k++)
            gfx_rect(x[k] - 2, py[k] - 1, 5, 5, C_TEXT);
    }
}

void patch_draw(const patch_t *p, int y, int h)
{
    int env = p->group >= PG_ENV1 && p->group <= PG_ENV3, n = GROUP[p->group].n, sel = p->row[p->group];
    int shown, first, i;
    if (env) {
        if (gfx_band_hits(y, CURVE_H))
            draw_curve(p, y, CURVE_H);
        y += CURVE_H + 2;
        h -= CURVE_H + 2;
    }
    shown = h / ROW_H;
    first = limit(sel - shown + 1, 0, n - shown);
    for (i = 0; i < shown && first + i < n; i++)
        if (gfx_band_hits(y + i * ROW_H, ROW_H))
            (p->group == PG_MATRIX ? draw_mod : draw_row)(p, first + i, y + i * ROW_H);
}
