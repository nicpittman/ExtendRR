/* gal_draw.c -- ExtendRR: GALAXY, the screen (gal_draw.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * GAL_ROWS has the first 374 lines for itself (gal_page.c), the others:
 *   0 .. 30     what makes an island, and what the colour means
 *   30 .. 374   the map: land, tonight's route, songs, names, the line of light to the chosen one. Its first line says what is shown
 *   374 .. 430  the chosen song and why it follows
 *   430 .. 462  the decks, one line; below them the three keys nobody would guess
 */
#include <stdio.h>
#include <string.h>
#include "../../platform/bpm.h"
#include "gal_ink.h"
#include "../browse/brw_look.h"

const char *const gal_by_name[] = { "HARMONIC", "SOUND", "SETS", "GENRE", "FOLDERS" };
const char *const gal_colour_name[] = { "FIT", "KEY", "ENERGY", "GENRE" };
const char *gal_where(const gal *g)
{
    static const char *const T[] = { "Middle: slower. Edge: faster", "Near: sounds alike", "Side by side: they share songs", "Left: slower. Right: faster", "Side by side: they share songs" };
    return T[g->by];
}
#define CARD_Y (GV_Y + GV_H)
#define DECK_Y (CARD_Y + 56)
#define FOOT_Y (DECK_Y + 32)

