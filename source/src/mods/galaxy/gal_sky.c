/* gal_sky.c -- ExtendRR: GALAXY as space (gal_draw.h): nebulae, stars, their names. No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A song that is a star from this level on (gal_walk.c) can be chosen and is drawn as one, the others are dust. Gold: it follows well what plays.
 * Names are as large as in the song list, and none lies over another: the chosen song, what plays, the four stars the next step leads to, the groups,
 * then the other stars, those near the chosen one first.
 */
#include <stdio.h>
#include <string.h>
#include "gal_ink.h"

#define GOLD 0xffd884u
static const int NAMED[GAL_LEVELS] = { 9, 14, 24, 24, 24 };                  /* so many names of songs at once, at most: from afar the groups matter more */
#define FEW 60u                                  /* fewer songs than this: as many names as there is room for, and no small stars */

/* ----------------------------------- stars ---------------------------------- */
/* size 0 .. 3 by how often it was played; 4, the ones played most, has rays */
static void star(uint16_t *px, int x, int y, int size, uint32_t c, unsigned a)
{
    static const uint8_t S[4][4] = { { 32, 14, 3, 0 }, { 32, 24, 7, 0 }, { 32, 30, 16, 4 }, { 32, 32, 26, 9 } };        /* by the distance from the middle, in pixels */
    const int k = size > 3 ? 3 : size, r = 2 + (k > 1); const uint32_t hot = gi_mix(c, 0xffffff, 170);
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { const int d = i * i + j * j, q = d == 0 ? 0 : d <= 2 ? 1 : d <= 5 ? 2 : d <= 9 ? 3 : 4; if (q < 4 && S[k][q]) gi_dot(px, x + i, y + j, q ? c : hot, S[k][q] * a >> 5); }
    if (size > 3) for (int j = 3; j < 10; j++) { const unsigned b = (unsigned)(10 - j) * 3 * a >> 5; gi_dot(px, x + j, y, hot, b); gi_dot(px, x - j, y, hot, b); gi_dot(px, x, y + j, hot, b); gi_dot(px, x, y - j, hot, b); }
}
int gal_is_star(const gal_view *v, uint32_t i) { const int k = (int)i; return v->g->song[i].from <= v->level || k == v->sel || k == v->g->me || k == v->next[0] || k == v->next[1] || k == v->next[2] || k == v->next[3]; }
static uint32_t tint(const gal_view *v, uint32_t i, unsigned light)
{
    return gi_mix(v->colour == GAL_FIT ? gal_mist_of(v->g, v->g->song[i].isle) : gal_dot(v, i), 0xffffff, light);
}
static void stars(uint16_t *px, const gal_view *v)
{
    const gal *g = v->g; const int far = v->level < 2; const unsigned grain = g->n > 1500 && far ? 9 : far ? 13 : 16;
    for (uint32_t i = 0; i < g->n; i++) {        /* dust: a grain each, a little brighter where it follows */
        const gal_song *s = &g->song[i]; const int x = gal_px(&v->cam, s->x), y = gal_py(&v->cam, s->y);
        if (x < 0 || y < 0 || x >= GV_W || y >= GV_H || gal_is_star(v, i) || gi_kept(x, y)) continue;
        const int gold = g->has && v->colour == GAL_FIT && gal_fit(s->cost) > 200; const uint32_t c = gold ? GOLD : tint(v, i, 120);
        gi_dot(px, x, y, c, grain + 6 + 8u * gold); gi_dot(px, x + 1, y, c, grain / 2); gi_dot(px, x, y + 1, c, grain / 2);
    }
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < g->n; i++) {           /* those that follow over the others */
        const gal_song *s = &g->song[i]; const int x = gal_px(&v->cam, s->x), y = gal_py(&v->cam, s->y), gold = g->has && v->colour == GAL_FIT && gal_fit(s->cost) > 200;
        if (gold != pass || x < -4 || y < -4 || x > GV_W + 4 || y > GV_H + 4 || (int)i == g->me || !gal_is_star(v, i)) continue;
        const uint32_t c = gold ? GOLD : tint(v, i, 140); const int size = s->mark ? 4 : s->plays > 2 ? 3 : s->plays > 1 || gold || g->n < FEW ? 2 : 1;
        gi_glow(px, x, y, gold ? 11 : 7, gold ? 0xffc050 : c, gold ? 18 : 9); star(px, x, y, size, c, g->has && !gold && v->colour == GAL_FIT ? 27 : 32);
    }
}
static void lines(uint16_t *px, const gal_view *v)           /* tonight's songs one after another, and from what plays to those that follow best */
{
    const gal *g = v->g; int was = -1, x0 = 0, y0 = 0, n = 0;
    for (int k = 0; k < v->routes; k++) {
        const int i = v->route[k]; if (i < 0) continue;
        const int x = gal_px(&v->cam, g->song[i].x), y = gal_py(&v->cam, g->song[i].y);
        if (was >= 0) gi_line(px, x0, y0, x, y, 0x7f98d8, 9 + (unsigned)(k + 1) * 8 / (unsigned)v->routes, 0);
        gi_glow(px, x, y, 4, 0xaac0e4, 20); was = i; x0 = x; y0 = y;
    }
    if (!g->has || g->me < 0) return;
    x0 = gal_px(&v->cam, g->song[g->me].x); y0 = gal_py(&v->cam, g->song[g->me].y);
    for (uint32_t k = 0; k < g->orders && n < 5; k++) if (g->song[g->order[k]].cost < GAL_OUT && (int)g->order[k] != v->sel) { const gal_song *s = &g->song[g->order[k]]; gi_line(px, x0, y0, gal_px(&v->cam, s->x), gal_py(&v->cam, s->y), 0xffc868, 11, 0); n++; }
}

