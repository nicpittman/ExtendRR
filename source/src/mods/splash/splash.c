/* splash.c -- ExtendRR: the start animation: when it comes, how long, and what ends it.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Once per power-on, when every module has started, and again from Info. A shorter one goes with All mods in the menu. The pictures are
 * splash_draw.c's; the plane is the curtain of platform/display.c, so the screen gets one mode and nothing blinks: its first picture is
 * what the screen shows, and its last one is what comes after it, pixel by pixel. LOAD needs no picture of the screen: that goes dark softly.
 *
 * Two threads. The menu's begins it and ends it: at a key, a warning, both SHIFT, or when the other one is late. The other one only
 * draws, in what time cpu1 has left (as CDJ View), and leaves pictures out rather than being late. It never touches the sound.
 *
 * Hands first: a key does what it does, nobody waits for us; it also ends the picture, at the menu thread's next look (15 ms).
 * The name is there, and opens, on a beat of the song that plays: only the length between them is stretched for that.
 * No memory, no plane, no picture of the screen, or late twice: the small card, or straight to what is next.
 */
#include "../../core/xrr.h"
#include "../../core/xrr_guard.h"
#include "../../platform/decks.h"
#include "../../platform/display.h"
#include "../../platform/input.h"
#include "../../platform/nap.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjfeed.h"
#include "../cdjview/cdjview_which.h"
#include "../wave/wave.h"
#include "splash.h"
#include "../../ask/warn.h"
#include "../warn/warn_text.h"
#include "splash_draw.h"

XRR_MAY_LACK(cdjv_feed_check);
XRR_MAY_LACK(cdjv_feed_grid);
XRR_MAY_LACK(cdjv_view);
XRR_MAY_LACK(xrr_wave_hold);
XRR_MAY_LACK(xrr_wave_release);
XRR_MAY_LACK(warn_text);
XRR_MAY_LACK(xrr_warn_unread);

#define THIS      "start animation"
#define STRIP     SPD_STRIP
#define FPS       30                             /* two turns of the panel each, so that the motion is even; when late, whole pictures are left out */
#define FPS_SONG  30                             /* and while a song plays. 20 is three turns each: a third less work, and one sees it. Not decided; `splash_fps = 20` is there to compare */
#define REST_MS   8                              /* never all of the time that is there */
#define LATE_MS   250                            /* between two pictures: twice, and it is over */
#define STALL_MS  500                            /* no picture for so long: the menu's thread ends it */
#define WAIT_MS   100                            /* after the modules */
#define READ_MS   4000                           /* a warning of the player's that stands already is read first, 1.2 s each; not for longer than this in all */
#define PATIENCE  9000                           /* so long it waits for its turn at the start: a box of the player's stands for 5 s */
#define BUSY_MS   4000                           /* and so long for a moment with time to spare on its core. Then the small card, which needs next to none */
#define KEYS_MS   4000                           /* what was asked for while the modules start comes after it: only for so long, whatever else happens */
#define SOON_MS   25                             /* a short sleep and some work that take so much longer than they should: there is no time to spare */
#define EARLY_MS  1000                           /* a menu asked for so soon after the modules still comes after it */
#define HOLD_MS   1500                           /* a view waits that long for it, no longer */
#define WAKE_MS   350                            /* so long before it opens the view under it draws again; until then it rests, and pays for most of this */
#define VIEW_MS   1200                           /* and the name waits that long for a view */
#define FADE_MS   260                            /* the last part over the player's own screen, which has gone on meanwhile */
#define CARD_MS   3000
#define CARD_FADE 240
#define GET(v)    __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define SET(v, x) __atomic_store_n(&(v), (x), __ATOMIC_RELEASE)

/* ---- settings ---- */
static int word(const char *key, const char *a, const char *b)      /* 0 = a, 1 = b, 2 = neither */
{
    char v[24];
    return !xrr_cfg(key, v, sizeof v) ? 2 : !strcmp(v, a) ? 0 : !strcmp(v, b) ? 1 : 2;
}
int splash_which(void)
{
    char v[24];
    if (!xrr_cfg("splash", v, sizeof v)) return SPLASH_EXPLODE;
    if (!xrr_cfg_on("splash", 1) || !strcmp(v, "instant")) return SPLASH_INSTANT;      /* off, no, 0: files from before */
    if (!strcmp(v, "simple")) return SPLASH_SIMPLE;
    if (!strcmp(v, "load")) return SPLASH_LOAD;
    if (!strcmp(v, "page turn") || !strcmp(v, "page_turn") || !strcmp(v, "pageturn")) return SPLASH_PAGE;
    static const char *const T[] = { "transform", "professional", "on", "yes", "1", "true" };      /* all but the first: from before too */
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(v, T[i])) return SPLASH_TRANSFORM;
    return SPLASH_EXPLODE;
}
static int runs(int d, struct rrp_transport *t) { uint32_t seen; return !rrp_deck_transport(d, t, &seen) && t->playing; }
static int playing(void) { return rrp_deck_may_play(0) || rrp_deck_may_play(1); }
static int which_now(void)                       /* with what is to be while a song plays */
{
    const int k = splash_which(), p = word("splash_playing", "none", "simple");
    return p < 2 && p < k && playing() ? p : k;
}

