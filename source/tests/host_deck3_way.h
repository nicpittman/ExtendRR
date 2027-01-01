/* host_deck3_way.h -- part of host_deck3_test.c: the way the hand has to go, read off the picture ("make sure the arrows are all
 * facing the right way"). For each control, with its real place above and below the goal: the arrow at the knob or fader, the arrow in the MOVE TO MATCH
 * box, the yellow outline, and whether the two meet when a hand follows the arrow. And what MOVE TO MATCH asks for is yellow in the mixer, nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include "../src/mods/deckc/dc_hands.h"
enum { W_NONE, W_UP, W_DOWN, W_LEFT, W_RIGHT };
static const char *const W_SAY[] = { "none", "up", "down", "left", "right" };
static int yellow(const uint16_t *a, int x, int y) { return x >= 0 && y >= 0 && x < CDJV_W && y < CDJV_H && a[y * CDJV_W + x] == T_WARN; }
/* a filled arrow in x0 .. x1: small at its point, broad at its back */
static int points(const uint16_t *a, int x0, int x1, int y0, int y1)
{
    int l = x1, r = -1, t = y1, b = -1; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (yellow(a, x, y)) { if (x < l) l = x; if (x > r) r = x; if (y < t) t = y; if (y > b) b = y; }
    if (r < 0) return W_NONE;
    int first = 0, last = 0;
    if (r - l > b - t) { for (int x = l; x <= r; x++) { first += yellow(a, x, t); last += yellow(a, x, b); } return first < last ? W_UP : W_DOWN; }
    for (int y = t; y <= b; y++) { first += yellow(a, l, y); last += yellow(a, r, y); } return first < last ? W_LEFT : W_RIGHT;
}
/* the arrow head on a knob's ring lies outside the arc: on the hand's side of the value its back, on the other side nothing. -> right = clockwise */
static int turns(const uint16_t *a, int cx, int cy, int R, int now)
{
    const float g = (float)(now * 300 / 1000.0 - 150) * 3.14159265f / 180; int side[2] = { 0, 0 };
    for (int j = -R - 8; j <= R + 8; j++) for (int i = -R - 8; i <= R + 8; i++) {
        const float d = sqrtf((float)(i * i + j * j)), by = (float)j * sinf(g) + (float)i * cosf(g), out = (float)i * sinf(g) - (float)j * cosf(g);          /* clockwise from the value; outwards */
        if (d > (float)R + 2 && out > 0 && by > -8 && by < 8 && yellow(a, cx + i, cy + j)) side[by > 0]++;
    }
    return side[0] == side[1] ? W_NONE : side[1] > side[0] ? W_LEFT : W_RIGHT;
}
/* is there a yellow outline and no filling, at the knob's real place */
static int ghost(const uint16_t *a, int cx, int cy, int R, int real)
{
    const float g = (float)(real * 300 / 1000.0 - 150) * 3.14159265f / 180, m = ((float)(R - 4) * .45f + (float)R - 5.5f) / 2; int n = 0, x = cx + (int)lroundf(sinf(g) * m), y = cy - (int)lroundf(cosf(g) * m);
    for (int j = -4; j <= 4; j++) for (int i = -4; i <= 4; i++) n += yellow(a, x + i, y + j);
    return n >= 4 && !yellow(a, x, y);
}
static void the_way(void)
{
    static const char *const N[] = { "TRIM", "HI", "MID", "LOW", "FADER", "CROSSFADER", "TEMPO" }; static uint16_t a[PX], f[PX]; struct cdjv_rect r[5]; const int label = cv_text_w("DECK 3", T_S) + 28 + cv_text_w("MOVE TO MATCH", T_S) + 4;
    for (int decks = 3; decks <= 4; decks++) for (int in = 1; in <= 3; in += 2) for (int c = DM_TRIM; c <= DM_TEMPO; c++) {
        if (c == DM_CROSS && in == 1) continue;          /* deck 1's volume never is on it */
        int ok = 1; char say[96] = ""; for (int above = 0; above < 2; above++) {
            /* only this control waits. Above: its real place has more than the goal */
            const int now = above ? 300 : 700, real = above ? 640 : 380, i = in - 1; const struct desk_ctl w = { 1, 1, (int16_t)now, (int16_t)real }, fine = { 1, 0, 500, 500 };
            stage(); desk.decks = (uint8_t)decks; if (decks == 4) { desk.d[3] = desk.d[2]; desk.d[3].n = 4; } hands(in, 1, 0, 0); memset(&desk.set, 0, sizeof desk.set); memset(desk.back, 0, sizeof desk.back); memset(&desk.tempo, 0, sizeof desk.tempo); desk.care = 0;
            desk.d[2].mine = in == 3; desk.d[2].way = 0; desk.trims[0] = desk.trims[1] = 500;
            for (int d = 0; d < decks; d++) { desk.d[d].trim = desk.d[d].fader = fine; for (int e = 0; e < 3; e++) desk.d[d].eq[e] = fine; desk.d[d].one = d > 1 && !(c == DM_CROSS && d == 2); }
            if (c == DM_TEMPO) { if (in == 3) { ok = 2; break; } desk.tempo = (struct desk_ctl){ 1, 1, (int16_t)(above ? -160 : 160), (int16_t)(above ? 100 : -40) }; }
            else if (c == DM_CROSS) { desk.d[2].fader = (struct desk_ctl){ 1, 1, 0, 600 }; desk.d[2].right = (uint8_t)above; }
            else if (in == 1) desk.back[c] = w; else if (c == DM_FADER) desk.d[2].fader = w; else if (c == DM_TRIM) desk.d[2].trim = w; else desk.d[2].eq[c - 1] = w;
            if (in == 1) board_back(&desk);
            board_rest(&desk); desk.next[0] = 0; mixer_draw(a, &desk, NULL, r); memset(f, 0, sizeof f); struct cv v = { f, 0, 0, CDJV_W, CDJV_H, 0 }; face_next(&v, 0, 100, CDJV_W, 22, &desk);
            const int want = c == DM_CROSS ? above ? W_RIGHT : W_LEFT : c == DM_TEMPO ? above ? W_UP : W_DOWN : c == DM_FADER ? above ? W_DOWN : W_UP : above ? W_LEFT : W_RIGHT;          /* the hand's way. TEMPO: plus is at the bottom */
            const int box = desk.set.n == 1 && desk.set.m[0].what == c ? points(f, label, CDJV_W, 101, 121) : W_NONE; int other = 0, mine = 0, l = CDJV_W, rr = 0;
            /* the panel: the hand's place is an outline on this deck's volume, on the side where that is; a knob's is in the line below */
            const int bar = c == DM_FADER || c == DM_CROSS, tick = 266 + 300 * (c == DM_CROSS ? 0 : now) / 1000;
            for (int y = MIXER_HEAD; y < mixer_h(decks) - MIXER_FOOT; y++) for (int q_ = 0; q_ < MIXER_W; q_++) if (yellow(a, q_, y)) { if (bar && (y - MIXER_HEAD) / MIXER_ROW == i) { mine++; l = q_ < l ? q_ : l; rr = q_ > rr ? q_ : rr; } else other++; }
            const int at = !bar ? !mine : mine > 20 && (c == DM_CROSS || above ? (l + rr) / 2 > tick : (l + rr) / 2 < tick);
            /* a hand that goes there: it meets the goal, and not before it is there */
            struct dc_hands h; lh_init(&h); float hand[LH_N] = { .5f, .5f, .5f, .5f, .5f }; int met = 1;
            if (c <= DM_FADER) { hand[c] = (float)real / 1000; lh_set(&h, c, (float)now / 1000); lh_take(&h, LH_ALL, hand); const float go = box == W_UP || box == W_RIGHT ? .01f : -.01f; int n = 0; while (lh_waits(&h, c) && n < 100) { hand[c] += go; lh_look(&h, hand); n++; } met = !lh_waits(&h, c) && n < 60 && fabsf(hand[c] - (float)now / 1000) < .03f; }
            const int good = box == want && at && !other && met;
            if (!good) snprintf(say, sizeof say, " (real %s: box %s, wanted %s, outline %d, elsewhere %d, met %d)", above ? "above" : "below", W_SAY[box], W_SAY[want], at, other, met); ok &= good;
        }
        /* a small step only: the head alone has to say it */
        if (c <= DM_LOW) for (int s_ = 0; s_ < 2; s_++) for (int now = 100; now <= 900; now += 200) { const struct desk_ctl k = { 1, 1, (int16_t)now, (int16_t)(now + (s_ ? 60 : -60)) }; struct cv v = { f, 0, 0, CDJV_W, CDJV_H, 0 }; const int r0 = c == DM_TRIM ? 20 : 27; memset(f, 0, sizeof f); face_knob(&v, 200, 200, r0, &k, 0); if (turns(f, 200, 200, r0 + 2, now) != (s_ ? W_LEFT : W_RIGHT)) { ok = 0; snprintf(say, sizeof say, " (a small step from %d: %s)", now, s_ ? "left" : "right"); } }
        if (ok != 2) CHECK(ok, "DW %d decks, deck %d in hand, %s: box, picture and hand go the same way, and only it is yellow%s", decks, in, N[c], say);
    }
}
