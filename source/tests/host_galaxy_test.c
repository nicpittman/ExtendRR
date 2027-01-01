/* host_galaxy_test.c -- ExtendRR: host test of GALAXY's core (src/mods/galaxy/gal_*.c): the map stays the same, nothing is dropped, the names
 * are true, the first song is really the best one, no name lies over another, and what 5,000 songs cost.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All songs are made up (galaxy_made_up.h). What is right is worked out a second way wherever that can be done.
 */
#include <time.h>
#include "galaxy_made_up.h"
#include "../src/mods/galaxy/gal_draw.h"

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static const char *const BY[] = { "HARMONIC", "SOUND", "SETS", "GENRE", "FOLDERS" };
static uint32_t sum(const gal *g)                /* of all that the land is */
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < g->n; i++) h = ((h ^ (uint16_t)g->song[i].x) * 16777619u ^ (uint16_t)g->song[i].y) * 16777619u ^ g->song[i].isle;
    for (int k = 0; k < g->isles; k++) for (const char *t = g->isle[k].name; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u;
    return h;
}
static mix_ask of(const gal *g, uint32_t i) { return (mix_ask){ g->song[i].key, g->song[i].bpm, 600, 0, 0 }; }
static void play(gal *g, uint32_t i) { const mix_ask a = of(g, i); gal_centre(g, 0, g->song[i].id, 0, "", &a); }

