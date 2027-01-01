/* arc_shape.c -- ExtendRR: RR Arcade, shapes with smooth edges.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every shape is drawn row by row: the solid middle as one span, only the edge pixels one by one, each as
 * solid as the shape covers it. Discs and round corners by the distance to their edge, all else as polygons
 * by exact area.
 */
#include "arc_int.h"

static inline float cover(float v) { return v <= 0 ? 0 : v >= 1 ? 1 : v; }
static inline void edge(struct arc_canvas *c, int x, int y, uint32_t ink, unsigned a, float cov)      /* inside the clip already */
{
    unsigned f = (unsigned)((float)a * cov + 0.5f);
    if (f) dab(c, c->to + y * c->w + x, ink, f);
}

/* A rectangle with round corners, in pixels; a disc is one with nothing between the corners. From one colour to another, downwards. */
static void rounded(struct arc_canvas *c, float x0, float y0, float x1, float y1, float r, arc_rgb top, arc_rgb bottom, unsigned a)
{
    if (!sane(x0) || !sane(y0) || !sane(x1) || !sane(y1) || !(x1 > x0 && y1 > y0) || !(r >= 0.5f) || !a) return;
    float l = x0 + r, rr = x1 - r, t = y0 + r, b = y1 - r, q = 1 / (2 * r), out = r + 0.5f, in = r - 0.5f;
    if (l > rr) l = rr = (x0 + x1) / 2;
    if (t > b) t = b = (y0 + y1) / 2;
    uint32_t ink = spread(to565(top)); int ya = imax(down(y0 - 0.5f), c->y0), yb = imin(up(y1 + 0.5f), c->y1);
    for (int y = ya; y < yb; y++) {
        float yc = (float)y + 0.5f, dy = yc < t ? yc - t : yc > b ? yc - b : 0, d2 = dy * dy;
        if (d2 >= out * out) continue;
        if (top != bottom) ink = spread(to565(arc_mix(top, bottom, (yc - y0) / (y1 - y0))));
        float xo = arc_sqrt(out * out - d2), xi = arc_sqrt(in * in - d2), mid = in > (dy < 0 ? -dy : dy) ? 1 : cover((r * r - d2) * q + 0.5f);
        int s0 = up(l - xi), s1 = imax(down(rr + xi), s0), e0 = imax(down(l - xo), c->x0), e1 = imin(up(rr + xo), c->x1);
        for (int x = e0; x < s0 && x < c->x1; x++) { float dx = (float)x + 0.5f - l; if (dx > 0) dx = 0; edge(c, x, y, ink, a, cover((r * r - d2 - dx * dx) * q + 0.5f)); }
        arc_span(c, y, s0, s1, ink, (unsigned)((float)a * mid + 0.5f));
        for (int x = imax(s1, c->x0); x < e1; x++) { float dx = (float)x + 0.5f - rr; if (dx < 0) dx = 0; edge(c, x, y, ink, a, cover((r * r - d2 - dx * dx) * q + 0.5f)); }
    }
}
void arc_rect(struct arc_canvas *c, float x, float y, float w, float h, arc_rgb col, int alpha)
{
    x *= c->k; y *= c->k; w *= c->k; h *= c->k;
    if (!sane(x) || !sane(y) || !sane(w) || !sane(h)) return;
    int x0 = down(x + 0.5f), y0 = imax(down(y + 0.5f), c->y0), x1 = down(x + w + 0.5f), y1 = imin(down(y + h + 0.5f), c->y1); uint32_t ink = spread(to565(col)); unsigned a = alpha32(alpha);
    for (; y0 < y1; y0++) arc_span(c, y0, x0, x1, ink, a);
}
void arc_card(struct arc_canvas *c, float x, float y, float w, float h, float r, arc_rgb top, arc_rgb bottom, int alpha)
{
    x *= c->k; y *= c->k; w *= c->k; h *= c->k; r *= c->k;
    if (!sane(x) || !sane(y) || !sane(w) || !sane(h)) return;
    float x0 = (float)down(x + 0.5f), y0 = (float)down(y + 0.5f), x1 = (float)down(x + w + 0.5f), y1 = (float)down(y + h + 0.5f), most = (x1 - x0 < y1 - y0 ? x1 - x0 : y1 - y0) / 2;
    rounded(c, x0, y0, x1, y1, arc_clamp(r, 0.5f, most), top, bottom, alpha32(alpha));
}
void arc_round(struct arc_canvas *c, float x, float y, float w, float h, float r, arc_rgb col, int alpha) { arc_card(c, x, y, w, h, r, col, col, alpha); }
static void disc(struct arc_canvas *c, float x, float y, float r, arc_rgb top, arc_rgb bottom, int alpha)
{
    x *= c->k; y *= c->k; r *= c->k;
    if (!(r > 0.05f && r < 3000)) return;
    if (r < 0.75f) { alpha = (int)((float)imin(alpha, 255) * r * r * 1.7778f); r = 0.75f; }      /* smaller than a pixel: fainter instead */
    rounded(c, x - r, y - r, x + r, y + r, r, top, bottom, alpha32(alpha));
}
void arc_disc(struct arc_canvas *c, float x, float y, float r, arc_rgb col, int alpha) { disc(c, x, y, r, col, col, alpha); }

