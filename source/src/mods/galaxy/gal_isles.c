/* gal_isles.c -- ExtendRR: GALAXY, which songs are an island, and what it is called (gal.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A name says what is on the island: a key, a genre, the DJ's own playlist, or for the sound a tempo and plain words that hold for its songs.
 * Songs of which that is not known stand together and it says so. Nothing in here looks at what plays.
 */
#include <stdio.h>
#include <string.h>
#include "gal.h"

#define MOST (g->look >= GAL_STARS ? 10u : 16u)  /* islands of SOUND, playlists of SETS */
#define MOST_KEPT 16
#define MOST_KIDS 14                             /* FOLDERS: so many have an island of their own, the largest */
#define MOST_ROWS 11                             /* with GAL_ROWS: so many genres and folders, and two more rows for the others and the unknown ones */
#define NO 255

static uint32_t few(const gal *g) { const uint32_t v = g->n / 60; return v < 3 ? 3 : v; }       /* fewer songs are no island of their own */

/* raw[]: a group for each song, 0 .. 254. The groups that have songs become islands in the order of their numbers */
static void number(gal *g, const uint8_t *raw)
{
    uint8_t to[256]; uint32_t n[256] = { 0 };
    for (uint32_t i = 0; i < g->n; i++) n[raw[i]]++;
    g->isles = 0; memset(g->isle, 0, sizeof g->isle);
    for (int k = 0; k < 256; k++) {
        to[k] = (uint8_t)(g->isles < GAL_ISLES ? g->isles : GAL_ISLES - 1);
        if (n[k] && g->isles < GAL_ISLES) { g->isle[g->isles].gap = (uint32_t)k; g->isle[g->isles++].n = n[k]; }     /* gap: the group, until gal_place */
    }
    for (uint32_t i = 0; i < g->n; i++) g->song[i].isle = to[raw[i]];
}
static void name(gal_isle *s, const char *t, int kind) { snprintf(s->name, sizeof s->name, "%s", t); s->kind = (uint8_t)kind; }

/* ---------------------------------- the key --------------------------------- */
static void harmonic(gal *g, uint8_t *raw)
{
    for (uint32_t i = 0; i < g->n; i++) raw[i] = (uint8_t)(g->song[i].key < 0 ? 12 : g->song[i].key / 2);
    number(g, raw);
    for (int k = 0; k < g->isles; k++) {
        char a[8], b[8], t[GAL_NAME]; int has[2] = { 0, 0 }; const int nr = (int)g->isle[k].gap;
        if (nr == 12) { name(&g->isle[k], g->look == GAL_ROWS ? "NO KEY" : "KEY NOT KNOWN", GI_UNKNOWN); continue; }
        for (uint32_t i = 0; i < g->n; i++) if (g->song[i].isle == k) has[g->song[i].key & 1] = 1;
        gal_key_text(2 * nr, a, sizeof a); gal_key_text(2 * nr + 1, b, sizeof b);
        snprintf(t, sizeof t, "%s%s%s", has[0] ? a : "", has[0] && has[1] ? "  " : "", has[1] ? b : "");
        name(&g->isle[k], t, GI_KNOWN); g->isle[k].hue = (uint8_t)nr;
    }
}

/* --------------------------------- the genre -------------------------------- */
static uint32_t middle_bpm(gal *g, int isle)     /* x 100, 0 = none has one */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < g->n; i++) if (g->song[i].isle == isle && g->song[i].bpm) g->a[n++] = (gal_key){ g->song[i].bpm, i };
    gal_sort(g->a, n);
    return n ? g->a[n / 2].k : 0;
}
static void genre(gal *g, uint8_t *raw)
{
    uint32_t cut[PICK_GENRES + 1] = { 0 };
    for (uint32_t i = 0; i < g->n; i++) { const int v = g->song[i].genre; raw[i] = (uint8_t)(!v ? 201 : v > g->lib.genres || (g->look == GAL_STARS && v > 9) || (g->look == GAL_ROWS && v > MOST_ROWS) ? 200 : 2 * v); }
    number(g, raw);
    for (int k = 0; k < g->isles && g->look != GAL_ROWS; k++) if (g->isle[k].gap < 200 && g->isle[k].n > 60 && g->isle[k].n * 3 > g->n) cut[g->isle[k].gap / 2] = middle_bpm(g, k);
    for (uint32_t i = 0; i < g->n; i++) { const int v = g->song[i].genre; if (v && raw[i] < 200 && cut[v] && g->song[i].bpm >= cut[v]) raw[i]++; }      /* the faster half of a very large one */
    number(g, raw);
    for (int k = 0; k < g->isles; k++) {
        const int v = (int)g->isle[k].gap; char t[GAL_NAME];
        if (v == 201) { name(&g->isle[k], "NO GENRE", GI_UNKNOWN); continue; }
        if (v == 200) { name(&g->isle[k], "OTHER GENRES", GI_KNOWN); continue; }
        const uint32_t bpm = cut[v / 2] ? middle_bpm(g, k) : 0;
        snprintf(t, sizeof t, "%.20s", g->lib.genre[v / 2 - 1]);
        if (bpm) snprintf(t + strlen(t), sizeof t - strlen(t), " %u", (unsigned)(bpm + 50) / 100);
        name(&g->isle[k], t, GI_KNOWN);
    }
}

