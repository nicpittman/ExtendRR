/* arc_music.c -- ExtendRR: RR Arcade, beats, hits and drops of a song from its waveform and beat grid.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "arc_small.h"
#include <string.h>
#include "arc_music.h"

#define SMP 294u                          /* samples to a waveform entry: 44100 / 150 */
static inline int at_most(int v, int hi) { return v < hi ? v : hi; }

/* a value of a band as 0 .. 255 of what is loud in this song */
static inline int norm(const struct arc_song *s, int band, uint8_t v) { return at_most((v & 127) * 255 / s->loud[band], 255); }

static void add(struct arc_song *s, uint32_t smp, int band, int power, int in_bar)
{
    if (s->count < ARC_NOTES) s->note[s->count++] = (struct arc_note){ smp, (uint8_t)band, (uint8_t)power, (uint8_t)in_bar, 0 };
}
/* how much louder than the 40 ms before, at entry i; the first loudest entry of a rise only */
static int rise(const struct arc_song *s, const uint8_t *b, uint32_t n, uint32_t i, int band)
{
    int v = norm(s, band, b[i * 3 + (uint32_t)band]), low = 255;
    if (i < 6 || i + 1 >= n) return 0;
    for (uint32_t k = 2; k <= 6; k++) { int w = norm(s, band, b[(i - k) * 3 + (uint32_t)band]); if (w < low) low = w; }
    if (norm(s, band, b[(i + 1) * 3 + (uint32_t)band]) > v || norm(s, band, b[(i - 1) * 3 + (uint32_t)band]) >= v) return 0;
    return v - low;
}
static int strongest(const struct arc_song *s, const uint8_t *b, uint32_t n, uint32_t from, uint32_t to, int *band)
{
    int best = 0;
    for (uint32_t i = from; i < to && i < n; i++)
        for (int k = 0; k < 3; k++) { int r = rise(s, b, n, i, k) - 14 * k; if (r > best) { best = r; *band = k; } }        /* alike: the lower band names it */
    return best;
}
static uint32_t mean_low(const struct arc_song *s, const uint8_t *b, uint32_t n, uint32_t from, uint32_t to)
{
    uint32_t sum = 0, k = 0;
    for (uint32_t i = from; i < to && i < n; i++, k++) sum += (uint32_t)norm(s, 0, b[i * 3]);
    return k ? sum / k : 0;
}
void arc_song_read(struct arc_song *s, const uint8_t *b, uint32_t n, const struct arc_beat *beat, uint32_t nbeats)
{
    memset(s, 0, sizeof *s);
    if (!b || n < 300 || n > 150u * 3600) return;
    for (int k = 0; k < 3; k++) {                              /* loud: only 3 % of the song is louder */
        uint32_t hist[128] = { 0 }, left = n * 3 / 100; int v = 127;
        for (uint32_t i = 0; i < n; i++) hist[b[i * 3 + (uint32_t)k] & 127]++;
        while (v > 12 && hist[v] <= left) left -= hist[v--];
        s->loud[k] = (uint8_t)v;
    }
    s->end_smp = n * SMP;
    /* beats and the hits between them, in order */
    if (!beat || nbeats < 8) nbeats = 0;
    uint32_t last = 0, i = 6;
    for (uint32_t k = 0; k <= nbeats; k++) {
        uint32_t at = k < nbeats ? (uint32_t)((uint64_t)beat[k].ms * 3 / 20) : n;             /* entry of this beat */
        if (at > n) at = n;
        if (k < nbeats && at < last) continue;                 /* a grid that goes backwards: that beat is left out */
        for (; i + 5 < at; i++) {                              /* a hit within 33 ms of a beat is the beat */
            int band = 0, r = strongest(s, b, n, i, i + 1, &band);
            if (r < 70 || i < last + 9) continue;              /* never closer than 60 ms */
            add(s, i * SMP, band, at_most(r, 255), 0); last = i;
        }
        if (k == nbeats || at >= n) break;
        int band = 0, r = strongest(s, b, n, at > 4 ? at - 4 : 0, at + 6, &band);
        add(s, (uint32_t)((uint64_t)beat[k].ms * 441 / 10), band, r < 40 ? 0 : at_most(r, 255), beat[k].in_bar >= 1 && beat[k].in_bar <= 4 ? beat[k].in_bar : (int)(k % 4) + 1);
        s->nbeats++; last = at; i = at + 6;
    }
    if (nbeats > 1 && beat[nbeats - 1].ms > beat[0].ms) s->bpm_x100 = (uint32_t)((uint64_t)(nbeats - 1) * 6000000 / (beat[nbeats - 1].ms - beat[0].ms));
    /* drops: the lows are back, at a bar's first beat or any half second, after at least 7 s without them */
    uint32_t quiet = 0, step = 75;
    for (uint32_t at = 0; at + 2 * step < n && s->ndrops < ARC_DROPS; at += step) {
        if (mean_low(s, b, n, at, at + step) < 70) { quiet++; continue; }
        if (quiet >= 14 && mean_low(s, b, n, at + step, at + 5 * step) > 90) {
            uint32_t smp = at * SMP, near = 44100;
            for (uint32_t k = 0; k < s->count; k++) if (s->note[k].in_bar == 1) { uint32_t d = s->note[k].smp > smp ? s->note[k].smp - smp : smp - s->note[k].smp; if (d < near) { near = d; s->drop[s->ndrops] = s->note[k].smp; } }
            if (near == 44100) s->drop[s->ndrops] = smp;
            s->ndrops++;
        }
        quiet = 0;
    }
    s->ready = 1;
}