/* ------------------------------------ land ---------------------------------- */
static void land(uint32_t n)
{
    gal g, h; int ok = made_up(&g, n, 1, 7) && made_up(&h, n, 1, 7);
    CHECK(ok && g.n == n, "L1 %u songs: there are %u", n, g.n);
    for (int by = 0; by < GAL_BYS; by++) for (int axes = 0; axes < (by == GAL_SOUND ? 2 : 1); axes++) {
        uint32_t in = 0, out = 0, un = 0, count[GAL_ISLES + 1] = { 0 }, wrong = 0, empty = 0, same = 0, over = 0;
        gal_map(&g, by, axes); gal_map(&h, by, axes);
        const uint32_t s = sum(&g);
        CHECK(s == sum(&h), "L2 %u songs, %s%s: made twice, the same land", n, BY[by], axes ? " on its axes" : "");
        if (n > 2) { play(&g, n / 2); gal_map(&g, (by + 1) % GAL_BYS, 0); gal_map(&g, by, axes); play(&g, n / 3); }
        CHECK(s == sum(&g), "L3 .. and it is there again after another grouping and another song");
        for (uint32_t i = 0; i < n; i++) {
            const gal_song *q = &g.song[i]; in += q->x >= 0 && q->x <= GAL_W && q->y >= 0 && q->y <= GAL_H; if (q->isle < g.isles) count[q->isle]++; else out++;
            const int none = by == GAL_HARMONIC ? q->key < 0 : by == GAL_GENRE ? !q->genre : by == GAL_SOUND ? q->sound == SND_HAS_NONE : 0;
            if (none) { un++; if (g.isle[q->isle].kind != GI_UNKNOWN) wrong++; } else if (by != GAL_SETS && by != GAL_FOLDERS && g.isle[q->isle].kind == GI_UNKNOWN) wrong++;
        }
        for (int k = 0; k < g.isles; k++) {
            empty += !g.isle[k].name[0] || !g.isle[k].n; wrong += count[k] != g.isle[k].n;
            for (int j = 0; j < k; j++) {
                same += !strcmp(g.isle[j].name, g.isle[k].name);
                const double x = (g.isle[j].x - g.isle[k].x) / 1.18, y = (g.isle[j].y - g.isle[k].y) * 1.18, r = g.isle[j].r + g.isle[k].r; over += by != GAL_HARMONIC && x * x + y * y < r * r;
            }
        }
        CHECK(in == n && !out, "L4 all of them are on the map and on an island (%u, %d islands)", in, g.isles);
        CHECK(!wrong && !empty, "L5 no island is empty or without a name; the %u that are not known stand on an island that says so", un);
        CHECK(!same && !over, "L6 no two islands have one name (%u) or lie over each other (%u)", same, over);
        CHECK(!n || (g.isles >= 1 && g.isles <= 20), "L7 not too many to read: %d", g.isles);
    }
    gal_free(&g); gal_free(&h);
}
static void names_are_true(void)
{
    gal g; made_up(&g, 900, 1, 7); gal_map(&g, GAL_SOUND, 0); int bad = 0, sharing = 0;
    for (int k = 0; k < g.isles; k++) {
        const gal_isle *o = &g.isle[k]; uint32_t bpm = 0, n = 0, m = 0, a = 0, b = 0, most = 0, of_[256] = { 0 }; char low[40] = "";
        if (o->kind == GI_UNKNOWN) continue;
        for (uint32_t i = 0; i < g.n; i++) if (g.song[i].isle == k) { n++; a += g.song[i].rank[0]; b += g.song[i].rank[1]; if (g.song[i].bpm) { bpm += g.song[i].bpm; m++; } if (++of_[g.song[i].genre] > of_[most]) most = g.song[i].genre; }
        a /= n; b /= n;
        if (m && atoi(o->name) != (int)(bpm / m + 50) / 100) bad++;
        if (!!strstr(o->name, "dark") != (a < 98) || !!strstr(o->name, "bright") != (a > 157) || !!strstr(o->name, "calm") != (b < 98) || !!strstr(o->name, "driving") != (b > 157)) bad++;
        if (most && most <= (uint32_t)g.lib.genres) for (int j = 0; g.lib.genre[most - 1][j]; j++) { low[j] = (char)(g.lib.genre[most - 1][j] | (g.lib.genre[most - 1][j] >= 'A' ? 32 : 0)); low[j + 1] = 0; }
        if (low[0]) { bad += !!strstr(o->name, low) != (of_[most] * 10 >= n * 6); sharing += !!strstr(o->name, low); }
        printf("     %-34s %u songs\n", o->name, n);
    }
    CHECK(!bad, "N1 SOUND: tempo, dark or bright, calm or driving and genre in a name hold for its songs (%d with a genre)", sharing);
    gal_map(&g, GAL_SETS, 0); bad = 0;
    for (uint32_t i = 0; i < g.n; i++) if (g.isle[g.song[i].isle].list) { const pick_list *p = &g.lib.list[g.isle[g.song[i].isle].list - 1]; uint32_t e = 0; while (e < p->n && g.lib.entry[p->first + e] != i) e++; bad += e == p->n || strcmp(g.isle[g.song[i].isle].name, gal_text(&g, g.list_name[g.isle[g.song[i].isle].list - 1])); }
    CHECK(!bad, "N2 SETS: every song on a playlist's island is in that playlist, and the island has its name");
    for (uint32_t i = 0; i < g.n; i++) if (!strncmp(g.isle[g.song[i].isle].name, "IN NO", 5)) for (uint32_t e = 0; e < g.lib.entries; e++) bad += g.lib.entry[e] == i;
    CHECK(!bad, "N3 .. and those IN NO PLAYLIST are in none");
    gal_map(&g, GAL_FOLDERS, 0); bad = 0; uint32_t smaller = 0, least = 0xffffffffu, most = 0;
    for (uint32_t i = 0; i < g.n; i++) {
        const gal_isle *o = &g.isle[g.song[i].isle]; const uint32_t kid = g.song[i].kid; const int rest = !strcmp(o->name, "SMALLER LISTS"); smaller += rest;
        bad += !kid ? strcmp(o->name, "IN NO PLAYLIST") != 0 : !rest && strcmp(o->name, gal_text(&g, g.kid[kid - 1].name)) != 0;
        if (kid && rest && g.kid[kid - 1].n > most) most = g.kid[kid - 1].n; if (kid && !rest && g.kid[kid - 1].n < least) least = g.kid[kid - 1].n;
    }
    CHECK(!bad && g.isles == 16 && smaller && most <= least, "N4 FOLDERS: a song stands with its own list; of %u lists the 14 largest have an island (%u songs or more), %u songs of the others share one", g.kids, least, smaller);
    gal_free(&g);
}

