/* host_radiopick_test.c -- ExtendRR: host test of src/mods/radio/radio_pick.c: which song comes next.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Long evenings on made-up sticks (radio_sticks.h), every setting on every stick. What must hold is worked out here from
 * the songs themselves, not with the chooser's own words. The numbers it prints are the ones in the report.
 */
#include <math.h>
#include <time.h>
#include "radio_evenings.h"
#include "../src/mods/radio/radio_title.h"

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double apart(double a, double b) { double best = 1e9; for (double m = .5; m < 3; m *= 2) { double d = (a * m / b - 1) * 100; if (d < 0) d = -d; if (d < best) best = d; } return best; }      /* in %, half and double time count as the same */

#define LONG 200
typedef struct { int n, twice, artist, slider, key, outside, wild, gone[RULES], song[LONG]; } evening;       /* song: its place */
/* n songs in a row, after song `from` */
static evening play(stick *s, const pick_want *w, int from, int n, uint32_t seed)
{
    static pick_past a; evening e = { 0 };
    pick_lib *l = &s->l;
    memset(&a, 0, sizeof a); a.rnd = seed;
    pick_again(l, &a);
    pick_plays(l, &a, w, l->song[from].id, 1);
    int cur = from, before[PICK_LAST] = { from, -1, -1, -1, -1, -1 };
    uint8_t *had = calloc(l->n, 1); uint32_t fresh = l->n;
    for (uint32_t i = 0; i < l->n; i++) if (l->song[i].what == l->song[from].what) { had[i] = 1; fresh--; }
    for (e.n = 0; e.n < n; e.n++) {
        pick_choice c;
        if (!pick_next(l, &a, w, &c)) break;
        int t = pick_find(l, c.id);
        const pick_song *o = &l->song[t], *p = &l->song[cur];
        e.gone[c.given_up]++;
        e.wild += !c.why || strlen(c.why) > 24;
        if (had[t] && fresh) e.twice++;
        for (uint32_t i = 0; i < l->n; i++) if (l->song[i].what == o->what && !had[i]) { had[i] = 1; fresh--; }
        for (int i = 0; i < PICK_LAST; i++) if (before[i] >= 0 && o->artist && l->song[before[i]].artist == o->artist && w->order != ORDER_ROW && c.given_up < RULE_ARTIST) e.artist++;
        if (w->order < ORDER_SHUFFLE && o->bpm && p->bpm && c.given_up < RULE_REACH && apart(p->bpm, o->bpm) > w->reach / 100.) e.slider++;      /* what the slider must do to the new song */
        if (w->order < ORDER_SHUFFLE && w->key == KEY_STAY && p->key >= 0 && c.given_up < RULE_STAY && o->key / 2 != p->key / 2) e.key++;
        if (w->play == PLAY_GENRE && w->genre && c.given_up < RULE_PLACE && o->genre != w->genre) e.outside++;
        if (w->songs == SONGS_STARRED && c.given_up < RULE_SONGS && !o->stars) e.outside++;
        if (w->songs == SONGS_NEW && c.given_up < RULE_SONGS && o->played) e.outside++;
        e.song[e.n] = t;
        pick_plays(l, &a, w, c.id, 0);
        memmove(before + 1, before, sizeof before - sizeof *before); before[0] = cur = t;
    }
    free(had);
    return e;
}
static int genre_of(const pick_lib *l, const char *name) { for (int g = 0; g < l->genres; g++) if (!strcmp(l->genre[g], name)) return g + 1; return 0; }
static int a_song(const stick *s, int genre) { for (;;) { uint32_t i = rnd(s->l.n); if (!genre || (s->l.song[i].genre == genre && s->l.song[i].bpm)) return (int)i; } }

