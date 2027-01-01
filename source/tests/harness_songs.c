/* harness_songs.c -- ExtendRR bench: harness mode `testsongs` (src/mods/tests/songs.c: the tests look after their songs), with the
 * performance profile through the real menu. Included by harness.c after harness_automix.c, whose stick of 200 songs and whose load it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SG_LOG(pat) tp_wait(pat, 0)
#define SG_BASE "view = cdj view\ncdjview_layout = single\nvj_picture = aurora\nmenu_rows = on\ntests_scale = 60\nprofile_scale = 60\nheadroom_step_ms = 1000\n"
static volatile long sg_len[2] = { 60 * 44100, 60 * 44100 };
static volatile int sg_end, sg_plays, sg_pauses, sg_loads, sg_bad, sg_mt[2], sg_mts, sg_gone; static volatile uint32_t sg_id[2];

static int sg_on(int d) { return d ? jf_play2 : jf_play; }
static void sg_set(int d, int on) { long at = jf_now_pos(d); if (d) jf_play2 = on; else jf_play = on; jf_put(d, at, 0); }
static void sg_play(void *dj, int ch, int a, int b, int c, int e) { sg_plays++; if (dj != (void *)fake_dj || ch < 0 || ch > 1 || a || b != 1 || c || e != 1 || ax_state[ch & 1] != 18) sg_bad++; else sg_set(ch, 1); }
static void sg_pause(void *dj, int ch, int a, int b, int c) { sg_pauses++; if (dj != (void *)fake_dj || ch < 0 || ch > 1 || a != 1 || b != 1 || c) sg_bad++; else sg_set(ch, 0); }
static int sg_load(int ch, const uint8_t *id, int how)
{
    if (ch < 0 || ch > 1 || how != 3 || id[1] != 2 || sg_on(ch)) { sg_bad++; return 0; }
    sg_loads++; if (sg_gone) return 0;
    memcpy((void *)&sg_id[ch], id + 4, 4); ax_id[ch] = sg_id[ch]; ax_busy[ch] = 40; ax_state[ch] = 7;
    return 1;
}
static void sg_master(void *dj, int ch, int on) { sg_mts++; if (dj != (void *)fake_dj || ch < 0 || ch > 1) sg_bad++; else sg_mt[ch] = on & 0xff; }
static void *sg_run(void *arg)                   /* the player's own time: a load takes a moment, a song has an end */
{
    (void)arg;
    for (; !sg_end; usleep(5800)) for (int d = 0; d < 2; d++) {
        uint8_t *s = (uint8_t *)cv_stat[d];
        if (ax_state[d] == 7 && !--ax_busy[d]) { jf_put(d, 40, 0); ax_state[d] = 18; }
        if (sg_on(d) && jf_now_pos(d) > sg_len[d]) { sg_set(d, 0); jf_put(d, sg_len[d], 0); }
        cv_load(d, (unsigned)ax_state[d], ax_id[d]);
        p32(s, 8, (uint32_t)(sg_len[d] * 10 / 441)); p32(s, 12, (uint32_t)(jf_now_pos(d) * 10 / 441)); p32(s, 4, ax_state[d] != 18 ? 0 : sg_on(d) ? 2 : 3); p32(s, 20, 14000); p32(s, 24, 14000); s[33] = 10; s[46] = sg_mt[d] ? 0x10 : 0;
        if (dt_fg[d]) dt_fg[d][0x1a1bfc / 4] = sg_mt[d] ? 2 : 0;         /* Master Tempo is at work */
        int rate = gf_tempo(d); s[34] = (uint8_t)rate; s[35] = (uint8_t)(rate >> 8);
    }
    return NULL;
}
static void sg_song(int d, int state, int plays, long left_ms);
static void sg_none(void) { for (int d = 0; d < 2; d++) sg_song(d, 1, 0, 60000); sg_loads = sg_plays = sg_pauses = sg_mts = sg_mt[0] = sg_mt[1] = 0; }        /* both decks are empty, MASTER TEMPO is off */
static void sg_mts_key(unsigned ch) { mk_key(0x4108, ch, 0, 0); sg_mt[ch - 1] ^= 1; mk_key(0x4108, ch, 2, 0); }        /* the DJ presses MASTER TEMPO */
static void sg_over(int d) { sg_song(d, 18, 0, 0); }                 /* its song has come to its end */
static int sg_both(void) { return sg_on(0) && sg_on(1); }
static int sg_wait(int (*what)(void), int ms) { for (; ms > 0 && !what(); ms -= 50) usleep(50000); return what(); }
static int sg_back(const char *how) { tp_press(0x4207); usleep(600000); for (int i = 0; i < 6 && ffb_var.xres == 660; i++) { tp_press(0x4207); usleep(500000); } int ok = tp_back(how), plays = sg_plays; usleep(1500000); return ok && sg_plays == plays; }      /* BACK until it is closed: keys, screen and threads are given back, and nothing starts any more */
static void sg_song(int d, int state, int plays, long left_ms)
{
    ax_state[d] = state; ax_id[d] = state == 18 ? 101u + (uint32_t)d : 0;
    if (d) jf_play2 = plays; else jf_play = plays;
    jf_put(d, sg_len[d] - left_ms * 441 / 10, 0);
}
/* How many of ten looks saw the box, 660 x 264 or 660 x 176 in the middle (src/mods/tests/look.h): on a plane of its own, or painted into CDJ View's picture (display.c
 * compose), where only its frame tells: all four sides in one colour */
