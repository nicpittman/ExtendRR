/* dc_knob.c -- ExtendRR, deck 3: a knob with soft edges, as the mixer page shows it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A cap with a light rim and a pointer, a fine ring round it with a mark at both ends and in the middle, and on that ring the value: an arc from
 * 12 o'clock to where it is. All of that is what the deck has. Amber is only what waits: a second pointer, empty, where the knob on the unit stands,
 * and on the ring the way from there to the value, with an arrow. When the two meet only the white one is left.
 *   How: for a pixel its distance to the middle and to the two lines an arc ends at; half a pixel to both sides of an edge it is mixed. What
 * is the same in every knob of a size is drawn once and then copied; the arcs look only at the ring's pixels, the pointer at those near it.
 */
#include <math.h>
#include <string.h>
#include "dc_face.h"

enum { MOST = 38 };                              /* the farthest pixel of the largest knob */
static float g_root[MOST + 1][MOST + 1];
struct dir { float x, y; };                      /* a unit vector from the middle, y down */
static struct dir dir_of(int v) { const float a = (float)(v * 300 / 1000.0 - 150) * 3.14159265f / 180; return (struct dir){ sinf(a), -cosf(a) }; }          /* 0 .. 1000: from 7 to 5 o'clock */
static float edge(float d) { return d <= -.5f ? 1 : d >= .5f ? 0 : .5f - d; }          /* d: how far outside; -> how much of the pixel is inside */
static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }
static float size(float a) { return a < 0 ? -a : a; }
/* inside the arc from a clockwise to b, which is less than half a turn */
static float in_arc(float x, float y, struct dir a, struct dir b) { return least(edge(-(a.x * y - a.y * x)), edge(-(x * b.y - y * b.x))); }
/* a line from the middle outwards, from r0 to r1, half as wide as w2, with round ends */
static float on_line(float x, float y, struct dir a, float r0, float r1, float w2)
{
    float l = x * a.x + y * a.y, s = size(x * a.y - y * a.x);
    if (l < r0) { l = r0 - l; s = sqrtf(l * l + s * s); } else if (l > r1) { l -= r1; s = sqrtf(l * l + s * s); }
    return edge(s - w2);
}
static void lay(uint16_t *c, uint16_t with, float f) { if (f > 0) *c = f >= 1 ? with : cv_mix(*c, with, (unsigned)(f * 256)); }

static float in_ring(float x, float y, struct dir a, struct dir b) { return x * (a.x + b.x) + y * (a.y + b.y) > 0 ? in_arc(x, y, a, b) : 0; }          /* its other end is on the other side: not there */

