/* fullcheck.c -- ExtendRR: one button that tests the player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   fullcheck = off (default) / run / keys, followed live. MODS menu > More > Tests > Full check. It asks before it starts.
 *   keys: only the part with the keys; only the Tests page can start that one, for it takes every key at once.
 *
 *   In the test mode standard only `keys` is there (core/features.c); in support the deck test is left out.
 *
 *   by itself, about 10 minutes   the mods, the memory, the sticks, then the headroom test and the deck test as they are: they are
 *                                started through their own settings and hand over what they would show (fullcheck.h)
 *   with the DJ, about 2         every key, knob, fader and wheel in turn (fc_keys.h says what a key may still do then)
 *   the result                   a page in plain words, FULLCHECK_ lines, and a text file on the stick (menu/savelog.c)
 *   the log                      goes on the stick by itself at every end, also a stopped one, and the screen says so (save_ below)
 *
 * PUSH leaves out what is at work, BACK stops all of it. Stopped is stopped: from that key on every other key is the player's, the
 * two tests are switched off, the settings that were touched are back, and no page comes up. All mods off, a computer that takes
 * the keys and USB STOP do the same.
 *
 * The two songs: the PUSH that starts the check starts them too, and they are kept going until the keys' part (tests/songs.h). When there
 * are none it waits and says what to do, PUSH is then for them; after SO_NOBODY_MS it goes on without.
 *
 * While the player says something, or the DJ is in a list, there is no box and every key is the player's; then it goes on.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/meminfo.h"
#include "../../platform/stockui.h"
#include "../decks/xd_look.h"
#include "../decktest/decktest_box.h"
#include "../headroom/headroom_box.h"
#include "../../ui/say.h"
#include "../../ask/savelog.h"
#include "../../ask/prof.h"
#include "fc_box.h"
#include "fc_keys.h"
#include "../../ask/deck3.h"
#include "../tests/songs.h"
#include "../tests/tests.h"
#include "../../core/features.h"

XRR_MAY_LACK(xrr_test_profile);                /* core/features.h */
XRR_MAY_LACK(xrr_left_out_key);     /* "fullcheck": without support there is only the part with the keys */

#define STOPS_MS  4000                           /* Controls: so long the two decks have to stop. Then they are the DJ's again */
#define KEYS_MS   60000                          /* no key for so long: whoever pressed them is gone */
#define PAUSE_MS  300000                         /* the DJ stays in a list */

#define HOLD_MS   700
#define START_MS  10000                          /* a test that does not begin in this time will not */
#define KEYS_S    120
#define LATER_MS  6000
#define SAVE_MS   20000                          /* a stick that takes longer is said not to answer */
#define SAID_MS   3000                           /* the line after a stopped test */
#define SONGS_WANT (SO_TWO | SO_MASTER)
#define LOW_MB    40
#define LOW_IDLE  10                             /* % of a core in its busiest second */

enum { OFF, ASK, QUICK, ROOM, SONGS, DECKS, KEYS, RESULT, CLOSING };
static struct {
    int st, alone, counted, asked, hidden, only, gate;    /* alone: nobody brought songs for the part before; only: the keys and nothing else; gate: PUSH came, Deck 3 is asked for (ask/deck3.h) */
    long since, at, pause, active, computer_at;                    /* since: this part's start; at: the question's or the result's */
    int sum;                                     /* keys answered or left out, to see that somebody is there */
    int mb, mb_said;                             /* the least memory so far */
    int32_t deck[2];
    const char *end;
} F;
static struct fc_show S;
static struct fc_answer A[FR_N];
static int g_scale = 1000;                       /* bench: thousandths of the times it waits for somebody */

/* ---- what the two tests hand over, on this (the poll) thread ---- */
static struct hr_box g_hr;
static struct dt_show g_dt;
static int g_hr_new, g_dt_new;
int xrr_fullcheck_leads(void) { return F.st >= QUICK || (xrr_tests_leads && xrr_tests_leads()) || (ts_box_runs && ts_box_runs()); }      /* or a test of the Tests page: a result still up makes way */
int xrr_fullcheck_headroom(const struct hr_box *b)
{
    if (F.st < QUICK) return xrr_tests_headroom ? xrr_tests_headroom(b) : 0;
    if (!b || b->state == HR_ASK) return -1;
    g_hr = *b; g_hr_new = 1;
    return 1;
}
int xrr_fullcheck_decktest(const struct dt_show *d)
{
    if (F.st < QUICK) return xrr_tests_decktest ? xrr_tests_decktest(d) : 0;
    if (d) { g_dt = *d; g_dt_new = 1; }
    return d && d->state != DT_ASK ? 1 : -1;
}

