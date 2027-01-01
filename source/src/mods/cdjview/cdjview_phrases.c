/* cdjview_phrases.c -- ExtendRR: CDJ View, the sections of a track: over the next 64 bars, and in the scrolling waveform.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A phrase is as long as the music makes it: 4, 8, 12, 16 bars ... A page begins with one and turns at the last one that
 * begins within its first 32 bars, so at least 32 bars ahead are always there and the picture stands still in between.
 * Where nothing begins for 32 bars it turns after 32.
 *
 * In the scrolling waveform a section has a line where it begins, at the very beat, with its name behind it, and its colour along
 * the lane's edge. The one that plays keeps its name at the lane's start. Without the strip the next one's name waits at the
 * lane's end with the bars to it, until its line comes in and takes it along.
 */
#include "cdjview_int.h"

enum { TURN = AHEAD_BARS / 2, SEAM = 14 };                    /* bars; how far a red line goes into the lane where the two decks meet */

int phr_known(const struct cdjv_deck *k) { return k->have & CDJV_PHRASES && k->have & CDJV_GRID && k->phrases && k->nphrases; }

/* the bar beat b is in, counted from beat i0 (0 .. 3); before it: negative */
static int64_t bar_of(int64_t b, int64_t i0) { return b >= i0 ? (b - i0) / 4 : -((i0 - b + 3) / 4); }

int64_t phr_page(const struct cdjv_deck *k, int64_t i0, int64_t bar)
{
    int64_t at = bar_of(k->phrases[0].beat, i0), next;
    if (bar < at) return bar < 0 ? 0 : bar / TURN * TURN;       /* before the first one: from the track's first bar */
    for (uint32_t i = 1; ; at = next) {
        next = at;
        for (; i < k->nphrases && bar_of(k->phrases[i].beat, i0) <= at + TURN; i++) next = bar_of(k->phrases[i].beat, i0);
        if (next <= at) next = i < k->nphrases ? at + TURN : at + (bar - at) / TURN * TURN + TURN;       /* after the last one all at once */
        if (bar < next) return i < k->nphrases || next - at <= TURN ? at : next - TURN;
    }
}

void phr_resolve(const struct cdjv_deck *k, int64_t at, int64_t beat, int cols, int w, struct ahead_view *v)
{
    const struct cdjv_phrase *p = k->phrases; int64_t next = p[0].beat; uint32_t i, n = k->nphrases;
    v->real = 1; v->now = -1; v->next = (uint8_t)(p[0].kind < CDJV_PHR_KINDS ? p[0].kind : 0);
    for (i = 0; i < n; i++) {
        int64_t from = p[i].beat, to = i + 1 < n ? p[i + 1].beat : k->phrase_end, x = (from - at) * cols / 4, end = (to - at) * cols / 4;
        int in = beat >= from && beat < to, kind = p[i].kind < CDJV_PHR_KINDS ? p[i].kind : 0;
        if (in || (i + 1 == n && beat >= to)) { next = to; v->next = (uint8_t)(i + 1 == n ? PHR_END : p[i + 1].kind < CDJV_PHR_KINDS ? p[i + 1].kind : 0); }
        if (x < 0) x = 0;
        if (end > w) end = w;
        if (x >= end || v->nparts == AHEAD_PARTS) continue;
        if (in) v->now = (int8_t)v->nparts;
        v->part[v->nparts].x = (int16_t)x; v->part[v->nparts].end = (int16_t)end; v->part[v->nparts++].kind = (uint16_t)kind;
    }
    for (i = 0; i < k->nticks && v->nticks < AHEAD_PARTS; i++) {
        int64_t x = ((int64_t)p[n + i].beat - at) * cols / 4;
        if (x > 0 && x < w) v->tick[v->nticks++] = (int16_t)x;
    }
    int64_t left = next > beat ? (next - beat + 3) / 4 : 0;
    v->left = (uint8_t)(left > 99 ? 99 : left);
}

