/* host_testpage_page_test.c -- ExtendRR: the Tests page, its cards, the boxes and the live log (src/mods/tests), drawn with the
 * menu's own parts in both sizes, by every key in any order. With TP_PICTURES=<folder> it writes each picture as a PPM.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
#include <stdarg.h>
#include <sys/stat.h>
#include "../src/ui/ui.h"
#include "../src/platform/input.h"
#include "../src/ask/settings.h"
#include "../src/ask/menu.h"
#include "../src/ask/page.h"
#include "../src/ask/look.h"
#include "../src/mods/menu/filled.h"
#include "../src/platform/decks.h"
#include "../src/platform/stockui.h"
#include "../src/mods/tests/songs.h"
#include "../src/mods/tests/tests.h"
#include "../src/ask/loglive.h"

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); } } while (0)
static long t_now = 100000;
long xrr_now_ms(void) { return t_now; }
void xrr_log(const char *f, ...) { (void)f; }
/* ---- the menu's table and the core, small ---- */
static const setting S_[] = {
    { "Tests", "Full check", "fullcheck", "off|run", "off", "fullcheck", "" }, { "Tests", "Performance profile", "profile", "off|run", "off", "profile", "" },
    { "Tests", "Headroom test", "headroom", "off|run", "off", "headroom", "" }, { "Tests", "Deck test", "decktest", "off|3 decks|4 decks", "off", "decktest", "" },
    { "Logs and tests", "Test mode", "test_profile", "standard|support|developer", "standard", NULL, "" },
};
static int t_prof = 2, t_next = 2, t_said, t_locked; static char t_text[104];       /* the test mode: on now, chosen; what the saver says */
int xrr_test_profile(void) { return t_prof; }
const char *xrr_test_profile_name(void) { return t_prof ? t_prof > 1 ? "developer" : "support" : "standard"; }
int xrr_left_out_key(const char *k) { return !strcmp(k, "fullcheck") && t_prof < 1; }
int savelog_line_said(char *o, size_t n) { snprintf(o, n, "%s", t_text); return t_said; }
int set_now(int i) { return i == 4 ? t_next : 0; }
const char *set_help(int i, char *o, size_t n) { (void)i; snprintf(o, n, "Settings are locked. To unlock: MENU > Safety > Lock settings, PUSH"); return o; }
static int t_terminal = 1, t_demo = 1, t_refused, t_nostart, t_debug; static char t_set[40];
int set_count(void) { return 5; }
const setting *set_at(int i) { return &S_[i]; }
int set_choices(int i) { if (i < 0) return 3; int n = 1; for (const char *c = S_[i].choices; *c; c++) n += *c == '|'; return n; }
void set_text(int i, int k, char *o, size_t n) { if (k < 0) k = i == 4 ? t_next : 0; const char *c = S_[i].choices; for (; k > 0; k--) c = strchr(c, '|') + 1; size_t l = strcspn(c, "|"); snprintf(o, n, "%.*s", (int)l, c); for (; *o; o++) if (*o >= 'a' && *o <= 'z') *o -= 32; }
int set_apply(int i, int k) { char v[24]; if (i == 4) { if (t_locked) return -1; t_next = k; } set_text(i, k, v, sizeof v); snprintf(t_set, sizeof t_set, "%s=%s", S_[i].key, v); return t_nostart ? -1 : 0; }
int set_page(const char *name) { return !strcmp(name, "Live log") ? 16 : !strcmp(name, "Look inside") ? 14 : !strcmp(name, "Terminal") && t_terminal ? 17 : 0; }
int xrr_module_switch(const char *n, int *on) { *on = 0; if (!strcmp(n, "deckdemo") && !t_demo) return -2; if (t_prof < 2 && (!strcmp(n, "decktest") || !strcmp(n, "deckdemo"))) return -2; if (t_prof < 1 && (!strcmp(n, "headroom") || !strcmp(n, "profile"))) return -2; return t_refused && !strcmp(n, "headroom") ? -1 : 0; }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d) { return !strcmp(k, "debug") ? t_debug : d; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; memset(o, 0, sizeof *o); *seen = 0; return 0; }
static int t_chip = 1;
int cs_offered(void) { return t_chip; }
int xrr_mods_on(void) { return 1; }
/* tests.c, small */
const char *const ts_name[TS_N] = { "Full check", "Headroom test", "Deck test", "3 and 4 deck demo", "Performance profile", "Stick speed", "Screen speed", "Sound path", "Lights", "Controls", "Screen work", "Graphics chip", "Find savings", "Injector audit", "Speed for stems", "Chip arithmetic" };
static struct ts_result t_res[TS_N]; static int t_started = -1, t_choice;
void ts_result(int t, struct ts_result *o) { *o = t_res[t]; }
int ts_start(int t, int c) { t_started = t; t_choice = c; return t_nostart ? -1 : 0; }
static int t_hard = 1; int ts_hard_minutes(void) { return t_hard ? 6 : 1; }
int ts_all_songs(void) { return t_prof > 0; }
int ts_all_count(void) { return 3 + (t_prof > 0 ? 2 : 0) + (t_prof > 1); }
int ts_all_minutes(void) { return t_prof ? t_prof > 1 ? 14 : 10 : 1; }
const char *ts_all_name(int whole) { return !t_prof ? "Quick check" : whole ? "Full check, hands off" : "Run all"; }
const char *ts_save_says(void) { return ""; }       /* tests_save.c is not in this test; Linux wants to know */
/* the box's surroundings */
static const rrp_view *t_view; static xrr_onkey_fn t_key; static int t_menu, t_msg, t_note; static const rrp_view *t_strip; static int t_other, t_monitor;      /* the place has another one; the monitor's strip is on */
int xrr_box(const rrp_view *v, int c) { t_view = v; if (v && c) v->render(); return v != NULL; }
int xrr_note(const rrp_view *v, int c) { t_strip = v; t_note++; if (v && c) v->render(); return v != NULL; }
int xrr_note_mine(const rrp_view *v) { (void)v; return !t_other; }
int xrr_monitor_strip(int on) { if (on >= 0) t_monitor = on; return t_monitor; }
int xrr_page_open(void) { return t_menu; }
int xrr_onkey_install(void) { return 0; }
void xrr_onkey_subscribe(xrr_onkey_fn f) { t_key = f; }
int rrp_stock_message(void) { return t_msg; }
const char *rrp_stock_elsewhere(void) { return NULL; }
/* the follower, small: a list of lines */
struct loglive { char t[400][300]; long n, polled; };
static struct loglive t_log; static int t_nolog, t_open_logs;
struct loglive *loglive_open(const char *w) { (void)w; if (t_nolog) return NULL; t_open_logs++; return &t_log; }
void loglive_close(struct loglive *l) { (void)l; t_open_logs--; }
int loglive_poll(struct loglive *l, long *behind) { int n = (int)(l->n - l->polled); l->polled = l->n; if (behind) *behind = 0; return n; }
void loglive_word(struct loglive *l, const char *w) { (void)w; long to = l->n, from = to > 100 ? to - 100 : 0; for (long i = from; i < to; i++) memcpy(l->t[l->n++ % 400], l->t[i % 400], 300); }      /* begins again, with new numbers */
long loglive_first(const struct loglive *l) { return l->n > 400 ? l->n - 399 : 1; }
long loglive_last(const struct loglive *l) { return l->n; }
const char *loglive_line(const struct loglive *l, long nr) { return nr < loglive_first(l) || nr > l->n ? "" : l->t[(nr - 1) % 400]; }
const char *loglive_split(const char *line, long *ms, long *tid) { long a = -1, b = -1; int n = 0; if (tid) *tid = -1; if (sscanf(line, "%ld tid=%ld %n", &a, &b, &n) >= 2) { *ms = a; return line + n; } *ms = -1; return line; }
static void logs(const char *t) { snprintf(t_log.t[t_log.n++ % 400], 300, "%ld tid=%d %s", 61000 + t_log.n * 730, 40, t); }