/* ---------------------------------- polygons --------------------------------
 * Every side leaves in acc, for each row it crosses, how much more or less of each pixel it covers than of
 * the one before; the running sum along a row is the cover. As many rows at a time as fit into acc. A hole
 * is a second outline the other way round. Behind each row lies a bit for each of its places that was touched:
 * between two of them the cover stays, so a row costs what its sides cost, however wide it is. */
typedef uint32_t __attribute__((may_alias)) bits;
static inline void touch(bits *b, int from, int to) { for (; from <= to; from++) b[from >> 5] |= 1u << (from & 31); }
static inline int touched(const bits *b, int x, int end)      /* the first one from x on, or end */
{
    if (x >= end) return end;
    int i = x >> 5, last = (end - 1) >> 5; uint32_t v = b[i] & ~0u << (x & 31);
    while (!v && i < last) v = b[++i];
    return v ? imin(i * 32 + __builtin_ctz(v), end) : end;
}
static void side(float *acc, bits *seen, float xa, float xb, float d, float lo, float hi)      /* from xa to xb within one row; d: its height, with its direction */
{
    if (xa > xb) { float s = xa; xa = xb; xb = s; }
    xa = arc_clamp(xa, lo, hi) - lo; xb = arc_clamp(xb, lo, hi) - lo;
    int a = (int)xa, b = up(xb); float fa = xa - (float)a;
    touch(seen, a, b > a ? b : a + 1);
    if (b <= a + 1) { float m = (xa + xb) / 2 - (float)a; acc[a] += d - d * m; acc[a + 1] += d * m; return; }
    float s = 1 / (xb - xa), a0 = 0.5f * s * (1 - fa) * (1 - fa), fb = xb - (float)b + 1, am = 0.5f * s * fb * fb;
    acc[a] += d * a0;
    if (b == a + 2) acc[a + 1] += d * (1 - a0 - am);
    else {
        float a1 = s * (1.5f - fa);
        acc[a + 1] += d * (a1 - a0);
        for (int i = a + 2; i < b - 1; i++) acc[i] += d * s;
        acc[b - 1] += d * (1 - (a1 + (float)(b - a - 3) * s) - am);
    }
    acc[b] += d * am;
}
void arc_polygon(struct arc_canvas *c, const float *p, int n, arc_rgb col, unsigned a)
{
    float top = 1e9f, bottom = -1e9f, left = 1e9f, right = -1e9f;
    if (n < 3 || n > ARC_POLY_MAX || !a) return;
    for (int i = 0; i < n; i++) {
        float x = p[2 * i], y = p[2 * i + 1];
        if (!sane(x) || !sane(y)) return;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    int y0 = imax(down(top), c->y0), y1 = imin(up(bottom), c->y1), x0 = imax(down(left), c->x0), x1 = imin(up(right), c->x1), w = x1 - x0, wide = w + 2, row = wide + ((wide + 31) >> 5), rows = ARC_ACC / (w > 0 ? row : ARC_ACC);
    if (w <= 0) return;
    uint32_t ink = spread(to565(col)); float lo = (float)x0, hi = (float)x1;
    for (int from = y0; from < y1; from += rows) {
        int to = imin(from + rows, y1); float ya = (float)from, yb = (float)to;
        for (int i = 0; i < n; i++) {
            const float *u = p + 2 * i, *v = p + 2 * (i + 1 < n ? i + 1 : 0); float dir = 1;
            if (u[1] > v[1]) { const float *s = u; u = v; v = s; dir = -1; }
            if (v[1] <= ya || u[1] >= yb || !(v[1] > u[1])) continue;
            float k = (v[0] - u[0]) / (v[1] - u[1]), y = u[1] > ya ? u[1] : ya, end = v[1] < yb ? v[1] : yb, x = u[0] + (y - u[1]) * k; float *acc = c->acc + (down(y) - from) * row;
            for (int r = down(y) + 1; y < end; r++, acc += row) {
                float e = (float)r < end ? (float)r : end, d = e - y, xe = x + d * k;
                side(acc, (bits *)(void *)(acc + wide), x, xe, d * dir, lo, hi);
                y = e; x = xe;
            }
        }
        float *acc = c->acc;
        for (int y = from; y < to; y++, acc += row) {
            bits *seen = (bits *)(void *)(acc + wide); float sum = 0;
            for (int x = touched(seen, 0, w); x < w;) {
                sum += acc[x]; acc[x] = 0;
                float v = sum < 0 ? -sum : sum; int e = touched(seen, x + 1, w);
                unsigned f = v <= 0.01f ? 0 : v >= 0.99f ? a : (unsigned)((float)a * v + 0.5f);
                if (f && e == x + 1) dab(c, c->to + y * c->w + x0 + x, ink, f); else if (f) arc_span(c, y, x0 + x, x0 + e, ink, f);
                x = e;
            }
            acc[w] = acc[w + 1] = 0;
            for (int i = wide; i < row; i++) acc[i] = 0;
        }
    }
}
void arc_poly(struct arc_canvas *c, const float *xy, int n, arc_rgb col, int alpha)
{
    float p[ARC_POLY_MAX * 2];
    if (n < 3 || n > ARC_POLY_MAX) return;
    for (int i = 0; i < 2 * n; i++) p[i] = xy[i] * c->k;
    arc_polygon(c, p, n, col, alpha32(alpha));
}
/* the outline of an oval, or of a part of it, m + 1 points; back: the other way round */
static float *around(float *p, float x, float y, float rx, float ry, float from, float to, int m, int back)
{
    for (int i = 0; i <= m; i++) { float t = arc_lerp(from, to, (float)(back ? m - i : i) / (float)m); *p++ = x + rx * arc_sin(t); *p++ = y - ry * arc_cos(t); }
    return p;
}
static int corners(float r, float turns) { return imax(imin((int)((10 + arc_sqrt(r) * 6) * turns), 62), 3); }      /* never more than 0.2 pixels off up to a radius of 150 */
/* ---- ovals and hoops, row by row: where the outline crosses the row's upper and lower side, by one root each, and between
 * the two a straight piece (some, where the outline is flat). What a pixel is covered is then exact. ---- */
struct piece { float h, l0, l1, r0, r1; };                      /* a part of a row, h high: the left side runs from l0 to l1, the right one from r0 to r1 */
static inline float past(float lo, float hi, float x)          /* how much of pixel x lies right of a side that runs from lo to hi */
{
    if (hi <= x) return 1;
    if (lo >= x + 1) return 0;
    float w = hi - lo, a = x > lo ? x - lo : 0, b = x + 1 < hi ? x + 1 - lo : w;
    return w < 1e-3f ? cover(x + 1 - lo) : (0.5f * (b * b - a * a) + (x + 1 > hi ? (x + 1 - hi) * w : 0)) / w;
}
/* how much of pixel x the pieces cover; side -1: only their left sides are near it, 1: only their right ones, 0: both */
static inline float filled_by(const struct piece *p, int n, float x, int side)
{
    float s = 0;
    for (; n > 0; n--, p++) s += p->h * (side < 0 ? past(p->l0, p->l1, x) : side > 0 ? 1 - past(p->r0, p->r1, x) : past(p->l0, p->l1, x) - past(p->r0, p->r1, x));
    return s;
}
static int pieces(struct piece *p, float x, float y, float rx, float ry, int row)      /* of an oval in this row; 0 = it is not in it */
{
    float t = (float)row > y - ry ? (float)row : y - ry, b = (float)(row + 1) < y + ry ? (float)(row + 1) : y + ry; if (!(b > t)) return 0;
    float u = (t - y) / ry, v = (b - y) / ry, w0 = u * u < 1 ? rx * arc_sqrt(1 - u * u) : 0, w1 = v * v < 1 ? rx * arc_sqrt(1 - v * v) : 0, d = w1 > w0 ? w1 - w0 : w0 - w1; int n = d < 2 ? 1 : d < 5 ? 2 : 4;
    for (int i = 0; i < n; i++) {
        float w = w1, h = (b - t) / (float)n;
        if (i + 1 < n) { v = (t + h * (float)(i + 1) - y) / ry; w = v * v < 1 ? rx * arc_sqrt(1 - v * v) : 0; }
        float lo = w < w0 ? w : w0, hi = w < w0 ? w0 : w; p[i] = (struct piece){ h, x - hi, x - lo, x + lo, x + hi }; w0 = w;
    }
    return n;
}
static void bounds(const struct piece *p, int n, int *o)       /* left side from o[0] to o[1], right one from o[2] to o[3], outside */
{
    float l0 = p->l0, l1 = p->l1, r0 = p->r0, r1 = p->r1;
    for (; --n > 0;) { p++; if (p->l0 < l0) l0 = p->l0; if (p->l1 > l1) l1 = p->l1; if (p->r0 < r0) r0 = p->r0; if (p->r1 > r1) r1 = p->r1; }
    o[0] = down(l0); o[1] = up(l1); o[2] = down(r0); o[3] = up(r1);
}
static void round_row(struct arc_canvas *c, int y, int x0, int x1, const struct piece *o, int no, const struct piece *n, int nn, uint32_t ink, unsigned a, int side)
{
    x0 = imax(x0, c->x0); x1 = imin(x1, c->x1);
    for (; x0 < x1; x0++) { float v = filled_by(o, no, (float)x0, side) - filled_by(n, nn, (float)x0, side); if (v > 0.01f) edge(c, x0, y, ink, a, v > 0.99f ? 1 : v); }
}
static void round_shape(struct arc_canvas *c, float x, float y, float rx, float ry, float ix, float iy, float top, arc_rgb col, unsigned a)      /* ix 0: no hole; nothing above top */
{
    struct piece o[4], n[4]; int to = imin(up(y + ry), c->y1), e[4], g[4]; uint32_t ink = spread(to565(col)); if (!a) return;
    for (int r = imax(down(y - ry > top ? y - ry : top), c->y0); r < to; r++) {
        int no = pieces(o, x, y, rx, ry, r), nn = ix > 0 && iy > 0 ? pieces(n, x, y, ix, iy, r) : 0; if (!no) continue;
        bounds(o, no, e);
        if (nn) {
            bounds(n, nn, g); if (n[0].h * (float)nn < 0.999f) g[2] = g[1];      /* the hole starts or ends in this row */
            if (g[1] < g[2]) { round_row(c, r, e[0], g[1], o, no, n, nn, ink, a, -1); round_row(c, r, g[2], e[3], o, no, n, nn, ink, a, 1); continue; }
        }
        if (nn || e[1] >= e[2]) {                              /* no gap and no solid part: left sides up to the middle, right ones from there */
            int m = down(x);
            round_row(c, r, e[0], m, o, no, n, nn, ink, a, -1); round_row(c, r, imax(m, e[0]), m + 1, o, no, n, nn, ink, a, 0); round_row(c, r, m + 1, e[3], o, no, n, nn, ink, a, 1);
            continue;
        }
        round_row(c, r, e[0], e[1], o, no, n, 0, ink, a, -1); arc_span(c, r, e[1], e[2], ink, (unsigned)((float)a * o[0].h * (float)no + 0.5f)); round_row(c, r, e[2], e[3], o, no, n, 0, ink, a, 1);
    }
}
void arc_oval(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int alpha)
{
    x *= c->k; y *= c->k; rx *= c->k; ry *= c->k;
    if (!sane(x) || !sane(y) || !(rx > 0.2f && rx < 3000 && ry > 0.2f && ry < 3000)) return;
    round_shape(c, x, y, rx, ry, 0, 0, -4000, col, alpha32(alpha));
}
void arc_rim(struct arc_canvas *c, float x, float y, float rx, float ry, float h, arc_rgb col, int alpha)
{
    x *= c->k; y *= c->k; rx *= c->k; ry *= c->k; h *= c->k;
    if (sane(x) && sane(y) && h > 0 && h < 200 && rx > 0.2f && rx < 3000 && ry > 0.2f && ry < 3000) round_shape(c, x, y + h, rx, ry, 0, 0, y, col, alpha32(alpha));
}
static void hoop(struct arc_canvas *c, float x, float y, float rx, float ry, float width, float from, float to, arc_rgb col, int alpha)
{
    float p[ARC_POLY_MAX * 2]; x *= c->k; y *= c->k; rx *= c->k; ry *= c->k; width *= c->k;
    if (!sane(x) || !sane(y) || !(rx > 0.2f && rx < 3000 && ry > 0.2f && ry < 3000 && width > 0 && width < 3000) || !(to > from)) return;
    if (width < 1) { alpha = (int)((float)imin(alpha, 255) * width); width = 1; }
    if (to > from + 1) to = from + 1;
    float h = width / 2, ix = rx > h ? rx - h : 0, iy = ry > h ? ry - h : 0;
    if (to - from > 0.99999f) { round_shape(c, x, y, rx + h, ry + h, ix, iy, -4000, col, alpha32(alpha)); return; }
    int m = corners((rx > ry ? rx : ry) + h, to - from);
    around(around(p, x, y, rx + h, ry + h, from, to, m, 0), x, y, ix, iy, from, to, m, 1);
    arc_polygon(c, p, 2 * m + 2, col, alpha32(alpha));
}
void arc_hoop(struct arc_canvas *c, float x, float y, float rx, float ry, float width, arc_rgb col, int alpha) { hoop(c, x, y, rx, ry, width, 0, 1, col, alpha); }
void arc_ring(struct arc_canvas *c, float x, float y, float r, float width, arc_rgb col, int alpha) { hoop(c, x, y, r, r, width, 0, 1, col, alpha); }
void arc_arc(struct arc_canvas *c, float x, float y, float r, float width, float from, float to, arc_rgb col, int alpha)
{
    if (from > -1000 && from < 1000 && to > -1000 && to < 1000) hoop(c, x, y, r, r, width, from, to, col, alpha);
}
void arc_line(struct arc_canvas *c, float x0, float y0, float x1, float y1, float width, arc_rgb col, int alpha)
{
    x0 *= c->k; y0 *= c->k; x1 *= c->k; y1 *= c->k; width *= c->k;
    float dx = x1 - x0, dy = y1 - y0, len = arc_sqrt(dx * dx + dy * dy);
    if (!(len > 1e-3f) || !(width > 0 && width < 3000)) return;
    if (width < 1) { alpha = (int)((float)imin(alpha, 255) * width); width = 1; }
    dx *= width / 2 / len; dy *= width / 2 / len;
    const float p[8] = { x0 - dy, y0 + dx, x1 - dy, y1 + dx, x1 + dy, y1 - dx, x0 + dy, y0 - dx };
    arc_polygon(c, p, 4, col, alpha32(alpha));
}
/* From x0 .. x1 at the height y0 down to x2 .. x3 at y1: a strip of a track. In whole numbers, one step a row; sides flatter
 * than 45 degrees go the long way. */
void arc_strip(struct arc_canvas *c, float x0, float x1, float y0, float x2, float x3, float y1, arc_rgb col, int alpha)
{
    if (y0 > y1) { float t = y0; y0 = y1; y1 = t; t = x0; x0 = x2; x2 = t; t = x1; x1 = x3; x3 = t; }
    const float p[8] = { x0, y0, x1, y0, x3, y1, x2, y1 };
    x0 *= c->k; x1 *= c->k; y0 *= c->k; x2 *= c->k; x3 *= c->k; y1 *= c->k;
    if (!sane(x0) || !sane(x1) || !sane(y0) || !sane(x2) || !sane(x3) || !sane(y1) || !(y1 > y0)) return;
    float high = y1 - y0, dl = x2 - x0, dr = x3 - x1; if (dl > high || dl < -high || dr > high || dr < -high || x0 > x1 || x2 > x3) { arc_poly(c, p, 4, col, alpha); return; }
    dl /= high; dr /= high; int y = imax(down(y0), c->y0), end = imin(up(y1), c->y1), first = down(y0), last = up(y1) - 1; float at = (float)y + 0.5f - y0; uint32_t ink = spread(to565(col)); unsigned a = alpha32(alpha);
    int32_t l = (int32_t)((x0 + dl * at) * 65536), r = (int32_t)((x1 + dr * at) * 65536), sl = (int32_t)(dl * 65536), sr = (int32_t)(dr * 65536);
    for (uint16_t *line = c->to + y * c->w; y < end; y++, l += sl, r += sr, line += c->w) {
        unsigned b = a; int p0 = l >> 16, p1 = r >> 16;
        if (y == first || y == last) { float s = (float)y > y0 ? (float)y : y0, e = (float)(y + 1) < y1 ? (float)(y + 1) : y1; b = (unsigned)((float)a * (e - s) + 0.5f); }
        if (r <= l || !b) continue;
        if (p0 == p1) { unsigned f = (b * (uint32_t)(r - l) + 32768) >> 16; if (f && p0 >= c->x0 && p0 < c->x1) dab(c, line + p0, ink, f); continue; }
        unsigned f = (b * (65536u - ((uint32_t)l & 65535u)) + 32768) >> 16, g = (b * ((uint32_t)r & 65535u) + 32768) >> 16;
        if (f && p0 >= c->x0 && p0 < c->x1) dab(c, line + p0, ink, f);
        arc_span(c, y, p0 + 1, p1, ink, b);
        if (g && p1 >= c->x0 && p1 < c->x1) dab(c, line + p1, ink, g);
    }
}
static void beam_step(struct arc_canvas *c, uint16_t *line, int across, int32_t lo, int32_t hi, int l0, int l1, uint32_t ink, unsigned a)      /* one step of arc_beam: the pixels from lo to hi (16.16), inside l0 .. l1 */
{
    int p = lo >> 16, q = hi >> 16; unsigned f = (a * (65536u - ((uint32_t)lo & 65535u)) + 32768) >> 16, g = (a * ((uint32_t)hi & 65535u) + 32768) >> 16; uint16_t *at = line + p * across;
    if (f && p >= l0 && p < l1) dab(c, at, ink, f);
    for (p++, at += across; p < q; p++, at += across) if (a && p >= l0 && p < l1) dab(c, at, ink, a);
    if (g && q >= l0 && q < l1) dab(c, at, ink, g);
}
/* A thin straight line for much less than arc_line takes: one step a pixel along its longer side, and in each step the
 * pixels it covers across, whole numbers only. Its ends are cut along the grid, not across the line, so lines that
 * follow each other neither overlap nor leave a gap. */
void arc_beam(struct arc_canvas *c, float x0, float y0, float x1, float y1, float width, arc_rgb col, int alpha)
{
    x0 *= c->k; y0 *= c->k; x1 *= c->k; y1 *= c->k; width *= c->k;
    if (!sane(x0) || !sane(y0) || !sane(x1) || !sane(y1) || !(width > 0 && width < 64)) return;
    if (width < 1) { alpha = (int)((float)imin(alpha, 255) * width); width = 1; }
    float dx = x1 - x0, dy = y1 - y0; int steep = dx * dx <= dy * dy, across = steep ? 1 : c->w, along = steep ? c->w : 1;
    float u0 = steep ? y0 : x0, u1 = steep ? y1 : x1, v0 = steep ? x0 : y0, v1 = steep ? x1 : y1;
    if (u0 > u1) { float t = u0; u0 = u1; u1 = t; t = v0; v0 = v1; v1 = t; }
    unsigned a = alpha32(alpha); if (!(u1 - u0 > 1e-3f) || !a) return;
    int l0 = steep ? c->x0 : c->y0, l1 = steep ? c->x1 : c->y1; float k = (v1 - v0) / (u1 - u0), half = width / 2 * arc_sqrt(1 + k * k), from = (float)(steep ? c->y0 : c->x0), to = (float)(steep ? c->y1 : c->x1);
    if (u0 > from) from = u0;
    if (u1 < to) to = u1;
    if (k > 1e-4f || k < -1e-4f) {                             /* only as long as it is inside across, too */
        float s = u0 + ((float)l0 - half - v0) / k, e = u0 + ((float)l1 + half - v0) / k;
        if (s > e) { float t = s; s = e; e = t; }
        if (s > from) from = s;
        if (e < to) to = e;
    } else if (v0 + half <= (float)l0 || v0 - half >= (float)l1) return;
    if (!(from < to)) return;
    int i = down(from), n = up(to), first = down(u0), last = up(u1) - 1; uint32_t ink = spread(to565(col));
    int32_t step = (int32_t)(k * 65536), h = (int32_t)(half * 65536), v = (int32_t)((v0 + ((float)i + 0.5f - u0) * k) * 65536);
    int m0 = i > first ? i : first + 1, m1 = n <= last ? n : last; uint16_t *line = c->to + i * along;      /* m0 .. m1: all but its two ends */
#define PART(i) ((unsigned)((float)a * (((float)((i) + 1) < u1 ? (float)((i) + 1) : u1) - ((float)(i) > u0 ? (float)(i) : u0)) + 0.5f))
    if (i < m0) { beam_step(c, line, across, v - h, v + h, l0, l1, ink, PART(i)); i++; v += step; line += along; }
    if (!steep && !step && m1 - i >= 8) {                      /* level: row by row, the same pixels */
        int32_t lo = v - h, hi = v + h; int q = hi >> 16;
        arc_span(c, lo >> 16, i, m1, ink, (a * (65536u - ((uint32_t)lo & 65535u)) + 32768) >> 16);
        for (int p = (lo >> 16) + 1; p < q; p++) arc_span(c, p, i, m1, ink, a);
        arc_span(c, q, i, m1, ink, (a * ((uint32_t)hi & 65535u) + 32768) >> 16);
        line += (m1 - i) * along; i = m1;
    }
    const uint32_t over = ink * a + 0x02008010u, un = 32 - a;
    for (; i < m1; i++, v += step, line += along) {
        int32_t lo = v - h, hi = v + h; int p = lo >> 16, q = hi >> 16;
        if (p < l0 || q >= l1 || c->al || p == q) { beam_step(c, line, across, lo, hi, l0, l1, ink, a); continue; }
        uint16_t *at = line + p * across;
        *at = mix565(*at, ink, (a * (65536u - ((uint32_t)lo & 65535u)) + 32768) >> 16); at += across;
        for (; ++p < q; at += across) *at = pack(((spread(*at) * un + over) >> 5) & SPREAD);
        *at = mix565(*at, ink, (a * ((uint32_t)hi & 65535u) + 32768) >> 16);
    }
    if (i < n) beam_step(c, line, across, v - h, v + h, l0, l1, ink, PART(i));
#undef PART
}
/* Both edges of a line of n points, half its width to each side: o[0 ..] one side, o[from the end] the other, so the
 * whole is one outline. Corners keep the width (at most 2.5 times as far out at a sharp one). */
static void edges(const float *p, int n, float w0, float w1, int closed, float *o)
{
    for (int i = 0; i < n; i++) {
        const float *q = p + 2 * i, *a = i ? q - 2 : closed ? p + 2 * (n - 2) : q, *b = i < n - 1 ? q + 2 : closed ? p + 2 : q;
        float ax = q[0] - a[0], ay = q[1] - a[1], bx = b[0] - q[0], by = b[1] - q[1], la = arc_sqrt(ax * ax + ay * ay), lb = arc_sqrt(bx * bx + by * by), half = arc_lerp(w0, w1, (float)i / (float)(n - 1)) / 2;
        if (!(la > 1e-4f)) { ax = bx; ay = by; la = lb; }
        if (!(lb > 1e-4f)) { bx = ax; by = ay; lb = la; }
        if (!(la > 1e-4f)) { ax = bx = 1; ay = by = 0; la = lb = 1; }
        ax /= la; ay /= la; bx /= lb; by /= lb;
        float nx = -(ay + by), ny = ax + bx, l2 = nx * nx + ny * ny, k;                        /* its length is 2 cos(half the bend) */
        if (l2 <= 0.16f) { nx = -ay; ny = ax; k = half; }      /* it turns back on itself */
        else { k = 2 * half / l2; if (k * arc_sqrt(l2) > 2.5f * half) k = 2.5f * half / arc_sqrt(l2); }
        o[2 * i] = q[0] + nx * k; o[2 * i + 1] = q[1] + ny * k;
        o[2 * (2 * n - 1 - i)] = q[0] - nx * k; o[2 * (2 * n - 1 - i) + 1] = q[1] - ny * k;
    }
}
void arc_stroke(struct arc_canvas *c, const float *p, int n, float width, arc_rgb col, unsigned a)
{
    float q[60], o[ARC_POLY_MAX * 2];
    if (n < 2 || n > 30) return;
    memcpy(q, p, sizeof *p * 2 * (size_t)n);
    int closed = n > 3 && p[0] == p[2 * n - 2] && p[1] == p[2 * n - 1];
    for (int i = 0; !closed && i < 2; i++) {                   /* square ends: half the width longer */
        float *e = i ? q + 2 * (n - 1) : q; const float *f = i ? p + 2 * (n - 2) : p + 2; float dx = e[0] - f[0], dy = e[1] - f[1], l = arc_sqrt(dx * dx + dy * dy);
        if (l > 1e-4f) { e[0] += dx / l * width / 2; e[1] += dy / l * width / 2; }
    }
    edges(q, n, width, width, closed, o);
    arc_polygon(c, o, 2 * n, col, a);
}
void arc_ribbon(struct arc_canvas *c, const float *xy, int n, float w0, float w1, arc_rgb col, int alpha)
{
    float o[ARC_POLY_MAX * 2];
    if (n < 2 || n > 60) return;
    edges(xy, n, w0, w1, 0, o);
    for (int i = 0; i < 4 * n; i++) o[i] *= c->k;
    arc_polygon(c, o, 2 * n, col, alpha32(alpha));
}