/* ---- the keys: key thread ---- */
enum { TAKE_NONE, TAKE_TWO, TAKE_ALL };          /* PUSH and BACK; every key as in fc_keys.h */
enum { SAID_NOTHING, SAID_PUSH, SAID_LAST, SAID_BACK, SAID_USB, SAID_LEAVE };
static volatile int g_take, g_said, g_page, g_turns;       /* g_page: the result is up: a key that means something else closes it */
static volatile long g_push;                     /* since when PUSH is held, in the keys' part */
static volatile int g_asks, g_aim;               /* the key that is asked for; the one that was when PUSH went down: letting go must not leave out the next one */
/* an end is never forgotten for a later PUSH, and from that key on the others are the player's */
static void tell(int what) { if (what >= SAID_BACK) { g_said = what; g_take = TAKE_NONE; } else if (g_said < SAID_BACK) g_said = what; }
static void take(int mode) { if (g_said < SAID_BACK) g_take = mode; }                  /* poll thread */
static int fc_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int own[2];
    int mode = xrr_page_open() || (xrr_poll_lost && xrr_poll_lost("fullcheck")) ? TAKE_NONE : g_take, back = id == RRP_KEY_BACK, nav = back || (id == RRP_KEY_KNOB && op != RRP_OP_TURN), down = op == RRP_OP_DOWN;
    if (mode && down && back) {
        if (mode == TAKE_ALL && fk_asked(0) == fk_count() - 1) g_said = SAID_LAST;       /* the last one that waited: this is no stop */
        else tell(SAID_BACK);
    } else if (mode && down && nav) {
        if (mode == TAKE_ALL) { long now = xrr_now_ms(); g_aim = g_asks; g_push = now ? now : 1; } else tell(SAID_PUSH);
    } else if (nav && g_push && (op == RRP_OP_UP || op == RRP_OP_CANCEL)) {
        if (__atomic_exchange_n(&g_push, 0, __ATOMIC_ACQ_REL) && mode == TAKE_ALL) tell(SAID_PUSH);     /* the poll takes a long one away before */
    } else if (mode && down && id == RRP_KEY_USBSTOP) tell(SAID_USB);
    else if (mode && down && g_page && (rrp_close_key(id) || id == RRP_KEY_PLAY || id == RRP_KEY_CUE)) tell(SAID_LEAVE);
    if (mode == TAKE_ALL && id == RRP_KEY_KNOB && op == RRP_OP_TURN) { int by; memcpy(&by, key + 12, 4); __atomic_fetch_add(&g_turns, by > 0 ? 1 : by < 0 ? -1 : 0, __ATOMIC_RELAXED); }
    int kept = fk_event(mode == TAKE_ALL, id, ch, op, key);
    if (nav) kept |= rrp_press(&own[back], op, down && mode);
    return kept;
}

/* ---- the DJ's own settings, for afterwards ---- */
enum { O_DEMO, O_PRACTICE, O_VIEW, O_ROOM, OWNS };
static struct { const char *key, *def; char was[24]; int moved; } g_own[OWNS] = { { "demo", "off", "", 0 }, { "practice", "off", "", 0 }, { "view", "player", "", 0 }, { "headroom", "off", "", 0 } };
static void set(int i, const char *val)
{
    if (!g_own[i].moved && !xrr_cfg(g_own[i].key, g_own[i].was, sizeof g_own[i].was)) snprintf(g_own[i].was, sizeof g_own[i].was, "%s", g_own[i].def);
    if (!g_own[i].moved && !strcmp(g_own[i].was, val)) return;
    g_own[i].moved = 1;
    xrr_cfg_set(g_own[i].key, val);
}
static void own_back(int i) { if (g_own[i].moved) { xrr_cfg_set(g_own[i].key, g_own[i].was); g_own[i].moved = 0; } }
static int is(const char *key, const char *val, const char *def) { char v[16]; if (!xrr_cfg(key, v, sizeof v)) snprintf(v, sizeof v, "%s", def); return !strcmp(v, val); }
static int ended(const char *key, long now)       /* a test went off by itself; its result comes one poll later, if there is one */
{
    static long at;
    if (!is(key, "off", "off")) { at = 0; return 0; }
    if (!at) at = now;
    return now - at > 1000;
}
static int there(const char *module) { int on; return xrr_module_switch(module, &on) >= 0; }

