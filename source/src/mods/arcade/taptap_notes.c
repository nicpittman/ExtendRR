/* taptap_notes.c -- ExtendRR: RR Arcade, TAPRR: the notes of a song, from its beat grid and 3-band waveform.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Four bars at a time. Each bar has 16 places; how hard the song hits there in each band says which are played. Bars 1 and
 * 3 share a pattern, 2 and 4 another, as most music does, so hands can learn it; bars that are not alike have their own.
 * The pad is the sound: the darkest hits of the song on the left, the brightest on the right. A kick is always over here, a
 * hat always over there, and a tune that climbs goes to the right. (There is no pitch in the waveform; this is as near as it gets.)
 * In a song whose hits all sound alike the place in the bar counts too, or two pads would never get a note.
 * The song's phrases are not used: not every stick has them, and the same song has to give the same notes.
 */
#include "arc_small.h"
#include <string.h>
#include "taptap.h"

#define SMP 294u                          /* samples to a waveform entry: 44100 / 150 */
#define MS(v) ((uint32_t)((uint64_t)(v) * 441 / 10))
#define RUN MS(166)                       /* closer than this, notes are a run */
#define ALIKE 34                          /* bars that differ more than this, 0 .. 255 on average, have a pattern each */
struct work {
    const uint8_t *b; uint32_t n; uint8_t loud[3]; int calm, full;       /* energy of a bar: below calm it rests, above full it goes */
    int level; uint32_t gap, same, shortest;       /* samples: between two notes, between two in one lane; the shortest to hold */
    int rest;                             /* a long note is let go so many places before the next sound, so that this can have its note */
    struct tap_note *out; int count, room;
    uint32_t pair_at, hold_end, hold_at;  /* the last double; where the last long one ends and began */
    int lane, dir, run, row;              /* row: so many in this lane one after the other */
    int alike;                            /* its hits all sound the same: their places in the bar count as well */
    uint8_t is[3][128];                  /* each height as 0 .. 255 of what is loud here, once: the player has no quick division, and this is asked for a hundred thousand times */
    uint32_t seen[256]; uint8_t cut[3];                       /* how bright a hit is, 0 .. 255: where the second, third and fourth lane begin */
};
/* a bar's 16 places: how hard each band hits there; how much of that is the tune; the least of lows and mids until the next place; so many places does a sound stay from there */
struct bar { uint32_t at[17]; uint8_t s[16][3], tune[16], least[16][2], stay[16]; int energy, kicks; };

static int norm(const struct work *w, uint32_t i, int k) { return w->is[k][w->b[i * 3 + (uint32_t)k] & 127]; }
static int hits(const struct work *w, uint32_t smp, int k)      /* 0 .. 255: how much louder than just before */
{
    uint32_t e = smp / SMP; int top = 0, low = 255;
    if (e < 10 || e + 5 >= w->n) return 0;
    for (uint32_t i = e - 3; i <= e + 4; i++) { int v = norm(w, i, k); if (v > top) top = v; }
    for (uint32_t i = e - 9; i <= e - 2; i++) { int v = norm(w, i, k); if (v < low) low = v; }
    return top > low ? top - low : 0;
}
/* The tune: what the mids and highs gain, and more so if the mids are still there afterwards: a drum is gone by then. The shares are from 77 real
 * songs, held against the pitched part of their sound: of all we could read off the waveform, these say best where a note of it begins */
static int tune(const struct work *w, uint32_t smp, int mid, int high)
{
    uint32_t e = smp / SMP; int before = 0, after = 0;
    if (e < 10 || e + 15 >= w->n) return 0;
    for (uint32_t i = 0; i < 8; i++) before += norm(w, e - 9 + i, 1);
    for (uint32_t i = 0; i < 10; i++) after += norm(w, e + 5 + i, 1);
    int stays = after / 10 - before / 8, v = (23 * mid + 17 * high + 11 * (stays > 0 ? stays : 0)) / 40;
    return v < 255 ? v : 255;
}
static int least(const struct work *w, uint32_t from, uint32_t to, int k)      /* the least of a band between two places, but for the hit itself and single gaps */
{
    int low = 255;
    for (uint32_t i = (from + MS(30)) / SMP + 1; i < to / SMP && i + 1 < w->n; i++) { int v = (norm(w, i - 1, k) + norm(w, i, k) + norm(w, i + 1, k)) / 3; if (v < low) low = v; }
    return low < 255 ? low : 0;
}
static int mean(const struct work *w, uint32_t from, uint32_t to, int k)
{
    int sum = 0, c = 0;
    for (uint32_t i = from / SMP; i < to / SMP && i < w->n; i += 2, c++) sum += norm(w, i, k);
    return c ? sum / c : 0;
}
static int energy(const struct work *w, uint32_t from, uint32_t to) { return (2 * mean(w, from, to, 0) + mean(w, from, to, 1) + mean(w, from, to, 2)) / 4; }

