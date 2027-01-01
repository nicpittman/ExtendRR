/* headroom.c -- ExtendRR: how much of the processor and the memory is left for more.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   headroom = off (default) / log / run, followed live.
 *
 *   log   every 10 s (every 60 s after half an hour) one HEADROOM line. For a long run.
 *   run   2 to 4 minutes: the screen as it is, then every other screen in turn (TOUR), a line for each; then
 *         HEADROOM_RESULT with the least that was left, the settings as they were, and off again.
 *         With All mods off only the first: with and without them is what the mods cost.
 *         It asks first (PUSH starts, BACK does not), shows what it does and what is left now; PUSH makes the box one
 *         line and big again, BACK stops it (headroom_box.c). With menu = off there is no box: it starts at once.
 *         The result is always in the log. log is for ExtendRR.txt; the menu only has run.
 *
 * It only measures. It takes no processor time from anybody, asks for no memory to see how much there
 * is, and writes nothing but the log: /proc/stat, /proc/meminfo, and the watch-only counters of prof.c,
 * whose hooks go in the first time this is switched on. If they are refused, the rest is still measured.
 *
 * Its result goes to the stick by itself (menu/savenow.c), also when it is stopped halfway. It wants both decks playing: PUSH starts two
 * songs if there are none, they are kept going (tests/songs.h), and a screen during which one stopped is measured again.
 *
 * Of a line: idle is the part of a core that nobody used. Threads that only ever get what is left over (SCHED_IDLE: the library
 * reader and other background work of ours) do not count as use: any other work would get that time.
 * It is meant over the whole step and in its busiest second.
 * That second is what a new feature has to fit into. Memory: free, and what the system can also give back
 * (its file cache; not the RAM disk, which is counted in there too).
 */
#include "../../core/xrr.h"
#include "../../ui/say.h"
#include "../../ask/prof.h"
#include "../../platform/input.h"
#include "../../platform/meminfo.h"
#include "../../platform/decks.h"
#include "../../ask/savenow.h"
#include "headroom_box.h"
#include "../fullcheck/fullcheck.h"
#include "../tests/songs.h"
#include "../tests/tests.h"
#include "../../ask/deck3.h"
#include <dirent.h>
XRR_MAY_LACK(xrr_fullcheck_leads);      /* Full check runs this test: it saves, once, at its own end */
#if __has_include("../../platform/stockui.h")          /* CDJ View's */
#include "../../platform/stockui.h"
#define HAVE_STOCKUI
#endif

#define STEP_MS   15000
#define SETTLE_MS 2000                    /* after a change of screen: not measured */
#define SHOW_MS   20000                   /* the result, on the readout */
#define STOP_MS   4000                    /* "stopped", once it is known where the log went */
#define BOX_MS    300000                  /* a question or a result nobody answers goes away */
enum { OFF, LOG, RUN };

/* -------------------------------- measuring -------------------------------- */
struct ticks { unsigned long long tot[2], idle[2]; };
struct found { unsigned idle[2], least[2], secs, few; unsigned long mb_left, mb_free; };      /* %; the smallest of the step */
static struct { long ms, sec; struct xrr_prof_count p; struct ticks t, s; struct found f; } g_from;
static struct { int cpu, idle[2]; int mb; } g_live;     /* the last second, for the box */
static int g_counted;                     /* prof.c counts the audio writes */

/* Threads of the lowest class (SCHED_IDLE) only run when nobody else wants the core: their time is free time. They are looked for once a
 * step (it means reading every thread), and then only these are read. */