/* ---- answers ---- */
static void say(int i) { xrr_log("FULLCHECK_RESULT %s: %s. %s", fc_name[i], fc_word[A[i].grade], A[i].text); }
#define GRADE(i, ...) do { fc_grade(&A[i], __VA_ARGS__); say(i); } while (0)
static void both(int grade, const char *why) { for (int i = FR_DECK3; i <= FR_DECK4; i++) if (!A[i].text[0]) GRADE(i, grade, "%s", why); }
static void mods(void)
{
    int on = 0, no = 0, st;
    char t[44] = "";
    for (int i = 0; i < xrr_module_count(); i++) {
        const char *n = xrr_module_state(i, &st);
        if (st >= 0) { on++; continue; }
        size_t at = strlen(t);
        no++; snprintf(t + at, sizeof t - at, "%s%s", at ? ", " : "", n);
    }
    if (no) GRADE(FR_MODS, FC_LOOK, "%d did not start: %s", no, t); else GRADE(FR_MODS, FC_GOOD, "all %d started", on);
}
static int memory_mb(void)
{
    char b[2048];
    int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    return (int)rrp_mem_left_mb(b, NULL);
}
static void memory(int mb)                       /* again when a test found less */
{
    if (mb <= 0 || (F.mb && mb >= F.mb)) return;
    F.mb = mb;
    fc_grade(&A[FR_MEMORY], mb < LOW_MB ? FC_LOOK : FC_GOOD, "%d MB free%s", mb, mb < LOW_MB ? ". That is little" : "");
}
static void sound(void)                          /* from the headroom test's result */
{
    int least = g_hr.idle[0] < g_hr.idle[1] ? g_hr.idle[0] : g_hr.idle[1];
    char t[40] = "";
    memory(g_hr.mb);
    if (g_hr.cpu) snprintf(t, sizeof t, "%d %% of the processor free", least);
    if (g_hr.drops) GRADE(FR_SOUND, FC_LOOK, "the sound dropped out %d time%s, %s", (int)g_hr.drops, g_hr.drops == 1 ? "" : "s", t);
    else if (g_hr.cpu && least < LOW_IDLE) GRADE(FR_SOUND, FC_LOOK, "%s%s", F.counted ? "no gap, only " : "only ", t);
    else if (!F.counted && !g_hr.cpu) GRADE(FR_SOUND, FC_OPEN, "it cannot be measured here");
    else GRADE(FR_SOUND, FC_GOOD, "%s%s%s", F.counted ? "no gap" : "gaps not counted", t[0] ? ", " : "", t);
}
static void decks(int n)                         /* from the deck test's: the first is known while the second is measured */
{
    for (int k = 0; k < n; k++) {
        if (A[FR_DECK3 + k].text[0]) continue;
        const char *why = g_dt.extra[k].why, *num = g_dt.extra[k].numbers, *mid = why[0] && num[0] ? ": " : "";
        int w = g_dt.extra[k].word;
        if (w == DT_YES) GRADE(FR_DECK3 + k, FC_GOOD, "yes, %s", num);
        else if (w == DT_JUST) GRADE(FR_DECK3 + k, FC_LOOK, "only just. %s%s%s", why, mid, num);
        else if (w == DT_NO) GRADE(FR_DECK3 + k, FC_LOOK, "no. %s", why);
        else {                                   /* what passed is said to have passed */
            char fair[40]; int left, got = dt_fair(&g_dt, k, fair, sizeof fair, &left);
            if (got && left != -1) GRADE(FR_DECK3 + k, FC_GOOD, "%s, %s not tested", fair, dt_left_say(left)); else if (got) GRADE(FR_DECK3 + k, FC_GOOD, "%s", fair); else GRADE(FR_DECK3 + k, FC_OPEN, "%s", why[0] ? why : "not tested");
        }
    }
}
static void keys_done(void)
{
    struct fk_sum s = fk_sum(-1);
    char t[700];
    if (!s.answered) GRADE(FR_KEYS, FC_OPEN, "%s", "no button was pressed");
    else if (s.answered == s.all) GRADE(FR_KEYS, FC_GOOD, "all %d answered", s.all);
    else GRADE(FR_KEYS, FC_LOOK, "%d of %d answered", s.answered, s.all);
    fk_missing(t, sizeof t);
    if (t[0] && s.answered) xrr_log("FULLCHECK_KEYS_OPEN %d skipped, %d not reached: %s", s.skipped, s.waits, t);
    fk_log();
}

/* The player says something, or the DJ is in a list. As in headroom.c: if its PLAY screen was never seen, only a message counts */
static int covered(void)
{
    static int known;
    int away = rrp_stock_elsewhere() != NULL;
    known |= !away;
    return rrp_stock_message() > 0 || (known && away);
}