static void genres(void)
{
    static const char *const T[][2] = {
        { "Drum & Bass", "DRUM & BASS" }, { "drum  bass", "DRUM & BASS" }, { "rb", "R&B" }, { "garage  bass", "GARAGE & BASS" },       /* as the loader leaves them: without the & */
        { "drum'n'bass", "DRUM & BASS" }, { "DRUM+BASS", "DRUM & BASS" }, { "D&B", "DRUM & BASS" }, { "Neurofunk", "DRUM & BASS" }, { "Melodic House & Techno", "MELODIC" },
        { "Techno (Peak Time / Driving)", "TECHNO" }, { "Hard Techno", "TECHNO" }, { "Tech House", "HOUSE" }, { "Minimal / Deep Tech", "HOUSE" }, { "Bass House", "HOUSE" }, { "UK Garage / Bassline", "GARAGE & BASS" },
        { "Garage Rock", "ROCK" }, { "Bass", "GARAGE & BASS" }, { "140 / Deep Dubstep / Grime", "DUBSTEP" }, { "Psy-Trance", "TRANCE" }, { "Electro", "ELECTRO" }, { "Electronica", "ELECTRONICA" }, { "electronic", "ELECTRONIC" },
        { "Hip-Hop", "HIP HOP" }, { "R&B", "R&B" }, { "Warehouse", "WAREHOUSE" }, { "", "" }, { " - ", "" }, { "Drum Solo Compositions", "DRUM SOLO COM" }, { "\xc3\x89lectronique", "\xc3\x89LECTRONIQUE" },
        { "M\xc3\xbasica electr\xc3\xb3nica", "M\xc3\x9aSICA ELECTR" }, { "\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e\xe3\x83\x86\xe3\x82\xaf", "\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e\xe3\x83\x86\xe3\x82\xaf" },
    };
    int bad = 0; char n[PICK_NAME], big[4000];
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) { pick_genre(T[i][0], n); if (strcmp(n, T[i][1])) { bad++; printf("     '%s' is '%s', expected '%s'\n", T[i][0], n, T[i][1]); } }
    CHECK(!bad, "genres: %d tags, each in its family or under its own name", (int)(sizeof T / sizeof *T));
    memset(big, 'x', sizeof big); big[sizeof big - 1] = 0; pick_genre(big, n);
    int ok = strlen(n) == PICK_LETTERS; memset(big, 0xe3, sizeof big - 1); pick_genre(big, n);
    CHECK(ok && strlen(n) < PICK_NAME, "genres: a tag of 4000 letters, and one of broken letters");
}

