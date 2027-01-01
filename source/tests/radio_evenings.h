/* radio_evenings.h -- ExtendRR: whole evenings of Radio on a made-up stick like a real one, counted. Included by
 * host_radiopick_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 7,400 songs, 222 playlists (many of them tiny), 14 genres from 70 to 175 BPM, albums, songs that are there twice, with
 * other spellings, longer versions and remixes by others. What a song really is stands in tr[], beside what the stick says.
 * Everything is counted from that and from the songs' own numbers, never with the chooser's words. Two ways to play: the
 * slider goes home after each mix (the next mix starts at the song's own tempo), or it stays, as with WIDE.
 */
#ifndef RADIO_EVENINGS_H
#define RADIO_EVENINGS_H
#include "radio_sticks.h"
#include "../src/mods/browse/mixes.h"
#ifndef SIM_NEW                          /* the chooser before 2026-12-25 can be counted too, with this line empty */
#define SIM_NEW(...) __VA_ARGS__
#endif

static const struct { const char *tag[3]; int share, lo, hi; } WORLD[] = {
    { { "House", "Deep House", "Tech House" }, 17, 118, 128 },      { { "Techno", "Hard Techno", "Techno (Peak Time)" }, 12, 126, 145 },
    { { "Melodic House & Techno", "Progressive House", "Melodic" }, 11, 119, 126 }, { { "Drum & Bass", "DnB", "Jungle" }, 9, 168, 175 },
    { { "Hip-Hop", "Hip Hop", "Rap" }, 11, 76, 104 },               { { "R&B", "RnB", "R & B" }, 5, 70, 100 },
    { { "Disco", "Funk", "Soul" }, 8, 104, 124 },                   { { "Pop", "Pop", "pop" }, 8, 90, 132 },
    { { "Electronica", "Electronica", "electronica" }, 6, 96, 140 },{ { "Reggae", "Dub", "Dancehall" }, 4, 70, 98 },
    { { "UK Garage", "Bassline", "Speed Garage" }, 4, 128, 138 },   { { "Trance", "Psy-Trance", "Goa" }, 2, 134, 142 },
    { { "Downtempo", "Trip Hop", "Chillout" }, 2, 78, 104 },        { { "Rock", "Indie", "Rock" }, 1, 100, 160 },
};
#define WORLDS ((int)(sizeof WORLD / sizeof *WORLD))
struct truth { uint32_t tune; uint8_t world, crew, remix; };         /* tune: the song it is, in whatever version; remix: by somebody else */
typedef struct { pick_lib l; struct truth *tr; int *home; uint32_t n; } world;