/* ----------------------------------- names ---------------------------------- */
enum { K_FREE, K_CHOSEN, K_HERE, K_GROUP, K_STAR };
typedef struct { int16_t x, y, w; uint8_t kind, h, two, to; int i; char t[GAL_NAME]; } label;       /* to: 1 .. 4: the step left, right, up, down leads there; two: where its second line begins */
#define LABELS 48
static label L[LABELS]; static int NL;
static int clear(const label *a, int but)        /* it lies over none, and inside the map. but: this kind does not count */
{
    if (a->x < 4 || a->y < 3 || a->x + a->w > GV_W - 4 || a->y + a->h > GV_H - 3) return 0;
    for (int k = 0; k < NL; k++) if (L[k].kind != but && a->x < L[k].x + L[k].w + 8 && L[k].x < a->x + a->w + 8 && a->y < L[k].y + L[k].h + 3 && L[k].y < a->y + a->h + 3) return 0;
    return 1;
}
static void keep(int x, int y, int w, int h) { if (NL < LABELS) L[NL++] = (label){ .x = (int16_t)x, .y = (int16_t)y, .w = (int16_t)w, .h = (uint8_t)h, .kind = K_FREE, .i = -1 }; }
static void cut(char *t, const ui_font *f, int w)            /* to so many pixels, with dots */
{
    size_t n = strlen(t); char u[GAL_NAME + 3];
    if (ui_text_w(f, t) <= w) return;
    do { t[--n] = 0; while (n > 1 && t[n - 1] == ' ') t[--n] = 0; snprintf(u, sizeof u, "%s..", t); } while (n > 1 && ui_text_w(f, u) > w);
    if (n + 2 < GAL_NAME) memcpy(t, u, n + 3);
}
static int song(const gal_view *v, int kind, int i, int to)  /* 1 = its name has a place */
{
    const gal *g = v->g; char t[96]; label a = { .kind = (uint8_t)kind, .i = i, .to = (uint8_t)to }; const int solid = kind == K_CHOSEN || kind == K_HERE, off = kind == K_HERE ? 17 : kind == K_CHOSEN ? 14 : 9;
    const int px = gal_px(&v->cam, g->song[i].x), py = gal_py(&v->cam, g->song[i].y);
    const int out = px < 0 || py < 0 || px >= GV_W || py >= GV_H;
    if (NL == LABELS || (out && !to)) return 0;
    for (int k = 0; k < NL; k++) if (L[k].i == i && L[k].kind != K_GROUP) return 0;
    gal_title(gal_text(g, g->song[i].title), t, sizeof t); snprintf(a.t, sizeof a.t, "%.*s", GAL_NAME - 1, t[0] ? t : "Unknown song"); cut(a.t, &UI_M, kind == K_STAR ? 170 : 230);
    a.w = (int16_t)(ui_text_w(&UI_M, a.t) + (solid ? 12 : 0) + (to ? 11 : 0)); a.h = (uint8_t)(UI_M.cap + (solid ? 8 : 4));
    if (out) {                                   /* the next step leads out of the picture: the name is at that edge */
        const int x = to == 1 ? 6 : to == 2 ? GV_W - 6 - a.w : px - a.w / 2, y = to == 3 ? 5 : to == 4 ? GV_H - 22 - a.h : py - a.h / 2;
        a.x = (int16_t)(x < 6 ? 6 : x > GV_W - 6 - a.w ? GV_W - 6 - a.w : x); a.y = (int16_t)(y < 5 ? 5 : y > GV_H - 22 - a.h ? GV_H - 22 - a.h : y);
        if (!clear(&a, -1)) return 0;
        L[NL++] = a; return 1;
    }
    const int mid = py - a.h / 2; const int at[8][2] = { { px + off, mid }, { px - off - a.w, mid }, { px - a.w / 2, py - off - a.h }, { px - a.w / 2, py + off }, { px + off - 3, py + off - 6 }, { px - off - a.w + 3, py - off - a.h + 6 }, { px + off - 3, py - off - a.h + 6 }, { px - off - a.w + 3, py + off - 6 } };
    for (int k = 0; k < 8; k++) { a.x = (int16_t)at[k][0]; a.y = (int16_t)at[k][1]; if (clear(&a, -1)) { L[NL++] = a; return 1; } }
    if (!solid) return 0;
    for (int k = 0; k < 8; k++) {                /* these two are always named: over the name of a group, which goes */
        a.x = (int16_t)(at[k][0] < 4 ? 4 : at[k][0] + a.w > GV_W - 4 ? GV_W - 4 - a.w : at[k][0]); a.y = (int16_t)(at[k][1] < 3 ? 3 : at[k][1] + a.h > GV_H - 3 ? GV_H - 3 - a.h : at[k][1]);
        if (k < 7 && !clear(&a, K_GROUP)) continue;
        for (int j = 0; j < NL; j++) if (L[j].kind == K_GROUP && a.x < L[j].x + L[j].w + 8 && L[j].x < a.x + a.w + 8 && a.y < L[j].y + L[j].h + 3 && L[j].y < a.y + a.h + 3) L[j--] = L[--NL];
        L[NL++] = a; return 1;
    }
    return 0;
}
static void group(const gal_view *v, int i)      /* below its stars or above them, in two lines if it is wide */
{
    const gal_isle *o = &v->g->isle[i]; label a = { .kind = K_GROUP, .i = i }; const int x = gal_px(&v->cam, o->x), y = gal_py(&v->cam, o->y), ry = o->r * 217 / 256 * v->cam.z / 2048 + 2;
    int w = ui_text_w(&UI_M, o->name), best = 0;
    if (NL == LABELS || x < 0 || x > GV_W || y < 0 || y > GV_H) return;
    snprintf(a.t, sizeof a.t, "%s", o->name);
    if (w > 130) for (int k = 1; a.t[k]; k++) if (a.t[k] == ' ' && a.t[k - 1] != '&' && a.t[k + 1] != '&') {
        char u[GAL_NAME]; memcpy(u, a.t, sizeof u); u[k] = 0; const int l = ui_text_w(&UI_M, u), r = ui_text_w(&UI_M, a.t + k + 1), q = l > r ? l : r;
        if (q < w) { w = q; best = k; }
    }
    if (best) { a.t[best] = 0; a.two = (uint8_t)(best + 1); }
    a.w = (int16_t)w; a.h = (uint8_t)(best ? 39 : 20);
    a.x = (int16_t)(x - w / 2 < 6 ? 6 : x + w / 2 > GV_W - 6 ? GV_W - 6 - w : x - w / 2);
    for (int k = 0; k < 14; k++) { a.y = (int16_t)(k & 1 ? y - ry - a.h + k / 2 * 7 : y + ry - k / 2 * 7); if (clear(&a, -1)) { L[NL++] = a; return; } }
}
static void label_all(const gal_view *v)
{
    const gal *g = v->g; int n = 0; NL = 0;
    keep(0, GV_H - 19, 330, 19); keep(GV_W - 250, GV_H - 19, 250, 19); if (gal_path_w(v)) keep(0, 0, gal_path_w(v), GP_H); keep(gal_near_x(v) - 4, 0, GV_W - gal_near_x(v) + 4, 20);
    if (g->me >= 0) keep(gal_px(&v->cam, g->song[g->me].x) - 12, gal_py(&v->cam, g->song[g->me].y) - 12, 24, 24);
    if (v->sel >= 0) keep(gal_px(&v->cam, g->song[v->sel].x) - 9, gal_py(&v->cam, g->song[v->sel].y) - 9, 18, 18);
    if (v->level < 2) for (int k = 0; k < g->isles; k++) group(v, k);
    if (v->sel >= 0) n += song(v, K_CHOSEN, v->sel, 0);
    if (g->me >= 0) n += song(v, K_HERE, g->me, 0);
    for (int k = 0; k < 4; k++) if (v->next[k] >= 0) n += song(v, K_STAR, v->next[k], k + 1);
    const int cx = v->sel >= 0 ? gal_px(&v->cam, g->song[v->sel].x) : GV_W / 2, cy = v->sel >= 0 ? gal_py(&v->cam, g->song[v->sel].y) : GV_H / 2;
    for (int past = -1, tried = 0; !v->moves && tried < 100 && n < NAMED[g->n < FEW ? GAL_LEVELS - 1 : v->level]; tried++) {
        /* where many lie together few names find room, and each try walks over all songs */     /* the other stars, the nearest first; up and down counts twice, names are wide */
        int best = 1 << 30, at = -1;
        for (uint32_t i = 0; i < g->n; i++) if (g->song[i].from <= v->level) {
            const int x = gal_px(&v->cam, g->song[i].x), y = gal_py(&v->cam, g->song[i].y); if (x < 0 || y < 0 || x >= GV_W || y >= GV_H) continue;
            const int d = ((x < cx ? cx - x : x - cx) + 2 * (y < cy ? cy - y : y - cy)) * 1024 + (int)(i & 1023);
            if (d > past && d < best) { best = d; at = (int)i; }
        }
        if (at < 0) break;
        past = best; n += song(v, K_STAR, at, 0);
    }
}
int gal_sky_names(const gal_view *v, gal_name *n)
{
    static const uint8_t AS[] = { NM_KEEP, NM_CHOSEN, NM_HERE, NM_ISLE, NM_SONG }; label_all(v);
    for (int k = 0; k < NL; k++) { n[k] = (gal_name){ .x = L[k].x, .y = L[k].y, .w = L[k].w, .kind = L[k].to ? NM_NEXT : AS[L[k].kind], .h = L[k].h, .two = L[k].two, .i = L[k].i }; memcpy(n[k].t, L[k].t, sizeof n[k].t); }
    return NL;
}
static void arrow(uint16_t *px, int x, int y, int to, uint32_t c)            /* 7 wide, 9 high */
{
    for (int k = 0; k < 5; k++) for (int j = -k; j <= k; j++) gi_dot(px, to == 1 ? x + 1 + k : to == 2 ? x + 5 - k : x + 3 + j, to < 3 ? y + j : to == 3 ? y - 2 + k : y + 2 - k, c, 32);
}
static void written(const ui_surface *s, const gal_view *v)
{
    const gal *g = v->g;
    for (int k = NL - 1; k >= 0; k--) {
        const label *a = &L[k]; const int y = a->y + GV_Y;
        if (a->kind == K_GROUP) {
            const int dim = g->isle[a->i].kind == GI_UNKNOWN; const uint32_t c = dim ? 0x8c96a8 : gi_mix(gal_mist_of(g, a->i), 0xffffff, 150);
            gi_words(s->px, a->x + (a->w - ui_text_w(&UI_M, a->t)) / 2, a->y + 2, &UI_M, a->t, c); if (a->two) gi_words(s->px, a->x + (a->w - ui_text_w(&UI_M, a->t + a->two)) / 2, a->y + 21, &UI_M, a->t + a->two, c);
        } else if (a->kind == K_CHOSEN) { ui_block(s, a->x, y, a->w, a->h, UI_SELECT, INK); ui_text(s, a->x + 6, y + 4, &UI_M, a->t, UI_BLACK, UI_SELECT); }
        else if (a->kind == K_HERE) { ui_block(s, a->x, y, a->w, a->h, INK, INK); ui_text(s, a->x + 6, y + 4, &UI_M, a->t, UI_WHITE, INK); }
        else if (a->kind == K_STAR) {
            const int gold = g->has && gal_fit(g->song[a->i].cost) > 200, left = a->to == 1; const uint32_t c = gold ? 0xffe9b8 : a->to ? 0xe8eef8 : 0xb4c0d4;
            if (a->to) arrow(s->px, left ? a->x : a->x + a->w - 7, a->y + a->h / 2 - 1, a->to, 0xffffff);
            gi_words(s->px, a->x + (left ? 11 : 0), a->y + 2, &UI_M, a->t, c);
        }
    }
    for (int to = 1; to < 5; to++) {             /* where the next step leads and there is no room for the name: the arrow alone, beside what is written there */
        const int i = v->next[to - 1]; int named = i < 0; for (int k = 0; k < NL; k++) named |= L[k].i == i && L[k].kind != K_GROUP; if (named) continue;
        int x = gal_px(&v->cam, g->song[i].x) + (to == 1 ? -15 : to == 2 ? 8 : -3), y = gal_py(&v->cam, g->song[i].y) + (to == 3 ? -11 : to == 4 ? 11 : 0);
        for (int k = 0; k < NL; k++) if (L[k].kind != K_FREE && x + 7 > L[k].x && x < L[k].x + L[k].w && y + 5 > L[k].y && y - 4 < L[k].y + L[k].h) { if (to == 1) x = L[k].x - 9; else if (to == 2) x = L[k].x + L[k].w + 2; else y = to == 3 ? L[k].y - 7 : L[k].y + L[k].h + 5; }
        arrow(s->px, x < 1 ? 1 : x > GV_W - 8 ? GV_W - 8 : x, y, to, 0xffffff);
    }
}

