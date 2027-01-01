/* gal_place.c -- ExtendRR: GALAXY, where the islands and their songs lie (gal.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * HARMONIC is the key wheel: an island for each number, 12 at the top, and from the middle outwards slower to faster. The others get an area
 * by their number of songs. The largest comes first, each takes the free place nearest to where it belongs, out of a fixed grid of places; if
 * one finds none, all become smaller and it starts again. Inside, the songs stand on a spiral, sorted by two things from left to right
 * and from below upwards. Whole numbers only.
 */
#include <string.h>
#include "gal.h"

#define LAND 34                                  /* percent of the map that is land, at most */
#define FEW  176u                                /* fewer songs than this: each has as much room as there is, and the groups go up and down in turn. Three songs fill the sky too */
#define ALONE 900                                /* .. but one or two songs are no larger island than this */
#define SIDE 130                                 /* free at the edges */
#define FOOT 170                                 /* below, where a line of text is */
#define SEA  150                                 /* and between two islands */
#define GRID 100
#define WX(v) ((v) * 217 / 256)                  /* an island is wider than it is high: 1.18 to 1 */
#define WY(v) ((v) * 302 / 256)
#define OUT_X(v) ((v) * 302 / 256)
#define OUT_Y(v) ((v) * 217 / 256)

/* ---------------------------------- the wheel ------------------------------- */
static void wheel(gal *g, const uint32_t *fast)
{
    const int rx = GAL_W / 2 - SIDE, ry = GAL_H / 2 - SIDE; uint32_t seen[GAL_ISLES][2]; const uint32_t most = g->n > 1 ? g->n - 1 : 1;
    const int stars = g->look == GAL_STARS; const uint32_t in = stars ? 300 : 410;           /* the slowest: so far from the middle */
    memset(seen, 0, sizeof seen);
    for (uint32_t i = 0; i < g->n; i++) g->a[i] = (gal_key){ fast[i], i };
    gal_sort(g->a, g->n);
    for (uint32_t j = 0; j < g->n; j++) {
        gal_song *s = &g->song[g->a[j].i]; gal_isle *o = &g->isle[s->isle]; const int none = s->key < 0, b = !none && s->key & 1; const uint32_t k = seen[s->isle][b]++;
        uint32_t turn, r;                        /* r: of 1024 */
        if (none) { turn = (uint32_t)(((uint64_t)k * 1640531527u) >> 16); const uint32_t most_r = 28 * gal_root(o->n * 16) / 4, far = most_r > 230 ? 230 : most_r; r = far * gal_root((2 * k + 1) * 512 / o->n) / 32; }
        else {
            const uint32_t side = (k * 40503u & 65535) * 1720 >> 16;                      /* 9.5 degrees to each side, evenly filled */
            turn = (uint32_t)(s->key / 2 + 1) * 65536 / 12 + (b ? 130 + side : 0u - 130 - side);
            r = s->bpm ? in + (1024 - in) * fast[g->a[j].i] / most : stars ? 270 : 360;
            if (stars) turn += (r - in) * 16;      /* the arms of one galaxy */
        }
        s->x = (int16_t)(GAL_W / 2 + (int)(r * (uint32_t)rx >> 10) * gal_sin(turn) / 32767); s->y = (int16_t)(GAL_H / 2 - (int)(r * (uint32_t)ry >> 10) * gal_cos(turn) / 32767);
    }
    for (int k = 0; k < g->isles; k++) {
        gal_isle *o = &g->isle[k]; const uint32_t nr = o->gap, turn = (nr + 1) * 65536 / 12 + (stars ? (740 - in) * 16 : 0);
        o->x = GAL_W / 2 + (nr < 12 ? rx * 72 / 100 * gal_sin(turn) / 32767 : 0); o->y = GAL_H / 2 - (nr < 12 ? ry * 72 / 100 * gal_cos(turn) / 32767 : 0);
        o->r = nr < 12 ? 400 : 300; o->gap = gal_root(nr < 12 ? 520000u / o->n : 12000u);
    }
}