/* what every knob of this radius has: cap, ring, marks */
enum { WIDE = 2 * MOST + 1, KINDS = 2 };
static const uint16_t *plain(int r)
{
    static struct { int r; uint16_t px[WIDE * WIDE]; } P[KINDS]; static int next;
    for (int i = 0; i < KINDS; i++) if (P[i].r == r) return P[i].px;
    const float R = (float)r, cap = R - 4; const struct dir mid = { 0, -1 }, lo = dir_of(0), hi = dir_of(1000); const int k = next++ % KINDS;
    P[k].r = r;
    for (int j = -MOST; j <= MOST; j++) for (int i = -MOST; i <= MOST; i++) {
        const float x = (float)i, y = (float)j, d = g_root[j < 0 ? -j : j][i < 0 ? -i : i]; uint16_t c = T_BG;
        lay(&c, F_LINE, least(edge(size(d - R) - 1.f), 1 - in_ring(x, y, hi, lo))); lay(&c, F_FRAME, edge(d - cap)); lay(&c, F_REST, edge(d - cap + 1.3f));
        lay(&c, T_EDGE, most(on_line(x, y, mid, R + 4, R + 6, .7f), most(on_line(x, y, lo, R + 4, R + 6, .7f), on_line(x, y, hi, R + 4, R + 6, .7f))));
        P[k].px[(j + MOST) * WIDE + i + MOST] = c;
    }
    return P[k].px;
}
static void put(struct cv *v, int x, int y, uint16_t with, float f)          /* over what is there */
{
    if (f <= 0 || x < v->x0 || x >= v->x1 || y < v->y0 || y >= v->y1) return;
    lay(&v->px[y * CDJV_W + x], with, f); v->n++;
}
static void line(struct cv *v, int cx, int cy, struct dir a, float r0, float r1, float w2, uint16_t c)
{
    const float x0 = a.x * r0, x1 = a.x * r1, y0 = a.y * r0, y1 = a.y * r1;
    for (int j = (int)floorf(least(y0, y1) - w2 - 1); j <= (int)floorf(most(y0, y1) + w2 + 2); j++) for (int i = (int)floorf(least(x0, x1) - w2 - 1); i <= (int)floorf(most(x0, x1) + w2 + 2); i++)
        put(v, cx + i, cy + j, c, on_line((float)i, (float)j, a, r0, r1, w2));
}
static void arc(struct cv *v, int cx, int cy, int r, struct dir a, struct dir b, uint16_t c)          /* on the ring, clockwise, less than half a turn */
{
    for (int j = -r - 2; j <= r + 2; j++) for (int i = -r - 2; i <= r + 2; i++) {
        const float d = size(g_root[j < 0 ? -j : j][i < 0 ? -i : i] - (float)r);
        if (d < 1.9f) put(v, cx + i, cy + j, c, least(edge(d - 1.4f), in_ring((float)i, (float)j, a, b)));
    }
}
void face_knob(struct cv *v, int cx, int cy, int size_, const struct desk_ctl *k, int rests)
{
    const int r = size_ + 2, waits = k->there && k->pick == 1, up = k->now > k->real;
    const struct dir now = dir_of(k->now), mid = { 0, -1 }, at = dir_of(k->real); const float R = (float)r;
    if (!g_root[1][1]) for (int y = 0; y <= MOST; y++) for (int x = 0; x <= MOST; x++) g_root[y][x] = sqrtf((float)(x * x + y * y));
    const uint16_t *p = plain(r); const int out = r + 7;
    if (cx - out < v->x0 || cx + out >= v->x1 || cy - out < v->y0 || cy + out >= v->y1) return;
    for (int j = -out; j <= out; j++) memcpy(&v->px[(cy + j) * CDJV_W + cx - out], &p[(j + MOST) * WIDE + MOST - out], (size_t)(2 * out + 1) * sizeof *p);
    v->n += (uint32_t)((2 * out + 1) * (2 * out + 1));
    if (!k->there) return;
    const uint16_t dim = k->pick == 2 ? T_EDGE : 0;          /* where it stands is not known before it is turned */
    const float p0 = (R - 4) * .45f, p1 = R - 5.5f;
    if (waits) { line(v, cx, cy, at, p0, p1, 2.9f, T_WARN); line(v, cx, cy, at, p0, p1, 1.5f, F_REST); }
    line(v, cx, cy, now, p0, p1, 1.35f, dim ? dim : rests ? T_DIM : T_TEXT);
    if (k->now < 490 || k->now > 510) arc(v, cx, cy, r, k->now > 500 ? mid : now, k->now > 500 ? now : mid, dim ? dim : rests ? cv_mix(T_BG, F_FRAME, 180) : F_LIGHT);
    if (waits) {
        const struct dir a = up ? at : now, b = up ? now : at;
        if ((k->now < 500) != (k->real < 500)) { arc(v, cx, cy, r, a, mid, T_WARN); arc(v, cx, cy, r, mid, b, T_WARN); } else arc(v, cx, cy, r, a, b, T_WARN);
        const int ax = (int)(now.x * R), ay = (int)(now.y * R);          /* the arrow: its point is on the value, its back towards the hand */
        for (int j = ay - 9; j <= ay + 9; j++) for (int i = ax - 9; i <= ax + 9; i++) {
            const float along = (float)i * now.x + (float)j * now.y - R, by = (now.x * (float)j - now.y * (float)i) * (up ? -1.f : 1.f);
            if (by > -1 && by < 7) put(v, cx + i, cy + j, T_WARN, least(edge(size(along) - by * .72f), edge(by - 6)));
        }
    }
}
