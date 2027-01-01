/* host_best_test.c -- ExtendRR: host test of src/mods/browse/best.c: what a playlist says about its songs, and which
 * songs go best with one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * best.c is included for its table: another number there needs none here. What is right is worked out a second way, song
 * by song from the playlists themselves. All songs are made up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/mods/browse/best.c"

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static uint32_t g_rnd = 7;
static uint32_t rnd(uint32_t n) { g_rnd ^= g_rnd << 13; g_rnd ^= g_rnd >> 17; g_rnd ^= g_rnd << 5; return g_rnd % n; }
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

/* ------------------------------------ a stick ------------------------------- */
static pick_lib L;
static void stick(uint32_t songs) { pick_begin(&L, songs, 400, 60000); }
static uint32_t song(const char *artist, const char *genre, uint32_t bpm, int key)       /* returns its place; its number is 1000 more */
{
    char t[24], p[60]; snprintf(t, sizeof t, "Tune %u", (unsigned)L.n); snprintf(p, sizeof p, "/Contents/%u/a.mp3", (unsigned)L.n);
    if (!artist) artist = t;
    pick_add(&L, 1000 + L.n, p, t, artist, genre, bpm, key, 0, 0);
    return L.n - 1;
}
static void rest(uint32_t n) { while (L.n < n) song(NULL, L.n % 2 ? "House" : "Trance", 9900, 3); }      /* the others on the stick: they never fit */
static void list(const uint32_t *e, uint32_t n, int by_hand) { pick_add_list(&L, L.lists + 1, e, n, by_hand); }

/* ---------------------------------- playlists ------------------------------- */
/* n songs, tempo from .. to (mixed: in any order), every so many of another genre or without one */
struct bag { uint32_t n, from, to; int mixed, every; const char *other; int by_hand; };
static int kind(struct bag b)
{
    uint32_t e[400];
    stick(1000);
    for (uint32_t i = 0; i < b.n; i++) e[i] = song(NULL, b.every && i % (uint32_t)b.every == 0 ? b.other : i % 2 ? "Techno (Peak Time)" : "techno", b.from + (b.to - b.from) * i / (b.n > 1 ? b.n - 1 : 1), 14);
    for (uint32_t i = b.n; b.mixed && i > 1; i--) { uint32_t k = rnd(i), x = e[k]; e[k] = e[i - 1]; e[i - 1] = x; }
    if (b.n < 300) rest(700);
    list(e, b.n, b.by_hand); pick_end(&L);
    int k = L.list[0].kind; pick_free(&L);
    return k;
}
static void kinds(void)
{
    int n = 0;
    for (int i = 0; i < 100; i++) n += kind((struct bag){ 20, 12600, 13000, 1, 0, NULL, 1 }) == LIST_VIBE;
    CHECK(n > 95, "K1 20 techno songs from 126 to 130 in any order: one kind (%d of 100 times)", n);
    CHECK(kind((struct bag){ 20, 12600, 13000, 1, 0, NULL, 0 }) == LIST_VIBE, "K1 and also when they stand by title");
    CHECK(kind((struct bag){ 24, 11800, 13200, 0, 0, NULL, 1 }) == LIST_SET, "K2 a set that climbs from 118 to 132: a set");
    CHECK(kind((struct bag){ 24, 11800, 13200, 1, 0, NULL, 1 }) == LIST_SET, "K2 the same songs in any order: still too far apart, a set");
    CHECK(kind((struct bag){ 24, 11800, 13200, 0, 0, NULL, 0 }) == LIST_NOTHING, "K2 far apart and by title: nothing");
    CHECK(kind((struct bag){ 24, 12600, 13000, 0, 0, NULL, 1 }) == LIST_SET, "K3 from 126 to 130, but climbing all the way: a set");
    CHECK(kind((struct bag){ 24, 12800, 12800, 0, 2, "House", 1 }) == LIST_SET && kind((struct bag){ 24, 12800, 12800, 0, 3, "Drum & Bass", 1 }) == LIST_SET, "K4 one tempo, but a half or a third of another genre: a set");
    CHECK(kind((struct bag){ 24, 12800, 12800, 0, 6, "House", 1 }) == LIST_VIBE, "K4 one in six of another genre: one kind");
    CHECK(kind((struct bag){ 24, 12800, 12800, 0, 1, "", 1 }) == LIST_SET && kind((struct bag){ 24, 12800, 12800, 0, 2, "", 1 }) == LIST_SET, "K5 no genres, or on every other song: not known, so a set");
    CHECK(kind((struct bag){ 24, 0, 0, 0, 0, NULL, 1 }) == LIST_SET, "K5 no BPM: not known, so a set");
    CHECK(kind((struct bag){ 5, 12800, 12800, 0, 0, NULL, 1 }) == LIST_SET && kind((struct bag){ 1, 12800, 12800, 0, 0, NULL, 1 }) == LIST_SET, "K6 five songs or one: too few to tell");
    CHECK(kind((struct bag){ W.large, 12800, 12800, 0, 0, NULL, 1 }) == LIST_VIBE && kind((struct bag){ W.large + 1u, 12800, 12800, 0, 0, NULL, 1 }) == LIST_NOTHING, "K7 %d songs are a list, one more is a collection", W.large);
    uint32_t e[40];
    stick(50); for (int i = 0; i < 40; i++) e[i] = song(NULL, "Techno", 12800, 14); list(e, 40, 1); pick_end(&L); CHECK(L.list[0].kind == LIST_NOTHING, "K7 a list of the whole stick says nothing"); pick_free(&L);
    stick(100); for (int i = 0; i < 40; i++) e[i] = song(NULL, "Drum & Bass", i % 3 ? 17400 + rnd(200) : 8700 + rnd(100), 14); rest(100); list(e, 40, 1); pick_end(&L);
    CHECK(L.list[0].kind == LIST_VIBE, "K8 drum & bass written as 174 and as 87: one tempo"); pick_free(&L);
    stick(100); for (int i = 0; i < 20; i++) e[i] = song(NULL, i < 12 ? "" : "Techno", 12800, 14); rest(100); list(e, 20, 1); pick_end(&L);
    CHECK(L.list[0].kind == LIST_SET && L.genres, "K9 the genre that songs take from their lists does not make the list one of a kind"); pick_free(&L);
}