static uint32_t first_after(const struct arc_song *s, uint32_t smp)      /* the first note later than smp */
{
    uint32_t lo = 0, hi = s->count;
    while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (s->note[mid].smp > smp) hi = mid; else lo = mid + 1; }
    return lo;
}
void arc_music_at(struct arc_music *m, const struct arc_song *s, const uint8_t *bands, uint32_t nbands, uint32_t pos)
{
    m->pos_smp = pos; m->bands = bands; m->band_count = nbands;
    if (!s || !s->ready || !bands) return;
    uint32_t e = pos / SMP, k = first_after(s, pos);
    m->notes = s->note; m->note_count = s->count;
    if (e < nbands) {
        uint8_t *now[3] = { &m->low, &m->mid, &m->high }; uint32_t sum = 0, c = 0;
        for (int i = 0; i < 3; i++) *now[i] = (uint8_t)norm(s, i, bands[e * 3 + (uint32_t)i]);
        for (uint32_t i = e > 300 ? e - 300 : 0; i <= e; i += 5, c++) sum += (uint32_t)(norm(s, 0, bands[i * 3]) * 2 + norm(s, 1, bands[i * 3 + 1]) + norm(s, 2, bands[i * 3 + 2])) / 4;
        m->level = (uint8_t)(sum / c);
    }
    if (s->nbeats) {
        uint32_t a = k, b = k;                                 /* the beat we are in, and the next one */
        while (a > 0 && !s->note[a - 1].in_bar) a--;
        while (b < s->count && !s->note[b].in_bar) b++;
        uint32_t len = m->bpm_x100 && m->bpm_x100 < 264600000u ? 264600000u / m->bpm_x100 : 22050, no = 0;      /* never 0: it is divided by */
        if (!a) { m->beat = 0; m->beat_in_bar = 1; m->beat_q8 = 0; }
        else {
            const struct arc_note *q = &s->note[a - 1];
            if (b < s->count && s->note[b].smp > q->smp) len = s->note[b].smp - q->smp;
            for (uint32_t i = 0; i < a; i++) no += s->note[i].in_bar != 0;
            m->beat = no; m->beat_in_bar = q->in_bar;
            m->beat_q8 = (uint16_t)at_most((int)((uint64_t)(pos - q->smp) * 256 / len), 255);
        }
        m->drop_known = 0;
        for (uint32_t i = 0; i < s->ndrops; i++) if (s->drop[i] > pos) { m->drop_known = 1; m->drop_beats = (int32_t)((s->drop[i] - pos + len / 2) / len); break; }
    }
}
void arc_music_none(struct arc_music *m, uint32_t ms)
{
    memset(m, 0, sizeof *m);
    uint32_t in = ms % 500;
    m->beat = ms / 500; m->beat_q8 = (uint16_t)(in * 256 / 500); m->beat_in_bar = (uint8_t)(m->beat % 4 + 1);
    m->bpm_x100 = 12000; m->pos_smp = (uint32_t)((uint64_t)ms * 441 / 10); m->left_ms = 600000;
    m->low = (uint8_t)(in < 250 ? 220 - in * 220 / 250 : 0); m->mid = 90; m->high = (uint8_t)(in >= 250 && in < 350 ? 160 - (in - 250) * 160 / 100 : 0); m->level = 110;
}