static struct { int n; long tid[8]; unsigned long long was[8], sum[2]; } g_low;
static int thread_stat(long tid, unsigned long long *used, int *core)      /* its class; -1 = it is gone */
{
    char b[700];
    snprintf(b, sizeof b, "/proc/self/task/%ld/stat", tid);
    int fd = open(b, O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    const char *p = strrchr(b, ')');
    unsigned long long f[42] = { 0 };
    if (!p) return -1;
    p++;
    for (int i = 3; i < 42 && *p; i++) { while (*p == ' ') p++; while (*p >= '0' && *p <= '9') f[i] = f[i] * 10 + (unsigned)(*p++ - '0'); while (*p && *p != ' ') p++; }
    *used = f[14] + f[15]; *core = f[39] == 1;
    return (int)f[41];
}
static void low_find(void)
{
    memset(&g_low, 0, sizeof g_low);
    DIR *d = opendir("/proc/self/task");
    for (struct dirent *e; d && g_low.n < 8 && (e = readdir(d));) {
        long tid = 0; int c;
        for (const char *p = e->d_name; *p >= '0' && *p <= '9'; p++) tid = tid * 10 + (*p - '0');
        if (tid && thread_stat(tid, &g_low.was[g_low.n], &c) == 5) g_low.tid[g_low.n++] = tid;
    }
    if (d) closedir(d);
}
static void low_add(void)
{
    for (int i = 0; i < g_low.n; i++) {
        unsigned long long t; int c;
        if (thread_stat(g_low.tid[i], &t, &c) != 5 || t < g_low.was[i]) continue;
        g_low.sum[c] += t - g_low.was[i]; g_low.was[i] = t;
    }
}
/* How many decks play now, and which: 1 / 0, -1 = the player does not say */
static int g_play[2] = { -1, -1 };
static void decks(void)
{
    for (int d = 0; d < 2; d++) { const int is = rrp_deck_plays(d); if (is != -1) g_play[d] = is < 0 ? -1 : is; }      /* a moment that cannot be read: as it was */
}
static int one_missing(void) { return !g_play[0] || !g_play[1]; }

static void cores(struct ticks *o)        /* /proc/stat */
{
    char b[1024];
    int fd = open("/proc/stat", O_RDONLY);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    memset(o, 0, sizeof *o);
    low_add();
    for (int c = 0; c < 2; c++) {
        char name[8];
        snprintf(name, sizeof name, "\ncpu%d ", c);
        const char *p = strstr(b, name);
        if (!p) continue;
        p += 6;
        for (int i = 0; i < 8; i++) {     /* user nice system idle iowait irq softirq steal */
            unsigned long long v = 0;
            while (*p == ' ') p++;
            while (*p >= '0' && *p <= '9') v = v * 10 + (unsigned)(*p++ - '0');
            o->tot[c] += v; if (i == 3 || i == 4) o->idle[c] += v;
        }
        o->idle[c] += g_low.sum[c];
    }
}
static unsigned idle_part(const struct ticks *a, const struct ticks *b, int c)
{
    unsigned p = b->tot[c] > a->tot[c] ? (unsigned)((b->idle[c] - a->idle[c]) * 100 / (b->tot[c] - a->tot[c])) : 0;
    return p > 100 ? 100 : p;             /* the two clocks tick apart */
}
/* What is left, as the menu's Info page says it: platform/meminfo.h */
static void memory(struct found *f)      /* also g_live.mb */
{
    char b[2048];
    int fd = open("/proc/meminfo", O_RDONLY);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    unsigned long fr, left = rrp_mem_left_mb(b, &fr);
    g_live.mb = (int)left;
    if (!f->mb_left || left < f->mb_left) { f->mb_left = left; f->mb_free = fr; }
}
static void begin(long now)
{
    memset(&g_from, 0, sizeof g_from);
    g_from.ms = g_from.sec = now;
    g_from.f.least[0] = g_from.f.least[1] = 100;
    xrr_prof_count(&g_from.p);
    low_find(); cores(&g_from.t); g_from.s = g_from.t;
}
static void second(long now)              /* about every second of a step */
{
    struct ticks t;
    if (now - g_from.sec < 1000) return;
    cores(&t);
    for (int c = 0; c < 2; c++) { unsigned p = idle_part(&g_from.s, &t, c); if (p < g_from.f.least[c]) g_from.f.least[c] = p; g_live.idle[c] = (int)p; }
    g_live.cpu = t.tot[0] > g_from.s.tot[0];
    memory(&g_from.f);
    g_from.f.secs++; if (one_missing()) g_from.f.few++;
    g_from.s = t; g_from.sec = now;
}
static unsigned g_drops;                  /* times the sound broke off, in all steps of this run */
static struct found end(const char *what, long now)
{
    struct xrr_prof_count p;
    struct ticks t;
    struct found *f = &g_from.f;
    char sound[120] = "audio not counted";
    long ms = now - g_from.ms > 0 ? now - g_from.ms : 1;
    xrr_prof_count(&p); cores(&t);
    for (int c = 0; c < 2; c++) f->idle[c] = idle_part(&g_from.t, &t, c);
    if (g_counted) {
        g_drops += p.underruns - g_from.p.underruns;
        unsigned fps = (unsigned)((p.play_frames - g_from.p.play_frames) * 10000ull / (unsigned long)ms);
        snprintf(sound, sizeof sound, "%u dropouts in %u audio writes, longest gap %u.%u ms; PLAY screen %u.%u pictures a second", p.underruns - g_from.p.underruns, p.writes - g_from.p.writes,
                 p.max_gap_us / 1000, p.max_gap_us / 100 % 10, fps / 10, fps % 10);
    }
    xrr_log("HEADROOM %s, %ld s: cpu0 idle %u %% (busiest second %u %%), cpu1 idle %u %% (%u %%); memory %lu MB left (%lu MB free, the rest is file cache); %s",
            what, ms / 1000, f->idle[0], f->least[0], f->idle[1], f->least[1], f->mb_left, f->mb_free, sound);
    if (f->few) xrr_log("HEADROOM_DECKS only %u of these %u s had both decks playing", f->secs - f->few, f->secs);
    return *f;
}

/* ------------------------------- the screens ------------------------------- */
enum { VIEW, LAYOUT, PICTURE, PRACTICE, OWNS };
static struct { const char *key, *def; char was[24]; int moved; } g_own[OWNS] = { { "view", "cdj view", "", 0 }, { "cdjview_layout", "stacked", "", 0 }, { "vj_picture", "aurora", "", 0 }, { "practice", "off", "", 0 } };      /* the DJ's own choices, for afterwards */
static const struct { const char *module, *view; int look; const char *val, *name; } TOUR[] = {      /* view = view, and that view's own setting = val */
#define CDJ_(v, n) { "cdjview", "cdj view", LAYOUT, v, "CDJ VIEW: " n }
#define VJ_(v, n)  { "visualiser", "vj view", PICTURE, v, "VJ VIEW: " n }
    { NULL, NULL, 0, "as set", "YOUR OWN SCREEN" }, CDJ_("stacked", "STACKED"), CDJ_("double", "DOUBLE"), CDJ_("single", "SINGLE"), CDJ_("vertical", "VERTICAL"), VJ_("aurora", "AURORA"), VJ_("lasers", "LASERS"), VJ_("pulsar", "PULSAR"),
    VJ_("kaleido", "KALEIDO"), VJ_("tunnel", "TUNNEL"), VJ_("terrain", "TERRAIN"), VJ_("swarm", "SWARM"), VJ_("ring", "RING"), VJ_("wormhole", "WORMHOLE"), VJ_("vortex", "VORTEX"), VJ_("julia", "FRACTAL"),
};
#define TOURS ((int)(sizeof TOUR / sizeof *TOUR))
static void own_back(void)
{
    for (int i = 0; i < OWNS; i++) if (g_own[i].moved) { xrr_cfg_set(g_own[i].key, g_own[i].was); g_own[i].moved = 0; }
}
static void set(int i, const char *val)
{
    if (!g_own[i].moved && !xrr_cfg(g_own[i].key, g_own[i].was, sizeof g_own[i].was)) snprintf(g_own[i].was, sizeof g_own[i].was, "%s", g_own[i].def);
    g_own[i].moved = 1;
    xrr_cfg_set(g_own[i].key, val);
}
static void no_practice(void)                            /* it has a box of its own, on the same plane, and its cover would be measured */
{
    char v[8];
    if (xrr_cfg("practice", v, sizeof v) && strcmp(v, "off")) set(PRACTICE, "off");
}
/* The player says something, or the DJ is in a list: no box over it, PUSH and BACK are the player's, and the test waits.
 * If the PLAY screen was never seen, ExtendRR may not know this player's screens: then only a message counts. */
static int covered(void)
{
#ifdef HAVE_STOCKUI
    static int known;
    int away = rrp_stock_elsewhere() != NULL;
    known |= !away;
    return rrp_stock_message() > 0 || (known && away);
#else
    return 0;
#endif
}

/* ------------------------------- the setting ------------------------------- */
static int g_mode, g_at, g_step_ms = STEP_MS;
static long g_since, g_start, g_said, g_shown_until;     /* g_start: a step is measured from here */
static long g_alone;                                     /* since when it waits for two songs that play, 0 = it does not */
static int g_holes;                                      /* looks in a row at a deck that stands */
static struct found g_least;                             /* of all steps */
static char g_tight[2][40];                              /* the screen that left the least on each core */
static int g_worst[2];                                   /* and its place in TOUR */
static int g_ask, g_done, g_small;                       /* the box: a question, a result (2 = it was stopped); it is one line */
static int g_deck3, g_pushed;                            /* PUSH came: it waits until Deck 3 is off (ask/deck3.h); the songs were asked for with it */
static long g_box_at;                                    /* since when */
static int g_mods;                                       /* All mods, when the test began */
static volatile int g_box_up, g_answer;                  /* PUSH or BACK is ours while it is up; which one came */
static int setting(void)
{
    char v[16];
    if (!xrr_cfg("headroom", v, sizeof v)) return OFF;
    return !strcmp(v, "run") ? RUN : !strcmp(v, "log") || xrr_cfg_on("headroom", 0) ? LOG : OFF;
}
static void keep(void) { if (!(xrr_fullcheck_leads && xrr_fullcheck_leads())) xrr_save_now("HEADROOM"); }      /* what was measured, to the stick */
static void say(long now, const char *t) { if (now - g_said >= 500) { xrr_say(t); g_said = now; } }
static int here(int i) { int on; return !i || (xrr_cfg_on("mods", 1) && xrr_module_switch(TOUR[i].module, &on) >= 0); }
static int settle(void) { return (int)(SETTLE_MS * (long)g_step_ms / STEP_MS); }
static void place(int *at, int *of) { *at = *of = 0; for (int i = 0; i < TOURS; i++) if (here(i)) { ++*of; if (i <= g_at) *at = *of; } }          /* the at-th of of screens */
int xrr_headroom_takes(void) { int at, of; place(&at, &of); return (int)((long)of * (g_step_ms + settle()) / 1000); }
static const char *named(char *t, size_t cap) { if (TOUR[g_at].view) snprintf(t, cap, "%s = %s", TOUR[g_at].view, TOUR[g_at].val); else snprintf(t, cap, "%s", TOUR[g_at].val); return t; }
/* The one line that says how it ended, and before it what this screen has so far */
static void ended(const char *why, long now)
{
    int at, of; char t[40], w[64];
    place(&at, &of);
    if (g_at < TOURS && g_from.ms && g_from.f.secs) { snprintf(w, sizeof w, "%s, cut short", named(t, sizeof t)); end(w, now); g_from.ms = 0; }
    if (xrr_tests_ended) { if (g_at < TOURS) xrr_tests_ended(TS_HEADROOM, "%s, at screen %d of %d", why, at, of); else xrr_tests_ended(TS_HEADROOM, "%s, %d screens", why, of); }
}
static void screen(int i, long now)                      /* from i on, the first one that runs in this build; none left: the result */
{
    while (i < TOURS && !here(i)) i++;
    g_at = i;
    if (i < TOURS) { if (i) { set(TOUR[i].look, TOUR[i].val); set(VIEW, TOUR[i].view); } g_start = now + settle(); g_from.ms = 0; return; }
    own_back();
    xrr_log("HEADROOM_RESULT left at the busiest second: cpu0 %u %% (%s), cpu1 %u %% (%s); memory %lu MB left (%lu MB free, the rest is file cache); dropouts %d",
            g_least.least[0], g_tight[0], g_least.least[1], g_tight[1], g_least.mb_left, g_least.mb_free, g_counted ? (int)g_drops : -1);

    xrr_cfg_set("headroom", "off");
    g_mode = OFF; g_shown_until = now + SHOW_MS; g_done = 1; g_box_at = now; g_answer = 0;
    ended("done", now); keep();
}
/* the box, from what is known now; 0 = there is none */
static int box(long now)
{
    struct hr_box b; struct so_say s;
    int n, at, each = g_step_ms + settle();
    memset(&b, 0, sizeof b);
    place(&at, &n);
    for (int c = 0; c < 2; c++) b.play[c] = g_play[c];
    if (g_done) { snprintf(b.saved, sizeof b.saved, "%s", xrr_save_said()); snprintf(b.deck3, sizeof b.deck3, "%s", t3_says()); b.stopped = g_done == 2 ? 1 + (g_alone != 0) : 0; }
    if ((g_ask || (!g_done && g_alone && now - g_alone > 700)) && so_say(&s, SO_TWO)) { snprintf(b.head, sizeof b.head, "%s", s.head); snprintf(b.line, sizeof b.line, "%s", s.line); snprintf(b.push, sizeof b.push, "%s", s.push); b.loud = s.loud; }
    b.state = g_ask ? HR_ASK : g_done ? HR_RESULT : HR_RUN; b.small = !g_ask && !g_done && g_small && !b.head[0];
    if (g_ask) { int m = (n * each + 30000) / 60000; b.minutes = n < 2 ? 0 : m > 2 ? m : 2; }
    else if (g_done) {
        b.cpu = g_live.cpu; b.mb = (int32_t)g_least.mb_left; b.drops = g_counted ? (int32_t)g_drops : 0;
        for (int c = 0; c < 2; c++) { b.idle[c] = (int32_t)g_least.least[c]; snprintf(b.tight[c], sizeof b.tight[c], "%s", TOUR[g_worst[c]].name); }
    } else {
        long in = now - (g_start - settle());                /* of this screen: nothing while it waits, and when it is measured again it counts again */
        b.at = at; b.of = n; b.done_s = (int32_t)(((long)(at - 1) * each + (in < 0 ? 0 : in > each ? each : in)) / 1000); b.all_s = xrr_headroom_takes();
        b.left_s = b.all_s - b.done_s + so_left_s(SO_TWO);
        b.cpu = g_live.cpu; b.idle[0] = g_live.idle[0]; b.idle[1] = g_live.idle[1]; b.mb = g_live.mb;
        snprintf(b.what, sizeof b.what, "%s", TOUR[g_at].name);
    }
    return g_box_up = hr_box(&b);
}
static void box_away(void) { g_ask = g_done = g_box_up = g_answer = 0; hr_box(NULL); }
static void resize(long now) { g_answer = 0; g_small = !g_small; box(now); }
/* PUSH and BACK while the box is up, key thread; the menu has them first */
static int headroom_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int own[2];
    (void)ch; (void)key;
    if ((id != RRP_KEY_KNOB && id != RRP_KEY_BACK) || op == RRP_OP_TURN) return 0;
    int back = id == RRP_KEY_BACK, take = op == RRP_OP_DOWN && g_box_up && !xrr_page_open() && !(xrr_poll_lost && xrr_poll_lost("headroom"));
    if (take) g_answer = back ? 2 : 1;
    return rrp_press(&own[back], op, take);
}
static void halfway(const char *why, long now)
{
    char t[64]; snprintf(t, sizeof t, "stopped%s", why);
    own_back(); box_away(); xrr_cfg_set("headroom", "off"); g_mode = OFF; xrr_log("HEADROOM %s", t); ended(t, now); xrr_say("TEST OFF");
    g_done = 2; g_small = 0; g_box_at = now; keep();
}
/* 1 = the songs are there. A step begins only when both have enough to go; when one ends or is stopped during it, it begins anew, once both play */
static int songs(long now)
{
    long whole = settle();
    if (g_from.ms) {
        g_holes = one_missing() ? g_holes + 1 : 0;
        if (g_holes < 2) return 1;
        xrr_log("HEADROOM_DECKS a deck stands still: this screen again once both play"); g_from.ms = 0;
    } else if (so_need((int32_t)(g_step_ms + whole + 4000))) { g_alone = g_holes = 0; return 1; }      /* or it cannot be known */
    if (!g_alone) g_alone = now ? now : 1;
    g_start = now + whole;
    _Static_assert(SO_NOBODY_MS % STEP_MS == 0, "the wait is a whole number of steps");
    if (now - g_alone > SO_NOBODY_MS / STEP_MS * (long)g_step_ms) halfway(": nobody brought two songs", now);      /* divided first: the product of the two does not fit in 32 bits. In Studio the wait was 14 s for that reason; the player waited 5 minutes */
    return 0;
}
static void run(long now)
{
    char t[40];
    if (xrr_cfg_on("mods", 1) != g_mods) { halfway(g_mods ? " by All mods: OFF" : " by All mods: ON", now); return; }      /* half with and half without them is no number */
    if (box(now)) {
        if (g_answer == 2) { g_alone = 0; halfway(" with BACK", now); return; }
        if (g_answer && so_push()) g_answer = 0;
        if (g_answer) resize(now);
    } else { if (g_alone) snprintf(t, sizeof t, "2 SONGS"); else snprintf(t, sizeof t, "TEST %d", g_at + 1); say(now, t); }
    if (!songs(now)) return;
    if (now < g_start) return;
    if (!g_from.ms) { begin(now); return; }
    second(now);
    if (now - g_from.ms < g_step_ms) return;
    struct found f = end(named(t, sizeof t), now);

    for (int c = 0; c < 2; c++) if (!g_tight[c][0] || f.least[c] < g_least.least[c]) { g_least.least[c] = f.least[c]; g_worst[c] = g_at; snprintf(g_tight[c], sizeof g_tight[c], "%s", t); }
    if (!g_least.mb_left || f.mb_left < g_least.mb_left) { g_least.mb_left = f.mb_left; g_least.mb_free = f.mb_free; }
    screen(g_at + 1, now);
}
static void start(int mode, long now)
{
    g_counted = xrr_prof_start() == 0; g_mods = xrr_cfg_on("mods", 1);
    xrr_log("HEADROOM %s: All mods %s%s", mode == RUN ? "run" : "log", g_mods ? "on" : "OFF", g_counted ? "" : "; the audio writes cannot be counted here");
    g_since = now; g_small = 0; g_drops = 0; g_alone = g_holes = 0;
    if (mode == LOG) { begin(now); return; }
    memset(&g_least, 0, sizeof g_least); g_tight[0][0] = g_tight[1][0] = 0; g_worst[0] = g_worst[1] = 0;
    memset(&g_live, 0, sizeof g_live);
    screen(0, now);
    box(now);                                    /* at once: from here on BACK is the test's */
}
static void step(void)
{
    long now = xrr_now_ms();
    int want = setting();
    char t[16];
    int away = covered();
    if (want != OFF || g_mode != OFF) decks();

    if (away && g_box_up) { hr_box(NULL); g_box_up = g_answer = 0; }
    if (want != g_mode) {
        if (g_mode == RUN) own_back();
        if (g_mode == RUN && !g_ask && !g_deck3) { xrr_log("HEADROOM stopped"); ended("stopped by its setting", now); keep(); }
        box_away();
        g_mode = want; g_shown_until = g_deck3 = 0;
        if (want == OFF) return;
        if (want == RUN) {
            g_ask = 1; g_box_at = now;
            no_practice();
            if (away || box(now)) { xrr_log("HEADROOM asks: PUSH starts the test, BACK does not"); return; }
            box_away(); g_deck3 = 1; g_pushed = 0;
        } else { start(want, now); return; }
    }
    if (g_deck3) {                                       /* nothing begins, and no song is started, before it is off */
        int go = t3_gate(T3_ROOM);
        if (go == T3_WAIT) return;
        g_deck3 = 0;
        if (go == T3_NOT) { own_back(); xrr_cfg_set("headroom", "off"); g_mode = OFF; xrr_log("HEADROOM not started"); return; }
        if (g_pushed) so_push();
        start(RUN, now);
        return;
    }
    if (away && (g_ask || g_done)) { g_box_at = now; return; }
    if (g_ask) {
        int up = box(now);
        if (xrr_page_open()) g_box_at = now;                 /* it is seen once the menu is closed */
        if (!up || g_answer == 1) { g_pushed = up; g_deck3 = 1; box_away(); }
        else if (g_answer == 2 || now - g_box_at > BOX_MS) { own_back(); box_away(); xrr_cfg_set("headroom", "off"); g_mode = OFF; xrr_log("HEADROOM not started"); }
        return;
    }
    if (g_done) {
        int up = box(now);
        if (g_done == 2 && xrr_save_state() == 1) g_box_at = now;
        if (xrr_fullcheck_leads && xrr_fullcheck_leads()) up = g_shown_until = 0;      /* it has the result now */
        if (up && !g_answer && now - g_box_at < (g_done == 2 ? STOP_MS : BOX_MS)) return;      /* PUSH and BACK both close it */
        if (g_box_up) g_shown_until = 0;                     /* it was read there */
        box_away();
    }
    if (g_mode == RUN && away) {                         /* this screen again from its start, once it is really up */
        say(now, "TST HOLD"); g_alone = 0; g_start = now + settle(); g_from.ms = 0;
    } else if (g_mode == RUN) run(now);
    else if (g_mode == LOG) {
        second(now);
        if (now - g_from.ms >= (now - g_since < 1800000 ? 10000 : 60000) * (long)g_step_ms / STEP_MS) { end("log", now); begin(now); }
    } else if (now < g_shown_until) {                    /* the three numbers in turn: each core's room, and the memory */
        int k = (int)(now / 2000 % 3);
        if (k < 2) snprintf(t, sizeof t, "CPU%d %u%%", k, g_least.least[k]); else snprintf(t, sizeof t, "MEM %luM", g_least.mb_left > 9999 ? 9999 : g_least.mb_left);
        say(now, t);
    }
}
static void headroom_poll(void)
{
    step(); so_hold(SO_ROOM, g_mode == RUN && !g_done ? SO_TWO | SO_EXTRA : 0);      /* after BACK was heard. EXTRA: Deck 3 is no reason against a song, it goes first */
    if (!g_deck3) t3_keep(T3_ROOM, g_mode == RUN && !g_ask && !g_done ? T3_ENGINE : T3_NONE);
}
static int headroom_init(void)
{
    char v[16];
    if (xrr_onkey_install() == 0) xrr_onkey_subscribe(headroom_key);
    if (xrr_cfg("headroom_step_ms", v, sizeof v)) {      /* bench; parsed by hand (glibc 2.13) */
        int m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 100000; c++) m = m * 10 + (*c - '0');
        if (m >= 1000) g_step_ms = m;
    }
    return 0;
}
const xrr_module xrr_mod_headroom = { "headroom", 0, headroom_init, headroom_poll, 1 };