uint16_t phr_color(int kind)                                    /* with bass bright, without it dark, the build in between; both ends quiet. rekordbox's names near its own */
{
    static const uint16_t C[PHR_END + 1] = { T_EDGE, CDJV_RGB(112, 136, 176), CDJV_RGB(168, 112, 255), CDJV_RGB(200, 152, 80), CDJV_RGB(96, 136, 255), CDJV_RGB(232, 208, 72), CDJV_RGB(56, 208, 96), CDJV_RGB(144, 124, 172),
                                             CDJV_RGB(56, 208, 96), CDJV_RGB(56, 92, 200), CDJV_RGB(240, 208, 64), T_DIM };
    return C[kind >= 0 && kind <= PHR_END ? kind : 0];
}
const char *phr_label(int kind, int font, int width)
{
    static const char *const N[PHR_END + 1][3] = { { "", "", "" }, { "INTRO", "INT", "I" }, { "UP", "UP", "U" }, { "DOWN", "DWN", "D" }, { "VERSE", "VER", "V" }, { "BRIDGE", "BRI", "B" }, { "CHORUS", "CHO", "C" }, { "OUTRO", "OUT", "O" },
                                                   { "FULL", "FUL", "F" }, { "BREAK", "BRK", "" }, { "BUILD", "BLD", "" }, { "END", "END", "" } };       /* no "B" for two of them */
    if (kind < 0 || kind > PHR_END) kind = 0;
    for (int i = 0; i < 3; i++) if (cv_text_w(N[kind][i], font) <= width) return N[kind][i];
    return "";
}
void phr_bar(struct cv *v, int x, int y, int w, int h, int kind, unsigned light, int up)
{
    enum { STEPS = 6 };
    int n = up ? h : w;
    if (kind != CDJV_PHR_BUILD || n < 2 * STEPS) { cv_rect(v, x, y, w, h, cv_mix(T_BG, phr_color(kind), light)); return; }
    for (int i = 0; i < STEPS; i++) {
        int a = n * i / STEPS, z = n * (i + 1) / STEPS; uint16_t c = cv_mix(T_BG, phr_color(kind), light * (unsigned)(i + 3) / (STEPS + 2));
        if (up) cv_rect(v, x, y + n - z, w, z - a, c); else cv_rect(v, x + a, y, z - a, h, c);
    }
}
int phr_next(const struct cdjv_deck *k, uint32_t *beat, uint8_t *bars)
{
    int64_t at; uint8_t in; uint32_t i = 0;
    if (!phr_known(k) || !(k->have & CDJV_POS) || !grid_at(k, k->pos_smp, &at, &in)) return -1;
    at >>= 16;
    while (i < k->nphrases && k->phrases[i].beat <= at) i++;
    *beat = i < k->nphrases ? k->phrases[i].beat : k->phrase_end;
    int64_t left = *beat > at ? (*beat - at + 3) / 4 : 0;
    if (!left) return -1;                                      /* after the last one */
    *bars = (uint8_t)(left > 99 ? 99 : left);
    return i == k->nphrases ? PHR_END : k->phrases[i].kind < CDJV_PHR_KINDS ? k->phrases[i].kind : 0;
}

