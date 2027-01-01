/* visual_music.c -- ExtendRR: the visualiser, what the decks play turned into numbers for the scenes.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two steps. Once per load the whole waveform is looked through (track_look): how loud this track's
 * own lows, mids and highs get, how full each half second is, and where the drops are: places where
 * the lows come back after at least 4 s without them. Then, for every picture, about 3.4 s behind
 * and 6.8 s ahead of the play position are copied out, scaled by that (window_fill). Everything the
 * scenes use comes from that copy and from the position alone, so a jump, a loop or a scratch shows
 * at once and the pictures do not depend on how often they are drawn.
 *
 * The sensitivity (vis_state.sense) is put in here, once and last (sense_of), so every picture has it and none asks for it.
 */
#include "visual_int.h"

/* ------------------------------ the whole track ----------------------------- */
#define LOOK_MAX 400000u                  /* entries looked at, 44 minutes; more: every 2nd, 3rd ... */

static void track_norm(struct track *k, const uint8_t *b, uint32_t n)
{
    uint32_t step = n / LOOK_MAX + 1;
    for (int c = 0; c < 3; c++) {
        uint32_t h[256] = { 0 }, all = 0, seen = 0; int top = 255;
        for (uint32_t i = 0; i < n; i += step) h[b[(size_t)i * 3 + (size_t)c]]++;
        for (int v = 1; v < 256; v++) all += h[v];
        while (top > 12 && (seen += h[top]) < all / 25) top--;               /* the loudest 4 % go to full */
        for (int v = 0; v < 256; v++) {
            int x = imin(v * 255 / top, 255);
            k->norm[c][v] = (uint8_t)((x * 120 + x * x * 135 / 255) / 255);   /* quiet parts a little quieter */
        }
    }
}

static int mean8(const uint8_t *v, int from, int n)          /* of 8 blocks; outside the track = 0 */
{
    int sum = 0;
    for (int i = from; i < from + 8; i++) if (i >= 0 && i < n) sum += v[i];
    return sum / 8;
}

/* the entry near e where the lows rise the most: the drop's first kick */
static uint32_t drop_edge(const struct track *k, const uint8_t *b, uint32_t e)
{
    uint32_t from = e > k->block + 40 ? e - k->block : 40, to = e + k->block, best = e; int most = -0x40000000;
    for (uint32_t i = from; i < to && i + 14 < k->count; i++) {
        int s = 0;
        for (uint32_t j = 0; j < 14; j++) s += 2 * k->norm[0][b[(size_t)(i + j) * 3]] - k->norm[0][b[(size_t)(i - 1 - j) * 3]] - k->norm[0][b[(size_t)(i - 15 - j) * 3]];
        if (s > most) { most = s; best = i; }
    }
    return best;
}

static void track_drops(struct track *k, const uint8_t *b)
{
    int n = (int)k->nblock, rise[17];
    k->ndrop = 0;
    for (int i = 8; i < n - 4 && k->ndrop < NDROP; i++) {
        int after = mean8(k->low, i, n), before = mean8(k->low, i - 8, n), top = 1;
        if (after - before < 38 || after * 2 < before * 3) continue;
        for (int j = -8; j <= 8; j++) {
            rise[j + 8] = mean8(k->low, i + j, n) - mean8(k->low, i + j - 8, n);
            if (rise[j + 8] > after - before || (j < 0 && rise[j + 8] == after - before)) top = 0;
        }
        if (!top) continue;
        int quiet = 0, line = (after + before) / 2;
        while (quiet < 40 && i - 1 - quiet >= 0 && k->low[i - 1 - quiet] < line) quiet++;
        if (quiet < 4) continue;
        k->drop[k->ndrop].at = drop_edge(k, b, (uint32_t)i * k->block);
        k->drop[k->ndrop].quiet = (uint16_t)quiet;
        k->drop[k->ndrop++].power = (uint8_t)imin((after - before) * 2, 255);
        i += 8;
    }
}

