/* visual_lizard.c -- ExtendRR: the visualiser, scene LIZARD: a lizard, a big button, and one word.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On every beat a lizard hits the button and the word comes up. In a quiet part he waits and hits it once a bar, in a
 * build-up twice and then four times a beat, and after a drop the room is full of lizards. Each deck has a lizard of its
 * own: in a mix two of them stand there, and with matched beats they hit together. Every 32 beats they are somewhere else:
 * club, desert, space, office. The lizard, the letters and the places are ours.
 *
 * Every shape is filled row by row with one colour a row: soft edges, light from above, little work.
 */
#include "visual_int.h"

#define F(v) ((float)(v))
enum { CLUB, DESERT, SPACE, OFFICE, PLACES };
struct rows { int l[2], r[2]; };          /* where the upper and lower half of a row begin and end, in 1/256 of a pixel; l = r: nothing there */

static inline float root(float v)
{
#ifdef __arm__
    if (!(v > 0)) return 0;
    __asm__("vsqrt.f32 %0, %1" : "=t"(v) : "t"(v)); return v;             /* one instruction; vis_sqrt has two divisions, and this is asked for up to six times a row */
#else
    return vis_sqrt(v);
#endif
}
/* One row of a shape; pixels at its ends are covered in part */
static __attribute__((noinline)) void row(px_t *to, int y, const struct rows *s, px_t c)
{
    int lo = imin(s->l[0], s->l[1]), hi = imax(s->r[0], s->r[1]), x = imax(lo, 0) >> 8, end = imin((hi + 255) >> 8, LW), in = (imax(s->l[0], s->l[1]) + 255) >> 8, out = imin(imin(s->r[0], s->r[1]) >> 8, LW); px_t *o = to + y * LW;
    if (lo >= hi || (unsigned)y >= LH) return;
    while (x < end) {
        if (x >= in && x < out) { for (; x < out; x++) o[x] = c; continue; }
        int a = 0; for (int k = 0; k < 2; k++) a += imax(imin((x + 1) << 8, s->r[k]) - imax(x << 8, s->l[k]), 0);
        o[x] = px_mix(o[x], c, (unsigned)a >> 1); x++;
    }
}
static __attribute__((noinline)) void sky(px_t *to, int floor, px_t a, px_t b, unsigned light)       /* from a to b */
{
    for (int y = 0; y < floor; y++) { px_t c = px_mul(px_mix(a, b, (unsigned)(y * 256 / floor)), light), *o = to + y * LW; for (int x = 0; x < LW; x++) o[x] = c; }
}
static __attribute__((noinline)) void arms(const struct vis_priv *p, px_t *to, int floor, const px_t ink[256], unsigned turn)      /* wide arms of light that wind around him */
{
    for (int y = 0; y < floor; y++) {
        int low = y >= LH / 2; const uint16_t (*q)[2] = (const uint16_t (*)[2])p->polar[low ? y - LH / 2 : LH / 2 - 1 - y]; px_t *o = to + y * LW;
        for (int x = 0; x < LW / 2; x++) {                                /* the table has a quarter of the screen, 16384 = a quarter turn: six arms */
            unsigned far = q[x][0] * 6u, w = q[x][1] * 6u; o[LW / 2 + x] = ink[((low ? w : 0u - w) + far + turn) >> 8 & 255]; o[LW / 2 - 1 - x] = ink[((low ? 0u - w : w) + far + turn) >> 8 & 255];
        }
    }
}
static __attribute__((noinline)) void fill(px_t *to, int x0, int x1, int y, px_t c) { px_t *o = to + y * LW; for (int x = x0; x < x1; x++) o[x] = c; }

#ifdef __arm__
#pragma GCC optimize("Os")                /* from here on the time goes into roots, or it is only decided what is drawn: small code, 12 KB is the limit for a picture */
#endif