static void listen(struct work *w)        /* what is loud in this song, and what a full bar of it has */
{
    uint32_t hist[128];
    for (int k = 0; k < 3; k++) {
        uint32_t left = w->n * 3 / 100; int v = 127;
        memset(hist, 0, sizeof hist);
        for (uint32_t i = 0; i < w->n; i++) hist[w->b[i * 3 + (uint32_t)k] & 127]++;
        while (v > 12 && hist[v] <= left) left -= hist[v--];
        w->loud[k] = (uint8_t)v;
        for (int i = 0; i < 128; i++) w->is[k][i] = (uint8_t)(i * 255 / v < 255 ? i * 255 / v : 255);
    }
    memset(hist, 0, sizeof hist);
    uint32_t c = 0, sum = 0; int v = 127;
    for (uint32_t i = 0; i + 300 <= w->n; i += 300, c++) hist[energy(w, i * SMP, (i + 300) * SMP) / 2]++;
    while (v > 5 && (sum += hist[v]) <= c / 5) v--;            /* a fifth of the song is louder */
    w->full = v * 2 * 3 / 4; w->calm = v * 2 * 9 / 20;
}

static void put(struct work *w, uint32_t smp, int lane, int flag, uint32_t hold)
{
    if (w->count < w->room) w->out[w->count++] = (struct tap_note){ smp, (uint16_t)(hold / 44), (uint8_t)lane, (uint8_t)flag };
}
/* how bright a hit is: what it has in the highs and mids against the lows. 0 a bare kick .. 255 a bare hat */
static int bright(const struct bar *b, int i) { int l = b->s[i][0], m = b->s[i][1], h = b->s[i][2], all = l + m + h; return all ? (m * 128 + h * 255) / all : 0; }
/* the same for a song whose hits all sound alike: half of it is the place, so its beats walk over the pads, in the next bar from another one */
static int walked(int shine, int i, int bar) { static const uint8_t W[4] = { 0, 2, 1, 3 }; return shine / 2 + 42 * W[((i >> 2) + (i & 3 ? 1 + (i & 1) : 0) + bar) & 3]; }
/* the lane of a hit. Quick notes run along the lanes, the way the sound goes; the same lane four times over: the one beside it */
static int lane_for(struct work *w, uint32_t gap, int shine)
{
    int last = w->lane, l = (shine >= w->cut[0]) + (shine >= w->cut[1]) + (shine >= w->cut[2]);
    if (gap < RUN) {                                       /* a run */
        if (w->run++ == 0) w->dir = l > last || (l == last && last < 2) ? 1 : -1;
        l = last + w->dir;
        if (l < 0 || l > 3) { w->dir = -w->dir; l = last + w->dir; }
        return l;
    }
    w->run = 0;
    w->row = l == last ? w->row + 1 : 0;
    if (w->row >= 3) { w->row = 0; l += l == 3 || (l && shine < (w->cut[l - 1] + w->cut[l]) / 2) ? -1 : 1; }
    return l;
}
static int strength(const struct bar *b, int i) { int a = b->s[i][0], h = b->s[i][1] > b->s[i][2] ? b->s[i][1] : b->s[i][2]; return a > h ? a + h / 4 : h + a / 4; }