static void words(char *o, size_t n, uint32_t i)                     /* a title of its own for every number */
{
    static const char *const A[] = { "Night", "Golden", "Paper", "Silver", "Broken", "Summer", "Hidden", "Electric", "Velvet", "Distant", "Burning", "Quiet", "Purple", "Hollow", "Lonely", "Rising" },
        *const B[] = { "Drive", "River", "Moon", "Garden", "Signal", "Mirror", "Engine", "Letters", "Harbour", "Shadow", "Window", "Fever", "Ocean", "Machine", "Valley", "Thunder" },
        *const C[] = { "", " Again", " for You", " in Berlin", " Tonight", " of Love", " Part 1", " Part 2", " Forever", " Dub Plate", " 1999", " Slowly", " at Dawn", " Runner", " No 5", " Blues" },
        *const D[] = { "", "My ", "The ", "No ", "Your ", "Last ", "First ", "One " };
    snprintf(o, n, "%s%s %s%s", D[i / 4096 % 8], A[i % 16], B[i / 16 % 16], C[i / 256 % 16]);
}
static world make_world(uint32_t songs, uint32_t lists, uint32_t seed)
{
    world w = { .tr = calloc(songs + 1, sizeof *w.tr), .home = malloc((songs + 1) * sizeof *w.home), .n = songs };
    uint32_t most = songs * 2 + 100, *one = malloc((most + 1) * sizeof *one), tune = 0; uint16_t *bpm = malloc((songs + 1) * sizeof *bpm), *len = malloc((songs + 1) * sizeof *len); char *names = malloc(songs * 100 + 1), *crew_of = malloc(songs * 64 + 1);
    struct { uint8_t world, crew, two, mood; uint32_t size; } *p = calloc(lists + 1, sizeof *p);
    s_rnd = seed;
    if (!pick_begin(&w.l, songs, lists, most)) abort();
    for (uint32_t i = 0, left = 0, g = 0, crew = 0, artist = 0, album = 0, no_tag = 0; i < songs; i++, left--) {
        char *title = names + i * 100, by[64], path[200], t[64]; struct truth *o = &w.tr[i];
        if (!left) {                                                 /* an album or a single: songs of one artist with neighbouring numbers */
            int r = (int)rnd(100); g = 0; while (g < (uint32_t)WORLDS - 1 && (r -= WORLD[g].share) >= 0) g++;
            left = rnd(3) ? 1 + rnd(3) : 6 + rnd(12); crew = rnd(4); artist = rnd(rnd(songs / 60) + 1); album++; no_tag = rnd(100) < 40;
        }
        uint32_t wide = (uint32_t)(WORLD[g].hi - WORLD[g].lo) * 100, own = tune++, secs = 170 + rnd(300); int key = (int)rnd(24), kind = i > 50 ? (int)rnd(100) : 99;
        bpm[i] = (uint16_t)((uint32_t)WORLD[g].lo * 100 + wide * crew / 5 + rnd(wide * 2 / 5 + 1));
        if (rnd(3)) bpm[i] = (uint16_t)(bpm[i] / 100 * 100);
        *o = (struct truth){ own, (uint8_t)g, (uint8_t)crew, 0 };
        snprintf(by, sizeof by, "Crew %u of %u-%u", artist, g, crew); words(title, 100, own);
        if (kind < 12) {                                             /* the one before once more: another version, the same under another name, or a remix */
            static const char *const V[] = { "%s (Extended Mix)", "%s (Original Mix)", "%s - Radio Edit", "%s [Club Mix]", "%s (Instrumental)" }, *const S[] = { "03 - %s", "%s.mp3", "%s (feat. Somebody)", "%s www.songs.com", "%s", "%s x" };
            uint32_t b = i - 1; own = w.tr[b].tune; words(t, sizeof t, own); *o = w.tr[b]; o->remix = 0; memcpy(by, crew_of + b * 64, sizeof by);
            if (w.tr[b].remix) o->tune = own = tune++, words(title, 100, own);
            else if (kind < 6) snprintf(title, 100, V[rnd(5)], t), bpm[i] = bpm[b], key = w.l.song[b].key, secs += 60;
            else if (kind < 9) snprintf(title, 100, S[rnd(6)], t), bpm[i] = bpm[b], key = w.l.song[b].key, secs = len[b] + rnd(2);
            else snprintf(title, 100, "%s (Mixer %u Remix)", t, rnd(50)), o->remix = 1;
        } else if (kind == 12) snprintf(title, 100, "%s", (const char *[]){ "Intro", "Untitled", "Track 01", "Outro" }[rnd(4)]);
        snprintf(path, sizeof path, "/Contents/%s/Album %u/%u.mp3", by, album, i);
        pick_add(&w.l, i + 1, path, title, by, no_tag ? "" : WORLD[g].tag[rnd(3)], rnd(200) ? bpm[i] : 0, rnd(60) ? key : -1, rnd(100) < 10, rnd(100) < 30);
        w.home[i] = -1; memcpy(crew_of + i * 64, by, 64); len[i] = (uint16_t)secs;
    }
    for (uint32_t i = 0; i < lists; i++) {
        uint32_t k = rnd(100); int r = (int)rnd(100), g = 0; while (g < WORLDS - 1 && (r -= WORLD[g].share) >= 0) g++;
        p[i].world = (uint8_t)g; p[i].crew = (uint8_t)rnd(4); p[i].two = rnd(6) ? 0 : 1; p[i].mood = i % 4 ? p[i - 1].mood : rnd(100) < 30; p[i].size = k < 40 ? 3 + rnd(9) : k < 80 ? 12 + rnd(48) : k < 95 ? 60 + rnd(120) : 200 + rnd(200);
        uint32_t n = 0, tries = songs * 2;
        while (n < p[i].size && tries--) {                           /* albums go in whole or in part: songs with neighbouring numbers. Four in a row may be a mood, whatever the tempo,
                                                                      * and then they share most of their songs, as lists do that a DJ made out of older ones */
            uint32_t s = rnd(songs), run = 1 + rnd(5); if (p[i].mood && i % 4 && rnd(4)) { const pick_list *was = &w.l.list[w.l.lists - 1]; if (was->n) s = w.l.entry[was->first + rnd(was->n)], run = 1; }
            const struct truth *o = &w.tr[s];
            if (!p[i].mood && !(o->world == g && (o->crew == p[i].crew || p[i].two || !rnd(5))) && rnd(300)) continue;
            for (uint32_t x = s; run-- && x < songs && w.tr[x].world == o->world && n < p[i].size; x++) { if (w.home[x] < 0) w.home[x] = (int)i; one[n++] = x; }
        }
        pick_add_list(&w.l, i + 1, one, n, 1);
    }
    pick_end(&w.l);
    SIM_NEW(for (uint32_t i = 0; i < songs; i++) pick_more(&w.l, i, names + i * 100, crew_of + i * 64, len[i], 0); pick_same(&w.l);)
    free(one); free(p); free(bpm); free(len); free(names); free(crew_of);
    return w;
}
static void free_world(world *w) { pick_free(&w->l); free(w->tr); free(w->home); }

