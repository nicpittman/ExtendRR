/* gridcheck.c -- ExtendRR: says when a song's beat grid is off, by how much, and what to press.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   warn_grid = off (default) / on
 *
 * Once for each song that is loaded: the player's own grid, as it stands in its memory, is held against the low band of the song's
 * waveform (gridfit.c). It looks and speaks, in the strip of the warnings (mods/warn), so on every screen; it never moves a grid by itself.
 * A grid that is off by the same everywhere is put right with one key: HOLD PUSH while the strip says so opens the player's own GRID
 * ADJUST, as ever, and then this turns its knob by the ms that were measured (platform/stockkey.h). The DJ is on that page, sees the lines
 * move, can turn on, and MENU > RESET sets it to 0, as rekordbox made it. Only on a deck that stands still: under one that plays the beat would jump.
 * When a grid was moved, it looks again and says that it fits now, or what is left.
 * The player itself keeps such a grid on the stick, as after every GRID ADJUST: the strip says so before the push.
 * Where gridfit.c hears no beat it can lay the lines on, or only for a part of the song, gridfix.c is asked whether the BPM is another one.
 * On the warnings' thread, ten times a second; the calculation runs once for a song and once more for each change of its grid.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/stockkey.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjview_draw.h"
#include "../cdjview/cdjfeed.h"
#include "../../ask/warn.h"
#include "../wave/wave.h"
#include "gridfit.h"
#include "gridfix.h"
#include "gridlog.h"
#include "gridcheck.h"
#include "../../ask/keys.h"

#define LOOK_MS   500
#define STILL_MS  1000                   /* a grid that is being moved: wait until it stood still for so long */
#define GIVE_UP_MS 60000                 /* no waveform by then: this song has none */
#define SHOW_MS   10000
#pragma weak xrr_gridlog_tick

XRR_MAY_LACK(xrr_screen_keys);               /* 1 = MENU alone is ours, and with SHIFT the stock one, also while GRID ADJUST is on */
XRR_MAY_LACK(xrr_key_alone);          /* 0 = MENU is on STOCK, or the rule does not hold */
static int stock_menu(void) { return !xrr_screen_keys || !xrr_screen_keys() || (xrr_key_alone && !xrr_key_alone(RRP_KEY_MENU)); }

static struct song { uint32_t id, grid, moving; long since, still; uint8_t done, told; int off; long offered; } g_s[2];      /* off: ms that one push takes away, 0 = none; offered: since when the strip says so */
static struct cdjv_beat *g_b; static uint32_t g_room;
static uint32_t *g_ms; static uint32_t g_ms_room;

