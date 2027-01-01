/* galaxy_made_up.h -- ExtendRR: a made-up stick for GALAXY's tests and pictures: songs, playlists, evenings and waveforms that nobody ever
 * made, the same ones every time. Titles are plain words put together.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef GALAXY_MADE_UP_H
#define GALAXY_MADE_UP_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/galaxy/gal.h"

static uint32_t mu_r; static uint32_t mu(uint32_t n) { mu_r = mu_r * 1664525u + 1013904223u; return n ? (mu_r >> 8) % n : 0; }
static const struct mu_genre { const char *tag; int lo, hi, bright, drive, share; } MU_G[] = {
    { "Tech House", 124, 129, 120, 190, 20 }, { "Techno (Peak Time)", 134, 142, 70, 220, 17 }, { "Deep House", 118, 123, 70, 90, 13 }, { "Drum & Bass", 172, 176, 170, 200, 11 }, { "UK Garage", 130, 135, 190, 130, 9 },
    { "Melodic House", 120, 125, 110, 120, 9 }, { "Trance", 136, 141, 210, 190, 7 }, { "Downtempo", 88, 104, 60, 40, 6 }, { "Disco", 112, 122, 200, 150, 5 }, { "Breaks", 128, 136, 150, 160, 3 }, };
static const char *const MU_A[] = { "Silver", "Paper", "Night", "Glass", "Copper", "Low", "Electric", "Hidden", "Slow", "Second", "Velvet", "Concrete", "Northern", "Salt", "Blue", "Hollow", "Warm", "Distant", "Neon", "Quiet", "Broken", "Golden", "Static", "Little", "Heavy", "Open", "Last", "Early", "Magnetic", "Soft" };
static const char *const MU_B[] = { "Harbour", "Signal", "Garden", "Machine", "Window", "River", "Motion", "Letters", "Circuit", "Station", "Shadow", "Avenue", "Mirror", "Weather", "Engine", "Horizon", "Pattern", "Season", "Lantern", "Corridor", "Satellite", "Echo", "Ladder", "Orbit", "Current", "Island", "Thunder", "Compass", "Parade", "Ritual" };
static const char *const MU_C[] = { "Norr", "Kaya Venn", "Oda", "The Lanes", "M. Aster", "Tilde", "Ruben Ode", "Hexa", "Marlow", "Sora Lin", "Dovetail", "Pilot Two", "Vera Kast", "Lumen", "Ostra", "Field Day", "Ivo Brandt", "Cassia", "Drei", "Parallel", "Nim", "Greta Moor", "Alder", "Kinet", "Yuma" };
#define MU_N(a) (uint32_t)(sizeof(a) / sizeof *(a))

/* n songs; sound: 0 no waveforms, 1 all. The first evenings and playlists are those of a DJ who stays in a style and climbs a little */
static int made_up(gal *g, uint32_t n, int sound, uint32_t seed)
{
    const uint32_t lists = n < 40 ? 2 : n < 400 ? 9 : 22, per = n < 40 ? n / 3 : n < 400 ? 18 : n / 13, nights = n < 40 ? 1 : 14; uint32_t *of = calloc(n + 1, sizeof *of), *one = calloc(per * 4 + 64, sizeof *one);
    static const char *const NAME[] = { "Warm Up", "Peak Time", "Late and Low", "Garage Party", "Rollers", "Sunrise", "Friends' Night", "Tools", "Terrace", "New This Week", "Opening Set", "Deep Cuts", "After Hours", "Big Room", "Vocals", "Festival", "Basement", "Classics", "Road Trip", "Closing", "Half Time", "Radio Show" };
    mu_r = seed;
    if (!gal_begin(g, n, lists, lists * per * 2, nights * 40, n * 60 + 600) || !gal_kids(g, lists)) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t x = mu(100), k = 0; char t[80], a[40], path[60]; while (x >= (uint32_t)MU_G[k].share) x -= (uint32_t)MU_G[k++].share;
        const struct mu_genre *q = &MU_G[k]; of[i] = k;
        snprintf(t, sizeof t, "%s %s%s", MU_A[mu(MU_N(MU_A))], MU_B[mu(MU_N(MU_B))], mu(5) ? "" : mu(2) ? " (Original Mix)" : " (Dub)");
        snprintf(a, sizeof a, "%s", MU_C[(k * 5 + mu(9)) % MU_N(MU_C)]); snprintf(path, sizeof path, "/Contents/%u/%u.mp3", k, i);
        const int key = mu(40) ? (int)((mu(4) ? mu(12) * 2 : mu(24)) ) : -1; const uint32_t bpm = mu(60) ? (uint32_t)q->lo * 100 + mu((uint32_t)(q->hi - q->lo) * 4 + 1) * 25 : 0;
        gal_add(g, 1000 + i * 3, path, t, a, mu(14) ? q->tag : "", bpm, key, 0);
        if (sound) {                             /* a waveform of 400 columns with this much bass and treble, breaks where it is not driving */
            uint8_t e[400 * 3]; const int b = q->bright + (int)mu(90) - 45, d = q->drive + (int)mu(90) - 45;
            for (int c = 0; c < 400; c++) { const int full = (int)((c / 3 * 97u + i * 31) % 255) < d + 20; e[3 * c] = (uint8_t)(full ? 95 + mu(20) : 12 + mu(20)); e[3 * c + 1] = (uint8_t)(30 + mu(25)); e[3 * c + 2] = (uint8_t)(b < 0 ? 0 : (b * (full ? 90 : 40) / 255) + (int)mu(8)); }
            if (mu(50)) { gal_sound_bands(e, 400, g->song[i].raw); g->song[i].sound = SND_BANDS; } else g->song[i].sound = SND_HAS_NONE;
        }
    }
    for (uint32_t l = 0; l < lists; l++) {
        uint32_t m = 0; const uint32_t want = l % MU_N(MU_G); const int mixed = l % 5 == 4;
        for (uint32_t tries = 0; m < per / 2 + mu(per) + 3 && m < per * 2 && tries < n * 3; tries++) { const uint32_t s = mu(n); if ((mixed ? of[s] == want || of[s] == (want + 3) % 10 : of[s] == want)) { uint32_t k = 0; while (k < m && one[k] != s) k++; if (k == m) one[m++] = s; } }
        gal_add_list(g, NAME[l], one, m, 1);
        gal_add_kid(g, NAME[l], 50 + l, 0); for (uint32_t k = 0; k < m; k++) { gal_song *s = &g->song[one[k]]; if (!s->kid || m < g->lib.list[s->kid - 1].n) s->kid = (uint16_t)(l + 1); }      /* FOLDERS: each playlist is a group, a song belongs to its smallest one */
    }
    uint32_t love[40]; for (uint32_t k = 0; k < 40; k++) love[k] = mu(n);
    for (uint32_t e = 0; e < nights; e++) {      /* an evening goes through three styles; some songs are always there, two always in the same order */
        uint32_t m = 0; const uint32_t len = n < 40 ? n / 2 : 24 + mu(12); uint32_t want = mu(5);
        for (uint32_t tries = 0; m < len && tries < n * 20 + 200; tries++) {
            if (m && m % 9 == 0 && !mu(3)) want = (want + 1) % 6;
            const uint32_t s = mu(3) ? mu(n) : love[mu(40) * mu(40) / 40]; if (of[s] != want && n > 60) continue;
            one[m++] = s; if (s == love[1] || s == love[2]) one[m++] = love[3];
        }
        gal_add_hist(g, one, m);
    }
    gal_end(g); gal_ranks(g);
    free(of); free(one);
    return 1;
}
#endif
