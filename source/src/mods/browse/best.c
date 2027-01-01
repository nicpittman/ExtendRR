/* best.c -- ExtendRR: BEST MATCHES, the songs of a stick that go best with one song (best.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "best.h"

#define NEAR 3
static const struct {
    /* what two songs have in common, in the points of mixes.h MIX_WEIGHTS: 10 = 1 % of tempo */
    uint16_t set[NEAR];                  /* side by side in a set, one between them, two between them */
    uint16_t list;                       /* in a playlist of one kind; a large one says no more than the genre */
    uint16_t artist, genre;
    /* and what counts against a song */
    uint16_t nokey;                      /* its key is not known: less sure than a good fit, better than a poor one */
    uint16_t played;                     /* it was on tonight: after all others */
    /* a playlist of one kind */
    uint16_t few, small, large;          /* songs: from few on; more than small counts less; more than large is a collection, not a list */
    uint16_t tempo;                      /* the middle eight tenths of its songs lie within so many percent .. */
    uint16_t travel;                     /* .. and its last third is no more than so many tenths of a percent off the first */
    uint16_t genres;                     /* so many percent of its songs are of one family; a song without a genre is of none */
    uint16_t whole;                      /* a list with more than so many percent of the stick says nothing at all */
} W = {
    .set = { 70, 55, 40 }, .list = 60, .artist = 35, .genre = 30,
    .nokey = 45, .played = 5000,
    .few = 6, .small = 40, .large = 150, .tempo = 4, .travel = 20, .genres = 75, .whole = 75,
};
#define LARGE 150                        /* W.large, for the room it takes */

/* ---------------------------------- playlists ------------------------------ */
static uint32_t octave(uint32_t v, uint32_t to) { while (v * 10 < to * 7) v *= 2; while (v * 10 > to * 14) v /= 2; return v; }      /* 87 is 174 */
static void sorted(uint32_t *v, uint32_t n)
{
    for (uint32_t i = 1; i < n; i++) { uint32_t x = v[i], k = i; for (; k && v[k - 1] > x; k--) v[k] = v[k - 1]; v[k] = x; }
}
static int one_tempo(const pick_lib *l, const uint32_t *e, uint32_t n)
{
    uint32_t v[LARGE], k = 0, third, a = 0, b = 0, mid;
    for (uint32_t i = 0; i < n; i++) if (l->song[e[i]].bpm) v[k++] = l->song[e[i]].bpm;
    if (k < W.few || k * 4 < n * 3) return 0;                /* not known */
    sorted(v, k); mid = v[k / 2]; k = 0;
    for (uint32_t i = 0; i < n; i++) if (l->song[e[i]].bpm) v[k++] = octave(l->song[e[i]].bpm, mid);
    third = k / 3;
    for (uint32_t i = 0; i < third; i++) { a += v[i]; b += v[k - 1 - i]; }
    if ((a > b ? a - b : b - a) > a / 1000 * W.travel) return 0;
    sorted(v, k);
    return (v[k - 1 - k / 10] - v[k / 10]) * 100 <= v[k / 10] * W.tempo;
}
static int one_genre(const pick_lib *l, const uint32_t *e, uint32_t n)
{
    uint16_t of[256] = { 0 }; uint32_t most = 0;
    for (uint32_t i = 0; i < n; i++) { const uint8_t g = l->song[e[i]].genre; if (g && g < 255 && ++of[g] > most) most = of[g]; }      /* 255: several (radio_pick.c) */
    return most * 100 >= n * W.genres;
}
int best_kind(const pick_lib *l, const pick_list *p)
{
    const uint32_t *e = l->entry + p->first, n = p->n;
    if (n > W.large || n * 100 > l->n * W.whole) return LIST_NOTHING;
    if (n >= W.few && one_genre(l, e, n) && one_tempo(l, e, n)) return LIST_VIBE;
    return p->by_hand ? LIST_SET : LIST_NOTHING;             /* in the order of the alphabet or of a date the next song is just the next one */
}

/* ------------------------------------ songs -------------------------------- */
static void give(pick_lib *l, uint32_t s, uint32_t points, uint32_t why) { points = points << 8 | why; if (l->place[s] < points) l->place[s] = points; }
/* the best that each song has in common with song me, by the playlists: l->place, points and reason */
void best_ties(pick_lib *l, uint32_t me)
{
    for (uint32_t i = 0; i < l->lists; i++) {
        const uint32_t *e = l->entry + l->list[i].first, n = l->list[i].n, kind = l->list[i].kind; uint32_t at = 0;
        if (kind == LIST_NOTHING) continue;
        for (; at < n; at++) {
            if (e[at] != me) continue;
            if (kind == LIST_VIBE) break;
            for (uint32_t d = 1; d <= NEAR; d++) {           /* it may stand there twice */
                if (at >= d) give(l, e[at - d], W.set[d - 1], BEST_SET);
                if (at + d < n) give(l, e[at + d], W.set[d - 1], BEST_SET);
            }
        }
        if (at == n) continue;
        const uint32_t off = n <= W.small ? 0 : (W.list - W.genre) * (n - W.small) / (W.large - W.small);
        for (uint32_t k = 0; k < n; k++) give(l, e[k], W.list - off, BEST_LIST);
    }
}
int best_rank(pick_lib *l, best_song *about, const mix_ask *ask, mix_fit *out, int cap)
{
    int me = pick_find(l, about->id), genre = 0; mix_rank r;
    for (uint32_t s = 0; me < 0 && about->what && s < l->n; s++) if (l->song[s].what == about->what) me = (int)s;
    for (int g = 0; about->genre[0] && g < l->genres; g++) if (!strcmp(l->genre[g], about->genre)) genre = g + 1;
    if (!l->n) return 0;
    memset(l->place, 0, l->n * sizeof *l->place);
    if (me >= 0) {
        genre = l->song[me].genre;
        if (!about->genre[0] && genre && genre <= l->genres) memcpy(about->genre, l->genre[genre - 1], PICK_NAME);
        best_ties(l, (uint32_t)me);
    }
    const uint32_t what = me < 0 ? about->what : l->song[me].what, artist = me < 0 ? 0 : l->song[me].artist;
    mix_begin(&r, out, cap);
    for (uint32_t s = 0; s < l->n; s++) {
        const pick_song *t = &l->song[s]; mix_fit f;
        if ((int)s == me || (what && t->what == what) || !mix_judge(ask, t->key, t->bpm, &f)) continue;
        if (artist && t->artist == artist) give(l, s, W.artist, BEST_ARTIST);
        if (genre && genre < 255 && t->genre == genre) give(l, s, W.genre, BEST_GENRE);
        if (f.rel == MIX_NOKEY) f.cost += W.nokey - MIX_WEIGHTS.key[MIX_NOKEY];
        f.cost += W.set[0] - (l->place[s] >> 8) + (t->used ? W.played : 0);
        f.same = (uint8_t)l->place[s]; f.at = s;
        mix_put(&r, &f);
    }
    return mix_end(&r);
}
