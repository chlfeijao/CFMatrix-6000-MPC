/* Copyright (c) 2026 Conte Audio Lab */
/* The main screen (ui/panel.h). Curves are drawn with their edges' coverage from squared distances: no square root. */
#include "panel.h"

#include "gfx.h"

#define C_BG PANEL_C_BG
#define C_PANEL RGB(34, 35, 36)
#define C_EDGE RGB(74, 76, 78)
#define C_WHITE RGB(244, 246, 248)
#define C_LABEL RGB(196, 198, 202)
#define C_BLUE RGB(0, 112, 208)
#define C_BLUE_TEXT RGB(206, 226, 246)
#define C_GREEN RGB(72, 255, 104)
#define C_GREEN_OFF RGB(6, 28, 10)
#define C_GLASS RGB(4, 16, 6)
#define C_GLASS_EDGE RGB(24, 92, 36)
#define C_RED RGB(255, 44, 36)
#define C_RED_OFF RGB(66, 16, 16)
#define C_CAP RGB(66, 67, 70)
#define C_CAP_TOP RGB(84, 86, 90)
#define C_RING RGB(10, 10, 11)
#define C_TICK RGB(150, 152, 156)
#define C_ORANGE RGB(255, 122, 0)

void panel_section(int x, int y, int w, int h)
{
    gfx_rect(x, y, w, h, C_PANEL);
    gfx_frame(x, y, w, h, C_EDGE);
    gfx_pixel(x, y, C_BG);
    gfx_pixel(x + w - 1, y, C_BG);
    gfx_pixel(x, y + h - 1, C_BG);
    gfx_pixel(x + w - 1, y + h - 1, C_BG);
}

static void heading(int y, const char *title, const char *bar, int right)
{
    int x = 12 + gfx_text_w(title, 2) + 4;
    gfx_text(12, y, title, C_WHITE, 2);
    gfx_rect(x, y, right - x, 14, C_BLUE);
    gfx_text(x + 5, y + 4, bar, C_BLUE_TEXT, 1);
}

/* ------------------------------------------------------------------ the display --- */
/* fourteen segments: a top, b and c right, d bottom, e and f left, g and h the middle's halves, i the upper left
 * diagonal, j the upper stem, k the upper right one, l the lower left, m the lower stem, n the lower right */
enum { A = 1, B = 2, C = 4, D = 8, E = 16, F = 32, G = 64, H = 128, I = 256, J = 512, K = 1024, L = 2048, M = 4096,
       N = 8192 };
static const uint16_t DIGIT[10] = {A | B | C | D | E | F, B | C, A | B | D | E | G | H, A | B | C | D | H,
                                   B | C | F | G | H, A | C | D | F | G | H, A | C | D | E | F | G | H, A | B | C,
                                   A | B | C | D | E | F | G | H, A | B | C | D | F | G | H};
static const uint16_t LETTER[26] = {
    A | B | C | E | F | G | H, A | B | C | D | H | J | M, A | D | E | F, A | B | C | D | J | M,
    A | D | E | F | G | H, A | E | F | G, A | C | D | E | F | H, B | C | E | F | G | H, A | D | J | M,
    B | C | D | E, E | F | G | K | N, D | E | F, B | C | E | F | I | K, B | C | E | F | I | N,
    A | B | C | D | E | F, A | B | E | F | G | H, A | B | C | D | E | F | N, A | B | E | F | G | H | N,
    A | C | D | F | G | H, A | J | M, B | C | D | E | F, E | F | K | L, B | C | E | F | L | N, I | K | L | N,
    I | K | M, A | D | K | L};

static uint16_t segments(char c)
{
    if (c >= '0' && c <= '9')
        return DIGIT[c - '0'];
    if (c >= 'A' && c <= 'Z')
        return LETTER[c - 'A'];
    switch (c) {                         /* what the factory patches' names have */
    case '-': return G | H;
    case '#': return B | C | D | G | H | J | M;
    case '+': return G | H | J | M;
    case '*': return G | H | I | J | K | L | M | N;
    case '/': return K | L;
    case '(': return K | N;
    case ')': return I | L;
    case '[': return A | D | E | F;
    case '^': return L | N;
    case '_': return D;
    case '=': return D | G | H;
    case '?': return A | B | H | M;
    case '!': return J;                  /* and its point (character) */
    case '\'': return J;
    case '"': return F | J;
    case '$': return A | C | D | F | G | H | J | M;
    case '%': return C | F | K | L;
    default: return 0;
    }
}

#define CH_W 12                          /* a character: its width, its pitch and its height */
#define CH_PITCH 16
#define CH_H 25

static void thick(int x0, int y0, int x1, int y1, uint16_t c)
{
    gfx_line(x0, y0, x1, y1, c);
    gfx_line(x0 + 1, y0, x1 + 1, y1, c);
}