/* ---- the film ---- */
enum { IDLE, RUNS, OVER };                       /* OVER: its memory goes with the thread's next look */
static volatile int g_run;
static volatile const char *volatile g_ended;    /* why, by the drawing thread */
static int g_held;                               /* it came with both SHIFT */
static const char *volatile g_touched;           /* key thread: something acts */
static volatile unsigned g_touch_id;              /* which button, for the log */
static volatile int g_ask;                       /* is there time for it on its core? 1 = the menu's thread asks, 2 = the drawing thread says yes, 3 = nobody asks any more */
static volatile int g_hands;                     /* the key thread is to look while the picture runs */
static volatile long g_beat;                     /* the last picture */
static spd *g_s;
static uint16_t *g_strip;
static rrp_nap_t g_nap;
static int g_bench;                              /* the bench orders a fault, splash_bench: 1 = no memory, 2 = each picture is late, 3 = one hangs */
static int g_over;                               /* LOAD begins over a view of ours */
static int g_fps = FPS;
static int g_kind, g_slow, g_thread;             /* menu thread; g_slow: this player can not, until power off */
static int g_bad;                                /* films that came to nothing. One is bad luck: both sticks are read while the first one runs */
static void bad(void) { if (__sync_add_and_fetch(&g_bad, 1) > 1) g_slow = 1; }
static long g_t0;
static int g_lock, g_open, g_end;                /* ms after g_t0: the name is there, it opens, it is over */
static long g_b0; static int g_bp;               /* a beat (ms, our clock) and from one to the next; 0 = none */
static const int8_t FILM[] = { -1, -1, SPD_LOAD, SPD_NAME, SPD_EXPLODE, SPD_PAGE };      /* by SPLASH_ */

static int leads(struct rrp_transport *bt)       /* the deck whose song it goes by, -1 = none plays */
{
    int best = -1; struct rrp_transport t;
    for (int d = 0; d < 2; d++) {
        struct rrp_status st;
        if (!runs(d, &t)) continue;
        if (best < 0 || (!rrp_deck_status(d, &st) && st.master)) { best = d; *bt = t; }
    }
    return best;
}
/* LOAD: what is heard while it runs, and some seconds more. Only asked for, never waited for: without it the waveform is our own */
#define SONG_N (SPD_BARS * 6)                    /* 8 seconds: 150 moments each */
static int song_wave(spd *s)
{
    struct rrp_transport t = { 0, 0, 0 }; struct xrr_wave_bands w; const int d = leads(&t);
    if (d < 0 || !xrr_wave_hold || !xrr_wave_release || xrr_wave_hold(d, &w)) return 0;
    const int64_t at = t.elapsed_ms < 0 ? 0 : (int64_t)t.elapsed_ms * 150 / 1000;
    const int got = w.count >= SONG_N && at + SONG_N <= w.count && !spd_song(s, w.bands + at * 3, SONG_N);
    xrr_wave_release();
    return got;
}
/* The next beat of the song that leads, on our clock */
static void find_beat(long now)
{
    struct cdjv_beat *b = NULL; uint32_t room = 0;
    g_bp = 0;
    if (!cdjv_feed_grid || !cdjv_feed_check || cdjv_feed_check()) return;
    struct rrp_transport bt = { 0, 0, 0 }; const int best = leads(&bt);
    if (best < 0) return;
    const uint32_t n = cdjv_feed_grid(best, &b, &room);
    struct rrp_tempo tp = { 0, 0, 0, 0 };
    for (uint32_t i = 0; i + 1 < n; i++) {
        if ((int32_t)b[i].ms < bt.elapsed_ms) continue;
        int each = (int)(b[i + 1].ms - b[i].ms), to = (int)b[i].ms - bt.elapsed_ms;
        if (!rrp_deck_tempo(best, &tp) && tp.bpm && tp.own) { each = (int)((int64_t)each * tp.own / tp.bpm); to = (int)((int64_t)to * tp.own / tp.bpm); }
        if (each >= 250 && each <= 1200 && to < 2 * each) { g_bp = each; g_b0 = now + to; }
        break;
    }
    free(b);
}
static int on_beat(long t0, int ms)              /* this moment, moved to the nearest beat */
{
    if (!g_bp) return ms;
    long at = t0 + ms - g_b0;
    const int n = (int)((at + (at < 0 ? -g_bp : g_bp) / 2) / g_bp);
    return (int)(g_b0 + (long)n * g_bp - t0);
}
#define MOST_MS 4930                             /* with the beat too: never more than 5 s, the plane's way on and off included */
/* By SPD_: until the name, until it opens, until the end. LONG has a rhythm of its own: the name stands for 1.5 s, and it opens as quickly as ever.
 * What goes with All mods is not longer then */
