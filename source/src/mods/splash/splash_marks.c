/* splash_marks.c -- ExtendRR: what of the start animation's picture is another one than on the plane (splash_draw.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The way to the plane is the dear part: 768 KB for all of it, some 4 ms on the player. From one picture to the next a quarter of that
 * changes, so every row has a bit for each four pixels, and only those are put together and copied. Nothing is compared with what is on
 * the plane, which would cost as much: s->was says what the last picture was made of. A bit too many costs a little, one too few would
 * leave something standing (tests/host_splash_test.c, "each picture is whole").
 */
#include <string.h>
#include "splash_draw.h"

static void span(uint32_t *m, int x0, int x1)    /* the pixels x0 .. x1 - 1 of a row */
{
    int a = (x0 < 0 ? 0 : x0) >> 2;
    const int b = ((x1 > SPD_W ? SPD_W : x1) + 3) >> 2;
    while (a < b) {
        const int at = a & 31, n = b - a < 32 - at ? b - a : 32 - at;
        m[a >> 5] |= (n == 32 ? ~0u : (1u << n) - 1) << at; a += n;
    }
}
static void area(spd *s, int x0, int y0, int x1, int y1)
{
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < SPD_H; y++) span(s->news[y], x0, x1);
}

/* The light along the axis: a pixel changes when its step does, and with the dither most do not. s->steps counts how often four pixels have
 * changed on the way up to a strength; as they only get lighter, the same count is the same four. The left half is the right one, seen from the middle */
static void light(spd *s, int now, int was)
{
    if (now == was) return;
    for (int v = 0; v < SPD_GLOW; v++) {         /* the row v above the axis and the one v below it */
        const int f = sp_glow(now, SPD_AXIS - v), g = sp_glow(was, SPD_AXIS - v);
        if (f == g) continue;
        const int up = SPD_AXIS - v, down = SPD_AXIS + v; const uint8_t (*a)[256] = s->steps[up & 7], (*b)[256] = s->steps[down & 7];
        uint32_t *m = s->news[up], *n = s->news[down];
        for (int i = 0; i < SPD_W / 8; i++) {
            const int k = f * s->fall[i] >> 12, l = g * s->fall[i] >> 12, j = SPD_W / 4 - 1 - i, odd = i & 1;
            if (k == l) continue;
            m[i >> 5] |= (uint32_t)(a[odd][k] != a[odd][l]) << (i & 31); m[j >> 5] |= (uint32_t)(a[!odd][k] != a[!odd][l]) << (j & 31);
            n[i >> 5] |= (uint32_t)(b[odd][k] != b[odd][l]) << (i & 31); n[j >> 5] |= (uint32_t)(b[!odd][k] != b[!odd][l]) << (j & 31);
        }
    }
}
/* The glint over the two R */
static void glint(spd *s, int at)
{
    if (!at) return;
    for (int j = 0; j < MARK_H; j++) { const int mid = at - 68 + (j * 700 >> 10), a = mid - 21 > MARK_RR ? mid - 21 : MARK_RR; if (mid + 22 > a) span(s->news[SPD_MY + j], SPD_MX + a, SPD_MX + mid + 22); }
}
static void playhead(spd *s, int head, int k)
{
    const int cx = SPD_MX + head / 16;
    if (k) area(s, cx - SPD_HALO, SPD_AXIS - SPD_TALL, cx + SPD_HALO + 2, SPD_AXIS + SPD_TALL + 1);
}

/* ---- columns ---- */
static uint32_t with(uint32_t h, uint32_t v) { h = (h ^ v) * 0x9e3779b1u; return h ^ h >> 15; }
static uint32_t number(const spd *s, int x)      /* all that a column's pixels come from, in one number */
{
    const int is = s->is[x], over = s->over[x];
    if (!is) return 1;
    uint32_t h = with((uint32_t)(is | over << 8 | s->ow[x] << 16) | (uint32_t)s->cov[x] << 24, (uint32_t)(uint16_t)s->top[x] | (uint32_t)(uint16_t)s->bot[x] << 16);
    h = with(h, (uint32_t)(uint16_t)s->high[x] | (uint32_t)(uint16_t)s->sx[x] << 16); h = with(h, (uint32_t)(uint16_t)s->bar[x] | (uint32_t)(uint16_t)s->col[x] << 16);
    if (is <= SPD_PIC2 || (over && over <= SPD_PIC2)) h = with(with(h, (uint32_t)s->pos[x]), (uint32_t)s->stp[x]);
    if (is == SPD_WAVE || over == SPD_WAVE) h = with(with(h, (uint32_t)s->wk[x]), (uint32_t)s->wstep[x]);
    if (is == SPD_BLUE || over == SPD_BLUE) h = with(with(h, (uint32_t)s->ip[x]), (uint32_t)s->istep[x]);
    for (int i = 0; i < s->n[x]; i++) { const spd_edge e = s->part[x][i]; h = with(h, (uint32_t)(uint16_t)e.at | (uint32_t)e.soft << 16 | (uint32_t)e.ink << 24); }
    return h;
}
static void columns(spd *s)
{
    spd_seen *n = s->now; const spd_seen *w = s->was;
    for (int i = 0; i < SPD_W / 4; i++) {
        uint32_t h = 0; int top = SPD_H, bot = -1;
        for (int x = i * 4; x < i * 4 + 4; x++) {
            h = with(h, number(s, x));
            if (!s->is[x]) continue;
            if (s->top[x] < top) top = s->top[x];
            if (s->bot[x] > bot) bot = s->bot[x];
            if (s->is[x] <= SPD_PIC2 || (s->over[x] && s->over[x] <= SPD_PIC2)) s->shows[i >> 5] |= 1u << (i & 31);
        }
        n->col[i] = h; n->top[i] = (int16_t)(top < 0 ? 0 : top); n->bot[i] = (int16_t)(bot >= SPD_H ? SPD_H - 1 : bot);
    }
    for (int k = 0; k < SPD_MARKS; k++) {        /* 32 of them at once where all are there and new, then what sticks out */
        const int a = k * 32, b = a + 32 < SPD_W / 4 ? a + 32 : SPD_W / 4; int from = 0, to = SPD_H - 1;
        for (int i = a; i < b; i++) {
            if (n->col[i] == w->col[i]) { to = -1; break; }
            const int t = n->top[i] < w->top[i] ? n->top[i] : w->top[i], e = n->bot[i] > w->bot[i] ? n->bot[i] : w->bot[i];
            if (t > from) from = t;
            if (e < to) to = e;
        }
        const uint32_t all = b - a == 32 ? ~0u : (1u << (b - a)) - 1;
        if (from > to) { from = SPD_H; to = SPD_H - 1; }
        for (int y = from; y <= to; y++) s->news[y][k] |= all;
        for (int i = a; i < b; i++) {
            if (n->col[i] == w->col[i]) continue;
            const int t = n->top[i] < w->top[i] ? n->top[i] : w->top[i], e = n->bot[i] > w->bot[i] ? n->bot[i] : w->bot[i]; const uint32_t bit = 1u << (i & 31);
            for (int y = t; y <= e && y < from; y++) s->news[y][k] |= bit;
            for (int y = to + 1 > t ? to + 1 : t; y <= e; y++) s->news[y][k] |= bit;
        }
    }
}