static void track_look(struct track *k, const struct vis_deck *d)
{
    const uint8_t *b = d->bands; uint32_t n = d->band_count, step;
    memset(k, 0, sizeof *k);
    k->valid = 1; k->gen = d->load_gen; k->count = n;
    k->block = n / NBLOCK + 1 > 75 ? n / NBLOCK + 1 : 75;
    k->nblock = n / k->block;
    track_norm(k, b, n);
    step = n / LOOK_MAX + 1;
    for (uint32_t i = 0; i < k->nblock; i++) {
        uint32_t lo = 0, all = 0, c = 0;
        for (uint32_t e = i * k->block, end = e + k->block; e < end; e += step, c++) {
            const uint8_t *v = b + (size_t)e * 3;
            uint32_t l = k->norm[0][v[0]];
            lo += l; all += 6 * l + 3u * k->norm[1][v[1]] + 2u * k->norm[2][v[2]];
        }
        k->low[i] = (uint8_t)(lo / c); k->all[i] = (uint8_t)(all / 11 / c);
    }
    track_drops(k, b);
}

/* --------------------------------- one deck --------------------------------- */
/* the grid beat at or before ms: its index, -1 = before the first */
static int32_t beat_before(const struct vis_beat *b, uint32_t n, uint32_t ms)
{
    uint32_t lo = 0, hi = n;
    while (lo < hi) { uint32_t m = lo + (hi - lo) / 2; if (b[m].ms <= ms) lo = m + 1; else hi = m; }
    return (int32_t)lo - 1;
}

static void beats_of(const struct vis_deck *d, struct sig *g, float t)
{
    float bpm = d->have & VIS_BPM && d->bpm_x100 >= 3000 && d->bpm_x100 <= 40000 ? (float)d->bpm_x100 * 0.01f : 0.0f;
    g->nbeat = 0; g->beat_no = -1;
    g->bps = (bpm > 0 ? bpm : 120.0f) / 60.0f;
    if (d->have & VIS_GRID && d->have & VIS_POS && d->beats && d->nbeats >= 2) {
        uint32_t ms = (uint32_t)((uint64_t)d->pos_smp * 10 / 441), n = d->nbeats;
        int32_t i = beat_before(d->beats, n, ms), k = i < 0 ? 0 : i >= (int32_t)n - 1 ? (int32_t)n - 2 : i;
        float len = (float)(int32_t)(d->beats[k + 1].ms - d->beats[k].ms);
        if (len < 100 || len > 3000) len = 60000.0f / (g->bps * 60.0f);
        float at = (float)i + ((float)(int32_t)(ms - (i < 0 ? d->beats[0].ms : d->beats[i].ms)) / len) + (i < 0 ? 1.0f : 0.0f);
        if (bpm <= 0) g->bps = 1000.0f / len;
        at = fclamp(at, -1.0e6f, 1.0e6f);
        g->beat_no = at < 0 ? 0 : (int32_t)at;
        g->beat = ffrac(at); g->bar = ffrac(at * 0.25f);
        int32_t from = beat_before(d->beats, n, ms > BACK * 20 / 3 ? ms - BACK * 20 / 3 : 0);
        for (uint32_t j = from < 0 ? 0 : (uint32_t)from; j < n && g->nbeat < NBEAT; j++) {
            int64_t e = ((int64_t)d->beats[j].ms - ms) * 3 / 20;
            if (e >= AHEAD) break;
            if (e < -BACK) continue;
            g->beat_at[g->nbeat].at = (int16_t)e; g->beat_at[g->nbeat++].no = (int16_t)(j & 0x7fff);
        }
        return;
    }
    float at = (d->have & VIS_POS ? (float)(d->pos_smp / 441u) * 0.01f : t) * g->bps;
    g->beat = ffrac(at); g->bar = ffrac(at * 0.25f);
}

/* no waveform: a kick on every beat and a hat between, so the picture still keeps time */
static void window_make_up(struct sig *g)
{
    float len = EPS / g->bps, first = -g->beat * len;
    while (first > -BACK) first -= len;
    memset(g->win, 0, sizeof g->win);
    memset(g->win[1], 46, NWIN);
    int n = g->nbeat ? g->nbeat : (int)((float)NWIN / len) + 1;
    for (int i = 0; i < n; i++) {
        int e = BACK + (g->nbeat ? g->beat_at[i].at : (int)(first + (float)i * len)), h = e + (int)(len * 0.5f);
        for (int k = 0; k < 32; k++) {
            if (e + k >= 0 && e + k < NWIN) g->win[0][e + k] = (uint8_t)(210 - k * 6);
            if (h + k >= 0 && h + k < NWIN && k < 16) g->win[2][h + k] = (uint8_t)(120 - k * 7);
        }
    }
}