static const int16_t MS[2][SPD_KINDS][3] = {
    { { 1950, 830, 1180 }, { 1150, 420, 820 }, { 540, 0, 720 }, { 1920, 790, 1290 }, { 1950, 830, 1180 }, { 1900, 790, 1310 } },
    { { 2200, 1500, 1180 }, { 1150, 420, 820 }, { 540, 0, 720 }, { 2120, 1490, 1290 }, { 2200, 1500, 1180 }, { 2100, 1490, 1310 } } };
static int g_calm;                               /* LONG */
static void plan(int kind, long now)
{
    const int l = word("splash_length", "short", "normal"), by = l == 0 ? 70 : 100;
    g_calm = l > 1;
    const int a = MS[g_calm][kind][0] * by / 100, b = MS[g_calm][kind][1] * by / 100, c = MS[g_calm][kind][2] * (by < 100 ? 80 : 100) / 100;
    g_t0 = now; g_lock = a; g_open = a + b; g_end = a + b + c;
    if (kind == SPD_BACK) return;
    find_beat(now);
    if (!g_bp) return;
    int lock = on_beat(now, a), many = (b * 7 / 8 + g_bp - 1) / g_bp;      /* whole beats, and long enough to be seen */
    while (lock + many * g_bp + c > MOST_MS) { if (many > 1 && (many - 1) * g_bp >= b * 5 / 8) many--; else lock -= g_bp; }
    if (lock < a * 3 / 4) return;
    g_lock = lock; g_open = lock + many * g_bp; g_end = g_open + c;
}
/* How much of the way to the name there is after u of its time, both 0..1024. The points leave the screen slowly, are quickest a little before the middle,
 * and settle: a curve of the third degree that begins with 0.85 of the mean speed and ends with 0.6 of it */
static int calm(int u) { const int64_t x = u; return (int)((((-563 * x >> 10) + 717) * x >> 10) + 870) * u >> 10; }
static int film_time(int ms)                     /* splash_draw's own time */
{
    const int lock = g_kind == SPD_BACK ? SPD_BACK_OPEN : SPD_LOCK, open = spd_open_at(g_kind), end = spd_end_at(g_kind);
    if (ms < 0) ms = 0;
    if (ms < g_lock) return g_calm && g_kind == SPD_EXPLODE ? calm(ms * 1024 / g_lock) * lock >> 10 : ms * lock / g_lock;
    if (ms < g_open) return lock + (ms - g_lock) * (open - lock) / (g_open - g_lock);
    return ms >= g_end ? end : open + (ms - g_open) * (end - open) / (g_end - g_open);
}
static int beat_now(long now)                    /* 0..255: up in a moment, down until the next one */
{
    if (!g_bp) return 0;
    long at = (now - g_b0) % g_bp; if (at < 0) at += g_bp;
    const int v = at < 40 ? (int)at * 255 / 40 : 255 * (int)(g_bp - at) / (g_bp - 40);
    return v * v / 255;
}
/* The light along the axis: the beat's; without one it rises and sinks once while the name of LONG stands */
static int lit_now(long now)
{
    const int ms = (int)(now - g_t0);
    if (g_bp || !g_calm || g_kind != SPD_EXPLODE || ms <= g_lock || ms >= g_open) return beat_now(now);
    const int p = (ms - g_lock) * 2048 / (g_open - g_lock);
    return sp_smooth(p < 1024 ? p : 2048 - p) * 255 >> 10;
}
static int view_comes(void) { return xrr_mods_on() && cdjv_view && cdjv_view() != VIEW_PLAYER && rrp_stock_play_screen() == 1; }

