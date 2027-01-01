/* cdjview_zoom.c -- ExtendRR: CDJ View, how much of the song a waveform shows, and the song in small for the far steps.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The knob goes from 1 bar over 2, 4, 8 .. 64 to the whole song. A column is the same time on all decks, so it takes one tempo to
 * know how long a bar is: the scale. It is made for the deck that leads when the view, the step or the layout is new, and at a load if it is more than 6 % off
 * or nothing plays. No tempo slider and no change of the MASTER touches it: who moves a slider sees that deck's waveform change and no other. Only when all that is
 * loaded moves together, by SYNC or because there is one song only, the scale goes along, and nothing changes.
 * (In test13 and 14 the scale followed the leading deck: its slider moved all the others. Until test12 it stood, but the moved deck's bar
 * was no whole number of columns: every line crept outwards, each at its own moment, and at 6 and 12 % all of it jumped back.)
 *
 * A step that stands has a whole number of columns in a bar, and in a beat where beats are drawn, so it shows up to 7 % more or less than it says. A deck at
 * another tempo has a whole number of its own, the nearest one, so it is at most half a column in a bar off. Lines are then evenly apart (beats to a
 * column), and those of decks in time on the same columns (cdjview_lane.c).
 *
 * The whole song stands still, the playhead goes through it.
 *
 * A step is there with the next picture. (Until 0.9.18d it came in three, and in the two on the way no bar was a whole number of columns.)
 *
 * Far out a column covers many waveform entries. While the song plays that costs nothing more, as the picture moves slower by as
 * much. But a jump, a load and a tempo slider paint the whole lane, so the loudest entry of every 8 (16, 32 .. in very long
 * songs) is kept, looked for once for each song: a column then reads its two ends and those in between. It is the same
 * entry that a look at all of them finds.
 */
#include "cdjview_int.h"
#include "cdjview_zoom.h"
#include "ui/layered_wave.h"              /* XZ Mods, build/xz (third_party/xz) */