/* which of the 16 places are played in bars like a and b */
static uint32_t pattern(const struct work *w, const struct bar *a, const struct bar *b, int how_full)
{
    /* notes a second: calm, middle, full */
    static const uint8_t RATE[ARC_LEVELS][3] = { { 11, 16, 20 }, { 22, 32, 38 }, { 26, 44, 57 } };      /* tenths */
    static const int8_t PLACE[16] = { 60, -10, 24, 0, 24, -10, 24, 0, 40, -10, 24, 0, 24, -10, 26, 4 };
    uint32_t len = a->at[16] - a->at[0], six = len / 16, got = 0; int worth[16];
    int want = (int)((uint64_t)RATE[w->level][how_full] * len / 441000), step = w->level == ARC_EASY || six < MS(95) ? 2 : 1;
    if (step == 2 && 2 * six < MS(170)) step = 4;
    if (want < 1) want = 1;
    for (int i = 0; i < 16; i++) {                             /* the tune leads. Where it has nothing the kick and the snare are left, and they come where they come */
        int s = (strength(a, i) + strength(b, i)) / 2, t = (a->tune[i] + b->tune[i]) / 2, l = a->stay[i] || b->stay[i], low = i % 4 == 0 ? 50 : w->level == ARC_HARD ? 70 : i & 1 ? 110 : 80;
        worth[i] = i % step || (s < low && !l) ? -1 : (3 * t + s) / 2 + (w->level == ARC_EASY ? PLACE[i] * 3 / 2 : PLACE[i]) + (l ? 40 : 0) + (i ? 0 : (a->s[0][0] + b->s[0][0]) * 3 / 2);      /* a kick on the one is what all the others are felt against: it stays */
    }
    for (int k = 0; k < want; k++) {
        int best = -1;
        for (int i = 0; i < 16; i++) {
            if (worth[i] < 0 || got >> i & 1 || (best >= 0 && worth[i] <= worth[best])) continue;
            uint32_t with = got | 1u << i; int ok = 1, row = 0;
            for (int q = 1; q < 16 && ok; q++) if ((uint32_t)q * six < w->gap && (with >> i >> q & 1 || (i >= q && with >> (i - q) & 1))) ok = 0;
            for (int q = 0; q < 16; q++) { row = with >> q & 1 ? row + 1 : 0; if (row > 4) ok = 0; }
            if (ok) best = i;
        }
        if (best < 0) break;
        got |= 1u << best;
    }
    return got;
}
/* How many places a sound stays from there: a voice or a pad in the mids, else a long bass. It is over when half of it is gone, or when something
 * new is struck: the tune by more than still, or that bass */
static int stays(const struct bar *bar, int nbars, int at, int still)
{
    int most = 0;
    for (int k = 1; k >= 0; k--) {
        int from = bar[at / 16].least[at % 16][k], n = 0;
        for (int q = at; q < nbars * 16 && n < 16 && from >= (k ? 60 : 80); q++, n++) {
            const struct bar *x = &bar[q / 16]; int p = q % 16;
            if (x->least[p][k] * 2 < from || (n && (x->tune[p] > still || (!k && x->s[p][0] > 120)))) break;
        }
        if (n > most) most = n;
    }
    return most;
}
static uint32_t six_of(const struct bar *b) { return (b->at[16] - b->at[0]) / 16; }
/* Where a long note can begin in these bars. The stillest sounds first; only if there are none those with a little going on over them: so most
 * songs have some, and few hide something of the tune that one would rather have hit */
static void hold_places(const struct work *w, struct bar *bar, int nbars)
{
    int found = 0;
    for (int still = 100; !found && still <= 170; still += 35) for (int k = 0; k < nbars * 16; k++) {
        struct bar *x = &bar[k / 16]; int i = k % 16, n = stays(bar, nbars, k, still) - w->rest;
        x->stay[i] = (uint8_t)(n > 0 && (uint32_t)n * six_of(x) >= w->shortest && strength(x, i) >= (i % 8 ? 80 : 40) ? n : 0); found |= x->stay[i];
    }
}