/* ---- points ---- */
static void points(spd *s)
{
    const spd_seen *n = s->now, *w = s->was; uint32_t of[8][SPD_MARKS] = { { 0 } }, name[SPD_MARKS] = { 0 }; int any = 0;
    for (int r = 0; r < 8; r++) for (int i = 0; i < SPD_W / 8; i++) if (n->eighth[r][i] != w->eighth[r][i]) of[r][i >> 4] |= 3u << (i & 15) * 2;
    for (int i = 0; i < SPD_W / 8; i++) if (s->shade[i]) s->shows[i >> 4] |= 3u << (i & 15) * 2;
    for (int i = 0; i < MARK_W / 8; i++) if (n->inked[i] != w->inked[i]) { span(name, SPD_MX + i * 8, SPD_MX + i * 8 + 8); any = 1; }
    for (int y = 0; y < SPD_H; y++) for (int k = 0; k < SPD_MARKS; k++) s->news[y][k] |= of[y & 7][k] | n->dots[y][k] | w->dots[y][k];
    if (any) for (int y = SPD_MY; y < SPD_MY + MARK_H; y++) for (int k = 0; k < SPD_MARKS; k++) s->news[y][k] |= name[k];
}

/* s->now is the picture that is made ready, s->was the one before. Then rows *y .. *y + *h - 1 have what is new */
void spd_marks(spd *s, int *y, int *h)
{
    spd_seen *n = s->now; const spd_seen *w = s->was; const int named = s->phase == SPD_NAMED, page = s->kind == SPD_PAGE, dims = s->phase == SPD_DARKENS, cols = !named && !page && !dims && s->kind != SPD_EXPLODE;
    memset(s->news, 0, sizeof s->news); memset(s->shows, 0, sizeof s->shows);
    n->phase = s->phase; n->light = s->light; n->glint = s->glint; n->words = s->words; n->head = s->head; n->headk = s->headk; n->lo = s->lo; n->hi = s->hi; n->dark = s->dark;
    if (s->phase == SPD_DONE) { *y = 0; *h = SPD_H; return; }
    if (cols) columns(s);
    else if (!named && !page && !dims) points(s);
    if (page) spd_page_marks(s);
    else if (dims) { if (n->dark != w->dark) area(s, 0, 0, SPD_W, SPD_H); }
    else if (n->phase != w->phase) area(s, 0, n->lo < w->lo ? n->lo : w->lo, SPD_W, n->hi > w->hi ? n->hi : w->hi);      /* other hands draw it from now on */
    else {
        light(s, n->light, w->light);
        if (n->head != w->head || n->headk != w->headk) { playhead(s, n->head, n->headk); playhead(s, w->head, w->headk); }
    }
    if (n->glint != w->glint) { glint(s, n->glint); glint(s, w->glint); }
    if (n->words != w->words) area(s, SPD_W / 2 - 110, SPD_WORDS - 4, SPD_W / 2 + 110, SPD_WORDS + 28);
    int a = 0, b = SPD_H;
    if (s->phase != SPD_OPENS) {                 /* there also what changes in the next screen itself */
#define NONE(Y) !(s->news[Y][0] | s->news[Y][1] | s->news[Y][2] | s->news[Y][3] | s->news[Y][4] | s->news[Y][5] | s->news[Y][6])
        while (a < b && NONE(a)) a++;
        while (b > a && NONE(b - 1)) b--;
#undef NONE
    }
    if (!cols) a = a / SPD_BIN * SPD_BIN;        /* its strips are the points' */
    *y = a; *h = b - a;
}