static int sg_box(int ms)
{
    static uint16_t px[CV_N]; int n = 0;
    for (int i = 0; i < 10; i++) {
        usleep((unsigned)ms * 100); cv_snap(px);
        int any = 0;
        for (int h = 264; !any && h >= 176; h -= 88) {
        int own = ffb_var.xres == 660 && (int)ffb_var.yres == h, w = own ? 660 : 800, x = own ? 0 : 70, y = own ? 0 : (480 - h) / 2, up = ffb_blank == FB_BLANK_UNBLANK && (own || ffb_var.xres == 800);
        for (int k = 0; up && k < 660; k++) up = px[y * w + x + k] == 0x8d39 && px[(y + h - 1) * w + x + k] == 0x8d39;
        for (int k = 0; up && k < h; k++) up = px[(y + k) * w + x] == 0x8d39 && px[(y + k) * w + x + 659] == 0x8d39;
        any = up;
        }
        n += any;
    }
    if (n < 10) printf("     the box was up in %d of ten looks, plane %dx%d\n", n, (int)ffb_var.xres, (int)ffb_var.yres);
    return n;
}
static int sg_start(const char *cfg)             /* 0 = the library is loaded and the stick's list is read; both decks stand */
{
    pthread_t th;
    static const uint32_t mt[] = { 0xe92d41f0, 0xe1a05001, 0xe1a00000, 0xe1a04002, 0xe8bd41f0, 0xe51ff004 };
    pf_setup();
    if (ax_start_player(&th, 0, cfg)) return 2;
    ax_end = 1; pthread_join(th, NULL);
    W32(0x4c4388) = 0x1f6474u; W32(0x4c438c) = 0x1f7b74u;        /* cv_setup gave that page anew */
    W32(0x43600 + 36) = (uint32_t)(uintptr_t)sg_play; W32(0x437a0 + 32) = (uint32_t)(uintptr_t)sg_pause; W32(0x138ae4 + 32) = (uint32_t)(uintptr_t)sg_load;
    rd_code(0x442f8, mt, 6, (void *)sg_master); W32(0x277e3c) = 0xe1a02005; W32(0x277e40) = 0xebf7312c;
    jf_len = sg_len[0];
    for (int d = 0; d < 2; d++) {                /* what the deck test reads of a deck: the song's file, and Master Tempo's own record */
        uint32_t *ring = calloc(1, 64); ring[4] = 2000;
        dt_fg[d] = calloc(1, 0x1a1c20); dt_fg[d][0] = 0x3ca670; dt_fg[d][0x1996f0 / 4] = (uint32_t)(uintptr_t)ring; jf_pl[d][0xd4 / 4] = (uint32_t)(uintptr_t)dt_fg[d];
        strcpy(dt_file[d].path, d ? "/dev/shm/two.wav" : "/dev/shm/one.wav"); jf_pl[d][1] = (uint32_t)(uintptr_t)&dt_file[d];
    }
    sg_song(0, 18, 0, 50000); sg_song(1, 18, 0, 50000);
    pthread_create(&th, NULL, sg_run, NULL); pthread_create(&th, NULL, tp_audio, NULL); pthread_create(&th, NULL, tp_screen, NULL);
    cv_play(2500);
    return 0;
}

