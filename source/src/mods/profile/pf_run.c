/* pf_run.c -- ExtendRR: the performance profile, its steps one after the other (see pf.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A thread of its own that only gets the time nobody else wants (SCHED_IDLE on the second core, the lowest place at the stick):
 *   1  the player alone, then every picture of ours, 8 s each: where the time of both cores goes
 *   2  pieces of work of a known size, every effect on made-up sound, the memory: what an instruction costs here
 *   3  a little of the stick, as Full check does it
 * A step counts only if two songs played all the time, no deck loaded and the DJ was on the PLAY screen: else it begins again.
 * Between two steps tests/songs.c keeps the songs going; without songs it waits, and a song that ended ends nothing. Every
 * wait looks after the sound: if the time between two of its blocks comes near a gap (LATE_US, of 1,451 us it has), everything ends at
 * once. It reads, and changes nothing but the DJ's own screen settings, which profile.c puts back.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/meminfo.h"
#include "../../platform/stockui.h"
#include "../fullcheck/fullcheck.h"
#include "../../ui/say.h"
#include "../../ask/settings.h"
#include "../../ask/prof.h"
#include "../rest/reverb_rest.h"
#include "../rest/savings.h"
#include "../tests/songs.h"
#include "../wave/wave.h"
#include "pf_save.h"
#include "../../core/features.h"
#include "../../platform/stockrest.h"
#include "../decks/decks.h"

XRR_MAY_LACK(xrr_test_head);           /* core/features.h */

#define STEP_MS    8000
#define SETTLE_MS  1500                          /* until the new picture is really up */
#define EXTRA_MS   400                           /* what a step takes besides: 9.9 s each on the player (test14) */
#define SPARE_MS   5000                          /* both songs have so much more to go than a step takes */
#define AWAY_MS    300000                        /* the DJ stays in a list */
#define OVER_MS    1500                          /* so near its end a deck that stands has played its song, as in tests/songs.c */
#define LOOK_AGAIN_US 20000
#define UNREAD_LOOKS  50                         /* a second */
#define BENCH_LATE_US 3000000                    /* with profile_scale: a busy computer made 915,000 between two of its blocks (24 Dec) */
#define LATE_US    2400                          /* as the deck test: the player holds more than this in store, but not much */
#define TEXT_ROOM  98304
#define MOST_STEPS 40                            /* 29 now: 3 of the player, 4 layouts, the screen under them 2, 20 pictures */
#define WHERE_MS   10000                         /* on three screens: where the busiest threads are (pf_where.c) */
#define WHERE_S    30
#define TAIL_S     22                            /* what comes after the pictures: so long on the player */

XRR_MAY_LACK(xrr_stock_rest);                /* platform/stockrest.h, part `playtest`: the player's screen rests while ours covers it */

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;         /* show, result, text */
static struct pf_show g_show;
static struct pf_result g_res;
static char *g_text; static size_t g_len;
static int g_looked;                             /* ms of WHERE so far, for the time that is shown */
static int g_parts;                              /* 0 = the profile, else "Find savings" */
static int g_soft, g_gap;                        /* pf_soft */
static int g_stop, g_hand, g_how, g_alive, g_over, g_quick = 1000;      /* g_hand: somebody stopped it. That is never forgotten for another end */
static long g_began, g_tail;                     /* g_tail: since when the pictures are over, 0 = not yet */

