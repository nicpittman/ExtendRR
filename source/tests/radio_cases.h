/* radio_cases.h -- ExtendRR: what host_radio_test.c tries out. Included at its end.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int choice(int row, const char *t) { char s[40]; int n = xrr_radio_choices(row); for (int k = 0; k < n; k++) { xrr_radio_text(row, k, s, sizeof s); if (!strcmp(s, t)) return k; } return -1; }
static int is_now(int row, const char *t) { char s[40]; xrr_radio_choices(row); xrr_radio_text(row, -1, s, sizeof s); return !strcmp(s, t); }
static int in_list(uint32_t id, int list) { return (id - 100) >= (uint32_t)list * 50 && (id - 100) < (uint32_t)list * 50 + 40; }

/* song id is loaded out of List 1: songs 150 .. 189, here backwards */
static void from(int d, uint32_t id, const char *name) { uint32_t *l = malloc(40 * sizeof *l); for (uint32_t i = 0; i < 40; i++) l[i] = 150 + (id - 150 + 40000 - i) % 40; l[0] = id; xrr_radio_from(d, 2, l, 40, name); }

static void evenings(void)
{
    static uint8_t had[300];
    for (int radio = 0; radio < 2; radio++) {
        int twice = 0, far = 0, none = 0, given = 0; memset(had, 0, sizeof had); start(300, 1, 110, radio); had[10] = 1;
        for (int i = 0; i < 60; i++) {
            double was = 0; struct am_song a; am_name(D[g_on].kind, D[g_on].id, &a); was = a.bpm;
            none += !next(); twice += had[g_next.id - 100]++; double by = g_next.bpm / was; by = by > 1.5 ? by / 2 : by < .7 ? by * 2 : by; far += by > 1.0601 || by < .9399; given += !g_next.why[0]; change();
        }
        CHECK(!twice && !none && !given && far <= 3, "%s: 60 songs in a row, none twice, each with a reason, %d further than 6 %% in tempo", radio ? "Radio" : "Automix", far);
    }
}
static void wishes(void)
{
    start(300, 0, 110, 1); next(); int fresh_ = !am_stale(&g_next); queue(2, 250); int old = am_stale(&g_next); next();
    CHECK(fresh_ && old && g_next.id == 250 && !strcmp(g_next.why, "Up Next") && !am_stale(&g_next), "UP NEXT gets a song: what was chosen counts no more, that song is next");
    queue(2, 251); put(1, 2, 250); CHECK(!am_stale(&g_next), "     a second one there does not push the first one away"); change(); next(); CHECK(g_next.id == 251, "     and comes after it");
    q_taken = 0; am_not(&g_next); next(); CHECK(g_next.id != 251 && q_taken == 1 && !g_next.wish, "a wish that is passed over leaves the queue");
    insert(3, stick_of(3, 50, 0)); queue(3, 120); next(); int other = g_next.kind == 3 && g_next.id == 120; change(); next(); CHECK(other && D[g_on].kind == 3 && g_next.kind == 3 && g_next.id != 120, "a wish from the other stick: on from there");
    insert(3, NULL); next(); CHECK(g_next.kind == 2 && g_next.id, "     that stick is pulled: on with the first one");
}
static void sticks(void)
{
    start(300, 0, 110, 1); next(); insert(2, NULL); int gone = !am_songs(2) && !next(); insert(3, stick_of(3, 80, 0)); int other = am_songs(2) && next() && g_next.kind == 3;
    insert(2, stick_of(2, 300, 0)); int back = am_songs(2) && next() && g_next.kind == 2; CHECK(gone && other && back, "the stick is pulled: no next song; another one is in: from that one; it is back: from it again");
    /* the engine looks at the sticks four times a second; one that is pulled in between gives no song any more */
    insert(3, NULL); start(300, 0, 110, 1); next(); insert(2, NULL); gone = !am_next(&g_next, 600, 0); insert(3, stick_of(3, 80, 0)); other = am_next(&g_next, 600, 0) == 1 && g_next.kind == 3 && lib_has(3, g_next.id);
    CHECK(gone && other, "the stick is pulled, and the next song is wanted before anybody has looked again: none of that stick, and the other one's if there is one");
    insert(3, NULL); insert(2, stick_of(2, 300, 0)); start(300, 0, 110, 1); t_out = 1 << 2; gone = am_next(&g_next, 600, 0) == -1; queue(2, 251); gone &= am_next(&g_next, 600, 0) == -1; t_out = 0; back = am_next(&g_next, 600, 0) == 1 && g_next.id == 251;
    CHECK(gone && back, "it is out, and its list is still there for a moment: not now, also not for UP NEXT; and then as before");
    insert(3, NULL); start(300, 0, 110, 1); next(); uint32_t a = g_next.id; am_not(&g_next); int same = 0; for (int i = 0; i < 100; i++) { next(); same += g_next.id == a; change(); } CHECK(!same, "a song that was skipped or cannot be loaded does not come back");
    start(1, 0, 100, 1); next(); int odd = 0; for (int i = 0; i < 60; i++) { insert(2, stick_of(2, 1 + rnd(300), 1)); start((uint32_t)p_n[2], 0, 100, (int)rnd(2)); for (int k = 0; k < 8; k++) { odd += !next() || !lib_has(g_next.kind, g_next.id); change(); } }
    CHECK(!odd, "60 sticks with nonsense in every field: a next song every time");
    h_s[0] = (struct xrr_played){ .nr = 2, .kind = 2, .id = 130 }; h_s[1] = (struct xrr_played){ .nr = 1, .kind = 3, .id = 9, .title = "Song 41 of USB1" }; snprintf(h_s[1].artist, sizeof h_s[1].artist, "Artist %u", 41 * 7919 % (300 / 6 + 9)); h_n = 2;
    int heard = 0; start(300, 0, 110, 1); for (int i = 0; i < 200; i++) { next(); heard += g_next.id == 130 || g_next.id == 141; change(); } CHECK(!heard, "what the DJ played before is not played again, by number or by name"); h_n = 0;
}
/* what only Radio's copy has: names without their version, lengths, and the stick's HISTORY lists */
static void knows(void)
{
    struct lib *l = stick_of(2, 700, 0); char t[80]; static const uint32_t H[] = { 5, 10, 33, 44,  33, 10, 33,  10 };
    snprintf(t, sizeof t, "%s (Extended Mix)", l->pool + l->t[10].title); l->t[600].title = txt(l, t); l->t[600].artist = l->t[10].artist; l->t[699].title = l->t[600].title; l->t[699].artist = l->t[11].artist;
    for (uint32_t i = 0; i < l->n; i++) { l->t[i].secs = (uint16_t)(200 + i); l->t[i].color = (uint8_t)(i % 9); }
    l->nh = 3; l->hist = calloc(3, sizeof *l->hist); l->hist_trk = malloc(sizeof H); memcpy(l->hist_trk, H, sizeof H);
    l->hist[0] = (struct grp){ 9, 0, 0, 4 }; l->hist[1] = (struct grp){ 8, 0, 4, 3 }; l->hist[2] = (struct grp){ 7, 0, 7, 1 };
    insert(2, l); start(700, 0, 110, 1); p_nlog = 0; next();
    CHECK(g_songs.song[699].secs == 899 && g_songs.song[699].colour == 699 % 9 && g_songs.song[600].used && !g_songs.song[699].used, "lengths and colours of all 700 songs; the longer version of the song that is on counts as played, one of the same name by somebody else does not");
    int a = 0, b = 0, c = 0; for (int i = 0; i < g_songs.afters; i++) { a += g_songs.after[i].s == 33 ? (int)g_songs.after[i].points : 0; b += g_songs.after[i].s == 44 ? (int)g_songs.after[i].points : 0; c += g_songs.after[i].s == 5 ? (int)g_songs.after[i].points : 0; }
    CHECK(g_songs.afters == 3 && a == 48 && b == 8 && c == 8, "     three HISTORY lists: what stood beside it there (%d songs: %d, %d, %d)", g_songs.afters, a, b, c);
    CHECK(log_has("AUTOMIX choice: vibe ") == 1 && log_has("AUTOMIX next: ") == 1 && !log_has("Song ") && !log_has("Artist"), "     one line in the log says how it was chosen, without a name");
    am_next(&g_next, 10000, 9300); int wide = g_chose.stays && g_chose.reach == 600 && !am_stale(&g_next); am_next(&g_next, 1000, 9300); wide &= !g_chose.stays && !am_stale(&g_next); xrr_cfg_set("auto_change", "manual"); am_next(&g_next, 1000, 9300); wide &= g_chose.stays; xrr_cfg_set("auto_change", "mix");
    CHECK(wide, "     WIDE, or the DJ mixes: the tempo that is heard stays, else it goes home; and none of it makes a choice an old one");
    insert(2, stick_of(2, 300, 0)); start(300, 0, 110, 1); next(); CHECK(!g_songs.afters && g_next.id, "     a stick without HISTORY lists");
}
static void rows(void)
{
    char s[40]; radio_can none; memset(&none, 0, sizeof none); radio_can_set(&none); start(300, 0, 160, 0); am_songs_free(); radio_can_set(&none); from(0, 160, "List 1"); p_runs = 0; xrr_cfg_set("automix", "off"); xrr_cfg_set("radio", "off"); T += 5000; radio_step(); int hidden = !xrr_radio_choices(RR_PLAY) && !xrr_radio_choices(RR_SONGS) && xrr_radio_choices(RR_NEXT) == 2 && xrr_radio_choices(RR_CHANGE) == 3; xrr_cfg_set("radio", "on"); radio_can_set(&none);
    int gone = !g_shown.n && choice(RR_PLAY, "TECHNO") < 0; page(); radio_step();
    CHECK(hidden, "MANUAL: only Next song and Change, not what Radio chooses by");
    CHECK(gone && choice(RR_PLAY, "TECHNO") > 0 && choice(RR_PLAY, "THIS LIST") == 1 && choice(RR_KEY, "MOVE") == 1 && choice(RR_SONGS, "NEVER PLAYED") == 2, "its page is opened while nothing runs: what this stick can do is there");
    CHECK(is_now(RR_PLAY, "SAME VIBE") && is_now(RR_ORDER, "STEADY") && is_now(RR_KEY, "MOVE") && is_now(RR_SONGS, "ALL") && xrr_radio_now(RR_NEXT) == 1, "     as delivered: SAME VIBE, STEADY, MOVE, ALL");
    p_runs = 1; page(); radio_step(); int left = !g_shown.n; p_runs = 0; page(); radio_step(); T += 5000; radio_step(); CHECK(left && !g_shown.n, "     Radio is on, or the page is left: no second copy of the library stays");
    start(300, 0, 160, 1); int all = 1; CHECK(choice(RR_PLAY, "THIS LIST") == 1 && !xrr_radio_set(RR_PLAY, 1) && strstr(xrr_radio_help(RR_PLAY), "List 1") && !strcmp(xrr_radio_help(RR_NEXT), "On: mixing"), "THIS LIST, and its name in the help; the first row says what it does now");
    for (int i = 0; i < 25; i++) { next(); all &= in_list(g_next.id, 1); change(); } CHECK(all, "     25 songs out of it");
    xrr_cfg_set("radio_order", "in order"); from(0, 160, "List 1"); start(300, 0, 160, 1); int row = 1; for (uint32_t i = 1; i < 30; i++) { next(); row &= g_next.id == 150 + (10 + 40 - i) % 40; change(); }
    CHECK(row, "     IN ORDER: as it stood on the screen, from the song on and once around");
    insert(2, stick_of(2, 300, 0)); next(); CHECK(is_now(RR_PLAY, "THIS LIST") && in_list(g_next.id, 1), "     the stick is read again: still that list");
    for (int i = 0; i < 20; i++) { next(); change(); } next(); CHECK(g_next.id && !in_list(g_next.id, 1), "     it runs out: on with others"); xrr_cfg_set("radio_order", "steady");
    next(); int before = am_stale(&g_next); page(); xrr_radio_set(RR_PLAY, choice(RR_PLAY, "TECHNO")); int changed = am_stale(&g_next); next(); CHECK(!before && changed && (g_next.id - 100) / 10 % 5 == 0 && !am_stale(&g_next), "another choice while it plays: another next song, and it is one of those");
    g_next.hand = 1; xrr_radio_set(RR_PLAY, 0); CHECK(!am_stale(&g_next), "     but not in place of a song that a hand has loaded"); g_next.hand = 0;
    xrr_cfg_set("radio_play", "dnb"); page(); int dnb = is_now(RR_PLAY, "DRUM & BASS"); xrr_cfg_set("radio_play", "polka"); CHECK(dnb && is_now(RR_PLAY, "SAME VIBE"), "ExtendRR.txt: dnb is DRUM & BASS, a genre the stick has not is SAME VIBE");
    xrr_cfg_set("radio_play", "this list"); start(300, 0, 110, 1); CHECK(is_now(RR_PLAY, "SAME VIBE") && choice(RR_PLAY, "THIS LIST") < 0 && !xrr_radio_help(RR_PLAY), "a song from the player's own browser: no THIS LIST"); xrr_cfg_set("radio_play", "same vibe");
    int bad = 0; for (int r = -2; r < 9; r++) for (int k = -3; k < 20; k++) { xrr_radio_text(r, k, s, sizeof s); bad += strlen(s) > 13; if (r < 0 || r >= RR_ROWS || k < 0 || k >= xrr_radio_choices(r)) bad += !xrr_radio_set(r, k); }
    CHECK(!bad && xrr_radio_now(-1) == -2 && xrr_radio_now(RR_ROWS) == -2, "rows and choices that do not exist");
}
/* Automix alone: its own choice, whatever Radio's page says; and from the one to the other */
static void both(void)
{
    xrr_cfg_set("radio_play", "techno"); from(0, 160, "List 1"); start(300, 0, 160, 0); int row = 1; for (uint32_t i = 1; i < 12; i++) { next(); row &= g_next.id == 150 + (10 + 40 - i) % 40 && !strcmp(g_next.why, "from the list"); change(); }
    CHECK(row, "Automix: the list in its order, Radio's page does not count"); am_by(1); int old = am_stale(&g_next); next(); int t = (g_next.id - 100) / 10 % 5 == 0; am_by(0); int again = am_stale(&g_next); next();
    CHECK(old && t && again && in_list(g_next.id, 1), "Radio is switched on in its place: another next song by its page, and back"); xrr_cfg_set("automix_next", "matches"); old = am_stale(&g_next); next(); CHECK(old && strcmp(g_next.why, "from the list"), "automix_next = matches: what fits best");
    xrr_cfg_set("automix_next", "list"); xrr_cfg_set("radio_play", "same vibe");
}
static int stands(const char *radio, const char *automix, const char *change)      /* what stands in the settings */
{
    char v[16]; xrr_cfg("auto_change", v, sizeof v);
    return xrr_cfg_on("radio", 0) == !strcmp(radio, "on") && xrr_cfg_on("automix", 0) == !strcmp(automix, "on") && !strcmp(v, change);
}
static void questions(void)                      /* Next song and Change: two rows, one switch */
{
    static const char *const WAY[] = { "manual", "just start", "mix" }; int ok = 1, same = 1;
    for (int r = 0; r < 2; r++) for (int a = 0; a < 2; a++) for (int w = 0; w < 3; w++) for (int row = 0; row < 2; row++) for (int k = 0; k < (row ? 3 : 2); k++) {
        xrr_cfg_set("radio", r ? "on" : "off"); xrr_cfg_set("automix", a ? "on" : "off"); xrr_cfg_set("auto_change", WAY[w]);
        int next = xrr_radio_now(RR_NEXT), change = xrr_radio_now(RR_CHANGE), on = next || change;
        ok &= next == r && change == (r || a ? w : 0) && on == auto_on();
        same &= !xrr_radio_set(row ? RR_CHANGE : RR_NEXT, k) && xrr_radio_now(row ? RR_CHANGE : RR_NEXT) == k && xrr_radio_now(row ? RR_NEXT : RR_CHANGE) == (row ? next : k && !on ? w : change) && auto_on() == (xrr_radio_now(RR_NEXT) || xrr_radio_now(RR_CHANGE));
    }
    CHECK(ok, "Next song and Change show what counts, MANUAL twice when it is off"); CHECK(same, "     each takes what is chosen and leaves the other one as it stands; RADIO from off comes with the Change of the settings");
    xrr_cfg_set("radio", "off"); xrr_cfg_set("automix", "on"); xrr_cfg_set("auto_change", "just start"); xrr_radio_set(RR_CHANGE, 0); int kept = stands("off", "off", "just start"); xrr_radio_set(RR_NEXT, 1);
    CHECK(kept && stands("on", "off", "just start"), "     MANUAL twice is off and keeps JUST START, for SHIFT + SYNC and for RADIO");
    CHECK(strstr(xrr_radio_help(RR_NEXT), "On: ") && !xrr_radio_help(RR_CHANGE), "     what it does now stands under Next song"); xrr_radio_set(RR_NEXT, 0); int runs = !xrr_radio_help(RR_CHANGE) && stands("off", "on", "just start"); xrr_radio_set(RR_CHANGE, 0); CHECK(runs && !strncmp(xrr_radio_help(RR_CHANGE), "Off. ", 5) && strstr(xrr_radio_help(RR_NEXT), "starts it when a song ends") && strlen(xrr_radio_help(RR_NEXT)) <= 100, "     and Change says when it is off, and Next song what RADIO would do then");
    xrr_cfg_set("auto_change", "mix");
}
static void words(void)
{
    static const uint32_t W[][2] = RADIO_WORDS, L[][2] = LAUNCH_WORDS; int ok = !radio_init(), no = 0; unsigned n = sizeof W / sizeof *W, m = sizeof L / sizeof *L;
    for (unsigned i = 0; i < n + m; i++) { p_wrong = i < n ? W[i][0] : L[i - n][0]; g_refused = 0; no += radio_init() == -1 && g_refused; }
    p_wrong = 0; xrr_cfg_set("radio", "on"); p_started = 0; radio_poll(); int none = !p_started && !g_ready && xrr_radio_now(RR_NEXT) == -2; g_refused = 0;
    CHECK(ok && no == (int)(n + m) && none, "any of the %u words of the player is another one: refused, no engine, no thread, the menu says so", n + m);
    T += 5000; radio_poll(); int one = p_started == 1 && !g_ready; xrr_cfg_set("mods", "off"); radio_poll(); one &= p_started == 1; xrr_cfg_set("mods", "on"); p_no_engine = 1; radio_poll(); CHECK(one && xrr_radio_now(RR_NEXT) == -2 && log_has("RADIO_REFUSED no Automix"), "Radio on starts the engine; without it Radio is refused, too"); g_refused = p_no_engine = 0;
    D[0].plays = 0; int p = !xrr_radio_press(0, 1) && D[0].plays && !xrr_radio_press(0, 1) && p_plays == 1 && !xrr_radio_press(0, 0) && !D[0].plays && !xrr_radio_press(0, 0) && p_pauses == 1; CHECK(p && !p_wrongs, "PLAY and pause, as the key does them, and only when it is not so already");
}
static void big(void)
{
    struct timespec a, b; insert(2, stick_of(2, 7400, 0)); clock_gettime(CLOCK_MONOTONIC, &a); start(7400, 0, 110, 1); next(); clock_gettime(CLOCK_MONOTONIC, &b);
    CHECK(g_next.id, "7,400 songs: read and chosen in %.0f ms here", (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6);
}
/* ----------------------------------- threads ----------------------------------- */
static _Atomic int t_end; static int t_songs;
static void *th_menu(void *a) { (void)a; char s[40]; for (int i = 0; !t_end; i++) { int r = i % RR_ROWS, n = xrr_radio_choices(r); for (int k = -1; k < n; k++) xrr_radio_text(r, k, s, sizeof s); xrr_radio_now(r); xrr_radio_help(r); if (n && i % 3 == 0) xrr_radio_set(r, r ? i % n : 1); __atomic_store_n(&p_runs, i % 40 > 20, __ATOMIC_RELAXED); usleep(200); } return NULL; }
static void *th_stick(void *a) { (void)a; for (int i = 0; !t_end; i++) { insert(2, i % 7 == 6 ? NULL : stick_of(2, 300, 0)); usleep(3000); } return NULL; }
static void *th_page(void *a) { (void)a; while (!t_end) { T += 50; radio_step(); usleep(50); } return NULL; }
static void *th_list(void *a) { (void)a; for (int i = 0; !t_end; i++) { from(i & 1, 150 + (uint32_t)i % 40, "List 1"); usleep(400); } return NULL; }
static void *th_engine(void *a) { (void)a; for (int i = 0; !t_end; i++) { am_by(i % 50 > 25); am_songs(2); am_plays(0, 2, 150 + (uint32_t)i % 40, 600, i % 3 == 0); struct am_song s; if (am_next(&s, 600, i % 2 ? 12400 : 0)) t_songs++; am_stale(&s); if (i % 90 == 89) am_songs_free(); usleep(100); } return NULL; }
static void threads(void)
{
    void *(*const F[])(void *) = { th_menu, th_stick, th_page, th_list, th_engine }; pthread_t t[5]; start(300, 0, 160, 1); p_quiet = 1;
    for (int i = 0; i < 5; i++) pthread_create(&t[i], NULL, F[i], NULL);
    usleep(4000000); t_end = 1; for (int i = 0; i < 5; i++) pthread_join(t[i], NULL);
    CHECK(t_songs > 50, "the menu, the stick, the page, the song list and the engine at the same time: %d songs chosen", t_songs);
}
int main(void)
{
    evenings(); wishes(); sticks(); knows(); rows(); both(); questions(); words(); big(); threads();
    printf("RESULT %s (%d checks, %d failures)\n", failures ? "FAIL" : "ALL_PASS", checks, failures);
    return failures != 0;
}
