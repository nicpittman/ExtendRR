/* gridlog.c -- ExtendRR: writes into the log what a check of the beat grids would do to each song that is loaded.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only with debug = on, and it moves nothing: it is there to learn from real songs whether a grid may ever be put right by itself. One line a
 * load, on all decks, without the song's name; the number is made from its waveform, so the same song has the same one on every deck and stick:
 *
 *   GRIDLOG deck 1 song 3fa91c02: 640 beats at 128.00, moved by hand 0 ms | check: move -40 ms | line: move -39 ms, worst 41 ms, sure, by itself
 *   yes | kicks 98 % peak 2.10 margin 3.4 own 1 near 1.00 beside 1 % odd 0 % spread 2.4 ms | 3.1 + 12.4 ms of processor, 18 ms in all
 *
 * check = gridfit.c (Grid check today), line = gridfix.c; both say which way the lines would go, + = later. "By itself" is the strictest rule:
 * both say the same, sure, 25 ms or more, less than a quarter of a beat, and nobody moved this grid by hand. When every deck has stood still for
 * 20 seconds, and when debug goes off, a line with the sums since power on. (No "not" in these lines: core/xrr_core.c takes that for a fault.)
 *
 * On a thread of its own that only gets idle time of cpu1. It waits while a deck loads and while the player records: what is gone by then is only
 * counted. With warnings = off there is nobody to start it.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjview_draw.h"
#include "../cdjview/cdjfeed.h"
#include "../decks/decks.h"
#include "../../ask/beatgrid.h"
#include "../wave/wave.h"
#include "gridfit.h"
#include "gridfix.h"
#include "gridlog.h"
#include "../deckc/dc_song.h"

#ifndef LOOK_MS                          /* the test has its own */
#define LOOK_MS  500
#define STILL_MS 1000                    /* a grid that was just built or moved */
#define GIVE_MS  60000                   /* no beats or no waveform by then: it has none */
#define QUIET_MS 20000
#endif
enum { DECKS = 4, SONGS = 512 };
enum { WHY_NONE, WHY_GONE, WHY_LOADS, WHY_RECORDS, WHY_NO_DATA, WHY_N };
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

XRR_MAY_LACK(dc_room_offset);                 /* deckc/dc_room.c: ms the player adds to every beat */
XRR_MAY_LACK(xd_get);

static int g_want, g_runs, g_extra;                                     /* extra: 1 = an extra deck loads, 2 = one plays; set by the warnings' thread, which may wait for their lock */
/* a song of an extra deck: FREE and HALF belong to the one who gives it, FULL to the thread here */
enum { FREE, HALF, FULL };
static struct given { int st, by; uint32_t *ms, n, count; uint8_t *bands; } g_in[DECKS];
static struct seen { uint32_t id, grid; long still, asked; uint8_t on, done, why; } g_s[2];
static struct { unsigned loads, done, not[WHY_N], check[5], line[5], same, sure, self, songs, told; long us, most; } S;
static uint32_t g_songs[SONGS];
static struct cdjv_beat *g_b; static uint32_t g_room, *g_ms, g_ms_room;