/* ----------------------------------- order ---------------------------------- */
static void order(uint32_t n)
{
    gal g; made_up(&g, n, 1, 7); int late = 0, missing = 0, mixed = 0, dumb = 0, lie = 0, wrong = 0, tie = 0; uint32_t tried = 0;
    for (int by = 0; by < GAL_BYS; by++) {
        gal_map(&g, by, 0);
        for (uint32_t me = 0; me < n; me += n / 25 + 1) {
            play(&g, me); tried++;
            uint32_t same = 0, best = 0xffffffffu, clash = 0; uint8_t *seen = calloc(n + 1, 1);
            for (uint32_t i = 0; i < n; i++) same += g.lib.song[i].what == g.lib.song[me].what;
            missing += g.orders != n - same;
            for (uint32_t k = 0; k < g.orders; k++) { const uint32_t i = g.order[k]; missing += seen[i]++ != 0 || i == me; if (k) late += g.song[g.order[k - 1]].cost > g.song[i].cost; if (g.song[i].cost >= GAL_OUT) clash = 1; else mixed += clash != 0; }
            for (uint32_t i = 0; i < n; i++) if (g.lib.song[i].what != g.lib.song[me].what) {              /* each pair on its own */
                uint32_t after = 0, listed = 0; mix_fit f; uint8_t why; const mix_ask a = of(&g, me); char t[96], key[8];
                for (uint32_t j = 0; j + 1 < g.hists; j++) after += g.hist[j] == me && g.hist[j + 1] == i;
                for (uint32_t l = 0; l < g.lib.lists; l++) { int x = 0, y = 0; for (uint32_t e = 0; e < g.lib.list[l].n; e++) { x |= g.lib.entry[g.lib.list[l].first + e] == me; y |= g.lib.entry[g.lib.list[l].first + e] == i; } listed |= (uint32_t)(x && y); }
                const gal_pair p = { by, &a, g.song[i].key, g.song[i].bpm, g.song[me].genre, g.song[i].genre, g.song[me].sound, g.song[i].sound, { g.song[me].rank[0], g.song[me].rank[1] }, { g.song[i].rank[0], g.song[i].rank[1] }, (uint8_t)after, (uint8_t)(g.lib.place[i] >> 8), (uint8_t)g.lib.place[i] };
                const uint32_t c = gal_follow(&p, &f, &why); wrong += c != g.song[i].cost; if (c < best) best = c;
                gal_why_text(&g, i, t, sizeof t); gal_key_text(g.song[i].key, key, sizeof key);
                dumb += strlen(t) < 6 || strncmp(t, key, strlen(key)); lie += (strstr(t, "played after") != NULL) != (why == WHY_AFTER && after); tie += strstr(t, "same playlist") && !listed;
            }
            wrong += g.orders && best != g.song[g.order[0]].cost;
            free(seen);
        }
    }
    CHECK(!missing, "O1 %u songs, %u times another one plays: every other song is in the order once", n, tried);
    CHECK(!late && !wrong, "O2 the first one is the best of all, judged pair by pair (%d out of order, %d wrong)", late, wrong);
    CHECK(!mixed, "O3 what does not mix comes after all that does");
    CHECK(!dumb && !lie && !tie, "O4 each has its reason, and it is true (%d empty, %d and %d not true)", dumb, lie, tie);
    gal_free(&g);
}
static void unknown_and_used(void)
{
    gal g; mix_fit f; uint8_t why; char t[96]; mix_ask a = { 14, 12600, 600, 0, 0 };
    gal_pair p = { .by = GAL_HARMONIC, .ask = &a, .key = 14, .bpm = 12600 };
    const uint32_t best = gal_follow(&p, &f, &why); p.key = -1; const uint32_t nokey = gal_follow(&p, &f, &why); p.key = 14; p.bpm = 0; const uint32_t nobpm = gal_follow(&p, &f, &why); p.key = 2; p.bpm = 12600; const uint32_t clash = gal_follow(&p, &f, &why); p.key = -1; p.bpm = 0; const uint32_t none = gal_follow(&p, &f, &why);
    CHECK(best < nokey && nokey < clash && best < nobpm && nobpm < clash && why == WHY_NOTHING && none > clash, "U1 fits %u, no key %u, no BPM %u, clash %u, nothing known %u", best, nokey, nobpm, clash, none);
    made_up(&g, 900, 1, 7); gal_map(&g, GAL_HARMONIC, 0); play(&g, 10); const uint32_t first = g.order[0];
    g.lib.song[first].used = 1; play(&g, 10); gal_why_text(&g, first, t, sizeof t);
    CHECK(g.order[0] != first && g.song[first].cost >= GAL_USED && strstr(t, "played tonight"), "U2 played tonight: it is last, and says so (%s)", t);
    gal_centre(&g, 0, 0, 0, "", NULL);
    int down = 1; for (uint32_t k = 1; k < g.orders; k++) down &= g.song[g.order[k - 1]].plays >= g.song[g.order[k]].plays;
    CHECK(g.orders == 900 && down && g.me < 0, "U3 nothing plays: all songs, the most played first");
    a = (mix_ask){ -1, 0, 600, 0, 0 }; gal_centre(&g, 0, 77777, 0, "", &a);
    CHECK(g.orders == 900 && g.me < 0, "U4 a song without key and BPM, from nowhere: all songs are there");
    gal_free(&g);
}
static void two_sticks(void)
{
    gal a, b; made_up(&a, 300, 1, 7); made_up(&b, 700, 1, 8); gal_map(&a, GAL_GENRE, 0); gal_map(&b, GAL_GENRE, 0);
    const uint32_t land_b = sum(&b); uint32_t s = 0;
    for (int also = 1; also; ) { also = a.song[++s].key < 0 || !a.song[s].bpm; for (uint32_t i = 0; i < b.n; i++) also |= b.lib.song[i].what == a.lib.song[s].what; }      /* one that is not on b */
    const mix_ask q = of(&a, s); char g5[PICK_NAME] = ""; if (a.song[s].genre && a.song[s].genre <= a.lib.genres) snprintf(g5, sizeof g5, "%s", a.lib.genre[a.song[s].genre - 1]);
    gal_centre(&b, 0, 0, a.lib.song[s].what, g5, &q);
    CHECK(b.me < 0 && b.orders == 700 && b.song[b.order[0]].mixes && sum(&b) == land_b, "S1 what plays is on the other stick: this map stays, its best song is lit (%u)", b.song[b.order[0]].cost);
    CHECK(!g5[0] || (b.genre && !strcmp(b.lib.genre[b.genre - 1], g5)), "S2 .. and its genre is known by its name (%s)", g5);
    gal_centre(&b, 0, 0, b.lib.song[9].what, "", &q);
    CHECK(b.me >= 0 && b.lib.song[b.me].what == b.lib.song[9].what, "S3 a copy of it on this stick: that is where you are");
    CHECK(a.song[3].id == b.song[3].id && a.lib.song[3].what != b.lib.song[3].what && gal_find(&a, 0, b.song[3].id) == 3, "S4 the same number on two sticks is two songs");
    gal_free(&a); gal_free(&b);
}

