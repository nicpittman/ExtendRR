/* gal_follow.c -- ExtendRR: GALAXY, how well one song follows another (gal.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Key and tempo are judged by ../browse/mixes.c, lists by ../browse/best.c, as in BEST MATCHES and Radio. What is added here is in the table W.
 */
#include <stdio.h>
#include <string.h>
#include "gal.h"

/* in the points of mixes.h: 10 = 1 % of tempo */
static const struct {
    uint16_t nokey, nobpm;                       /* not known: less sure than a good fit */
    uint16_t clash, step;                        /* the keys do not mix, and for each step between them on the wheel */
    uint16_t far, most;                          /* the tempo is out of reach, and at most so much for how far */
    uint16_t sound, unread;                      /* half a percent of the stick apart on both axes; its waveform is not known */
    uint16_t apart, after[3];                    /* SETS: nothing in common; played right after it once, twice, more often */
    uint16_t other, nogenre;                     /* another genre; one of the two is not known */
} W = {
    .nokey = 45, .nobpm = 60, .clash = 100, .step = 10, .far = 300, .most = 500,
    .sound = 3, .unread = 150, .apart = 120, .after = { 60, 90, 110 }, .other = 90, .nogenre = 60,
};

void (*gal_key_words)(const char *key, char *o, size_t cap);
void gal_key_text(int key, char *o, size_t cap)
{
    char t[8];
    if (key < 0 || key > 23) { snprintf(o, cap, "%s", "no key"); return; }
    snprintf(t, sizeof t, "%d%c", key / 2 + 1, key & 1 ? 'B' : 'A');
    if (gal_key_words) gal_key_words(t, o, cap); else snprintf(o, cap, "%s", t);
}

static int steps(int a, int b) { const int d = (b / 2 - a / 2 + 12) % 12; return (d > 6 ? 12 - d : d) + ((a ^ b) & 1); }
/* 0.01 % from what plays to b, at the nearest of half, the same and double time */
static int apart(uint32_t a, uint32_t b)
{
    while (b * 10 < a * 7) b *= 2;
    while (b * 10 > a * 14) b /= 2;
    return b ? (int)(a * 10000u / b) - 10000 : 0;            /* a, b < 100,000 */
}
uint32_t gal_follow(const gal_pair *p, mix_fit *f, uint8_t *why)
{
    static const mix_ask NONE = { -1, 0, 0, 0, 0 };
    const mix_ask *ask = p->ask ? p->ask : &NONE; uint32_t m; int fits = mix_judge(ask, p->key, p->bpm, f);
    *why = WHY_KEY;
    if (fits) m = f->cost - (f->rel == MIX_NOKEY ? MIX_WEIGHTS.key[MIX_NOKEY] - W.nokey : 0) - (f->nobpm ? MIX_WEIGHTS.nobpm - W.nobpm : 0);
    else {
        mix_ask any = *ask; any.key = -1;
        const int known = p->key >= 0 && ask->key >= 0;
        if ((!p->bpm || !ask->bpm) && !known) { *f = (mix_fit){ .rel = MIX_NOKEY, .nobpm = 1 }; m = W.far + W.most; *why = WHY_NOTHING; }
        else if (known && (!p->bpm || !ask->bpm || mix_judge(&any, -1, p->bpm, f))) {
            m = W.clash + W.step * (uint32_t)steps(ask->key, p->key) + (p->bpm && ask->bpm ? f->cost - MIX_WEIGHTS.key[MIX_NOKEY] : W.nobpm); *why = WHY_CLASH;
            f->nobpm = !p->bpm || !ask->bpm;
        } else {
            const int d = apart(ask->bpm, p->bpm), by = (d < 0 ? -d : d) / 10;
            *f = (mix_fit){ .rel = MIX_NOKEY, .tempo = (int16_t)(d > 9999 ? 9999 : d) }; m = W.far + (uint32_t)(by > W.most ? W.most : by); *why = WHY_TEMPO;
        }
    }
    uint32_t c = m;
    if (p->by == GAL_SOUND) {
        const int known = (p->sound_a == SND_BANDS || p->sound_a == SND_LEVEL) && (p->sound_b == SND_BANDS || p->sound_b == SND_LEVEL);
        uint32_t d = 0;
        for (int k = 0; k < 2; k++) d += (uint32_t)(p->rank_a[k] > p->rank_b[k] ? p->rank_a[k] - p->rank_b[k] : p->rank_b[k] - p->rank_a[k]);
        c = m / 2 + (known ? d * 100 / 255 * W.sound / 2 : W.unread);
        if (known && fits) *why = WHY_SOUND;
    } else if (p->by == GAL_SETS || p->by == GAL_FOLDERS) {
        const uint32_t after = p->after ? W.after[p->after > 3 ? 2 : p->after - 1] : 0;
        if (after && !fits && *why == WHY_CLASH) { fits = 1; m = W.clash + W.nokey; }        /* the DJ has done it, so it goes; once may have been chance */
        c = m / 2 + W.apart - (after > p->tie ? after : p->tie);
        if (fits && after) *why = WHY_AFTER; else if (fits && p->tie) *why = WHY_TIE;
    } else if (p->by == GAL_GENRE) {
        const int known = p->genre_a && p->genre_b && p->genre_a < 255 && p->genre_b < 255, same = known && p->genre_a == p->genre_b;
        c = m + (same ? 0 : known ? W.other : W.nogenre);
        if (fits && same) *why = WHY_GENRE;
    }
    return fits ? c : c + GAL_OUT;
}
unsigned gal_fit(uint32_t cost) { return cost >= GAL_OUT ? 0 : cost >= 220 ? 35 : 255 - cost; }