/* `testsongs_more`: the tests that ask first, and the end of each at once */
static int sg_more(void)
{
    static const struct { const char *row, *asks, *runs; int push, tempo; } W[] = {
        { "Headroom test", NULL, "HEADROOM run", 0, 0 }, { "Full check, hands off", NULL, "TESTS start all", 0, 0 }, { "Full hands-on", "FULLCHECK asks", "FULLCHECK_START", 1, 0 }, { "Deck test", "DECKTEST asks", "DECKTEST QUICK: starts", 1, 1 } };
    int fails = 0; char t[160], more[400];
    snprintf(more, sizeof more, SG_BASE "fullcheck_scale = 60\ndecktest_scale = 60\n"); sg_len[0] = sg_len[1] = 300 * 44100;         /* the deck test wants 75 s at its start */
    dt_code();                                   /* the engine of decks 3 and 4 can be put in */
    if (sg_start(more)) return 2;
    int slider[2] = { gf_tempo(0), gf_tempo(1) };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        /* BACK before anything was said yes to, where it asks */
        if (W[i].push) {
            sg_none(); tp_clear(); int ok = tp_begin(W[i].row, 0) && tp_wait(W[i].asks, 4000); usleep(2500000);
            snprintf(t, sizeof t, "SM%u1 %s: no song plays, it asks, and nothing starts by itself", i, W[i].row); MCHECK(ok && !sg_loads && !sg_plays, t);
            snprintf(t, sizeof t, "SM%u2 BACK: not now, nothing is changed", i); MCHECK(sg_back(W[i].row) && !sg_loads && !sg_plays && !sg_mts, t);
        }
        sg_none(); tp_clear(); int ok = tp_begin(W[i].row, 0) && (!W[i].push || (tp_wait(W[i].asks, 4000) && (usleep(900000), tp_press(0x4206) == 0)));
        int plays = sg_wait(sg_both, 20000), runs = tp_wait(W[i].runs, 8000);
        snprintf(t, sizeof t, "SM%u3 %s: one PUSH, two songs play and it runs (loads %d, plays %d, bad %d, Master Tempo %d)", i, W[i].row, sg_loads, sg_plays, sg_bad, sg_mts); MCHECK(ok && plays && runs && sg_loads == 2 && sg_plays == 2 && !sg_bad, t);
        if (W[i].tempo) { MCHECK(SG_LOG("TEST_SONGS deck 1: tempo \\+6 %") && SG_LOG("TEST_SONGS deck 2: tempo \\+6 %"), "SM the deck test sets +6 % too"); }
        usleep(2500000);
        snprintf(t, sizeof t, "SM%u4 BACK: the songs play on, tempo and Master Tempo are as they were", i);
        int back = sg_back(W[i].row); usleep(500000); MCHECK(back && sg_both() && !sg_mt[0] && !sg_mt[1] && gf_tempo(0) == slider[0] && gf_tempo(1) == slider[1], t);
        if (!back || gf_tempo(0) != slider[0]) printf("     back %d, tempo %d %d of %d %d, Master Tempo %d %d\n", back, gf_tempo(0), gf_tempo(1), slider[0], slider[1], sg_mt[0], sg_mt[1]);
        /* BACK while it still loads them */
        sg_none(); tp_clear(); ok = tp_begin(W[i].row, 0) && (!W[i].push || (tp_wait(W[i].asks, 4000) && (usleep(900000), tp_press(0x4206) == 0)));
        for (int k = 0; k < 100 && !sg_loads; k++) usleep(20000);
        back = sg_back(W[i].row); snprintf(t, sizeof t, "SM%u5 BACK while the first song loads: nothing starts any more", i); MCHECK(ok && back && sg_plays < 2 && !sg_mt[0] && !sg_mt[1], t);
    }
    system("grep -E 'TESTS|HEADROOM|FULLCHECK|DECKTEST|TEST_SONGS' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sed 's/^/    | /' | tail -40");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