/* --------------------------------- colours --------------------------------- */
static const uint32_t WHEEL[12] = { 0xc86868, 0xcc865c, 0xc8a458, 0xacb25c, 0x7cb068, 0x5cb088, 0x58acac, 0x5c96c4, 0x6e7ecc, 0x8e70c8, 0xb06ab8, 0xc86892 };
static const uint32_t FAMILY[8] = { 0x6e96c8, 0xccac6e, 0x78b082, 0xc4788c, 0x967ec8, 0x58acac, 0xc88660, 0xaab2be };
#define QUIET 0x5a6478                           /* not known, or it does not follow */
int gal_families(const gal *g)                   /* as many as the title line can name */
{
    int n = 0, w = 70;
    for (; n < g->lib.genres && n < 6; n++) { w += ui_text_w(&UI_S, g->lib.genre[n]) + 24; if (w > 445) break; }
    return n;
}
static uint32_t own(const gal *g, uint32_t i, int colour)    /* every meaning but FIT */
{
    const gal_song *s = &g->song[i];
    if (colour == GAL_KEY) return s->key < 0 ? QUIET : gi_mix(WHEEL[s->key / 2], 0xffffff, s->key & 1 ? 70 : 0);
    if (colour == GAL_FAMILY) return !s->genre || s->genre > gal_families(g) ? QUIET : FAMILY[s->genre - 1];
    if (s->sound != SND_BANDS && s->sound != SND_LEVEL) return QUIET;
    return s->rank[SND_DRIVE] < 128 ? gi_mix(0x3c5a96, 0x9c8a96, s->rank[SND_DRIVE] * 2u) : gi_mix(0x9c8a96, 0xffc878, (s->rank[SND_DRIVE] - 128u) * 2u);
}
void gal_colours(const gal *g, int colour, uint32_t *rgb)
{
    for (uint32_t i = 0; i < g->n; i++) {
        const unsigned f = colour == GAL_FIT && g->has ? gal_fit(g->song[i].cost) : 0;
        rgb[i] = colour != GAL_FIT ? own(g, i, colour) : f < 120 ? 0 : gi_mix(0, 0xdcd2b4, (f - 110) * (f - 110) / 96);
    }
}
static const uint32_t MIST[12] = { 0x2f62ff, 0xe04490, 0x20b8a8, 0xff7a30, 0x8a48ff, 0xe8b030, 0x28a0f0, 0xff4a58, 0x44c068, 0xc040e0, 0x5a78ff, 0xf09048 };
uint32_t gal_mist_of(const gal *g, int k)
{
    if (g->isle[k].kind == GI_UNKNOWN) return 0x50607c;
    return g->by == GAL_HARMONIC ? WHEEL[g->isle[k].hue % 12] : MIST[g->isle[k].hue % 12];
}
void gal_mist(const gal *g, int colour, uint32_t *rgb) { for (uint32_t i = 0; i < g->n; i++) rgb[i] = colour == GAL_FIT ? gal_mist_of(g, g->song[i].isle) : own(g, i, colour); }
uint32_t gal_dot(const gal_view *v, uint32_t i)
{
    const gal_song *s = &v->g->song[i];
    if (v->colour != GAL_FIT) return own(v->g, i, v->colour);
    if (!v->g->has) return s->plays > 1 ? 0xc8d0dc : 0x8c98aa;
    const unsigned f = gal_fit(s->cost);
    return f ? gi_mix(0x8292aa, 0xfffaf0, f) : QUIET;
}
/* ------------------------------------ map ----------------------------------- */
static void masked(const gal_name *n, int m)     /* a name is written here: no songs and no line under it */
{
    gi_keep_none();
    for (int k = 0; k < m; k++) if (n[k].kind != NM_KEEP) gi_keep(n[k].x, n[k].y, n[k].w, n[k].h);
}
static void one(uint16_t *px, const gal_view *v, uint32_t i, int x, int y)
{
    const gal *g = v->g; const gal_song *s = &g->song[i]; const int big = v->cam.z >= 420, dense = g->n > 1500 && !big; const unsigned f = g->has ? gal_fit(s->cost) : s->mark ? 200 : 60;
    const uint32_t c = gal_dot(v, i); const int r = 1 + big + (s->mark ? 2 : 0) + (s->plays > 1 && !dense), lo = -(r / 2), hi = (r - 1) / 2 + 1;
    const unsigned a = f || s->mark ? 32 : dense ? 20 : 25;
    if (g->has && f > 200 && v->colour == GAL_FIT) gi_glow(px, x, y, 6 + 2 * big - dense, 0xffe6b0, 17);
    for (int j = lo; j <= hi; j++) for (int k = lo; k <= hi; k++) gi_dot(px, x + k, y + j, s->mark ? gi_mix(c, 0xffffff, 110) : c, r > 1 && (j == lo || j == hi) && (k == lo || k == hi) ? a / 3 : a);
}
static void songs(uint16_t *px, const gal_view *v, const gal_name *n, int m)
{
    const gal *g = v->g;
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < g->n; i++) {           /* those that follow over the others */
        const gal_song *s = &g->song[i]; const int x = gal_px(&v->cam, s->x), y = gal_py(&v->cam, s->y);
        if ((g->has && gal_fit(s->cost) > 120) != pass || x < -4 || y < -4 || x > GV_W + 4 || y > GV_H + 4 || (int)i == g->me || gi_kept(x, y)) continue;
        one(px, v, i, x, y);
    }
    for (int k = 0; k < m; k++) if (n[k].kind > NM_ISLE && n[k].kind < NM_KEEP) {        /* beside its own name, but not in another one */
        const int x = gal_px(&v->cam, g->song[n[k].i].x), y = gal_py(&v->cam, g->song[n[k].i].y); int in = 0;
        for (int j = 0; j < m; j++) in |= n[j].kind != NM_KEEP && x > n[j].x - 2 && x < n[j].x + n[j].w + 2 && y > n[j].y - 2 && y < n[j].y + n[j].h + 2;
        if (!in) one(px, v, (uint32_t)n[k].i, x, y);
    }
}
static void tonight(uint16_t *px, const gal_view *v)
{
    int was = -1, x0 = 0, y0 = 0;
    for (int k = 0; k < v->routes; k++) {
        const int i = v->route[k]; if (i < 0) continue;
        const int x = gal_px(&v->cam, v->g->song[i].x), y = gal_py(&v->cam, v->g->song[i].y); const unsigned a = 13 + (unsigned)(k + 1) * 15 / (unsigned)v->routes;
        if (was >= 0) gi_line(px, x0, y0, x, y, 0x8fa4c8, a, 0);
        gi_glow(px, x, y, 4, 0xaac0e4, 26); was = i; x0 = x; y0 = y;
    }
}
static void shade(uint16_t *px, const gal_name *n)           /* the land is darker behind an island's name, softly */
{
    const int x0 = n->x - 14, x1 = n->x + n->w + 14, y0 = n->y - 8, y1 = n->y + n->h + 8;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        const int a = x - x0 < x1 - x ? x - x0 : x1 - x, b = y - y0 < y1 - y ? y - y0 : y1 - y;
        gi_dot(px, x, y, 0x080c14, (unsigned)((a > 14 ? 14 : a) * (b > 8 ? 8 : b)) * 17 / 112);
    }
}
static uint16_t under(const uint16_t *px, const gal_name *n)         /* what a name lies on: its edges are mixed with it */
{
    const int x = n->x + n->w / 2, y = n->y + n->h / 2;
    return px[(y + GV_Y) * GV_W + x];
}
static void names(const ui_surface *s, const gal_view *v, const gal_name *n, int m)
{
    for (int k = m - 1; k >= 0; k--) {
        const gal_name *a = &n[k]; const int y = a->y + GV_Y; if (a->kind == NM_KEEP) continue;
        if (a->kind == NM_ISLE) shade(s->px, a);
        const uint16_t bg = under(s->px, a);
        if (a->kind == NM_CHOSEN) { ui_block(s, a->x, y, a->w, a->h, UI_SELECT, bg); ui_text(s, a->x + 6, y + 4, &UI_B, a->t, UI_BLACK, UI_SELECT); }
        else if (a->kind == NM_HERE) { ui_block(s, a->x, y, a->w, a->h, INK, bg); ui_text(s, a->x + 6, y + 4, &UI_B, a->t, UI_WHITE, INK); }
        else if (a->kind == NM_ISLE) {
            const int dim = v->g->isle[a->i].kind == GI_UNKNOWN;
            const uint16_t c = dim ? UI_DIM : UI_RGB(196, 208, 224);
            ui_text(s, a->x + (a->w - ui_text_w(&UI_B, a->t)) / 2, y + 1, &UI_B, a->t, c, bg);
            if (a->two) ui_text(s, a->x + (a->w - ui_text_w(&UI_B, a->t + a->two)) / 2, y + 17, &UI_B, a->t + a->two, c, bg);
        } else {
            const unsigned f = v->g->has ? gal_fit(v->g->song[a->i].cost) : 120;
            const uint32_t c = v->names || v->colour == GAL_FIT ? v->names && v->colour != GAL_FIT ? gi_mix(own(v->g, (uint32_t)a->i, v->colour), 0xffffff, 60) : gi_mix(0x6c7890, 0xffffff, f) : 0xc8d0dc;
            ui_text(s, a->x, y + 1, v->names && a->kind == NM_NEXT ? &UI_B : &UI_S, a->t, gi_565(a->kind == NM_NEXT ? 0xffffff : a->kind == NM_MARK ? 0xbcc8da : c), bg);
        }
    }
}
static void axes(const ui_surface *s)   /* SOUND: what left, right, up and down are */
{
    const uint16_t bg = UI_RGB(8, 12, 19);
    ui_text(s, 10, GV_Y + GV_H / 2 - 5, &UI_B, "DARK", UI_CYAN, bg); ui_text_right(s, GV_W - 10, GV_Y + GV_H / 2 - 5, &UI_B, "BRIGHT", UI_CYAN, bg);
    ui_text(s, (GV_W - ui_text_w(&UI_B, "DRIVING")) / 2, GV_Y + 6, &UI_B, "DRIVING", UI_CYAN, bg); ui_text(s, (GV_W - ui_text_w(&UI_B, "CALM")) / 2, GV_Y + GV_H - 18, &UI_B, "CALM", UI_CYAN, bg);      /* an island's own line is there */
}
static void map(const ui_surface *s, const gal_view *v, gal_back *b)
{
    if (v->sp) { gal_sky(s, v, b); return; }
    static gal_name n[NAMES_MOST]; const gal *g = v->g; uint16_t *px = s->px; const int m = gal_names(v, n);
    if (v->names) ui_fill(s, 0, GV_Y, GV_W, GV_H, INK);
    else {
        if (!b->ok || b->l != v->l || memcmp(&b->cam, &v->cam, sizeof b->cam)) { gal_land_draw(b->px, v->l, &v->cam, v->moves); b->l = v->l; b->cam = v->cam; b->ok = !v->moves; }
        memcpy(px + GV_Y * GV_W, b->px, sizeof b->px);
#ifdef UI_SEEN                                    /* Studio's tests: what was written there is under the map now */
        void ui_seen_fill(const ui_surface *, int, int, int, int);
        ui_seen_fill(&(ui_surface){ px, GV_W, 480 }, 0, GV_Y, GV_W, GV_H);
#endif
    }
    if (g->by == GAL_SOUND) axes(s);
    masked(n, m); if (!v->names) tonight(px, v); songs(px, v, n, m);
    const int here = g->me >= 0, hx = here ? gal_px(&v->cam, g->song[g->me].x) : 0, hy = here ? gal_py(&v->cam, g->song[g->me].y) : 0;
    if (v->sel >= 0) {
        const int x = gal_px(&v->cam, g->song[v->sel].x), y = gal_py(&v->cam, g->song[v->sel].y);
        if (here) gi_line(px, hx, hy, x, y, 0xffffff, 26, 1);
        gi_glow(px, x, y, 14, 0xfff6dc, 20); gi_ring(px, x, y, 8, 0xffffff);
    }
    names(s, v, n, m);
    if (here && hx > -20 && hx < GV_W + 20 && hy > -20 && hy < GV_H + 20) {
        gi_glow(px, hx, hy, 20, 0xffffff, 12); gi_ring(px, hx, hy, 13, 0xffffff);
        if (v->deck >= 0 && hy > 8 && hy < GV_H - 8) ui_deck(s, hx - UI_DECK_W / 2, hy + GV_Y - 8, 16, v->deck);
    }
}