static void character(int x, int y, char ch)
{
    const int w = CH_W, mx = x + w / 2 - 1, my = y + CH_H / 2, by = y + CH_H - 2;
    uint16_t s = segments(ch);
    int pass;
    for (pass = 0; pass < 2; pass++) {   /* the unlit segments first: a lit one is never cut by them */
        uint16_t c = pass ? C_GREEN : C_GREEN_OFF, on = pass ? s : (uint16_t)~s;
        if (on & A) gfx_rect(x + 1, y, w - 2, 2, c);
        if (on & B) gfx_rect(x + w - 2, y + 1, 2, my - y - 1, c);
        if (on & C) gfx_rect(x + w - 2, my + 2, 2, by - my - 1, c);
        if (on & D) gfx_rect(x + 1, by, w - 2, 2, c);
        if (on & E) gfx_rect(x, my + 2, 2, by - my - 1, c);
        if (on & F) gfx_rect(x, y + 1, 2, my - y - 1, c);
        if (on & G) gfx_rect(x + 1, my, w / 2 - 1, 2, c);
        if (on & H) gfx_rect(mx + 1, my, w / 2 - 1, 2, c);
        if (on & I) thick(x + 2, y + 2, mx - 1, my - 1, c);
        if (on & J) gfx_rect(mx, y + 2, 2, my - y - 2, c);
        if (on & K) thick(x + w - 4, y + 2, mx + 1, my - 1, c);
        if (on & L) thick(x + 2, by - 1, mx - 1, my + 2, c);
        if (on & M) gfx_rect(mx, my + 2, 2, by - my - 2, c);
        if (on & N) thick(x + w - 4, by - 1, mx + 1, my + 2, c);
    }
    if (ch == '!')
        gfx_rect(mx, by - 1, 2, 3, C_GREEN);
    if (ch == ':') {
        gfx_rect(mx, y + 7, 2, 3, C_GREEN);
        gfx_rect(mx, by - 8, 2, 3, C_GREEN);
    }
}

void panel_head(const char *title, const char *bar, const char *text)
{
    int i, x = (GFX_W - (PANEL_DISPLAY_LEN * CH_PITCH - (CH_PITCH - CH_W))) / 2;
    const char *s = text;
    panel_section(4, 4, 232, 88);
    heading(13, title, bar, 228);
    gfx_rect(12, 38, 216, 44, C_GLASS);
    gfx_frame(12, 38, 216, 44, C_GLASS_EDGE);
    gfx_frame(11, 37, 218, 46, C_RING);
    for (i = 0; i < PANEL_DISPLAY_LEN; i++) {
        character(x, 47, *s ? *s : ' ');
        if (*s)
            s++;
        if (*s == '.') {                 /* a point belongs to the character before it */
            gfx_rect(x + CH_W + 1, 47 + CH_H - 2, 2, 2, C_GREEN);
            s++;
        }
        x += CH_PITCH;
    }
}

/* ------------------------------------------------------------------ the knobs --- */
static float sine(float deg)             /* Bhaskara's, within 0.2 %: a pointer's angle */
{
    float s = 1.0f, t;
    while (deg < 0.0f)
        deg += 360.0f;
    while (deg >= 360.0f)
        deg -= 360.0f;
    if (deg >= 180.0f) {
        deg -= 180.0f;
        s = -1.0f;
    }
    t = deg * (180.0f - deg);
    return s * 4.0f * t / (40500.0f - t);
}

static int cover(float over, float scale) /* 0 .. 256: over is a squared distance still inside, scale its slope */
{
    float a = over / scale + 0.5f;
    return a <= 0.0f ? 0 : a >= 1.0f ? 256 : (int)(a * 256.0f);
}

static uint16_t blend_disc(uint16_t under, float d2, float r, uint16_t c)
{
    return gfx_mix(under, c, cover(r * r - d2, 2.0f * r));
}

static float bar_d2(float x, float y, float ux, float uy, float from, float to)   /* to a spoke from the centre */
{
    float t = x * ux + y * uy, dx, dy;
    t = t < from ? from : t > to ? to : t;
    dx = x - t * ux;
    dy = y - t * uy;
    return dx * dx + dy * dy;
}

#define KNOB_R 17.0f
#define KNOB_BOX 26
#define TICKS 11
#define SWEEP 270.0f