static __attribute__((noinline)) void ell(px_t *to, float x, float y, float rx, float ry, px_t top, px_t low)
{
    if (rx < 0.3f || ry < 0.3f || x + rx < 0 || x - rx > LW) return;
    int y0 = imax((int)(y - ry), 0), y1 = imin((int)(y + ry) + 1, LH); float k = 1 / ry;
    for (int j = y0; j < y1; j++) {
        struct rows s; for (int i = 0; i < 2; i++) { float v = (F(j) + 0.25f + 0.5f * F(i) - y) * k, w = 1 - v * v; w = rx * root(w); s.l[i] = (int)((x - w) * 256); s.r[i] = (int)((x + w) * 256); }
        row(to, j, &s, px_mix(top, low, (unsigned)iclamp((int)((F(j) - y + ry) * k * 128), 0, 256)));
    }
}
/* From one round end to another, any two sizes: arms, legs, tails, letters */
static __attribute__((noinline)) void limb(px_t *to, float ax, float ay, float ar, float bx, float by, float br, px_t top, px_t low)
{
    float dx = bx - ax, dy = by - ay, n = root(dx * dx + dy * dy), up = ay - ar < by - br ? ay - ar : by - br, down = ay + ar > by + br ? ay + ar : by + br, side[2][4];
    int y0 = imax((int)up, 0), y1 = imin((int)down + 1, LH);
    if (n < 0.01f) n = 0.01f;
    for (int e = 0; e < 2; e++) {                                         /* its two long sides: x and y where one begins, y where it ends, x a row. The ends are inside the rounds */
        float k = e ? 1 / n : -1 / n, nx = dy * k, ny = -dx * k, y = ay + ny * ar, z = by + ny * br, h = z - y;
        side[e][0] = ax + nx * ar; side[e][1] = y; side[e][2] = z; side[e][3] = h > 0.001f || h < -0.001f ? (bx + nx * br - side[e][0]) / h : 0;
    }
    for (int j = y0; j < y1; j++) {
        struct rows s;
        for (int i = 0; i < 2; i++) {
            float y = F(j) + 0.25f + 0.5f * F(i), l = 1e4f, r = -1e4f, w;
            w = ar * ar - (y - ay) * (y - ay); if (w > 0) { w = root(w); l = ax - w; r = ax + w; }
            w = br * br - (y - by) * (y - by); if (w > 0) { w = root(w); if (bx - w < l) l = bx - w; if (bx + w > r) r = bx + w; }
            for (int e = 0; e < 2; e++) { const float *q = side[e]; if ((q[1] <= y) == (q[2] <= y)) continue; w = q[0] + q[3] * (y - q[1]); if (w < l) l = w; if (w > r) r = w; }
            s.l[i] = (int)(l * 256); s.r[i] = (int)(r * 256);
        }
        if (s.l[0] > s.r[0]) s.l[0] = s.r[0] = s.l[1];                    /* above its upper end, or below the lower one */
        if (s.l[1] > s.r[1]) s.l[1] = s.r[1] = s.l[0];
        row(to, j, &s, px_mix(top, low, (unsigned)iclamp((int)((F(j) - up) * 256 / (down - up)), 0, 256)));
    }
}

/* ---------------------------------- the lizard ------------------------------- */
struct pose { float x, y, s, hit, look, wide, wave; int hat; px_t skin, shade, cans; };     /* y: his feet; s: 1 = 100 rows tall; hit: 0 arm up .. 1 on the button; look: -1 .. 1; wide: the eyes; wave: of the tail */

/* What he is made of, in halves of a unit from his feet (body) or the middle of his head: from x, y, round r to x, y, r; r2 = 0: an
 * oval, r and y2 its half axes. Then its two colours, and BOTH = mirrored, too; DOWN, DOWN2 = this end sinks as he hits */