/* ---- the log goes on the stick by itself, at every end, also a stopped one ----
 * All of it is in these three. THE JOIN: the one call that all tests share takes the place of what save_poll does with savelog_. */
enum { SAVE_NONE, SAVE_LATER, SAVE_FILE, SAVE_LOG, SAVE_BUSY, SAVE_SAID };
static struct { int st, usb, file; long at; char said[72]; } V;
static void save_says(const char *t, long now) { snprintf(V.said, sizeof V.said, "%s", t); V.st = SAVE_SAID; V.at = now; xrr_log("FULLCHECK_SAVED %s", t); }
/* usb: USB STOP was pressed, so its stick may go any moment: nothing is written for LATER_MS (tests_save.c says the same) */
static void save_later(long now) { V.st = SAVE_LATER; V.usb = 1; V.at = now; snprintf(V.said, sizeof V.said, "SAVING TO USB: leave the stick in"); }
/* text: the result, for a file of its own, or NULL */
static void save_start(const char *text, int usb, long now)
{
    V.file = text && !usb && !savelog_put("full_check", text);
    if (usb) { save_later(now); return; }
    V.st = V.file ? SAVE_FILE : SAVE_LOG; V.usb = 0; V.at = now;
    snprintf(V.said, sizeof V.said, "SAVING TO USB");
}
static void save_poll(long now)
{
    int st;
    char t[72];
    const char *file = savelog_put_said(&st), *log;
    if (V.st == SAVE_NONE) return;
    if (V.st == SAVE_LATER && now - V.at >= LATER_MS) { V.st = SAVE_LOG; V.at = now; }
    if (V.st == SAVE_FILE && st) V.st = SAVE_LOG;            /* one after the other: the log then says how the first went */
    if (V.st == SAVE_LOG) {
        if (!savelog_start()) V.st = SAVE_BUSY;
        else if (strcmp(savelog_text(), "SAVING")) save_says("NOT SAVED: try again in the menu", now);      /* else one is still at work: wait for it */
    } else if (V.st == SAVE_BUSY && strcmp(log = savelog_text(), "SAVING")) {
        snprintf(t, sizeof t, V.file && st == 1 ? "SAVED TO USB: the log and %s" : "SAVED TO USB%.0s", file);
        if (!strcmp(log, "SAVE")) V.said[0] = 0, V.st = SAVE_SAID, V.at = now;        /* the menu was opened in this moment and has cleared the answer: no guess */
        else save_says(!strcmp(log, "SAVED") ? t : !strcmp(log, "NO STICK") ? V.usb ? "NOT SAVED: insert the stick again" : "NOT SAVED: no stick with ExtendRR.txt" : "NOT SAVED: the stick is full or cannot be written", now);
    }
    if (V.st < SAVE_SAID && now - V.at > SAVE_MS) save_says("NOT SAVED: the stick does not answer", now);
    if (F.st != OFF && F.st != CLOSING) return;              /* the result page has it in its last line */
    if (V.st == SAVE_SAID && (now - V.at > SAID_MS || !V.said[0])) { V.st = SAVE_NONE; fc_box(NULL); return; }
    if (covered()) { fc_box(NULL); return; }
    memset(&S, 0, sizeof S);
    S.stage = FS_SAID; snprintf(S.saved, sizeof S.saved, "%s", V.said);
    fc_box(&S);                                              /* takes no key */
}

