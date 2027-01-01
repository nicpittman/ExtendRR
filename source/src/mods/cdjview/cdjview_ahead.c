/* cdjview_ahead.c -- ExtendRR: CDJ View, the next 64 bars and where in the phrase the track is.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The strip is a page of 64 bars, 5 columns each or 11: the phrase of 32 the track is in, on the left, and the one after it. It stands
 * still while the playhead crosses the left half, then the page turns. Eight lines on top are the
 * phrases of 8 bars, the one that plays in the deck's colour. Beside it: how many bars are left of that one.
 *
 * With rekordbox's own phrases (cdjview_phrases.c) the lines are a band that names them, and the page begins with one.
 *
 * Without them bars are counted from the grid's first
 * downbeat, unless the music says otherwise: phrases begin where bands come in or drop out, so the
 * place in the count of 8 (then of 32) where most of that happens is the first bar, if it stands
 * out clearly. A track with an odd intro is then still counted as it is heard.
 */
#include "cdjview_int.h"
#include "../wave/wave_look.h"
#include "ui/layered_wave.h"              /* XZ Mods, build/xz (third_party/xz) */

enum { PHRASE = 8, LONG = 32, LINE_H = 3, TOP = LINE_H + 2 };

static int32_t mod(int64_t a, int32_t n) { int32_t m = (int32_t)(a % n); return m < 0 ? m + n : m; }
static int64_t entry_of(uint32_t ms) { return (int64_t)ms * 3 / 20; }
static uint32_t diff(uint32_t a, uint32_t b) { return a > b ? a - b : b - a; }

/* the bar, 0 .. 31 after beat i0, that starts a phrase of 32 */
static int phrase_start(const struct cdjv_deck *k, uint32_t i0)
{
    uint32_t score[LONG] = { 0 }, seen[LONG] = { 0 }, e[4][3] = { { 0 } }, eight[PHRASE], all = 0, i, b = 0;
    int64_t from = entry_of(k->beats[i0].ms);
    for (i = i0; i + 4 < k->nbeats; i += 4, b++) {
        int64_t end = entry_of(k->beats[i + 4].ms); uint32_t sum[3] = { 0, 0, 0 };
        if (from < 0 || end <= from || end - from > 150 * 12 || end > k->band_count) break;
        for (const uint8_t *q = k->bands + from * 3, *z = k->bands + end * 3; q < z; q += 3) { sum[0] += q[0]; sum[1] += q[1]; sum[2] += q[2]; }
        for (int c = 0; c < 3; c++) e[b & 3][c] = sum[c] * 8 / (uint32_t)(end - from);
        from = end;
        if (b < 3) continue;
        uint32_t step = 0;                                      /* two bars from b - 1 on against the two before it */
        for (int c = 0; c < 3; c++) step += diff(e[(b - 1) & 3][c] + e[b & 3][c], e[(b - 2) & 3][c] + e[(b - 3) & 3][c]);
        score[(b - 1) % LONG] += step < 1200 ? step : 1200; seen[(b - 1) % LONG]++;
    }
    if (b < 3 * PHRASE) return 0;
    int best = 0, at = 0;
    for (int o = 0; o < PHRASE; o++) {
        uint32_t s = 0, m = 0;
        for (int j = o; j < LONG; j += PHRASE) { s += score[j]; m += seen[j]; }
        eight[o] = m ? s / m : 0; all += eight[o];
        if (eight[o] > eight[best]) best = o;
    }
    if (eight[best] * PHRASE * 2 < all * 3 || eight[best] * 4 < eight[0] * 5) best = 0;      /* half more than the average, and clearly more than the plain count */
    if (b < 2 * LONG) return best;
    uint32_t top = 0, sum = 0;
    for (int j = best; j < LONG; j += PHRASE) { uint32_t s = seen[j] ? score[j] / seen[j] : 0; sum += s; if (s > top) { top = s; at = j; } }
    return top * 4 * 3 >= sum * 4 && top * 4 > (seen[best] ? score[best] / seen[best] : 0) * 5 ? at : best;
}

static uint32_t grid_hash(const struct cdjv_deck *k)            /* the grid can be moved while the track is on the deck */
{
    uint32_t h = k->nbeats;
    for (uint32_t i = 0; i < k->nbeats; i++) h = (h ^ k->beats[i].ms) * 16777619u;
    return h;
}

static void columns(const struct cdjv_deck *k, uint32_t i0, int64_t start, int cols, unsigned ext, struct ahead_cols *q)
{
    struct xz_layered_data data;
    wave_painter(k, &data);
    memset(q->ok, 0, sizeof q->ok);
    int64_t at = -1;
    for (int x = 0; x <= AHEAD_BARS * cols; x++) {              /* column x begins at at beats: x * 4 / cols after the page's first */
        int64_t b = (int64_t)i0 + start * 4 + x * 4 / cols, e = -1; int part = x * 4 % cols;
        if (b >= 0 && b + 1 < k->nbeats) {
            int64_t a = k->beats[b].ms, z = k->beats[b + 1].ms;
            if (z >= a && z - a < 6000) e = (a * cols + (z - a) * part) * 3 / (20 * cols);
        }
        if (x && at >= 0 && e >= at && e <= data.count && e - at < 4000) {
            struct xz_layered_col col;
            if ((q->ok[x - 1] = (uint8_t)wave_heights(&data, NULL, (uint32_t)at, (uint32_t)e, ext, &col))) memcpy(q->h[x - 1], col.h, 3);
        }
        at = e;
    }
}

