/* gal_names.c -- ExtendRR: GALAXY, what is written on the map, and where (gal_draw.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The islands first: their names stand still while the knob turns. Then the chosen song, the one that plays, the next best ones, the most
 * played ones, then as many others as there is room for: more when it is seen from near, and most of all where the names are the
 * picture. A name that would lie over another one, or read as one line with it, tries the other sides of its song and is left out if none
 * is free.
 */
#include <string.h>
#include "gal_draw.h"

void gal_title(const char *t, char *o, size_t cap)
{
    static const char *const TAIL[] = { "(original mix)", "(original)", "(extended mix)", "(extended)", "- original mix" };
    size_t n = strlen(t), k = 0;
    for (unsigned i = 0; i < sizeof TAIL / sizeof *TAIL; i++) {
        const size_t m = strlen(TAIL[i]); size_t j = 0;
        if (n <= m + 1) continue;
        while (j < m && ((t[n - m + j] >= 'A' && t[n - m + j] <= 'Z' ? t[n - m + j] + 32 : t[n - m + j]) == TAIL[i][j])) j++;
        if (j == m) { n -= m; break; }
    }
    while (n && t[n - 1] == ' ') n--;
    for (; k < n && k + 1 < cap; k++) o[k] = t[k];
    o[k] = 0;
}

static const ui_font *font(const gal_view *v, int kind) { return kind == NM_ISLE || kind == NM_CHOSEN || kind == NM_HERE || (v->names && kind == NM_NEXT) ? &UI_B : &UI_S; }
static int keep(gal_name *n, int m, int x, int y, int w, int h) { n[m] = (gal_name){ .x = (int16_t)x, .y = (int16_t)y, .w = (int16_t)w, .h = (uint8_t)h, .kind = NM_KEEP, .i = -1 }; return m + 1; }
/* cut to so many pixels, with dots */
static void cut(char *t, const ui_font *f, int w)
{
    size_t n = strlen(t);
    if (ui_text_w(f, t) <= w) return;
    while (n > 1) { t[--n] = 0; while (n > 1 && t[n - 1] == ' ') t[--n] = 0; char u[40]; snprintf(u, sizeof u, "%.33s..", t); if (ui_text_w(f, u) <= w) { memcpy(t, u, 34); t[33] = 0; return; } }
}
/* tight: only not over another one. Else there is air between two names, and more beside an island's name, or the two read as one line
 * (a song's name has its dot in front of it: that needs room too) */