/* ------------------------------------ map ----------------------------------- */
void gal_sky(const ui_surface *s, const gal_view *v, gal_back *b)
{
    const gal *g = v->g; uint16_t *px = s->px;
    if (!b->ok || b->l != v->sp || memcmp(&b->cam, &v->cam, sizeof b->cam)) { gal_space_draw(b->px, v->sp, &v->cam, v->moves); b->l = v->sp; b->cam = v->cam; b->ok = !v->moves; }
    memcpy(px + GV_Y * GV_W, b->px, sizeof b->px);
    label_all(v); gi_keep_none();
    for (int k = 0; k < NL; k++) if (L[k].kind != K_FREE) gi_keep(L[k].x, L[k].y, L[k].w, L[k].h);
    lines(px, v); stars(px, v);
    const int here = g->me >= 0, hx = here ? gal_px(&v->cam, g->song[g->me].x) : 0, hy = here ? gal_py(&v->cam, g->song[g->me].y) : 0;
    if (v->sel >= 0) {
        const int x = gal_px(&v->cam, g->song[v->sel].x), y = gal_py(&v->cam, g->song[v->sel].y);
        if (here) gi_line(px, hx, hy, x, y, 0xffffff, 24, 1);
        gi_glow(px, x, y, 16, 0xfff6dc, 20); gi_ring(px, x, y, 9, 0xffffff);
    }
    written(s, v);
    if (here && hx > -20 && hx < GV_W + 20 && hy > -20 && hy < GV_H + 20) {
        gi_glow(px, hx, hy, 20, 0xffffff, 12); gi_ring(px, hx, hy, 13, 0xffffff);
        if (v->deck >= 0 && hy > 8 && hy < GV_H - 8) ui_deck(s, hx - UI_DECK_W / 2, hy + GV_Y - 8, 16, v->deck);
    }
}
