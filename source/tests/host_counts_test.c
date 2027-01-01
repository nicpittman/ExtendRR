/* host_counts_test.c -- how much is in a folder of playlists (src/mods/browse/browser_counts.c), against a slow count that asks
 * for every song on its own; trees that are none; and the words.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   HOST_TESTS=counts sh tools/test_host.sh
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/mods/browse/browser_counts.c"

static int checks, fails;
#define CHECK(ok, ...) do { int ok_ = !!(ok); checks++; fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); } while (0)
static unsigned g_x = 5;
static uint32_t rnd(uint32_t n) { g_x = g_x * 1103515245u + 12345u; return (g_x >> 12) % n; }
static long now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }

static struct lib *lib(uint32_t songs, uint32_t np, uint32_t entries)
{
    struct lib *l = calloc(1, sizeof *l);
    l->n = songs; l->np = np; l->pl = calloc(np + 1, sizeof *l->pl); l->pl_trk = calloc(entries + 1, 4);
    return l;
}
static void drop(struct lib *l) { free(l->pl); free(l->pl_trk); free(l); }
static int is_below(const struct lib *l, uint32_t i, uint32_t f)      /* list i is somewhere in folder f */
{
    for (uint32_t hop = 0; hop <= l->np; hop++) {
        uint32_t up = NONE;
        for (uint32_t k = 0; k < l->np; k++) if (l->pl[k].folder && l->pl[k].id == l->pl[i].parent) { up = k; break; }
        if (up == NONE) return 0;
        if (up == f) return 1;
        i = up;
    }
    return 0;
}
static void slow(const struct lib *l, uint32_t f, uint32_t *lists, uint32_t *songs)      /* f = NONE: all playlists */
{
    *lists = *songs = 0; char *in = calloc(l->np + 1, 1);
    for (uint32_t i = 0; i < l->np; i++) *lists += (uint32_t)(in[i] = !l->pl[i].folder && (f == NONE || is_below(l, i, f)));
    for (uint32_t s = 0; s < l->n; s++) { int has = 0; for (uint32_t i = 0; i < l->np && !has; i++) for (uint32_t k = 0; in[i] && k < l->pl[i].cnt && !has; k++) has = l->pl_trk[l->pl[i].first + k] == s; *songs += (uint32_t)has; }
    free(in);
}
static int right(const struct lib *l)
{
    uint32_t a, b; slow(l, NONE, &a, &b);
    if (l->lists != a || l->listed != b) return 0;
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].folder) { slow(l, i, &a, &b); if (!l->pl[i].counted || l->pl[i].lists != a || l->pl[i].songs != b) return 0; }
    return 1;
}
static const char *says(int type, uint32_t key, uint32_t lists, uint32_t cnt, int small)
{
    static char t[48]; struct item it = { .type = (uint8_t)type, .key = key, .cnt = cnt }; it.lists = lists;
    brw_count_words(&it, small, t, sizeof t); return t;
}
int main(void)
{
    /* folder 1 (playlists 2, 3; folder 4 (playlist 5; folder 6, empty)); playlist 7 beside it */
    static const struct pls P[] = { { .id = 1, .folder = 1 }, { .id = 7, .first = 0, .cnt = 3 }, { .id = 4, .parent = 1, .folder = 1 }, { .id = 2, .parent = 1, .first = 3, .cnt = 2 }, { .id = 3, .parent = 1, .first = 5, .cnt = 0 }, { .id = 6, .parent = 4, .folder = 1 }, { .id = 5, .parent = 4, .first = 5, .cnt = 3 } };
    static const uint32_t E[] = { 9, 8, 7,  0, 1,  1, 2, 2 };
    struct lib *l = lib(10, 7, 8); memcpy(l->pl, P, sizeof P); memcpy(l->pl_trk, E, sizeof E); brw_counts(l);
    CHECK(l->pl[0].lists == 3 && l->pl[0].songs == 3 && l->pl[2].lists == 1 && l->pl[2].songs == 2 && l->pl[5].counted && !l->pl[5].lists && !l->pl[5].songs, "N1 everything below a folder; a song in two of its playlists, or twice in one, counts once");
    CHECK(l->lists == 4 && l->listed == 6 && right(l), "N2 all playlists together"); drop(l);

    int ok = 1; for (int k = 0; k < 400; k++) {      /* any tree: every folder lies in one that comes before it, the lists stand in any order */
        const uint32_t np = 1 + rnd(40), n = 1 + rnd(60); uint32_t at = 0; l = lib(n, np, 40 * 12);
        for (uint32_t i = 0; i < np; i++) { struct pls *p = &l->pl[i]; p->id = i + 1; p->folder = (uint8_t)(rnd(3) == 0); uint32_t up = i ? rnd(i + 1) : 0; p->parent = up && l->pl[up - 1].folder ? up : rnd(20) ? 0 : 999; if (!p->folder) { p->first = at; p->cnt = rnd(12); for (uint32_t q = 0; q < p->cnt; q++) l->pl_trk[at++] = rnd(n); } }
        for (uint32_t i = np; i-- > 1; ) { const uint32_t j = rnd(i + 1); struct pls t = l->pl[i]; l->pl[i] = l->pl[j]; l->pl[j] = t; }
        brw_counts(l); ok &= right(l); drop(l);
    }
    CHECK(ok, "N3 400 trees: as the slow way counts them");

    l = lib(4, 5, 4); l->pl[0] = (struct pls){ .id = 1, .parent = 2, .folder = 1 }; l->pl[1] = (struct pls){ .id = 2, .parent = 1, .folder = 1 }; l->pl[2] = (struct pls){ .id = 3, .parent = 3, .folder = 1 }; l->pl[3] = (struct pls){ .id = 4, .folder = 1 }; l->pl[4] = (struct pls){ .id = 5, .parent = 4, .cnt = 4 };
    brw_counts(l); CHECK(!l->pl[2].counted && l->pl[3].counted && l->pl[3].lists == 1 && l->pl[3].songs == 1 && l->lists == 1, "N4 folders that are in themselves: it ends, and the others are right");
    for (uint32_t i = 0; i < 5; i++) { l->pl[i].id = 4; l->pl[i].parent = i ? 4 : 0; l->pl[i].folder = i < 4; } brw_counts(l); CHECK(l->lists == 1, "N5 one number for all of them: it ends, too"); drop(l);

    const uint32_t deep = 9999; l = lib(1000, deep + 1, 2000000);
    for (uint32_t i = 0; i < deep; i++) l->pl[i] = (struct pls){ .id = i + 1, .parent = i, .folder = 1 };
    l->pl[deep] = (struct pls){ .id = deep + 1, .parent = deep, .cnt = 2000000 }; for (uint32_t i = 0; i < 2000000; i++) l->pl_trk[i] = i % 1000;
    long t = now_us(); brw_counts(l); t = now_us() - t;
    CHECK(l->pl[0].counted && l->pl[0].lists == 1 && l->pl[0].songs == 1000 && !l->pl[deep - 1].counted && !strcmp(says(I_FOLDER, 1, 0, NO_CNT, 0), ""), "N6 the worst that is let in, 10,000 folders in each other over 2,000,000 songs: there is an end to the work, and a folder that was not counted says nothing (%ld us here)", t); drop(l);

    l = lib(20000, 226, 226 * 60); uint32_t at = 0; for (uint32_t i = 0; i < 226; i++) { l->pl[i] = (struct pls){ .id = i + 1, .parent = i < 26 ? i / 3 : 1 + i % 26, .folder = i < 26, .first = at, .cnt = i < 26 ? 0 : 60 }; for (uint32_t q = 0; q < l->pl[i].cnt; q++) l->pl_trk[at++] = rnd(20000); }
    t = now_us(); brw_counts(l); t = now_us() - t; CHECK(right(l), "N7 a stick like a DJ's, 226 lists with 12,000 songs on them (%ld us here)", t); drop(l);
    l = lib(3, 0, 0); brw_counts(l); CHECK(!l->lists && !l->listed, "N8 a stick without playlists"); drop(l);

    CHECK(!strcmp(says(I_FOLDER, 1, 12, 1840, 0), "12 playlists | 1,840 songs"), "W1 a folder: %s", says(I_FOLDER, 1, 12, 1840, 0));
    CHECK(!strcmp(says(I_FOLDER, 1, 1, 1, 0), "1 playlist | 1 song") && !strcmp(says(I_FOLDER, 1, 3, 0, 0), "3 playlists | 0 songs") && !strcmp(says(I_FOLDER, 1, 0, 0, 0), "empty"), "W2 one of each, playlists without a song, and nothing");
    CHECK(!strcmp(says(I_SRC, 3, 226, 3120, 0), "226 playlists | 3,120 songs") && !strcmp(says(I_SRC, 3, 0, 999, 0), "999 songs"), "W3 a stick, with playlists and without");
    CHECK(!strcmp(says(I_CAT, C_PLAYLIST, 226, NO_CNT, 0), "226 playlists") && !strcmp(says(I_CAT, C_PLAYLIST, 226, 1840, 1), "226") && !strcmp(says(I_CAT, C_TRACK, 0, 1200, 0), "1,200 songs") && !strcmp(says(I_CAT, C_ARTIST, 0, 1200, 0), "1200"), "W4 PLAYLISTS, also beside INFO; TRACK; and the other categories as ever");
    CHECK(!strcmp(says(I_PLAYLIST, 1, 0, 38, 0), "38 songs") && !strcmp(says(I_PLAYLIST, 1, 0, 38, 1), "38") && !strcmp(says(I_FOLDER, 1, 12, 1840, 1), "1840") && !strcmp(says(I_FAV, 1, 0, NO_CNT, 0), ""), "W5 a playlist; and beside INFO only the number");
    CHECK(!strcmp(says(I_FOLDER, 1, 4294967294u, 4294967294u, 0), "4,294,967,294 playlists | 4,294,967,294 songs") || strlen(says(I_FOLDER, 1, 4294967294u, 4294967294u, 0)) < 48, "W6 the largest numbers: they stay in their place");
    CHECK(!strcmp(says(I_UP, 1, 0, 0, 0), "0 songs") && !strcmp(says(I_HOME, 1, 0, 1, 0), "1 song") && !strcmp(says(I_HOME, 1, 0, NO_CNT, 0), ""), "W8 TAG LIST, UP NEXT and the other rows of the opening page");
    CHECK(!strcmp(says(I_FOLDER, 1, 10000, 1000000, 0), "10,000 playlists | 1,000,000 songs"), "W7 a million");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return !!fails;
}