/* ---- waiting, saying ---- */
long pf_own_ns(void)
{
    struct { int32_t sec, nsec; } t = { 0, 0 };
    syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t);
    return (long)(t.sec % 2) * 1000000000l + t.nsec;
}
static int stopped(void) { return __atomic_load_n(&g_stop, __ATOMIC_ACQUIRE); }
static void end_with(int how) { int none = PF_DONE; __atomic_compare_exchange_n(&g_how, &none, how, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED); __atomic_store_n(&g_stop, 1, __ATOMIC_RELEASE); }
int pf_go_on(void)
{
    if (stopped()) return 1;
    uint32_t gap = xrr_prof_gap();
    if (gap > (uint32_t)(g_quick < 1000 ? BENCH_LATE_US : LATE_US)) {
        if (g_soft) { g_gap = 1; return 0; }
        xrr_log("PROFILE_STOPPED %u us between two blocks of the sound", (unsigned)gap);
        end_with(PF_LATE); return 1;
    }
    return 0;
}
int pf_wait(int ms)
{
    ms = (int)((long long)ms * g_quick / 1000);
    if (ms < 1) ms = 1;
    while (ms > 0) {
        int n = ms > 50 ? 50 : ms;
        usleep((useconds_t)n * 1000);
        ms -= n;
        if (pf_go_on()) return 1;
    }
    return 0;
}
void pf_say(const char *fmt, ...)
{
    char b[384];
    va_list a; va_start(a, fmt); int n = vsnprintf(b, sizeof b - 1, fmt, a); va_end(a);
    if (n < 0) return;
    if (n > (int)sizeof b - 2) n = (int)sizeof b - 2;
    xrr_log("%s", b);
    pthread_mutex_lock(&g_mx);
    if (g_text && g_len + (size_t)n + 2 < TEXT_ROOM) { memcpy(g_text + g_len, b, (size_t)n); g_len += (size_t)n; g_text[g_len++] = '\n'; g_text[g_len] = 0; }
    pthread_mutex_unlock(&g_mx);
}
int pf_soft(int on) { int had = g_gap; g_soft = on; g_gap = 0; return had; }        /* all on the steps' thread */
int pf_stopped(void) { return stopped(); }
int pf_quick(void) { return g_quick; }
static void show(int part, const char *what)
{
    pthread_mutex_lock(&g_mx);
    if (part > PF_LOOKS && !g_tail) { g_tail = xrr_now_ms(); g_show.step = g_show.steps; }
    g_show.part = part; g_show.now[0] = 0; snprintf(g_show.what, sizeof g_show.what, "%s", what);
    pthread_mutex_unlock(&g_mx);
}
void pf_now(const char *what, int i, int of, const char *name)
{
    pthread_mutex_lock(&g_mx); snprintf(g_show.now, sizeof g_show.now, "%s %d of %d%s%.24s", what, i, of, name[0] ? ": " : "", name); pthread_mutex_unlock(&g_mx);
}
static void waits(int why) { pthread_mutex_lock(&g_mx); g_show.waits = why; pthread_mutex_unlock(&g_mx); }
static void clock_at(int i, int ms) { pthread_mutex_lock(&g_mx); g_show.done_s = (int32_t)(((long)i * (STEP_MS + SETTLE_MS + EXTRA_MS) + g_looked + ms) / 1000); pthread_mutex_unlock(&g_mx); }        /* ms: of picture i. Back to 0 when it is measured again */
void pf_look(struct pf_show *o)
{
    pthread_mutex_lock(&g_mx); *o = g_show;
    if (g_tail) { long s = (xrr_now_ms() - g_tail) / g_quick; o->done_s = o->all_s - TAIL_S + (int32_t)(s < TAIL_S ? s : TAIL_S - 1); }
    pthread_mutex_unlock(&g_mx);
}
void pf_line(int bad, const char *fmt, ...)      /* of the summary */
{
    char t[80];
    va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    pf_say("PROFILE_SUMMARY look=%d text=\"%s\"", bad, t);
    pthread_mutex_lock(&g_mx);
    if (g_res.lines < PF_LINES) { g_res.line[g_res.lines].bad = bad; snprintf(g_res.line[g_res.lines++].text, sizeof t, "%s", t); }
    pthread_mutex_unlock(&g_mx);
}

void pf_in_one(const char *fmt, ...)
{
    va_list a; va_start(a, fmt);
    pthread_mutex_lock(&g_mx); vsnprintf(g_res.say, sizeof g_res.say, fmt, a); pthread_mutex_unlock(&g_mx);
    va_end(a);
}
void pf_shows(int step, const char *what) { pthread_mutex_lock(&g_mx); g_show.part = PF_LOOKS; g_show.step = step; snprintf(g_show.what, sizeof g_show.what, "%s", what); g_res.measured = step - 1; pthread_mutex_unlock(&g_mx); }
void pf_waits(int why) { waits(why); }
void pf_at(int s) { pthread_mutex_lock(&g_mx); g_show.done_s = s; pthread_mutex_unlock(&g_mx); }
void pf_end_song(void) { end_with(PF_SONG); }

/* ---- is this a moment to measure? ---- */
static int covered(void)                         /* as in fullcheck.c: if its PLAY screen was never seen, only a message counts */
{
    static int known;
    int away = rrp_stock_elsewhere() != NULL;
    known |= !away;
    return rrp_stock_message() > 0 || (known && away) || xrr_page_open();
}
const char *pf_why(int why)
{
    static const char *const W[PN_N] = { "", "A deck was stopped", "A song was loaded", "The menu or a list was open", "", "The decks could not be read", "A song has ended", "A deck was empty", "A song was changed", "The songs did not go back to the same place" };
    return why > 0 && why < PN_N ? W[why] : "";
}
static int one_look(char *o, size_t cap)
{
    int why = PN_NOW;
    if (covered()) return PN_AWAY;
    for (int d = 0; d < 2; d++) {
        struct rrp_transport t; uint32_t seen = 0, st = 0, id = 0; int kind = 0, is;
        const int rec = rrp_deck_rec(d, &st, &kind, &id), rc = rrp_deck_transport(d, &t, &seen);
        if (!rec && st == RRP_DECK_LOADING) is = PN_LOADS;
        else if (!rc) is = t.playing ? PN_NOW : t.total_ms > 0 && t.total_ms - t.elapsed_ms < OVER_MS ? PN_ENDED : PN_STANDS;
        else if (rc == RRP_TR_RANGE && seen != 2 && seen != 5 && seen != 6) is = !rec && st != RRP_DECK_LOADED ? PN_EMPTY : PN_STANDS;
        else is = PN_UNREAD;
        if (!is || (why && is != PN_LOADS)) continue;
        why = is;
        if (o) snprintf(o, cap, "deck %d: %s %d, mode %u, state %u", d + 1, rc ? "not read" : "read", rc, (unsigned)seen, (unsigned)st);
    }
    return why;
}
int pf_not_now(char *o, size_t cap)
{
    if (o && cap) o[0] = 0;
    int why = one_look(o, cap);
    for (int i = 0; why && i < UNREAD_LOOKS; i++) {              /* this thread has the time: the sound never waits for it */
        usleep(LOOK_AGAIN_US);
        const int again = one_look(o, cap);
        if (again == why && why != PN_UNREAD) break;
        why = again;
    }
    return why;
}
int pf_ready(int ms)                             /* 0 = now, both have so long to go. If nobody brings two songs for a long time, the look at the screens ends */
{
    long songs = 0, away = 0;
    for (int why;;) {
        long now = xrr_now_ms();
        why = pf_not_now(NULL, 0);
        if (why != PN_AWAY) { const int has = so_need((int32_t)(ms * (long)g_quick / 1000)); if (!why && has != 1) why = has ? PN_UNREAD : PN_STANDS; }       /* it is told what comes, and sees to it meanwhile */
        if (!why) break;
        waits(why);
        if (why != PN_LOADS && why != PN_AWAY) { if (!songs) songs = now; if (now - songs > SO_NOBODY_MS * (long)g_quick / 1000) { waits(0); return -1; } } else songs = 0;
        if (why == PN_AWAY) { if (!away) away = now; if (now - away > AWAY_MS * (long)g_quick / 1000) end_with(PF_AWAY); } else away = 0;
        usleep(100 * 1000);
        if (pf_go_on()) { waits(0); return 1; }
    }
    waits(0);
    return pf_go_on();
}

