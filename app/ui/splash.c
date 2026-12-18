/* Copyright (c) 2026 Conte Audio Lab */
/* The boot screen: the lettering's coverage (ui/logo_art.h, from the owner's drawing) and the diagram drawn from the
 * drawing's own coordinates, scaled to the 240 x 240 screen. */
#include "splash.h"

#include "gfx.h"
#include "logo_art.h"

#define C_BG RGB(13, 14, 16)
#define C_WHITE RGB(246, 248, 252)
#define C_BLUE RGB(28, 118, 204)
#define C_LINE RGB(104, 130, 150)        /* the diagram's */
#define C_DIM RGB(122, 146, 164)
#define C_TRACK RGB(30, 50, 70)
#define C_ORANGE RGB(255, 92, 36)

#define MARGIN 8
#define MAKER_Y 22
#define MODEL_Y 58

static int level(const uint8_t *art, int w, int x, int y)   /* 0 .. 15 */
{
    uint8_t b = art[y * ((w + 1) / 2) + x / 2];
    return x & 1 ? b >> 4 : b & 15;
}

static void lettering(int x0, int y0, int w, int h, const uint8_t *white, const uint8_t *blue)
{
    int x, y;
    for (y = 0; y < h; y++) {
        if (!gfx_band_hits(y0 + y, 1))
            continue;
        for (x = 0; x < w; x++) {
            uint16_t c = C_BG;
            int a = blue ? level(blue, w, x, y) : 0, b = level(white, w, x, y);
            if (!a && !b)
                continue;
            c = gfx_mix(c, C_BLUE, a * 256 / 15);
            gfx_pixel(x0 + x, y0 + y, gfx_mix(c, C_WHITE, b * 256 / 15));
        }
    }
}

/* the double rule under the lettering, each line broken by two dots */
static void rules(int y)
{
    gfx_rect(MARGIN, y, 200, 2, C_BLUE);
    gfx_rect(211, y, 2, 2, C_BLUE);
    gfx_rect(215, y, 2, 2, C_BLUE);
    gfx_rect(220, y, 12, 2, C_BLUE);
    gfx_rect(MARGIN, y + 4, 14, 2, C_BLUE);
    gfx_rect(25, y + 4, 2, 2, C_BLUE);
    gfx_rect(29, y + 4, 2, 2, C_BLUE);
    gfx_rect(34, y + 4, 198, 2, C_BLUE);
}

/* ------------------------------------------------------------------ the diagram --- */
#define COL1 81                          /* the grid's columns and rows */
#define COL2 120
#define COL3 159
#define ROW1 143
#define ROW2 170

static void dots(int x0, int y0, int x1, int y1, int dx, int dy)
{
    for (; (dx >= 0 ? x0 <= x1 : x0 >= x1) && (dy >= 0 ? y0 <= y1 : y0 >= y1); x0 += dx, y0 += dy)
        gfx_pixel(x0, y0, C_LINE);
}

static void node(int x, int y, int half, uint16_t c) { gfx_rect(x - half, y - half, 2 * half + 1, 2 * half + 1, c); }