/* playlist i as the list of PLAY_LIST, -1 = none; and a song that is not on the stick */
static void own(pick_lib *l, int i)
{
    uint32_t n = i < 0 ? 0 : l->list[i].n, *id = malloc((n + 1) * sizeof *id);
    for (uint32_t k = 0; k < n; k++) id[k] = l->song[l->entry[l->list[i].first + k]].id;
    if (n) id[n++] = 0xfffffff0u;
    pick_own(l, id, n); free(id);
}
/* every setting on every stick */
static void everywhere(void)
{
    int wild = 0, few = 0, twice = 0, artist = 0, slider = 0, key = 0, outside = 0, runs = 0;
    for (int k = 0; k < N_STICKS; k++) {
        double t0 = ms();
        stick s = make_stick(&STICKS[k], 11u + (uint32_t)k); pick_lib *l = &s.l;
        double made = ms() - t0; int right = 0, said = 0, blank = 0;
        for (uint32_t i = 0; i < l->n; i++) if (l->song[i].genre && l->song[i].genre <= l->genres) { said++; right += !strcmp(l->genre[l->song[i].genre - 1], SCENE[s.scene[i]].family); } else blank += !l->song[i].genre;
        printf("---- %s: %u songs, %u lists, %u entries; made in %.1f ms; %d genres to choose from, %d songs with one (%d right), %d without; keys %d stars %d plays %d; %u KB\n", STICKS[k].name, l->n, l->lists, l->entries, made, l->genres, said, right, blank, l->keys, l->stars, l->plays,
               (unsigned)((l->n * (sizeof *l->song + 8) + l->lists * sizeof *l->list + l->entries * 4) / 1024));
        int sum[RULES] = { 0 }, all = 0; t0 = ms();
        for (int p = 0; p < 4; p++) for (int o = 0; o < 5; o++) for (int y = 0; y < 3; y++) for (int g = 0; g < 3; g++) {
            static const int REACH[] = { 600, 1000, 1600, 10000 };
            pick_want w = { .play = (uint8_t)p, .order = (uint8_t)o, .key = (uint8_t)y, .songs = (uint8_t)g, .reach = REACH[rnd(4)], .genre = (uint8_t)(l->genres ? 1 + rnd((uint32_t)l->genres) : 0) };
            if (l->n > 10000 && (y || g)) continue;                  /* the big one: enough of them */
            own(l, p == PLAY_LIST && l->lists ? (int)rnd(l->lists) : -1);
            int n = l->n > 5000 ? 20 : l->n > 1000 ? 30 : 60;
            evening e = play(&s, &w, a_song(&s, 0), n, 77u + (uint32_t)runs);
            runs++; all += e.n; few += e.n != n; twice += e.twice; artist += e.artist; slider += e.slider; key += e.key; outside += e.outside; wild += e.wild;
            for (int i = 0; i < RULES; i++) sum[i] += e.gone[i];
        }
        printf("     %d songs chosen, %.2f ms each; rules given up:", all, (ms() - t0) / all);
        for (int i = 1; i < RULES; i++) if (sum[i]) printf(" %s %.1f%%;", pick_rule(i), 100. * sum[i] / all);
        printf("\n");
        free_stick(&s);
    }
    CHECK(!few, "every setting on every stick: a next song every time (%d evenings)", runs);
    CHECK(!twice, "never a song twice while others are left, also not its copy under another number (%d)", twice);
    CHECK(!artist, "never the same artist within %d songs, unless the reason says so (%d)", PICK_LAST, artist);
    CHECK(!slider, "never a tempo step beyond the slider, unless the reason says so (%d)", slider);
    CHECK(!key, "KEY STAY stays, unless the reason says so (%d)", key);
    CHECK(!outside, "a chosen genre, STARRED and NEVER PLAYED hold, unless the reason says so (%d)", outside);
    CHECK(!wild, "every reason fits the card");
}

/* SAME VIBE: how long it stays in the playlist it began in, and where it goes from there. By chance a song is of the same
 * scene in 1 of 5, of the same crew in 1 of 25. EVES evenings of 40 songs on each stick, from playlists with 30 songs or more */
/* It began in a playlist that mixes genres: its mix goes on. The first song's genre among the first 20 songs, and among the songs
 * of the list that can follow by tempo. Lists where that one genre is 10 to 90 % of these, 40 evenings */