static long cpu_us(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t); return (long)(t.s % 1000) * 1000000L + t.ns / 1000; }
static uint32_t number(const uint8_t *b, uint32_t count) { uint32_t h = 2166136261u ^ count; for (uint32_t i = 0; i < count * 3; i += 31) h = (h ^ b[i]) * 16777619u; return h; }
static int busy(void)                    /* the player loads or records: enum above, 0 = no */
{
    for (int d = 0; d < 2; d++) if (rrp_deck_loading(d)) return WHY_LOADS;
    return GET(g_extra) & 1 ? WHY_LOADS : rrp_stock_records() ? WHY_RECORDS : 0;
}
static void measure(int d, const uint32_t *ms, uint32_t n, const uint8_t *bands, uint32_t count, int by)
{
    struct grid_fit f; struct grid_line l; char check[40], line[40]; memset(&f, 0, sizeof f);
    long wall = xrr_now_ms(), t0 = cpu_us(); grid_fit(ms, n, bands, count, &f);
    long t1 = cpu_us(); int rc = grid_line(ms, n, bands, count, &l);
    long t2 = cpu_us(); wall = xrr_now_ms() - wall;
    uint32_t id = number(bands, count), wide = ms[n - 1] - ms[0]; int bpm = wide ? (int)((6000000ull * (n - 1) + wide / 2) / wide) : 0, sure = grid_line_sure(&l);
    int same = f.what == GRID_SHIFTED && l.what == GF_MOVE && abs(l.move + f.off_ms) <= 8;
    int self = same && sure && abs(l.move) >= GRID_LIMIT_MS && (uint32_t)abs(l.move) * 4 * (n - 1) < wide && !by;
    static const char *const CHECK[] = { "unclear", "fits", "", "half a beat off", "" }, *const LINE[] = { "unclear", "fits", "", "", "no single tempo" };
    snprintf(check, sizeof check, "%s", CHECK[f.what]); snprintf(line, sizeof line, "%s", LINE[l.what]);
    if (f.what == GRID_SHIFTED) snprintf(check, sizeof check, "move %+d ms", -f.off_ms);
    if (f.what == GRID_PART) snprintf(check, sizeof check, "%+d ms off from %u s", f.off_ms, (unsigned)(f.from_ms / 1000));
    if (l.what == GF_MOVE) snprintf(line, sizeof line, "move %+d ms", l.move);
    if (l.what == GF_BPM) snprintf(line, sizeof line, "BPM is %d.%02d", l.bpm_x100 / 100, l.bpm_x100 % 100);
    xrr_log("GRIDLOG deck %d song %08x: %u beats at %d.%02d, moved by hand %d ms | check: %s | line: %s, worst %d ms, %s, by itself %s | "
            "kicks %d %% peak %.2f margin %.1f own %d near %.2f beside %d %% odd %d %% spread %.1f ms | %ld.%ld + %ld.%ld ms of processor, %ld ms in all%s",
            d + 1, (unsigned)id, (unsigned)n, bpm / 100, bpm % 100, by, check, line, l.worst, sure ? "sure" : "unsure", self ? "yes" : "no",
            (int)(l.share * 100 + .5f), (double)l.peak, (double)(l.margin > 99 ? 99 : l.margin), l.own, (double)l.near, (int)(l.bad * 100 + .5f), (int)(l.odd * 100 + .5f), (double)l.spread,
            (t1 - t0) / 1000, (t1 - t0) / 100 % 10, (t2 - t1) / 1000, (t2 - t1) / 100 % 10, wall, rc ? ", NO MEMORY" : "");
    S.done++; S.check[f.what]++; S.line[l.what]++; S.same += same; S.sure += sure; S.self += self; S.us += t2 - t0; if (t2 - t0 > S.most) S.most = t2 - t0;
    unsigned k = 0; while (k < S.songs && g_songs[k] != id) k++;
    if (k == S.songs && k < SONGS) g_songs[S.songs++] = id;
}
static void sums(void)
{
    if (S.told == S.loads) return;
    S.told = S.loads;
    xrr_log("GRIDLOG so far: %u loads, %u measured, %u songs; left out: %u gone too soon, %u the player loaded, %u it recorded, %u no beats or waveform | check: %u fit, %u move, %u half a beat, %u in a part, %u unclear | "
            "line: %u fit, %u move, %u other BPM, %u no single tempo, %u unclear | both move the same %u, sure %u, by itself %u | %ld ms of processor, at most %ld for one",
            S.loads, S.done, S.songs, S.not[WHY_GONE], S.not[WHY_LOADS], S.not[WHY_RECORDS], S.not[WHY_NO_DATA], S.check[GRID_FITS], S.check[GRID_SHIFTED], S.check[GRID_BETWEEN], S.check[GRID_PART], S.check[GRID_UNKNOWN],
            S.line[GF_FITS], S.line[GF_MOVE], S.line[GF_BPM], S.line[GF_CHANGES], S.line[GF_CANNOT], S.same, S.sure, S.self, S.us / 1000, S.most / 1000);
}
static uint32_t *room_for(uint32_t n)
{
    if (n > g_ms_room) { uint32_t *p = realloc(g_ms, n * sizeof *p); if (!p) return NULL; g_ms = p; g_ms_room = n; }
    return g_ms;
}
static void drop(struct seen *g) { if (g->on && !g->done) S.not[g->why ? g->why : WHY_GONE]++; memset(g, 0, sizeof *g); }
static void look(int d, long now)                                       /* deck 1 or 2: as gridcheck.c, but once for a load */
{
    struct seen *g = &g_s[d]; uint32_t state, id, n, m = 0; int kind, why; struct xrr_wave_bands w;
    if (rrp_deck_rec(d, &state, &kind, &id) || state != RRP_DECK_LOADED) { drop(g); return; }
    if (!g->on || g->id != id) { drop(g); *g = (struct seen){ .id = id, .on = 1, .still = now }; S.loads++; }
    if (g->done) return;
    if ((why = busy())) { g->why = (uint8_t)why; g->asked = 0; return; }
    if (!g->asked) g->asked = now;
    g->why = now - g->asked >= GIVE_MS ? WHY_NO_DATA : WHY_GONE;
    if ((n = cdjv_feed_grid(d, &g_b, &g_room)) > 1) m = (n * 16777619u ^ g_b[0].ms) * 16777619u ^ g_b[n - 1].ms;
    if (m != g->grid) { g->grid = m; g->still = now; }
    if (n > 1 && now - g->still < STILL_MS) return;
    if (n < 2 || xrr_wave_hold(d, &w)) {
        if (g->why == WHY_NO_DATA && (n < 2 || !xrr_wave_reading(d))) { xrr_log("GRIDLOG deck %d: %s", d + 1, n < 2 ? "no beat grid" : "no waveform"); drop(g); g->on = g->done = 1; g->id = id; }
        return;
    }
    uint32_t *ms = room_for(n); uint8_t *bands = ms ? malloc((size_t)w.count * 3) : NULL;
    if (bands) memcpy(bands, w.bands, (size_t)w.count * 3);             /* measuring can take long at this rank, and no old waveform is freed while one is held */
    xrr_wave_release();
    if (bands) { for (uint32_t i = 0; i < n; i++) ms[i] = g_b[i].ms; measure(d, ms, n, bands, w.count, dc_room_offset ? (int)dc_room_offset(d) : 0); free(bands); }
    g->done = 1;
}
static void take(int d)                                                 /* an extra deck's */
{
    struct given *g = &g_in[d];
    if (GET(g->st) != FULL || busy()) return;
    S.loads++; measure(d, g->ms, g->n, g->bands, g->count, g->by);
    free(g->ms); free(g->bands); g->ms = NULL; g->bands = NULL; SET(g->st, FREE);
}
static int plays(void)
{
    for (int d = 0; d < 2; d++) if (rrp_deck_may_play(d)) return 1;
    return GET(g_extra) >> 1;
}
static void *work(void *a)
{
    long quiet = xrr_now_ms(); unsigned seen = 0; (void)a;
    xrr_thread_tag("gridlog", "xrr-gridlog"); xrr_thread_background("GRIDLOG");
    while (GET(g_want)) {
        long now = xrr_now_ms();
        for (int d = 0; d < 2; d++) look(d, now);
        for (int d = 2; d < DECKS; d++) take(d);
        if (plays() || seen != S.loads + S.done) { quiet = now; seen = S.loads + S.done; }
        if (now - quiet >= QUIET_MS) sums();
        usleep(LOOK_MS * 1000);
    }
    for (int d = 0; d < 2; d++) drop(&g_s[d]);
    sums();
    free(g_b); free(g_ms); g_b = NULL; g_ms = NULL; g_room = g_ms_room = 0;
    SET(g_runs, 0);
    return NULL;
}
void xrr_gridlog_tick(long now)
{
    static long at; static int known;
    if (at && now - at < LOOK_MS) return;
    at = now ? now : 1;
    int on = xrr_cfg_on("debug", 0), extra = 0;
    for (int x = 0; on && xd_get && x < XD_MAX; x++) { struct xd_info i; if (!xd_get(x, &i)) extra |= xd_loads(&i) | (i.state == XD_PLAYING) << 1; }
    SET(g_extra, extra);
    if (!on || known < 0) { SET(g_want, 0); return; }
    if (GET(g_runs)) return;
    const char *bad = cdjv_feed_check();
    known = !bad && xrr_wave_reader() >= 0 ? 1 : -1;
    if (known < 0) { xrr_log("GRIDLOG_REFUSED %s", bad ? bad : "no reader for the waveforms"); return; }
    pthread_t t; pthread_attr_t at_; SET(g_want, 1); SET(g_runs, 1);
    pthread_attr_init(&at_); pthread_attr_setdetachstate(&at_, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at_, 64 * 1024);
    if (pthread_create(&t, &at_, work, NULL)) { known = -1; SET(g_runs, 0); xrr_log("GRIDLOG_REFUSED no thread"); }
    pthread_attr_destroy(&at_);
}
void xrr_gridlog_beats(int d, const struct bm_beat *b, uint32_t n, int by)
{
    struct given *g = d >= 2 && d < DECKS ? &g_in[d] : NULL;
    if (!g || !GET(g_want) || GET(g->st) == FULL || n < 2) return;
    uint32_t *ms = realloc(g->ms, n * sizeof *ms); if (!ms) return;
    for (uint32_t i = 0; i < n; i++) ms[i] = b[i].ms;
    g->ms = ms; g->n = n; g->by = by; SET(g->st, HALF);
}
void xrr_gridlog_bands(int d, const uint8_t *w, uint32_t count)
{
    struct given *g = d >= 2 && d < DECKS ? &g_in[d] : NULL;
    if (!g || GET(g->st) != HALF) return;
    uint8_t *b = GET(g_want) ? malloc((size_t)count * 3) : NULL;
    if (!b) { free(g->ms); g->ms = NULL; SET(g->st, FREE); return; }
    memcpy(b, w, (size_t)count * 3); g->bands = b; g->count = count; SET(g->st, FULL);
}