static uint32_t mark(uint32_t n) { return ((n * 16777619u ^ g_b[0].ms) * 16777619u ^ g_b[n / 2].ms) * 16777619u ^ g_b[n - 1].ms; }      /* GRID ADJUST moves all of them */
static int stands(int d) { struct rrp_transport t; uint32_t seen = 0; return !rrp_deck_transport(d, &t, &seen) && !t.playing; }
static long g_now; static int g_was_on;                             /* GRID ADJUST, at the last look */
static void put_right(long now)                  /* ten times a second while one is offered */
{
    int open = g_s[0].off || g_s[1].off ? rrp_stock_grid() == 1 : 0, first = open && !g_was_on;
    g_was_on = open;
    for (int d = 0; d < 2; d++) {
        struct song *g = &g_s[d]; char words[32];
        if (!g->off) continue;
        if (now - g->offered > SHOW_MS + 1000) { g->off = 0; continue; }       /* nobody reads it any more: then a held knob is only that */
        if (!first || !stands(d) || rrp_stock_active_deck() != d) continue;
        int by = -g->off, rc = rrp_stock_grid_by(d, by); g->off = 0;
        xrr_log("GRIDCHECK deck=%d HOLD PUSH: the grid by %d ms, rc=%d", d + 1, by, rc);
        if (rc) continue;
        snprintf(words, sizeof words, "GRID MOVED %d MS", by < 0 ? -by : by);
        xrr_warn_say(&(struct xrr_warn){ d ? "grid2" : "grid1", XRR_WARN_INFO, d + 1, words, stock_menu() ? "TURN: finer. MENU: RESET to 0. HOLD PUSH: done and saved" : "TURN: finer. SHIFT + MENU: RESET to 0. HOLD PUSH: done, saved", 6000 });
    }
}
static void say(int d, const struct grid_fit *f, int before, int song, int grid)            /* song, grid: BPM x 100 when the grid has the wrong one, else 0 */
{
    static const char *const ID[2] = { "grid1", "grid2" };
    char words[32]; const char *plain = NULL; int grade = XRR_WARN_ATTENTION, ms = f->off_ms < 0 ? -f->off_ms : f->off_ms; uint32_t s = f->from_ms / 1000;
    if (song) {
        snprintf(words, sizeof words, "BPM %d.%02d, GRID SAYS %d.%02d", song / 100, song % 100, grid / 100, grid % 100);
        plain = "The BPM of the grid is wrong. Analyse it in rekordbox.";
    } else switch (f->what) {
    case GRID_SHIFTED: snprintf(words, sizeof words, "BEAT GRID %d MS %s", ms, f->off_ms > 0 ? "LATE" : "EARLY");
        if (rrp_stock_grid() == 1) plain = "TURN until the red lines are on the kicks. HOLD PUSH: done";
        else if (!rrp_stock_grid_ready() || !stands(d)) plain = "HOLD PUSH, then TURN until the red lines are on the kicks.";
        else { plain = rrp_stock_active_deck() == d ? "HOLD PUSH: moves it onto the kicks and saves it." : d ? "DECK 2, then HOLD PUSH: moves it onto the kicks, saves it." : "DECK 1, then HOLD PUSH: moves it onto the kicks, saves it."; g_s[d].off = f->off_ms; g_s[d].offered = g_now; }
        break;
    case GRID_BETWEEN: snprintf(words, sizeof words, "BEAT GRID HALF A BEAT OFF"); plain = stock_menu() ? "CUE on a kick. HOLD PUSH, then MENU: SNAP GRID CUE." : "CUE on a kick. HOLD PUSH, then SHIFT + MENU: SNAP GRID CUE."; break;
    case GRID_PART:    snprintf(words, sizeof words, "GRID %d MS OFF FROM %u:%02u", ms, (unsigned)(s / 60), (unsigned)(s % 60)); plain = "SYNC is not reliable there. Mix that part by ear."; break;
    default:           xrr_warn_done(ID[d]); if (f->what != GRID_FITS || !before) return;
                       snprintf(words, sizeof words, "BEAT GRID FITS NOW"); grade = XRR_WARN_INFO; if (rrp_stock_grid() == 1) plain = "HOLD PUSH: done"; break;
    }
    xrr_warn_say(&(struct xrr_warn){ ID[d], grade, d + 1, words, plain, grade == XRR_WARN_INFO ? 3000 : SHOW_MS });
}
static void look(int d, long now)
{
    static const char *const WHAT[] = { "cannot tell", "fits", "is shifted", "is half a beat off", "does not fit in one part" };
    struct song *g = &g_s[d]; uint32_t state, id; int kind;
    if (rrp_deck_rec(d, &state, &kind, &id) || state != RRP_DECK_LOADED) { if (g->told) xrr_warn_done(d ? "grid2" : "grid1"); memset(g, 0, sizeof *g); return; }
    if (!g->since || g->id != id) { if (g->told) xrr_warn_done(d ? "grid2" : "grid1"); *g = (struct song){ .id = id, .since = now ? now : 1 }; }
    uint32_t n = cdjv_feed_grid(d, &g_b, &g_room), m = n ? mark(n) : 0;
    if (!n) return;
    if (m != g->moving) { g->moving = m; g->still = now; }
    if (g->done && m == g->grid) return;
    if (now - g->still < STILL_MS) return;
    struct xrr_wave_bands w;
    if (xrr_wave_hold(d, &w)) {                                                /* it may take some seconds; asking keeps the reader at it */
        if (now - g->since < GIVE_UP_MS || xrr_wave_reading(d)) return;
        g->done = 1; g->grid = m; xrr_log("GRIDCHECK deck=%d no waveform", d + 1); return;
    }
    struct grid_fit f; struct grid_line l; int song = 0, grid = 0; memset(&f, 0, sizeof f);
    if (n > g_ms_room) { uint32_t *p = realloc(g_ms, n * sizeof *p); if (p) { g_ms = p; g_ms_room = n; } }
    if (n <= g_ms_room) { for (uint32_t i = 0; i < n; i++) g_ms[i] = g_b[i].ms; grid_fit(g_ms, n, w.bands, w.count, &f); }
    if (n <= g_ms_room && (f.what == GRID_UNKNOWN || f.what == GRID_PART) && !grid_line(g_ms, n, w.bands, w.count, &l) && !grid_line_bpm(&l, g_ms, n, &song, &grid)) song = 0;
    xrr_wave_release();
    int before = g->told; g->done = 1; g->off = 0; g->grid = m; g->told = f.what > GRID_FITS || song;
    xrr_log("GRIDCHECK deck=%d %s: %d ms, from %u ms, %u of %u parts heard, %u fit", d + 1, WHAT[f.what], f.off_ms, (unsigned)f.from_ms, f.heard, f.parts, f.fits);
    if (song) xrr_log("GRIDCHECK deck=%d the song's BPM is %d.%02d, the grid's %d.%02d", d + 1, song / 100, song % 100, grid / 100, grid % 100);
    say(d, &f, before, song, grid);
}
void xrr_gridcheck_tick(long now)
{
    static long at; static int was, known;
    g_now = now;
    if (xrr_gridlog_tick) xrr_gridlog_tick(now);
    int on = xrr_cfg_on("warn_grid", 0);
    if (!on && !was) return;
    if (on && (g_s[0].off || g_s[1].off)) put_right(now);
    if (at && now - at < LOOK_MS) return;
    at = now ? now : 1;
    if (!on) { for (int d = 0; d < 2; d++) if (g_s[d].told) xrr_warn_done(d ? "grid2" : "grid1"); memset(g_s, 0, sizeof g_s); free(g_b); free(g_ms); g_b = NULL; g_ms = NULL; g_room = g_ms_room = 0; was = 0; return; }
    if (!was) {
        was = 1; const char *bad = cdjv_feed_check(); known = !bad && xrr_wave_reader() >= 0;
        if (!known) xrr_log("GRIDCHECK_REFUSED %s", bad ? bad : "no reader for the waveforms");
    }
    if (known) for (int d = 0; d < 2; d++) look(d, now);
}
