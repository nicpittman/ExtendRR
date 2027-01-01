/* tests.c -- ExtendRR: every test there is, its last result, the small ones, and all of them one after the other (see tests.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   tests = off (default) / all / stick / screen / sound / lights, followed live. MODS menu > More > Tests starts them.
 *
 *   stick    how fast the sticks are read: Full check's reader (fullcheck/fc_stick.c)
 *   screen   15 s: how many pictures the player's screen and our view make, and how long one takes
 *   sound    30 s: every block of the sound is counted, and every gap between two of them. Nothing is heard of it
 *   lights   the four Color FX buttons light one after the other, and somebody says whether they did
 *   all      what needs no hands: these but for the lights, then the headroom test, the deck test and the performance profile, as many
 *            of them as the test mode has (core/features.c). With none of these three it is called Quick check, and needs no songs. The
 *            older tests hand over what they would show (fullcheck.h, the way Full check does it) and never ask. The two songs they
 *            need are started with the PUSH that starts it all, and kept going (songs.h)
 *
 * All of them only look. A test that ended writes a TESTS_RESULT line, and result and log go on the stick by themselves, once, at the
 * end. BACK stops at once. While the player says something or the DJ is in a list there is no box, and the test waits.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../decktest/decktest_box.h"
#include "../fullcheck/fullcheck.h"
#include "../headroom/headroom_box.h"
#include "../../ask/settings.h"
#include "../../ask/prof.h"
#include "../../ask/deck3.h"
#include "left.h"
#include "need.h"
#include "songs.h"
#include "../gfxtest/gfxtest.h"
#include "speed.h"
#include "chipsum.h"
#include "fingerprint.h"
#include "tests.h"
#include "../../core/features.h"

XRR_MAY_LACK(xrr_test_head);           /* core/features.h */

#define SCREEN_MS 15000
#define SOUND_MS  30000
#define OLDER_MS  45000                          /* and one that waits for its songs gets SO_NOBODY_MS */
#define SONGS     (SO_TWO | SO_MASTER)
#define BEGIN_MS  12000                          /* an older test that does not begin in this time will not */
#define ASK_MS    120000

#define PAGE_MS   3000                           /* what the page started has begun by then */
#define LIGHT_MS  1000
#define FULL_GAP  2400                           /* us between two blocks: as the deck test */

const char *const ts_name[TS_N] = { "Full check", "Headroom test", "Deck test", "3 and 4 deck demo", "Performance profile", "Stick speed", "Screen speed", "Sound path", "Lights", "Controls", "Screen work", "Graphics chip", "Find savings", "Injector audit", "Speed for stems", "Chip arithmetic" };
static const char *const g_key[TS_N] = { "fullcheck", "headroom", "decktest", "deckdemo", "profile", "tests", "tests", "tests", "tests", "fullcheck", "gfxtest", "gfxtest", "find_savings", "inject_audit", "tests", "tests" };

/* ---- the last results: written on the poll thread, read by the menu's ---- */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct ts_result g_res[TS_N];
static unsigned g_nr[TS_N];                      /* counts them */
static int g_page_at_on, g_page_test; static long g_page_at;
void ts_result(int test, struct ts_result *o) { pthread_mutex_lock(&g_mx); *o = g_res[test]; pthread_mutex_unlock(&g_mx); }
static unsigned results(int test) { pthread_mutex_lock(&g_mx); unsigned n = g_nr[test]; pthread_mutex_unlock(&g_mx); return n; }
static int g_lead;                               /* "all" is at work */
int xrr_tests_leads(void) { return __atomic_load_n(&g_lead, __ATOMIC_ACQUIRE); }
static int g_save;                               /* somebody is done: the log goes on the stick */
void xrr_tests_said(int test, int grade, const char *text, int saved)
{
    static const char *const WORD[] = { "not tested", "OK", "LOOK AT THIS" };
    if (test < 0 || test >= TS_N) return;
    pthread_mutex_lock(&g_mx);
    g_res[test].grade = grade; snprintf(g_res[test].text, sizeof g_res[test].text, "%s", text); g_nr[test]++;
    pthread_mutex_unlock(&g_mx);
    xrr_log("TESTS_RESULT %s: %s. %s", ts_name[test], WORD[grade], text);
    if (!saved && !xrr_tests_leads()) __atomic_store_n(&g_save, 1, __ATOMIC_RELEASE);
}