const menu_page xrr_eq_page, xrr_jog_page, xrr_look_page;        /* other files' pages */

/* ---- pictures ---- */
static uint16_t px[2][800 * 400];                /* the usual menu, and a wide one */
static void picture(const char *name, const uint16_t *p, int stride, int w, int h)
{
    const char *dir = getenv("TP_PICTURES"); char f[300];
    if (!dir) return;
    snprintf(f, sizeof f, "%s/%s.ppm", dir, name);
    FILE *o = fopen(f, "wb"); if (!o) return;
    fprintf(o, "P6 %d %d 255\n", w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint16_t c = p[y * stride + x]; fputc((c >> 11) * 255 / 31, o); fputc((c >> 5 & 63) * 255 / 63, o); fputc((c & 31) * 255 / 31, o); }
    fclose(o);
}
#define MARK 0x1234
static int draws(const char *name)               /* both sizes; 1 = it stayed inside its ground */
{
    int ok = 1;
    for (int k = 0; k < 2; k++) {
        int w = k ? 776 : 376, h = k ? 336 : 252, stride = k ? 800 : MENU_W, high = MENU_H; if (k) high = 400;
        for (int i = 0; i < 800 * 400; i++) px[k][i] = MARK;
        for (int y = 34; y < 34 + h; y++) for (int x = 12; x < 12 + w; x++) px[k][y * stride + x] = 0;
        filled_draw(px[k], stride, 12, 34, w, h, -1);
        for (int y = 0; y < high; y++) for (int x = 0; x < stride; x++) if ((y < 34 || y >= 34 + h || x < 4 || x >= 12 + w + 8) && px[k][y * stride + x] != MARK) ok = 0;
        if (name) { char n[80]; snprintf(n, sizeof n, "%s%s", name, k ? "-wide" : ""); for (int i = 0; i < 800 * 400; i++) if (px[k][i] == MARK) px[k][i] = 0x0841; picture(n, px[k], stride, k ? 800 : 400, k ? 384 : 300); }
    }
    return ok;
}
static const char *row(void) { return filled_row(); }
static int to(const char *name) { for (int w = 1; w >= -1; w -= 2) for (int i = 0; i < 30; i++) { if (!strcmp(row(), name)) return 1; filled_turn(w, 0); } return 0; }
static void said(int t, int g, const char *x) { t_res[t].grade = g; snprintf(t_res[t].text, sizeof t_res[t].text, "%s", x); }