/* ------------------------------------ names --------------------------------- */
static void on_the_screen(void)
{
    static gal_name n[NAMES_MOST]; gal g; int over = 0, out = 0, most = 0, lost = 0, few = 999, moved = 0, close = 0; static const int Z[] = { 256, 448, 768, 1280 };
    made_up(&g, 900, 1, 7);
    for (int by = 0; by < GAL_BYS; by++) for (int names = 0; names < (by == GAL_SOUND ? 2 : 1); names++) {
        gal_map(&g, by, names);
        for (uint32_t me = 3; me < 900; me += 60) for (int z = 0; z < 4; z++) for (uint32_t nth = 0; nth < 40; nth += 13) {
            play(&g, me);
            gal_view v = { .g = &g, .sel = (int)g.order[nth], .nth = (int)nth + 1, .names = names, .next = { -1, -1, -1, -1 }, .cam = { GAL_W / 2, GAL_H / 2, Z[z] }, .deck = 0 };
            if (z) { v.cam.x = g.song[v.sel].x; v.cam.y = g.song[v.sel].y; gal_cam_hold(&v.cam); } const int m = gal_names(&v, n); int chosen = 0, written = 0;
            for (int k = 0; k < m; k++) {
                if (n[k].kind != NM_KEEP) { written++; out += n[k].x < 0 || n[k].y < 0 || n[k].x + n[k].w > GV_W || n[k].y + n[k].h > GV_H; }
                for (int j = 0; j < m && !names; j++) close += n[j].kind == NM_ISLE && (n[k].kind == NM_NEXT || n[k].kind == NM_MARK || n[k].kind == NM_SONG) && n[k].x < n[j].x + n[j].w + 22 && n[j].x < n[k].x + n[k].w + 22 && n[k].y < n[j].y + n[j].h + 5 && n[j].y < n[k].y + n[k].h + 5;
                chosen |= n[k].kind == NM_CHOSEN && n[k].i == v.sel;
                for (int j = 0; j < k; j++) over += (n[j].kind != NM_KEEP || n[k].kind != NM_KEEP) && !(n[j].kind == NM_ISLE && n[k].kind == NM_KEEP) &&      /* the chosen song's ring may lie on an island's name */ n[k].x < n[j].x + n[j].w && n[j].x < n[k].x + n[k].w && n[k].y < n[j].y + n[j].h && n[j].y < n[k].y + n[k].h;
            }
            const int x = gal_px(&v.cam, g.song[v.sel].x), y = gal_py(&v.cam, g.song[v.sel].y); lost += !chosen || x < 0 || x > GV_W || y < 0 || y > GV_H;
            if (written > most) most = written;
            if (!z) {                            /* the whole map, and the knob goes on: what is an island's name stays where it is */
                static gal_name next[NAMES_MOST]; v.sel = (int)g.order[nth + 1]; const int m2 = gal_names(&v, next); int a = 0, b = 0;
                for (;; a++, b++) { while (a < m && n[a].kind != NM_ISLE) a++; while (b < m2 && next[b].kind != NM_ISLE) b++; if (a == m || b == m2) { moved += (a == m) != (b == m2); break; } moved += n[a].x != next[b].x || n[a].y != next[b].y || n[a].i != next[b].i; }
            }
            if (names && !z && written < few) few = written;
        }
    }
    CHECK(!over && !out, "W1 no name lies over another or outside the map (%d, %d); up to %d at once", over, out, most);
    CHECK(!lost, "W2 the chosen song is always in the picture, with its name (%d times not)", lost);
    CHECK(!moved, "W4 the islands' names stand still while the knob turns (%d moved)", moved);
    CHECK(!close, "W5 no song's name reads as one line with an island's (%d do)", close);
    CHECK(few >= 40, "W3 names as the picture: never fewer than %d", few);
    gal_free(&g);
}
static void sound(void)
{
    uint8_t a[400 * 3], b[400 * 3], p[400], q[400]; uint16_t x[2], y[2];
    for (int i = 0; i < 400; i++) { a[3 * i] = 100; a[3 * i + 1] = 40; a[3 * i + 2] = 10; b[3 * i] = (uint8_t)(i % 100 < 50 ? 100 : 10); b[3 * i + 1] = 40; b[3 * i + 2] = 80; p[i] = (uint8_t)(1 << 5 | 25); q[i] = (uint8_t)(6 << 5 | (i % 100 < 50 ? 25 : 4)); }
    gal_sound_bands(a, 400, x); gal_sound_bands(b, 400, y); CHECK(x[0] < y[0] && x[1] > y[1] && x[1] == 1000 && y[1] == 500, "F1 three bands: more highs are brighter (%u, %u), breaks are calmer (%u, %u)", x[0], y[0], x[1], y[1]);
    gal_sound_level(p, 400, x); gal_sound_level(q, 400, y); CHECK(x[0] < y[0] && x[1] == 1000 && y[1] == 500, "F2 the small waveform: whiter is brighter (%u, %u), and the same breaks (%u, %u)", x[0], y[0], x[1], y[1]);
    memset(a, 0, sizeof a); memset(p, 0, sizeof p); gal_sound_bands(a, 400, x); gal_sound_level(p, 400, y); CHECK(!x[0] && !x[1] && !y[0] && !y[1], "F3 silence says nothing"); gal_sound_bands(a, 0, x); gal_sound_level(p, 0, y);
}