static void knob(int cx, int cy, int value, int lo, int hi)
{
    float tx[TICKS], ty[TICKS], deg = -0.5f * SWEEP + SWEEP * (float)(value - lo) / (float)(hi - lo);
    float px = sine(deg), py = -sine(deg + 90.0f);
    int x, y, i;
    if (!gfx_band_hits(cy - KNOB_BOX, 2 * KNOB_BOX + 1))
        return;
    for (i = 0; i < TICKS; i++) {
        float t = -0.5f * SWEEP + SWEEP * (float)i / (float)(TICKS - 1);
        tx[i] = sine(t);
        ty[i] = -sine(t + 90.0f);
    }
    for (y = -KNOB_BOX; y <= KNOB_BOX; y++) {
        if (!gfx_band_hits(cy + y, 1))
            continue;
        for (x = -KNOB_BOX; x <= KNOB_BOX; x++) {
            float fx = (float)x, fy = (float)y, d2 = fx * fx + fy * fy;
            uint16_t c = C_PANEL;
            if (d2 > (KNOB_BOX + 1.0f) * (KNOB_BOX + 1.0f))
                continue;
            if (d2 > (KNOB_R + 2.0f) * (KNOB_R + 2.0f)) {
                for (i = 0; i < TICKS; i++)
                    if (fx * tx[i] + fy * ty[i] > 0.0f)
                        c = gfx_mix(c, C_TICK, cover(0.45f - bar_d2(fx, fy, tx[i], ty[i], 21.0f, 25.0f), 1.3f));
            } else {
                c = blend_disc(c, d2, KNOB_R, C_RING);
                c = blend_disc(c, d2, KNOB_R - 2.0f, C_CAP);
                c = blend_disc(c, d2, KNOB_R - 5.0f, gfx_mix(C_CAP_TOP, C_CAP, (y + 12) * 10));
                c = gfx_mix(c, C_WHITE, cover(1.5f - bar_d2(fx, fy, px, py, 6.0f, 14.0f), 2.4f));
            }
            if (c != C_PANEL)
                gfx_pixel(cx + x, cy + y, c);
        }
    }
}

static void number(int v, char *t)
{
    char r[8];
    int n = 0, u = v < 0 ? -v : v;
    do
        r[n++] = (char)('0' + u % 10);
    while ((u /= 10) && n < 6);
    if (v < 0)
        *t++ = '-';
    while (n)
        *t++ = r[--n];
    *t = 0;
}

static void knobs(const mainscr_t *p)
{
    int i;
    char t[10];
    panel_section(4, PANEL_KNOBS_Y, 232, PANEL_FOOT_Y - PANEL_KNOBS_Y - 4);
    for (i = 0; i < 4; i++) {
        int cx = 33 + i * 58;
        number(p->knob[i].value, t);
        gfx_text_center(cx, PANEL_KNOBS_Y + 10, p->knob[i].name, p->turned == i ? C_WHITE : C_LABEL, 1);
        knob(cx, PANEL_KNOBS_Y + 50, p->knob[i].value, p->knob[i].lo, p->knob[i].hi);
        gfx_text_center(cx, PANEL_KNOBS_Y + 82, t, p->turned == i ? C_ORANGE : C_WHITE, 2);
    }
}

static void foot(const mainscr_t *p)
{
    char t[10];
    int i;
    panel_section(4, PANEL_FOOT_Y, 232, GFX_H - PANEL_FOOT_Y - 4);
    for (i = 0; i < 6; i++) {
        gfx_rect(12 + i * 13, PANEL_FOOT_Y + 8, 10, 12, C_RING);
        panel_led(13 + i * 13, PANEL_FOOT_Y + 10, p->voices >> i & 1);
    }
    number(p->octave < 0 ? -p->octave : p->octave, t + 1);
    t[0] = p->octave < 0 ? '-' : '+';
    gfx_text(98, PANEL_FOOT_Y + 11, "OCT", C_LABEL, 1);
    gfx_text(119, PANEL_FOOT_Y + 11, t, C_WHITE, 1);
    number(p->load, t);
    for (i = 0; t[i]; i++)
        ;
    t[i] = '%';
    t[i + 1] = 0;
    gfx_text(142, PANEL_FOOT_Y + 11, "CPU", C_LABEL, 1);
    gfx_text(163, PANEL_FOOT_Y + 11, t, C_WHITE, 1);
    if (p->ble)                              /* (only with something connected) */
        gfx_text_right(228, PANEL_FOOT_Y + 11, "BLE", C_BLUE, 1);
}

void panel_led(int x, int y, int on) { gfx_rect(x, y, 8, 8, on ? C_RED : C_RED_OFF); }

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

int panel_changed(const mainscr_t *a, const mainscr_t *b)
{
    int i, parts = 0;
    if (!same(a->display, b->display) || a->title != b->title || a->bar != b->bar)
        parts |= PANEL_HEAD;
    for (i = 0; i < 4; i++)
        if (a->knob[i].value != b->knob[i].value || a->knob[i].name != b->knob[i].name)
            parts |= PANEL_KNOBS;
    if (a->turned != b->turned)
        parts |= PANEL_KNOBS;
    if (a->voices != b->voices || a->octave != b->octave || a->load != b->load || a->ble != b->ble)
        parts |= PANEL_FOOT;
    return parts;
}

void panel_draw(uint16_t *px, int y0, int h, const mainscr_t *p)
{
    gfx_band(px, y0, h);
    gfx_rect(0, y0, GFX_W, h, C_BG);
    if (gfx_band_hits(0, PANEL_KNOBS_Y))
        panel_head(p->title, p->bar, p->display);
    if (gfx_band_hits(PANEL_KNOBS_Y, PANEL_FOOT_Y - PANEL_KNOBS_Y))
        knobs(p);
    if (gfx_band_hits(PANEL_FOOT_Y, GFX_H - PANEL_FOOT_Y))
        foot(p);
}
