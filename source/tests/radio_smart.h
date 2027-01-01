/* radio_smart.h -- ExtendRR: what makes Radio's choice a good one: how the vibe opens, one song under several names, the
 * list it must not leave, the line through an evening. Included at the end of host_radiopick_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static uint32_t tune(const char *title, const char *artist, uint32_t *pairs) { uint32_t t, p; read_title(title, artist, &t, &p); if (pairs) *pairs = p; return t; }
static void names(void)
{
    static const char *const SAME[][2] = {                           /* all of them one song */
        { "Night Drive", "Ann B" }, { "Night Drive (Original Mix)", "Ann B" }, { "Night Drive [Extended]", "Ann B feat. C" }, { "Night Drive (Extended Mix) (Remastered 2011)", "Ann B" }, { "03 - Night Drive", "Ann B" },
        { "03. Night Drive.mp3", "ann b" }, { "07 Night Drive", "Ann B, C" }, { "Night Drive feat. Somebody Else (Radio Edit)", "Ann B" }, { "Night Drive - Radio Edit", "Ann B" }, { "Night Drive Extended Mix", "Ann B" },
        { "Night Drive (feat. Somebody)", "Ann B" }, { "Ann B - Night Drive", "" }, { "Ann B - Night Drive (Club Mix).wav", "" }, { "Night Drive www.songs.com", "Ann B" }, { "Night Drive (Ann B Edit)", "Ann B" },
        { "N\xc3\xadght Dr\xc3\xafve", "Ann B" }, { "NIGHT DRIVE (Live)", "Ann B" }, { "Night Drive (Instrumental)", "Ann B" }, { "Night Drive (Dub Mix)", "Ann B" }, { "Night_Drive", "Ann B" },
    }, *const OTHER[][2] = {                                         /* and these are others, each one of its own */
        { "Night Drive", "Somebody" }, { "Night Drive (Joe Remix)", "Ann B" }, { "Night Drive (Eve Remix)", "Ann B" }, { "Night Drive (Part 2)", "Ann B" }, { "Night Drive 2", "Ann B" }, { "Night", "Ann B" }, { "Drive", "Ann B" },
        { "99 Drives", "Ann B" }, { "Drives", "Ann B" }, { "Club Mix", "Ann B" }, { "The Mix", "Ann B" }, { "1979", "Ann B" }, { "\xe3\x83\x86\xe3\x82\xaf\xe3\x83\x8e", "Ann B" }, { "The Night Drive Home", "Ann B" },
    }, *const NONE[] = { "Intro", "Untitled", "Track 01", "track 17", "Untitled 3", "Outro (Original Mix)", "ID - ID", "01 Track 01.mp3", "" };
    uint32_t is = tune(SAME[0][0], SAME[0][1], NULL), p, q, seen[40]; int bad = 0, n = 0; char big[4000];
    for (unsigned i = 0; i < sizeof SAME / sizeof *SAME; i++) if (tune(SAME[i][0], SAME[i][1], NULL) != is) { bad++; printf("     '%s' of '%s' is taken for another song\n", SAME[i][0], SAME[i][1]); }
    CHECK(is && !bad, "names: %d ways to write one song are one song", (int)(sizeof SAME / sizeof *SAME));
    for (unsigned i = bad = 0; i < sizeof OTHER / sizeof *OTHER; i++) { uint32_t t = tune(OTHER[i][0], OTHER[i][1], NULL); int twice = !t || t == is; for (int k = 0; k < n; k++) twice |= seen[k] == t; seen[n++] = t; if (twice) { bad++; printf("     '%s' of '%s' is taken for one of the others\n", OTHER[i][0], OTHER[i][1]); } }
    CHECK(!bad, "     %d others are not", n);
    for (unsigned i = bad = 0; i < sizeof NONE / sizeof *NONE; i++) bad += tune(NONE[i], "Ann B", NULL) != 0 && printf("     '%s' has a name\n", NONE[i]) > 0;
    CHECK(!bad, "     Intro, Untitled, Track 01: that is no name, so none of them is another one's version");
    tune("Night Drive", "Ann B", &p); tune("Night Drive (Joe Extended Remix)", "Joe", &q); CHECK(p && p == q && tune("Night Drive (Joe Extended Remix)", "Ann B", NULL) == tune(OTHER[1][0], OTHER[1][1], NULL), "     a remix has the letters of its song, and it has versions too");
    for (int i = 0; i < 3; i++) { memset(big, "(\xc3x"[i], sizeof big); big[sizeof big - 1] = 0; tune(big, big, NULL); }
    s_rnd = 5; for (int i = 0; i < 20000; i++) { size_t k = rnd(60); for (size_t x = 0; x < k; x++) big[x] = rnd(3) ? "()[]-|. '\xe2\x80\x93\xc3 0aZ,/fit"[rnd(23)] : (char)(1 + rnd(255)); big[k] = 0; tune(big, big + rnd((uint32_t)k + 1), NULL); }
    int order = 1; for (int i = 1; i < WORDS; i++) order &= strcmp(WORD[i - 1].word, WORD[i].word) < 0;
    CHECK(order, "     letters without end, 20000 broken names; the words stand in order");
}