static void diagram(void)
{
    static const int16_t COL[3] = {COL1, COL2, COL3};
    int i;
    for (i = 0; i < 3; i++) {
        dots(COL[i], 106, COL[i], 112, 0, 3);              /* over the text, between it and the grid, under it */
        gfx_line(COL[i], 130, COL[i], ROW1 - 4, C_LINE);
        gfx_line(COL[i], ROW1 + 4, COL[i], ROW2 - 4, C_LINE);
        dots(COL[i], ROW2 + 4, COL[i], 192, 0, 3);
    }
    dots(45, ROW1, 73, ROW1, 3, 0);                        /* the first row */
    gfx_line(COL1 - 5, ROW1, COL1 + 5, ROW1, C_LINE);
    gfx_line(COL1, ROW1 - 5, COL1, ROW1 + 5, C_LINE);
    dots(COL1 + 9, ROW1, COL2 - 4, ROW1, 3, 0);
    gfx_line(COL2 + 4, ROW1, COL3 - 4, ROW1, C_LINE);
    gfx_line(COL3 + 4, ROW1, COL3 + 14, ROW1, C_LINE);
    dots(COL3 + 17, ROW1, COL3 + 37, ROW1, 3, 0);
    gfx_rect(183, ROW1 - 4, 9, 9, C_BG);
    gfx_frame(183, ROW1 - 4, 9, 9, C_LINE);
    dots(45, ROW2, 66, ROW2, 3, 0);                        /* the second row */
    gfx_line(52, ROW2 - 4, 56, ROW2, C_LINE);
    gfx_line(56, ROW2, 52, ROW2 + 4, C_LINE);
    gfx_line(68, ROW2, COL1 - 4, ROW2, C_LINE);
    gfx_line(COL1 + 4, ROW2, COL2 - 4, ROW2, C_LINE);
    gfx_line(COL2 + 4, ROW2, COL3 - 4, ROW2, C_LINE);
    gfx_line(COL3 + 4, ROW2, COL3 + 14, ROW2, C_LINE);
    dots(COL3 + 17, ROW2, COL3 + 37, ROW2, 3, 0);
    gfx_line(183, ROW2 + 4, 191, ROW2 - 4, C_LINE);
    gfx_line(COL3 - 4, ROW2 - 4, COL3 + 4, ROW2 + 4, C_LINE);
    gfx_line(COL3 - 4, ROW2 + 4, COL3 + 4, ROW2 - 4, C_LINE);
    dots(COL2 - 4, ROW1 + 4, COL2 - 16, ROW1 + 16, -3, 3); /* the diagonals */
    dots(COL3 - 4, ROW1 + 4, COL3 - 12, ROW1 + 12, -3, 3);
    dots(COL3 + 4, ROW1 - 4, COL3 + 10, ROW1 - 10, 3, -3);
    node(COL3 - 14, ROW1 + 15, 1, C_LINE);
    gfx_line(COL1 - 3, ROW2 + 3, COL1 - 13, ROW2 + 13, C_LINE);
    gfx_line(COL1 + 3, ROW2 + 3, COL1 + 14, ROW2 + 14, C_LINE);
    gfx_line(COL1 + 14, ROW2 + 14, COL1 + 25, ROW2 + 14, C_LINE);
    dots(COL1 + 27, ROW2 + 12, COL2 - 3, ROW2 + 3, 3, -3);
    node(COL2, 106, 2, C_LINE);
    node(COL2, ROW2 + 18, 2, C_LINE);
    node(COL2, ROW1, 2, C_WHITE);                          /* the connections made */
    node(COL3, ROW1, 2, C_WHITE);
    node(COL1, ROW2, 2, C_WHITE);
    node(COL2, ROW2, 2, C_WHITE);
    gfx_text_center(GFX_W / 2, 117, "FM-1 SYNTHESIZER FIRMWARE", C_WHITE, 1);
}

/* ------------------------------------------------------------------ the state --- */
#define BAR_X 116
#define BAR_W 58

static void boot(int state, int progress, const char *version)
{
    static const char *const LINE[] = {"SYSTEM INITIALIZATION...", "SYSTEM INITIALIZATION... READY", "LOADING YOUR ROM..."};
    static const char *const WORD[] = {"BOOT", "BOOT OK", "ROM"};
    int w = state == SPLASH_READY ? BAR_W : state == SPLASH_BOOTING || state == SPLASH_LOADING ? progress * BAR_W / 256 : 0;
    gfx_text_center(GFX_W / 2, SPLASH_STATE_Y + 2, "6-VOICE / MATRIX MODULATION", C_WHITE, 1);
    gfx_text_center(GFX_W / 2, SPLASH_STATE_Y + 14, LINE[state], C_WHITE, 1);
    gfx_text(MARGIN, 228, "FIRMWARE V", C_WHITE, 1);
    gfx_text(MARGIN + gfx_text_w("FIRMWARE V", 1), 228, version, C_WHITE, 1);
    gfx_rect(BAR_X, 227, BAR_W, 9, C_TRACK);
    gfx_rect(BAR_X, 227, w, 9, gfx_mix(C_TRACK, C_BLUE, 110));
    gfx_rect(BAR_X + (w > 3 ? w - 3 : 0), 227, 3, 9, C_ORANGE);
    gfx_text_right(GFX_W - MARGIN, 228, WORD[state], C_WHITE, 1);
}

void splash_draw(uint16_t *px, int y0, int h, int state, int progress, const char *version)
{
    gfx_band(px, y0, h);
    gfx_rect(0, y0, GFX_W, h, C_BG);
    gfx_rect(MARGIN, 8, GFX_W - 2 * MARGIN, 7, C_BLUE);
    lettering((GFX_W - MAKER_W) / 2, MAKER_Y, MAKER_W, MAKER_H, MAKER_WHITE, 0);
    lettering((GFX_W - MODEL_W) / 2, MODEL_Y, MODEL_W, MODEL_H, MODEL_WHITE, MODEL_BLUE);
    rules(95);
    diagram();
    boot(state, progress, version);
}
