/* radio_sticks.h -- ExtendRR: made-up sticks for the tests of RR Radio, from tidy to as messy as real ones.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A stick is made of scenes (a genre and its tempo), a scene of crews (some artists, a part of that tempo), and a
 * playlist is mostly one crew; one in six mixes four of them on purpose. What a song really is stands beside what the stick says about it, so that a test can ask
 * how well Radio guessed.
 */
#ifndef RADIO_STICKS_H
#define RADIO_STICKS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/radio/radio_pick.h"

static uint32_t s_rnd = 1;
static uint32_t rnd(uint32_t n) { s_rnd ^= s_rnd << 13; s_rnd ^= s_rnd >> 17; s_rnd ^= s_rnd << 5; return n ? s_rnd % n : 0; }

static const struct { const char *family; int share, lo, hi; const char *tag[5]; } SCENE[] = {
    { "MELODIC",       27, 121, 126, { "Melodic House & Techno", "Progressive House", "melodic techno", "Progressive", "Melodic" } },
    { "TECHNO",        15, 126, 143, { "Techno (Peak Time / Driving)", "Techno", "Hard Techno", "techno (raw/deep/hypnotic)", "Industrial Techno" } },
    { "DRUM & BASS",    9, 170, 175, { "Drum & Bass", "drum'n'bass", "DnB", "Jungle", "Liquid D&B" } },
    { "GARAGE & BASS",  7, 126, 140, { "UK Garage / Bassline", "UKG", "Bass", "Speed Garage", "Grime" } },
    { "HOUSE",          5, 120, 128, { "House", "Deep House", "Tech House", "Bass House", "Afro House" } },
    { "DOWNTEMPO",      3,  80, 110, { "Ambient", "Downtempo", "Chillout", "Trip-Hop", "Lo-Fi" } },
    { "TRANCE",         2, 134, 142, { "Trance (Main Floor)", "Psy-Trance", "Goa", "trance", "Uplifting Trance" } },
    { "DUBSTEP",        2, 138, 144, { "Dubstep", "140 / Deep Dubstep", "Riddim", "dubstep", "Brostep" } },
    { "ELECTRONIC",     8, 100, 150, { "Electronic", "electronic", "ELECTRONIC", "Electronic", "Electronic" } },
};
#define N_SCENE ((int)(sizeof SCENE / sizeof *SCENE))
#define CREWS 5
static const char *const FOREIGN[] = { "\xc3\x89lectronique", "M\xc3\xbasica electr\xc3\xb3nica", "\xd0\xa2\xd0\xb5\xd1\x85\xd0\xbd\xd0\xbe", "\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e", "Tekk" };      /* the third and fourth: not in our letters */

typedef struct {
    const char *name;
    int songs, lists, more;              /* every song is in one playlist, and in `more` further ones for every 100 songs */
    int no_genre, no_key, no_bpm;        /* in 100 */
    int stars, played;                   /* in 100 */
    int all_in_one, foreign;             /* one list has every song; genres in other languages */
} stick_kind;
static const stick_kind STICKS[] = {
    { "messy",        7400,  226,  18, 27,   1,   1, 14, 33, 0, 0 },
    { "messy + all",  7400,  226,  18, 27,   1,   1, 14, 33, 1, 0 },
    { "no overlap",   7400,  226,   0, 27,   1,   1, 14, 33, 0, 0 },
    { "ten lists",    7400,  600, 900, 27,   1,   1, 14, 33, 0, 0 },
    { "no lists",     7400,    0,   0, 27,   1,   1, 14, 33, 0, 0 },
    { "no genres",    7400,  226,  18, 100,  1,   1, 14, 33, 0, 0 },
    { "no keys",      3000,  100,  18, 20, 100,   1,  0,  0, 0, 0 },
    { "languages",    3000,  100,  18,  5,   2,   2,  0,  0, 0, 1 },
    { "one list",     3000,    0,   0, 100,  5,   5,  0,  0, 1, 0 },
    { "only files",   2000,    0,   0, 100, 100, 100, 0,  0, 0, 0 },
    { "three songs",     3,    1,   0, 0,    0,   0,  0,  0, 1, 0 },
    { "one song",        1,    0,   0, 0,    0,   0,  0,  0, 0, 0 },
    { "20000 songs", 20000, 1000, 900, 30,   3,   3, 10, 30, 1, 0 },
};
#define N_STICKS ((int)(sizeof STICKS / sizeof *STICKS))