/* ------------------------------- alike or not ------------------------------- */
static uint32_t g_like[GAL_ISLES][GAL_ISLES];
static void likeness(const gal *g)               /* playlists that two islands share, and steps from one to the other in HISTORY */
{
    memset(g_like, 0, sizeof g_like);
    for (uint32_t i = 0; i < g->lib.lists; i++) {
        const pick_list *p = &g->lib.list[i]; uint32_t of[GAL_ISLES] = { 0 };
        if (p->n * 4 > g->n * 3) continue;
        for (uint32_t e = 0; e < p->n; e++) of[g->song[g->lib.entry[p->first + e]].isle]++;
        for (int a = 0; a < g->isles; a++) for (int b = a + 1; of[a] && b < g->isles; b++) { const uint32_t v = of[a] < of[b] ? of[a] : of[b]; g_like[a][b] += v; g_like[b][a] += v; }
    }
    for (uint32_t i = 0; i + 1 < g->hists; i++) if (g->hist[i] != GAL_END && g->hist[i + 1] != GAL_END) {
        const int a = g->song[g->hist[i]].isle, b = g->song[g->hist[i + 1]].isle;
        if (a != b) { g_like[a][b] += 2; g_like[b][a] += 2; }
    }
}

/* ------------------------------ islands on the sea -------------------------- */
static void wanted(const gal *g, const uint32_t *fast, int k, const uint8_t *placed, int32_t *x, int32_t *y)     /* where island k belongs */
{
    uint32_t a = 0, b = 0, n = 0, w = 0, sx = 0, sy = 0; const uint32_t most = g->n > 1 ? g->n - 1 : 1;
    for (uint32_t i = 0; i < g->n; i++) if (g->song[i].isle == k) { n++; if (g->by == GAL_SOUND) { a += g->song[i].rank[0]; b += g->song[i].rank[1]; } else a += g->n < FEW ? (2 * fast[i] + 1) * 255 / (2 * g->n) : fast[i] * 255 / most; }
    *x = GAL_W / 2; *y = GAL_H / 2;
    if (g->isle[k].kind == GI_UNKNOWN) { *x = GAL_W; *y = GAL_H; return; }                     /* what is not known is put in the corner */
    if (g->by == GAL_SOUND) { *x = (int32_t)(a / n * GAL_W / 255); *y = GAL_H - (int32_t)(b / n * GAL_H / 255); return; }
    for (int j = 0; j < g->isles; j++) if (placed[j] && g_like[k][j]) {      /* beside those it shares the most with */
        const uint32_t v = g_like[k][j] > 4000 ? 4000 : g_like[k][j];
        w += v; sx += v * (uint32_t)g->isle[j].x / 64; sy += v * (uint32_t)g->isle[j].y / 64;
    }
    if (w) { *x = (int32_t)(sx / w * 64); *y = (int32_t)(sy / w * 64); }
    if (g->by == GAL_GENRE) *x = (int32_t)(a / n * GAL_W / 255);             /* slower to faster */
    if (g->n < FEW && g->isles > 2) { int row = 0; for (int j = 0; j < g->isles; j++) row += placed[j]; *y = row % 3 == 0 ? GAL_H / 2 : row % 3 == 1 ? GAL_H / 5 : GAL_H * 4 / 5; }
}
static int settle(gal *g, const uint32_t *fast, uint32_t area)               /* 1 = each has found a place */
{
    uint8_t placed[GAL_ISLES] = { 0 };
    for (int k = 0; k < g->isles; k++) { gal_isle *o = &g->isle[k]; o->r = (int32_t)gal_root(o->n * area / 22 * 7); if (o->n < 3 && o->r > ALONE) o->r = ALONE; }
    for (int turn = 0; turn < g->isles; turn++) {
        int k = -1; int32_t tx, ty, bx = -1, by = 0; uint32_t best = 0xffffffffu;
        for (int j = 0; j < g->isles; j++) if (!placed[j] && (k < 0 || g->isle[j].kind < g->isle[k].kind || (g->isle[j].kind == g->isle[k].kind && g->isle[j].n > g->isle[k].n))) k = j;
        gal_isle *o = &g->isle[k]; const int32_t hx = OUT_X(o->r) + SIDE, hy = OUT_Y(o->r) + SIDE;
        wanted(g, fast, k, placed, &tx, &ty);
        for (int32_t y = hy; y <= GAL_H - hy - FOOT + SIDE; y += GRID) for (int32_t x = hx; x <= GAL_W - hx; x += GRID) {
            const int32_t dx = WX(x - tx), dy = WY(y - ty); const uint32_t d = (uint32_t)(dx * dx + dy * dy); int free = d < best;
            for (int j = 0; free && j < g->isles; j++) if (placed[j]) {
                const int32_t ex = WX(x - g->isle[j].x), ey = WY(y - g->isle[j].y), need = o->r + g->isle[j].r + SEA;
                free = ex * ex + ey * ey >= need * need;
            }
            if (free) { best = d; bx = x; by = y; }
        }
        if (bx < 0) return 0;
        o->x = bx; o->y = by; placed[k] = 1;
    }
    return 1;
}