void ahead_resolve(const struct cdjv_deck *k, const struct cdjv_rect *r, struct ahead_cols *q, struct ahead_view *v)
{
    int64_t beat, i0, bar; uint8_t in_bar;
    memset(v, 0, sizeof *v);
    if (!r->h || !k->loaded) return;
    v->on = 1; v->pos = -1;
    if (!(k->have & CDJV_POS) || !grid_at(k, k->pos_smp, &beat, &in_bar) || !in_bar) return;
    int64_t down = (beat >> 16) - (in_bar - 1);
    i0 = mod(down, 4); bar = (down - i0) / 4;
    if (i0 >= k->nbeats) return;

    struct ring_key now;
    int wave = wave_known(k), real = phr_known(k), ext = r->h - (real ? PHR_BAND + 1 : TOP), cols = r->w / AHEAD_BARS;
    memset(&now, 0, sizeof now);
    now.valid = 1; now.gen = k->load_gen; now.zoom = grid_hash(k); now.end = (uint32_t)i0; now.ext = (uint16_t)ext;
    if (wave) { now.wave = 1; struct xz_layered_data data; wave_painter(k, &data); now.count = data.count; now.norm = data.normalization; }
    now.first = q->k.first;
    if (memcmp(&now, &q->k, sizeof now)) { q->phrase = (uint8_t)(wave && !real ? phrase_start(k, (uint32_t)i0) : 0); q->k = now; q->page = INT32_MIN; }
    int64_t start = bar - q->phrase;
    start = real ? phr_page(k, i0, bar) : start - mod(start, LONG) + q->phrase;
    if (start + LONG <= 0) start += LONG;                      /* before the first bar: no half of nothing */
    if (start != q->page) {
        q->page = (int32_t)start; q->turns = (uint16_t)((q->turns + 1) & 0x7fff);
        if (wave) columns(k, (uint32_t)i0, start, cols, (unsigned)ext, q); else memset(q->ok, 0, sizeof q->ok);
    }
    v->gen = q->turns; v->load = k->load_gen; v->page = q->page; v->known = 1;
    v->pos = (int16_t)(((beat - (i0 + start * 4) * 65536) * cols / 4) >> 16);
    if (real) phr_resolve(k, i0 + start * 4, beat >> 16, cols, r->w, v);
    else { v->left = (uint8_t)(PHRASE - mod(bar - q->phrase, PHRASE)); v->now = (int8_t)(v->pos >= 0 && v->pos < r->w ? v->pos / (r->w / (AHEAD_BARS / PHRASE)) : -1); }
    if (wave) { wave_colors(k, v->c); wave_look_tall(v->c, ext); }
    for (uint32_t i = 0; k->cues && i < k->ncues && i < CDJV_MAX_CUES; i++) {
        int64_t b; uint8_t in;
        if (!cue_known(k, &k->cues[i]) || k->cues[i].kind == CDJV_CUE_POINT || !grid_at(k, k->cues[i].smp, &b, &in)) continue;
        int64_t x = ((b - (i0 + start * 4) * 65536) * cols / 4 + 32768) >> 16;
        if (x < 0 || x >= r->w) continue;
        v->mark[v->n].x = (int16_t)x; v->mark[v->n++].c = cue_color(k, &k->cues[i]);
    }
}

void ahead_draw(struct cv *v, const struct cdjv_rect *r, const struct ahead_view *a, const struct ahead_cols *q, int d)
{
    int bot = r->y + r->h, eight = AHEAD_BARS / PHRASE, w = r->w / eight, top = a->real ? PHR_BAND + 1 : TOP;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!a->on) return;
    cv_rect(v, r->x, r->y + top, r->w, r->h - top, T_LANE);
    if (!a->known) return;
    if (a->real) phr_draw(v, r, a);
    for (int i = 1; i < eight && !a->real; i++) cv_rect(v, r->x + i * w, r->y + TOP, i * PHRASE == LONG ? 2 : 1, r->h - TOP, i * PHRASE == LONG ? T_EDGE : T_BARLINE);
    for (int i = 0; i < eight && !a->real; i++) {
        int now = a->pos >= i * w && a->pos < (i + 1) * w;
        cv_rect(v, r->x + i * w, r->y, w - 2, LINE_H, now ? deck_color(d) : a->pos >= (i + 1) * w ? cv_mix(T_BG, deck_color(d), 90) : i * PHRASE < LONG ? T_EDGE : T_BARLINE);
    }
    struct xz_layered_data data;
    memset(&data, 0, sizeof data);
    data.kind = XZ_LAYERED_THREE_BAND; memcpy(data.colors, a->c, sizeof data.colors);
    for (int x = v->x0 > r->x ? v->x0 - r->x : 0; x < r->w && r->x + x < v->x1; x++) if (q->ok[x]) wave_stack(v, &data, r->x + x, bot, q->h[x], x < a->pos);
    for (int i = 0; i < a->n; i++) cv_rect(v, r->x + a->mark[i].x, r->y + top, 2, 6, a->mark[i].c);
    if (a->pos >= 0 && a->pos < r->w) { cv_rect(v, r->x + a->pos - 2, r->y + top, 6, r->h - top, T_BG); cv_rect(v, r->x + a->pos, r->y, 2, r->h, T_HEAD); }
}