/* --------------------------------- the steps ------------------------------- */
static const char *const WORD[ZOOMS] = { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars", "64 bars", "whole song" };
const char *cdjv_zoom_word(int step) { return WORD[step < 0 ? 0 : step >= ZOOMS ? ZOOMS - 1 : step]; }
int cdjv_zoom_read(const char *w, int layout)
{
    int half = layout == CDJV_DOUBLE || layout == CDJV_VERTICAL, own = half ? ZOOM_4 : ZOOM_8;      /* half as wide: half as much, the beats are as far apart */
    if (!strcmp(w, "near")) return own - 1;                     /* the words from before */
    if (!strcmp(w, "far")) return own + 1;
    if (!strcmp(w, "song") || !strcmp(w, "whole song")) return ZOOM_SONG;
    unsigned n = 0;
    for (const char *p = w; *p >= '0' && *p <= '9' && n < 100; p++) n = n * 10 + (unsigned)(*p - '0');
    for (int i = 0; i < ZOOM_SONG; i++) if (n == 1u << i) return i;
    return own;
}
void cdjv_zoom_says(char *t, size_t cap, int step)
{
    const char *w = cdjv_zoom_word(step); size_t n = 0;
    if (step != ZOOM_SONG) { copy_text(t, cap, "ZOOM ", 6); n = 5; }
    copy_text(t + n, cap - n, w, 12);
    for (; *t; t++) if (*t >= 'a' && *t <= 'z') *t = (char)(*t - 32);
}

/* ------------------------------ how long a bar is -------------------------- */
#define KEEP 6                             /* percent: at a load, while a song plays, the scale stays where it is up to here */
enum { N = 3, SAME = 1000 };               /* decks 1, 2 and 3; tempos nearer than 1 in 1000 are one tempo */
struct look { uint32_t bpm, gen; uint8_t loaded, known, plays, sync, master; };
static struct look g_now[N], g_was[N];     /* bpm: as heard, x 100. Deck 3's comes with its picture (cdjv_zoom_third), so it is one picture old */
static uint16_t g_px[N];                   /* columns of a bar on each deck: 0 = not known */
static int g_lead, g_third;                /* the deck the scale was made for; deck 3 was in the last picture */
static double g_scale = 12800;             /* a bar at this BPM x 100 has the step's own columns. It stands still while a slider moves */

static struct look look_at(const struct cdjv_deck *k)
{
    struct look o = { .loaded = k->loaded, .gen = k->load_gen, .plays = k->have & CDJV_PLAY && k->playing, .sync = k->have & CDJV_SYNC && k->sync, .master = k->have & CDJV_MASTER && k->master };
    if (k->loaded && k->have & CDJV_BPM) o.bpm = lane_tempo(k);
    o.known = o.bpm >= 500 && o.bpm <= 100000;                   /* with WIDE the slider goes down to nothing: no bar then */
    return o;
}
static uint32_t apart(uint32_t a, uint32_t b) { return a > b ? a - b : b - a; }
static int near(double bpm, double to) { return bpm * 100 >= to * (100 - KEEP) && bpm * 100 <= to * (100 + KEEP); }
/* All that is loaded has the lead's tempo, to 0.02, or follows it by SYNC and is on its way: then all of it moves, and nothing has to change on the screen */
static int together(const struct look *l, int lead)
{
    for (int d = 0; d < N; d++) {
        if (d == lead || !l[d].loaded) continue;
        if (!l[d].known || apart(l[d].bpm, l[lead].bpm) > (l[d].sync || l[lead].sync ? l[lead].bpm / 100 : 2)) return 0;
    }
    return 1;
}
static void scale_for(int anew)
{
    static int goes, want; int best = -1, most = 0, loads = 0, plays = 0;
    for (int d = 0; d < N; d++) {
        const struct look *l = &g_now[d]; loads |= l->loaded != g_was[d].loaded || l->gen != g_was[d].gen; plays |= l->plays;
        int v = 2 * (1 + 4 * l->plays + 2 * l->master) + (d == g_lead);
        if (l->known && v > most) { most = v; best = d; }
    }
    want |= loads;                         /* a song's BPM may come later than the song */
    if (best >= 0) {
        const double to = g_now[best].bpm, was = g_was[best].bpm;
        if (anew || (want && !plays)) { g_scale = to; goes = 0; } else if (want && !near(to, g_scale)) goes = 1;
        else if (!loads && best == g_lead && g_was[best].known && together(g_now, best) && together(g_was, best)) g_scale = apart((uint32_t)(g_scale + 0.5), g_was[best].bpm) ? g_scale * to / was : to;
        if (goes) { double by = (to - g_scale) / 2; if (by < to / 200 && by > -to / 200) { g_scale = to; goes = 0; } else g_scale += by; }          /* another song, far off: there in a few pictures */
        want = 0; g_lead = best;
    }
    memcpy(g_was, g_now, sizeof g_was);
}
/* A deck's own bar, in whole columns: so its lines are evenly apart, and when its slider moves they all go on in the same picture. Decks of one tempo have the
 * same number, whoever had it first; else a deck keeps the one it has until the true one is well past the middle between two, or a slider that rests there would flicker */
static void columns_for(int d, unsigned bar, int anew)
{
    const struct look *l = &g_now[d]; double is = l->known && bar ? bar * g_scale / l->bpm : 0;
    if (is < 1 || is > 60000) { g_px[d] = 0; return; }
    for (int i = 0; i < N; i++) { int e = (g_lead + i) % N; if (e == d) break; if (g_px[e] && g_now[e].loaded && g_now[e].known && (uint64_t)apart(l->bpm, g_now[e].bpm) * SAME <= l->bpm) { g_px[d] = g_px[e]; return; } }
    const int step = is >= 256 ? 4 : is >= 128 ? 2 : 1;          /* 1 in 100, and no beat on the edge between two columns (scale_of) */
    if (anew || !g_px[d] || is > g_px[d] + 0.6 * step || is < g_px[d] - 0.6 * step) g_px[d] = (uint16_t)((int)(is / step + 0.5) * step);
}
void cdjv_zoom_third(const struct cdjv_state *s, struct cdjv_deck *k)
{
    static unsigned bar; static uint32_t gen; struct look l = look_at(k); int other = bar != s->bar_px || gen != l.gen || !g_px[2];
    g_now[2] = l; g_third = 1; bar = s->bar_px; gen = l.gen;
    columns_for(2, s->bar_px, other); k->bar_px = g_px[2];
}
static unsigned columns_of(unsigned lane, unsigned bars)         /* .. a bar has: the next whole number, from 8 to a beat on one that has four of them */
{
    return lane >= 32 * bars ? (lane + 2 * bars) / (4 * bars) * 4 : (2 * lane + bars) / (2 * bars);
}
void cdjv_zoom_fill(struct cdjv_state *s, int step, int *at)
{
    static int layout = -1;
    const int to = step < 0 ? 0 : step > ZOOM_SONG ? ZOOM_SONG : step;
    int fresh = *at != to || s->layout != layout;
    layout = s->layout; *at = to;
    s->whole = to == ZOOM_SONG;
    const int q = s->whole ? ZOOM_64 : to;                        /* the whole song: 64 bars for a song whose length is not known */
    /* a bar is 240 s / BPM, 150 entries a second; x 256 for zoom_q8, BPM x 100 */
    unsigned lane = (unsigned)cdjv_lane_length(s->layout); uint64_t z = (uint64_t)3600000 * 256 * (1u << q);
    s->bar_px = (uint16_t)(s->whole ? 0 : columns_of(lane, 1u << q));
    for (int d = 0; d < 2; d++) g_now[d] = look_at(&s->deck[d]);
    if (!g_third) memset(&g_now[2], 0, sizeof g_now[2]);
    if (fresh) g_px[2] = 0;
    g_third = 0; scale_for(fresh); s->bar_bpm = (uint32_t)(g_scale + 0.5);
    static unsigned bar; static uint32_t gen[2]; const int first = g_lead == 1; fresh |= bar != s->bar_px; bar = s->bar_px;
    for (int i = 0; i < 2; i++) { int d = i ^ first; columns_for(d, bar, fresh || gen[d] != g_now[d].gen); gen[d] = g_now[d].gen; s->deck[d].bar_px = g_px[d]; }
    z /= (uint64_t)s->bar_bpm * lane;
    if (s->bar_px) z = (uint64_t)3600000 * 256 / ((uint64_t)s->bar_bpm * s->bar_px);
    s->zoom_q8 = (uint16_t)(z > 65535 ? 65535 : z < 16 ? 16 : z);
    const int by_it = g_lead == 2 ? !(s->deck[0].loaded && s->deck[0].playing) : g_lead;
    s->share = lane_share(s, by_it); s->share_px = s->deck[by_it].bar_px;
}

/* ----------------------------- the song in small --------------------------- */
void wave_peaks(const struct cdjv_deck *k, struct cdjv_peaks *q)
{
    uint32_t shift = 3, n = 0;
    if (!wave_known(k) || !k->bands || !k->band_count) { q->shift = 0; return; }
    while ((k->band_count >> shift) >= CDJV_PEAKS) shift++;
    if (q->shift == shift && q->gen == k->load_gen && q->count == k->band_count && q->norm == k->band_norm) return;
    q->shift = shift; q->gen = k->load_gen; q->count = k->band_count; q->norm = k->band_norm;
    const uint8_t *b = k->bands;
    for (uint32_t left = k->band_count >> shift; left; left--, n++) {       /* whole ones only: the rest is read as it is */
        const uint8_t *best = b; unsigned most = 0;
        for (const uint8_t *end = b + (3u << shift); b < end; b += 3) { unsigned v = (unsigned)b[0] + b[1] + b[2]; if (v > most) { most = v; best = b; } }
        q->v[n][0] = best[0]; q->v[n][1] = best[1]; q->v[n][2] = best[2];
    }
}
static const uint8_t *loudest(const uint8_t *b, const uint8_t *end, unsigned *most, const uint8_t *best)
{
    for (; b < end; b += 3) { unsigned v = (unsigned)b[0] + b[1] + b[2]; if (v > *most) { *most = v; best = b; } }
    return best;
}
static int stock_heights(const struct xz_layered_data *d, uint32_t a, uint32_t b, unsigned ext, struct xz_layered_col *out)      /* the highest of them, in the first one's colour: the player's rule */
{
    unsigned most = 0;
    if (a >= d->count) return 0;
    if (b > d->count) b = d->count;
    const uint8_t *p = d->bands + (size_t)a * 3;
    out->h[1] = p[1]; out->h[2] = p[2]; out->valid = 1;
    do { if (p[0] > most) most = p[0]; p += 3; } while (++a < b);
    most = (most > d->normalization ? d->normalization : most) * ext / d->normalization;
    out->h[0] = (uint8_t)(most ? most : 1);
    return 1;
}
int wave_heights(const struct xz_layered_data *d, const struct cdjv_peaks *q, uint32_t a, uint32_t b, unsigned ext, struct xz_layered_col *out)
{
    if (d->kind == WAVE_STOCK) return stock_heights(d, a, b, ext, out);
    if (!q || !q->shift || q->count != d->count || b > d->count || a >= b || b - a < 2u << q->shift) return xz_layered_heights(d, a, b, ext, out);
    uint32_t lo = (a + (1u << q->shift) - 1) >> q->shift, hi = b >> q->shift; unsigned most = 0;
    const uint8_t *best = d->bands + (size_t)a * 3;
    best = loudest(best, d->bands + ((size_t)lo << q->shift) * 3, &most, best);
    best = loudest(q->v[lo], q->v[hi], &most, best);
    best = loudest(d->bands + ((size_t)hi << q->shift) * 3, d->bands + (size_t)b * 3, &most, best);
    struct xz_layered_data one = *d; one.bands = best; one.count = 1;
    return xz_layered_heights(&one, 0, 1, ext, out);
}