/* ------------------------------ songs on an island -------------------------- */
static void slot(int stars, uint32_t i, uint32_t n, int32_t r, int32_t *x, int32_t *y)
{
    if (stars) {                                 /* a dense middle, and two arms that leave it and grow thin */
        const uint32_t s = (2 * i + 1) * 32768 / n, root = gal_root(s * 65535u), p = root / 2 + s / 2;         /* how far out, 65536 = the edge */
        const uint32_t turned = (i & 1) * 32768 + p * 3 / 4 + (uint32_t)r * 977; const int side = (int)(i * 40503u & 65535) - 32768;
        const int wide = p < 20000 ? 256 : 256 - (int)(p - 20000) * 170 / 45536;                               /* of 256: all around in the middle, a third of it at the edge */
        const uint32_t turn = turned + (uint32_t)(side / 2 * wide / 256); const int32_t d = (int32_t)((uint32_t)r * (p >> 4) >> 12);
        *x = OUT_X(d * gal_cos(turn) / 32767); *y = OUT_Y(d * gal_sin(turn) / 32767);
        return;
    }
    const uint32_t turn = (uint32_t)(((uint64_t)i * 1640531527u) >> 16), far = gal_root((uint32_t)((uint64_t)(uint32_t)(r * r) * (2 * i + 1) / (2 * n)));
    *x = OUT_X((int32_t)far * gal_cos(turn) / 32767); *y = OUT_Y((int32_t)far * gal_sin(turn) / 32767);
}
/* v[0 .. n) by its key in chunks: each chunk then by the second key */
static void sorted_in(gal_key *v, uint32_t n, uint32_t per, uint32_t (*second)(const void *a, uint32_t i), const void *a)
{
    gal_sort(v, n);
    for (uint32_t c = 0; c < n; c += per) {
        const uint32_t m = n - c < per ? n - c : per;
        for (uint32_t j = c; j < c + m; j++) v[j].k = second(a, v[j].i);
        gal_sort(v + c, m);
    }
}
struct on { const gal *g; const uint32_t *fast; const gal_isle *o; };
static uint32_t up_of_song(const void *a, uint32_t i)        /* small = at the top */
{
    const struct on *q = a; const gal_song *s = &q->g->song[i];
    if (q->g->by == GAL_SOUND) return 255u - s->rank[1];
    if (q->g->by == GAL_SETS && q->o->list) return 0x7fffffffu - q->fast[i];
    return (uint32_t)(s->key + 1);
}
static uint32_t up_of_slot(const void *a, uint32_t i) { const struct on *q = a; int32_t x, y; slot(q->g->look == GAL_STARS, i, q->o->n, q->o->r, &x, &y); return (uint32_t)(y + 0x10000); }
static void people(gal *g, const uint32_t *fast)
{
    const int stars = g->look == GAL_STARS;
    for (int k = 0; k < g->isles; k++) {
        gal_isle *o = &g->isle[k]; const struct on q = { g, fast, o }; const int off = o->gap > 200 ? 200 : (int)o->gap; uint32_t n = 0, per = gal_root(o->n * 100 / 118 + 1);
        if (!per) per = 1;
        for (uint32_t i = 0; i < g->n; i++) if (g->song[i].isle == k) { g->a[n] = (gal_key){ g->by == GAL_SOUND ? g->song[i].rank[0] : fast[i], i }; n++; }
        if (g->by == GAL_SETS && o->list) {      /* as they stand in the list; one that is not in it comes last */
            const pick_list *p = &g->lib.list[o->list - 1];
            for (uint32_t j = 0; j < n; j++) g->a[j].k = p->n;
            for (uint32_t j = 0, e = 0; j < n; j++, e = 0) { while (e < p->n && g->lib.entry[p->first + e] != g->a[j].i) e++; g->a[j].k = e; }
        }
        sorted_in(g->a, n, per, up_of_song, &q);
        for (uint32_t i = 0; i < n; i++) { int32_t x, y; slot(stars, i, n, o->r, &x, &y); g->b[i] = (gal_key){ (uint32_t)(x + 0x10000), i }; }
        sorted_in(g->b, n, per, up_of_slot, &q);
        for (uint32_t i = 0; i < n; i++) {
            gal_song *s = &g->song[g->a[i].i]; int32_t x, y;
            slot(stars, g->b[i].i, n, o->r, &x, &y); if (n == 1 && g->n < FEW) x = y = 0;
            x += o->x; y += o->y;
            x += ((int)gal_noise(x * 2, y * 2) - 128) * off / 400; y += ((int)gal_noise(x * 2 + 9000, y * 2) - 128) * off / 400;       /* a spiral nobody sees */
            s->x = (int16_t)x; s->y = (int16_t)y;
        }
    }
}
static void on_axes(gal *g)                      /* SOUND without islands: every song where its two numbers say */
{
    uint32_t none = 0, all = 0;
    for (uint32_t i = 0; i < g->n; i++) all += g->song[i].sound != SND_BANDS && g->song[i].sound != SND_LEVEL;
    for (uint32_t i = 0; i < g->n; i++) {
        gal_song *s = &g->song[i]; const uint32_t j = i * 40503u & 65535, k = i * 25717u & 65535;
        if (s->sound == SND_BANDS || s->sound == SND_LEVEL) {                /* within its 255th of the axis; equal ones are apart */
            s->x = (int16_t)(200 + ((uint32_t)s->rank[0] * 65536 + j) / 256 * (GAL_W - 400) / 65536); s->y = (int16_t)(GAL_H - 260 - ((uint32_t)s->rank[1] * 65536 + k) / 256 * (GAL_H - 400) / 65536);
        } else { s->x = (int16_t)(200 + (2 * none + 1) * (GAL_W - 400) / (2 * all)); s->y = GAL_H - 60; none++; }       /* not known: along the foot */
    }
}

