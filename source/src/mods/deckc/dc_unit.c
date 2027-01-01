/* dc_unit.c -- ExtendRR, deck 3: the unit in outline (dc_unit.h). Our own drawing, after where the controls are. Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include "dc_unit.h"
#include "dc_face.h"

enum kind { K_BOX, K_KEY, K_ROUND, K_TURN, K_DISC, K_UP, K_LYING };          /* a plain area, a button, a round one, a knob, the wheel, a fader, one that lies */
struct thing { uint8_t part, kind, id; int16_t x, y, w, h; const char *name; };          /* in a field of 360 x 300, one for each part */
static const struct thing T[] = {
    { UNIT_DECK, K_KEY, 0, 14, 12, 34, 16, "" }, { UNIT_DECK, K_KEY, 0, 54, 12, 34, 16, "" }, { UNIT_DECK, K_KEY, 0, 110, 12, 34, 16, "" }, { UNIT_DECK, K_KEY, 0, 150, 12, 34, 16, "" },
    { UNIT_DECK, K_KEY, 0, 206, 12, 34, 16, "" }, { UNIT_DECK, K_KEY, 0, 246, 12, 34, 16, "" }, { UNIT_DECK, K_DISC, UC_JOG, 54, 38, 190, 190, "JOG WHEEL" },
    { UNIT_DECK, K_KEY, UC_SHIFT, 10, 168, 36, 16, "SHIFT" }, { UNIT_DECK, K_ROUND, UC_CUE, 10, 194, 42, 42, "CUE" }, { UNIT_DECK, K_ROUND, UC_PLAY, 10, 246, 42, 42, "PLAY" },
    { UNIT_DECK, K_KEY, 0, 74, 250, 42, 36, "" }, { UNIT_DECK, K_KEY, 0, 122, 250, 42, 36, "" }, { UNIT_DECK, K_KEY, 0, 170, 250, 42, 36, "" }, { UNIT_DECK, K_KEY, 0, 218, 250, 42, 36, "" },
    { UNIT_DECK, K_KEY, UC_VINYL, 300, 12, 46, 16, "VINYL" }, { UNIT_DECK, K_KEY, UC_SYNC, 300, 40, 46, 16, "SYNC" }, { UNIT_DECK, K_KEY, 0, 300, 68, 46, 16, "" }, { UNIT_DECK, K_UP, 0, 310, 100, 26, 186, "" },
    { UNIT_SCREEN, K_BOX, 0, 14, 40, 250, 156, "" }, { UNIT_SCREEN, K_KEY, 0, 30, 12, 46, 16, "" }, { UNIT_SCREEN, K_KEY, 0, 86, 12, 46, 16, "" }, { UNIT_SCREEN, K_KEY, 0, 142, 12, 46, 16, "" }, { UNIT_SCREEN, K_KEY, 0, 198, 12, 46, 16, "" },
    { UNIT_SCREEN, K_KEY, 0, 282, 44, 30, 16, "" }, { UNIT_SCREEN, K_KEY, 0, 320, 44, 30, 16, "" }, { UNIT_SCREEN, K_KEY, UC_DECK12, 282, 12, 68, 16, "DECK 1/2" }, { UNIT_SCREEN, K_TURN, UC_KNOB, 284, 78, 64, 64, "KNOB" },
    { UNIT_SCREEN, K_KEY, UC_LOAD1, 278, 170, 34, 18, "LOAD 1" }, { UNIT_SCREEN, K_KEY, UC_LOAD2, 318, 170, 34, 18, "LOAD 2" },
    { UNIT_MIXER, K_TURN, 0, 114, 8, 28, 28, "" }, { UNIT_MIXER, K_TURN, 0, 218, 8, 28, 28, "" }, { UNIT_MIXER, K_TURN, 0, 114, 44, 28, 28, "" }, { UNIT_MIXER, K_TURN, 0, 218, 44, 28, 28, "" },
    { UNIT_MIXER, K_TURN, UC_LOW1, 114, 80, 28, 28, "LOW 1" }, { UNIT_MIXER, K_TURN, 0, 218, 80, 28, 28, "" }, { UNIT_MIXER, K_UP, UC_FADER1, 115, 122, 26, 104, "FADER 1" }, { UNIT_MIXER, K_UP, 0, 219, 122, 26, 104, "" },
    { UNIT_MIXER, K_LYING, UC_XFADER, 110, 246, 140, 28, "CROSSFADER" }, { UNIT_MIXER, K_KEY, 0, 24, 60, 30, 20, "" }, { UNIT_MIXER, K_KEY, 0, 60, 60, 30, 20, "" }, { UNIT_MIXER, K_KEY, 0, 24, 90, 30, 20, "" }, { UNIT_MIXER, K_KEY, 0, 60, 90, 30, 20, "" },
    { UNIT_MIXER, K_TURN, 0, 292, 24, 34, 34, "" }, { UNIT_MIXER, K_TURN, 0, 292, 78, 34, 34, "" }, { UNIT_MIXER, K_TURN, 0, 292, 132, 34, 34, "" }, { UNIT_MIXER, K_ROUND, 0, 290, 190, 38, 38, "" },
    /* the order as Studio has it from the manual: MIC switch, level, HI, LOW; headphones; curve */
    { UNIT_FRONT, K_KEY, 0, 14, 119, 30, 18, "" }, { UNIT_FRONT, K_TURN, 0, 56, 111, 34, 34, "" }, { UNIT_FRONT, K_TURN, UC_MICHI, 98, 111, 34, 34, "MIC EQ HI" }, { UNIT_FRONT, K_TURN, UC_MICLOW, 140, 111, 34, 34, "MIC EQ LOW" },
    { UNIT_FRONT, K_TURN, UC_MIXING, 208, 111, 34, 34, "MIXING" }, { UNIT_FRONT, K_TURN, UC_PHLEVEL, 250, 111, 34, 34, "LEVEL" }, { UNIT_FRONT, K_KEY, UC_CURVE, 302, 119, 44, 18, "CURVE" },
};
/* soft edged: filled up to r0 with in, a line to r1 */
static void disc(struct cv *v, int cx, int cy, double r, double t, uint16_t line, uint16_t in, uint16_t out)
{
    int n = (int)r + 2;
    for (int y = -n; y <= n; y++) for (int x = -n; x <= n; x++) {
        double q = sqrt((double)(x * x + y * y)), a = r + .5 - q, b = q - (r - t) + .5;
        if (a > 0) cv_rect(v, cx + x, cy + y, 1, 1, a < 1 ? cv_mix(out, line, (unsigned)(a * 256)) : b >= 1 ? line : b <= 0 ? in : cv_mix(in, line, (unsigned)(b * 256)));
    }
}
void unit_draw(struct cv *v, int x, int y, int w, int h, int part, int right, int a, int b)
{
    int s = w * 256 / 360 < h * 256 / 300 ? w * 256 / 360 : h * 256 / 300; const uint16_t ground = CDJV_RGB(16, 18, 22), at_rest = CDJV_RGB(34, 38, 46);
    #define S(n) ((n) * s / 256)
    x += (w - S(360)) / 2; y += (h - S(300)) / 2; /* both decks have their controls in the same places */
    int fy = part == UNIT_FRONT ? S(84) : 0, fh = part == UNIT_FRONT ? S(100) : part == UNIT_SCREEN ? S(214) : S(300);
    cv_rect(v, x, y + fy, S(360), fh, ground); cv_frame(v, x, y + fy, S(360), fh, F_LINE);
    if (part == UNIT_FRONT) cv_text(v, x, y + fy - 24, "Front edge of the player", T_S, F_FRAME);
    for (unsigned j = 0; j < 2 * (sizeof T / sizeof *T); j++) {              /* all of them, then the names: those stand over the rest */
        const struct thing *t = &T[j % (sizeof T / sizeof *T)]; int names = j >= sizeof T / sizeof *T; if (t->part != part) continue;
        int on = t->id && (t->id == a || t->id == b), tx = x + S(t->x), ty = y + S(t->y), tw = S(t->w), th = S(t->h), cx = tx + tw / 2, cy = ty + th / 2;
        uint16_t line = on ? T_TEXT : F_LINE, in = on ? T_TEXT : at_rest;
        if (names) goto name;
        if (t->kind == K_BOX) { cv_rect(v, tx, ty, tw, th, T_BG); cv_frame(v, tx, ty, tw, th, line); }
        if (t->kind == K_KEY) { cv_rect(v, tx, ty, tw, th, in); cv_frame(v, tx, ty, tw, th, line); }
        if (t->kind == K_ROUND) { disc(v, cx, cy, tw / 2.0, 2, line, in, ground); if (t->id == UC_PLAY) { uint16_t c = on ? T_INK : F_FRAME; for (int k = 0; k < 11; k++) cv_rect(v, cx - 9 + k, cy - 6 + k / 2, 1, 13 - 2 * (k / 2), c); cv_rect(v, cx + 4, cy - 6, 2, 13, c); cv_rect(v, cx + 8, cy - 6, 2, 13, c); } }
        if (t->kind == K_DISC) { disc(v, cx, cy, tw / 2.0, 2, line, at_rest, ground); disc(v, cx, cy, tw * .36, 2, on ? T_TEXT : F_LINE, ground, at_rest); }
        if (t->kind == K_TURN) { disc(v, cx, cy, tw / 2.0, 2, line, in, ground); cv_rect(v, cx - 1, ty + 3, 3, th / 2 - 4, on ? T_INK : F_FRAME); }
        if (t->kind == K_UP) { cv_rect(v, cx - 2, ty, 4, th, T_BG); cv_frame(v, cx - 3, ty, 6, th, F_LINE); cv_rect(v, tx, cy - 6, tw, 12, in); cv_frame(v, tx, cy - 6, tw, 12, line); }
        if (t->kind == K_LYING) { cv_rect(v, tx, cy - 2, tw, 4, T_BG); cv_frame(v, tx, cy - 3, tw, 6, line); int cap = right ? tx + tw - 20 : tx + 6, from = right ? tx + tw - 28 - tw / 2 : tx + 28;
            cv_rect(v, cap, ty, 14, th, in); cv_frame(v, cap, ty, 14, th, line);
            if (on) { cv_rect(v, from, cy - 14, tw / 2, 2, T_TEXT); face_arrow(v, right ? from - 7 : from + tw / 2 + 7, cy - 13, right ? 3 : 1, 7, T_TEXT); } }
        continue;
    name:
        if (!on) continue;
        /* its name, in white on black, beside it where there is room */
        int l = cv_text_w(t->name, T_S) + 12, nx = t->kind == K_LYING ? cx - l / 2 : tx + tw + 8, ny = t->kind == K_LYING ? ty + th + 4 : cy - 10;
        if (nx + l > x + S(360) - 2) nx = tx - l - 8;
        if (part == UNIT_FRONT || part == UNIT_SCREEN) { nx = cx - l / 2; if (nx + l > x + S(360) - 2) nx = x + S(360) - 2 - l; ny = part == UNIT_FRONT ? ty - 26 : ty + th + 5; }
        if (part == UNIT_FRONT && t->id == b) ny = ty + th + 5;              /* two beside each other: one name above, one below */
        if (t->kind == K_DISC) nx = cx - l / 2;
        cv_rect(v, nx, ny, l, 20, T_BG); cv_frame(v, nx, ny, l, 20, T_TEXT); cv_text_mid(v, nx, ny, l, 20, t->name, T_S, T_TEXT);
    }
    #undef S
}