/* ---- what the page starts ---- */
static int g_chip_choice = 1;
static int page_request(int take, int test)
{
    pthread_mutex_lock(&g_mx);
    int yes = g_page_at_on && (test < 0 || test == g_page_test) && xrr_now_ms() - g_page_at < PAGE_MS;
    if (take && yes) g_page_at_on = 0;
    pthread_mutex_unlock(&g_mx);
    return yes;
}
int ts_from_page(int take) { return page_request(take, -1); }
int ts_from_audit_page(void) { return page_request(1, TS_INJECT); }
int ts_start(int test, int choice)               /* menu thread */
{
    static const char *const OWN[TS_N] = { [TS_STICK] = "stick", [TS_SCREEN] = "screen", [TS_SOUND] = "sound", [TS_LIGHTS] = "lights", [TS_CONTROLS] = "keys", [TS_SCREENWORK] = "screen", [TS_CHIP] = "chip", [TS_INJECT] = "run", [TS_STEMS] = "speed" };
    const char *key = test >= TS_N ? "tests" : g_key[test], *val = test == TS_ALL ? "all" : test == TS_QUICK ? "quick" : test == TS_HARD ? "hardware" : OWN[test];
    pthread_mutex_lock(&g_mx); g_page_at_on = 1; g_page_test = test; g_page_at = xrr_now_ms(); pthread_mutex_unlock(&g_mx);
    if ((test == TS_ALL && ts_all_songs()) || (test < TS_N && nd_test(test)->page)) so_page();            /* the others ask again, and say it there */
    if (test == TS_CHIPSUM) { g_chip_choice = choice; return xrr_cfg_set(key, "chip sums"); }
    if (val) return xrr_cfg_set(key, val);
    for (int i = 0; i < set_count(); i++) if (!strcmp(set_at(i)->key, key)) return set_apply(i, choice);
    return -1;
}

/* ---- one small test ---- */
static struct {
    int st, test, step, all, quick, sum, choice; long at, from; int usb;       /* all: more than one. quick: only the quick ones. sum: no test, what the hardware check found */
    struct xrr_prof_count p; int span;
    int i, waits, begun, small; unsigned was, has; long quiet;   /* "all": which one; it waits for songs; the older test has shown something. has: those of ORDER that are in it, a bit each */
    char doing[80]; int part, of, left; int reads;               /* what the older test says of itself; left: s, -1 = nothing yet */
} T;
enum { OFF, ASK, DECK3, SMALL, QUESTION, ALL, RESULT, STOPPED };        /* DECK3: it plays, and it has to be asked for (deck3.h) */
static int g_scale = 1000;                       /* bench: thousandths of every time */
static long D(long ms) { return ms * g_scale / 1000; }
static struct xrr_span g_had[SP_N];

