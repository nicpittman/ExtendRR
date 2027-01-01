/* gal_lib.c -- ExtendRR: GALAXY, the songs and lists it goes by (gal.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include <string.h>
#include "gal.h"

int gal_two(gal *g) { return (g->twin = calloc(g->cap + 1, sizeof *g->twin)) != NULL; }
int gal_kids(gal *g, uint32_t n) { g->kid_cap = n; return (g->kid = calloc(n + 1, sizeof *g->kid)) != NULL; }
int gal_begin(gal *g, uint32_t songs, uint32_t lists, uint32_t entries, uint32_t hist, size_t text)
{
    memset(g, 0, sizeof *g);
    g->me = -1; g->cap = songs; g->room = text + 1; g->hist_cap = hist + 1;
    g->song = calloc(songs + 1, sizeof *g->song); g->text = malloc(g->room);
    g->list_name = calloc(lists + 1, sizeof *g->list_name); g->hist = malloc(g->hist_cap * sizeof *g->hist);
    g->a = malloc((songs + 1) * sizeof *g->a); g->b = malloc((songs + 1) * sizeof *g->b); g->order = malloc((songs + 1) * sizeof *g->order);
    if (!pick_begin(&g->lib, songs, lists, entries) || !g->song || !g->text || !g->list_name || !g->hist || !g->a || !g->b || !g->order) return 0;
    g->text[0] = 0; g->used = 1;
    return 1;
}
void gal_free(gal *g)
{
    pick_free(&g->lib);
    free(g->song); free(g->text); free(g->list_name); free(g->hist); free(g->a); free(g->b); free(g->order); free(g->kid); free(g->twin);
    memset(g, 0, sizeof *g); g->me = -1;
}
size_t gal_size(const gal *g)
{
    return g->cap * (sizeof *g->song + 2 * sizeof *g->a + sizeof *g->order + sizeof *g->lib.song + 8) + g->room + g->hist_cap * 4 + g->lib.ecap * 4 + g->lib.lcap * (sizeof *g->lib.list + 4) + g->kid_cap * sizeof *g->kid + (g->twin ? g->cap * 4 : 0);
}
size_t (*gal_letters)(char *o, size_t cap, const char *t, size_t n);
static uint32_t keep(gal *g, const char *t)
{
    const size_t n = strlen(t), at = g->used;
    if (!n || g->used + 2 > g->room) return 0;   /* no room: it has no name */
    if (gal_letters) g->used += gal_letters(g->text + at, g->room - at, t, n) + 1;
    else { if (at + n + 1 > g->room) return 0; memcpy(g->text + at, t, n + 1); g->used += n + 1; }
    return (uint32_t)at;
}
void gal_add(gal *g, uint32_t id, const char *path, const char *title, const char *artist, const char *genre, uint32_t bpm, int key, int plays)
{
    if (g->n == g->cap) return;
    pick_add(&g->lib, id, path, title, artist, genre, bpm, key, 0, plays);
    const pick_song *p = &g->lib.song[g->n];
    g->song[g->n++] = (gal_song){ .id = id, .title = keep(g, title), .artist = keep(g, artist), .bpm = p->bpm, .key = p->key, .src = (uint8_t)(g->src & 3) };
}
void gal_add_kid(gal *g, const char *name, uint32_t id, int folder) { if (g->kids < g->kid_cap) g->kid[g->kids++] = (gal_kid){ .name = keep(g, name), .id = id, .folder = folder != 0 }; }
void gal_add_list(gal *g, const char *name, const uint32_t *song, uint32_t n, int by_hand)
{
    const uint32_t at = g->lib.lists;
    pick_add_list(&g->lib, at + 1, song, n, by_hand);
    if (g->lib.lists > at) g->list_name[at] = keep(g, name);
}
void gal_add_hist(gal *g, const uint32_t *song, uint32_t n)
{
    if (g->hists + n + 1 > g->hist_cap) return;
    for (uint32_t i = 0; i < n; i++) if (song[i] < g->n) { g->hist[g->hists++] = song[i]; if (g->song[song[i]].plays < 65535) g->song[song[i]].plays++; }
        else if (g->hists && g->hist[g->hists - 1] != GAL_END) g->hist[g->hists++] = GAL_END;      /* the two beside it were not played one after the other */
    if (g->hists && g->hist[g->hists - 1] != GAL_END) g->hist[g->hists++] = GAL_END;
}
void gal_end(gal *g)
{
    uint32_t m = 0;
    g->lib.few = g->n < 8 ? 1 : g->n < 96 ? g->n / 8 + (g->n < 16) : 0;      /* a short list: also a genre of a few songs has its name */
    pick_end(&g->lib);
    for (uint32_t i = 0; i < g->n; i++) {
        g->song[i].genre = g->lib.song[i].genre;
        if (g->song[i].kid && g->song[i].kid <= g->kids) g->kid[g->song[i].kid - 1].n++; else g->song[i].kid = 0;
        if (g->song[i].plays > 1) g->a[m++] = (gal_key){ 65535u - g->song[i].plays, i };         /* once is not often */
    }
    gal_sort(g->a, m);
    for (uint32_t i = 0; i < m && i < GAL_MARKS; i++) g->song[g->a[i].i].mark = (uint8_t)(i + 1);
}
int gal_find(const gal *g, int src, uint32_t id)
{
    for (uint32_t i = 0; id && i < g->n; i++) {
        const gal_song *s = &g->song[i];
        if ((s->id == id && (!src || !s->src || s->src == src)) || (g->twin && g->twin[i] == id && s->src != src)) return (int)i;
    }
    return -1;
}