static int ready(void) { return pf_ready(STEP_MS + SETTLE_MS + SPARE_MS); }

/* ---- one picture, for 8 s ---- */
struct look { struct pf_cores c; struct pf_task t[PF_TASKS]; int n; long ms; };
static struct look g_a, g_b;                     /* before and after */
static struct xrr_span g_had[SP_N];
static struct { int busiest_free, busiest_core, dearest, low, high; char tight[48], dear[48], top[24]; int top_share, top_core; int block_us, block_most, gap; } g_sum;
/* one picture: the view, and one more setting with its word; key NULL = none. saves: which of the savings (savings.h) are switched for it, to
 * on or off; the others are as the DJ has them */
struct step { const char *view, *key; char text[48], word[24]; int saves, on; };
static struct step g_step[MOST_STEPS]; static int g_steps;
static int as_is(int nr) { return !g_step[nr - 1].saves || g_step[nr - 1].on; }        /* 0: with a saving off, only to compare. Not for the summary */
static char g_big[16384];
static void take(struct look *o)
{
    o->n = pf_tasks(o->t, PF_TASKS);
    if (pf_read("/proc/stat", g_big, sizeof g_big) > 0) pf_stat(g_big, &o->c); else memset(&o->c, 0, sizeof o->c);
    o->ms = xrr_now_ms();
}
#define T10(x) (int)((x) / 10), (int)((x) % 10)  /* a number of tenths, for "%d.%d" */
static int share(uint32_t was, uint32_t is, uint32_t of) { return of && is > was ? (int)((uint64_t)(is - was) * 1000 / of) : 0; }      /* tenths of a percent */
static void say_cores(int nr, const char *name, int mhz, int wants10, int stuck10, long ms)
{
    const struct pf_cores *a = &g_a.c, *b = &g_b.c;
    static int alone[2];                         /* step 1, tenths of a percent */
    char t[200] = ""; size_t at = 0; int busy[2] = { 0, 0 };
    for (int c = 0; c < 2 && c < b->n; c++) {
        uint32_t of = b->all[c] - a->all[c];
        int idle = of ? share(a->idle[c], b->idle[c], of) : 1000;
        at += (size_t)snprintf(t + at, sizeof t - at, " busy%d=%d.%d user%d=%d.%d system%d=%d.%d irq%d=%d.%d soft%d=%d.%d", c, T10(1000 - idle), c, T10(share(a->user[c], b->user[c], of)), c, T10(share(a->sys[c], b->sys[c], of)),
                               c, T10(share(a->irq[c], b->irq[c], of)), c, T10(share(a->soft[c], b->soft[c], of)));
        busy[c] = 1000 - idle; if (nr == 1) alone[c] = busy[c];
        if (!as_is(nr)) continue;
        if (of && idle / 10 < g_sum.busiest_free) { g_sum.busiest_free = idle / 10; g_sum.busiest_core = c; snprintf(g_sum.tight, sizeof g_sum.tight, "%s", name); }
        if (c == 1 && nr > 1 && of && 1000 - idle > g_sum.dearest) { g_sum.dearest = 1000 - idle; snprintf(g_sum.dear, sizeof g_sum.dear, "%s", name); }
    }
    if (mhz) { if (!g_sum.low || mhz < g_sum.low) g_sum.low = mhz; if (mhz > g_sum.high) g_sum.high = mhz; }
    pf_say("PROFILE_STEP nr=%d name=\"%s\" s=%d.%d%s mhz=%d switches=%u interrupts=%u wants=%d.%d stuck=%d.%d", nr, name, T10(ms / 100), t, mhz,
           (unsigned)((uint64_t)(b->switches - a->switches) * 1000 / (unsigned long)ms), (unsigned)((uint64_t)(b->interrupts - a->interrupts) * 1000 / (unsigned long)ms), T10(wants10), T10(stuck10));
    if (nr == 2 && !as_is(nr)) pf_say("PROFILE_SAVED name=\"the player alone\" busy0=%.1f busy1=%.1f", (busy[0] - alone[0]) / 10.0, (busy[1] - alone[1]) / 10.0);
}
static uint32_t used_us(const struct pf_task *a, const struct pf_task *b) { return b->us && a->us ? (uint32_t)(b->us - a->us) : (b->user + b->sys - a->user - a->sys) * 10000u; }
static void say_threads(int nr, long ms, int most)
{
    static uint32_t us[PF_TASKS]; static int was[PF_TASKS];
    for (int i = 0; i < g_b.n; i++) {
        was[i] = -1; us[i] = 0;
        for (int j = 0; j < g_a.n; j++) if (g_a.t[j].tid == g_b.t[i].tid) { was[i] = j; us[i] = used_us(&g_a.t[j], &g_b.t[i]); break; }
    }
    for (int k = 0; k < most; k++) {
        int top = -1;
        for (int i = 0; i < g_b.n; i++) if (us[i] && (top < 0 || us[i] > us[top])) top = i;
        if (top < 0) break;
        const struct pf_task *b = &g_b.t[top], *a = &g_a.t[was[top]];
        int part = (int)((uint64_t)us[top] / (unsigned long)ms), user = (int)((b->user - a->user) * 10000ul / (unsigned long)ms), sys = (int)((b->sys - a->sys) * 10000ul / (unsigned long)ms);       /* tenths of a percent */
        us[top] = 0;
        if (part < 2 && k > 3) break;
        if (!g_sum.top[0] && nr == 1 && strcmp(b->name, "xrr-profile")) { snprintf(g_sum.top, sizeof g_sum.top, "%s", b->name); g_sum.top_share = part; g_sum.top_core = b->core; }
        pf_say("PROFILE_THREAD nr=%d name=\"%s\" core=%d share=%d.%d user=%d.%d system=%d.%d slept=%u forced=%u place=%d", nr, b->name, (int)b->core, T10(part), T10(user), T10(sys),
               (unsigned)(b->free_ - a->free_), (unsigned)(b->forced - a->forced), (int)b->prio);
    }
}
static void say_hooks(int nr, long ms, long began)
{
    static const char *const NAME[SP_N] = XRR_SPAN_NAMES;
    struct xrr_prof_fine f; struct xrr_span s[SP_N];
    char t[140] = ""; size_t at = 0;
    xrr_prof_fine(&f); xrr_span_take(s, g_had);
    if (f.blocks) {
        int most = 0;
        for (int i = 0; i < XRR_PROF_STEPS; i++) if (f.step[i]) most = i;
        for (int i = 0; i <= most; i++) at += (size_t)snprintf(t + at, sizeof t - at, "%s%u", i ? "," : "", (unsigned)f.step[i]);
        pf_say("PROFILE_SOUND nr=%d blocks=%u mean_us=%u longest_us=%u longest_at_ms=%ld gap_us=%u per_100us=%s", nr, (unsigned)f.blocks, (unsigned)(f.us / f.blocks), (unsigned)f.longest_us,
               (int32_t)(f.longest_at - (uint32_t)began) < 0 ? 0L : (long)(uint32_t)(f.longest_at - (uint32_t)began), (unsigned)f.gap_us, t);
        if (nr == 1) g_sum.block_us = (int)(f.us / f.blocks);
        if (as_is(nr) && (int)f.longest_us > g_sum.block_most) g_sum.block_most = (int)f.longest_us;
        if ((int)f.gap_us > g_sum.gap) g_sum.gap = (int)f.gap_us;
    }
    if (f.pics) {
        unsigned fps = (unsigned)((uint64_t)f.pics * 10000 / (unsigned long)ms);
        pf_say("PROFILE_SCREEN nr=%d a_second=%u.%u ms=%d.%d own_ms=%d.%d longest_ms=%d.%d own_longest_ms=%d.%d to_screen_ms=%d.%d", nr, fps / 10, fps % 10, T10(f.wall_us / f.pics / 100), T10(f.own_us / f.pics / 100),
               T10(f.wall_longest / 100), T10(f.own_longest / 100), T10(f.updates ? f.update_us / f.updates / 100 : 0));
        if (f.timed) pf_say("PROFILE_COLUMNS nr=%d a_picture=%u player_us=%d.%d ours_us=%d.%d", nr, (unsigned)(f.columns / f.pics), T10(f.player_us * 10 / f.timed), T10(f.ours_us * 10 / f.timed));
    }
    for (int i = 0; i < SP_N; i++) {
        if (!s[i].n) continue;
        char kb[40] = "";
        if (i == SP_COPY && s[i].us) snprintf(kb, sizeof kb, " mb_s=%u", (unsigned)((uint64_t)s[i].amount * 1000000 / 1024 / s[i].us));
        pf_say("PROFILE_HOOK nr=%d name=\"%s\" a_second=%d.%d mean_us=%u longest_us=%u%s", nr, NAME[i], T10((uint64_t)s[i].n * 10000 / (unsigned long)ms), s[i].us / s[i].n, s[i].longest, kb);
    }
}
static int measure(int nr, const char *name, int threads)        /* 0 = it counts; 1 = all ends; -1 = nobody brought two songs */
{
    struct pf_cores c; struct xrr_prof_fine f; struct xrr_span s[SP_N];
    for (;;) {
        int rc = ready(), good = 1, n = 0, mhz = 0, clocks = 0; unsigned wants = 0, stuck = 0;
        clock_at(nr - 1, 0);
        if (rc) return rc;
        if (pf_wait(SETTLE_MS)) return 1;
        xrr_prof_fine(&f); xrr_span_take(s, g_had);
        take(&g_a);
        for (int i = 0; i < STEP_MS / 100 && good; i++) {
            if (pf_wait(100)) return 1;
            clock_at(nr - 1, SETTLE_MS + 100 * i);
            good = !pf_not_now(NULL, 0);
            if (i % 5 == 0 && pf_read("/proc/stat", g_big, sizeof g_big) > 0 && pf_stat(g_big, &c)) { wants += c.wants > 0 ? c.wants - 1 : 0; stuck += c.stuck; n++; }      /* without this thread */
            if (i % 5 == 2) { int m = pf_mhz(); if (m) { mhz += m; clocks++; } }
        }
        if (!good) continue;                     /* the same picture again from its start */
        take(&g_b);
        long ms = g_b.ms - g_a.ms > 0 ? g_b.ms - g_a.ms : 1;
        say_cores(nr, name, clocks ? mhz / clocks : 0, n ? (int)(wants * 10 / (unsigned)n) : 0, n ? (int)(stuck * 10 / (unsigned)n) : 0, ms);
        say_hooks(nr, ms, g_a.ms);
        say_threads(nr, ms, threads);
        return 0;
    }
}