/* the EQ knobs, as the picture feels them: nothing of a band at the left, a quarter more at the right */
static void knobs_of(struct vis_priv *p, const struct vis_deck *d, int i)
{
    const uint8_t v[3] = { d->low, d->mid, d->high }; float f = p->m.dt / (p->m.dt + 0.05f);
    for (int c = 0; c < 3; c++) {
        float to = !(d->have & VIS_EQ) ? 1.0f : v[c] < 128 ? (float)v[c] / 128.0f : 1.0f + (float)(v[c] - 128) / 508.0f;
        p->eq[i][c] += (to - p->eq[i][c]) * (p->m.t <= p->m.dt || p->fresh[i] ? 1.0f : f);
    }
    p->fresh[i] = 0;
}
static void window_fill(const struct vis_deck *d, const struct track *k, struct sig *g, const float *eq)
{
    int gain[3]; for (int c = 0; c < 3; c++) gain[c] = (int)(eq[c] * 256.0f + 0.5f);
    for (int i = 0; i < NWIN; i++) {
        int64_t e = (int64_t)g->at - BACK + i;
        const uint8_t *v = e >= 0 && e < (int64_t)k->count ? d->bands + (size_t)e * 3 : NULL;
        for (int c = 0; c < 3; c++) g->win[c][i] = v ? (uint8_t)imin(k->norm[c][v[c]] * gain[c] >> 8, 255) : 0;
    }
}

/* a hit: the lows rise by 45 or more in 20 ms, and nowhere more within 70 ms. Newest first. */
static void hits_of(struct sig *g)
{
    const uint8_t *w = g->win[0];
    g->nhit = 0;
    for (int i = BACK + 256; i >= 14 && g->nhit < NHIT; i--) {
        int f = w[i] - w[i - 3], top = 1;
        if (f < 45) continue;
        for (int j = 1; j <= 10 && top; j++) if (w[i - j] - w[i - j - 3] >= f || w[i + j] - w[i + j - 3] > f) top = 0;
        if (!top) continue;
        g->hit[g->nhit].at = (int16_t)(i - BACK); g->hit[g->nhit++].power = (uint8_t)imin(f * 3 / 2, 255);
    }
}

static float held(const uint8_t *w, int len)                 /* the loudest of the last len entries, the older the less */
{
    int most = 0;
    for (int k = 0; k < len; k++) { int f = len - k, v = w[BACK - k] * f * f; if (v > most) most = v; }
    return (float)most / (255.0f * (float)(len * len));
}

static void levels_of(const struct track *k, struct sig *g)
{
    int sum = 0, rise = 0;
    g->low = held(g->win[0], 40); g->mid = held(g->win[1], 40); g->high = held(g->win[2], 30);
    g->kick = 0;
    for (int i = 0; i < g->nhit; i++) {
        int ago = -g->hit[i].at;
        if (ago < 0 || ago > 48) continue;
        float f = 1.0f - (float)ago / 48.0f, v = f * f * (float)g->hit[i].power / 255.0f;
        if (v > g->kick) g->kick = v;
    }
    for (int j = 0; j < 36; j++) { int v = (g->win[2][BACK - j] - g->win[2][BACK - j - 3]) * (36 - j); if (v > rise) rise = v; }
    g->snap = f01((float)rise / (150.0f * 36.0f));
    for (int i = BACK - 256; i < BACK + 192; i += 4) sum += 6 * g->win[0][i] + 3 * g->win[1][i] + 2 * g->win[2][i];
    g->level = f01((float)sum / (11.0f * 112.0f * 105.0f));
    g->build = g->drop = 0; g->drop_s = 1000;
    if (!g->real) { g->level = 0.6f; return; }
    for (uint32_t i = 0; i < k->ndrop; i++) {
        float s = ((float)(g->at - (int32_t)k->drop[i].at) + g->frac) / EPS, pw = (float)k->drop[i].power / 255.0f;
        if (s >= 0) { if (s < g->drop_s) { g->drop_s = s; g->drop = s < 6 ? (1 - s / 6) * (1 - s / 6) * (0.5f + 0.5f * pw) : 0; } continue; }
        float len = fclamp((float)k->drop[i].quiet * (float)k->block / EPS, 3, 16);
        if (-s < len) { float b = 1 + s / len; g->build = b * (0.4f + 0.6f * b); }
        break;
    }
}