static void the_page(void)
{
    static const char *const ALL[] = { "Quick check", "Full check, hands off", "Full hands-on", "Controls", "Hardware check", "One test at a time", "Live log", "Terminal", "Look inside" };
    static const char *const ONE[] = { "Stick speed", "Screen speed", "Sound path", "Lights", "Headroom test", "Deck test", "3 and 4 deck demo", "Performance profile", "Find savings", "Speed for stems", "Chip arithmetic", "Test mode" };
    int ok = 1, n = sizeof ALL / sizeof *ALL;
    filled_show(PG_TESTS);
    CHECK(filled(PG_TESTS) && !strcmp(row(), ALL[0]) && draws("list-new"), "G1 the list, nothing run yet: five choices, then one test at a time and the tools");
    for (int i = 0; i < n; i++) { ok &= !strcmp(row(), ALL[i]) && draws(NULL); filled_turn(1, 0); }
    CHECK(ok && !strcmp(row(), ALL[n - 1]), "G2 one line for each test in its order; it stops at the end"); filled_turn(-10, 0); filled_turn(-10, 0); filled_turn(-10, 0); filled_turn(-10, 0); filled_turn(-10, 0); filled_turn(-10, 0);
    CHECK(!strcmp(row(), ALL[0]), "G3 a quick turn goes three at a time, and stops at the first");
    said(TS_FULL, TG_OK, "11 good, 0 to look at, 0 not tested"); said(TS_HEADROOM, TG_LOOK, "the sound dropped out 2 times"); said(TS_DECKTEST, TG_OK, "3 decks: yes. 4 decks: only just"); said(TS_PROFILE, TG_OK, "Stock screen takes the most: 58 % of core 1"); said(TS_STICK, TG_OK, "USB 1 21.4 MB/s"); said(TS_SOUND, TG_NONE, "stopped");
    t_now += 1000; CHECK(filled_tick(t_now) == 1 && !filled_tick(t_now + 600), "G4 a result that comes is drawn, once"); t_now += 1000;
    CHECK(to("Controls") && draws("list"), "G5 with results");
    CHECK(to("Look inside") && draws("list-tools"), "G6 its end, the tools");
    /* cards */
    ok = 1; for (int i = 0; i < 5; i++) ok &= to(ALL[i]) && filled_push() == 1 && !strcmp(row(), "card 1") && draws(i == 1 ? "card-all" : i == 3 ? "card-controls" : i == 4 ? "card-hardware" : NULL) && filled_back() == 1 && !strcmp(row(), ALL[i]);
    CHECK(to("One test at a time") && filled_push() == 1 && !strcmp(row(), ONE[0]) && draws("one"), "G6b the second list, every test on its own");
    for (int i = 0; i < (int)(sizeof ONE / sizeof *ONE); i++) { ok &= !strcmp(row(), ONE[i]) && draws(NULL); if (strcmp(row(), ONE[i])) printf("     %s, not %s\n", row(), ONE[i]); filled_turn(1, 0); }
    CHECK(ok && filled_back() == 1 && !strcmp(row(), "One test at a time") && filled_push() == 1, "G6c in its order; BACK goes to the first list");
    for (int i = 0; i < 10; i++) ok &= to(ONE[i]) && filled_push() == 1 && !strcmp(row(), "card 1") && draws(i == 7 ? "card-profile" : i == 5 ? "card-decktest" : i == 9 ? "card-speed" : NULL) && filled_back() == 1 && !strcmp(row(), ONE[i]);
    CHECK(ok && t_started < 0, "G7 each opens its card, BACK closes it, nothing has begun"); CHECK(filled_back() == 1 && !filled_back(), "G8 BACK on the first list is the menu's"); CHECK(to("One test at a time") && filled_push() == 1, "G8b");
    CHECK(to("Deck test") && filled_push() == 1, "G9"); filled_turn(1, 0); CHECK(!strcmp(row(), "card 2"), "G10 its second way"); filled_turn(1, 0); CHECK(!strcmp(row(), "card 2") && draws("card-decktest-4"), "G11 there is no third");
    CHECK(filled_push() == PAGE_LEAVE && t_started == TS_DECKTEST && t_choice == 2, "G12 PUSH starts that one and leaves the menu");
    filled_show(-1); filled_show(PG_TESTS); CHECK(to("Full check, hands off") && filled_push() == 1 && filled_push() == PAGE_LEAVE && t_started == TS_ALL, "G13 all of them");
    CHECK(to("Quick check") && filled_push() == 1 && filled_push() == PAGE_LEAVE && t_started == TS_QUICK && to("Hardware check") && filled_push() == 1 && filled_push() == PAGE_LEAVE && t_started == TS_HARD, "G13b the quick ones, the hardware");
    CHECK(to("Look inside") && filled_push() == PAGE_GO(set_page("Look inside")), "G14 a tool: its page");
    to("One test at a time"); filled_push(); t_nostart = 1; CHECK(to("Stick speed") && filled_push() == 1 && filled_push() == 1 && draws("card-cannot"), "G15 it cannot start: the card says so, the menu stays"); t_nostart = 0; filled_back();
    t_refused = 1; t_started = -1; CHECK(to("Headroom test") && draws("list-refused") && filled_push() == 1 && draws("card-refused") && !filled_push() && t_started < 0, "G16 a test this player refused: said so, and it does not start"); t_refused = 0; filled_back();
    CHECK(to("3 and 4 deck demo"), "G16b"); t_demo = 0; CHECK(draws(NULL) && !to("3 and 4 deck demo"), "G16c"); filled_back(); to("Terminal"); t_terminal = 0; CHECK(draws(NULL) && strcmp(row(), "Terminal"), "G17 what is not in the build has no line, and the cursor moves to one that is"); CHECK(!to("Terminal"), "G18"); t_terminal = t_demo = 1;
    filled_show(-1); filled_show(PG_TESTS); to("One test at a time"); filled_push();
    CHECK(to("Chip arithmetic") && filled_push() == 1 && !strcmp(row(), "card 1") && draws("card-chip-info"), "G6d discovery is the first gate");
    filled_turn(1, 0); CHECK(!strcmp(row(), "card 2") && draws("card-chip-gemm"), "G6e checked GEMM is the second gate");
    filled_turn(1, 0); CHECK(!strcmp(row(), "card 3") && draws("card-chip-playing"), "G6f the two-deck gate is third");
    CHECK(filled_push() == PAGE_LEAVE && t_started == TS_CHIPSUM && t_choice == 3, "G6g starting the third card passes choice 3 to the worker");
    t_started = -1; filled_show(-1); filled_show(PG_TESTS);
}
static void the_modes(void)
{
    static const char *const STD[] = { "Quick check", "Controls", "One test at a time", "Live log", "Terminal", "Look inside" };
    static const char *const SUP[] = { "Quick check", "Full check, hands off", "Full hands-on", "Controls", "One test at a time", "Live log", "Terminal", "Look inside" };
    int ok;
    for (int m = 0; m < 2; m++) {
        const char *const *L = m ? SUP : STD; int n = m ? sizeof SUP / sizeof *SUP : sizeof STD / sizeof *STD;
        t_prof = t_next = m; filled_show(PG_TESTS); draws(NULL); t_hard = 0; for (int i = 0; i < 9; i++) filled_turn(-10, 0);
        ok = 1; for (int i = 0; i < n; i++) { ok &= !strcmp(row(), L[i]) && draws(NULL); if (strcmp(row(), L[i])) printf("     %s, not %s\n", row(), L[i]); filled_turn(1, 0); }
        CHECK(ok && !strcmp(row(), L[n - 1]), m ? "K2 support: without the deck test and what comes with it" : "K1 standard: the quick tests, no word of the others");
        CHECK(to("One test at a time") && filled_push() == 1 && to("Test mode") && draws(m ? "mode-list-support" : "mode-list-standard") && filled_back() == 1, "K3 the test mode is in the second list");
        CHECK(to(L[m]) && filled_push() == 1 && draws(m ? "mode-all-support" : "mode-all-standard") && filled_back() == 1, "K4 the card of all of them");
    }
    t_prof = t_next = 0; t_said = 0; filled_show(PG_TESTS); to("One test at a time"); filled_push(); to("Test mode"); CHECK(filled_push() == 1 && !strcmp(row(), "card 1") && draws("mode-card-standard"), "K5 its card opens on the one that is chosen");
    const char *w[3] = { NULL }; filled(PG_TESTS)->keys(w); CHECK(!strcmp(w[1], "save"), "K6 PUSH saves");
    filled_turn(1, 0); CHECK(draws("mode-card-support") && !strcmp(row(), "card 2") && t_next == 0, "K7 turning only looks"); filled_turn(1, 0); filled_turn(1, 0); CHECK(!strcmp(row(), "card 3") && draws("mode-card-developer"), "K8 three of them");
    t_started = -1; t_said = 1; snprintf(t_text, sizeof t_text, "Saving to ExtendRR.txt. Leave the stick in");
    CHECK(filled_push() == 1 && t_next == 2 && !strcmp(t_set, "test_profile=DEVELOPER") && t_started < 0 && draws("mode-saving"), "K9 PUSH: chosen, no test starts, the card stays");
    t_now += 1000; filled_tick(t_now); t_said = 3; snprintf(t_text, sizeof t_text, "Saved. Counts from the next power-on"); t_now += 1000; CHECK(filled_tick(t_now) == 1 && draws("mode-saved"), "K10 it is on the stick: drawn at once"); t_now += 1000; CHECK(!filled_tick(t_now), "K11 and only once");
    CHECK(filled_back() == 1 && !strcmp(row(), "Test mode") && draws("mode-list-chosen"), "K12 the line shows what comes");
    CHECK(!to("Deck test") && !to("Headroom test"), "K13 nothing else has changed before the next power-on");
    t_said = 4; t_next = 0; snprintf(t_text, sizeof t_text, "Not saved: ExtendRR.txt is full. Delete lines you do not need, on a computer"); to("Test mode"); filled_push(); CHECK(draws("mode-not-saved"), "K14 the longest reason fits"); filled_back();
    t_said = 0; t_locked = 1; filled_push(); filled_turn(1, 0); CHECK(filled_push() == 1 && t_next == 0 && draws("mode-locked"), "K15 Lock settings: nothing changes, and the card says why"); t_locked = 0; filled_back();
    t_prof = t_next = 2; t_hard = 1; filled_show(PG_TESTS); to("Full check, hands off");
}
static void the_log(void)
{
    static const char *const F[] = { "ALL", "WARNINGS", "PROCESSOR", "KEYS", "SOUND" };
    int ok = 1; const char *w[3];
    filled_show(PG_LIVE); CHECK(!strcmp(row(), "ALL") && draws("live-empty") && t_open_logs == 1, "V1 no line yet");
    for (int i = 0; i < 60; i++) { static const char *const L[] = { "CPU cpu0 idle 31 %, cpu1 idle 58 %", "SETTING view = cdj view (MODS menu)", "MENU_KEY id=0x4206 op=0", "WARN one thing is odd", "AUDIO 1398 writes a second, longest gap 1.6 ms", "PROFILE_STEP nr=3 name=\"CDJ VIEW STACKED\" s=8.0 busy0=71.2 user0=50.1 system0=12.0 irq0=3.1 soft0=1.0 busy1=44.0 user1=39.0 system1=4.0 irq1=0.0 soft1=0.1 mhz=996 switches=5210 interrupts=9022 wants=2.1 stuck=0.1", "MODULE thing REFUSED" }; logs(L[i % 7]); }
    t_now += 1000; CHECK(filled_tick(t_now) == 1 && draws("live"), "V2 lines come, and are drawn"); t_now += 100; CHECK(!filled_tick(t_now), "V3 nothing new: not drawn again");
    for (int i = 1; i < 5; i++) { filled_turn(1, 0); ok &= !strcmp(row(), F[i]) && draws(i == 1 ? "live-warnings" : i == 2 ? "live-processor" : NULL); } filled_turn(1, 0); CHECK(ok && !strcmp(row(), "SOUND"), "V4 five filters, it stops at the last");
    filled_turn(-1, 0); filled_turn(-1, 0); filled_turn(-1, 0); filled_turn(-1, 0); CHECK(filled_push() == 1 && !strcmp(row(), "paused") && draws(NULL), "V5 PUSH: pause"); filled_turn(-1, 0); filled_turn(-1, 0); CHECK(draws("live-paused"), "V6 back through it, the whole line below");
    for (int i = 0; i < 300; i++) logs("a new one"); t_now += 1000; filled_tick(t_now); ok = draws(NULL); for (int i = 0; i < 200; i++) filled_turn(-1, 0); ok &= draws(NULL); for (int i = 0; i < 400; i++) filled_turn(10, 0); CHECK(ok && draws(NULL), "V7 to both ends");
    CHECK(filled_back() == 1 && !strcmp(row(), "ALL") && !filled_back(), "V8 BACK goes on, the next one leaves");
    /* the lines that stay */
    ts_live_tick(); CHECK(!t_note, "V9 not asked for: nothing"); filled_deck(0); CHECK(draws("live-stays"), "V10 DECK 1/2"); filled_show(-1); CHECK(t_open_logs == 0, "V11 closed: the page gave its follower back");
    ts_live_tick(); CHECK(t_strip && t_open_logs == 1, "V12 the last lines stay"); CHECK(t_strip && t_strip->w < 800 && t_strip->x >= 0 && t_strip->x + t_strip->w <= 800 && t_strip->y + t_strip->h == 480, "V12b over CDJ View, not in its place"); if (t_strip) picture("strip", t_strip->px, t_strip->w, t_strip->w, t_strip->h); logs("one more"); ts_live_tick();
    filled_show(PG_LIVE); filled_deck(0); ts_live_tick(); CHECK(!t_strip && t_open_logs == 1, "V13 again: away"); filled_show(-1); CHECK(!t_open_logs, "V14 nothing is left open");
    /* one strip: the live monitor's goes when this one comes, and the other way round; and a place that another one has is left to it */
    t_monitor = 1; CHECK(ts_live_strip(1) == 1 && !t_monitor, "V17 the monitor's strip goes"); ts_live_tick(); CHECK(t_strip != NULL, "V18 this one is there");
    static const rrp_view OTHER; t_strip = &OTHER; t_other = 1; int notes = t_note; CHECK(!ts_live_strip(0) && ts_live_strip(-1) == 0, "V19 switched off from outside"); ts_live_tick(); CHECK(t_note == notes && t_strip == &OTHER && !t_open_logs, "V20 the place is another one's: left to it, the follower is closed"); t_other = 0; t_strip = NULL;
    t_nolog = 1; filled_show(PG_LIVE); CHECK(!strcmp(row(), "no log") && draws("live-none") && !filled_push(), "V15 no log: said so"); filled_turn(1, 0); filled_deck(0); ts_live_tick(); draws(NULL); filled_show(-1); t_nolog = 0;
    t_debug = 0; t_log.n = t_log.polled = 0; filled_show(PG_LIVE); for (int i = 0; i < 4; i++) filled_turn(1, 0); filled_turn(-1, 0); CHECK(!strcmp(row(), "KEYS") && draws("live-keys-off"), "V16 keys: says what has to be on"); (void)w; filled_show(-1);
}
static void the_box(void)
{
    struct ts_box b; int stops = 0; (void)stops;
    CHECK(!ts_box_init() && t_key, "B1 it hears the keys"); static const uint8_t K[40];
    memset(&b, 0, sizeof b); snprintf(b.title, sizeof b.title, "PERFORMANCE PROFILE"); snprintf(b.head, sizeof b.head, "Done"); b.head_look = TG_OK;
    static const char *const L[] = { "Stock screen takes the most: 58 % of core 1", "Tightest: core 1, 9 % free. CDJ VIEW VERTICAL", "Dearest view: VJ VIEW TERRAIN, core 2 at 71 %", "Sound: no gap. 640 of 1451 us a block, at worst 1010", "Processor speed: 996 MHz, constant", "Heaviest effect: PITCH, 212 us of a block", "Stick: USB 1 21.4 MB/s", "You opened a menu or a list: one part was measured again" };
    for (int i = 0; i < TB_LINES; i++) { b.line[i].look = i == 1 ? TG_LOOK : TG_OK; snprintf(b.line[i].text, sizeof b.line[i].text, "%s", L[i]); }
    snprintf(b.foot, sizeof b.foot, "SAVED TO USB: the log and profile-1.txt"); snprintf(b.push, sizeof b.push, "SMALL"); snprintf(b.back, sizeof b.back, "close");
    CHECK(ts_box(&b) && t_view, "B2 a full box"); picture("box-profile", t_view->px, t_view->w, t_view->w, t_view->h);
    {   /* what the songs need: in a question, and while it waits */
        struct so_say s = { .head = "PUSH starts two songs", .line = "No song plays. MASTER TEMPO comes on.", .push = "start two songs", .loud = 1 }; struct ts_box k = b, q;
        memset(&q, 0, sizeof q); snprintf(q.title, sizeof q.title, "PERFORMANCE PROFILE"); snprintf(q.head, sizeof q.head, "How much work is each screen? 5 min"); ts_songs_lines(&q, 0, &s); snprintf(q.line[3].text, sizeof q.line[3].text, "The screen changes during the test. Not during a set."); snprintf(q.push, sizeof q.push, "START"); snprintf(q.back, sizeof q.back, "not now");
        CHECK(ts_box(&q) && !strcmp(q.line[0].text, s.line) && !strcmp(q.line[1].text, s.head) && strstr(q.line[2].text, "The room hears them"), "B2b the question says how the decks are and what START does"); picture("box-songs-ask", t_view->px, t_view->w, t_view->w, t_view->h);
        memset(q.line, 0, sizeof q.line); ts_songs_box(&q, &s); snprintf(q.back, sizeof q.back, "stop"); CHECK(ts_box(&q) && !strcmp(q.push, "start two songs") && !strcmp(q.head, "PUSH starts two songs"), "B2c it waits: PUSH starts the songs"); picture("box-songs", t_view->px, t_view->w, t_view->w, t_view->h);
        memset(&q, 0, sizeof q); ts_songs_lines(&q, 0, NULL); CHECK(!strcmp(q.line[0].text, "Two songs play. Good.") && !q.line[2].text[0], "B2d two songs play"); ts_box(&k);
    }
    CHECK(t_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, K) == 1 && t_key(RRP_KEY_KNOB, 0, RRP_OP_UP, K) == 1 && ts_box_answer() == TA_PUSH && ts_box_answer() == TA_NONE, "B3 PUSH is its own, whole, and told once");
    CHECK(t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, K) == 1 && t_key(RRP_KEY_BACK, 0, RRP_OP_UP, K) == 1 && t_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, K) == 1 && t_key(RRP_KEY_KNOB, 0, RRP_OP_UP, K) == 1 && ts_box_answer() == TA_BACK, "B4 BACK, then PUSH: it stays BACK");
    CHECK(!t_key(RRP_KEY_KNOB, 0, RRP_OP_TURN, K) && !t_key(0x4101, 1, RRP_OP_DOWN, K), "B5 TURN and PLAY are the player's");
    t_menu = 1; CHECK(!t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, K), "B6 the menu is open: its keys"); t_menu = 0; t_key(RRP_KEY_BACK, 0, RRP_OP_UP, K);
    memset(&b, 0, sizeof b); b.small = 1; b.done = 70; b.of = 150; snprintf(b.head, sizeof b.head, "6 of 14: CDJ VIEW VERTICAL"); snprintf(b.left, sizeof b.left, "1:20"); snprintf(b.push, sizeof b.push, "BIG"); snprintf(b.back, sizeof b.back, "stop");
    CHECK(ts_box(&b), "B7 the line"); picture("line-profile", t_view->px, t_view->w, t_view->w, t_view->h);
    memset(&b, 0, sizeof b); b.small = 1; snprintf(b.head, sizeof b.head, "Stopped. SAVED TO USB"); CHECK(ts_box(&b) && !t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, K) && !t_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, K), "B8 a line that offers nothing takes no key");
    memset(&b, 0, sizeof b); memset(b.head, 'W', sizeof b.head - 1); memset(b.title, 'W', sizeof b.title - 1); for (int i = 0; i < TB_LINES; i++) memset(b.line[i].text, 'W', sizeof b.line[i].text - 1); memset(b.foot, 'W', sizeof b.foot - 1); memset(b.left, 'W', sizeof b.left - 1); memset(b.push, 'W', sizeof b.push - 1); memset(b.back, 'W', sizeof b.back - 1); b.done = 9; b.of = 3;
    ts_box(&b); b.small = 1; ts_box(&b); CHECK(1, "B9 the widest letters everywhere, more done than there is"); ts_box_end(); CHECK(!t_view && !t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, K), "B10 away: every key is the player's");
}
static void any_key(void)                        /* every key in any order, drawn after each: the memory checker looks on */
{
    int ok = 1; srand(9);
    for (int r = 0; r < 6000; r++) {
        int k = rand() % 12;
        if (k == 0) filled_show(rand() % 3 ? PG_TESTS : PG_LIVE); else if (k == 1) filled_show(-1); else if (k < 4) filled_push(); else if (k == 4) filled_back(); else if (k == 5) filled_deck(rand() & 1); else if (k == 6) { t_now += rand() % 900; filled_tick(t_now); ts_live_tick(); }
        else if (k == 7) logs(r % 3 ? "x \xc3\xa9\xff CPU " : ""); else if (k == 8) { t_terminal = rand() & 1; t_demo = rand() & 1; t_refused = rand() & 1; t_nostart = rand() & 1; said(rand() % TS_N, rand() % 3, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"); } else filled_turn(rand() % 2 ? 1 + rand() % 12 : -1 - rand() % 12, 0);
        if (r % 7 == 0) ok &= draws(NULL);
    }
    filled_show(-1); CHECK(ok, "A1 6,000 keys in any order: the picture stays inside its ground");
}
int main(void)
{
    the_page(); the_modes(); the_log(); the_box(); any_key();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