/* ------------------------------ the way to a song --------------------------- */
/* somebody sees a star and turns towards it, the way it mostly lies: every star in view is reached, no step goes against the turn, and turned back is the
 * way it came. And what is written: every name whole, as large as in the song list, none over another */
static void see_and_go(uint32_t n)
{
    static gal_name nm[NAMES_MOST]; gal g; made_up(&g, n, 1, 7); uint32_t lost = 0, against = 0, over = 0, out = 0, unnamed = 0, small = 0, jumps = 0, tried = 0; int worst = 0, levels = 0; double sum = 0; char say[GAL_LEVELS * 40] = "";
    for (int by = 0; by < GAL_BYS; by++) {
        gal_map(&g, by, GAL_STARS); uint32_t me = 0; while (me + 1 < n && (g.song[me].key < 0 || !g.song[me].bpm)) me++;
        play(&g, me); if (!gal_levels(&g)) lost++; levels = g.levels;
        for (int l = 0; l < g.levels; l++) {
            double at_level = 0; uint32_t ways = 0; int most = 0; mu_r = 5;
            for (int s = 0; s < 12; s++) {
                uint32_t from; int t = 0; do from = mu(n); while ((g.song[from].from > l || (int)from == g.me) && t++ < 100000);
                gal_cam c0 = { 0, 0, 0 }; gal_see(&c0, &g, l, (int)from); const int x = gal_px(&c0, g.song[from].x), y = gal_py(&c0, g.song[from].y); jumps += x < 100 && c0.x > 100000;
                gal_view v = { .g = &g, .level = l, .sel = (int)from, .nth = 1, .cam = c0, .deck = 0 };
                for (int k = 0; k < 4; k++) { const int to = gal_go(&g, l, (int)from, k), d = k < 2 ? g.song[to].x - g.song[from].x : g.song[to].y - g.song[from].y; v.next[k] = to == (int)from ? -1 : to; against += to != (int)from && (k & 1 ? d < 0 : d > 0); }
                const int m = gal_sky_names(&v, nm); int chosen = 0; (void)y;
                for (int k = 0; k < m; k++) if (nm[k].kind != NM_KEEP) {
                    chosen |= nm[k].kind == NM_CHOSEN && nm[k].i == (int)from; out += nm[k].x < 0 || nm[k].y < 0 || nm[k].x + nm[k].w > GV_W || nm[k].y + nm[k].h > GV_H; small += nm[k].h < UI_M.cap;
                    for (int j = 0; j < k; j++) over += nm[j].kind != NM_KEEP && nm[k].x < nm[j].x + nm[j].w && nm[j].x < nm[k].x + nm[k].w && nm[k].y < nm[j].y + nm[j].h && nm[j].y < nm[k].y + nm[k].h;
                }
                unnamed += !chosen;
                for (uint32_t to = 0; to < n; to++) if (to != from && g.song[to].from <= l && (int)to != g.me && gal_in(&c0, &g.song[to])) {
                    gal_cam c = c0; int at = (int)from, k = 0;
                    for (; at != (int)to && k < 100; k++) { const int dx = g.song[to].x - g.song[at].x, dy = g.song[to].y - g.song[at].y, up = abs(dx) < abs(dy); at = gal_go(&g, l, at, up ? dy > 0 ? GAL_DOWN : GAL_UP : dx > 0 || (!dx && (int)to > at) ? GAL_RIGHT : GAL_LEFT); gal_see(&c, &g, l, at); }
                    tried++; ways++; lost += at != (int)to; at_level += k; sum += k; most = k > most ? k : most; worst = k > worst ? k : worst;
                }
            }
            if (by == GAL_GENRE && ways) snprintf(say + strlen(say), sizeof say - strlen(say), " %.1f/%d", at_level / ways, most);
        }
    }
    printf("     %u songs, %d levels, GENRE: steps in the middle/at most, from far to near:%s\n", n, levels, say);
    CHECK(!lost && !against && !jumps, "G1 %u songs: each star in view is reached by turning towards it (%u ways, %.1f steps, most %d; %u not), no step against the turn (%u)", n, tried, tried ? sum / tried : 0, worst, lost, against);
    CHECK(worst <= 40, "G2 .. and none takes more than 40 steps");
    CHECK(!over && !out && !small && !unnamed, "G3 no name over another or outside (%u, %u), none smaller than in the song list (%u), the chosen one always named (%u not)", over, out, small, unnamed);
    gal_free(&g);
}