/* ------------------------------------ songs --------------------------------- */
#define CAP 200
static mix_fit F[CAP]; static int N; static best_song A;
static const mix_ask ASK = { .key = 14, .bpm = 12800, .reach = 600 };        /* 8A */
static void rank_for(uint32_t s) { A = (best_song){ .id = 1000 + s }; N = best_rank(&L, &A, &ASK, F, CAP); }
static int at(uint32_t s) { for (int i = 0; i < N; i++) if (F[i].at == s) return i; return -1; }
static int why(uint32_t s) { return at(s) < 0 ? -1 : F[at(s)].same; }
static int above(uint32_t a, uint32_t b) { return at(a) >= 0 && at(b) >= 0 && at(a) < at(b); }
static void songs(void)
{
    uint32_t v[20], c[24], m[12], x, y, z, k, u, w;
    /* v: one vibe, techno at 128. c: a set through everything, song 10 of it is v[0]. m: a mixed bag */
    stick(1000);
    for (int i = 0; i < 20; i++) v[i] = song(i == 5 || i == 0 ? "Ilse Morrow" : NULL, "Techno", 12800, 14);
    for (int i = 0; i < 24; i++) c[i] = i == 10 ? v[0] : song(NULL, i % 3 ? "House" : "Breaks", i == 9 ? 12900 : i == 13 ? 11000 : 12800, i == 12 ? 0 : 14);
    x = song(NULL, "techno", 12800, 14); y = song("Ilse Morrow", "House", 12800, 14); z = song(NULL, "House", 12800, 14); k = song(NULL, "Techno", 12800, -1); u = song(NULL, "", 12800, 14); w = song(NULL, "Techno", 6400, 14);
    m[0] = v[2]; m[1] = v[0]; m[2] = v[3]; for (int i = 3; i < 12; i++) m[i] = song(NULL, "Breaks", 9000 + (uint32_t)i * 900, 3);
    rest(900);
    list(v, 20, 1); list(c, 24, 1); list(m, 12, 1); pick_end(&L);
    CHECK(L.list[0].kind == LIST_VIBE && L.list[1].kind == LIST_SET && L.list[2].kind == LIST_SET, "B1 the three lists are taken for what they are");
    rank_for(v[0]);
    CHECK(at(v[0]) < 0 && N > 30, "B2 %d songs, not the one that plays", N);
    CHECK(at(c[11]) >= 0 && why(c[11]) == BEST_SET && why(c[9]) == BEST_SET && why(v[7]) == BEST_LIST && above(c[11], v[7]), "B3 the next one in the set comes first and says so");
    CHECK(at(c[12]) < 0 && at(c[13]) < 0, "B3 a neighbour with a key that clashes, and one out of the slider's reach, stay out");
    CHECK(why(c[8]) == BEST_SET && why(c[7]) == BEST_SET && above(c[11], c[8]) && above(c[8], c[7]), "B4 the nearer in the set, the higher");
    CHECK(why(c[6]) == BEST_NOTHING && why(c[14]) == BEST_NOTHING && why(c[20]) == BEST_NOTHING && above(x, c[14]), "B4 four places off and more: a set says nothing, the same genre is better");
    CHECK(above(v[7], x) && why(x) == BEST_GENRE && above(x, z) && why(z) == BEST_NOTHING, "B5 same playlist before same genre before neither");
    CHECK(why(y) == BEST_ARTIST && above(y, x) && above(v[7], y), "B5 same artist in between");
    CHECK(why(v[5]) == BEST_LIST && F[at(v[5])].cost == F[at(v[7])].cost, "B6 playlist, artist and genre at once: the best reason, not the sum");
    CHECK(why(v[2]) == BEST_SET && F[at(v[2])].cost == F[at(c[11])].cost && F[at(v[2])].cost == 0, "B6 in the same playlist and next to it in a set: the set");
    CHECK(above(v[7], k) && above(x, k) && F[at(k)].cost < 100, "B7 without a key: lower, but not last");
    CHECK(at(u) >= 0 && F[at(u)].cost == F[at(z)].cost, "B7 without a genre: like one of another genre");
    CHECK(F[at(w)].beat == MIX_HALF && why(w) == BEST_GENRE, "B7 half the tempo fits");
    CHECK(!strcmp(A.genre, "TECHNO"), "B8 its genre: %s", A.genre);
    L.song[v[7]].used = 3; rank_for(v[0]); CHECK(at(v[7]) == N - 1 && why(v[7]) == BEST_LIST, "B9 played tonight: after all others"); L.song[v[7]].used = 0;
    rank_for(c[0]); CHECK(why(c[1]) == BEST_SET && why(c[3]) == BEST_SET && why(c[4]) == BEST_NOTHING, "B10 the first of a set has neighbours on one side");
    rank_for(c[23]); CHECK(why(c[22]) == BEST_SET && why(c[20]) == BEST_SET && why(c[19]) != BEST_SET, "B10 so has the last");
    /* from the other stick, or from a folder */
    A = (best_song){ .what = L.song[v[0]].what }; N = best_rank(&L, &A, &ASK, F, CAP); CHECK(why(c[11]) == BEST_SET && at(v[0]) < 0, "B11 it plays from the other stick, but is here too: as if it played from here");
    A = (best_song){ .what = 12345, .genre = "TECHNO" }; N = best_rank(&L, &A, &ASK, F, CAP); CHECK(why(v[0]) == BEST_GENRE && why(z) == BEST_NOTHING && at(v[0]) < at(z), "B11 it is not here: by its genre");
    A = (best_song){ 0 }; N = best_rank(&L, &A, &ASK, F, CAP); CHECK(N > 30 && why(v[0]) == BEST_NOTHING && !A.genre[0], "B11 nothing known but key and BPM: by these");
    mix_fit few[5]; A = (best_song){ .id = 1000 + v[0] }; int n = best_rank(&L, &A, &ASK, few, 5); rank_for(v[0]); CHECK(n == 5 && !memcmp(few, F, sizeof few), "B12 only five wanted: the same five");
    pick_free(&L);
    /* the same song in two files, twice in one set; an empty stick */
    stick(300); for (int i = 0; i < 20; i++) c[i] = i == 12 ? c[4] : song(NULL, "House", 11800 + (uint32_t)i * 80, 14);
    pick_add(&L, 5000, "/other/copy.mp3", "Tune 4", "Tune 4", "House", 12800, 14, 0, 0); uint32_t copy = L.n - 1; rest(290); list(c, 20, 1); pick_end(&L);
    rank_for(c[4]); CHECK(at(copy) < 0, "B13 another copy of the song that plays is not a match for it");
    CHECK(why(c[13]) == BEST_SET && why(c[11]) == BEST_SET && why(c[7]) == BEST_SET && why(c[8]) != BEST_SET && at(c[12]) < 0, "B13 a song that stands in a set twice has neighbours in both places");
    pick_free(&L);
    stick(10); pick_end(&L); A = (best_song){ .id = 7, .what = 8, .genre = "HOUSE" }; CHECK(best_rank(&L, &A, &ASK, F, CAP) == 0, "B14 an empty stick"); pick_free(&L);
}