/* ---- the drawing thread ---- */
_Static_assert(SPD_MARKS == RRP_MARKS && SPD_STRIP <= RRP_ROWS, "splash_draw.h and display.h mean the same marks");
static struct { int own, y, h; const uint16_t *next; uint16_t *strip; uint32_t (*marks)[SPD_MARKS]; int rc, slot; long base, last, asked; int late, n, most, sum, begun, woken, beat, lit, alpha; } g_f;
static void draw_strip(void *a) { (void)a; spd_rows(g_s, g_f.y, g_f.h, g_f.strip, g_f.marks); }
static int strip(void *arg, const uint16_t *next, uint16_t *px, int y, int h, uint32_t (*marks)[RRP_MARKS])
{
    (void)arg;
    g_s->to = g_f.own ? g_s->from : next;
    if (!g_s->to && g_s->t >= spd_open_at(g_kind)) return -1;        /* what was to come next is not there any more */
    g_f.y = y; g_f.h = h; g_f.strip = px; g_f.marks = marks;
    return xrr_guarded(THIS, draw_strip, NULL);
}
static int g_song;                               /* LOAD has the song's own waveform */
static void song_it(void *a) { (void)a; if (!g_song) g_song = song_wave(g_s); }
static void begin_it(void *a) { (void)a; g_song = 0; spd_begin(g_s, g_kind); }
/* EXPLODE looks at the next screen before it opens: in strips, as the plane is not to be kept for longer */
static void look_strip(void *a) { spd_look(g_s, a, g_f.y, STRIP); }
static void pick_it(void *a) { spd_pick(g_s, a); }
static int look_at(void *arg, const uint16_t *next, uint16_t *px, int y, int h, uint32_t (*marks)[RRP_MARKS])
{
    (void)px; (void)h; (void)marks;
    g_f.y = y;
    return !next ? -1 : xrr_guarded(THIS, arg ? pick_it : look_strip, (void *)(uintptr_t)next);
}
static int looked(void)                          /* 0 = its points are there */
{
    int rc = 0;
    if (g_kind != SPD_EXPLODE || g_s->pts.ready > 1) return 0;
    for (int y = 0; y < SPD_H && !rc; y += STRIP) rc = g_f.own ? look_at(NULL, g_s->from, NULL, y, 0, NULL) : rrp_fb1_curtain_draw(g_strip, y, 0, look_at, NULL);
    return rc ? rc : g_f.own ? look_at(g_s, g_s->from, NULL, 0, 0, NULL) : rrp_fb1_curtain_draw(g_strip, 0, 0, look_at, g_s);
}
static long over(const char *why) { g_ended = why; __sync_val_compare_and_swap(&g_run, RUNS, OVER); return 0; }
static const char *who(void)                     /* another has the plane now: the log says who */
{
    static char is[96]; rrp_fb1_curtain_who(is, sizeof is);
    return *is ? is : "it was ended, and nobody said why";
}
static long picture(void)                        /* one of them; ms until the next one */
{
    long now = xrr_now_ms();
    if (!g_f.begun) {
        g_f.begun = 1;
        if (xrr_guarded(THIS, begin_it, NULL)) return over("it fell");
        if (g_kind == SPD_LOAD) { if (g_over) spd_dims(g_s); g_f.alpha = g_over ? 255 : 0; }      /* a view of ours goes dark on the plane; the player's own screen gets dark by the plane, which comes over it */
    }
    if (g_f.last && now - g_f.last > LATE_MS && ++g_f.late >= 2) { bad(); return over("late twice: not on this player"); }
    if (!g_f.last) g_f.base = now;
    g_f.last = now;
    int ms = (int)(now - g_t0), t = film_time(ms);
    if (g_kind == SPD_LOAD && t < SPD_DARK && !g_song && xrr_guarded(THIS, song_it, NULL)) return over("it fell");      /* it may be read just now; before the first bar it can still come in */
    if (!g_f.woken && ms >= g_open - WAKE_MS) { g_f.woken = 1; rrp_fb1_curtain_needs(); }
    if (t >= spd_open_at(g_kind) && !g_f.own) {                      /* what is next? */
        const int next = rrp_fb1_curtain_next();
        if (next < 0) return over(who());
        if (!next) {
            if (!g_f.asked) g_f.asked = now;
            if (view_comes() && now - g_f.asked < VIEW_MS) { t = spd_open_at(g_kind) - 1; g_t0 = now - g_open; }      /* a view is on its way: the name stands until then */
            else {
                if (splash_shot(g_s->from)) return over("no picture of the player's screen");
                g_f.own = 1; now = xrr_now_ms(); g_f.last = now; g_t0 = now - g_open; t = spd_open_at(g_kind);
            }
        }
    }
    if (g_bench > 1) usleep(g_bench == 2 ? 300000 : 900000);
    int y, h, rc = t >= spd_open_at(g_kind) ? looked() : 0;
    if (rc) return over(rc == -1 ? who() : xrr_fell(THIS) ? "it fell" : "what was next is gone");
    if (g_f.n == 0 || t / SPD_LIGHT != g_f.lit) { g_f.lit = t / SPD_LIGHT; g_f.beat = lit_now(now); }
    spd_frame(g_s, t, beat_now(now), g_f.beat, NULL, &y, &h);
    for (int j = y; j < y + h; j += STRIP) {
        rc = rrp_fb1_curtain_draw(g_strip, j, y + h - j < STRIP ? y + h - j : STRIP, strip, NULL);
        if (rc) return over(rc == -1 ? who() : xrr_fell(THIS) ? "it fell" : "what was next is gone");
    }
    const int left = g_end - (int)(now - g_t0);
    if (g_f.own && left < FADE_MS && t < spd_end_at(g_kind)) rrp_fb1_alpha(left * 255 / FADE_MS);      /* the player's own screen went on: softly over to it */
    if (g_kind == SPD_LOAD && g_f.alpha < 255) { const int a = t >= SPD_DARK ? 255 : t * 255 / SPD_DARK; if (a > g_f.alpha) { g_f.alpha = a; rrp_fb1_alpha(a); } }
    SET(g_beat, xrr_now_ms());
    const long done = xrr_now_ms();
    const int took = (int)(done - now); g_f.n++; g_f.sum += took; if (took > g_f.most) g_f.most = took;
    if (t >= spd_end_at(g_kind)) { rrp_fb1_curtain_end(); return over(NULL); }
    long due;
    do due = g_f.base + ++g_f.slot * 1000L / g_fps; while (due < done + REST_MS);
    return due - done;
}
/* Has its core time to spare? While both sticks are read and the modules begin there may be none for a second, and a film that begins then stands still at its
 * first picture. Four times a short sleep and as much work as a picture is, about 3 ms on the player; the work is done, and is not only started, when it should be */