enum { C_SKIN, C_DARK, C_BELLY, C_BELLY2, C_CAN, C_CAN2, C_LID, C_BLACK, C_STRAW, C_STRAW2, C_CROWN, C_CROWN2, C_BAND, C_TIE, C_TIE2, C_TIE3, COLOURS, BOTH = 1, DOWN = 2, DOWN2 = 4 };
struct part { int8_t x, y, r, x2, y2, r2; uint8_t top, low, how; };
static const struct part BODY[] = {
    { 20, -48, 16, 28, -10, 11, C_SKIN, C_DARK, BOTH }, { 26, -5, 6, 44, -4, 5, C_SKIN, C_DARK, BOTH },                     /* legs and feet */
    { 28, -104, 10, 48, -72, 8, C_SKIN, C_DARK, DOWN | DOWN2 }, { 48, -72, 8, 30, -56, 8, C_SKIN, C_DARK, DOWN },           /* one hand on his hip */
    { 0, -108, 30, 0, -48, 36, C_SKIN, C_DARK, DOWN }, { 0, -100, 14, 0, -42, 23, C_BELLY, C_BELLY2, DOWN },
}, HEAD[] = { { 0, 0, 54, 0, 35, 0, C_SKIN, C_LID, 0 }, { 31, -28, 24, 0, 24, 0, C_SKIN, C_SKIN, BOTH } },                   /* a wide head, eyes on top */
    FACE[] = { { -22, 13, 2, 22, 13, 2, C_DARK, C_DARK, 0 }, { 6, -3, 2, 0, 2, 0, C_DARK, C_DARK, BOTH } },                  /* he does not smile */
    CANS[] = { { 56, -10, 9, 56, 12, 9, C_CAN, C_CAN2, BOTH } },
    STRAW[] = { { 0, -42, 62, 0, 10, 0, C_STRAW, C_STRAW2, 0 }, { -14, -60, 16, 14, -60, 16, C_CROWN, C_CROWN2, 0 }, { -28, -46, 3, 28, -46, 3, C_BAND, C_BAND, 0 } },
    TIE[] = { { 0, 50, 6, 0, 56, 7, C_TIE, C_TIE2, 0 }, { 0, 64, 5, 0, 100, 11, C_TIE, C_TIE3, 0 } };