static void mixed_lists(stick *s, const pick_want *w)
{
    pick_lib *l = &s->l; double own = 0, share = 0; int n = 0, kinds = 0;
    for (int tries = 0; n < 40 && tries < 200000; tries++) {
        int from = a_song(s, 0), fit = 0, same = 0; const pick_list *p; uint32_t is = 0;
        if (s->home[from] < 0 || !l->song[from].bpm || (p = &l->list[s->home[from]])->n < 30) continue;
        for (uint32_t x = 0; x < p->n; x++) { int t = (int)l->entry[p->first + x]; if (apart(l->song[t].bpm, l->song[from].bpm) < 4) { fit++; same += s->scene[t] == s->scene[from]; } }
        if (fit < 10 || same * 10 < fit || same * 10 > fit * 9) continue;
        evening e = play(s, w, from, 20, 900u + (uint32_t)n++);
        share += 100. * same / fit;
        for (int i = 0; i < 20; i++) { is |= 1u << s->scene[e.song[i]]; own += 5. * (s->scene[e.song[i]] == s->scene[from]); }
        while (is) { kinds += is & 1; is >>= 1; }
    }
    printf("     from %d mixed playlists: %.1f genres in 20 songs, the first song's genre %.0f %% (in the list, at this tempo: %.0f %%)\n", n, (double)kinds / (n ? n : 1), own / (n ? n : 1), share / (n ? n : 1));
    CHECK(n == 40 && fabs(own - share) / n < 20, "     a playlist that mixes genres keeps its mix");
}
#define EVES 80
#define PC(n) ((n) * 10 / EVES)              /* of ten songs each evening, in percent */
static void vibe(void)
{
    for (int k = 0; k < 6; k++) {
        stick s = make_stick(&STICKS[k], 5); pick_lib *l = &s.l; const pick_want w = { .play = PLAY_VIBE, .key = KEY_MOVE, .reach = 1000 };
        int home[4] = { 0 }, scene[4] = { 0 }, lists = 0, longest = 0, whole = 0;
        for (int r = 0; r < EVES; r++) {
            int from, run = 0, had[40], n = 0, in10 = 0; uint32_t kind = 0;
            do from = a_song(&s, 0); while (!l->song[from].bpm || (l->lists && l->list[s.home[from]].n < 30));
            uint64_t crews = l->lists ? s.of[s.home[from]] : 0; int mixed = __builtin_popcountll(crews) > 1;
            for (int c = 0; c < N_SCENE * CREWS; c++) if (crews >> c & 1) kind |= 1u << c / CREWS;
            if (!mixed) kind |= 1u << s.scene[from];
            evening e = play(&s, &w, from, 40, 100u + (uint32_t)r);
            for (int i = 0; i < 40; i++) {
                int t = e.song[i], h = s.home[t], q = 0, in = 0;
                for (uint32_t x = 0; l->lists && x < l->list[s.home[from]].n; x++) in |= l->entry[l->list[s.home[from]].first + x] == (uint32_t)t;
                home[i / 10] += in; in10 += i < 10 && in; scene[i / 10] += kind >> s.scene[t] & 1;
                run = i && h == s.home[e.song[i - 1]] ? run + 1 : 1; if (run > longest && h >= 0) longest = run;
                while (q < n && had[q] != h) q++;
                if (q == n) had[n++] = h;
            }
            whole += in10 == 10; lists += n;
        }
        printf("     SAME VIBE, %-11s songs 1-10 / 11-20 / 21-30 / 31-40: from the first playlist %2d %2d %2d %2d %%, of its genres %2d %2d %2d %2d %%; %.1f playlists in 40 songs, most in a row %d, all ten of one playlist in %d of 80", STICKS[k].name,
               PC(home[0]), PC(home[1]), PC(home[2]), PC(home[3]), PC(scene[0]), PC(scene[1]), PC(scene[2]), PC(scene[3]), lists / (double)EVES, longest, whole);
        printf("\n");
        CHECK(PC(scene[0]) > 75 && PC(scene[3]) > 50, "SAME VIBE, %s: it stays with what it began with", STICKS[k].name);
        if (k < 3) CHECK(PC(home[0]) > 42 && PC(home[0]) < 65 && home[3] < home[0] / 2 && whole < EVES / 10, "     about half of the first ten from the playlist, then it opens up");
        if (k < 3) mixed_lists(&s, &w);
        free_stick(&s);
    }
}