static void closer(int on) { if (on != T.span) { xrr_span_use(on); T.span = on; } }        /* prof.c's and our hooks' clocks */
static const unsigned LIGHT[4] = { LED_CFX_DUBECHO, LED_CFX_PITCH, LED_CFX_NOISE, LED_CFX_FILTER };
static void lights(int one)                      /* only this one; -1 = all as the player has them */
{
    for (int i = 0; i < 4; i++) xrr_led_set(LIGHT[i], one < 0 ? XRR_LED_STOCK : i == one ? XRR_LED_ON : XRR_LED_DARK, 0, one < 0 ? 0 : D(LIGHT_MS) + 1500);
}
static void say(int test, int grade, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void say(int test, int grade, const char *fmt, ...)
{
    char t[72]; va_list a;
    va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    xrr_tests_said(test, grade, t, 1);           /* the end of it saves (over, all_over) */
}
static void measure_begins(long now)
{
    struct xrr_prof_fine f; struct xrr_span s[SP_N];
    closer(1);
    xrr_prof_count(&T.p); xrr_prof_fine(&f); xrr_span_take(s, g_had);
    T.from = now;
}
static int small_begins(int test, int choice, long now)      /* 0 = it runs; choice: of the test page's card */
{
    T.test = test; T.at = T.from = now; T.step = 0;
    switch (test) {
    case TS_STICK: if (fc_stick_start()) { say(test, TG_NONE, "the stick still does not answer"); return -1; } return 0;
    case TS_STEMS:
        xrr_prof_start(); measure_begins(now);
        if (!sp_start || sp_start(g_scale)) { closer(0); say(test, TG_NONE, "it cannot be measured here"); return -1; }
        return 0;
    case TS_CHIPSUM: {
        char t[72] = "it is not in this build";
        xrr_prof_start(); measure_begins(now);
        if (!cs_start || cs_start(now, choice - 2, t, sizeof t)) { closer(0); say(test, TG_NONE, "%s", t); return -1; }
        return 0; }
    case TS_SCREEN: case TS_SOUND:
        if (xrr_prof_start() && test == TS_SOUND) { say(test, TG_NONE, "the sound cannot be measured on this player"); return -1; }
        measure_begins(now);
        return 0;
    default:
        if (xrr_leds_install()) { say(test, TG_NONE, "the lights cannot be tested on this player"); return -1; }
        lights(0);
        return 0;
    }
}
void xrr_tests_ended(int test, const char *fmt, ...)
{
    char t[120]; va_list a;
    va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    if (fp_heat) fp_heat("after a test");
    xrr_log("TEST_END %s: %s", test >= 0 && test < TS_N ? ts_name[test] : test == TS_HARD ? "Hardware check" : T.quick ? "Quick check" : ts_all_name(0), t);
}

static void small_gives_back(void) { closer(0); if (sp_stop) sp_stop(); if (cs_stop && T.test == TS_CHIPSUM) cs_stop(); fc_stick_stop(); if (T.test == TS_LIGHTS) lights(-1); }
static void screen_done(long ms)
{
    struct xrr_prof_fine f; struct xrr_span s[SP_N];
    xrr_prof_fine(&f); xrr_span_take(s, g_had);
    unsigned fps = (unsigned)((uint64_t)f.pics * 10000 / (unsigned long)ms), mean = f.pics ? f.wall_us / f.pics / 1000 : 0, ours = (unsigned)((uint64_t)s[SP_DRAW].n * 10000 / (unsigned long)ms);
    xrr_log("TESTS_SCREEN player %u.%u a second, %u ms each, longest %u ms; ours %u.%u a second, drawing %u us, copying %u us, longest %u and %u", fps / 10, fps % 10, mean, (unsigned)(f.wall_longest / 1000), ours / 10, ours % 10,
            s[SP_DRAW].n ? s[SP_DRAW].us / s[SP_DRAW].n : 0, s[SP_COPY].n ? s[SP_COPY].us / s[SP_COPY].n : 0, s[SP_DRAW].longest, s[SP_COPY].longest);
    if (!f.pics) say(TS_SCREEN, TG_NONE, "the decks were not on the screen");
    else if (fps < 185) say(TS_SCREEN, TG_LOOK, "only %u.%u frames per second. Full speed is 20", fps / 10, fps % 10);      /* the player makes 19.9 */
    else say(TS_SCREEN, TG_OK, "%u.%u frames per second. That is full speed", fps / 10, fps % 10);
}
static void sound_done(void)
{
    struct xrr_prof_count p; struct xrr_prof_fine f;
    xrr_prof_count(&p); xrr_prof_fine(&f);
    unsigned n = p.writes - T.p.writes, drops = p.underruns - T.p.underruns;
    xrr_log("TESTS_SOUND %u writes, %u dropouts, longest between two %u us; a block takes %u us, at worst %u", n, drops, (unsigned)p.max_gap_us, f.blocks ? (unsigned)(f.us / f.blocks) : 0, (unsigned)f.longest_us);
    if (!n) say(TS_SOUND, TG_LOOK, "no sound arrived");
    else if (drops) say(TS_SOUND, TG_LOOK, "the sound dropped out %u time%s", drops, drops == 1 ? "" : "s");
    else if (p.max_gap_us > FULL_GAP) say(TS_SOUND, TG_LOOK, "no gap, but close: %u.%u ms between two blocks, a gap is 2.9", (unsigned)(p.max_gap_us / 1000), (unsigned)(p.max_gap_us / 100 % 10));
    else say(TS_SOUND, TG_OK, "no gap. The sound has %u %% to spare", 100 - (f.blocks ? (unsigned)(f.us / f.blocks * 100 / 1451) : 0));
}
static int small_runs(int waits, long now)       /* 1 = it is done and has said so; 2 = it has a question */
{
    struct fc_answer a;
    switch (T.test) {
    case TS_STICK:
        if (!fc_stick_done(&a)) return 0;
        say(TS_STICK, a.grade == FC_GOOD ? TG_OK : a.grade == FC_LOOK ? TG_LOOK : TG_NONE, "%s", a.text);
        return 1;
    case TS_STEMS: case TS_CHIPSUM: {
        struct xrr_prof_count p; char t[72]; int g;
        xrr_prof_count(&p); const unsigned drops = p.underruns - T.p.underruns;
        if (!(g = T.test == TS_STEMS ? sp_done(drops, t, sizeof t) : cs_done(now, drops, t, sizeof t))) return 0;
        closer(0); say(T.test, g - 1, "%s", t);
        return 1; }
    case TS_SCREEN: case TS_SOUND:
        if (waits && T.test == TS_SCREEN) { measure_begins(now); return 0; }     /* another screen is up: from the start again */
        if (now - T.from < D(T.test == TS_SCREEN ? SCREEN_MS : SOUND_MS)) return 0;
        if (T.test == TS_SCREEN) screen_done(now - T.from); else sound_done();
        closer(0);
        return 1;
    default:
        if (now - T.at >= D(LIGHT_MS)) { T.at = now; T.step++; lights(T.step < 8 ? T.step % 4 : -1); }
        return T.step < 8 ? 0 : 2;
    }
}

/* ---- "all" ---- */
static const uint8_t ORDER[] = { TS_STICK, TS_SCREEN, TS_SOUND, TS_HEADROOM, TS_DECKTEST, TS_PROFILE };
#define ALLS ((int)(sizeof ORDER / sizeof *ORDER))
static int older(int test) { return test == TS_HEADROOM || test == TS_DECKTEST || test == TS_PROFILE; }
static int is_off(const char *key) { char v[24]; return !xrr_cfg(key, v, sizeof v) || !strcmp(v, "off"); }
static struct hr_box g_hr_had;                   /* what the headroom test showed last: its result counts once */
int xrr_tests_headroom(const struct hr_box *b)   /* 0 = show it yourself; 1 = it is up; -1 = there is none, and a question means yes */
{
    char t[72];
    if (b && b->state == HR_RESULT) {            /* it says so with every look: once is enough */
        int least = b->idle[0] < b->idle[1] ? b->idle[0] : b->idle[1], again = g_hr_had.state == HR_RESULT;
        g_hr_had = *b;
        if (b->stopped) snprintf(t, sizeof t, "%s", b->stopped > 1 ? "it needs two songs that play" : "stopped before the end");
        else if (b->drops) snprintf(t, sizeof t, "the sound dropped out %d time%s", (int)b->drops, b->drops == 1 ? "" : "s");
        else if (b->cpu) snprintf(t, sizeof t, "%d %% of the processor and %d MB of memory are free", least, (int)b->mb);
        else snprintf(t, sizeof t, "cannot be measured here");
        if (!again) xrr_tests_said(TS_HEADROOM, b->stopped ? TG_NONE : b->drops || (b->cpu && least < 10) ? TG_LOOK : b->cpu ? TG_OK : TG_NONE, t, 0);
    } else if (b) g_hr_had = *b;                 /* a new run */
    if (!xrr_tests_leads()) return b && b->state == HR_ASK && ts_from_page(1) ? -1 : 0;
    if (!b || b->state == HR_ASK) return -1;
    T.begun = 1; T.part = b->at; T.of = b->of; T.left = b->left_s; snprintf(T.doing, sizeof T.doing, "%s", b->what);
    return 1;
}
int xrr_tests_decktest(const struct dt_show *d)
{
    static int said;
    if (d && d->state == DT_RESULT && !said) {
        char t[120], a[40], b[40], more[40] = ""; int x = d->is_long && d->decks == 4, w = d->extra[x].word, left, none, passed = dt_fair(d, x, a, sizeof a, &left);
        said = 1;
        dt_fair(d, 1, b, sizeof b, &none);
        if (w == DT_OPEN && passed && left != -1) snprintf(more, sizeof more, ", %s not tested", dt_left_say(left));
        if (d->is_long) snprintf(t, sizeof t, "%d decks for 20 minutes: %s", (int)d->decks, a);
        else if (snprintf(t, sizeof t, "3 decks: %s%s. 4 decks: %s", a, more, b) > 71) snprintf(t, sizeof t, "3 decks: %s. 4 decks: %s", a, b);
        xrr_tests_said(TS_DECKTEST, w == DT_JUST || w == DT_NO ? TG_LOOK : w == DT_YES || passed ? TG_OK : TG_NONE, t, 0);
    }
    if (d && d->state != DT_RESULT) said = 0;
    if (!xrr_tests_leads()) return 0;
    if (d && (d->state == DT_RUN || d->state == DT_GUIDE)) T.left = d->left_s;
    if (d && d->state == DT_RUN) { T.begun = 1; T.part = d->part; T.of = d->parts; snprintf(T.doing, sizeof T.doing, "%d decks, %s", (int)d->decks, d->text); }
    return d && d->state != DT_ASK ? 1 : -1;
}
static int there(int test) { int on; return !older(test) || (xrr_mods_on() && xrr_module_switch(g_key[test], &on) >= 0); }
static int in_it(int i, int quick) { return there(ORDER[i]) && !(quick && older(ORDER[i])); }
static int takes(int test)                       /* s, about: of the sticks 6, else the test's own word */
{
    switch (test) {
    case TS_STICK:    return 6;
    case TS_SCREEN:   return SCREEN_MS / 1000;
    case TS_SOUND:    return SOUND_MS / 1000;
    case TS_LIGHTS:   return 8 * LIGHT_MS / 1000;
    case TS_STEMS:    return SP_SECONDS;
    case TS_CHIPSUM:  return T.choice == 3 ? CS_PLAY_SECONDS : CS_SECONDS;
    case TS_HEADROOM: return xrr_headroom_takes ? xrr_headroom_takes() : 238;
    case TS_DECKTEST: return xrr_decktest_takes ? xrr_decktest_takes() : 192;
    default:          return pf_takes ? pf_takes(NULL) : 278;
    }
}
static int all_takes(int from, int quick) { int s = 0; for (int i = from; i < ALLS; i++) if (in_it(i, quick)) s += takes(ORDER[i]); return s; }
int ts_all_songs(void)                           /* one of the older ones is in this build and this test mode, whether it runs now or not */
{
    int on, n = 0;
    for (int i = 0; i < ALLS; i++) n += older(ORDER[i]) && xrr_module_switch(g_key[ORDER[i]], &on) != -2;
    return n > 0;
}
int ts_all_count(void) { int n = 0; for (int i = 0; i < ALLS; i++) n += there(ORDER[i]); return n; }
static int songs_in(void) { return !T.quick && ts_all_songs(); }                /* the ones that run now need two songs */
int ts_all_minutes(void) { int s = all_takes(0, 0) + 59; for (int i = 0; i < ALLS; i++) s += older(ORDER[i]) && there(ORDER[i]) ? 15 : 0; return s / 60; }      /* and a moment for the songs of each */
/* In the test mode standard there are only the quick ones, and that is no "all" */
const char *ts_all_name(int whole) { return !ts_all_songs() ? "Quick check" : whole ? "Full check, hands off" : "Run all"; }
static const char *name_now(int whole) { return T.sum ? "Hardware check" : T.quick ? "Quick check" : ts_all_name(whole); }
static int nth(int i, int *of) { int k = 0; *of = 0; for (int j = 0; j < ALLS; j++) if (T.has >> j & 1) { ++*of; if (j <= i) k++; } return k; }      /* which one of those that are in it */
static int one_left(long now)                    /* of the test that is at work: its own time, and what its songs still need */
{
    int all = takes(T.test);
    if (older(T.test)) return T.waits || T.left < 0 ? all + so_left_s(SO_TWO) : T.left;
    int went = T.test == TS_LIGHTS ? T.step : (int)((now - T.from) / g_scale);         /* g_scale: thousandths of a time, so ms / it = s */
    return all > went ? all - went : 0;
}
static void older_off(int test) { if (older(test) && !is_off(g_key[test])) xrr_cfg_set(g_key[test], "off"); }
/* The audit requires an explicit request from its own card while the freeze is under investigation. */
static const uint8_t HARD[] = { TS_CHIP, TS_SCREENWORK, TS_STEMS };
#define HARDS ((int)(sizeof HARD / sizeof *HARD))
static int hard_here(int test) { return test == TS_STEMS ? sp_start != NULL : xrr_gx_offered && xrr_gx_offered(); }
int ts_hard_minutes(void) { int s = 0; for (int i = 0; i < HARDS; i++) if (hard_here(HARD[i])) s += HARD[i] == TS_STEMS ? 15 : HARD[i] == TS_SCREENWORK ? 40 : 135; return (s + 59) / 60; }
static void next(int i, long now)                /* from this one on, the first that is in this build */
{
    for (; i < ALLS; i++) {
        int test = ORDER[i];
        T.i = i; T.waits = T.begun = 0; T.quiet = 0; T.was = results(test); T.doing[0] = 0; T.part = T.of = 0; T.left = -1; T.test = test; T.at = now;
        if (!older(test)) { if (!small_begins(test, 1, now)) return; continue; }
        if (!in_it(i, T.quick)) continue;
        T.waits = 1;
        return;
    }
    T.i = ALLS;
}
static void all_step(int waits, long now)
{
    int test = ORDER[T.i < ALLS ? T.i : 0];
    if (T.i >= ALLS) return;
    if (!older(test)) { if (small_runs(waits, now)) next(T.i + 1, now); return; }
    if (T.waits) {                               /* two songs first */
        if (waits) { T.at = now; return; }
        int two = so_need(2000) == 1;
        if (!two && now - T.at < D(SO_NOBODY_MS)) return;
        if (!two) { say(test, TG_NONE, "it needs two songs that play"); next(T.i + 1, now); T.at = now - D(SO_NOBODY_MS); return; }        /* the next one does not wait anew */
        T.waits = 0; T.at = now;
        xrr_cfg_set(g_key[test], test == TS_DECKTEST ? "4 decks" : "run");
        return;
    }
    if (results(test) != T.was) { if (!T.quiet) T.quiet = now; if (test != TS_PROFILE) older_off(test); if (now - T.quiet > 1000) next(T.i + 1, now); return; }        /* a moment, until it has put everything back */
    if (!is_off(g_key[test]) && (T.begun || test == TS_PROFILE || now - T.at < (D(SO_NOBODY_MS) > OLDER_MS ? D(SO_NOBODY_MS) : OLDER_MS))) { T.quiet = 0; return; }
    if (!T.quiet) T.quiet = now;                 /* it is off, or never began: its result may come a poll later */
    if (now - T.quiet > 1500) { older_off(test); say(test, TG_NONE, test == TS_DECKTEST && !T.begun ? "it needs two songs with Master Tempo on" : "it stopped before the end"); next(T.i + 1, now); }
}

/* ---- the box ---- */
static void which_decks(struct ts_box *b, int from, int of)          /* Speed for stems: what plays is what it measures, on decks 3 and 4 too */
{
    char t[SP_LINES][96]; const int n = sp_decks ? sp_decks(of, t) : 0;
    for (int i = 0; i < n && from + i < TB_LINES; i++) snprintf(b->line[from + i].text, sizeof b->line[0].text, "%s", t[i]);
}
static void box(long now)
{
    static const char *const SMALLS[TS_N] = { [TS_STICK] = "Reading the sticks", [TS_SCREEN] = "Counting the pictures", [TS_SOUND] = "Looking for gaps in the sound", [TS_LIGHTS] = "Watch the four COLOR FX buttons", [TS_STEMS] = "Counting what is to spare", [TS_CHIPSUM] = "The chip multiplies" };
    const uint8_t *in = T.sum ? HARD : ORDER; const int most = T.sum ? HARDS : ALLS;
    struct ts_box b; struct ts_result r; struct so_say s; static long lost;
    int left, k, of;
    if (T.st == ALL && T.i < ALLS && ORDER[T.i] == TS_PROFILE && !T.waits) return;       /* it has the box itself */
    memset(&b, 0, sizeof b);
    if (T.st == ALL || (T.st == RESULT && T.all)) {
        k = 0;
        for (int i = 0; i < most; i++) {
            ts_result(in[i], &r);
            if (i > T.i || (i == T.i && T.st == ALL) || !(T.has >> i & 1)) continue;
            b.line[k].look = r.grade == TG_NONE ? 0 : r.grade; snprintf(b.line[k++].text, sizeof b.line[0].text, "%s: %s", ts_name[in[i]], r.text);
        }
    }
    switch (T.st) {
    case ASK:
        snprintf(b.title, sizeof b.title, "TESTS");
        snprintf(b.head, sizeof b.head, "%s%s", T.all ? name_now(1) : ts_name[T.test], T.all ? "?" : "");
        if (T.all && songs_in()) { ts_songs_lines(&b, 0, so_say(&s, SONGS) ? &s : NULL); snprintf(b.line[3].text, sizeof b.line[3].text, "The screen will change."); snprintf(b.left, sizeof b.left, "about %d minutes", (all_takes(0, T.quick) + 30) / 60); }
        else if (T.all) { snprintf(b.line[0].text, sizeof b.line[0].text, "You do not hear it. You only wait."); snprintf(b.left, sizeof b.left, "about a minute"); }
        else snprintf(b.line[0].text, sizeof b.line[0].text, "You do not hear it.");
        snprintf(b.push, sizeof b.push, "start"); snprintf(b.back, sizeof b.back, "not now");
        break;
    case SMALL: case ALL:
        b.small = T.small; snprintf(b.back, sizeof b.back, "stop the test"); snprintf(b.push, sizeof b.push, b.small ? "big" : "small");
        if (T.st == ALL) snprintf(b.title, sizeof b.title, "%s: %s", name_now(0), ts_name[T.test]); else snprintf(b.title, sizeof b.title, "%s", ts_name[T.test]);
        left = one_left(now) + (T.st == ALL ? all_takes(T.i + 1, T.quick) : 0);
        b.of = T.st == ALL ? all_takes(0, T.quick) : takes(T.test); b.done = b.of > left ? b.of - left : 0;
        k = T.test == TS_LIGHTS ? T.step + 1 > 8 ? 8 : T.step + 1 : 0; of = T.test == TS_LIGHTS ? 8 : 0;
        if (T.st == ALL) k = nth(T.i, &of);
        ts_left(b.left, sizeof b.left, k, of, left, 0);
        if (T.st != ALL || !older(T.test) || !so_say(&s, SO_TWO)) lost = 0; else if (!lost) lost = now;
        if (T.waits || (lost && now - lost > 1000)) {            /* also in the middle of an older one: it waits, and begins that part again */
            left = (int)((D(SO_NOBODY_MS) - (now - T.at)) / 1000);
            if (lost) { b.small = 0; memset(b.line, 0, sizeof b.line); ts_songs_box(&b, &s); } else snprintf(b.head, sizeof b.head, "Starting");
            if (T.waits) snprintf(b.foot, sizeof b.foot, "No songs: this test is left out in %d:%02d.", left > 0 ? left / 60 : 0, left > 0 ? left % 60 : 0);
        } else if (older(T.test)) {
            if (T.of) snprintf(b.head, sizeof b.head, "%d of %d: %.50s", T.part, T.of, T.doing); else snprintf(b.head, sizeof b.head, "Starting");
        } else { snprintf(b.head, sizeof b.head, "%s", SMALLS[T.test]); if (T.test == TS_STEMS) which_decks(&b, 0, 0); }
        break;
    case QUESTION:
        snprintf(b.title, sizeof b.title, "LIGHTS");
        snprintf(b.head, sizeof b.head, "Did all four COLOR FX buttons light up?");
        snprintf(b.push, sizeof b.push, "yes"); snprintf(b.back, sizeof b.back, "no");
        break;
    case RESULT:
        snprintf(b.title, sizeof b.title, !T.all ? "TESTS: RESULT" : T.sum ? "HARDWARE CHECK: RESULT" : songs_in() ? "RUN ALL: RESULT" : "QUICK CHECK: RESULT"); b.head_look = TG_OK;
        if (T.all) { snprintf(b.head, sizeof b.head, "All tests done"); for (int i = 0; i < most; i++) if (T.has >> i & 1) { ts_result(in[i], &r); if (r.grade == TG_LOOK) b.head_look = TG_LOOK; } }
        else { ts_result(T.test, &r); snprintf(b.head, sizeof b.head, "%s: %s", ts_name[T.test], r.grade == TG_OK ? "OK" : r.grade == TG_LOOK ? "LOOK AT THIS" : "NOT TESTED"); b.head_look = r.grade; snprintf(b.line[0].text, sizeof b.line[0].text, "%s", r.text); if (b.line[0].text[0] >= 'a' && b.line[0].text[0] <= 'z') b.line[0].text[0] -= 32; }
        if (T.test == TS_STEMS && !T.all && r.grade != TG_NONE) which_decks(&b, 1, 1);
        ts_box_ends(&b, T.all && !T.sum && songs_in());
        break;
    case STOPPED: b.small = 1; snprintf(b.head, sizeof b.head, "Stopped. %.50s", ts_save_says()); break;      /* no key is taken */
    default: return;
    }
    if (ts_covered()) ts_box(NULL); else ts_box(&b);
}

/* ---- beginnings and ends ---- */
static int wanted(void)                          /* 0 off, else 1 + TS_, or 1 + TS_ALL */
{
    static const char *const W[] = { "all", "stick", "screen", "sound", "lights", "speed", "chip sums", "quick", "hardware" }; static const uint8_t IS[] = { TS_ALL, TS_STICK, TS_SCREEN, TS_SOUND, TS_LIGHTS, TS_STEMS, TS_CHIPSUM, TS_QUICK, TS_HARD };
    char v[16];
    if (!xrr_cfg("tests", v, sizeof v)) return 0;
    _Static_assert(sizeof W / sizeof *W == sizeof IS, "a word for each");
    for (int i = 0; i < (int)sizeof IS; i++) if (!strcmp(v, W[i])) return 1 + IS[i];
    return 0;
}
static void stop_now(void) { __atomic_store_n(&T.usb, 1, __ATOMIC_RELEASE); }        /* key thread: from here on "all" starts nothing new */
static void over(int how, long now)              /* how: RESULT, STOPPED or OFF */
{
    small_gives_back();
    __atomic_store_n(&g_lead, 0, __ATOMIC_RELEASE);
    ts_box_end();
    if (wanted()) xrr_cfg_set("tests", "off");
    T.st = how; T.at = now;
    if (how != OFF) ts_box_begin(TB_TESTS, NULL);
}
static void stopped(const char *why, int usb, long now)
{
    int left = one_left(now) + (T.st == ALL ? all_takes(T.i + 1, T.quick) : 0), of, k = nth(T.i, &of);
    if (T.st == ALL) { for (int i = 0; i < ALLS; i++) if (T.has >> i & 1) older_off(ORDER[i]); xrr_tests_ended(TS_ALL, "stopped %s at %s, %d of %d, %d:%02d were left", why, ts_name[T.test], k, of, left / 60, left % 60); }
    else { xrr_tests_said(T.test, TG_NONE, "stopped", 1); xrr_tests_ended(T.test, "stopped %s, %d:%02d were left", why, left / 60, left % 60); }
    over(STOPPED, now);
    if (usb) ts_save_later(); else ts_save(NULL, NULL);
}
static void finished(long now) { xrr_tests_ended(T.all ? TS_ALL : T.test, "done"); over(RESULT, now); ts_save(NULL, NULL); }
void ts_stop_all(void) { if (T.st == ALL) __atomic_store_n(&T.usb, 1, __ATOMIC_RELEASE); }
static void begin(long now)
{
    __atomic_store_n(&T.usb, 0, __ATOMIC_RELEASE); T.small = !T.all && T.test == TS_SCREEN;
    T.i = T.waits = T.step = 0; T.doing[0] = 0; T.from = now; T.st = T.all ? ALL : SMALL;
    T.has = 0; for (int i = 0; i < ALLS; i++) if (in_it(i, T.quick)) T.has |= 1u << i;
    ts_box_begin(TB_TESTS, stop_now); box(now);            /* up before anything begins: from here on BACK is the test's */
    if (xrr_test_head) xrr_log("TESTS_MODE %s", xrr_test_head());
    if (T.all && fp_write) fp_write();
    xrr_log("TESTS start %s", T.all ? songs_in() ? "all" : "quick check" : ts_name[T.test]);
    if (T.all) { __atomic_store_n(&g_lead, 1, __ATOMIC_RELEASE); next(0, now); return; }
    if (small_begins(T.test, T.choice, now)) finished(now);
}
static void deck3(int want, long now)            /* "all" has two tests that need the engine of Deck 3: one question for both, before anything begins */
{
    int go = !want ? T3_NOT : songs_in() ? t3_gate(T3_ALL) : T3_GO;      /* the quick ones leave Deck 3 alone */
    if (go == T3_WAIT) return;
    if (go == T3_NOT) { xrr_log("TESTS not started"); over(OFF, now); return; }
    if (songs_in()) so_page();               /* the songs come only now: the PUSH that began it all may be older than the question */
    begin(now);
}
/* ---- the hardware check: tests with boxes of their own, one after the other, each started as the page would. Its first one asks before anything begins ---- */
static struct { int on, i; unsigned was; long quiet; } C;
static void hard_from(int i, long now)
{
    for (C.quiet = 0; i < HARDS; i++) {
        if (!hard_here(HARD[i])) continue;
        C.i = i; C.was = results(HARD[i]); C.on = 1;
        if (!ts_start(HARD[i], 0)) return;
    }
    C.on = 0;
    if (!T.has) return;
    T.all = T.sum = 1; T.quick = 0; T.test = TS_STEMS; T.st = RESULT; T.at = now; ts_box_begin(TB_TESTS, NULL);
    xrr_tests_ended(TS_HARD, "done"); ts_save(NULL, NULL);
}
static void hard_step(long now)
{
    const int test = HARD[C.i]; struct ts_result r; char v[16] = "";
    if (!C.on) return;
    if (results(test) != C.was) {                /* its result is up; a moment later the next one */
        if (!C.quiet) C.quiet = now;
        if (now - C.quiet < D(2000)) return;
        ts_result(test, &r); T.has |= 1u << C.i;
        if (!strcmp(r.text, "stopped")) { C.on = 0; xrr_tests_ended(TS_HARD, "stopped at %s", ts_name[test]); return; }
        hard_from(C.i + 1, now);
        return;
    }
    if (xrr_cfg(g_key[test], v, sizeof v) && strcmp(v, "off") && strcmp(v, "on")) { C.quiet = 0; return; }        /* it asks, or it is at work */
    if (!C.quiet) C.quiet = now;
    if (now - C.quiet > 4000) { C.on = 0; xrr_tests_ended(TS_HARD, "not started, or stopped at %s", ts_name[test]); }        /* BACK at its question */
}
static void step(void)
{
    long now = xrr_now_ms();
    int want = wanted(), said;
    if (__atomic_exchange_n(&g_save, 0, __ATOMIC_ACQ_REL)) ts_save(NULL, NULL);
    int saving = ts_save_tick(now);
    ts_live_tick();
    static long first; if (!first) first = now ? now : 1; else if (first > 0 && now - first > 30000) { first = -1; if (fp_write && xrr_cfg_on("debug", 0)) fp_write(); }      /* once, when the start is over */

    if (want == 1 + TS_HARD) {
        xrr_cfg_set("tests", "off");
        if (!ts_from_page(1) || C.on || (T.st != OFF && T.st < RESULT)) { xrr_log("TESTS hardware: only from the Tests page, and not beside another test"); return; }
        if (T.st != OFF) { ts_box_end(); T.st = OFF; }
        T.has = 0; if (xrr_test_head) xrr_log("TESTS_MODE %s", xrr_test_head());
        xrr_log("TESTS start hardware"); if (fp_write) fp_write(); hard_from(0, now);
        return;
    }
    hard_step(now);
    if (T.st == OFF && !want) return;
    if (T.st == OFF || (T.st >= RESULT && want)) {
        T.quick = want == 1 + TS_QUICK; T.all = T.quick || want == 1 + TS_ALL; T.sum = 0; T.test = T.all ? ORDER[0] : want - 1; T.choice = T.test == TS_CHIPSUM ? g_chip_choice : 1; T.at = now;
        if (ts_from_page(1)) { if (T.all) T.st = DECK3; else { begin(now); return; } }
        else {
            if (!ts_box_free(TB_TESTS)) { T.st = OFF; return; }  /* the other one's box first */
            ts_box_begin(TB_TESTS, NULL); T.st = ASK;
        }
    }
    if (T.st == DECK3) { deck3(want, now); return; }
    if (T.st >= RESULT && ts_box_lost(TB_TESTS)) { if (ts_box_free(TB_TESTS)) ts_box_end(); T.st = OFF; return; }
    int away = ts_covered();
    said = ts_box_answer();
    if (T.st == SMALL || T.st == QUESTION || T.st == ALL) {
        const char *why = said >= TA_BACK && T.st != QUESTION ? said == TA_USB ? "by USB STOP" : "with BACK" : !want ? "by its setting" : rrp_computer_mode() == 1 ? "by computer mode" : T.st == ALL && !xrr_mods_on() ? "by All mods: OFF"
                        : T.st == ALL && __atomic_load_n(&T.usb, __ATOMIC_ACQUIRE) ? "with BACK or USB STOP" : NULL;
        if (why) { stopped(why, said == TA_USB, now); return; }
    }
    switch (T.st) {
    case ASK:
        if (away) T.at = now;
        if (!want || said >= TA_BACK) { over(OFF, now); return; }
        if (said == TA_PUSH) { if (T.all) { T.st = DECK3; deck3(want, now); } else begin(now); return; }
        break;
    case SMALL: {
        if (said == TA_PUSH) T.small = !T.small;
        int done = small_runs(away, now);
        if (done == 2) { T.st = QUESTION; T.at = now; ts_box_begin(TB_TESTS, NULL); xrr_log("TESTS lights lit: did they?"); }
        else if (done) finished(now);
        break;
    }
    case QUESTION:
        if (!said && now - T.at < ASK_MS) break;
        say(TS_LIGHTS, said == TA_PUSH ? TG_OK : said ? TG_LOOK : TG_NONE, "%s", said == TA_PUSH ? "all four lit up" : said ? "not all four lit up" : "nobody answered");
        finished(now);
        break;
    case ALL:
        if (said == TA_PUSH && !(older(T.test) && so_push())) T.small = !T.small;
        all_step(away, now);
        if (T.i >= ALLS) finished(now);
        break;
    case RESULT: if (said >= TA_PUSH) { over(OFF, now); return; } break;      /* no screen of ours goes by time */
    case STOPPED: if (saving) T.at = now; else if (now - T.at > 3000) { over(OFF, now); return; } break;
    default: break;
    }
    box(now);
}
static int tests_init(void)
{
    char v[8];
    if (ts_box_init()) { xrr_log("TESTS_REFUSED it could not hear the keys, so nobody could stop a test"); return -1; }
    if (xrr_cfg("tests_scale", v, sizeof v)) {    /* bench; by hand (glibc 2.13) */
        int m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 1000; c++) m = m * 10 + (*c - '0');
        if (m >= 20 && m <= 1000) g_scale = m;
    }
    return 0;
}
static int deck3_need(void)                      /* the deck test is the last one that needs it. The profile after it is measured with Deck 3 as it is set, but no song comes on it meanwhile */
{
    return T.st != ALL || T.i >= ALLS || !songs_in() ? T3_NONE : ORDER[T.i] == TS_PROFILE ? T3_QUIET : T3_ENGINE;
}
static void tests_poll(void) { step(); if (T.st != DECK3) t3_keep(T3_ALL, deck3_need()); so_hold(SO_ALL, (T.st == ALL && T.i < ALLS) || (T.st == ASK && T.all) ? songs_in() ? SONGS : 0 : 0); }     /* after BACK was heard */
const xrr_module xrr_mod_tests = { "tests", 0, tests_init, tests_poll, 1 };