static void four_bars(struct work *w, struct bar *bar, int nbars, int group)
{
    int e = 0, kicks = 0; uint32_t pat[4] = { 0, 0, 0, 0 };
    for (int b = 0; b < nbars; b++) { e += bar[b].energy; kicks += bar[b].kicks; }
    e /= nbars;
    if (e < 12) return;                                        /* silence */
    hold_places(w, bar, nbars);
    int full = e < w->calm || (kicks < nbars && e < w->full) ? 0 : e >= w->full && kicks >= nbars * 2 ? 2 : 1;
    for (int p = 0; p < 2 && p < nbars; p++) {
        const struct bar *q = p + 2 < nbars ? &bar[p + 2] : NULL; int differ = 0;
        for (int i = 0; q && i < 16; i++) { int d = strength(&bar[p], i) - strength(q, i); differ += d < 0 ? -d : d; }
        if (!q || differ > ALIKE * 16) { pat[p] = pattern(w, &bar[p], &bar[p], full); if (q) pat[p + 2] = pattern(w, q, q, full); }
        else pat[p] = pat[p + 2] = pattern(w, &bar[p], q, full);
    }
    for (int b = 0; b < nbars; b++) {
        const struct bar *x = &bar[b];
        for (int i = 0; i < 16; i++) {
            uint32_t at = x->at[i], half = (x->at[16] - x->at[0]) / 8, gap; int first = !w->count;
            if (!(pat[b] >> i & 1)) continue;
            if (strength(x, i) < (i % 4 ? 50 : 40) && !x->stay[i]) continue;  /* this bar does not have it */
            if (b + 1 < nbars && pat[b + 1] & 1 && x[1].s[0][0] >= 110 && x[1].at[0] - at < w->gap) continue;      /* too near to the next kick on the one: that one, not this */
            if (!full && b == 3 && i >= 8) break;              /* a calm part breathes at its end */
            const struct tap_note *l = first ? NULL : &w->out[w->count - 1];
            gap = first ? MS(5000) : at - l->smp;
            if (gap < w->gap || (gap < RUN && w->run >= 3)) continue;      /* four in a run, no more */
            if (w->pair_at && at - w->pair_at < half * 2 * 9 / 10) continue;      /* two hands need a moment */
            if (w->hold_end && at < w->hold_end + six_of(x) * (uint32_t)w->rest * 9 / 10) {
                if (at >= w->hold_end || i % 4 || w->level == ARC_EASY || (w->level == ARC_NORMAL && x->s[i][0] < 110)) continue;      /* after a long one: a moment's rest. Meanwhile: beats only, on NORMAL those with a kick, on EASY nothing */
            }
            int shine = w->alike ? walked(bright(x, i), i, b) : bright(x, i), lane = lane_for(w, gap, shine), held = w->hold_end && at < w->hold_end ? w->out[w->hold_at].lane : -1;
            for (int t = 0; t < 4; t++, lane = (lane + 1) & 3) {      /* a lane that is free, and rested */
                int ok = lane != held;
                for (int q = w->count - 1; q >= 0 && at - w->out[q].smp < w->same; q--) if (w->out[q].lane == lane) ok = 0;
                if (ok) break;
            }
            int part = !(group & 3) && !b && (first || w->out[w->count - 1].smp < bar[0].at[0]) ? TAP_PART : 0;
            uint32_t stay = 0; int apart = w->level == ARC_EASY ? 24 : w->level == ARC_NORMAL ? 8 : 4, n = x->stay[i], here = b * 16 + i;      /* places from one to the next */
            for (int q = here + 1; n && q < nbars * 16 && q < here + n + w->rest + apart; q++) if (pat[q / 16] >> (q % 16) & 1 && bar[q / 16].stay[q % 16] * 2 > n * 3) n = 0;      /* a much longer one comes: that one is held */
            if (n && held < 0 && (!w->hold_end || at >= w->hold_end + six_of(x) * (uint32_t)apart * 9 / 10)) stay = bar[(here + n) / 16].at[(here + n) % 16] - at;
            if (stay < MS(300) || stay > MS(6400)) stay = 0;  /* a grid that jumps: too short or too long to hold */
            w->lane = lane; w->seen[shine]++;
            if (stay) { w->hold_at = (uint32_t)w->count; w->hold_end = at + stay; put(w, at, lane, part, stay); continue; }
            /* two at once: a beat where the kick meets a snare or something as loud */
            int high = x->s[i][1] > x->s[i][2] ? x->s[i][1] : x->s[i][2], lane2 = (lane + 2) & 3, two = w->level > ARC_EASY && full && !(i & 3) && held < 0 && x->s[i][0] > 100 && high > 100 && gap > half * 9 / 10
                && (!w->pair_at || at - w->pair_at >= MS(w->level == ARC_HARD ? 2000 : 3500));
            for (int q = w->count - 1; two && q >= 0 && at - w->out[q].smp < w->same; q--) if (w->out[q].lane == lane2) two = 0;
            put(w, at, lane, part | (two ? TAP_PAIR : 0), 0);
            if (two) { put(w, at, lane2, TAP_PAIR, 0); w->pair_at = at; }
        }
    }
}