#include "galaxy_levels.h"
#include "galaxy_rows.h"
#include "galaxy_steps.h"

/* ------------------------------------ cost ---------------------------------- */
static gal_land L; static gal_space SP; static gal_back B; static uint16_t P[800 * 480];
static void cost(void)
{
    gal g; double t = ms(); made_up(&g, 5000, 1, 7); const double made = ms() - t; double by[GAL_BYS];
    for (int k = 0; k < GAL_BYS; k++) { t = ms(); gal_map(&g, k, 0); by[k] = ms() - t; }
    t = ms(); play(&g, 40); const double centre = ms() - t; uint32_t *rgb = calloc(5000, 4);
    t = ms(); gal_colours(&g, GAL_FIT, rgb); const int ok = gal_land_shape(&L, &g) && gal_land_tint(&L, &g, rgb, 1); const double shape = ms() - t; free(rgb);
    gal_view v = { .g = &g, .l = &L, .sel = (int)g.order[0], .nth = 1, .next = { -1, -1, -1, -1 }, .cam = { GAL_W / 2, GAL_H / 2, 256 }, .deck = 0, .msg = "" };
    t = ms(); gal_draw(P, &v, &B); const double first = ms() - t; t = ms(); gal_draw(P, &v, &B); const double again = ms() - t;
    printf("     5,000 songs on this computer: made %.1f ms, islands %.1f %.1f %.1f %.1f %.1f ms, order %.1f ms, land %.1f ms, picture %.1f ms, again %.1f ms\n", made, by[0], by[1], by[2], by[3], by[4], centre, shape, first, again);
    rgb = calloc(5000, 4); gal_mist(&g, GAL_FIT, rgb); t = ms(); const int mist = gal_space_make(&SP, &g, rgb); const double made_sp = ms() - t; free(rgb); gal_levels(&g); v.sp = &SP;
    t = ms(); gal_draw(P, &v, &B); const double sky = ms() - t; t = ms(); gal_draw(P, &v, &B); printf("     space: made %.1f ms, picture %.1f ms, again %.1f ms\n", made_sp, sky, ms() - t); CHECK(mist && sizeof SP < 64 << 10, "C2 the light of space takes %u KB", (unsigned)(sizeof SP >> 10));
    const size_t lib = gal_size(&g), pic = sizeof L + sizeof B;
    CHECK(ok && lib + pic < 3u << 20, "C1 memory for 5,000 songs: %u KB for the songs, %u KB for the land, %u KB for its picture", (unsigned)(lib >> 10), (unsigned)(sizeof L >> 10), (unsigned)(sizeof B >> 10));
    gal_free(&g);
}
/* more songs than the map has room for: every one of them lies on it, and the stars of a zoom are counted inside their memory (audit 18i, files 8) */
static void crowd(uint32_t n)
{
    gal g; int out = 0, lost = 0; made_up(&g, n, 1, 7);
    for (int by = 0; by < GAL_BYS; by++) {
        gal_map(&g, by, GAL_STARS); play(&g, 0); lost += !gal_levels(&g);
        for (uint32_t i = 0; i < g.n; i++) out += g.song[i].x < 0 || g.song[i].x >= GAL_W || g.song[i].y < 0 || g.song[i].y >= GAL_H;
    }
    CHECK(!out && !lost, "100,000 songs: every one on the map"); gal_free(&g);
}
int main(void)
{
    static const uint32_t N[] = { 0, 1, 2, 7, 100, 900, 5000 };
    for (unsigned i = 0; i < sizeof N / sizeof *N; i++) land(N[i]);
    names_are_true(); order(7); order(100); order(900); unknown_and_used(); two_sticks(); on_the_screen(); see_and_go(12); see_and_go(600); see_and_go(5000); levels(); crowd(100000); the_line(); rows(); star_steps(600); star_steps(5000); row_steps(600); row_steps(5000); spin(); sound(); cost();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