void gal_place(gal *g)
{
    uint32_t *fast = g->order;                   /* room: gal_centre makes the order again */
    if (!g->n) return;
    for (uint32_t i = 0; i < g->n; i++) g->a[i] = (gal_key){ g->song[i].bpm, i };
    gal_sort(g->a, g->n);
    for (uint32_t i = 0; i < g->n; i++) fast[g->a[i].i] = i;                 /* its place among all by tempo */
    if (g->by == GAL_HARMONIC) { wheel(g, fast); return; }
    uint32_t area = GAL_W / 10 * GAL_H / 10 * LAND / g->n;
    likeness(g);
    while (!settle(g, fast, area) && area > 40) area = area * 5 / 6;
    for (int k = 0; k < g->isles; k++) g->isle[k].gap = gal_root(area);
    for (int k = 0; k < g->isles; k++) {         /* from left to right five colours on each time, so that two side by side are not alike */
        int before = 0; for (int j = 0; j < g->isles; j++) before += g->isle[j].x < g->isle[k].x || (g->isle[j].x == g->isle[k].x && j < k);
        g->isle[k].hue = (uint8_t)(before * 5 % 12);
    }
    if (g->axes) on_axes(g); else people(g, fast);
    for (uint32_t i = 0; i < g->n; i++) {        /* more songs than the map has room for: a group without a place lies at the edge, never beside the map */
        gal_song *s = &g->song[i];
        s->x = (int16_t)(s->x < 0 ? 0 : s->x >= GAL_W ? GAL_W - 1 : s->x); s->y = (int16_t)(s->y < 0 ? 0 : s->y >= GAL_H ? GAL_H - 1 : s->y);
    }
}
void gal_map(gal *g, int by, int look)
{
    g->look = look; g->axes = look == GAL_TITLES && by == GAL_SOUND;
    gal_isles(g, by); if (look != GAL_ROWS) gal_place(g); else g->levels = 1;            /* rows: gal_board.c, once it is known what plays */
    g->orders = 0;
}