enum { T_PICKS, T_25, T_4, T_6, T_OCTAVE, T_KEY, T_ARTIST, T_TWICE, T_REMIX, T_SAME3, T_FAR3, T_GENRE, T_LIST, T_LISTS, T_RUN, T_FALSE, T_N };
static const char *const TALLY[T_N] = { "songs", "more than 2.5 % away in tempo", "more than 4 % away", "more than 6 % away", "  of these half or double", "key does not mix", "same artist within 6", "same song or version again",
    "remix of one within 6", "third time the same key", "3 songs later 4+ steps on the wheel", "of the first song's genre", "of the first song's playlist", "playlists in 40 songs, times 100", "longest run in one playlist", "wrongly taken for played" };
static double away(double want, double own) { double d = (want / own - 1) * 100; return d < 0 ? -d : d; }
static int wheel(int a, int b) { int d = (b / 2 - a / 2 + 12) % 12; return d > 6 ? 12 - d : d; }

/* one evening of n songs; stays: what the slider does, told: what the chooser believes; t: what is counted, added up */
static void one_evening(world *w, const pick_want *ask, int stays, int told, int n, uint32_t seed, long t[T_N])
{
    static pick_past a; pick_lib *l = &w->l; pick_want q = *ask; int song[64], from, run = 1, lists = 0; pick_choice c;
    s_rnd = seed * 2654435761u | 1; memset(&a, 0, sizeof a); a.rnd = seed * 40503u | 1;
    pick_again(l, &a);
    if (seed & 1) do from = (int)rnd(l->n); while (!l->song[from].bpm);
    else do { const pick_list *o = &l->list[rnd(l->lists)]; from = o->n ? (int)l->entry[o->first + rnd(o->n)] : 0; } while (!l->song[from].bpm || w->home[from] < 0);      /* any song, or out of any playlist: the tiny ones as often as the big ones */
    double heard = l->song[from].bpm; uint32_t before = l->song[from].bpm;      /* before: what is heard while the next one is being chosen */
    pick_plays(l, &a, &q, l->song[from].id, 1); song[0] = from;
    for (int i = 1; i <= n; i++) {
        q.heard = before;
        SIM_NEW(q.stays = (uint8_t)told;)
        if (!pick_next(l, &a, &q, &c)) break;
        int s = pick_find(l, c.id), was = song[i - 1], far = i > 6 ? i - 6 : 0; const pick_song *o = &l->song[s], *p = &l->song[was]; double d = o->bpm ? away(heard, o->bpm) : 99;
        t[T_PICKS]++; t[T_25] += d > 2.501; t[T_4] += d > 4.001; t[T_6] += d > 6.001; t[T_OCTAVE] += d > 20 && o->bpm && (away(heard, o->bpm * 2.) < 6 || away(heard, o->bpm / 2.) < 6);
        t[T_KEY] += o->key >= 0 && p->key >= 0 && mix_relation(p->key, o->key, 0) < 0;
        t[T_SAME3] += i > 1 && o->key >= 0 && o->key == p->key && l->song[song[i - 2]].key == o->key;
        t[T_FAR3] += i > 2 && o->key >= 0 && l->song[song[i - 3]].key >= 0 && wheel(l->song[song[i - 3]].key, o->key) > 3;
        for (int k = i - 1, no = 0; k >= far; k--) if (o->artist && l->song[song[k]].artist == o->artist && !no) no = 1, t[T_ARTIST]++;
        for (int k = 0, no = 0; k < i && !no; k++) if (w->tr[song[k]].tune == w->tr[s].tune) { if (!w->tr[s].remix && !w->tr[song[k]].remix) no = 1, t[T_TWICE]++; else if (i - k <= 6) no = 1, t[T_REMIX]++; }
        t[T_GENRE] += w->tr[s].world == w->tr[from].world;
        for (uint32_t x = 0, in = 0; w->home[from] >= 0 && x < l->list[w->home[from]].n && !in; x++) if (l->entry[l->list[w->home[from]].first + x] == (uint32_t)s) in = 1, t[T_LIST]++;
        if (w->home[s] >= 0 && w->home[s] == w->home[was]) { if (++run > t[T_RUN]) t[T_RUN] = run; } else run = 1, lists++;
        song[i] = s;
        if (!o->bpm) heard = before = 0;
        else {                                                       /* the mix: the new one is brought to what is heard, if the slider can; then it goes home or stays */
            double two = away(heard, o->bpm) <= 6.001 ? heard : away(heard, o->bpm / 2.) <= 6.001 ? heard * 2 : away(heard, o->bpm * 2.) <= 6.001 ? heard / 2 : o->bpm;
            if (heard <= 0) two = o->bpm;
            before = (uint32_t)(two + .5); heard = stays ? two : o->bpm;
        }
        pick_plays(l, &a, &q, o->id, 0);
    }
    t[T_LISTS] += lists * 100;
    for (uint32_t s = 0; s < l->n; s++) if (l->song[s].used) { int real = 0; for (int k = 0; k <= n; k++) real |= w->tr[song[k]].tune == w->tr[s].tune; t[T_FALSE] += !real; }
}
#endif