/* ---- a small world for one question at a time ---- */
struct group { const char *genre; int n, bpm, key; };                /* n songs, each by somebody else */
static uint32_t grown(pick_lib *l, struct group g, const char *path) /* returns the place of the first one */
{
    uint32_t first = l->n; char p[80], t[40], a[40];
    for (int i = 0; i < g.n; i++) { uint32_t k = l->n; snprintf(p, sizeof p, "/Contents/%s%u/s.mp3", path, k); snprintf(t, sizeof t, "%c%c%c song %u", 'a' + k % 26, 'a' + k / 26 % 26, 'a' + k / 676 % 26, k); snprintf(a, sizeof a, "Artist %u", k); pick_add(l, k + 1, p, t, a, g.genre, (uint32_t)g.bpm, g.key, 0, 0); }
    return first;
}
/* the song that is on (100 BPM, 8A) stands in a list of 12; a second list of 16 shares two songs with it */
static pick_lib nest(int list, int beside, int genre, int any, int own_key)
{
    pick_lib l; uint32_t a[12], b[16];
    pick_begin(&l, 5000, 2, 100);
    uint32_t me = grown(&l, (struct group){ "Techno", 1, 10000, 14 }, "me"), mine = grown(&l, (struct group){ "Techno", 11, list, own_key }, "mine"), next = grown(&l, (struct group){ "Techno", 14, beside, 14 }, "next");
    grown(&l, (struct group){ "Techno", 900, genre, 14 }, "kind"); grown(&l, (struct group){ "House", 1200, any, 14 }, "any"); grown(&l, (struct group){ "Trance", 1200, 14000, 3 }, "far");
    a[0] = me; for (uint32_t i = 0; i < 11; i++) a[i + 1] = mine + i;
    b[0] = mine; b[1] = mine + 1; for (uint32_t i = 0; i < 14; i++) b[i + 2] = next + i;
    pick_add_list(&l, 1, a, 12, 1); pick_add_list(&l, 2, b, 16, 1);
    pick_end(&l);
    return l;
}
static pick_choice after_it(pick_lib *l, const pick_want *w) { static pick_past a; pick_choice c; memset(&a, 0, sizeof a); a.rnd = 77; pick_plays(l, &a, w, 1, 1); pick_next(l, &a, w, &c); return c; }
static void steps_of_it(void)
{
    static const struct { int list, beside, genre, any, key, vibe, gone; const char *why, *what; } T[] = {
        { 10100, 10000, 10000, 10000, 14, VIBE_CLOSE, RULE_NONE,  "same playlist, key fits", "a song of the DJ's own playlist fits: that one" },
        { 10240, 10000, 10000, 10000, 14, VIBE_CLOSE, RULE_NONE,  "same playlist, key fits", "     2.4 % away is near enough" },
        { 12500, 10100, 10000, 10000, 14, VIBE_LISTS, RULE_CLOSE, "same genre, key fits",    "none of them does: a playlist beside it" },
        { 10100, 10100, 10000, 10000,  3, VIBE_LISTS, RULE_CLOSE, "same genre, key fits",    "     their keys do not mix: the same" },
        { 12500, 12500, 10100, 10000, 14, VIBE_GENRE, RULE_LISTS, "same genre, key fits",    "no playlist near it: its genre" },
        { 12500, 12500, 10350, 10000, 14, VIBE_GENRE, RULE_NEAR,  "same genre, key fits",    "     3.4 % away, and still before another genre" },
        { 12500, 12500, 12500, 10000, 14, VIBE_ALL,   RULE_GENRE, "same tempo, key fits",    "nor its genre: any song with that tempo and key" },
        { 10550, 12500, 12500, 12500, 14, VIBE_CLOSE, RULE_FAR,   "another tempo",           "nothing on the stick is within 4 %: then what the slider reaches" },
        { 12500, 12500,  5000, 12500, 14, VIBE_GENRE, RULE_FAR,   "half the tempo",          "     or half the tempo" },
        { 12500, 12500, 12500, 12500, 14, VIBE_CLOSE, RULE_REACH, "another tempo",           "nothing at all: from the closest songs" },
    };
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
        pick_want w = { .play = PLAY_VIBE, .key = KEY_MOVE, .reach = 600, .heard = 10000 }; pick_lib l = nest(T[i].list, T[i].beside, T[i].genre, T[i].any, T[i].key); pick_choice c = after_it(&l, &w);
        CHECK(c.vibe == T[i].vibe && c.given_up == T[i].gone && !strcmp(c.why, T[i].why), "%s (%s; %d, %s; fit %d %d %d %d)", T[i].what, c.why, c.vibe, pick_rule(c.given_up), c.fit[0], c.fit[1], c.fit[2], c.fit[3]);
        pick_free(&l);
    }
}