static long own_ms(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t); return t.s * 1000L + t.ns / 1000000; }
static int time_to_spare(void)
{
    static volatile unsigned sum;
    for (int i = 0; i < 4; i++) {
        const long at = xrr_now_ms(), own = own_ms(); unsigned v = 0;
        usleep(10000);
        for (int k = 0; k < 600000; k++) v = v * 5 + (unsigned)k;
        sum = v;
        if (xrr_now_ms() - at > 10 + 2 * (own_ms() - own) + SOON_MS) return 0;
    }
    return 1;
}
static long look(void)
{
    const int run = GET(g_run);
    if (run == RUNS) return picture();
    if (run == IDLE && GET(g_ask) == 1) { if (!time_to_spare()) return 20; __sync_val_compare_and_swap(&g_ask, 1, 2); }
    if (run == OVER) {
        rrp_fb1_curtain_end();
        if (splash_shot_said() && g_f.own) xrr_log("%s", splash_shot_said());
        xrr_log("SPLASH_FILM %d pictures at %d a second, %d ms each (most %d), late %d%s", g_f.n, g_fps, g_f.n ? g_f.sum / g_f.n : 0, g_f.most, g_f.late, g_kind != SPD_LOAD ? "" : g_song ? ", the song's waveform" : ", its own waveform");
        if (!xrr_fell(THIS)) { free(g_s); free(g_strip); }           /* fallen: that memory may be damaged */
        g_s = NULL; g_strip = NULL;
        SET(g_run, IDLE);
        if (GET(g_ask) == 1) return 0;
    }
    return 10000;
}
static void *film_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("splash", "xrr-splash");
    xrr_thread_background("SPLASH");
    long wait = 0; unsigned seen = rrp_nap_seen(&g_nap);
    for (;;) {
        if (!rrp_nap(&g_nap, seen, (int)wait)) usleep((unsigned)(wait > 40 ? 40 : wait) * 1000);
        seen = rrp_nap_seen(&g_nap);
        wait = look();
    }
    return NULL;
}
static int start_thread(void)
{
    pthread_t th; pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 128 * 1024);
    const int rc = pthread_create(&th, &at, film_thread, NULL);
    pthread_attr_destroy(&at);
    return rc;
}