static void colours_of(struct vis_priv *p, struct sig *g, int d, uint32_t gen)          /* d: the deck, whether the picture is made of it or not */
{
    g->accent = vis_hsv(d & 1 ? 0.79f : 0.745f, 0.72f, 1);
    float own = ((float)(vis_hash(gen * 2 + p->seed + (uint32_t)d) & 255) / 255.0f - 0.5f), drift = fsin(p, p->m.t / 47.0f + (float)d * 0.37f);
    /* Deck 1 is cold (blue, cyan, mint), deck 2 warm (pink, coral, gold), deck 3 yellow and deck 4 green; never the pure red that is
     * the hardest on photosensitive eyes. Each track shifts its family a little. A deck keeps its family all the time: until test15 the
     * ones that the picture is not made of were grey, which on 26 December 2026 looked like a fault. How loud it is says its light */
    if (!d) {
        float h = 0.555f + own * 0.09f + drift * 0.018f;
        g->hue = h; g->deep = vis_hsv(h + 0.12f, 0.92f, 0.50f); g->main = vis_hsv(h, 0.88f, 1); g->hot = vis_hsv(h - 0.085f, 0.62f, 1); g->pale = vis_hsv(h - 0.06f, 0.22f, 1);
    } else if (d == 2) {
        float h = 0.120f + own * 0.03f + drift * 0.008f;
        g->hue = h; g->deep = vis_hsv(h - 0.03f, 0.95f, 0.48f); g->main = vis_hsv(h, 0.86f, 1); g->hot = vis_hsv(h + 0.05f, 0.60f, 1); g->pale = vis_hsv(h + 0.03f, 0.24f, 1);
    } else if (d == 3) {
        float h = 0.375f + own * 0.04f + drift * 0.010f;
        g->hue = h; g->deep = vis_hsv(h + 0.05f, 0.92f, 0.44f); g->main = vis_hsv(h, 0.78f, 0.96f); g->hot = vis_hsv(h - 0.10f, 0.58f, 1); g->pale = vis_hsv(h - 0.05f, 0.22f, 1);
    } else {
        float h = 0.915f + own * 0.05f + drift * 0.012f;
        g->hue = h; g->deep = vis_hsv(h - 0.12f, 0.88f, 0.50f); g->main = vis_hsv(h, 0.72f, 1); g->hot = vis_hsv(h + 0.165f, 0.68f, 1); g->pale = vis_hsv(h + 0.19f, 0.26f, 1);
    }
}

/* More or less than measured: what is heard now, the hits, and the waveform the pictures are drawn from. What a part of the song is
 * (level, build, drop) does not change, nor when something happens. */