static int clear(const gal_name *n, int m, const gal_name *a, int tight)
{
    if (a->x < 3 || a->y < 3 || a->x + a->w > GV_W - 3 || a->y + a->h > GV_H - 3) return 0;
    for (int k = 0; k < m; k++) {
        const int isle = n[k].kind == NM_ISLE || a->kind == NM_ISLE, close = tight || n[k].kind == NM_KEEP, dx = close ? 5 : isle ? 22 : 10, dy = close ? 2 : 5;
        if (a->x < n[k].x + n[k].w + dx && n[k].x < a->x + a->w + dx && a->y < n[k].y + n[k].h + dy && n[k].y < a->y + a->h + dy) return 0;
    }
    return 1;
}
static int put(const gal_view *v, gal_name *n, int m, int kind, int i, const char *t, int px, int py, int most, int off)
{
    gal_name *a = &n[m]; const ui_font *f = font(v, kind);
    if (m == NAMES_MOST || !t[0]) return m;
    memset(a, 0, sizeof *a); a->kind = (uint8_t)kind; a->i = i;
    snprintf(a->t, sizeof a->t, "%s", t); cut(a->t, f, most);
    a->w = (int16_t)(ui_text_w(f, a->t) + (kind == NM_CHOSEN || kind == NM_HERE ? 12 : 0)); a->h = (uint8_t)(f->cap + (kind == NM_CHOSEN || kind == NM_HERE ? 8 : 3));
    const int mid = py - a->h / 2;
    const int16_t at[6][2] = { { (int16_t)(px + off), (int16_t)mid }, { (int16_t)(px - off - a->w), (int16_t)mid }, { (int16_t)(px - a->w / 2), (int16_t)(py - off - a->h) }, { (int16_t)(px - a->w / 2), (int16_t)(py + off) },
                               { (int16_t)(px + off - 2), (int16_t)(py + off - 4) }, { (int16_t)(px - off - a->w), (int16_t)(py - off - a->h + 6) } };
    const int must = kind == NM_CHOSEN || kind == NM_HERE;    /* beside its song counts more than air around it: these two may stand close to others */
    for (int tight = v->names; tight <= (must || v->names); tight++) for (int k = 0; k < 6; k++) { a->x = at[k][0]; a->y = at[k][1]; if (clear(n, m, a, tight)) return m + 1; }
    for (int k = 0; kind == NM_CHOSEN && k < 60; k++) {      /* this one is always named: also a little further away */
        const int x = k & 1 ? px - off - a->w : px + off, d = (k / 4 + 1) * 10;
        a->x = (int16_t)(x < 4 ? 4 : x > GV_W - 4 - a->w ? GV_W - 4 - a->w : x); a->y = (int16_t)(mid + (k & 2 ? d : -d));
        if (clear(n, m, a, 1)) return m + 1;
    }
    return m;
}
/* an island's name: in its middle or a little above or below, in two lines if it is wider than the land */
static int isle(const gal_view *v, gal_name *n, int m, int i)
{
    gal_name *a = &n[m]; const gal_isle *o = &v->g->isle[i]; int x = gal_px(&v->cam, o->x), y = gal_py(&v->cam, o->y), w = ui_text_w(&UI_B, o->name), best = 0; const int wide = o->r * v->cam.z / 850;
    if (m == NAMES_MOST || x < -40 || x > GV_W + 40 || y < -20 || y > GV_H + 20) return m;
    memset(a, 0, sizeof *a); a->kind = NM_ISLE; a->i = i; snprintf(a->t, sizeof a->t, "%s", o->name);
    if (w > wide) for (int k = 1; a->t[k]; k++) if (a->t[k] == ' ' && a->t[k - 1] != '&' && a->t[k + 1] != '&') {         /* where the longer half is shortest */
        char u[GAL_NAME]; memcpy(u, a->t, sizeof u); u[k] = 0; const int l = ui_text_w(&UI_B, u), r = ui_text_w(&UI_B, a->t + k + 1), q = l > r ? l : r;
        if (q < w) { w = q; best = k; }
    }
    if (best) { a->t[best] = 0; a->two = (uint8_t)(best + 1); }
    a->w = (int16_t)w; a->h = (uint8_t)(best ? 31 : 15);
    x -= w / 2; x = x < 4 ? 4 : x > GV_W - 4 - w ? GV_W - 4 - w : x;
    for (int k = 0; k < 18; k++) { const int j = k % 9; a->x = (int16_t)x; a->y = (int16_t)(y - a->h / 2 + (j & 1 ? -1 : 1) * ((j + 1) / 2) * 11); if (clear(n, m, a, k >= 9)) return m + 1; }
    return m;
}
static int seen(const gal_view *v, uint32_t i, int *x, int *y)
{
    *x = gal_px(&v->cam, v->g->song[i].x); *y = gal_py(&v->cam, v->g->song[i].y);
    return *x > 0 && *x < GV_W && *y > 0 && *y < GV_H;
}
static int song(const gal_view *v, gal_name *n, int m, int kind, uint32_t i, int most, int off)
{
    char t[80]; int x, y;
    for (int k = 0; k < m; k++) if (n[k].kind != NM_ISLE && n[k].i == (int)i) return m;
    if (!seen(v, i, &x, &y)) return m;
    gal_title(gal_text(v->g, v->g->song[i].title), t, sizeof t);
    return put(v, n, m, kind, (int)i, t, x, y, most, off);
}
int gal_names(const gal_view *v, gal_name *n)
{
    const gal *g = v->g; int m = 0, x, y; const int z = v->cam.z, near = z >= 420;
    m = keep(n, m, 0, GV_H - 18, 300, 18); m = keep(n, m, GV_W - 8 - ui_text_w(&UI_S, gal_where(g)), GV_H - 18, 8 + ui_text_w(&UI_S, gal_where(g)), 18); if (gal_path_w(v)) m = keep(n, m, 0, 0, gal_path_w(v), GP_H); m = keep(n, m, gal_near_x(v) - 6, 0, GV_W - gal_near_x(v) + 6, GP_H);
    if (g->by == GAL_SOUND) { m = keep(n, m, 6, GV_H / 2 - 8, 46, 18); m = keep(n, m, GV_W - 66, GV_H / 2 - 8, 62, 18); m = keep(n, m, GV_W / 2 - 38, 3, 76, 18); m = keep(n, m, GV_W / 2 - 26, GV_H - 20, 52, 18); }
    if (g->me >= 0 && seen(v, (uint32_t)g->me, &x, &y)) m = keep(n, m, x - 9, y - 11, 18, 22);
    for (int k = 0; !v->names && k < g->isles; k++) m = isle(v, n, m, k);
    if (v->sel >= 0 && seen(v, (uint32_t)v->sel, &x, &y)) m = keep(n, m, x - 5, y - 7, 10, 14);
    if (v->sel >= 0) m = song(v, n, m, NM_CHOSEN, (uint32_t)v->sel, 230, 14);
    if (g->me >= 0) m = song(v, n, m, NM_HERE, (uint32_t)g->me, 200, 18);
    for (int k = 0; k < 4; k++) if (v->next[k] >= 0) m = song(v, n, m, NM_NEXT, (uint32_t)v->next[k], 170, 8);       /* where the next step leads */
    const uint32_t next = near || v->names ? 8 : 5; uint32_t k = 0, c = 0;
    for (; g->has && k < g->orders && c < next && g->song[g->order[k]].cost < GAL_OUT; k++) { m = song(v, n, m, NM_NEXT, g->order[k], 150, 8); c++; }
    for (uint32_t i = 0; i < g->n; i++) if (g->song[i].mark) m = song(v, n, m, NM_MARK, i, 140, 9);
    const int most = v->names ? NAMES_MOST : near ? m + 6 + z / 32 : m;
    for (uint32_t t = 0; k < g->orders && m < most && m < NAMES_MOST && t < 1200; k++, t++) m = song(v, n, m, NM_SONG, g->order[k], v->names ? 128 : 140, 7);
    return m;
}