/* ---- beginnings and ends ---- */
static void part(int st, long now)
{
    int push = SAID_PUSH;                        /* meant for the part before; a BACK that came just now still counts */
    if (st == ASK || st == CLOSING) g_said = SAID_NOTHING; else __atomic_compare_exchange_n(&g_said, &push, SAID_NOTHING, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
    F.st = st; F.since = now; F.pause = 0; g_hr_new = g_dt_new = 0;
}
static void let_go(void)                         /* everything of the player's and of the other mods' is as it was */
{
    g_take = TAKE_NONE; g_page = 0; g_push = 0;
    fc_stick_stop();
    so_hold(SO_FULL, 0);
    if (F.st == ROOM && !is("headroom", "off", "off")) xrr_cfg_set("headroom", "off");       /* it puts its own screens back */
    if ((F.st == SONGS || F.st == DECKS) && !is("decktest", "off", "off")) xrr_cfg_set("decktest", "off");
    for (int i = 0; i < OWNS; i++) own_back(i);
}
static void over(long now)
{
    fc_box(NULL);
    if (!is("fullcheck", "off", "off")) xrr_cfg_set("fullcheck", "off");
    part(CLOSING, now);
}
static void count(const char *end)
{
    int n[3] = { 0, 0, 0 };
    for (int i = 0; i < FR_N; i++) n[A[i].grade]++;
    xrr_log("FULLCHECK_END %s: %d good, %d to look at, %d not tested", end, n[FC_GOOD], n[FC_LOOK], n[FC_OPEN]);
    if (xrr_tests_ended) xrr_tests_ended(F.only ? TS_CONTROLS : TS_FULL, "%s, %d of %d tested", end, F.only ? fk_sum(-1).answered : n[FC_GOOD] + n[FC_LOOK], F.only ? fk_count() : FR_N);
    if (!xrr_tests_said) return;
    char t[72];
    if (F.only) { xrr_tests_said(TS_CONTROLS, A[FR_KEYS].grade == FC_GOOD ? TG_OK : A[FR_KEYS].grade == FC_LOOK ? TG_LOOK : TG_NONE, A[FR_KEYS].text[0] ? A[FR_KEYS].text : end, 1); return; }
    snprintf(t, sizeof t, "%d good, %d to look at, %d not tested", n[FC_GOOD], n[FC_LOOK], n[FC_OPEN]);
    xrr_tests_said(TS_FULL, n[FC_LOOK] ? TG_LOOK : n[FC_GOOD] ? TG_OK : TG_NONE, t, 1);
}
static void stop(const char *why, int usb, long now)
{
    if (F.st == KEYS) keys_done();                /* what was answered so far is worth keeping */
    let_go(); count(why); over(now);
    save_start(NULL, usb, now);
}
static void page(const char *end, long now)      /* the result, and its file */
{
    char text[2600], all[900];
    if (F.st == KEYS) keys_done();
    let_go();
    for (int i = 0; i < FR_N; i++) if (!A[i].text[0]) GRADE(i, FC_OPEN, "%s", "stopped before this part");
    if (F.mb != F.mb_said) say(FR_MEMORY);
    count(end);
    all[0] = 0; if (A[FR_KEYS].grade == FC_LOOK) fk_missing(all, sizeof all);
    fc_text(text, sizeof text, A, end, all, "");
    memset(&S, 0, sizeof S);
    S.stage = FS_RESULT; memcpy(S.a, A, sizeof A); snprintf(S.end, sizeof S.end, "%s", strcmp(end, "done") ? end : "");
    if (all[0]) snprintf(S.missing, sizeof S.missing, "Not answered: %s", all);
    save_start(text, 0, now);
    F.at = now; part(RESULT, now);
    g_page = 1;
}
static void keys_begin(long now);
static void begin(long now)
{
    memset(A, 0, sizeof A); memset(&g_hr, 0, sizeof g_hr); memset(&g_dt, 0, sizeof g_dt);
    F.mb = F.alone = 0;
    xrr_log("FULLCHECK_START ExtendRR %s, All mods on", XRR_BUILD);
    set(O_DEMO, "off"); set(O_PRACTICE, "off");
    if (is("headroom", "run", "off")) xrr_cfg_set("headroom", "off");       /* one that runs by itself ends */
    if (!is("decktest", "off", "off")) xrr_cfg_set("decktest", "off");
    F.counted = xrr_prof_start() == 0;
    if (F.only) { for (int i = 0; i < FR_KEYS; i++) fc_grade(&A[i], FC_OPEN, "only the controls were tested"); keys_begin(now); return; }
    part(QUICK, now);
    mods();
    memory(memory_mb()); if ((F.mb_said = F.mb)) say(FR_MEMORY);
    if (fc_stick_start()) GRADE(FR_STICK, FC_OPEN, "%s", "the stick does not answer");
}
static void songs(void)                          /* are there two for the deck test? */
{
    struct xd_real r;
    for (int d = 0; d < 2; d++) {
        memset(&r, 0, sizeof r);
        xd_real_deck(d, &r);
        F.deck[d] = !r.loaded || !r.playing ? DT_SILENT : r.tempo < 0 ? DT_NO_TEMPO : DT_READY;
    }
}

/* ---- the parts ---- */
static void show_run(const char *doing, int waits, long now)
{
    static const int ROW[] = { [QUICK] = FR_STICK, [ROOM] = FR_SOUND, [SONGS] = FR_DECK3, [DECKS] = FR_DECK3 };
    const int LENGTH[] = { [QUICK] = 6, [ROOM] = there("headroom") && xrr_headroom_takes ? xrr_headroom_takes() : 0, [SONGS] = 0, [DECKS] = there("decktest") && xrr_decktest_takes ? xrr_decktest_takes() : 0, [KEYS] = KEYS_S };
    int all = 0, before = 0, len = LENGTH[F.st], left = F.st == QUICK ? len - (int)((now - F.since) / 1000) : F.st == ROOM && g_hr.all_s ? g_hr.left_s : F.st == DECKS ? g_dt.left_s : len + so_left_s(SO_TWO);
    int here = left < 0 ? len : left > len ? 0 : len - left;                /* the bar; what the songs need and what is done again is only in the time */
    for (int i = QUICK; i <= KEYS; i++) { all += LENGTH[i]; if (i < F.st) before += LENGTH[i]; }
    memset(&S, 0, sizeof S);
    S.stage = FS_RUN; S.part = ROW[F.st]; S.of = all; S.done = before + here; S.left_s = all - before - len + (left > 0 ? left : 0); S.songs = waits;
    if (F.st == DECKS && A[FR_DECK3].text[0]) S.part = FR_DECK4;
    S.deck[0] = F.deck[0]; S.deck[1] = F.deck[1];
    memcpy(S.a, A, sizeof A);
    snprintf(S.doing, sizeof S.doing, "%s", doing);
    struct so_say s;
    if (waits) { songs(); S.deck[0] = F.deck[0]; S.deck[1] = F.deck[1]; if (so_say(&s, SONGS_WANT)) { snprintf(S.doing, sizeof S.doing, "%s", s.head); snprintf(S.push, sizeof S.push, "%s", s.push); } }
    if (!F.hidden) fc_box(&S);
}
static void keys_begin(long now)
{
    set(O_VIEW, "player");
    fk_begin(); g_turns = 0; g_push = 0; F.asked = g_asks = g_aim = 0; F.sum = 0; F.active = now;
    part(KEYS, now);
}
static void quick(int skip, long now)
{
    if (!A[FR_STICK].text[0] && skip) { fc_stick_stop(); GRADE(FR_STICK, FC_OPEN, "%s", "skipped"); }
    if (!A[FR_STICK].text[0] && fc_stick_done(&A[FR_STICK])) say(FR_STICK);
    if (!A[FR_STICK].text[0]) { show_run("Reading the sticks", 0, now); return; }
    part(ROOM, now);
    if (!there("headroom")) { GRADE(FR_SOUND, FC_OPEN, "%s", "not in this version"); return; }
    set(O_ROOM, "run");
}
static void room(int skip, long now)
{
    char t[64];
    int end = A[FR_SOUND].text[0] != 0;
    if (!end && skip) { GRADE(FR_SOUND, FC_OPEN, "%s", "skipped"); end = 1; }
    if (!end && g_hr_new && g_hr.state == HR_RESULT) { if (g_hr.stopped) { F.alone = g_hr.stopped > 1; GRADE(FR_SOUND, FC_OPEN, "%s", F.alone ? "it needs two songs that play" : "it was stopped"); } else sound(); end = 1; }
    if (!end && ended("headroom", now)) { GRADE(FR_SOUND, FC_OPEN, "%s", "it was stopped"); end = 1; }
    if (!end && !g_hr_new && now - F.since > START_MS) { GRADE(FR_SOUND, FC_OPEN, "%s", "did not start"); end = 1; }
    if (end) {
        if (is("headroom", "run", "off")) xrr_cfg_set("headroom", "off");
        own_back(O_ROOM);
        part(SONGS, now);
        if (!there("decktest")) both(FC_OPEN, xrr_test_profile && xrr_test_profile() < 2 ? "only in the test mode DEVELOPER" : "not in this version"); else xrr_cfg_set("decktest", "4 decks");
        return;
    }
    memory(g_hr.mb);
    if (g_hr_new) snprintf(t, sizeof t, "Screen %d of %d: %s", (int)g_hr.at, (int)g_hr.of, g_hr.what); else snprintf(t, sizeof t, "Starting");
    show_run(t, g_hr_new && g_hr.head[0], now);
}
static void deck_part(int skip, long now)
{
    char t[96];
    long left = F.alone ? 0 : SO_NOBODY_MS * (long)g_scale / 1000 - (now - F.since);
    if (g_dt_new && g_dt.state == DT_RUN && F.st == SONGS) { part(DECKS, now); g_dt_new = 1; }
    if (g_dt_new && g_dt.state == DT_RESULT) decks(2);
    else if (skip) both(FC_OPEN, "skipped");
    else if (F.st == SONGS && left <= 0) both(FC_OPEN, F.deck[0] == DT_NO_TEMPO || F.deck[1] == DT_NO_TEMPO ? "MASTER TEMPO was off" : "it needs two songs that play");
    else if (ended("decktest", now)) both(FC_OPEN, "did not start");
    if (A[FR_DECK4].text[0]) { if (!is("decktest", "off", "off")) xrr_cfg_set("decktest", "off"); keys_begin(now); return; }
    if (F.st == SONGS) snprintf(t, sizeof t, "Hands off. The test continues automatically."); else snprintf(t, sizeof t, "3 and 4 decks: %s", g_dt.text);
    if (F.st == DECKS && g_dt.extra[0].word) decks(1);
    show_run(t, F.st == SONGS || g_dt.need[0], now);
}
static void keys(int said, long now)
{
    int turns = __atomic_exchange_n(&g_turns, 0, __ATOMIC_ACQ_REL), n = fk_count();
    long push = g_push;
    if (said == SAID_PUSH) fk_skip(g_aim);
    if (push && now - push >= HOLD_MS && __atomic_exchange_n(&g_push, 0, __ATOMIC_ACQ_REL)) fk_skip_page(fk_at(g_aim)->page);
    for (; turns > 0; turns--) { int i = fk_asked((F.asked + 1) % n); if (i >= 0) F.asked = i; }
    for (; turns < 0; turns++) for (int k = 1; k < n; k++) { int i = (F.asked + n - k) % n; if (i != n - 1 && fk_state(i) == FK_WAITS) { F.asked = i; break; } }
    struct fk_sum s = fk_sum(-1);
    if (s.answered + s.skipped != F.sum || push) { F.sum = s.answered + s.skipped; F.active = now; }
    int next = fk_state(F.asked) == FK_WAITS ? F.asked : fk_asked(F.asked);
    if (next < 0 || said == SAID_LAST) { page("done", now); return; }
    F.asked = g_asks = next;
    if (now - F.active > KEYS_MS * (long)g_scale / 1000) { page("nobody pressed a key any more", now); return; }
    memset(&S, 0, sizeof S);
    S.stage = FS_KEYS; S.asked = F.asked; S.page = fk_at(F.asked)->page; S.only = F.only; S.waits_s = (int)((KEYS_MS - (now - F.active) * 1000 / g_scale + 999) / 1000);
    for (int i = 0; i < n; i++) S.key[i] = (uint8_t)fk_state(i);
    fc_box(&S);
    take(TAKE_ALL);
}
static void ask(int said, long now)
{
    if (xrr_page_open()) F.at = now;             /* it is seen once the menu is closed */
    if (said == SAID_BACK || said == SAID_USB) { let_go(); xrr_log("FULLCHECK not started"); over(now); return; }
    if (said == SAID_PUSH) F.gate = 1;
    if (F.gate) {                                /* Deck 3 has the engine of two parts: one question for the whole check, before a song is touched */
        g_take = TAKE_NONE; fc_box(NULL);
        int go = t3_gate(T3_FULL);
        if (go == T3_NOT) { let_go(); xrr_log("FULLCHECK not started"); over(now); }
        if (go == T3_GO) { F.gate = 0; so_push(); begin(now); }
        return;
    }
    struct so_say s;
    memset(&S, 0, sizeof S);
    songs();
    if (so_say(&s, SONGS_WANT)) snprintf(S.doing, sizeof S.doing, "%s", s.head);
    S.stage = FS_ASK; S.deck[0] = F.deck[0]; S.deck[1] = F.deck[1];
    if (!fc_box(&S)) { let_go(); xrr_log("FULLCHECK not started: it needs the menu's place on the screen"); over(now); return; }
    take(TAKE_TWO);
}
static void result(int said, long now)
{
    if (said == SAID_USB && (V.st == SAVE_FILE || V.st == SAVE_LOG)) save_later(now);            /* what has not begun yet waits */
    if (said || rrp_stock_message() > 0) { g_page = 0; g_take = TAKE_NONE; over(now); return; }
    if (covered()) { g_take = TAKE_NONE; F.at = now; fc_box(NULL); return; }
    snprintf(S.saved, sizeof S.saved, "%s", V.said);
    if (!F.only) snprintf(S.deck3, sizeof S.deck3, "%s", t3_says());
    fc_box(&S);
    take(TAKE_TWO);
}
static int deck3_need(void)                      /* the headroom test and the deck test have its engine. While the keys are asked for, no song comes back on it */
{
    return F.only || F.st < QUICK || F.st > KEYS ? T3_NONE : F.st == KEYS ? T3_QUIET : T3_ENGINE;
}
static void step(void)
{
    long now = xrr_now_ms();
    int only = is("fullcheck", "keys", "off"), want = only || is("fullcheck", "run", "off"), said;
    save_poll(now);
    if (F.st == OFF && !want) { static int first = 1; if (first && fk_clean()) xrr_onkey_first(NULL); first = 0; return; }
    if (F.st == OFF && want && !only && xrr_left_out_key && xrr_left_out_key("fullcheck")) { xrr_log("FULLCHECK run: not in the test mode standard"); xrr_cfg_set("fullcheck", "off"); return; }
    if (F.st == OFF && only && !(ts_from_page && ts_from_page(1))) { xrr_log("FULLCHECK keys: only from the Tests page"); xrr_cfg_set("fullcheck", "off"); return; }
    if (F.st == OFF) { xrr_onkey_first(fc_key); F.at = now; F.only = only; part(ASK, now); if (only) begin(now); else xrr_log("FULLCHECK asks: PUSH starts the check, BACK does not"); }
    if (F.st == CLOSING) { if (now - F.since > 900) { F.st = OFF; if (fk_clean()) xrr_onkey_first(NULL); } return; }      /* until both tests have seen that they are off */
    said = __atomic_exchange_n(&g_said, SAID_NOTHING, __ATOMIC_ACQ_REL);
    if (now - F.computer_at > 1000) { F.computer_at = now; if (rrp_computer_mode() == 1) { if (F.st == ASK || F.st == RESULT) { let_go(); over(now); } else stop("stopped: a computer has the keys", 0, now); return; } }
    if (!xrr_mods_on()) { if (F.st == ASK || F.st == RESULT) { let_go(); over(now); } else stop("stopped: All mods are off", 0, now); return; }
    if (!want && F.st != RESULT) { stop("stopped: switched off", 0, now); return; }
    if (F.st == RESULT) { result(said, now); return; }
    if (F.st > ASK && (said == SAID_BACK || said == SAID_LEAVE)) { stop("stopped with BACK", 0, now); return; }
    if (F.st > ASK && said == SAID_USB) { stop("stopped: USB STOP", 1, now); return; }
    so_hold(SO_FULL, F.only ? F.st == KEYS && now - F.at < STOPS_MS ? SO_STILL : 0 : F.st >= ASK && F.st < KEYS ? SONGS_WANT : 0);        /* Controls: the page said that its PUSH stops both decks. After that they are the DJ's */
    if (said == SAID_PUSH && ((F.st == ROOM && g_hr.head[0]) || F.st == SONGS || (F.st == DECKS && g_dt.need[0])) && so_push()) said = SAID_NOTHING;       /* PUSH is for the songs */
    F.hidden = covered();
    if (F.hidden) {                              /* no box, and the keys are the player's, until it is back on its PLAY screen */
        g_take = TAKE_NONE; g_push = 0; said = SAID_NOTHING;
        fc_box(NULL);
        if (!F.pause) F.pause = now;
        if (now - F.pause > PAUSE_MS) { if (F.st == ASK) { let_go(); over(now); } else stop("stopped: the DJ was somewhere else", 0, now); return; }
        if (F.st == ASK) { F.at = now; return; }
        if (F.st == KEYS) { F.active = now; return; }
        if (F.st == SONGS || (F.st == ROOM && !g_hr_new)) F.since = now;         /* the DJ looks for the songs; the test waits as well */
    } else {
        F.pause = 0;
        if (F.st > ASK && F.st < KEYS) take(TAKE_TWO);
    }
    switch (F.st) {
    case ASK:   ask(said, now); break;
    case QUICK: quick(said == SAID_PUSH, now); break;
    case ROOM:  room(said == SAID_PUSH, now); break;
    case SONGS: case DECKS: deck_part(said == SAID_PUSH, now); break;
    case KEYS:  keys(said, now); break;
    default: break;
    }
}
static void fullcheck_poll(void) { step(); if (F.st != ASK) F.gate = 0; if (!F.gate) t3_keep(T3_FULL, deck3_need()); }
static int fullcheck_init(void)
{
    char v[8];
    if (xrr_onkey_install()) { xrr_log("FULLCHECK_REFUSED it could not hear the keys, so nobody could stop it"); return -1; }
    if (xrr_cfg("fullcheck_scale", v, sizeof v)) {           /* bench; parsed by hand (glibc 2.13) */
        int m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 1000; c++) m = m * 10 + (*c - '0');
        if (m >= 20 && m <= 1000) g_scale = m;
    }
    return 0;
}
const xrr_module xrr_mod_fullcheck = { "fullcheck", 0, fullcheck_init, fullcheck_poll, 1 };