static void sense_of(struct sig *g, int by)
{
    float f = (float)by / 256.0f; uint8_t to[256];
    if (by == 256) return;
    g->low = f01(g->low * f); g->mid = f01(g->mid * f); g->high = f01(g->high * f); g->kick = f01(g->kick * f); g->snap = f01(g->snap * f);
    for (int i = 0; i < g->nhit; i++) g->hit[i].power = (uint8_t)imin(g->hit[i].power * by >> 8, 255);
    for (int v = 0; v < 256; v++) to[v] = (uint8_t)imin(v * by >> 8, 255);
    for (int c = 0; c < 3; c++) for (int i = 0; i < NWIN; i++) g->win[c][i] = to[g->win[c][i]];
}
/* What a deck without a voice adds: its waveform over that of the louder voice, as loud as it is beside it */
static void window_over(const struct sig *from, struct sig *g)
{
    const int gain = (int)(256 * f01(from->w / (g->w > 0.1f ? g->w : 0.1f)));
    for (int c = 0; c < 3; c++) for (int i = 0; i < NWIN; i++) g->win[c][i] = (uint8_t)imax(g->win[c][i], from->win[c][i] * gain >> 8);
}
/* A deck without a voice: its beats for the strip, a colour that is none, and its waveform if the room hears it */
static void rest_of(struct vis_priv *p, const struct vis_deck *d, int deck)
{
    struct sig *g = vis_sig(p, deck); struct track *k = &p->track[deck]; const float flat[3] = { 1, 1, 1 };
    g->real = d->have & VIS_WAVE && d->have & VIS_POS && d->bands && d->band_count >= 150;
    if (g->real && (!k->valid || k->gen != d->load_gen || k->count != d->band_count)) track_look(k, d);
    if (!g->real) k->valid = 0;
    beats_of(d, g, p->m.t);
    g->at = d->have & VIS_POS ? (int32_t)(d->pos_smp / VIS_SMP_PER_ENTRY) : 0; g->w = g->real ? vis_loud(d) : 0;
    colours_of(p, g, deck, d->load_gen);
    if (g->w > 0.02f) window_fill(d, k, g, flat);
}
static void deck_of(struct vis_priv *p, const struct vis_deck *d, int i, int sense, const struct sig *over)
{
    struct sig *g = &p->m.d[i];
    struct track *k = &p->track[p->voice[i]];
    int wave = d->have & VIS_WAVE && d->have & VIS_POS && d->bands && d->band_count >= 150;
    int on = d->have & VIS_PLAY && d->playing;
    float to = p->next[i] >= 0 ? 0 : vis_loud(d);             /* it goes to another deck: out first */
    p->ease[i] += (to - p->ease[i]) * p->m.dt / (p->m.dt + (to > p->ease[i] || p->next[i] >= 0 ? 0.25f : 0.7f));
    if (p->ease[i] < 0.004f && to <= 0) p->ease[i] = 0;
    g->w = p->ease[i];
    if (wave && (!k->valid || k->gen != d->load_gen || k->count != d->band_count)) track_look(k, d);
    if (!wave) k->valid = 0;
    beats_of(d, g, p->m.t);
    int32_t at = d->have & VIS_POS ? (int32_t)(d->pos_smp / VIS_SMP_PER_ENTRY) : (int32_t)(p->m.t * EPS);
    g->moved = at > g->at && at - g->at < 60 ? at - g->at : 0;
    g->at = at;
    g->frac = d->have & VIS_POS ? (float)(d->pos_smp % VIS_SMP_PER_ENTRY) / (float)VIS_SMP_PER_ENTRY : 0;
    g->real = wave;
    knobs_of(p, d, i);
    if (g->w > 0 || on) { if (wave) window_fill(d, k, g, p->eq[i]); else window_make_up(g); }
    else memset(g->win, 0, sizeof g->win);
    if (over && g->w > 0.02f) window_over(over, g);
    hits_of(g);
    levels_of(k, g);
    sense_of(g, sense);
    colours_of(p, g, p->voice[i], d->load_gen);
}

void vis_music(const struct vis_state *s, struct vis_priv *p)
{
    struct mus *m = &p->m;
    uint32_t ms = p->started ? s->now_ms - p->last_ms : 40;
    vis_voices(s, p);
    p->started = 1; p->last_ms = s->now_ms;
    m->dt = (float)(ms > 100 ? 100 : ms) * 0.001f;
    m->t += m->dt;
    if (m->t > 36000) m->t -= 36000;                          /* floats stay exact enough */
    const struct sig *over = NULL;
    for (int i = 0; i < vis_decks(s); i++) if (vis_voice_of(p, i) < 0) { rest_of(p, &s->deck[i], i); const struct sig *g = vis_sig(p, i); if (g->w > 0.02f && (!over || g->w > over->w)) over = g; }
    for (int i = 0; i < 2; i++) deck_of(p, &s->deck[p->voice[i]], i, s->sense ? iclamp(s->sense, 32, 1024) : 256, i == (p->ease[1] > p->ease[0]) ? over : NULL);
    float a = m->d[0].w, b = m->d[1].w;
    m->w = a > b ? a : b;
    m->share[0] = a + b > 0.001f ? a / (a + b) : 1; m->share[1] = 1 - m->share[0];
    if (m->share[m->lead] < 0.45f) m->lead ^= 1;
    #define BOTH(f) m->f = m->share[0] * a * m->d[0].f + m->share[1] * b * m->d[1].f
    BOTH(low); BOTH(mid); BOTH(high); BOTH(kick); BOTH(snap); BOTH(level); BOTH(build); BOTH(drop);
    #undef BOTH
    m->bps = m->d[m->lead].bps;
}