/* ------------------------------- a second way ------------------------------- */
/* the best that songs a and b have in common, from the lists themselves */
static uint32_t common(uint32_t a, uint32_t b, uint32_t *why_)
{
    uint32_t best = 0; *why_ = BEST_NOTHING;
#define BETTER(p, y) do { uint32_t p_ = (p); if (p_ > best || (p_ == best && (uint32_t)(y) > *why_)) { best = p_; *why_ = (y); } } while (0)
    if (L.song[a].genre && L.song[a].genre < 255 && L.song[a].genre == L.song[b].genre) BETTER(W.genre, BEST_GENRE);
    if (L.song[a].artist && L.song[a].artist == L.song[b].artist) BETTER(W.artist, BEST_ARTIST);
    for (uint32_t i = 0; i < L.lists; i++) {
        const pick_list *p = &L.list[i];
        for (uint32_t x = 0; x < p->n; x++) for (uint32_t y = 0; y < p->n; y++) {
            if (L.entry[p->first + x] != a || L.entry[p->first + y] != b) continue;
            const uint32_t d = x > y ? x - y : y - x;
            if (p->kind == LIST_VIBE) BETTER(p->n <= W.small ? W.list : W.list - (uint32_t)(W.list - W.genre) * (p->n - W.small) / (W.large - W.small), BEST_LIST);
            if (p->kind == LIST_SET && d && d <= 3) BETTER(W.set[d - 1], BEST_SET);
        }
    }
    return best;
}
static int by_cost(const void *a, const void *b) { const mix_fit *x = a, *y = b; return x->cost != y->cost ? x->cost < y->cost ? -1 : 1 : x->at < y->at ? -1 : 1; }
static void second_way(void)
{
    static const char *const G[] = { "Techno", "House", "Trance", "Drum & Bass", "", "techno (raw)", "Deep House" };
    int bad = 0, rows = 0, kinds_[3] = { 0 }, whys[5] = { 0 };
    for (int run = 0; run < 300; run++) {
        const uint32_t n = 20 + rnd(300), lists_ = rnd(12); static mix_fit all[400]; uint32_t e[200]; char ar[12]; uint8_t g[400];
        stick(n);
        for (uint32_t i = 0; i < n; i++) { snprintf(ar, sizeof ar, "A%u", (unsigned)rnd(60)); g[i] = (uint8_t)rnd(run % 3 ? 7 : 2); song(ar, G[g[i]], rnd(20) ? 12000 + rnd(1500) : rnd(2) ? 0 : 6400, (int)rnd(25) - 1); }
        for (uint32_t i = 0; i < lists_; i++) {
            uint32_t m = 1 + rnd(rnd(3) ? 30 : 160), k = 0; const uint32_t mid = 12000 + rnd(1500), of = rnd(2);
            for (uint32_t t = 0; t < 4000 && k < m; t++) { uint32_t s = rnd(n); if (i % 2 || (g[s] % 5 == of && L.song[s].bpm > mid - 250 && L.song[s].bpm < mid + 250)) e[k++] = s; }      /* the first: of one kind */
            list(e, k, rnd(4) != 0);
        }
        pick_end(&L);
        for (uint32_t i = 0; i < L.lists; i++) kinds_[L.list[i].kind]++;
        for (uint32_t i = 0; i < n; i++) L.song[i].used = rnd(10) ? 0 : 1 + rnd(9);
        for (int q = 0; q < 4; q++) {
            const uint32_t me = rnd(n); int k = 0; const mix_ask ask = { .key = (int)rnd(25) - 1, .bpm = rnd(8) ? 12000 + rnd(1500) : 0, .reach = 600 + (int)rnd(2) * 1000 };
            for (uint32_t s = 0; s < n; s++) {
                uint32_t y; mix_fit f; if (s == me || L.song[s].what == L.song[me].what || !mix_judge(&ask, L.song[s].key, L.song[s].bpm, &f)) continue;
                f.cost += W.set[0] - common(me, s, &y) + (L.song[s].used ? W.played : 0); if (f.rel == MIX_NOKEY) f.cost = f.cost - MIX_WEIGHTS.key[MIX_NOKEY] + W.nokey;
                f.at = s; f.same = (uint8_t)y; all[k++] = f; whys[y]++;
            }
            qsort(all, (size_t)k, sizeof *all, by_cost);
            A = (best_song){ .id = 1000 + me }; N = best_rank(&L, &A, &ask, F, CAP);
            if (N != (k < CAP ? k : CAP)) { bad++; continue; }
            for (int i = 0; i < N; i++) { rows++; bad += F[i].at != all[i].at || F[i].cost != all[i].cost || F[i].same != all[i].same || F[i].tempo != all[i].tempo; }
        }
        pick_free(&L);
    }
    CHECK(!bad && kinds_[LIST_VIBE] > 30 && kinds_[LIST_SET] > 100 && kinds_[LIST_NOTHING] > 100 && whys[BEST_LIST] > 100 && whys[BEST_SET] > 100,
          "X1 300 sticks, 1200 songs, %d rows: order, points and reason as worked out song by song (%d wrong; lists: %d of one kind, %d sets, %d neither)", rows, bad, kinds_[LIST_VIBE], kinds_[LIST_SET], kinds_[LIST_NOTHING]);
}
static void large(void)
{
    static const uint32_t SIZE[] = { 7400, 20000 };
    for (int z = 0; z < 2; z++) {
        const uint32_t n = SIZE[z]; uint32_t e[200]; char ar[12]; double t = ms(), end, best = 1e9;
        stick(n); for (uint32_t i = 0; i < n; i++) { snprintf(ar, sizeof ar, "A%u", (unsigned)rnd(n / 5)); song(ar, i % 3 ? "Techno" : "House", 12000 + rnd(1500), (int)rnd(24)); }
        for (int i = 0; i < 300; i++) { uint32_t k = 5 + rnd(140); for (uint32_t j = 0; j < k; j++) e[j] = i % 2 ? rnd(n) : (uint32_t)(i * 20 + (int)j) % n; list(e, k, 1); }
        t = ms() - t; end = ms(); pick_end(&L); end = ms() - end;
        for (int i = 0; i < 20; i++) { double q = ms(); rank_for(rnd(n)); q = ms() - q; if (q < best) best = q; }
        CHECK(N == CAP, "T1 %u songs, 300 playlists: filled in %.1f ms, kinds and genres in %.2f ms, one list of matches in %.2f ms (on this machine)", (unsigned)n, t, end, best);
        pick_free(&L);
    }
}
int main(void)
{
    kinds(); songs(); second_way(); large();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