/* ------------------------------- the playlists ------------------------------ */
/* a song belongs to the smallest playlist it stands in: that says the most about it */
static void sets(gal *g, uint8_t *raw)
{
    const pick_lib *l = &g->lib; uint32_t kept[MOST_KEPT]; uint32_t m = 0; int whole = 0;    /* whole: one list has nearly all of them, as when that list is what is shown */
    const uint32_t lists = l->lists;
    memset(g->order, 0, g->n * sizeof *g->order);            /* here: the smallest list so far, from 1 */
    for (uint32_t i = 0; i < lists; i++) {
        const pick_list *p = &l->list[i];
        whole |= p->n * 4 > g->n * 3;
        if (p->n < 3 || p->n * 4 > g->n * 3 || !g->list_name[i]) continue;                    /* nothing, or the whole stick */
        for (uint32_t k = 0; k < p->n; k++) { uint32_t *o = &g->order[l->entry[p->first + k]]; if (!*o || p->n < l->list[*o - 1].n) *o = i + 1; }
    }
    uint32_t nk = 0;                             /* the lists that are home to the most songs stay; g->b holds up to n */
    for (uint32_t i = 0; i < g->n; i++) if (g->order[i]) g->b[nk++] = (gal_key){ g->order[i], i };
    gal_sort(g->b, nk);
    for (uint32_t i = 0, e; i < nk; i = e) { for (e = i; e < nk && g->b[e].k == g->b[i].k; e++) { } if ((e - i) * 2 >= few(g) && e - i > 2) g->a[m++] = (gal_key){ 0xffffffffu - (e - i), g->b[i].k - 1 }; }
    gal_sort(g->a, m);
    if (m > MOST) m = MOST;
    for (uint32_t i = 0; i < m; i++) kept[i] = g->a[i].i;
    for (uint32_t i = 0; i < g->n; i++) {
        raw[i] = (uint8_t)(g->order[i] ? 200 : g->song[i].plays ? 201 : 202);
        for (uint32_t k = 0; k < m; k++) if (g->order[i] == kept[k] + 1) raw[i] = (uint8_t)k;
    }
    for (uint32_t k = m; k-- > 0; ) {            /* one whose list did not stay: the smallest of those that did and have it */
        const pick_list *p = &l->list[kept[k]];
        for (uint32_t e = 0; e < p->n; e++) { const uint32_t s = l->entry[p->first + e]; if (raw[s] == 200 || (raw[s] < 200 && g->order[s] != kept[raw[s]] + 1 && l->list[kept[raw[s]]].n > p->n)) raw[s] = (uint8_t)k; }
    }
    number(g, raw);
    for (int k = 0; k < g->isles; k++) {
        const uint32_t v = g->isle[k].gap;
        if (v == 200) name(&g->isle[k], g->look == GAL_ROWS ? "OTHER LISTS" : "SMALL PLAYLISTS", GI_KNOWN);
        else if (v == 201) name(&g->isle[k], g->look == GAL_ROWS ? "NO LIST, PLAYED" : whole ? "PLAYED, IN NO OTHER PLAYLIST" : "PLAYED, IN NO PLAYLIST", GI_UNKNOWN);
        else if (v == 202) name(&g->isle[k], g->look == GAL_ROWS ? "NO LIST" : whole ? "IN NO OTHER PLAYLIST" : "IN NO PLAYLIST", GI_UNKNOWN);
        else { name(&g->isle[k], gal_text(g, g->list_name[kept[v]]), GI_KNOWN); g->isle[k].list = kept[v] + 1; }
    }
}