/* ---- all pictures ---- */
static void add(const char *view, const char *key, const char *word, const char *text, const char *more)
{
    if (g_steps >= MOST_STEPS) { xrr_log("PROFILE_NO_ROOM %s%.23s is not measured", text, more); return; }
    struct step *s = &g_step[g_steps++];
    s->view = view; s->key = key; s->saves = s->on = 0;
    snprintf(s->word, sizeof s->word, "%s", word); snprintf(s->text, sizeof s->text, "%s%.23s", text, more);
    for (char *p = s->text; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
}
static void with(int saves, int on) { g_step[g_steps - 1].saves = saves; g_step[g_steps - 1].on = on; }      /* the step just added; there is room for it, MOST_STEPS */
static void add_all(const char *name, const char *view, const char *module, const char *key)     /* each choice the menu has for that row: a new picture is in here by itself */
{
    int on;
    if (!xrr_mods_on() || xrr_module_switch(module, &on) < 0) return;
    for (int i = 0; i < set_count(); i++) {
        const setting *s = set_at(i); int left = set_choices(i);        /* CLIP is one only with a film on the stick */
        if (strcmp(s->key, key)) continue;
        for (const char *p = s->choices; *p && left-- > 0; ) {
            size_t n = strcspn(p, "|");
            char w[24]; size_t k = n < sizeof w ? n : sizeof w - 1;
            memcpy(w, p, k); w[k] = 0;
            if (strcmp(w, "auto") && strcmp(w, "off")) add(view, key, w, name, w);
            p += n + (p[n] == '|');
        }
        return;
    }
}
XRR_MAY_LACK(xrr_vj_four_playing);
static void plan(void)
{
    int on, wave = xrr_mods_on() && xrr_wave_info(&on) >= 0;
    g_steps = 0;
    add("player", wave ? PF_WAVE : NULL, "stock", "the player alone", "");
    if (xrr_mods_on() && xrr_savings_on()) { add("player", wave ? PF_WAVE : NULL, "stock", "the player alone, our savings off", ""); with(SV_ALL, 0); }
    if (wave) add("player", PF_WAVE, "3-band", "the player, 3-band waveform", "");
    add_all("cdj view ", "cdj view", "cdjview", "cdjview_layout");
    if (xrr_stock_rest && g_steps > 2) {
        add("cdj view", "stock_covered", "on", "cdj view, player's screen rests", ""); with(xrr_savings_bit("screen_rest"), 1);
        add("cdj view", "stock_covered", "off", "cdj view, player's screen draws on", ""); with(xrr_savings_bit("screen_rest"), 0);
    }
    if (!xrr_vj_four_playing || !xrr_vj_four_playing()) add_all("vj view ", "vj view", "visualiser", "vj_picture");
}
static int busiest(struct pf_task *to, int most)  /* in the step just measured, the dearest first */
{
    int k = 0;
    for (; k < most; k++) {
        const struct pf_task *top = NULL; uint32_t us = 0;
        for (int i = 0; i < g_b.n; i++) {
            const struct pf_task *b = &g_b.t[i], *a = NULL; int have = 0;
            for (int j = 0; j < g_a.n; j++) if (g_a.t[j].tid == b->tid) { a = &g_a.t[j]; break; }
            for (int j = 0; j < k; j++) have |= to[j].tid == b->tid;
            if (a && !have && used_us(a, b) > us) { us = used_us(a, b); top = b; }
        }
        if (!top) break;
        to[k] = *top;
    }
    return k;
}
static int where(int i)                          /* the player alone, the first layout of CDJ View, the first picture of VJ View. 0 = go on, as measure() */
{
    struct pf_task busy[12];
    const char *v = g_step[i].view;
    if (i && (!strcmp(v, g_step[i - 1].view) || !strcmp(v, "player"))) return 0;
    int n = busiest(busy, 12), rc = ready();
    if (!rc) rc = pf_where(g_step[i].text, busy, n, (int)((long)WHERE_MS * g_quick / 1000));
    g_looked += WHERE_MS;
    return rc;
}
static struct pf_irq g_ia[PF_IRQS], g_ib[PF_IRQS];
static void interrupts(int na, long ms)
{
    int nb = pf_read("/proc/interrupts", g_big, sizeof g_big) > 0 ? pf_irqs(g_big, g_ib, PF_IRQS) : 0;
    for (int k = 0; k < 16 && ms > 0; k++) {
        int top = -1; uint32_t most = 0;
        for (int i = 0; i < nb && i < na; i++) {
            uint32_t n = g_ib[i].n[0] - g_ia[i].n[0] + g_ib[i].n[1] - g_ia[i].n[1];
            if (!strcmp(g_ia[i].id, g_ib[i].id) && n > most) { most = n; top = i; }
        }
        if (top < 0) break;
        uint32_t a = (uint32_t)((uint64_t)(g_ib[top].n[0] - g_ia[top].n[0]) * 1000 / (unsigned long)ms), b = (uint32_t)((uint64_t)(g_ib[top].n[1] - g_ia[top].n[1]) * 1000 / (unsigned long)ms);
        pf_say("PROFILE_INTERRUPT id=\"%s\" what=\"%s\" core0=%u core1=%u", g_ib[top].id, g_ib[top].what, (unsigned)a, (unsigned)b);
        g_ib[top] = g_ia[top];
    }
}
static int savings(const struct step *s)         /* 0 = as this step wants them */
{
    int rc = 0;
    for (int i = 0; xrr_saving[i].key; i++) rc |= pf_set(xrr_saving[i].key, !(s->saves >> i & 1) ? NULL : s->on ? "on" : "off");
    return rc;
}
static int screens(void)                         /* how many were measured */
{
    int done = 0, na = pf_read("/proc/interrupts", g_big, sizeof g_big) > 0 ? pf_irqs(g_big, g_ia, PF_IRQS) : 0;
    long from = xrr_now_ms();
    for (int i = 0; i < g_steps; i++) {
        struct step *s = &g_step[i];
        pthread_mutex_lock(&g_mx); g_show.step = i + 1; pthread_mutex_unlock(&g_mx);
        show(PF_LOOKS, s->text);
        if (i && g_step[i - 1].key && (!s->key || strcmp(s->key, g_step[i - 1].key))) pf_set(g_step[i - 1].key, NULL);      /* that one is as the DJ has it again */
        if ((s->key && pf_set(s->key, s->word)) || savings(s) || pf_set("view", s->view)) break;
        int rc = measure(i + 1, s->text, i < 4 ? 12 : 6);
        if (!rc) rc = where(i);
        if (rc < 0) end_with(PF_SONG);
        if (rc) break;
        done++;
    }
    interrupts(na, xrr_now_ms() - from);
    return done;
}

/* ---- the rest ---- */
static void system_line(void)
{
    char v[256], cpu[64] = "", kernel[48] = ""; size_t k = 0;
    if (pf_read("/proc/version", v, sizeof v) > 0) {             /* "Linux version 3.0.101-... (who built it) ...": only the number */
        const char *p = strstr(v, "version ");
        for (p = p ? p + 8 : ""; *p > 32 && *p < 127 && *p != '"' && k + 1 < sizeof kernel; p++) kernel[k++] = *p;
        kernel[k] = 0;
    }
    if (pf_read("/proc/cpuinfo", g_big, sizeof g_big) > 0) { pf_word(g_big, "Processor", cpu, sizeof cpu); if (!cpu[0]) pf_word(g_big, "model name", cpu, sizeof cpu); }
    unsigned long left = pf_read("/proc/meminfo", g_big, sizeof g_big) > 0 ? rrp_mem_left_mb(g_big, NULL) : 0;
    pf_say("PROFILE_SYSTEM kernel=\"%s\" cpu=\"%s\" realtime_limit_us=%ld counters=\"not used\" memory_left_mb=%lu threads=%d", kernel, cpu, pf_number("/proc/sys/kernel/sched_rt_runtime_us", -2),
           left, pf_tasks(g_a.t, PF_TASKS));
}
static void sticks(struct fc_answer *a)
{
    int usb, mb10, ms, kb;
    memset(a, 0, sizeof *a);
    if (fc_stick_start()) { fc_grade(a, FC_OPEN, "the stick from before still does not answer"); return; }
    while (!fc_stick_done(a)) { usleep(100 * 1000); if (pf_go_on()) { fc_stick_stop(); return; } }
    for (int k = 0; k < 2; k++) if (fc_stick_found(k, &usb, &mb10, &ms, &kb)) pf_say("PROFILE_STICK usb=%d mb_s=%d.%d longest_ms=%d kb=%d", usb, T10(mb10), ms, kb);
}
static const char *who(const char *thread)       /* the names that lead a list, in words */
{
    static const char *const W[][2] = { { "gui_task", "the stock screen" }, { "JuceALSA", "the sound" }, { "xrr-cdjview", "CDJ View and VJ View" }, { "PcmReader", "reading the songs" }, { "Ui_CycleTask", "the player's clock" } };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (!strncmp(thread, W[i][0], strlen(W[i][0]))) return W[i][1];
    return thread;
}
static const char *screen(const char *step) { return strcmp(step, "THE PLAYER ALONE") ? step : "the stock screen"; }         /* the log keeps its names */
#define PART(us) (int)(((us) * 100 + 725) / 1451)              /* of the time a block has */
static int spare(int us) { int p = 100 - PART(us); return p > 0 ? p : 0; }
static void in_one(int done, const struct pf_found *f, const struct fc_answer *stick, int slow, int tight)       /* what was good is said first, then the one thing to look at */
{
    char t[160]; const char *good = g_sum.gap <= LATE_US && g_sum.block_us ? "no gap. " : "";
    if (g_sum.gap > LATE_US) snprintf(t, sizeof t, "the sound came close to a gap");
    else if (g_sum.block_most > 1200) snprintf(t, sizeof t, "%sBut the sound once had only %d %% to spare", good, spare(g_sum.block_most));
    else if (slow) snprintf(t, sizeof t, "%sThe processor fell to %d of %d MHz", good, g_sum.low, g_sum.high);
    else if (tight && snprintf(t, sizeof t, "%sOnly %d %% free on %s", good, g_sum.busiest_free, screen(g_sum.tight)) > (int)sizeof g_res.say - 1) snprintf(t, sizeof t, "%sOnly %d %% free on one screen", good, g_sum.busiest_free);
    else if (!tight && f->effect_us > 400) snprintf(t, sizeof t, "%sHeaviest effect: %s, %d %% of the sound's time", good, f->effect, PART(f->effect_us));
    else if (!tight && stick->grade == FC_LOOK) snprintf(t, sizeof t, "%sA stick is slow: %s", good, stick->text);
    else if (!tight) snprintf(t, sizeof t, "%sAll %d screens measured", good, done);
    pthread_mutex_lock(&g_mx); snprintf(g_res.say, sizeof g_res.say, "%s", t); pthread_mutex_unlock(&g_mx);
}
static void summary(int done, const struct pf_found *f, const struct fc_answer *stick)
{
    int slow = g_sum.high && g_sum.high - g_sum.low > g_sum.high / 10, tight = done && g_sum.tight[0] && g_sum.busiest_free < 10;      /* slow: it is measured, a few in a hundred are no change */
    if (g_sum.gap > LATE_US) pf_line(1, "Sound: close to a gap. %d.%02d ms between two blocks", g_sum.gap / 1000, g_sum.gap / 10 % 100);
    else if (g_sum.block_us) pf_line(g_sum.block_most > 1200, "Sound: no gap. %d %% to spare, %d %% at the worst moment", spare(g_sum.block_us), spare(g_sum.block_most));
    if (done && g_sum.tight[0]) pf_line(tight, "Fullest screen: %s. Processor %d has %d %% free", screen(g_sum.tight), g_sum.busiest_core + 1, g_sum.busiest_free);
    if (done && g_sum.dear[0]) pf_line(0, "Heaviest view: %s, %d %% of processor 2", g_sum.dear, (g_sum.dearest + 5) / 10);
    if (done && g_sum.top[0]) pf_line(0, "Most work: %s, %d %% of processor %d", who(g_sum.top), (g_sum.top_share + 5) / 10, g_sum.top_core + 1);
    if (f->effect[0]) pf_line(f->effect_us > 400, "Heaviest effect: %s, %d %% of the sound's time", f->effect, PART(f->effect_us));
    if (slow) pf_line(1, "Processor speed: it fell to %d of %d MHz", g_sum.low, g_sum.high); else if (g_sum.high) pf_line(0, "Processor speed: %d MHz, always the same", g_sum.high); else if (f->mhz) pf_line(0, "Processor speed: %d MHz", f->mhz);
    if (stick->text[0]) pf_line(stick->grade == FC_LOOK, "Sticks: %s", stick->text);
    in_one(done, f, stick, slow, tight);
}
static void ends(int done);
static void savings_script(void)
{
    static const char *const PART[] = { "switches", "sound", "load", "facts", "graphics" };
    char t[64] = ""; size_t at = 0;
    for (int i = 0; i < 5; i++) if (g_parts >> i & 1) at += (size_t)snprintf(t + at, sizeof t - at, "%s%s", at ? "," : "", PART[i]);
    pf_say("PROFILE_BEGIN form=1 kind=savings build=\"%s\" mods=%s parts=%s", XRR_BUILD, xrr_mods_on() ? "on" : "off", t);
    if (xrr_test_head) pf_say("PROFILE_MODE %s", xrr_test_head());
    system_line();
    char on[160]; xrr_savings_text(on, sizeof on); pf_say("PROFILE_SAVINGS %s", on);
    pf_saves(g_parts);
    pthread_mutex_lock(&g_mx); int done = stopped() ? g_res.measured : g_show.steps; pthread_mutex_unlock(&g_mx);
    ends(done);
}
static void script(void)
{
    struct pf_found f; struct fc_answer stick;
    memset(&f, 0, sizeof f); memset(&stick, 0, sizeof stick);
    memset(&g_sum, 0, sizeof g_sum); g_sum.busiest_free = 101;
    pf_say("PROFILE_BEGIN form=1 build=\"%s\" mods=%s", XRR_BUILD, xrr_mods_on() ? "on" : "off");
    if (xrr_test_head) pf_say("PROFILE_MODE %s", xrr_test_head());
    system_line();
    char on[120]; xrr_savings_text(on, sizeof on);
    pf_say("PROFILE_SAVINGS %s reverb_rests_now=%d", on, xrr_reverb_rest(NULL, NULL));       /* the Reverb is measured only if it was used before */
    show(PF_LOOKS, "The player's memory"); pf_inventory();
    int done = screens();
    if (__atomic_load_n(&g_how, __ATOMIC_ACQUIRE) == PF_SONG) {                    /* the rest needs no song */
        __atomic_store_n(&g_stop, 0, __ATOMIC_SEQ_CST);
        if (__atomic_load_n(&g_hand, __ATOMIC_SEQ_CST)) __atomic_store_n(&g_stop, 1, __ATOMIC_SEQ_CST);
    }
    if (!stopped()) {
        pf_set("view", NULL);                    /* the DJ's own again */
        show(PF_PIECES, "How fast the processor is"); pf_pieces(&f);
        if (!stopped()) { show(PF_PIECES, "Every effect. You do not hear it"); pf_effects(&f); }
        if (!stopped()) { show(PF_MEMORY, "How fast the memory is"); pf_memory(&f); }
        if (!stopped()) { show(PF_STICK, "How fast the sticks are"); sticks(&stick); }
    }
    pf_say("PROFILE_CLOCK mhz=%d low=%d high=%d how=\"measured\" heat=\"not measured\"", f.mhz ? f.mhz : g_sum.high, g_sum.low, g_sum.high);      /* the best of 30; the lowest and the highest step */
    summary(done, &f, &stick);
    ends(done);
}
static void ends(int done)
{
    static const char *const HOW[] = { "done", "stopped", "no two songs", "sound came late", "nobody there" };
    int how = __atomic_load_n(&g_hand, __ATOMIC_ACQUIRE) ? PF_STOPPED : __atomic_load_n(&g_how, __ATOMIC_ACQUIRE);
    pf_say("PROFILE_END how=\"%s\" steps=%d of=%d seconds=%ld", HOW[how], done, (int)g_show.steps, (xrr_now_ms() - g_began) / 1000);
    pthread_mutex_lock(&g_mx); g_res.how = how; g_res.measured = done; g_res.of = g_show.steps; g_over = 1; pthread_mutex_unlock(&g_mx);
}
static void *run_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("profile", "xrr-profile"); xrr_thread_background("PROFILE"); xrr_thread_io_low();
    xrr_span_use(1);
    (void)xrr_prof_gap();
    if (g_parts) savings_script(); else script();
    xrr_span_use(0);
    pthread_mutex_lock(&g_mx); g_over = g_over ? g_over : 1; pthread_mutex_unlock(&g_mx);
    __atomic_store_n(&g_alive, 0, __ATOMIC_RELEASE);
    return NULL;
}
int pf_busy(void) { return __atomic_load_n(&g_alive, __ATOMIC_ACQUIRE); }
void pf_stop(void) { __atomic_store_n(&g_hand, 1, __ATOMIC_SEQ_CST); end_with(PF_STOPPED); }
int pf_takes(int *steps)
{
    if (!pf_busy()) { pthread_mutex_lock(&g_mx); plan(); pthread_mutex_unlock(&g_mx); }
    if (steps) *steps = g_steps;
    return g_steps * (STEP_MS + SETTLE_MS + EXTRA_MS) / 1000 + WHERE_S + TAIL_S;
}
int pf_start(int quick, int parts)
{
    pthread_t th; pthread_attr_t at;
    if (pf_busy()) return -1;
    pthread_mutex_lock(&g_mx);
    memset(&g_show, 0, sizeof g_show); memset(&g_res, 0, sizeof g_res);
    free(g_text); g_text = malloc(TEXT_ROOM); g_len = 0; if (g_text) g_text[0] = 0;
    g_over = 0;
    plan(); g_tail = 0;
    g_show.steps = g_steps; g_show.all_s = g_steps * (STEP_MS + SETTLE_MS + EXTRA_MS) / 1000 + WHERE_S + TAIL_S; g_looked = 0;
    if (parts) { int n; g_show.all_s = pf_saves_takes(parts, &n); g_show.steps = n; }
    pthread_mutex_unlock(&g_mx);
    g_parts = parts; g_soft = g_gap = 0;
    g_quick = quick; g_began = xrr_now_ms();
    __atomic_store_n(&g_hand, 0, __ATOMIC_RELEASE); __atomic_store_n(&g_how, PF_DONE, __ATOMIC_RELEASE); __atomic_store_n(&g_stop, 0, __ATOMIC_RELEASE); __atomic_store_n(&g_alive, 1, __ATOMIC_RELEASE);
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 128 * 1024);
    int rc = pthread_create(&th, &at, run_thread, NULL);
    pthread_attr_destroy(&at);
    if (rc) __atomic_store_n(&g_alive, 0, __ATOMIC_RELEASE);
    return rc ? -1 : 0;
}
int pf_take(struct pf_result *r, char **text)
{
    int got = 0;
    pthread_mutex_lock(&g_mx);
    if (g_over == 1) { got = 1; g_over = 2; *r = g_res; *text = g_text; g_text = NULL; }
    pthread_mutex_unlock(&g_mx);
    return got;
}