/* ---- the menu's thread ---- */
static int g_busy;                               /* it waited for time to spare, and there was none */
static const char *film_begin(int kind)          /* NULL = it runs, else why not */
{
    if (g_slow) return "it was too slow for this player";
    if (g_busy) { g_busy = 0; return "there was no time to spare on its core"; }
    if (xrr_fell(THIS)) return "it fell";
    if (GET(g_run) != IDLE) return "the last one is not gone yet";
    const int b = word("splash_bench", "nomem", "late"); char v[8]; g_bench = b < 2 ? b + 1 : xrr_cfg("splash_bench", v, sizeof v) && !strcmp(v, "hang") ? 3 : 0;
    spd *s = g_bench == 1 ? NULL : malloc(SPD_SIZE(kind)); uint16_t *strips = malloc(SPD_W * STRIP * 2);
    const char *why = !s || !strips ? "no memory" : kind != SPD_LOAD && splash_shot(s->from) ? "no picture of the screen" : !g_thread && start_thread() ? "no thread" : NULL;
    if (!why) { g_thread = 1; g_over = rrp_fb1_curtain(kind == SPD_LOAD ? NULL : s->from); if (g_over < 0) why = "no plane"; }
    if (why) { free(s); free(strips); return why; }
    memset(&g_f, 0, sizeof g_f);
    g_fps = !playing() ? FPS : word("splash_fps", "20", "30") == 0 ? 20 : FPS_SONG;
    g_s = s; g_strip = strips; g_kind = kind; g_ended = NULL;
    const long now = xrr_now_ms();
    plan(kind, now);
    SET(g_beat, now); SET(g_run, RUNS);
    rrp_nap_end(&g_nap);
    if (splash_shot_said()) xrr_log("%s", splash_shot_said());
    static const char *const KIND[SPD_KINDS] = { "transform", "short", "back", "explode", "load", "page turn" };
    xrr_log("SPLASH_FILM begins: %s, the name after %d ms, opens after %d, over after %d; %s%d", KIND[kind], g_lock, g_open, g_end, g_bp ? "a beat every ms: " : "no beat: ", g_bp);
    return NULL;
}

static int g_state;                              /* 0 waiting, 1 up, 2 done */
static int g_film, g_waits, g_again, g_first;    /* what is up is the film; a view is held back for it; asked for in Info; it is the one at power-on */
static long g_since, g_ready, g_last, g_early;
static int g_loaded, g_refused;
static const menu_look *g_look;
static uint16_t g_px[SP_MOST];
static void card_draw(void) { const long el = xrr_now_ms() - g_since; g_look->splash(g_px, el < 0 ? 0 : el > CARD_MS ? CARD_MS : el, CARD_MS, g_loaded, g_refused); }
int  splash_up(void) { return g_state == 1; }
int  splash_rest(void) { return g_state == 2; }
static void begun(long now, int film) { g_state = 1; g_film = film; g_since = g_last = now; g_touched = NULL; __atomic_add_fetch(&g_hands, 1, __ATOMIC_RELEASE); }
static void film_down(void) { rrp_fb1_curtain_end(); __sync_val_compare_and_swap(&g_run, RUNS, OVER); rrp_nap_end(&g_nap); }
void splash_hide(const char *why)
{
    if (g_state != 1) return;
    g_first = 0; SET(g_held, 0);
    if (g_film) film_down(); else rrp_fb1_hide();
    g_state = 2;
    __atomic_and_fetch(&g_hands, 0, __ATOMIC_RELEASE);
    xrr_log("SPLASH hidden after %ld ms (%s)", xrr_now_ms() - g_since, why);
}
void splash_early(void) { if (splash_which() > SPLASH_SIMPLE) { g_waits = 1; g_early = xrr_now_ms(); rrp_fb1_hold(g_early + HOLD_MS); } }
static void let_go(void) { if (g_waits) { g_waits = 0; rrp_fb1_hold(0); } }
static void left_out(const char *why)
{
    const long now = xrr_now_ms();
    g_state = 2; g_again = 0; let_go();
    xrr_log("SPLASH left out %ld ms after the modules: %s", g_ready ? now - g_ready : 0, why);
}
void splash_never(const char *why) { if (g_state == 1) splash_hide(why); else if (g_state == 0) left_out(why); }
int splash_first(void)
{
    if (g_state == 1) return g_first && !GET(g_touched);
    return g_state == 0 && g_waits && (g_ready ? xrr_now_ms() - g_ready < EARLY_MS && rrp_stock_message() <= 0 : xrr_now_ms() - g_early < KEYS_MS);
}
/* A message of the player's: 1 = it only tells something and goes by itself, or can be had again (319: settings are on the stick; the USB key shows it again).
 * The film goes on. 2 = a warning, a question, or a number nobody knows: that has to be seen */