static void parts(px_t *to, const struct part *t, int n, float x, float y, float s, float bob, const px_t *col)
{
    for (s /= 2; n--; t++) for (int i = 1; i >= (t->how & BOTH ? -1 : 1); i -= 2) {
        float ax = x + F(i * t->x) * s, ay = y + F(t->y) * s + (t->how & DOWN ? bob : 0);
        if (t->r2) limb(to, ax, ay, F(t->r) * s, x + F(i * t->x2) * s, y + F(t->y2) * s + (t->how & DOWN2 ? bob : 0), F(t->r2) * s, col[t->top], col[t->low]); else ell(to, ax, ay, F(t->r) * s, F(t->y2) * s, col[t->top], col[t->low]);
    }
}
#define PARTS(t, x, y, bob) parts(to, t, (int)(sizeof t / sizeof *t), x, y, s, bob, col)
static void arc(const struct vis_priv *p, px_t *to, float x, float y, float rx, float ry, float from, float step, int n, float w, px_t c)      /* a line around a middle, 1 = once round */
{
    float ax = 0, ay = 0;
    for (int i = 0; i <= n; i++, from += step) { float bx = x + rx * fsin(p, from), by = y - ry * fcos(p, from); if (i) vis_line(to, ax, ay, bx, by, w, c); ax = bx; ay = by; }
}
static void lizard(const struct vis_priv *p, px_t *to, const struct pose *q)
{
    const float s = q->s, x = q->x, y = q->y, bob = 5 * q->hit * s, hy = y - 76 * s + bob, open = q->wide; const px_t white = RGB(255, 255, 255), dark = q->shade, belly = px_mix(q->skin, RGB(246, 250, 190), 150);
    const px_t col[COLOURS] = { q->skin, dark, belly, px_mix(belly, dark, 90), q->cans, px_mul(q->cans, 150), px_mix(q->skin, dark, 130), RGB(16, 18, 30), RGB(224, 160, 86), RGB(150, 92, 44), RGB(240, 180, 104), RGB(186, 122, 62), RGB(120, 50, 40), RGB(236, 66, 88), RGB(200, 40, 66), RGB(168, 28, 56) };
    float tx = x + 12 * s, ty = y - 14 * s, r = 8 * s;                    /* the tail: it swings behind him */
    for (int i = 1; i < 6; i++) {
        float a = 0.18f + 0.055f * F(i) + 0.05f * fsin(p, q->wave + F(i) * 0.12f), nx = tx + 11 * s * fsin(p, a), ny = ty + 11 * s * fcos(p, a) - 5 * s * F(i > 3), nr = r * 0.76f;
        limb(to, tx, ty, r, nx, ny, nr, dark, dark); tx = nx; ty = ny; r = nr;
    }
    PARTS(BODY, x, y, bob);
    if (q->hat != DESERT && q->hat != SPACE) arc(p, to, x, hy, 28 * s, 29 * s, -0.25f, s > 0.6f ? 0.0625f : 0.125f, s > 0.6f ? 8 : 4, 3.8f * s, RGB(84, 92, 124));       /* headphones: the band goes behind the eyes */
    PARTS(HEAD, x, hy, 0);
    for (int i = -1; i < 2; i += 2) {
        float ex = x + F(i) * 15.5f * s, ey = hy - 14 * s, px = ex + q->look * 3.6f * s;
        ell(to, ex, ey, 10 * s, 10 * s * open, RGB(252, 252, 244), RGB(214, 222, 226)); ell(to, px, ey + 1.2f * s * q->hit, 4.4f * s, 5.6f * s * open, col[C_BLACK], col[C_BLACK]);
        if (s > 0.6f) ell(to, px + 1.6f * s, ey - 2.4f * s * open, 1.4f * s, 1.4f * s * open, white, white);
    }
    parts(to, FACE, s > 0.6f ? 2 : 1, x, hy, s, 0, col);
    if (q->hat == SPACE) {                                                /* a glass bowl: only its edge and a light in it */
        arc(p, to, x, hy - 5 * s, 37 * s, 33 * s, 0, 1.0f / 24, 24, 1.6f * s, RGB(96, 130, 160)); arc(p, to, x, hy - 5 * s, 31 * s, 27 * s, -0.19f, 0.025f, 4, 2.6f * s, RGB(150, 180, 200));
    } else PARTS(CANS, x, hy, 0);
    if (q->hat == DESERT) PARTS(STRAW, x, hy, 0);
    if (q->hat == OFFICE) PARTS(TIE, x, hy, 0);                           /* a tie, and nothing else */
}
static void arm(px_t *to, const struct pose *q, float bx, float by)       /* the other one, before everything: from high up to the button */
{
    float s = q->s, sx = q->x - 14 * s, sy = q->y - 52 * s + 5 * q->hit * s, hx = flerp(q->x - 40 * s, bx, q->hit), hy = flerp(q->y - 100 * s, by, q->hit), mx = (sx + hx) / 2 - 9 * s, my = (sy + hy) / 2 + 3 * s;
    limb(to, sx, sy, 5.4f * s, mx, my, 4.4f * s, q->skin, q->skin); limb(to, mx, my, 4.4f * s, hx, hy, 4 * s, q->skin, q->skin);
    for (int i = -1; i < 2; i++) limb(to, hx, hy, 3.6f * s, hx + F(i) * 7 * s, hy + (q->hit > 0.5f ? 2 : -7) * s, 2.6f * s, q->skin, q->skin);
}

