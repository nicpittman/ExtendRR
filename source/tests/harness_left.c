/* harness_left.c -- ExtendRR bench: harness modes `testleft` and `testends`, for every test of the Tests page (ts_name), through the
 * real menu. testleft reads the screen: how far it is and the time that is left, in every box, at one place (src/mods/tests/left.h), and
 * keeps a picture of each. testends stops each of them by each way there is: one TEST_END line says why, and it is on the stick.
 * Included by harness.c after harness_songs.c, whose two decks and stick it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/ui/ui_font.c"
#include "read_box.h"
#define LF_STICK MX_DIR                          /* the stick of harness_automix.c, from where the two songs come */
#define LF_FRAME 0x8d39                          /* UI_CYAN, the boxes' frame */
static uint16_t lf_two[2][CV_N]; static struct rb_pic lf_p = { lf_two[0], 0, 0 };       /* the last picture with the line on it, and its size: the plane may have another one a moment later */

static int lf_look(struct rb_left *o)            /* what the screen says now */
{
    int w = (int)ffb_var.xres, h = (int)ffb_var.yres;
    memset(o, 0, sizeof *o); o->s = -1;
    if (ffb_blank != FB_BLANK_UNBLANK || w * h > CV_N) return 0;
    uint16_t *px = lf_two[lf_p.px == lf_two[0]]; struct rb_pic p = { px, w, h };
    cv_snap(px); if (w != (int)ffb_var.xres || h != (int)ffb_var.yres || !rb_left(&p, o)) return 0;
    lf_p = p; return 1;
}
/* the picture that was looked at last, into this mode's own text: PIC name w h, then gzip as base64 (_bench: pictures out of it) */
static void lf_pic(const char *name)
{
    char c[200]; FILE *f = fopen("/dev/shm/lf.raw", "wb"); int w = lf_p.w, h = lf_p.h;
    if (!f) return;
    fwrite(lf_p.px, 2, (size_t)(w * h), f); fclose(f);
    printf("PIC %s %d %d ", name, w, h); fflush(stdout);
    snprintf(c, sizeof c, "gzip -9 -c /dev/shm/lf.raw | base64 -w 0; echo"); if (system(c)) { }
}
struct lf_run { int looks, none, rose, again, first, last, at0, at, of, right, top; char say[80], up[80]; };      /* again: a screen was measured again, for the bench's decks are not steady; its clock begins again */
/* looks until `end` is in the log, or for ms. Every look must find the line; the time must not rise */
static void lf_watch(struct lf_run *r, const char *end, int ms)
{
    struct rb_left l; long t = jf_ms();
    memset(r, 0, sizeof *r); r->first = r->last = -1;
    while (jf_ms() - t < ms && !(end && tp_wait(end, 0))) {
        int ok = lf_look(&l);
        for (int k = 0; !ok && k < 3; k++) { usleep(70000); ok = lf_look(&l); }      /* it was just being drawn */
        if (!ok && end && tp_wait(end, 0)) break;
        r->looks++;
        if (!ok || l.s < 0) { r->none++; continue; }
        if (r->last >= 0 && l.s > r->last + 1 && l.s <= r->last + 10 && l.of == r->of && l.at == r->at && r->again < 3) r->again++;
        else if (r->last >= 0 && l.s > r->last + 1 && l.of == r->of) { r->rose++; snprintf(r->up, sizeof r->up, " (%.30s, then %.30s)", r->say, l.text); }
        if (r->first < 0) { r->first = l.s; r->at0 = l.at; }
        r->last = l.s; r->at = l.at; r->of = l.of; snprintf(r->say, sizeof r->say, "%s", l.text);
        int w = lf_p.w, x = l.x, y = l.y; while (x < w && lf_p.px[l.y * w + x] != LF_FRAME) x++; while (y > 0 && lf_p.px[y * w + l.x] != LF_FRAME) y--;
        r->right = x - l.x; r->top = l.y - y;
        usleep(150000);
    }
}
static int lf_same[2][2], lf_line;               /* where the first box had it, and the first line; the last one was a line */
static void lf_says(const char *what, const struct lf_run *r, int of, int *fails_)
{
    int fails = 0; char t[330], name[48];
    lf_line = r->looks > r->none && r->top < 9; snprintf(name, sizeof name, "%s%s", what, lf_line ? "-line" : "");
    snprintf(t, sizeof t, "TL %s: %d looks, %d without it, it rose %d times%s, measured again %d, %d:%02d to %d:%02d, the last '%s', %d from the right, %d from the top", name, r->looks, r->none, r->rose, r->up, r->again, r->first / 60, r->first % 60, r->last / 60, r->last % 60, r->say, r->right, r->top);
    MCHECK(r->looks > 0 && !r->none && !r->rose && r->first > 0 && r->of == of, t);
    int *same = lf_same[lf_line]; if (!same[0]) { same[0] = r->right; same[1] = r->top; }
    snprintf(t, sizeof t, "TL %s: at the same place as in the others", name); MCHECK(r->looks > r->none && r->right == same[0] && r->top == same[1], t);
    /* BACK ends it, so it has to say so (BUTTON-RULES 1) */
    snprintf(t, sizeof t, "TL %s: it names BACK", name); MCHECK(rb_there(&lf_p, "BACK: stop the test") || (!strcmp(what, "decktest-controls") && rb_there(&lf_p, "BACK: skip")), t);
    lf_pic(name); *fails_ += fails;
}
/* PUSH: the box becomes a line, or the line a box, and it says the same there */
static void lf_other(const char *name, struct lf_run *r, int ms, int *fails_)
{
    int fails = 0, was = lf_line, of = r->of; char t[100];
    tp_press(0x4206); usleep(500000); lf_watch(r, NULL, ms); lf_says(name, r, of, fails_);
    snprintf(t, sizeof t, "TL %s: PUSH, and the other form has it too", name); MCHECK(lf_line != was, t); *fails_ += fails;
}
static void lf_play(void) { for (int d = 0; d < 2; d++) sg_song(d, 18, 1, 290000); usleep(300000); }
static int lf_go(const char *row, const char *asks, const char *runs)          /* two songs play; from its card to where it runs */
{
    /* the log is emptied first: mr_read (harness_rows.c) stands still for good at a line over 700 letters, and Controls ends with one (FULLCHECK_KEYS_OPEN). Up to 3 tries: the bench may lose a turn */
    lf_play(); tp_clear(); for (int k = 0, ok = 0; k < 3 && !ok; k++) { ok = tp_page(row); mk_shut(); if (!ok) usleep(700000); }
    tp_clear();
    return tp_begin(row, 0) && (!asks || (tp_wait(asks, 20000) && (usleep(1200000), tp_press(0x4206) == 0))) && tp_wait(runs, 20000);
}
static void lf_stop(void) { for (int i = 0; i < 20; i++) { tp_press(0x4207); usleep(500000); if (!tp_threads() && !dt_ours() && ffb_var.xres != 660 && ffb_var.xres != 760 && i > 1) break; } tp_rest(); }