/* ------------------------------ small things ------------------------------- */
static int before(gal_key a, gal_key b) { return a.k != b.k ? a.k < b.k : a.i < b.i; }
void gal_sort(gal_key *v, uint32_t n)            /* a heap: no memory, no surprise in the worst case */
{
    if (n < 2) return;
    for (uint32_t s = n / 2, e = n; ; ) {
        gal_key x; uint32_t i;
        if (s) x = v[i = --s]; else { if (!--e) return; x = v[e]; v[e] = v[0]; i = 0; }
        for (uint32_t k; (k = 2 * i + 1) < e; i = k) {
            if (k + 1 < e && before(v[k], v[k + 1])) k++;
            if (!before(x, v[k])) break;
            v[i] = v[k];
        }
        v[i] = x;
    }
}
uint32_t gal_root(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; }
    return r;
}
int gal_sin(uint32_t t)
{
    static const uint16_t Q[33] = { 0, 1608, 3212, 4808, 6393, 7962, 9512, 11039, 12539, 14010, 15446, 16846, 18204, 19519, 20787, 22005, 23170, 24279, 25329, 26319, 27245, 28105, 28898, 29621, 30273, 30852, 31356, 31785, 32137, 32412, 32609, 32728, 32767 };
    t &= 65535;
    const uint32_t h = t & 32767, q = h > 16384 ? 32768 - h : h, i = q >> 9, f = q & 511;
    const int v = i == 32 ? Q[32] : Q[i] + (int)((Q[i + 1] - Q[i]) * f >> 9);
    return t >= 32768 ? -v : v;
}
static unsigned knot(uint32_t x, uint32_t y) { uint32_t v = x * 374761393u + y * 668265263u; v = (v ^ v >> 13) * 1274126177u; return (v ^ v >> 16) & 255; }
unsigned gal_noise(int x, int y)
{
    const uint32_t kx = (uint32_t)(x >> 8), ky = (uint32_t)(y >> 8); unsigned fx = (unsigned)x & 255, fy = (unsigned)y & 255;
    fx = fx * fx * (768 - 2 * fx) >> 16; fy = fy * fy * (768 - 2 * fy) >> 16;
    const unsigned a = knot(kx, ky) * (256 - fx) + knot(kx + 1, ky) * fx, b = knot(kx, ky + 1) * (256 - fx) + knot(kx + 1, ky + 1) * fx;
    return (a * (256 - fy) + b * fy) >> 16;
}