/* -------------------------------- the folders ------------------------------- */
/* what is right below the folder that is shown: gal_song.kid says it. The largest have their own island, the others share one */
static void folders(gal *g, uint8_t *raw)
{
    uint32_t kept[MOST_KIDS], m = 0; const uint32_t most = g->look == GAL_ROWS ? MOST_ROWS : MOST_KIDS;
    for (uint32_t k = 0; k < g->kids; k++) if (g->kid[k].n) {                /* those with the most songs, the largest first; few, so each finds its place in the row */
        uint32_t at = m; while (at && g->kid[kept[at - 1]].n < g->kid[k].n) at--;
        if (at == most) continue;
        if (m < most) m++;
        for (uint32_t j = m - 1; j > at; j--) kept[j] = kept[j - 1];
        kept[at] = k;
    }
    if (g->look == GAL_ROWS) for (uint32_t k = 1; k < m; k++) { const uint32_t v = kept[k]; uint32_t j = k; for (; j && kept[j - 1] > v; j--) kept[j] = kept[j - 1]; kept[j] = v; }      /* one below the other as in rekordbox */
    for (uint32_t i = 0; i < g->n; i++) {
        raw[i] = g->song[i].kid ? 200 : 202;
        for (uint32_t k = 0; k < m; k++) if (g->song[i].kid == kept[k] + 1) raw[i] = (uint8_t)k;
    }
    number(g, raw);
    for (int k = 0; k < g->isles; k++) {
        const uint32_t v = g->isle[k].gap; const char *t = v < 200 ? gal_text(g, g->kid[kept[v]].name) : "";
        if (v == 200) name(&g->isle[k], g->look == GAL_ROWS ? "OTHER LISTS" : "SMALLER LISTS", GI_KNOWN);
        else if (v == 202) name(&g->isle[k], g->look == GAL_ROWS ? "NO LIST" : "IN NO PLAYLIST", GI_UNKNOWN);
        else name(&g->isle[k], t[0] ? t : "NO NAME", GI_KNOWN);
    }
}

/* --------------------------------- the sound -------------------------------- */
typedef struct { uint32_t n, of[2], bpm, bpms; uint8_t live; } cell;
#define ZONES 8
#define CELLS (ZONES * 9)
static int zone(uint32_t bpm)                    /* fixed, so that a new song moves no border; 0 = no BPM */
{
    static const uint16_t UP[ZONES - 2] = { 10000, 11400, 12300, 13100, 14200, 16000 };
    int z = 1;
    if (!bpm) return 0;
    while (z < ZONES - 1 && bpm >= UP[z - 1]) z++;
    return z;
}
static uint32_t apart(const cell *a, const cell *b)          /* 1 % of tempo as much as 2.5 % of the stick on an axis */
{
    uint32_t d = 0;
    for (int k = 0; k < 2; k++) { const uint32_t x = a->of[k] / a->n, y = b->of[k] / b->n; d += x > y ? x - y : y - x; }
    const uint32_t x = a->bpms ? a->bpm / a->bpms : 0, y = b->bpms ? b->bpm / b->bpms : 0;
    return !x || !y ? d + (x == y ? 0 : 100) : d + (x > y ? x - y : y - x) * 640 / (x + y) * 2;
}
static void words(char *o, size_t cap, const cell *c, const char *genre)     /* only what holds for the songs there */
{
    const uint32_t b = c->of[0] / c->n, d = c->of[1] / c->n; const char *const x = b < 98 ? "dark" : b > 157 ? "bright" : "", *const y = d < 98 ? "calm" : d > 157 ? "driving" : "";
    char bpm[8] = "";
    if (c->bpms) snprintf(bpm, sizeof bpm, "%u", (unsigned)(c->bpm / c->bpms + 50) / 100);
    snprintf(o, cap, "%s%s%s%s%s%s%s", bpm, x[0] && bpm[0] ? " " : "", x, y[0] ? " " : "", y, genre[0] ? " " : "", genre[0] ? genre : !x[0] && !y[0] ? " balanced" : "");
}
static void add(cell *to, cell *c) { to->n += c->n; to->of[0] += c->of[0]; to->of[1] += c->of[1]; to->bpm += c->bpm; to->bpms += c->bpms; c->live = 0; }
static void most_genre(const gal *g, const uint8_t *raw, int k, uint32_t n, char *o, size_t cap)        /* of island k: the genre that six of ten share */
{
    uint32_t of[256] = { 0 }; o[0] = 0;
    for (uint32_t i = 0; i < g->n; i++) if (raw[i] == k) of[g->song[i].genre]++;
    for (int v = 1; v <= g->lib.genres; v++) if (of[v] * 10 >= n * 6) { size_t j = 0; for (const char *t = g->lib.genre[v - 1]; t[j] && j + 1 < cap; j++) o[j] = (char)(t[j] >= 'A' && t[j] <= 'Z' ? t[j] + 32 : t[j]); o[j] = 0; }
}
static void sound(gal *g, uint8_t *raw)
{
    static cell c[CELLS]; static char nm[CELLS][GAL_NAME]; uint8_t to[CELLS]; int live = 0;
    memset(c, 0, sizeof c);
    for (uint32_t i = 0; i < g->n; i++) {
        const gal_song *s = &g->song[i]; raw[i] = s->sound == SND_NONE ? 200 : s->sound == SND_HAS_NONE ? 201 : 0;
        if (raw[i]) continue;
        const int k = zone(s->bpm) * 9 + (s->rank[0] < 85 ? 0 : s->rank[0] < 171 ? 1 : 2) * 3 + (s->rank[1] < 85 ? 0 : s->rank[1] < 171 ? 1 : 2);
        raw[i] = (uint8_t)k; c[k].n++; c[k].of[0] += s->rank[0]; c[k].of[1] += s->rank[1]; c[k].bpm += s->bpm; c[k].bpms += s->bpm != 0;
    }
    for (int k = 0; k < CELLS; k++) { to[k] = (uint8_t)k; live += c[k].live = c[k].n != 0; }
    for (;;) {                                   /* the smallest joins the one nearest to it, until none is too small and there are not too many; two with the same name are one */
        int s = -1, t = -1, same = 0;
        for (int k = 0; k < CELLS; k++) if (c[k].live && (s < 0 || c[k].n < c[s].n)) s = k;
        if (live < 2) break;
        if (c[s].n >= few(g) && live <= (int)MOST) {
            for (int k = 0; k < CELLS; k++) { char ge[16]; if (c[k].live) { for (uint32_t i = 0; i < g->n; i++) if (raw[i] < CELLS) raw[i] = to[raw[i]]; for (int j = 0; j < CELLS; j++) to[j] = (uint8_t)j; most_genre(g, raw, k, c[k].n, ge, sizeof ge); words(nm[k], sizeof nm[k], &c[k], ge); } }
            for (int k = 0; k < CELLS && !same; k++) for (int j = k + 1; c[k].live && j < CELLS && !same; j++) if (c[j].live && !strcmp(nm[k], nm[j])) { t = k; s = j; same = 1; }
            if (!same) break;
        } else for (int k = 0; k < CELLS; k++) if (c[k].live && k != s && (t < 0 || apart(&c[k], &c[s]) < apart(&c[t], &c[s]))) t = k;
        add(&c[t], &c[s]); live--;
        for (int k = 0; k < CELLS; k++) if (to[k] == s) to[k] = (uint8_t)t;
    }
    for (uint32_t i = 0; i < g->n; i++) if (raw[i] < CELLS) raw[i] = to[raw[i]];
    number(g, raw);
    for (int k = 0; k < g->isles; k++) {
        const uint32_t v = g->isle[k].gap; char ge[16];
        if (v == 200) { name(&g->isle[k], "NOT READ YET", GI_UNKNOWN); continue; }
        if (v == 201) { name(&g->isle[k], "NO WAVEFORM", GI_UNKNOWN); continue; }
        most_genre(g, raw, (int)v, g->isle[k].n, ge, sizeof ge); words(nm[0], sizeof nm[0], &c[v], ge);
        name(&g->isle[k], nm[0], GI_KNOWN);
    }
}