static int message(void)
{
    const int line = rrp_stock_line(), box = rrp_stock_box();
    if (line > 0) return 2;
    if (box <= 0) return 0;
    const struct warn_text *t = warn_text ? warn_text(WT_BOX, box) : NULL;
    return t && t->grade == XRR_WARN_INFO && (t->ours || box == 319) ? 1 : 2;
}
/* 1 = there is, or nobody could tell; 0 = not yet; -1 = not for BUSY_MS */
static int time_there(long now)
{
    static long since;
    if (GET(g_ask) == 0) {
        if (!g_thread && start_thread()) return 1;                    /* film_begin tries again, and says it */
        g_thread = 1; since = now; SET(g_ask, 1); rrp_nap_end(&g_nap);
    }
    if (GET(g_ask) == 2) return 1;
    if (now - since < BUSY_MS) return 0;
    SET(g_ask, 3); return -1;
}
/* What stands in the way of it now, NULL = nothing. It waits then, and gives up only after PATIENCE */
static const char *in_the_way(long now, int shown, int film)
{
    if (rrp_stock_message() > 0) return "the player says something";
    if (shown) return "something of ours is open";
    if (xrr_warn_unread && xrr_warn_unread() && now - g_ready < READ_MS) return "a warning is to be read";
    if (!film || g_again) return NULL;
    const int there = time_there(now);
    if (there < 0 || (!there && now - g_ready > PATIENCE)) { g_busy = 1; return NULL; }      /* the card */
    return there ? NULL : "no time to spare on its core";
}
void splash_again(long now)
{
    g_state = 0; g_again = 1; g_ready = now - WAIT_MS;         /* at the next tick, the menu being closed */
    xrr_log("SPLASH again from MODS menu > Info");
}
/* Does ExtendRR.txt ask for this loaded module? A dynamic one starts either way and stays READY while off,
 * also with a value of its own ("colorfx = stock"): off is off or no line at all. */