/* ------------------------------ what plays now ----------------------------- */
static void judge(gal *g, uint32_t i)
{
    gal_song *s = &g->song[i]; mix_fit f; const uint32_t tie = g->lib.place[i];          /* GAL_ROWS: the best next songs are the same ones, however the map is arranged */
    const gal_pair p = { g->look == GAL_ROWS && g->by != GAL_SOUND ? GAL_FOLDERS : g->by, &g->ask, s->key, s->bpm, g->genre, s->genre, g->sound, s->sound, { g->rank[0], g->rank[1] }, { s->rank[0], s->rank[1] }, s->times, (uint8_t)(tie >> 8), (uint8_t)tie };
    uint32_t c = gal_follow(&p, &f, &s->why);
    if (g->lib.song[i].used) c += GAL_USED;
    s->cost = (uint16_t)c; s->tempo = f.tempo; s->tie = (uint8_t)tie; s->mixes = (uint8_t)(g->has && mix_judge(&g->ask, s->key, s->bpm, &f) && f.rel < MIX_NOKEY);
}
void gal_centre(gal *g, int src, uint32_t id, uint32_t what, const char *genre, const mix_ask *ask)
{
    g->me = gal_find(g, src, id); g->has = ask != NULL; g->orders = 0; g->what = what; g->genre = 0; g->sound = SND_NONE;
    if (ask) g->ask = *ask; else g->ask = (mix_ask){ .key = -1 };
    for (uint32_t i = 0; g->me < 0 && what && i < g->n; i++) if (g->lib.song[i].what == what) g->me = (int)i;      /* a copy of it is here */
    for (int k = 0; genre && genre[0] && k < g->lib.genres; k++) if (!strcmp(g->lib.genre[k], genre)) g->genre = (uint8_t)(k + 1);
    if (g->n) memset(g->lib.place, 0, g->n * sizeof *g->lib.place);
    for (uint32_t i = 0; i < g->n; i++) g->song[i].times = 0;
    if (g->me >= 0) {
        const gal_song *s = &g->song[g->me];
        g->genre = s->genre; g->sound = s->sound; g->rank[0] = s->rank[0]; g->rank[1] = s->rank[1]; g->what = g->lib.song[g->me].what;
        best_ties(&g->lib, (uint32_t)g->me);
        for (uint32_t i = 0; i + 1 < g->hists; i++) if (g->hist[i] == (uint32_t)g->me && g->hist[i + 1] != GAL_END && g->song[g->hist[i + 1]].times < 99) g->song[g->hist[i + 1]].times++;
    }
    uint32_t n = 0;
    for (uint32_t i = 0; i < g->n; i++) {
        if (g->has) judge(g, i); else { g->song[i].cost = 0; g->song[i].tempo = 0; g->song[i].why = WHY_NOTHING; }
        if ((int)i == g->me || (g->has && g->what && g->lib.song[i].what == g->what)) continue;
        g->a[n++] = (gal_key){ g->has ? g->song[i].cost : 65535u - g->song[i].plays, i };       /* nothing plays: the most played first */
    }
    gal_sort(g->a, n);
    for (int k = 0; k < g->isles; k++) { g->isle[k].fits = 0; g->isle[k].best = -1; }
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t s = g->order[i] = g->a[i].i; gal_isle *o = &g->isle[g->song[s].isle];
        if (o->best < 0) o->best = (int)s;
        o->fits += g->has && g->song[s].cost < GAL_OUT;
    }
    g->orders = n;
}