/* ----------------------------------- the word -------------------------------- */
static void word(px_t *to, float x, float y, float h, px_t c, float light)
{
    static const signed char S[] = {      /* lines from point to point, x and y in tenths of the height; 99 = lift the pen, 98 = the next letter, 97 = done */
        0, 0, 0, 10, 6, 10, 98, 0, 0, 0, 10, 98, 0, 0, 7, 0, 0, 10, 7, 10, 98, 0, 10, 4, 0, 8, 10, 99, 2, 7, 6, 7, 98,
        0, 10, 0, 0, 4, 0, 6, 1, 7, 3, 6, 5, 4, 6, 0, 6, 99, 3, 6, 7, 10, 98, 0, 0, 3, 0, 6, 2, 7, 5, 6, 8, 3, 10, 0, 10, 0, 0, 97 };
    static const unsigned char W[6] = { 9, 3, 10, 11, 10, 7 };
    float left = x - 2.5f * h, px = 0, py = 0; int pen = 0, l = 0; px_t ink = px_mul(c, (unsigned)(256 * light));
    for (const signed char *q = S; *q != 97;) {
        if (*q >= 98) { if (*q == 98) left += F(W[l++]) * h / 10; pen = 0; q++; continue; }
        float nx = left + F(q[0]) * h / 10, ny = y - h / 2 + F(q[1]) * h / 10; q += 2;
        if (pen) limb(to, px, py, h * 0.105f, nx, ny, h * 0.105f, ink, ink);
        px = nx; py = ny; pen = 1;
    }
}

/* ---------------------------------- the places ------------------------------- */
static const struct part CACTUS[] = { { 0, 0, 14, 0, -124, 14, 0, 0, 0 }, { 0, -56, 8, -32, -56, 8, 0, 0, 0 }, { -32, -56, 8, -32, -93, 8, 0, 0, 0 }, { 0, -37, 8, 30, -37, 8, 0, 0, 0 }, { 30, -37, 8, 30, -68, 8, 0, 0, 0 } },
    STAND[] = { { 0, 60, 26, 0, 127, 38, 0, 1, 0 }, { -48, 44, 12, 48, 44, 12, 2, 3, 0 }, { 0, 30, 46, 0, 10, 0, 4, 4, 0 } },       /* the button's: a foot, a plate, a rim */
    CLOCK[] = { { 0, 0, 24, 0, 24, 0, 0, 1, 0 }, { 0, 0, 3, 8, 2, 3, 2, 2, 0 } }, BALL[] = { { 0, -108, 1, 0, -28, 1, 0, 0, 0 }, { 0, 0, 30, 0, 30, 0, 1, 2, 0 } };