/* The evening of 2026-12-25: a song of 78 BPM out of small playlists that share 14 songs of 100 BPM, neighbours on the stick and without
 * a genre, two of them the same song; WIDE, so the tempo stays. It went 93, 100, 100, 100 .., with thousands of songs near 78 there */
static void that_evening(void)
{
    static const char *const V[] = { "Glass Harbour (Extended Mix)", "Glass Harbour (Original Mix)", "02 - Glass Harbour.mp3" };
    int far = 0, twice = 0, n = 0; double worst = 0;
    for (uint32_t e = 1; e <= 40; e++) {
        static pick_past a; pick_lib l; pick_choice c; uint32_t in[17]; char t[40], by[40], p[80]; double heard = 7800; int had = 0;
        s_rnd = e * 7919; memset(&a, 0, sizeof a); a.rnd = e; pick_begin(&l, 7400, 4, 80);
        for (uint32_t i = 0; i < 17; i++) { snprintf(t, sizeof t, i < 3 ? "%s" : "%s %u", i < 3 ? V[i] : "Copper", i); snprintf(by, sizeof by, i < 3 ? "Crew" : "Crew %u", i); snprintf(p, sizeof p, "/Contents/Box/%u.mp3", i); pick_add(&l, 595 + i, p, t, by, "", i == 15 ? 9300 : i == 16 ? 7800 : 10000, (int)rnd(24), 0, 0); pick_more(&l, i, t, by, 200 + (int)i * 3, 0); in[i] = i; }
        for (uint32_t i = 17; i < 7400; i++) { int g = (int)rnd(3); snprintf(t, sizeof t, "Title %u", i); snprintf(by, sizeof by, "Artist %u", rnd(900)); snprintf(p, sizeof p, "/Contents/%s/%u.mp3", by, i); pick_add(&l, 5000 + i, p, t, by, (const char *[]){ "Hip Hop", "House", "Techno" }[g], (uint32_t)(g ? 11800 + rnd(1200) : 7600 + rnd(2800)), (int)rnd(24), 0, 0); }
        for (uint32_t k = 0; k < 4; k++) pick_add_list(&l, k + 1, in + k % 2, 16, 1);
        pick_end(&l);
        pick_want w = { .play = PLAY_VIBE, .key = KEY_MOVE, .reach = 600, .stays = 1 };
        pick_plays(&l, &a, &w, 595 + 16, 1);
        for (int i = 0; i < 8; i++) {
            w.heard = (uint32_t)(heard + .5); if (!pick_next(&l, &a, &w, &c)) break;
            int s = pick_find(&l, c.id); double d = away(heard, l.song[s].bpm);
            n++; far += d > 4.001; if (d > worst) worst = d;
            had += s < 3; if (d > 6.001) heard = l.song[s].bpm;
            pick_plays(&l, &a, &w, c.id, 0);
        }
        twice += had > 1; pick_free(&l);
    }
    CHECK(n == 320 && !far && !twice, "the evening of the log, 40 times: %d of %d songs more than 4 %% away (the worst %.1f %%), one song in two versions on %d evenings", far, n, worst, twice);
}