/* evenings of 200 songs on the messy stick */
#define PAIRS 10
static void evenings(void)
{
    stick s = make_stick(&STICKS[0], 5); pick_lib *l = &s.l;
    int techno = genre_of(l, "TECHNO");
    CHECK(techno && genre_of(l, "DRUM & BASS") && genre_of(l, "MELODIC") == 1, "messy: the genres are there, the biggest first");
    static const char *const ORDER[] = { "STEADY", "FASTER", "SLOWER", "SHUFFLE", "IN ORDER" };
    for (int p = 0; p < 3; p++) for (int o = 0; o < 4; o++) {
        static const uint8_t P[] = { PLAY_VIBE, PLAY_GENRE, PLAY_ALL };
        pick_want w = { .play = P[p], .order = (uint8_t)o, .key = KEY_MOVE, .genre = (uint8_t)techno, .reach = 1000 };
        int from = a_song(&s, techno), same = 0, scene = 0; evening e = play(&s, &w, from, LONG, 4711);
        for (int r = 0; r < PAIRS; r++) {                            /* the same start on two evenings, PAIRS times */
            int at = a_song(&s, techno); evening f = play(&s, &w, at, 30, 100u + (uint32_t)r), g = play(&s, &w, at, 30, 200u + (uint32_t)r);
            for (int i = 0; i < 30; i++) for (int j = 0; j < 30; j++) same += f.song[i] == g.song[j];
        }
        double lo = 1e9, hi = 0, worst = 0, last = l->song[from].bpm; int back = 0;
        for (int i = 0; i < LONG; i++) {
            double b = l->song[e.song[i]].bpm;
            scene += s.scene[e.song[i]] == s.scene[from];
            if (!b) continue;
            if (b < lo) lo = b;
            if (b > hi) hi = b;
            if (apart(b, last) > worst) worst = apart(b, last);
            back += o == ORDER_FASTER ? b < last * .97 : o == ORDER_SLOWER ? b > last * 1.03 : 0; last = b;
        }
        printf("     200 songs, %s, %s: from %.1f to %.1f BPM (lowest %.1f, highest %.1f, biggest step %.1f %%), %d of the same scene, rules given up %d times, %.1f of the first 30 also on another evening\n",
               (const char *[]){ "SAME VIBE", "TECHNO", "EVERYTHING" }[p], ORDER[o], l->song[from].bpm / 100., last / 100., lo / 100, hi / 100, worst, scene, LONG - e.gone[0], same / (double)PAIRS);
        CHECK(e.n == LONG && !e.twice && !e.artist && !e.slider && !e.outside, "     200 songs in a row: none twice, the artist's distance, the slider, the genre");
        if (o == ORDER_STEADY && p) CHECK(hi / lo < 1.09, "     STEADY stays at its tempo");
        if (o == ORDER_FASTER && p == 1) CHECK(last > 1345e1 && hi < 145e2 && back < 10, "     FASTER climbs to the upper end of the genre and stays there (%d steps down)", back);
        if (o == ORDER_SLOWER && p == 1) CHECK(last < 1325e1 && lo > 124e2 && back < 10, "     SLOWER goes down to the lower end and stays there (%d steps up)", back);
        /* Two evenings that draw 30 songs out of the same K share 900 / K of them by chance. In tempo and key this stick has about 360
         * songs at 134 BPM (2.5 shared) and 120 at the upper end where FASTER goes (7.5). 12 is 1.6 times the worst of these: the
         * best songs do come more often. */
        CHECK(same < 12 * PAIRS, "     another evening is another one: fewer than 12 of the first 30");
    }
    {
        pick_want w = { .play = PLAY_LIST, .order = ORDER_ROW, .key = KEY_MOVE, .reach = 1000 };
        uint32_t i = 0; int at = 5, ok = 1, k = 0;
        while (l->list[i].n < 15 || l->list[i].n > 40) i++;
        own(l, i);
        const uint32_t *in = l->entry + l->list[i].first; int len = (int)l->list[i].n;
        evening e = play(&s, &w, (int)in[at], len + 20, 3);
        for (int j = (at + 1) % len; j != at; j = (j + 1) % len) {   /* what stands next in the list, but for what was on already (a copy, or twice in it) */
            int seen = l->song[in[j]].what == l->song[in[at]].what;
            for (int q = 0; q < k; q++) seen |= l->song[e.song[q]].what == l->song[in[j]].what;
            if (!seen) ok &= e.song[k++] == (int)in[j];
        }
        CHECK(ok && e.n == len + 20 && e.gone[0] == k && e.gone[RULE_PLACE] == len + 20 - k, "THIS LIST, IN ORDER: from the song that plays on, round to its start, then on with songs like it (%d from the list, %d after it)", e.gone[0], e.gone[RULE_PLACE]);
    }
    {
        static pick_past a; memset(&a, 0, sizeof a); a.rnd = 5;
        pick_want w = { .play = PLAY_ALL, .key = KEY_MOVE, .reach = 1000 }; pick_choice c; int bad = 0;
        pick_plays(l, &a, &w, l->song[0].id, 1);
        for (int i = 0; i < 2300; i++) { bad += !pick_next(l, &a, &w, &c); pick_plays(l, &a, &w, c.id, 0); }
        CHECK(!bad && a.nheard <= PICK_HEARD, "2300 songs without a pause: the memory of what was heard stays in its place");
    }
    for (int o = ORDER_STEADY; o <= ORDER_SHUFFLE; o++) {            /* test10: the song's own tempo is 120, SYNC has carried 116 over from the ones before */
        static pick_past a; pick_want w = { .play = PLAY_ALL, .order = (uint8_t)o, .key = KEY_ANY, .reach = 600 }; pick_choice c; int n = 0, off = 0;
        for (uint32_t i = 0; i < l->n; i += 7) {
            if (!l->song[i].bpm) continue;
            memset(&a, 0, sizeof a); a.rnd = i + 1; w.heard = l->song[i].bpm * 29 / 30;
            pick_plays(l, &a, &w, l->song[i].id, 1); if (!pick_next(l, &a, &w, &c)) continue;
            const pick_song *t = &l->song[pick_find(l, c.id)]; n++; off += c.given_up < RULE_REACH && apart(w.heard, t->bpm) > 6.05;
        }
        CHECK(n > 20 && !off, "a song plays 3.3 %% slower than its own tempo: the next one fits what is heard (order %d: %d of %d do not)", o, off, n);
    }
    free_stick(&s);
}