static void place(struct vis_priv *p, px_t *to, const struct sig *g, int where, int floor, float both)
{
    static const px_t AIR[PLACES][2] = { { 0, 0 }, { RGB(74, 22, 62), RGB(196, 78, 62) }, { RGB(6, 7, 24), RGB(18, 12, 46) }, { RGB(20, 30, 46), RGB(26, 40, 58) } }, GROUND[PLACES] = { 0, RGB(112, 48, 58), RGB(40, 42, 66), RGB(30, 38, 54) };
    const struct mus *m = &p->m; float t = m->t, glow = 0.24f + 0.2f * m->level + 0.16f * m->low + 0.12f * m->mid; px_t ink[256], a = where ? AIR[where][0] : g->deep, b = where ? AIR[where][1] : px_mix(g->deep, g->accent, 110); unsigned air = (unsigned)(256 * (0.45f + 0.4f * glow + 0.16f * m->mid));
    unsigned night = where == DESERT ? (unsigned)(256 * f01(m->share[0])) : 0;                               /* deck 1 is blue: there it is night, and the sun a moon */
    a = px_mix(a, RGB(14, 18, 52), night); b = px_mix(b, RGB(62, 66, 138), night);
    p->turn += m->dt * (0.02f + 0.05f * m->level); if (p->turn > 64) p->turn -= 64;
    if (where == CLUB) {                                                  /* wide arms of light that wind around him */
        for (int i = 0; i < 256; i++) { float v = f01(1.6f * (0.5f + 0.5f * fsin(p, F(i) / 256)) - 0.3f); ink[i] = px_mul(px_mix(px_mul(a, 120), b, (unsigned)(256 * v)), (unsigned)(256 * glow)); }
        arms(p, to, floor, ink, (unsigned)(ffrac(p->turn) * 65536));
    } else sky(to, floor, a, b, air);
    if (where == DESERT) {                                                /* a sun with stripes, and two cactuses who are not impressed */
        int r = 56 + (int)(5 * m->low);
        ell(to, 200, F(floor) - 34, F(r), F(r), px_mul(px_mix(RGB(255, 196, 92), RGB(206, 222, 255), night), 190), px_mul(px_mix(RGB(232, 70, 96), RGB(110, 124, 224), night), 190));
        for (int i = 0; i < 4; i++) for (int j = 0; j <= i; j++) { int y = floor - 30 + i * 9 + j; px_t c = px_mul(px_mix(a, b, (unsigned)(y * 256 / floor)), air); if (y < floor) fill(to, 200 - r, 200 + r, y, c); }
        static const px_t C[1] = { RGB(18, 40, 44) }; parts(to, CACTUS, 5, 46, F(floor), 1, 0, C); parts(to, CACTUS, 5, 344, F(floor), 0.76f, 0, C);
    } else if (where == SPACE) {
        for (uint32_t i = 0; i < 110; i++) { uint32_t h = vis_hash(i + 5); int l = 70 + (int)(h >> 25) + (int)(60 * m->high * F(h >> 8 & 1)); to[(int)((h >> 9) % (unsigned)floor) * LW + (int)((h + (unsigned)(t * F(2 + (h & 3)))) % LW)] = px_mul(RGB(210, 220, 255), (unsigned)l); }
        ell(to, 322, 88, 26, 26, px_mix(g->main, RGB(20, 10, 40), 90), RGB(24, 14, 52));
        for (int i = 6; i < 26; i++) { float w = 0.21f + F(i) * 0.029f, v = w + 0.029f; if (w > 0.8f) break; vis_line(to, 322 + 44 * fsin(p, w), 90 - 9 * fcos(p, w) + 7 * fsin(p, w), 322 + 44 * fsin(p, v), 90 - 9 * fcos(p, v) + 7 * fsin(p, v), 2, px_mul(g->hot, 130)); }
    } else if (where == OFFICE) {
        px_t c = px_mix(RGB(44, 66, 92), g->deep, (unsigned)(110 * m->level));
        for (int k = 0; k < 3; k += 2) for (int y = 54; y < 128 && y < floor; y++) if ((y - 54) % 12 < 9) fill(to, 26 + k * 134, 106 + k * 134, y, c);        /* blinds. It is late */
        static const px_t C[3] = { RGB(120, 130, 150), RGB(92, 102, 124), RGB(14, 18, 30) }; float x = 266 - 66 * both; parts(to, CLOCK, 2, x, 72, 1, 0, C); limb(to, x, 72, 1, x + 8 * fsin(p, g->beat), 72 - 8 * fcos(p, g->beat), 1, C[2], C[2]);                 /* the hand goes round once a beat */
    } else {                                                              /* a mirror ball, and spots that wander */
        for (int i = 0; i < 8; i++) { float w = ffrac(t * 0.05f + F(i) * 0.125f); vis_blob(to, 200 + 170 * fsin(p, w), 74 + 44 * fcos(p, w) * fsin(p, F(i) * 0.37f), 9, px_mul(i & 1 ? g->hot : g->accent, (unsigned)(70 + 70 * m->high))); }
        static const px_t C[4] = { RGB(90, 94, 120), RGB(196, 202, 226), RGB(70, 74, 112), RGB(92, 98, 140) }; parts(to, BALL, 2, 46, 54, 1, 0, C);
        for (int i = -2; i < 3; i++) { float w = i == -2 || i == 2 ? 10 : 14; limb(to, 46 - w, 54 + F(i) * 5.5f, 0.4f, 46 + w, 54 + F(i) * 5.5f, 0.4f, C[3], C[3]); limb(to, 46 + F(i) * 5.5f, 54 - w, 0.4f, 46 + F(i) * 5.5f, 54 + w, 0.4f, C[3], C[3]); }
    }
    for (int y = floor; y < LH; y++) {                                    /* the floor: light where they stand, dark towards us */
        px_t c = px_mul(where ? px_mix(GROUND[where], RGB(40, 44, 92), night) : px_mix(g->deep, RGB(20, 16, 44), 120), (unsigned)imax(256 - (y - floor) * 3, 60)); if (y == floor) c = px_mix(c, g->main, 90);
        fill(to, 0, LW, y, c);
    }
    for (int i = 0; i < 16; i++) {                                        /* lamps at their feet: the highs, every other one on a hit */
        float l = 0.12f + 0.55f * m->high + 0.33f * g->snap * F((i + imax(g->beat_no, 0)) & 1), x = 12.5f + 25 * F(i);
        vis_blob(to, x, F(floor) + 6, 12, px_mul(i & 1 ? g->main : g->accent, (unsigned)(220 * f01(l)))); ell(to, x, F(floor) + 6, 1.8f, 1.2f, px_mul(g->pale, (unsigned)(256 * f01(0.25f + l))), g->main);
    }
}