typedef struct { pick_lib l; uint8_t *scene, *crew; int *home; uint64_t *of; } stick;      /* home: the first playlist it is in, -1 = none; of: the crews of a playlist, a bit each */
static int a_list(const uint64_t *of, const uint32_t *size, int lists, int crew)       /* mostly one of its crew, big ones more often */
{
    int any = !rnd(12), at = -1; uint32_t sum = 0;
    for (int p = 0; p < lists; p++) if (any || of[p] >> crew & 1) { sum += size[p]; if (rnd(sum) < size[p]) at = p; }
    return at < 0 ? (int)rnd((uint32_t)lists) : at;
}
static stick make_stick(const stick_kind *k, uint32_t seed)
{
    size_t n = (size_t)k->songs; uint32_t most = (uint32_t)(n + n * (size_t)k->more / 100 + n), entries = 0;
    stick s = { .scene = malloc(n + 1), .crew = malloc(n + 1), .home = malloc((n + 1) * sizeof *s.home), .of = calloc((size_t)k->lists + 1, sizeof *s.of) };
    struct { uint32_t list, song; } *in = malloc((most + 1) * sizeof *in);
    uint32_t *one = malloc((n * 2 + most + 1) * sizeof *one), *size = malloc(((size_t)k->lists + 1) * sizeof *size);
    s_rnd = seed;
    for (int p = 0; p < k->lists; p++) {
        static const int CLOSE[] = { 0, 1, 3, 4 };                   /* scenes that meet at 126 BPM: only the genre tells them apart */
        int g = 0, r = (int)rnd(78); while (g < N_SCENE - 1 && (r -= SCENE[g].share) >= 0) g++;
        if (rnd(6)) s.of[p] = 1ull << (g * CREWS + (int)rnd(CREWS)); else for (int m = 0; m < 4; m++) s.of[p] |= 1ull << (CLOSE[m] * CREWS + (CLOSE[m] ? 0 : 3));
        size[p] = rnd(2) ? 5 + rnd(20) : rnd(6) ? 30 + rnd(40) : 80 + rnd(300);
    }
    if (!pick_begin(&s.l, (uint32_t)n, (uint32_t)k->lists + 1, most)) abort();
    for (int i = 0; i < k->songs; i++) {
        char path[160], title[64], artist[64]; const char *tag = "";
        int g = 0, r = (int)rnd(78), c = (int)rnd(CREWS); while (g < N_SCENE - 1 && (r -= SCENE[g].share) >= 0) g++;
        s.scene[i] = (uint8_t)g; s.crew[i] = (uint8_t)(g * CREWS + c); s.home[i] = -1;
        snprintf(artist, sizeof artist, "Artist %d-%u", s.crew[i], rnd(rnd(60) + 1));           /* some artists have many songs */
        if (i > 9 && !rnd(33)) snprintf(title, sizeof title, "Tune %d", i - 5); else snprintf(title, sizeof title, "Tune %d", i);
        if (rnd(100) < 2) artist[0] = 0;
        snprintf(path, sizeof path, "/Contents/%s/Album %u/%d.mp3", artist[0] ? artist : "UnknownArtist", rnd(3), i);
        if ((int)rnd(100) >= k->no_genre) { tag = rnd(100) < 2 ? title : SCENE[g].tag[rnd(5)]; if (k->foreign) tag = FOREIGN[g % 5]; }
        uint32_t wide = (uint32_t)(SCENE[g].hi - SCENE[g].lo) * 100, bpm = (uint32_t)SCENE[g].lo * 100 + wide * (uint32_t)c / (2 * CREWS) + rnd(wide * 6 / 10 + 1);
        if (rnd(2)) bpm = bpm / 100 * 100;
        pick_add(&s.l, (uint32_t)i * 3 + 7, path, title, artist, tag, (int)rnd(100) < k->no_bpm ? 0 : bpm, (int)rnd(100) < k->no_key ? -1 : (int)rnd(24), (int)rnd(100) < k->stars, (int)rnd(100) < k->played);
        for (int m = k->lists ? 1 + k->more / 100 + ((int)rnd(100) < k->more % 100) : 0; m > 0 && entries < most; m--) {
            int p = a_list(s.of, size, k->lists, s.crew[i]);
            if (s.home[i] < 0) s.home[i] = p;
            in[entries].list = (uint32_t)p; in[entries++].song = (uint32_t)i;
        }
    }
    for (int p = 0; p < k->lists; p++) { uint32_t m = 0; for (uint32_t e = 0; e < entries; e++) if (in[e].list == (uint32_t)p) one[m++] = in[e].song; pick_add_list(&s.l, (uint32_t)p + 100, one, m, 1); }
    if (k->all_in_one) { for (size_t i = 0; i < n; i++) one[i] = (uint32_t)i; pick_add_list(&s.l, 99, one, (uint32_t)n, 0); }
    free(in); free(one); free(size);
    pick_end(&s.l);
    return s;
}
static void free_stick(stick *s) { pick_free(&s->l); free(s->scene); free(s->crew); free(s->home); free(s->of); }
#endif