/* ---------------------------------- in words ------------------------------- */
static void reason(const gal *g, const gal_song *s, char *o, size_t cap)
{
    static const char *const REL[] = { [MIX_SAME] = "same key", [MIX_RELATIVE] = "same notes, other mood", [MIX_UP] = "one key up", [MIX_DOWN] = "one key down", [MIX_BOOST] = "energy boost" };
    static const char *const TIE[] = { [BEST_SET] = "close in a set", [BEST_LIST] = "same playlist" };
    mix_fit f; o[0] = 0;
    switch (s->why) {
    case WHY_KEY: if (mix_judge(&g->ask, s->key, s->bpm, &f) && f.rel < MIX_NOKEY) snprintf(o, cap, "%s", f.beat == MIX_HALF ? "half time" : f.beat == MIX_DOUBLE ? "double time" : REL[f.rel]); break;
    case WHY_CLASH: snprintf(o, cap, "another key"); break;
    case WHY_TEMPO: snprintf(o, cap, "another tempo"); break;
    case WHY_NOTHING: snprintf(o, cap, "key and BPM not known"); break;
    case WHY_AFTER: if (s->times == 1) snprintf(o, cap, "played after this once"); else if (s->times == 2) snprintf(o, cap, "played after this twice"); else snprintf(o, cap, "played after this %u times", s->times); break;
    case WHY_TIE: if (s->tie < sizeof TIE / sizeof *TIE && TIE[s->tie]) snprintf(o, cap, "%s", TIE[s->tie]); break;
    case WHY_GENRE: snprintf(o, cap, "same genre"); break;
    case WHY_SOUND: {
        const int b = s->rank[SND_BRIGHT] - g->rank[SND_BRIGHT], d = s->rank[SND_DRIVE] - g->rank[SND_DRIVE], lots = 32;      /* an eighth of the stick */
        const char *const x = b > lots ? "brighter" : b < -lots ? "darker" : NULL, *const y = d > lots ? "more driving" : d < -lots ? "calmer" : NULL;
        if (!x && !y) snprintf(o, cap, "sounds alike"); else snprintf(o, cap, "%s%s%s", x ? x : "", x && y ? ", " : "", y ? y : "");
        break; }
    }
}
void gal_why_text(const gal *g, uint32_t i, char *o, size_t cap)
{
    const gal_song *s = &g->song[i]; char key[8], tempo[16] = "", why[40];
    gal_key_text(s->key, key, sizeof key);
    if (!g->has) { snprintf(o, cap, "%s", key); return; }
    if (!s->bpm) snprintf(tempo, sizeof tempo, "no BPM");
    else if (g->ask.bpm) { const int t = ((s->tempo < 0 ? -s->tempo : s->tempo) + 5) / 10; snprintf(tempo, sizeof tempo, "%s%d.%d %%", !t ? "" : s->tempo < 0 ? "-" : "+", t / 10, t % 10); }
    reason(g, s, why, sizeof why);
    snprintf(o, cap, "%s%s%s%s%s%s", key, tempo[0] ? ", " : "", tempo, why[0] ? ", " : "", why, s->cost >= GAL_USED ? ", played tonight" : "");
}