/* GAL_ROWS: the groups from slow to fast, so that rows which stand together go together and a line up or down is a short way; without a BPM, the
 * others and the unknown ones last. The keys stay in their own order */
static void by_tempo(gal *g)
{
    uint32_t bpm[GAL_ISLES + 1]; uint8_t of[GAL_ISLES + 1], to[GAL_ISLES + 1]; gal_isle was[GAL_ISLES + 1];
    for (int k = 0; k < g->isles; k++) {
        const uint32_t v = middle_bpm(g, k); int j = k; bpm[k] = g->isle[k].gap >= 200 ? 0x10000000u + g->isle[k].gap : v ? v : 0x0fffffffu;
        for (; j && bpm[of[j - 1]] > bpm[k]; j--) of[j] = of[j - 1];
        of[j] = (uint8_t)k;
    }
    memcpy(was, g->isle, sizeof was);
    for (int k = 0; k < g->isles; k++) { g->isle[k] = was[of[k]]; to[of[k]] = (uint8_t)k; }
    for (uint32_t i = 0; i < g->n; i++) g->song[i].isle = to[g->song[i].isle];
}

void gal_isles(gal *g, int by)
{
    uint8_t *raw = (uint8_t *)g->lib.link;       /* one byte for each song; pick_next's own room, which nobody else needs here */
    g->by = by; g->isles = 0;
    if (!g->n) return;
    if (by == GAL_HARMONIC) harmonic(g, raw); else if (by == GAL_GENRE) genre(g, raw); else if (by == GAL_SETS) sets(g, raw); else if (by == GAL_FOLDERS) folders(g, raw); else sound(g, raw);
    if (g->look == GAL_ROWS && by != GAL_HARMONIC && !(by == GAL_FOLDERS && g->twin)) by_tempo(g);          /* twin: the groups are the two sticks */
}