/* THIS LIST is not left while it has songs that were not on, whatever their tempo; then it goes on with songs like it, well mixed */
static void its_list(void)
{
    for (int o = 0; o < 5; o++) {
        static pick_past a; world w = make_world(3000, 90, 21); pick_lib *l = &w.l; pick_choice c; int left = 0, early = 0, far = 0, n = 0, lists = 0;
        const pick_want q = { .play = PLAY_LIST, .order = (uint8_t)o, .key = KEY_MOVE, .reach = 600 };
        for (uint32_t i = 0; i < l->lists; i++) {
            if (l->list[i].n < 6 || l->list[i].n > 30) continue;
            memset(&a, 0, sizeof a); a.rnd = i + 1; pick_again(l, &a); own(l, (int)i); pick_plays(l, &a, &q, l->song[l->own[0]].id, 1); lists++;
            for (int k = 0, was = (int)l->own[0]; k < 40; k++) {
                int fresh = 0, in = 0; for (uint32_t x = 0; x < l->owns; x++) fresh += !l->song[l->own[x]].used;
                if (!pick_next(l, &a, &q, &c)) break;
                int s = pick_find(l, c.id); for (uint32_t x = 0; x < l->owns; x++) in |= l->own[x] == (uint32_t)s;
                if (fresh) early += !in; else { left++; if (o == ORDER_ROW && k && l->song[was].bpm) n++, far += away(l->song[was].bpm, l->song[s].bpm) > 4.001; }
                pick_plays(l, &a, &q, c.id, 0); was = s;
            }
        }
        CHECK(lists > 10 && !early && left, "THIS LIST, order %d: out of %d lists never early (%d), then on with others (%d)", o, lists, early, left);
        if (o == ORDER_ROW) CHECK(far * 100 < n, "     after its end IN ORDER is over too: %d of %d songs more than 4 %% away", far, n);
        free_world(&w);
    }
}

static void small_things(void)
{
    static pick_past a; pick_want w = { .play = PLAY_VIBE, .key = KEY_MOVE, .reach = 600 }; pick_choice c; pick_lib l; int n = 0, bad = 0;
    /* HISTORY, colour and stars are a small plus: they decide between songs that fit alike, no more */
    pick_begin(&l, 60, 0, 0); uint32_t me = grown(&l, (struct group){ "Techno", 1, 10000, 14 }, "a"), near = grown(&l, (struct group){ "Techno", 9, 10000, 14 }, "b"), off = grown(&l, (struct group){ "Techno", 9, 10040, 14 }, "c"), far = grown(&l, (struct group){ "Techno", 9, 10900, 14 }, "d"); pick_end(&l);
    memset(&a, 0, sizeof a); pick_plays(&l, &a, &w, l.song[me].id, 1);           /* rnd 0: always the best one */
    pick_next(&l, &a, &w, &c); int first = pick_find(&l, c.id) == (int)near;
    pick_after(&l, off + 4, 20); pick_after(&l, far, 20); pick_after(&l, far, 20); pick_after(&l, 4000000, 20); pick_next(&l, &a, &w, &c);
    CHECK(first && pick_find(&l, c.id) == (int)off + 4 && !strcmp(c.why, "after it in HISTORY") && l.afters == 2, "HISTORY has two songs one after the other: that one, though 0.4 %% further away, and not the one that does not fit");
    l.afters = 0; for (uint32_t s = 0; s < l.n; s++) l.song[s].colour = s == me || s == off + 2 ? 3 : 1; l.song[off + 2].stars = 1; pick_next(&l, &a, &w, &c);
    CHECK(pick_find(&l, c.id) == (int)off + 2, "     the same colour and a star: the same"); for (int i = 0; i < 40; i++) pick_after(&l, (uint32_t)i % l.n, 8); CHECK(l.afters == PICK_AFTER, "     and no more than %d of them are kept", PICK_AFTER);
    pick_free(&l);
    /* the same recording under two names, which only its length, its tempo and the letters tell; and what must not count as that */
    static const struct { const char *title, *by; int bpm, secs, same; } R[] = { { "Morning Train Home", "Crew", 12400, 301, 0 }, { "Mornin Train Home", "Crew", 12400, 302, 1 }, { "Morning Train Home (Somebody Remix)", "Crew", 12400, 377, 0 }, { "Evening Boat Away", "Crew", 12400, 301, 0 }, { "Mornin Train Home", "Crew", 12400, 350, 0 }, { "Intro", "Crew", 12400, 60, 0 }, { "Intro", "Crew", 12400, 95, 0 }, { "Morning Train Home", "", 12400, 301, 1 }, { "Morning Train Home", "Crew B", 12800, 280, 0 } };
    pick_begin(&l, 9, 0, 0); for (uint32_t i = 0; i < 9; i++) pick_add(&l, i + 1, "/x", R[i].title, R[i].by, "", (uint32_t)R[i].bpm, 1, 0, 0);
    pick_end(&l); for (uint32_t i = 0; i < 9; i++) pick_more(&l, i, R[i].title, R[i].by, R[i].secs, 0); pick_same(&l);
    for (uint32_t i = 1; i < 9; i++) bad += (l.song[i].tune == l.song[0].tune) != R[i].same; bad += l.song[5].tune == l.song[6].tune;
    memset(&a, 0, sizeof a); pick_plays(&l, &a, &w, 1, 1); for (uint32_t i = 1; i < 9; i++) bad += (l.song[i].used != 0) != R[i].same;
    pick_again(&l, &a); for (uint32_t i = 1; i < 9; i++) bad += (l.song[i].used != 0) != R[i].same;
    CHECK(!bad, "one recording under three names: when one was on, all three were, also after the stick is read again (%d wrong)", bad);
    pick_heard(&l, &a, l.song[5].what); CHECK(l.song[5].used && !l.song[6].used, "     one Intro was on, the other one was not"); pick_free(&l);
    /* 200 broken values: secs, colours, places */
    pick_begin(&l, 40, 0, 0); grown(&l, (struct group){ "", 40, 10000, -1 }, "x"); pick_end(&l); for (int i = 0; i < 200; i++) pick_more(&l, (uint32_t)i * 7, "x", "", i * 100000 - 5, i); pick_same(&l); n = pick_next(&l, &a, &w, &c); CHECK(n == 1, "damaged lengths and places"); pick_free(&l);
    pick_begin(&l, 0, 0, 0); pick_end(&l); pick_same(&l); pick_after(&l, 0, 5); pick_more(&l, 0, "", "", 1, 1); CHECK(!l.afters, "     and an empty library"); pick_free(&l);
}