/* One deck: how often he hits, and where in that he is. -> 0 arm up .. 1 down; *since: 0 .. 1 of the time to the next one */
static float strike(const struct sig *g, float *since, float *up)
{
    int wait = g->real && g->level < 0.3f && g->build < 0.2f; float q;
    if (g->beat_no < 0) { *since = 1 - g->kick; *up = 0; return g->kick; }                          /* no grid: by the kick */
    q = wait ? ffrac(g->bar) : ffrac(g->beat * (g->build > 0.75f ? 4 : g->build > 0.4f ? 2 : 1));
    *since = q; *up = wait ? 0 : g->build; q *= wait ? 4 : 1;
    return q < 0.1f ? 1 : q < 0.5f ? 1 - fsmooth((q - 0.1f) / 0.4f) : 0;
}
static void crowd(struct vis_priv *p, px_t *to, const struct sig *g, int where, int floor, float both, const px_t skin[4], const px_t shade[4])
{
    static const uint8_t WHEN[8] = { 3, 5, 1, 7, 6, 0, 4, 2 }; const struct mus *m = &p->m; int most = (int)(1 + 7 * f01(m->level * 1.3f - 0.2f) + 16 * m->drop);
    for (int back = 2; back >= 0; back--) for (int i = 0; i < 8; i++) {   /* the louder it is the more come in, and after a drop everybody. The far ones first */
        uint32_t h = vis_hash((uint32_t)(back * 8 + i) + 31); float x = 25 + 50 * F(i) + F(back & 1) * 25 - F(back == 2) * 8, s = 0.52f - 0.09f * F(back), j = fsin(p, (g->beat_no < 0 ? p->dance * 2 : g->beat) / 2 + F(h >> 16 & 1) * 0.5f); unsigned l = (unsigned)(196 - 46 * back);
        if (back * 8 + WHEN[i] >= most) continue;
        if (back < 2 && (both < 0.5f ? x > 140 && x < 260 : (x > 74 && x < 176) || (x > 224 && x < 326))) continue;          /* nobody before the one who works */
        unsigned kin = (both > 0.5f ? x > 200 : m->lead) + (h >> 16 & 2);
        struct pose q = { x, F(floor) + 14 - 17 * F(back) - (j < 0 ? -j : j) * (3 + 13 * m->low) * s, s, 0, fsin(p, p->dance / 4 + F(h >> 8 & 255) / 256), (h + (uint32_t)(m->t * 0.7f)) % 7 ? 1 : 0.15f, p->dance + F(h & 255) / 256, where == SPACE ? CLUB : where,
            px_mul(skin[kin], l), px_mul(shade[kin], l), px_mul(h >> 18 & 1 ? g->main : g->accent, 190) };
        lizard(p, to, &q);
    }
}

