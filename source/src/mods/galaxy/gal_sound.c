/* gal_sound.c -- ExtendRR: GALAXY, what the small waveform of a song says about its sound (gal.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two numbers, each an axis of the map:
 *   bright   how much of what is there is highs. PWV6: highs and half of the mids against all three. PWAV has no bands: its whiteness,
 *            weighed with the height, which rekordbox makes from the same
 *   drive    how much of the song runs at full: the columns whose lows (PWAV: whose height) reach six tenths of the song's own loud part
 * Nothing in it is about style, mood or instruments: a waveform does not know them. The two kinds are never compared with each other: a song
 * is ranked among those of its own kind, and only the ranks are used.
 */
#include <string.h>
#include "gal.h"

/* the level that a tenth of the columns lie above */
static uint32_t loud(const uint32_t of[256], uint32_t n)
{
    uint32_t left = n / 10; int v = 255;
    while (v > 0 && of[v] <= left) left -= of[v--];
    return (uint32_t)v;
}
void gal_sound_bands(const uint8_t *e, uint32_t n, uint16_t raw[2])
{
    uint32_t of[256] = { 0 }, low = 0, mid = 0, high = 0, full = 0;
    raw[0] = raw[1] = 0;
    for (uint32_t i = 0; i < n; i++) { low += e[3 * i]; mid += e[3 * i + 1]; high += e[3 * i + 2]; of[e[3 * i]]++; }
    if (!n || !(low + mid + high)) return;
    const uint32_t top = loud(of, n), all = (low + mid + high) / 1000 + 1;
    for (uint32_t i = 0; i < n; i++) full += top && e[3 * i] * 10u >= top * 6u;
    const uint32_t b = (high + mid / 2) / all;
    raw[SND_BRIGHT] = (uint16_t)(b > 1000 ? 1000 : b); raw[SND_DRIVE] = (uint16_t)(full * 1000 / n);
}
void gal_sound_level(const uint8_t *e, uint32_t n, uint16_t raw[2])
{
    uint32_t of[256] = { 0 }, all = 0, white = 0, full = 0;
    raw[0] = raw[1] = 0;
    for (uint32_t i = 0; i < n; i++) { const uint32_t h = e[i] & 31; all += h; white += h * (e[i] >> 5); of[h]++; }
    if (!all) return;
    const uint32_t top = loud(of, n);
    for (uint32_t i = 0; i < n; i++) full += top && (e[i] & 31u) * 10u >= top * 6u;
    raw[SND_BRIGHT] = (uint16_t)(white * 143 / all > 1000 ? 1000 : white * 143 / all); raw[SND_DRIVE] = (uint16_t)(full * 1000 / n);
}
void gal_ranks(gal *g)
{
    for (int kind = SND_BANDS; kind <= SND_LEVEL; kind++) for (int k = 0; k < 2; k++) {
        uint32_t n = 0;
        for (uint32_t i = 0; i < g->n; i++) if (g->song[i].sound == kind) g->a[n++] = (gal_key){ g->song[i].raw[k], i };
        gal_sort(g->a, n);
        for (uint32_t i = 0, e; i < n; i = e) {              /* equal ones share the middle of their places */
            for (e = i + 1; e < n && g->a[e].k == g->a[i].k; e++) { }
            const uint32_t r = n > 1 ? (i + e - 1) * 255 / (2 * (n - 1)) : 128;
            for (uint32_t j = i; j < e; j++) g->song[g->a[j].i].rank[k] = (uint8_t)r;
        }
    }
}