/* A genre is chosen while a song of another tempo is on: one jump to where the genre lives, not from one stray song to the next */
static void a_genre(void)
{
    world w = make_world(7400, 222, 11); const pick_want q = { .play = PLAY_GENRE, .genre = (uint8_t)genre_of(&w.l, "MELODIC"), .key = KEY_MOVE, .reach = 600 }; long t[T_N] = { 0 };
    for (int e = 0; e < 25; e++) one_evening(&w, &q, 0, 0, 40, 300 + (uint32_t)e, t);
    CHECK(q.genre && t[T_4] <= 25 && t[T_KEY] <= 5 && !t[T_TWICE], "MELODIC from any song, 25 evenings of 40 songs: %ld more than 4 %% away, %ld in a key that does not mix", t[T_4], t[T_KEY]);
    free_world(&w);
}

/* whole evenings, counted. With SIM_NEW empty (radio_evenings.h) the chooser before this one was counted in the same way: 11 of 100
 * songs more than 2.5 % away, 3 to 5 more than 4 %, 5 in a key that does not mix, 8 by an artist of the last six, 2 on for the second time */
static void many_evenings(void)
{
    world w = make_world(7400, 222, 7); double t0 = ms();
    for (int stays = 0; stays < 2; stays++) {
        const pick_want q = { .play = PLAY_VIBE, .key = KEY_MOVE, .reach = 600 }; long t[T_N] = { 0 }; int eves = 25;
        for (int e = 0; e < eves; e++) one_evening(&w, &q, stays, stays, 40, 5000 + (uint32_t)e, t);
        printf("     %d evenings of 40 songs, %s:", eves, stays ? "the tempo stays (WIDE)" : "the slider goes home after a mix"); for (int i = 1; i < T_N; i++) printf(" %s %ld;", TALLY[i], t[i]); printf("\n");
        CHECK(t[T_PICKS] == eves * 40 && t[T_25] <= 10 && !t[T_4] && !t[T_KEY], "     no song more than 4 %% away, none in a key that does not mix, 1 in 100 at most more than 2.5 %% away");
        CHECK(!t[T_ARTIST] && t[T_TWICE] <= 1 && !t[T_REMIX], "     no artist twice within six, no song twice in whatever version, no remix of one of the last six");
        CHECK(t[T_SAME3] * 100 < t[T_PICKS] * 8 && t[T_FAR3] * 100 < t[T_PICKS] * 3, "     the key moves, and not away over the wheel in three songs");
        CHECK(t[T_GENRE] * 100 > t[T_PICKS] * 55 && t[T_LIST] * 100 > t[T_PICKS] * 8 && t[T_FALSE] < eves, "     and it is still the same vibe");
    }
    printf("     %.2f ms each\n", (ms() - t0) / 2000);
    for (int stays = 0; stays < 2; stays++) {                        /* the slider does not do what was said: a hand, or a mix that comes before it is home */
        const pick_want q = { .play = PLAY_VIBE, .key = KEY_MOVE, .reach = 600 }; long t[T_N] = { 0 };
        for (int e = 0; e < 12; e++) one_evening(&w, &q, stays, !stays, 40, 7000 + (uint32_t)e, t);
        CHECK(t[T_4] * 100 <= t[T_PICKS] && !t[T_6], "     the slider %s, against what was said: %ld of %ld songs more than 4 %% away, none more than 6 %%", stays ? "stays" : "goes home", t[T_4], t[T_PICKS]);
    }
    free_world(&w);
}