static int left_mode(void)
{
    struct lf_run r; int fails = 0; char t[200];
    /* the screen speed, the sound path: seconds only. They are the first that Run all does, too */
    MCHECK(lf_go("Sound path", NULL, "TESTS start Sound path"), "TL0 the sound path begins"); lf_watch(&r, "TESTS_RESULT Sound", 20000); lf_says("sound", &r, 0, &fails); lf_stop();
    MCHECK(lf_go("Screen speed", NULL, "TESTS start Screen speed"), "TL0 the screen speed begins"); lf_watch(&r, "TESTS_RESULT Screen", 20000); lf_says("screen", &r, 0, &fails); lf_stop();
    MCHECK(lf_go("Stick speed", NULL, "TESTS start Stick speed"), "TL0 the stick speed begins"); lf_watch(&r, "TESTS_RESULT Stick", 20000); if (r.looks) lf_says("stick", &r, 0, &fails); lf_stop();
    MCHECK(lf_go("Lights", NULL, "TESTS start Lights"), "TL0 the lights begin"); if (SG_LOG("TESTS_RESULT Lights: not tested")) printf("     INFO this bench has no lights\n"); else { lf_watch(&r, "TESTS lights lit", 6000); lf_says("lights", &r, 8, &fails); } lf_stop();

    MCHECK(lf_go("Headroom test", NULL, "HEADROOM run"), "TL1 the headroom test begins"); { lf_watch(&r, NULL, 4000); int of = r.of; lf_says("headroom", &r, of, &fails); int said = r.last; long t1 = jf_ms(); lf_other("headroom", &r, 2500, &fails); lf_watch(&r, "HEADROOM_RESULT", 60000); int took = (int)((jf_ms() - t1) / 1000);
      snprintf(t, sizeof t, "TL1b honest: it said %d s, it took %d s; %d screens", said, took, of); MCHECK(of > 5 && !r.none && !r.rose && r.last <= 3 && abs(said - took) <= 3 + said / 5, t); } lf_stop();

    MCHECK(lf_go("Performance profile", NULL, "PROFILE_STEP nr=1 "), "TL2 the profile begins"); lf_watch(&r, NULL, 2500); { int of = r.of; lf_says("profile", &r, of, &fails); lf_other("profile", &r, 2500, &fails); MCHECK(of > 7, "TL2b it says how many screens"); }
    sg_set(0, 0); usleep(2500000); { struct rb_left a, b; int x = lf_look(&a); usleep(2500000); int y = lf_look(&b); snprintf(t, sizeof t, "TL3 a deck stands: the clock stands too ('%s', '%s')", a.text, b.text); MCHECK(x && y && a.s == b.s && a.at == b.at && a.s > 0, t); lf_pic("profile-waits"); } lf_stop();

    MCHECK(lf_go("Deck test", "DECKTEST asks", "DECKTEST QUICK: starts"), "TL4 the deck test begins"); usleep(400000); lf_watch(&r, NULL, 1500); { int of = r.of; lf_says("decktest", &r, of, &fails); lf_other("decktest", &r, 1500, &fails); MCHECK(of >= 8, "TL4b it says how many parts"); }
    if (tp_wait("DECKTEST controls: one move at a time", 90000)) { usleep(800000); lf_watch(&r, NULL, 2000); lf_says("decktest-controls", &r, 7, &fails); MCHECK(strstr(r.say, "it waits 0:") != NULL, "TL4c a control has no end: how long it waits"); } else MCHECK(0, "TL4c the controls came");
    lf_stop(); lf_stop();

    MCHECK(lf_go("Controls", NULL, "FULLCHECK_START"), "TL5 Controls begins"); usleep(500000); lf_watch(&r, NULL, 1200); lf_says("controls", &r, 113, &fails); { int a = r.at; fc_tap(0x4101, 1); fc_tap(0x4102, 1); usleep(600000); lf_watch(&r, NULL, 900); snprintf(t, sizeof t, "TL5b two buttons more are done: %d, then %d; '%s'", a, r.at, r.say); MCHECK(r.at == a + 2 && strstr(r.say, "it waits "), t); } lf_stop();

    MCHECK(lf_go("Full hands-on", "FULLCHECK asks", "HEADROOM run"), "TL6 Full check begins"); usleep(500000); lf_watch(&r, NULL, 2500); lf_says("fullcheck-headroom", &r, 7, &fails); tp_press(0x4206);
    MCHECK(tp_wait("DECKTEST QUICK: starts", 20000), "TL6b the deck test in it"); usleep(500000); lf_watch(&r, NULL, 1500); lf_says("fullcheck-decks", &r, 7, &fails); tp_press(0x4206); usleep(900000); lf_watch(&r, NULL, 900); lf_says("fullcheck-keys", &r, 113, &fails); lf_stop();

    /* Run all: the time of all six, also in the older tests (note 18: there it was missing) */
    static const struct { const char *begins, *ends; int at; } A[] = { { "TESTS start all", "TESTS_RESULT Stick", 1 }, { "TESTS_RESULT Stick", "TESTS_RESULT Screen", 2 }, { "TESTS_RESULT Screen", "TESTS_RESULT Sound", 3 }, { "HEADROOM run", "TESTS_RESULT Headroom", 4 }, { "DECKTEST QUICK: starts", "TESTS_RESULT Deck", 5 } };
    MCHECK(lf_go("Full check, hands off", NULL, "TESTS start all"), "TL7 Run all begins"); int was = 0;
    for (int i = 0; i < 5; i++) {
        char n[32]; int ok = tp_wait(A[i].begins, 60000); if (i > 2) usleep(700000);
        lf_watch(&r, A[i].ends, i > 2 ? 4000 : 20000); if (!r.looks) continue;
        snprintf(n, sizeof n, "all-%d", i + 1); lf_says(n, &r, 6, &fails); snprintf(t, sizeof t, "TL7 %d of 6, and all of it is in the time: %d:%02d, before it %d:%02d", r.at0, r.first / 60, r.first % 60, was / 60, was % 60);
        MCHECK(ok && r.at0 == A[i].at && r.first > 60 && (!was || r.first <= was + 1), t); was = r.last;
    }
    MCHECK(tp_wait("PROFILE_STEP nr=1 ", 90000), "TL7b the profile, as the last"); lf_watch(&r, NULL, 2000); { int of = r.of; lf_says("all-6", &r, of, &fails); } lf_stop();

    /* the last lines of the log, kept on the screen: over CDJ View, which stays (800 wide it took the view's place) */
    lf_play(); SETKEY("view", "cdj view"); usleep(1500000); int view = cv_up(), page = tp_page("Live log"); mk_press(0x4206); mk_press(0x420e); mk_shut(); usleep(2500000);
    cv_snap(lf_two[0]); lf_p = (struct rb_pic){ lf_two[0], (int)ffb_var.xres, (int)ffb_var.yres }; int line = cv_up(); for (int x = 4; line && x < 796; x++) line = lf_two[0][414 * 800 + x] != 0; snprintf(t, sizeof t, "TL8 the live log's lines and CDJ View: the view before %d, the page %d, both up %d (plane %d x %d)", view, page, line, (int)ffb_var.xres, (int)ffb_var.yres);
    MCHECK(view && page && line, t); lf_pic("live-lines");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

/* ---- testends ---- */
static int lf_stick(const char *line)            /* it is in a log on the stick */
{
    char c[300]; snprintf(c, sizeof c, "cat " LF_STICK "/ExtendRR_LOG/saved_log-*.txt 2>/dev/null | grep -q -E -- '%s'", line);
    for (int i = 0; i < 120; i++) { if (system(c) == 0) return 1; usleep(100000); }
    return 0;
}
static int ends_mode(void)
{
    enum { BACK, ROW, MODS, USB };
    static const char *const WAY[] = { "BACK", "its setting", "All mods: OFF", "USB STOP" };
    static const struct { const char *row, *key, *asks, *runs, *name; int ways; } W[] = {
        { "Full hands-on", "fullcheck", "FULLCHECK asks", "HEADROOM run", "Full check", 15 }, { "Headroom test", "headroom", NULL, "HEADROOM run", "Headroom test", 7 }, { "Deck test", "decktest", "DECKTEST asks", "DECKTEST QUICK: starts", "Deck test", 7 },
        { "3 and 4 deck demo", "deckdemo", NULL, "DECKDEMO (starts|does not start)", "3 and 4 deck demo", 1 },       /* no engine for decks 3 and 4 in this bench: only that it says so. Its ends: harness_deckdemo.c */ { "Performance profile", "profile", NULL, "PROFILE_STEP nr=1 ", "Performance profile", 15 }, { "Screen speed", "tests", NULL, "TESTS start Screen speed", "Screen speed", 11 },
        { "Sound path", "tests", NULL, "TESTS start Sound path", "Sound path", 11 }, { "Controls", "fullcheck", NULL, "FULLCHECK_START", "Controls", 15 }, { "Full check, hands off", "tests", NULL, "TESTS start all", "Run all", 15 } };
    int fails = 0; char t[260], line[160];
    MCHECK(lf_go("Stick speed", NULL, "TESTS_RESULT Stick speed") && lf_stick("TEST_END Stick speed: done"), "TE0 one that comes to its end: TEST_END done, on the stick"); lf_stop();
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) for (int way = BACK; way <= USB; way++) {
        if (!(W[i].ways >> way & 1)) continue;
        if (system("rm -f " LF_STICK "/ExtendRR_LOG/saved_log-*.txt")) { }
        int ran = lf_go(W[i].row, W[i].asks, W[i].runs), late = 0; if (way != ROW || strcmp(W[i].key, "tests")) usleep(700000);      /* the small tests are over soon here */
        if (way == BACK) tp_press(0x4207); else if (way == USB) tp_press(0x8002); else if (way == MODS) SETKEY("mods", "off"); else SETKEY(W[i].key, "off");
        snprintf(line, sizeof line, "TEST_END %s: (stopped|ended|not started)", W[i].name);
        int said = tp_wait(line, 9000);
        if (way == USB) { usleep(3000000); late = system("ls " LF_STICK "/ExtendRR_LOG/saved_log-*.txt > /dev/null 2>&1") == 0; }     /* that stick may be pulled now */
        int there = lf_stick(line);
        snprintf(t, sizeof t, "TE %s, stopped by %s: began %d, one line says why %d (%d), it is on the stick %d%s", W[i].name, WAY[way], ran, said, tp_count(line), there, late ? ", TOO SOON" : "");
        MCHECK(ran && said && there && tp_count(line) == 1 && !late, t);
        snprintf(t, sizeof t, "grep -h 'TEST_END' /dev/shm/extendrr/extendrr.log | cut -c1-160 | sed 's/^/    | /'"); if (system(t)) { }
        if (way == MODS) { SETKEY("mods", "on"); usleep(900000); }
        lf_stop(); usleep(300000);
        if (way == ROW) { snprintf(t, sizeof t, "sed -i '/^%s /d' /dev/shm/extendrr/config", W[i].key); if (system(t)) { } usleep(900000); }      /* the same words again would be no change of the file (xrr_core.c) */
    }
    /* the stick with ExtendRR.txt was the one that went */
    MCHECK(lf_go("Sound path", NULL, "TESTS start Sound path"), "TE8 once more"); usleep(300000); tp_press(0x8002); if (system("mv " LF_STICK "/ExtendRR.txt " LF_STICK "/away.txt")) { }
    MCHECK(tp_wait("TESTS_SAVED NOT SAVED: insert the stick again", 12000), "TE9 USB STOP, and it is pulled: it says how the log gets there"); if (system("mv " LF_STICK "/away.txt " LF_STICK "/ExtendRR.txt")) { } lf_stop();
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
static int left_modes(const char *mode)
{
    dt_code(); sg_len[0] = sg_len[1] = 300 * 44100;
    if (sg_start(SG_BASE "fullcheck_scale = 200\ndecktest_scale = 60\n")) return 2;
    if (system("echo 'rrfx = on' > " LF_STICK "/ExtendRR.txt; head -c 1500000 /dev/urandom > " LF_STICK "/autoexec.bin")) return 2;
    dt_wav("/dev/shm/one.wav", 40); dt_wav("/dev/shm/two.wav", 40);      /* the files of the two songs: decks 3 and 4 play them too */
    return !strcmp(mode, "testleft") ? left_mode() : ends_mode();
}