void vis_lizard(struct vis_priv *p, px_t *to)
{
    static const px_t SKIN[4] = { RGB(92, 214, 98), RGB(255, 122, 112), RGB(70, 206, 190), RGB(255, 176, 92) }, SHADE[4] = { RGB(24, 112, 76), RGB(136, 30, 78), RGB(20, 96, 120), RGB(150, 62, 44) };      /* deck 1 and its crowd are green, deck 2 and its are red */
    const struct mus *m = &p->m; const struct sig *lead = &m->d[m->lead]; int base = LH - p->lift / 2, floor = base - 74, where = (int)((unsigned)(imax(lead->beat_no, 0) / 32 + p->variant) % PLACES);
    float size = F(floor) / 166, both = fsmooth((m->share[0] < m->share[1] ? m->share[0] : m->share[1]) * 3), now = 1, light = 0;
    p->dance += m->dt * (m->bps > 0 ? m->bps : 1) * 0.5f; if (p->dance > 1024) p->dance -= 1024;
    for (int d = 0; d < 2; d++) { const struct sig *g = &m->d[d]; float since, up, in = fsmooth(g->w * 3); if (g->w < 0.03f) continue; strike(g, &since, &up); if (since < now) now = since; if (in > light) light = in; }
    place(p, to, lead, where, floor, both);
    if (light > 0.02f) {                                                  /* the word: there at once, going out until the next one. The titles have the bottom, so it is at the top */
        float pop = 1 - now, h = (32 + 5 * m->drop) * size * (1 + 0.1f * pop * pop * pop), on = light * (0.25f + 0.75f * f01(1.35f - now * 1.1f));
        word(to, 202, 33 * size + 3, h, px_mix(lead->accent, RGB(255, 40, 140), 150), on * 0.8f); word(to, 200, 33 * size, h, RGB(246, 248, 255), on);
    }
    crowd(p, to, lead, where, floor, both, SKIN, SHADE);
    for (int d = 0; d < 2; d++) {
        const struct sig *g = &m->d[d]; float since, up, hit, x = 200 + (d ? 76 : -76) * both, in = m->w < 0.03f ? 1 : fsmooth(g->w * 3), by = F(floor) - 20 + 90 * (1 - in), blink;
        if (g->w < 0.03f && !(m->w < 0.03f && d == m->lead)) continue;
        hit = strike(g, &since, &up); blink = vis_hash((uint32_t)(m->t * 2.2f) + (uint32_t)d) % 9 == 0 ? 0.8f : 0;
        struct pose q = { x + (up > 0.4f ? 1.6f * fsin(p, m->t * 13) * up : 0), F(floor) + 12 + 90 * (1 - in) - 3 * g->low, 1.05f * size, hit, since > 0.55f ? -0.7f : 0.1f, fclamp(0.86f + 0.14f * up + 0.14f * g->kick, 0, 1.05f) - blink, p->dance, where, SKIN[d], SHADE[d], g->main };
        lizard(p, to, &q);
        px_t red = px_mix(RGB(210, 34, 58), RGB(255, 96, 96), (unsigned)(200 * (1 - since) * F(hit > 0.2f)));            /* the button: on a stand, lit when it is hit */
        static const px_t C[5] = { RGB(44, 48, 70), RGB(16, 18, 30), RGB(74, 80, 108), RGB(36, 40, 60), RGB(24, 26, 40) }; parts(to, STAND, 3, x, by, 1, 0, C);
        ell(to, x, by + 12 + 5 * hit, 20, 10 - 4 * hit, red, px_mul(red, 130)); ell(to, x - 6, by + 7.5f + 6 * hit, 7, 2 - hit, px_mix(red, RGB(255, 255, 255), 130), red);
        arm(to, &q, x - 3, by + 2 + 9 * hit);
    }
}