static int testsongs_mode(const char *mode)
{
    int fails = 0;
    if (!strcmp(mode, "testsongs_more")) return sg_more();
    if (sg_start(SG_BASE)) return 2;
    MCHECK(SG_LOG("MODULE tests READY") && SG_LOG("MODULE profile READY"), "M4 the tests are there");
    /* two songs of the DJ's that end while it runs */
    sg_song(0, 18, 1, 6000); sg_song(1, 18, 1, 9000); usleep(300000); tp_clear();
    MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_END how=", 180000), "SO1 two songs play, near their end: the profile begins at once");
    MCHECK(SG_LOG("PROFILE_END how=\"done\" steps=([0-9]+) of=\\1 "), "SO2 both would have ended while it ran: it measured every screen all the same");
    MCHECK(!sg_loads && !sg_plays && !sg_pauses && jf_set_calls >= 2 && sg_both(), "SO3 without a load, a stop or a start: they went back in themselves");
    MCHECK(sg_back("the first") && !sg_plays, "SO4 closed: all is given back, both play on");
    /* no song plays: the PUSH on the page starts two */
    sg_none(); tp_clear(); usleep(1500000); MCHECK(!sg_loads && !sg_plays, "SO5 bench: both decks are empty");
    MCHECK(tp_begin("Performance profile", 0) && tp_wait("PROFILE_STEP nr=1 ", 40000) && sg_loads == 2 && sg_plays == 2 && !sg_bad && sg_both() && sg_id[0] != sg_id[1], "SO6 no song plays: PUSH on the page loads two and starts them, then it measures");
    MCHECK(!sg_mts, "SO7 the profile does not need Master Tempo: not touched");
    /* a deck is stopped by hand */
    tp_wait("PROFILE_STEP nr=2 ", 30000); { int plays = sg_plays, loads = sg_loads; sg_set(0, 0); usleep(2000000); int box = sg_box(3000);
      MCHECK(!sg_on(0) && sg_plays == plays && !SG_LOG("PROFILE_END") && tp_count("PROFILE_STEP ") <= 3, "SO8 deck 1 is stopped by hand: it stays stopped, the test waits");
      MCHECK(box >= 8, "SO8b and the box is on the screen all the while");
      MCHECK(tp_press(0x4206) == 0 && sg_wait(sg_both, 4000) && sg_plays == plays + 1 && sg_loads == loads && tp_wait("PROFILE_STEP nr=4 ", 40000), "SO9 PUSH starts it again, the test goes on"); }
    /* both end all the same, in the middle of a step */
    { int loads = sg_loads; sg_over(0); sg_over(1);
      MCHECK(tp_wait("PROFILE_STEP nr=7 ", 90000) && sg_loads == loads + 2 && !sg_bad && sg_both(), "SO10 both songs end: the next ones come by themselves, for PUSH was said before; the step is done again"); }
    /* the stick is pulled, and the songs end */
    sg_gone = 1; sg_over(0); sg_over(1);
    MCHECK(tp_wait("TEST_SONGS deck 2 did not take", 60000) && !SG_LOG("PROFILE_END"), "SO11 the stick is gone: no song can be loaded, the test only waits"); usleep(3000000);
    sg_song(0, 18, 1, 50000); sg_song(1, 18, 1, 50000); sg_gone = 0;
    MCHECK(tp_wait("PROFILE_STEP nr=9 ", 90000), "SO12 two songs are started by hand: it goes on");
    MCHECK(tp_press(0x4207) == 0 && tp_wait("PROFILE_END how=\"stopped\"", 4000) && sg_back("BACK in the middle") && sg_both(), "SO13 BACK: it ends, all is given back, the songs play on");
    /* MASTER TEMPO in the log (src/core/xrr_mt.c): the press goes in where the player's keys do, then its state byte changes */
    tp_clear(); usleep(700000); { int none = !tp_count("MASTER_TEMPO "); sg_mts_key(2); usleep(700000);
      MCHECK(none && tp_count("MASTER_TEMPO ") == 1 && SG_LOG("MASTER_TEMPO deck 2: on$"), "SO14 MASTER TEMPO on deck 2: one line in the log, with its new state"); usleep(1500000);
      sg_mts_key(1); usleep(60000); sg_mts_key(1); usleep(700000); MCHECK(tp_count("MASTER_TEMPO ") == 3 && SG_LOG("MASTER_TEMPO deck 1: on$") && SG_LOG("MASTER_TEMPO deck 1: off$"), "SO15 twice quickly on deck 1: two lines, and none without a press"); }
    system("grep -E 'TESTS|PROFILE_(BEGIN|END|STEP|STOPPED)|SONGS' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sed 's/^/    | /' | tail -60");
    printf("     plays %d, pauses %d, loads %d, bad %d, position set %d\n", sg_plays, sg_pauses, sg_loads, sg_bad, (int)jf_set_calls);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