static int asked_for(int i)
{
    int st; const char *nm = xrr_module_state(i, &st);
    char v[16];
    return st > 0 || (xrr_cfg(nm, v, sizeof v) && xrr_cfg_on(nm, 1));
}
static void count(void)
{
    g_loaded = g_refused = 0;
    for (int i = 0; i < xrr_module_count(); i++) {
        int st; xrr_module_state(i, &st);
        if (xrr_module_loaded(i)) g_loaded += asked_for(i); else if (st < 0) g_refused++;
    }
}
static int what_now(void) { const int is = splash_which(); return !g_again ? which_now() : is == SPLASH_INSTANT ? SPLASH_EXPLODE : is; }      /* asked for in Info: always something */
static void show(long now, const menu_look *look)
{
    const int is = splash_which(), k = what_now();
    g_again = 0;
    if (k == SPLASH_INSTANT) { g_state = 2; let_go(); xrr_log(is ? "SPLASH left out: a song plays" : "SPLASH off"); return; }
    count();
    const int film = k > SPLASH_SIMPLE; const char *why = film ? film_begin(FILM[k]) : NULL;
    if (film && !why) {
        g_first = g_waits; g_waits = 0; begun(now, 1);
        xrr_log("SPLASH shown 800x480 at 0,0: ExtendRR v%s, %d modules loaded, %d refused", XRR_VERSION, g_loaded, g_refused);
        return;
    }
    if (why) xrr_log("SPLASH_FILM not shown: %s. The small card in its place", why);
    let_go();
    look->reset(); g_look = look;
    const int x = (800 - look->sp_w) / 2, y = 182 - look->sp_h / 2 > 0 ? 182 - look->sp_h / 2 : 0;      /* its middle a little above the screen's */
    const rrp_view v = { look->sp_w, look->sp_h, x, y, look->sp_fade ? 0 : 255, g_px, card_draw, "splash", 1 };
    begun(now, 0);
    if (rrp_fb1_show(&v) == 0) xrr_log("SPLASH shown %dx%d at %d,%d: ExtendRR v%s, %d modules loaded, %d refused", look->sp_w, look->sp_h, x, y, XRR_VERSION, g_loaded, g_refused);
    else { g_state = 2; xrr_log("SPLASH fb1 not available -- not shown"); }
}
/* The one at power-on goes back to waiting and comes again from its beginning: once for each reason, else the player's screen has its turn */
static int from_the_start(int reason, const char *why)
{
    static int had;
    if (!g_first || had & reason) return 0;
    had |= reason;
    xrr_log("SPLASH waits: %s", why);
    film_down(); SET(g_ask, 0); g_first = 0; g_waits = 1; g_state = 0; __atomic_and_fetch(&g_hands, 0, __ATOMIC_RELEASE);
    return 1;
}
void splash_tick(long now, int shown, const menu_look *look)
{
    if (g_state == 2) return;
    if (g_state == 0) {
        if (g_waits) rrp_fb1_hold(now + HOLD_MS);
        if (g_waits && xrr_wave_hold && xrr_wave_release && splash_which() == SPLASH_LOAD) {      /* so that the song's waveform is read by the time it begins */
            struct rrp_transport t; struct xrr_wave_bands w; const int d = leads(&t);
            if (d >= 0 && !xrr_wave_hold(d, &w)) xrr_wave_release();
        }
        if (!xrr_core_ready()) return;
        if (!g_ready) g_ready = now;
        if (now - g_ready < WAIT_MS) return;
        static const char *was; static long at; static int said; const int k = what_now();
        const char *way = k == SPLASH_INSTANT ? NULL : in_the_way(now, shown, k > SPLASH_SIMPLE);
        if (way != was) { was = way; at = now; if (way) said = 0; }
        if (way && !said && now - at > 200) { said = 1; xrr_log("SPLASH waits: %s", way); }      /* less is only the look for time to spare */
        if (!way) { if (said) xrr_log("SPLASH comes %ld ms after the modules", now - g_ready); said = 0; show(now, look); }
        else if (now - g_ready > PATIENCE) { was = NULL; left_out(way); }
        return;
    }
    const char *touched = GET(g_touched);
    if (g_film ? message() > 1 : rrp_stock_message() > 0) {      /* first what it says (E-8307 as a stick goes in, 18h), then the whole film, unless a key was pressed or it opens already */
        if (!g_film || touched || now - g_since >= g_open || !from_the_start(1, "the player spoke in the middle of it")) splash_hide("the player says something");
        return;
    }
    if (touched) { xrr_log("SPLASH_TOUCH %s: %04x", touched, g_touch_id); splash_hide(touched); return; }
    if (g_film) {
        if (GET(g_run) != RUNS) { const char *why = (const char *)g_ended; splash_hide(why ? why : "it is over"); }
        else if (now - GET(g_beat) > STALL_MS && rrp_fb1_curtain_next() >= 0) {
            if (!GET(g_f.n) && from_the_start(2, "not one picture came, no time to spare on its core")) return;      /* its core filled up again. The screen is as it was, so nobody saw anything */
            bad(); splash_hide("no picture for half a second: not on this player");
        }
        return;
    }
    if (now - g_since >= CARD_MS) { splash_hide("3 s"); return; }
    if (!g_look->sp_fade) { if (now - g_last >= 100) { g_last = now; rrp_fb1_present(); } return; }      /* its bar fills */
    if (now - g_last < 30) return;
    const long el = now - g_since, left = CARD_MS - el;
    if (el < CARD_FADE + 60 || left < CARD_FADE) { g_last = now; rrp_fb1_alpha((int)(el < CARD_FADE ? el * 255 / CARD_FADE : left < CARD_FADE ? left * 255 / CARD_FADE : 255)); }
}
int splash_switch(int on)
{
    if (g_slow || which_now() <= SPLASH_SIMPLE || g_state == 1) return 0;
    const char *why = film_begin(on ? SPD_SHORT : SPD_BACK);
    if (why) { xrr_log("SPLASH_FILM not shown: %s", why); return 0; }
    begun(xrr_now_ms(), 1);
    xrr_log("SPLASH shown with All mods %s", on ? "ON" : "OFF");
    return 1;
}
int splash_shift(void)
{
    if (!xrr_cfg_on("splash_shift", 1)) return 0;
    SET(g_held, 1);
    if (splash_switch(1)) return 1;
    SET(g_held, 0);
    return 0;
}

/* ---- the key thread ---- */
void splash_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    (void)ch;
    (void)b;
    if (op != RRP_OP_DOWN || id == RRP_KEY_JOGTOUCH || !GET(g_hands)) return;
    if (GET(g_touched) || (id == RRP_KEY_SHIFT && GET(g_held))) return;
    g_touch_id = id;
    SET(g_touched, "a key");
}