/* ------------------------------------ words --------------------------------- */
void gal_legend(const ui_surface *s, const gal_view *v, int r, int y, uint16_t bg)
{
    if (v->colour == GAL_FIT) {
        r = ui_text_right(s, r, y, &UI_S, !v->g->has ? "load a song: what follows it lights up" : v->sp ? "gold = it follows well" : "bright = it follows well", UI_WHITE, bg) - 10;
    } else if (v->colour == GAL_KEY) {
        for (int k = 11; k >= 0; k--) {
            char t[8]; gal_key_text(2 * k, t, sizeof t);
            const int nr = t[0] >= '0' && t[0] <= '9', w = nr ? 23 : 29; if (nr) t[strlen(t) - 1] = 0;           /* 8A and 8B: 8 */
            r -= w; ui_fill(s, r, y - 3, w - 1, 17, gi_565(WHEEL[k])); ui_text(s, r + (w - 1 - ui_text_w(&UI_S, t)) / 2, y, &UI_S, t, UI_BLACK, gi_565(WHEEL[k]));
        }
        r -= 10;
    } else if (v->colour == GAL_ENERGY) {
        r = ui_text_right(s, r, y, &UI_S, "driving", UI_WHITE, bg) - 8;
        for (int k = 89; k >= 0; k--) { const uint32_t c = k < 45 ? gi_mix(0x3c5a96, 0x9c8a96, (unsigned)k * 256 / 45) : gi_mix(0x9c8a96, 0xffc878, (unsigned)(k - 45) * 256 / 45); ui_fill(s, --r, y - 1, 1, 13, gi_565(c)); }
        r = ui_text_right(s, r - 8, y, &UI_S, "calm", UI_WHITE, bg) - 10;
    } else {
        r = ui_text_right(s, r, y, &UI_S, "others", UI_WHITE, bg) - 14; ui_fill(s, r, y, 10, 11, gi_565(QUIET)); r -= 10;
        for (int k = gal_families(v->g) - 1; k >= 0; k--) { r = ui_text_right(s, r, y, &UI_S, v->g->lib.genre[k], UI_WHITE, bg) - 14; ui_fill(s, r, y, 10, 11, gi_565(FAMILY[k])); r -= 10; }
        return;                                  /* the names say it */
    }
    char t[24]; snprintf(t, sizeof t, "COLOUR %s", gal_colour_name[v->colour]);
    ui_text_right(s, r, y, &UI_S, t, UI_GREY, bg);
}
static void head(const ui_surface *s, const gal_view *v)
{
    int x = UI_PAD;
    ui_fill(s, 0, 0, GV_W, GV_Y, UI_BAR);
    for (int j = !v->folders; j < GAL_BYS; j++) {            /* in the order of xrr_gal_next: FOLDERS first, where there are any */
        const int k = j ? j - 1 : GAL_FOLDERS;
        const int w = ui_text_w(&UI_B, gal_by_name[k]) + 16;
        if (k == v->tab) { ui_block(s, x - 4, 4, w, 22, UI_SELECT, UI_BAR); ui_text(s, x + 4, 9, &UI_B, gal_by_name[k], UI_BLACK, UI_SELECT); } else ui_text(s, x + 4, 9, &UI_B, gal_by_name[k], UI_GREY, UI_BAR);
        x += w + 2;
    }
    if (v->msg && v->msg[0]) {
        static const uint16_t C[] = { [M_HINT] = UI_GREY, [M_DONE] = UI_GREEN, [M_WAIT] = UI_AMBER, [M_FAIL] = UI_RED };
        const int w = GV_W - x - 12; ui_block(s, x + 6, 3, w, 24, C[v->msgkind], UI_BAR); ui_text_fit(s, x + 16, 9, w - 20, &UI_B, v->msg, UI_BLACK, C[v->msgkind]);
    } else gal_legend(s, v, GV_W - UI_PAD, 10, UI_BAR);
}
/* ---- what is shown ---- */
static int joined(const char (*part)[GAL_PART], int parts, int from, const char *last, const char *n, char *o, size_t cap)       /* the first one, ".." for those before `from`, the others, the last one, how many */
{
    size_t k = 0; o[0] = 0;
    for (int i = 0; i < parts && k + 1 < cap; i++) {
        if (i && i < from) { if (i == 1) k += (size_t)snprintf(o + k, cap - k, " > .."); continue; }
        k += (size_t)snprintf(o + k, cap - k, "%s%s", i ? " > " : "", i == parts - 1 ? last : part[i]);
    }
    if (k + 1 < cap) k += (size_t)snprintf(o + k, cap - k, "%s", n);
    return k < cap;
}
int gal_path(const char (*part)[GAL_PART], int parts, int songs, const ui_font *f, int w, char *o, size_t cap)
{
    char n[32] = "", last[GAL_PART + 4]; o[0] = 0;
    if (!parts) return 0;
    if (songs >= 1000) snprintf(n, sizeof n, ", %d,%03d songs", songs / 1000, songs % 1000); else if (songs >= 0) snprintf(n, sizeof n, ", %d song%s", songs, songs == 1 ? "" : "s");
    snprintf(last, sizeof last, "%s", part[parts - 1]);
    for (int from = 1; from < parts || from == 1; from++) if (joined(part, parts, from, last, n, o, cap) && ui_text_w(f, o) <= w) return ui_text_w(f, o);
    for (size_t all = strlen(last), left = all; left > 6; ) {            /* the name itself: letters out of its middle, its end stays */
        left--; const size_t a = (left + 1) / 2, b = left / 2; const char *t = part[parts - 1];
        snprintf(last, sizeof last, "%.*s..%s", (int)a, t, t + all - b);
        if (joined(part, parts, parts - 1, last, n, o, cap) && ui_text_w(f, o) <= w) break;
    }
    return ui_text_w(f, o);
}
static int near_words(const gal_view *v, char *o, size_t cap)                /* at the top, beside the dots that say how near: the way nearer and further. How wide it is */
{
    const int most = v->level + 1 >= v->g->levels; o[0] = 0;
    if (v->wait || v->load || v->rows) return 0;
    const char *in = !most ? "HOLD PUSH: nearer" : v->into ? "HOLD PUSH: only this group" : "", *out = v->level ? "BACK: further" : v->up ? "HOLD BACK: level up" : "";
    snprintf(o, cap, "%s%s%s", in, in[0] && out[0] ? "   " : "", out);
    return ui_text_w(&UI_S, o);
}
int gal_near_x(const gal_view *v) { char t[80]; const int w = near_words(v, t, sizeof t); return GV_W - 14 - 12 * v->g->levels - (w ? w + 8 : 0); }
static int path(const gal_view *v, char *o, size_t cap)
{
    const int room = v->g->by == GAL_SOUND && !v->sp && !v->wait ? GV_W / 2 - 60 : gal_near_x(v) - UI_PAD - 12;     /* left of DRIVING, and of what is on the right */
    return gal_path(v->part, v->parts, v->wait ? v->how && v->how[0] ? 0 : -1 : (int)v->g->n, &UI_R, room, o, cap);
}
int gal_path_w(const gal_view *v) { char t[160]; const int w = path(v, t, sizeof t); return w ? w + UI_PAD + 4 : 0; }
static void above(const ui_surface *s, const gal_view *v)
{
    char t[160]; const int w = path(v, t, sizeof t);
    if (near_words(v, t, sizeof t)) {
        const int x = gal_near_x(v);
        ui_fill(s, x - 6, GV_Y, GV_W - x + 6, GP_H, INK); ui_text(s, x, GV_Y + 6, &UI_S, t, UI_GREY, INK);
        path(v, t, sizeof t);
    }
    if (!w) return;
    ui_fill(s, 0, GV_Y, w + UI_PAD + 4, GP_H, INK); ui_text(s, UI_PAD - 4, GV_Y + 4, &UI_R, t, UI_WHITE, INK);
}
static void corner(const ui_surface *s, const gal_view *v)   /* what is on the map, at its foot */
{
    char t[96] = ""; const gal *g = v->g; uint32_t seen = 0; int isles = 0, on = 0;
    if ((g->by == GAL_SOUND || v->colour == GAL_ENERGY) && v->read < v->of) snprintf(t, sizeof t, "Reading waveforms: %u of %u", (unsigned)v->read, (unsigned)v->of);
    else {
        for (int k = 0; k < v->routes; k++) if (v->route[k] >= 0) { on++; seen |= 1u << g->song[v->route[k]].isle; }
        for (; seen; seen &= seen - 1) isles++;
        if (on && !v->names) snprintf(t, sizeof t, "Tonight: %d song%s %s %d of %d %s", on, on == 1 ? "" : "s", v->sp ? "in" : "on", isles, g->isles, v->sp ? "groups" : "islands");
        else if (!v->parts) snprintf(t, sizeof t, "%u songs", (unsigned)g->n);
    }
    const int w = t[0] ? ui_text_w(&UI_S, t) + 16 : 0; const char *q = gal_where(g); const int z = ui_text_w(&UI_S, q) + 16;
    if (v->sp) { gi_words(s->px, UI_PAD - 4, GV_H - 14, &UI_S, t, 0x9aa6bc); gi_words(s->px, GV_W - z + 8, GV_H - 14, &UI_S, q, 0x9aa6bc); }
    else {
        ui_fill(s, 0, GV_Y + GV_H - 18, w, 18, INK); ui_text(s, UI_PAD - 4, GV_Y + GV_H - 14, &UI_S, t, UI_GREY, INK);
        ui_fill(s, GV_W - z, GV_Y + GV_H - 18, z, 18, INK); ui_text(s, GV_W - z + 8, GV_Y + GV_H - 14, &UI_S, q, UI_GREY, INK);
    }
    for (int k = 0; k < g->levels; k++) {        /* how near */
        const int x = GV_W - 12 - (g->levels - 1 - k) * 12; gi_glow(s->px, x, 11, 5, 0xffffff, k == v->level ? 22 : 7); if (k == v->level) gi_glow(s->px, x, 11, 3, 0xffffff, 32);
    }
}
static void card(const ui_surface *s, const gal_view *v)
{
    const gal *g = v->g; char t[120], why[80], bpm[12], key[8]; const int y = CARD_Y; int r = GV_W - UI_PAD, x = UI_PAD;
    ui_fill(s, 0, y, GV_W, 56, INK); ui_fill(s, 0, y, GV_W, 1, UI_LINE);
    if (v->sel < 0) { ui_text(s, x, y + 20, &UI_M, g->n ? "No other song here" : "No rekordbox library on a stick", UI_GREY, INK); return; }
    const gal_song *q = &g->song[v->sel]; const int fits = g->has && q->cost % GAL_USED < GAL_OUT;
    if (q->bpm) snprintf(bpm, sizeof bpm, BPM1_F, BPM1(q->bpm)); else snprintf(bpm, sizeof bpm, "?");
    gal_key_text(q->key, key, sizeof key);
    r = ui_text_right(s, r, y + 9, &UI_L, bpm, UI_WHITE, INK) - 18;
    if (q->key >= 0) r = ui_text_right(s, r, y + 9, &UI_L, key, q->mixes ? UI_GREEN : UI_WHITE, INK) - 18;
    if (v->nth > 0 && (!v->rows || fits)) { snprintf(t, sizeof t, v->rows ? "NEXT %d" : g->has ? v->nth == 1 ? "BEST" : "%d" : "%d", v->nth); const int w = ui_text_w(&UI_B, t) + 14; ui_ring(s, x, y + 10, w, 22, UI_GREY, INK); ui_text(s, x + 7, y + 15, &UI_B, t, UI_WHITE, INK); x += w + 10; }
    ui_text_fit(s, x, y + 10, r - x, &UI_L, q->title ? gal_text(g, q->title) : "Unknown song", UI_WHITE, INK);
    gal_why_text(g, (uint32_t)v->sel, why, sizeof why);
    r = ui_text_right(s, GV_W - UI_PAD, y + 38, &UI_R, why, g->has && !fits ? UI_AMBER : UI_WHITE, INK) - 20;
    if (v->listen) r = ui_text_right(s, r, y + 38, &UI_R, "in the headphones", UI_GREEN, INK) - 20;
    ui_text_fit(s, UI_PAD, y + 38, r - UI_PAD, &UI_R, gal_text(g, q->artist), UI_GREY, INK);
}
static int over(const gal_view *v, int h) { return v->rows ? gal_page_y(v) > GV_Y + GV_H - h - 40 ? GV_Y + 26 : CARD_Y - h - 8 : v->sel >= 0 && gal_py(&v->cam, v->g->song[v->sel].y) > GV_H - h - 40 ? GV_Y + GP_H + 4 : CARD_Y - h - 8; }      /* a box lies on the map, not on the chosen song */
static void box(const ui_surface *s, const gal_view *v)      /* PUSH: which deck? */
{
    const int decks = v->loads < 2 ? 2 : v->loads, hear = v->hear != 0, n = decks + hear + (v->off != 0), c = n > 4 ? 156 : n > 3 ? 194 : 206, w = n * c + 14, h = 92, x = (GV_W - w) / 2, y = over(v, h);
    ui_fill(s, x - 2, y - 2, w + 4, h + 4, UI_SELECT); ui_fill(s, x, y, w, h, INK);
    ui_text(s, x + 14, y + 10, &UI_B, "LOAD TO", UI_GREY, INK);
    for (int k0 = 0; k0 < n; k0++) {
        const int d = k0 - hear, on = v->load == (d < 0 ? -1 : d + 1), no = d >= decks, bx = x + 10 + k0 * c; const uint16_t bg = on ? UI_SELECT : UI_BAR; const fm_deck *k = d >= 0 && d < v->ndecks ? &v->decks[d] : NULL; char t[40];
        snprintf(t, sizeof t, d < 0 ? "PREVIEW" : "DECK %d", d + 1);
        ui_fill(s, bx, y + 30, c - 6, 52, bg); ui_text(s, bx + 12, y + 38, &UI_M, t, on ? UI_BLACK : no ? UI_GREY : UI_WHITE, bg);
        if (d < 0 || no) snprintf(t, sizeof t, "%s", no ? "is off" : "headphones"); else if (k && k->loaded && k->playing) snprintf(t, sizeof t, "plays, %s", k->left); else snprintf(t, sizeof t, "%s", k && k->loaded ? "does not play" : "no song");
        ui_text_fit(s, bx + 12, y + 63, c - 24, &UI_R, t, on ? UI_BLACK : UI_GREY, bg);
        if (k && k->air) ui_fill(s, bx + c - 26, y + 40, 10, 10, UI_RGB(255, 40, 32));
    }
}
static void foot(const ui_surface *s, const gal_view *v)
{
    const int n = v->ndecks < 2 ? 2 : v->ndecks, w = GV_W / n;
    ui_fill(s, 0, DECK_Y, GV_W, 480 - DECK_Y, UI_BLACK); ui_fill(s, 0, DECK_Y, GV_W, 1, UI_LINE);
    for (int d = 0; d < v->ndecks; d++) {
        const fm_deck *k = &v->decks[d]; const int x = d * w + UI_PAD, y = DECK_Y + 10; int r = (d + 1) * w - UI_PAD;
        if (d) ui_fill(s, d * w, DECK_Y + 6, 1, 22, UI_LINE);
        ui_deck(s, x, y - 4, 20, d);
        if (k->loaded) {
            r = ui_text_right(s, r, y, &UI_B, k->left, k->soon ? UI_RED : k->playing ? UI_WHITE : UI_GREY, UI_BLACK) - 10;
            if (n == 2) r = ui_text_right(s, r, y, &UI_B, k->bpm, UI_GREY, UI_BLACK) - 10;
            if (k->air) { ui_fill(s, r - 8, y + 2, 8, 8, UI_RGB(255, 40, 32)); r -= 16; }
        }
        ui_text_fit(s, x + UI_DECK_W + 8, y, r - x - UI_DECK_W - 8, &UI_R, k->msg[0] ? k->msg : k->loaded ? k->title : "No song", k->loaded ? UI_WHITE : UI_DIM, UI_BLACK);
    }
    static const char *const BOX[] = { "TURN", "which deck", "PUSH", "load", "BACK", "back" };
    const char *key = NULL, *const what = v->rows ? gal_page_again(v->tab, &key) : NULL, *const turn = v->updown ? "up, down" : "left, right", *const shift = v->updown ? "left, right" : "up, down";
    const char *const MAP[] = { "TURN", turn, "SHIFT + TURN", shift, "BEAT < >", v->rows ? "best next song" : "best fits", "TRACK MARK", "list", key, what };
    const int map = !v->wait, says[] = { map, map, map, 1, 1 };
    const char *const *h = v->load ? BOX : MAP; const int m = v->load ? 3 : 4 + (what != NULL); int x = UI_PAD, all = 2 * UI_PAD, of = 0, air; const int y = FOOT_Y + 3; char t[48];
    for (int k = 0; k < m; k++) if (v->load || says[k]) { snprintf(t, sizeof t, "%s: %s", h[2 * k], h[2 * k + 1]); all += ui_text_w(&UI_S, t); of++; }
    air = of > 1 ? (GV_W - all) / (of - 1) : 0; if (air > 22) air = 22; if (air < 8) air = 8;                 /* five of them stand closer */
    for (int k = 0; k < m; k++) if (v->load || says[k]) x = ui_hint(s, x, y, UI_I_N, h[2 * k], h[2 * k + 1], UI_GREY) + air;
}
void gal_draw(uint16_t *px, const gal_view *v, gal_back *b)
{
    const ui_surface s = { px, 800, 480 };
    if (v->wait) { ui_fill(&s, 0, GV_Y, GV_W, GV_H + 56, INK); ui_text(&s, (GV_W - ui_text_w(&UI_M, v->wait)) / 2, GV_Y + GV_H / 2, &UI_M, v->wait, v->how && v->how[0] ? UI_WHITE : UI_GREY, INK); if (v->how && v->how[0]) ui_text(&s, (GV_W - ui_text_w(&UI_R, v->how)) / 2, GV_Y + GV_H / 2 + 28, &UI_R, v->how, UI_GREY, INK); above(&s, v); }
    else {
        if (v->rows) gal_page(&s, v); else { map(&s, v, b); above(&s, v); corner(&s, v); }
        card(&s, v); if (v->load) box(&s, v);
    }
    if (!v->rows) head(&s, v); else if (v->wait) gal_page(&s, v);
    foot(&s, v);
}