static void damaged(void)
{
    pick_lib d; static pick_past a; pick_want w = { .play = PLAY_VIBE, .reach = 0 }; pick_choice c; uint32_t in[] = { 0, 9, 4000000000u, 1 };
    pick_begin(&d, 2, 1, 4);
    pick_add(&d, 1, "", "", "", "", 4294967295u, 99, -1, -1); pick_add(&d, 1, "x", "\xff\xc3", "\xe3", "\xe3", 1, -5, 0, 0); pick_add(&d, 3, "/", "a", "b", "c", 1, 1, 1, 1);
    pick_add_list(&d, 1, in, 4, 1); pick_add_list(&d, 2, in, 4, 1); pick_end(&d);
    int n = pick_next(&d, &a, &w, &c); pick_plays(&d, &a, &w, 1, 1); n += pick_next(&d, &a, &w, &c); pick_plays(&d, &a, &w, 777, 0); n += pick_next(&d, &a, &w, &c);
    CHECK(n == 3 && d.n == 2 && d.lists == 1 && d.list[0].n == 2, "damaged data: BPM, keys, letters, numbers that are not there, more than announced");
    pick_free(&d); pick_begin(&d, 0, 0, 0); pick_end(&d);
    CHECK(!pick_next(&d, &a, &w, &c), "an empty library: no song, no crash");
    pick_free(&d);
}

/* This one check of ASan searches a table at every call of a function with variables on the stack, here some hundred million:
 * minutes instead of seconds. All others stay on. host_brwlib_test.c does the same */
const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }

#include "radio_smart.h"

int main(void)
{
    genres(); names(); steps_of_it(); that_evening(); its_list(); small_things(); a_genre(); many_evenings(); everywhere(); vibe(); evenings(); damaged();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
