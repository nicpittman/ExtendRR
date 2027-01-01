/* splash_wave.c -- ExtendRR: the start animation's waveform where it does not come from the screen (SPD_LOAD), and how high its bars are.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A song that plays gives its own: what is heard while the animation runs, and some seconds more. Without one there is a waveform of our
 * own, so that nothing here needs a deck. Both in one quiet colour: the blue is the name's.
 */
#include <string.h>
#include "splash_draw.h"

#define QUIET 0x9537                             /* slate, light */
static int thin(int i) { const int e = i < SPD_BARS / 2 ? i : SPD_BARS - 1 - i; return e > 40 ? 104 : 26 + sp_smooth(e * 1024 / 40) * 78 / 1024; }      /* at both ends */

/* The bars, each against what is around it */
static void heights(spd *s, const int *tall)
{
    int lo = 1 << 30, hi = 0;
    for (int i = 0; i < SPD_BARS; i++) { if (tall[i] < lo) lo = tall[i]; if (tall[i] > hi) hi = tall[i]; }
    for (int i = 0; i < SPD_BARS; i++) {
        int l = 1 << 30, h = 0;                  /* against what is around it, so that every part has its peaks */
        for (int k = i - 12; k <= i + 12; k++) if (k >= 0 && k < SPD_BARS) { if (tall[k] < l) l = tall[k]; if (tall[k] > h) h = tall[k]; }
        const int own = h > l ? (tall[i] - l) * 1024 / (h - l) : 0, all = (tall[i] - lo) * 1024 / (hi - lo + 1);
        int v = (own * 7 + all * 3) / 10;
        v = v * (512 + v / 2) / 1024;
        s->amp[i] = (int16_t)(5 + v * thin(i) / 1024);
    }
}
static void quiet(spd *s, int i, int high)       /* its middle is lighter where the highs are, 0..32 */
{
    s->out[i] = QUIET; s->core[i] = sp_mix(0xffff, QUIET, (unsigned)high);
}

int spd_song(spd *s, const uint8_t *bands, int n)
{
    static int tall[SPD_BARS];
    const int each = n / SPD_BARS;
    int most = 0;
    if (each < 1) return -1;
    for (int i = 0; i < SPD_BARS; i++) {
        int peak = 0, high = 0, sum = 1;
        for (int k = i * each; k < (i + 1) * each; k++) {
            const uint8_t *b = bands + k * 3; const int v = b[0] * 2 + b[1] + b[2];      /* the kick is what one sees */
            if (v > peak) peak = v;
            high += b[2] * 2 + b[1]; sum += v;
        }
        tall[i] = peak; if (peak > most) most = peak;
        quiet(s, i, sp_in(16 + high * 24 / sum, 16, 32));
    }
    if (most < 24) { spd_own_wave(s); return -1; }                   /* silence is no waveform */
    heights(s, tall);
    return 0;
}
/* Eight beats: a kick that falls away, a light one between two of them, and what goes on underneath */
void spd_own_wave(spd *s)
{
    unsigned r = 7;
    for (int i = 0; i < SPD_BARS; i++) {
        const int f = i % 25, g = f < 12 ? 12 - f : f - 12, bar = i / 25;
        const int kick = f < 10 ? 1024 - f * f * 9 - f * 20 : 0, hat = g < 4 ? (bar & 1 ? 620 : 400) - g * 110 : 0, bed = 110 + sp_smooth(sp_part(i % 100, 20, 90)) * 260 / 1024;
        r = r * 1103515245u + 12345u;
        int v = kick > hat ? kick : hat;
        if (v < bed) v = bed;
        v = v * (720 + (int)(r >> 16 & 255) * 304 / 255) >> 10;      /* no two bars are the same */
        s->amp[i] = (int16_t)(5 + v * thin(i) / 1024);
        quiet(s, i, hat >= kick ? 28 : 20);
    }
}