/* a name on the lane: at column x, room wide; what: "BREAK", "BREAK IN 16 BARS". -> how wide it was */
static int name_at(struct cv *v, const struct lane_geom *g, int x, int room, int kind, int bars, int past)
{
    char t[28] = "", n[12]; const char *q = "";
    int h = cv_text_h(T_CHIP) + 4, across = g->up ? 2 * g->ext - 40 : room - 8;      /* upright: as wide as the waveform leaves between its beats */
    if (g->up && room < h) return 0;
    if (bars && kind) {
        const char *full = phr_label(kind, T_CHIP, 1000); int l = (int)strlen(full);
        put_num(n, (uint32_t)bars, 1); memcpy(t, full, (size_t)l); memcpy(t + l, " IN ", 5); strcat(t, n);
        size_t e = strlen(t); strcat(t, bars == 1 ? " BAR" : " BARS");
        if (cv_text_w(t, T_CHIP) > across) t[e] = 0;
        if (cv_text_w(t, T_CHIP) <= across) q = t;
    }
    if (!*q) q = phr_label(kind, T_CHIP, across);
    if (!*q) return 0;
    int w = cv_text_w(q, T_CHIP) + 7; uint16_t c = kind == CDJV_PHR_BREAK ? cv_mix(phr_color(kind), T_TEXT, 90) : phr_color(kind);
    int bx = g->up ? g->side < 0 ? g->x + 2 * g->ext - 16 - w : g->x + 16 : g->x + x, by = g->up ? g->y + g->w - x - h : g->meet > 0 ? lane_top(g) + PHR_LANE : lane_top(g) + g->h - LANE_RAIL - PHR_LANE - h;
    cv_rect(v, bx, by, w, h, T_BG);
    cv_text(v, bx + 4, by + 2, q, T_CHIP, past ? cv_mix(T_BG, c, 150) : c);
    return g->up ? h : w;
}
void phr_lane(struct cv *v, const struct lane_geom *g, const struct lane_view *lv)
{
    int top = lane_top(g), foot = top + g->h - LANE_RAIL, low = g->meet > 0 ? top : foot - PHR_LANE;       /* the band: along the foot, or up the outer side; never where the other deck's lane begins */
    int wide = 2 * g->ext, bot = g->y + g->w, side = g->side < 0 ? g->x : g->x + wide - PHR_LANE;
    if (g->meet > 0) foot -= SEAM; else if (g->meet < 0) top += SEAM;      /* a section's line leaves the red ones there alone */
    int size = lv->sec.next ? g->up ? cv_text_h(T_CHIP) + 4 : cv_text_w(phr_label(lv->sec.next - 1, T_CHIP, 1000), T_CHIP) + cv_text_w(" IN 16 BARS", T_CHIP) + 16 : 0, wait = g->w - size;
    for (int i = 0; i < lv->nparts && lane_goes(g); i++) {
        int x = lv->part[i].x < 0 ? 0 : lv->part[i].x, end = lv->part[i].end > g->w ? g->w : lv->part[i].end, kind = lv->part[i].kind, past = lv->part[i].end <= lv->head;
        unsigned light = past ? 115 : 230;
        if (end <= x) continue;
        if (g->up) phr_bar(v, side, bot - end + 1, PHR_LANE, end - x - 1, kind, light, 1); else phr_bar(v, g->x + x, low, end - x - 1, PHR_LANE, kind, light, 0);
        if (lv->part[i].x < 0) continue;
        uint16_t c = cv_mix(T_BG, phr_color(kind), past ? 130 : 256);          /* where it begins: over the whole height, dark on both sides so that it stands clear of the waveform */
        if (g->up) { int l = g->x + (g->side > 0 ? SEAM : 0); cv_rect(v, l, bot - x - 2, wide - SEAM, 4, T_BG); cv_rect(v, l, bot - x - 1, wide - SEAM, 2, c); }
        else { cv_rect(v, g->x + x - 1, top, 4, foot - top, T_BG); cv_rect(v, g->x + x, top, 2, foot - top, c); }
    }
    for (int i = 0; i < lv->sec.n && lane_goes(g); i++) { if (g->up) cv_rect(v, side, bot - lv->sec.tick[i] - 1, PHR_LANE, 1, T_BG); else cv_rect(v, g->x + lv->sec.tick[i], low, 1, PHR_LANE, T_BG); }
    if (!lv->sec.on || !lane_stands(g)) return;
    int own = g->w;                                             /* where the next one ends */
    for (int i = 0; i < lv->nparts; i++) {                      /* the names; the next one's stands with its count instead */
        int x = lv->part[i].x < 0 ? 0 : lv->part[i].x + 3, end = lv->part[i].end > g->w ? g->w : lv->part[i].end, next = lv->sec.next && lv->part[i].x > lv->head && lv->part[i].x == lv->sec.x;
        if (next) { own = end; continue; }
        if (lv->sec.next && lv->sec.x >= x && end > wait) end = lv->sec.x < wait ? end : wait;
        name_at(v, g, x, end - x, lv->part[i].kind, 0, lv->part[i].end <= lv->head);
    }
    if (lv->sec.next) name_at(v, g, lv->sec.x + 3 < wait ? lv->sec.x + 3 : wait, lv->sec.x + 3 < wait ? own - lv->sec.x - 3 : size, lv->sec.next - 1, lv->sec.bars, 0);
}

void phr_draw(struct cv *v, const struct cdjv_rect *r, const struct ahead_view *a)
{
    for (int i = 0; i < a->nparts; i++) {
        int x = a->part[i].x, w = a->part[i].end - x, kind = a->part[i].kind, past = a->now < 0 ? a->next == PHR_END : i < a->now;
        if (x) cv_rect(v, r->x + x, r->y + PHR_BAND + 1, 1, r->h - PHR_BAND - 1, T_EDGE);
        phr_bar(v, r->x + x, r->y, w - (a->part[i].end < r->w), PHR_BAND, kind, i == a->now ? 256 : past ? 60 : 130, 0);
        if (past) continue;                                    /* over: no name to read any more */
        const char *t = phr_label(kind, T_CHIP, w - 5);
        cv_text(v, r->x + x + 3, r->y + 1, t, T_CHIP, i == a->now && kind != CDJV_PHR_BREAK ? T_INK : T_TEXT);
    }
    for (int i = 0; i < a->nticks; i++) cv_rect(v, r->x + a->tick[i], r->y + PHR_BAND - 3, 1, 3, T_BG);
}