static int make(struct tap_note *out, int room, const struct arc_music *m, int level, uint8_t cut[3], int alike)
{
    static const uint16_t GAP[ARC_LEVELS] = { 400, 170, 95 }, SAME[ARC_LEVELS] = { 400, 240, 180 }, LONG[ARC_LEVELS] = { 800, 600, 450 };
    struct work w = { .b = m->bands, .n = m->band_count, .level = level < 0 || level >= ARC_LEVELS ? ARC_NORMAL : level, .out = out, .room = room - 1, .lane = 1, .dir = 1 };
    struct bar bar[4]; int nbars = 0, group = 0; uint32_t beat[5]; int nb = 0;
    if (!m->bands || m->band_count < 1500 || !m->notes) return 0;
    memcpy(w.cut, cut, 3); w.alike = alike;
    w.gap = MS(GAP[w.level]); w.same = MS(SAME[w.level]); w.shortest = MS(LONG[w.level]); w.rest = w.level == ARC_HARD ? 1 : 2;
    listen(&w);
    for (uint32_t i = 0; i < m->note_count; i++) {
        const struct arc_note *q = &m->notes[i];
        if (!q->in_bar) continue;
        if (nb == 4 && q->smp > beat[3]) {                     /* the first beat after a bar closes it */
            struct bar *x = &bar[nbars]; beat[4] = q->smp;
            x->kicks = 0;
            for (int k = 0; k < 16; k++) x->at[k] = beat[k / 4] + (beat[k / 4 + 1] - beat[k / 4]) * (uint32_t)(k % 4) / 4;
            x->at[16] = beat[4];
            for (int k = 0; k < 16; k++) { for (int z = 0; z < 3; z++) x->s[k][z] = (uint8_t)hits(&w, x->at[k], z); x->tune[k] = (uint8_t)tune(&w, x->at[k], x->s[k][1], x->s[k][2]); for (int z = 0; z < 2; z++) x->least[k][z] = (uint8_t)least(&w, x->at[k], x->at[k + 1], z); if (!(k & 3) && x->s[k][0] > 90) x->kicks++; }
            x->energy = energy(&w, x->at[0], x->at[16]);
            uint32_t len = x->at[16] - x->at[0];
            if (len > MS(900) && len < MS(6000) && ++nbars == 4) { four_bars(&w, bar, 4, group++); nbars = 0; }      /* a grid from 40 to 266 BPM */
            nb = 0;
        }
        if (nb ? q->in_bar == nb + 1 && q->smp > beat[nb - 1] : q->in_bar == 1) beat[nb++] = q->smp; else nb = 0;
    }
    if (nbars) four_bars(&w, bar, nbars, group);
    /* a quarter of the notes for each lane, by how bright they are; what sounds the same stays together. If they all sound alike: the
     * limits that give the emptiest lane the most, tried from a quarter downwards */
    uint32_t all = 0, sum = 0; int k = 0;
    for (int i = 0; i < 256; i++) all += w.seen[i];
    if (!alike) for (int i = 0; i < 256 && k < 3; i++) for (sum += w.seen[i]; k < 3 && sum * 4 >= all * (uint32_t)(k + 1); k++) { int at = i + 1, least = k ? cut[k - 1] + 10 : 0; at = at > least ? at : least; cut[k] = (uint8_t)(at > 255 ? 255 : at); }
    for (uint32_t part = 16; alike && all && part; part--) {
        uint32_t left = all; k = 0; sum = 0;
        for (int i = 0; i < 255 && k < 3; i++) if ((sum += w.seen[i]) * 64 >= all * part) { cut[k++] = (uint8_t)(i + 1); left -= sum; sum = 0; }
        if (k == 3 && left * 64 >= all * part) break;
    }
    return w.count;
}
int tap_notes_make(struct tap_note *out, int room, const struct arc_music *m, int level)
{
    int n = 0;
    for (int alike = 0; alike < 2; alike++) {
        uint8_t cut[3] = { 64, 128, 192 }; int use[4] = { 0 }, least;
        make(out, room, m, level, cut, alike);                 /* the first time only to learn how this song sounds */
        n = make(out, room, m, level, cut, alike);
        for (int i = 0; i < n; i++) use[out[i].lane]++;
        least = use[0]; for (int k = 1; k < 4; k++) if (use[k] < least) least = use[k];
        if (least * 8 >= n) break;                             /* an eighth of the notes for every pad, or once more with the places */
    }
    return n;
}
