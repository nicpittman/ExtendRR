/* tests_live.c -- ExtendRR: MODS menu > More > Tests > Live log: the last lines of our log while things happen (see tests.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h over the follower of ask/loglive.h (no such file in the build: no page, and no line in Tests).
 * TURN chooses which lines: all, warnings, the processor, keys, the sound. PUSH stops the paper, then TURN goes back through it and the
 * line under the cursor stands below in full; PUSH again goes on. DECK 1/2 keeps the last four lines at the bottom of the screen
 * after the menu is closed, until it is pressed here again: they take no key.
 *
 * Keys are in the log only while "Debug log" is on. The page says so.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "../../ask/page.h"
#include "../../ask/loglive.h"
#include "tests.h"

extern __typeof__(loglive_open) loglive_open __attribute__((weak));
extern __typeof__(loglive_close) loglive_close __attribute__((weak));
extern __typeof__(loglive_poll) loglive_poll __attribute__((weak));
extern __typeof__(loglive_word) loglive_word __attribute__((weak));
extern __typeof__(loglive_last) loglive_last __attribute__((weak));
extern __typeof__(loglive_first) loglive_first __attribute__((weak));
extern __typeof__(loglive_line) loglive_line __attribute__((weak));
extern __typeof__(loglive_split) loglive_split __attribute__((weak));
extern __typeof__(xrr_monitor_strip) xrr_monitor_strip __attribute__((weak));
int ts_live_there(void) { return loglive_open != NULL; }

#define HELD   120                               /* lines a filter keeps */
#define WIDE   240
#define LINE_H 15
enum { ALL_, WARN, CPU_, KEYS_, SOUND_, FILTERS };
static const char *const NAME[FILTERS] = { "ALL", "WARNINGS", "PROCESSOR", "KEYS", "SOUND" };
static const char *const WORDS[FILTERS][9] = { [WARN] = { "warn", "refused", "failed", "xrun", "error", "stopped", "not started", "look at this" }, [CPU_] = { "cpu", "prof", "headroom", "mem ", "_stat" },
                                               [KEYS_] = { "key", "menu_" }, [SOUND_] = { "audio", "xrun", "_sound", "dropout", "decktest" } };
struct kept { char t[HELD][WIDE]; long n; };     /* n: how many came so far; line k is at k % HELD */
static struct loglive *g_log;
static struct kept *g_kept;
static struct { int filter, pause, dead; long seen, at; } P;

static int has(const char *t, const char *word)  /* word in small letters */
{
    size_t n = strlen(word);
    for (; *t; t++) {
        size_t i = 0;
        while (i < n) { char c = t[i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != word[i]) break; i++; }
        if (i == n) return 1;
    }
    return 0;
}
static int wanted(const char *t) { if (P.filter == ALL_) return 1; for (int i = 0; WORDS[P.filter][i]; i++) if (has(t, WORDS[P.filter][i])) return 1; return 0; }
static void clean(char *t)                       /* a letter that was cut, or is none */
{
    for (unsigned char *p = (unsigned char *)t; *p; p++) if (*p < 32 || *p == 127) *p = '?'; else if (*p >= 0xc0 && !p[1]) *p = 0;
}
static int pull(void)                            /* new lines into g_kept. 1 = there were some */
{
    long behind = 1, ms; int any = 0;
    if (!g_log || !g_kept) return 0;
    for (int i = 0; i < 4 && behind > 0; i++) {
        loglive_poll(g_log, &behind);
        long last = loglive_last(g_log), from = loglive_first(g_log);
        if (P.seen < from - 1) P.seen = from - 1;
        while (P.seen < last) {
            const char *line = loglive_line(g_log, ++P.seen), *say = loglive_split(line, &ms, NULL);
            if (!say[0] || !wanted(say)) continue;
            char *to = g_kept->t[g_kept->n++ % HELD];
            if (ms >= 0) snprintf(to, WIDE, "%ld:%02ld  %s", ms / 60000, ms / 1000 % 60, say); else snprintf(to, WIDE, "%s", say);
            clean(to); any = 1;
        }
    }
    return any;
}
static void anew(void) { if (g_kept) g_kept->n = 0; if (g_log) { P.seen = loglive_last(g_log); loglive_word(g_log, P.filter ? " tid=" : NULL); } pull(); }      /* a kind: from the start of the log (loglive.h) */

/* ---- the lines that stay (poll thread: a follower of its own) ---- */
#define SW 792                                   /* 800 wide would stand alone and take CDJ View down (platform/display.c) */
#define SH 66
static int g_stay;
static struct loglive *g_slog;
static uint16_t *g_spx;
static char g_stext[4][WIDE];
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
int ts_live_strip(int on)                        /* any thread */
{
    if (on > 0 && xrr_monitor_strip) xrr_monitor_strip(0);
    if (on >= 0) __atomic_store_n(&g_stay, on, __ATOMIC_RELEASE);
    return __atomic_load_n(&g_stay, __ATOMIC_ACQUIRE);
}
static void draw_strip(void)
{
    const ui_surface s = { g_spx, SW, SH };
    pthread_mutex_lock(&g_mx);
    ui_fill(&s, 0, 0, SW, SH, UI_BLACK); ui_fill(&s, 0, 0, SW, 1, UI_CYAN);
    for (int i = 0; i < 4; i++) ui_text_fit(&s, 8, 6 + i * LINE_H, SW - 16, &UI_S, g_stext[i], has(g_stext[i], "warn") || has(g_stext[i], "refused") || has(g_stext[i], "failed") ? UI_AMBER : UI_WHITE, UI_BLACK);
    pthread_mutex_unlock(&g_mx);
}
void ts_live_tick(void)
{
    static rrp_view v = { SW, SH, (800 - SW) / 2, 480 - SH, 235, NULL, draw_strip, "live log", 1 };
    int want = __atomic_load_n(&g_stay, __ATOMIC_ACQUIRE) && xrr_mods_on(), changed = 0;
    if (!loglive_open || (!want && !g_slog)) return;
    if (!want) { if (xrr_note_mine(&v)) xrr_note(NULL, 1); loglive_close(g_slog); g_slog = NULL; return; }       /* the picture stays: the menu's thread may be drawing it */
    if (!g_slog) {
        if (!g_spx && !(g_spx = calloc(SW * SH, 2))) return;
        if (!(g_slog = loglive_open(NULL))) return;
        v.px = g_spx; changed = 1;
    }
    long behind = 1, ms;
    for (int i = 0; i < 4 && behind > 0; i++) if (loglive_poll(g_slog, &behind) > 0) changed = 1;
    if (changed) {
        long last = loglive_last(g_slog), first = loglive_first(g_slog);
        pthread_mutex_lock(&g_mx);
        for (int i = 0; i < 4; i++) {
            long nr = last - 3 + i;
            const char *say = nr >= first ? loglive_split(loglive_line(g_slog, nr), &ms, NULL) : "";
            if (!say[0]) g_stext[i][0] = 0; else snprintf(g_stext[i], WIDE, "%ld:%02ld  %s", ms / 60000, ms / 1000 % 60, say);
            clean(g_stext[i]);
        }
        pthread_mutex_unlock(&g_mx);
    }
    if (xrr_note_mine(&v)) xrr_note(&v, changed);
}

/* ---- the page ---- */
static void page_open(void)
{
    P.pause = 0;
    g_log = loglive_open ? loglive_open(NULL) : NULL; g_kept = g_log ? calloc(1, sizeof *g_kept) : NULL;
    P.dead = !g_log || !g_kept; P.seen = 0;
    pull();
}
static void page_close(void) { if (g_log) loglive_close(g_log); free(g_kept); g_log = NULL; g_kept = NULL; }
static int page_turn(int d, int fast)
{
    if (P.pause) {
        long to = P.at + (fast ? 5 * d : d), first = g_kept ? g_kept->n - HELD : 0, last = g_kept ? g_kept->n - 1 : 0;
        to = to < first ? first : to; to = to < 0 ? 0 : to > last ? last : to;
        if (to == P.at) return 0;
        P.at = to; return 1;
    }
    int to = P.filter + d;
    if (to < 0 || to >= FILTERS) return 0;
    P.filter = to; anew();
    return 1;
}
static int page_push(void)
{
    if (P.dead || (!P.pause && !g_kept->n)) return 0;
    P.pause = !P.pause; P.at = g_kept->n - 1;
    if (!P.pause) pull();
    return 1;
}
static int page_back(void) { if (!P.pause) return 0; P.pause = 0; pull(); return 1; }
static int page_deck(int shift) { (void)shift; if (P.dead) return 0; ts_live_strip(!ts_live_strip(-1)); return 1; }
static int page_tick(long now)
{
    static long at; int changed = 0;
    if (!P.pause && now - at >= 200) { at = now; changed = pull(); }
    return changed;
}
static void page_keys(const char *w[3]) { w[0] = P.dead ? NULL : P.pause ? "read back" : "choose"; w[1] = P.dead ? NULL : P.pause ? "continue" : "pause"; w[2] = P.pause ? "continue" : "back"; }
static void draw(const page_pen *p)
{
    const ui_surface s = { p->px, p->stride, p->y + p->h };
    int x = p->x, foot = p->y + p->h - 14, below = P.pause ? 66 : 0, top = p->y + p->chip_h + 8, rows = (foot - 6 - below - top) / LINE_H;
    if (P.dead) { ui_text(&s, p->x, p->y + 92, &UI_B, "No log to show", UI_AMBER, UI_BLACK); return; }
    for (int i = 0; i < FILTERS; i++) x = p->chip(x, p->y, NAME[i], i == P.filter ? PEN_NOW : PEN_PLAIN) + 5;
    long last = P.pause ? P.at + rows / 3 : g_kept->n - 1, oldest = g_kept->n > HELD ? g_kept->n - HELD : 0;
    if (last > g_kept->n - 1) last = g_kept->n - 1;
    if (last < oldest + rows - 1) last = oldest + rows - 1;
    for (int i = 0; i < rows; i++) {
        long nr = last - rows + 1 + i;
        if (nr < oldest || nr >= g_kept->n) continue;
        const char *t = g_kept->t[nr % HELD]; int y = top + i * LINE_H, on = P.pause && nr == P.at;
        int bad = P.filter != WARN && (has(t, "warn") || has(t, "refused") || has(t, "failed"));
        if (on) ui_fill(&s, p->x - 4, y - 3, p->w + 8, LINE_H, UI_SELECT);
        ui_text_fit(&s, p->x, y, p->w, &UI_S, t, on ? UI_BLACK : bad ? UI_AMBER : UI_WHITE, on ? UI_SELECT : UI_BLACK);
    }
    if (!g_kept->n) {
        int off = P.filter == KEYS_ && !xrr_cfg_on("debug", 0);
        ui_text_fit(&s, p->x, top + 40, p->w, &UI_S, off ? "Buttons are logged only while" : "No lines of this kind yet.", UI_GREY, UI_BLACK);
        if (off) ui_text_fit(&s, p->x, top + 56, p->w, &UI_S, "Advanced > Debug log is on.", UI_GREY, UI_BLACK);
    }
    if (P.pause && P.at < g_kept->n && P.at >= oldest) {         /* the whole line, in at most four */
        const char *t = g_kept->t[P.at % HELD]; int y = foot - below;
        ui_fill(&s, p->x, y - 4, p->w, 1, UI_LINE);
        for (int k = 0; k < 4 && *t; k++) {
            char b[WIDE]; size_t n = strlen(t), fit = n;
            memcpy(b, t, n + 1);
            while (fit > 1 && ui_text_w(&UI_S, b) > p->w) b[--fit] = 0;
            ui_text(&s, p->x, y + 2 + k * LINE_H, &UI_S, b, UI_WHITE, UI_BLACK);
            t += fit; while (*t == ' ') t++;
        }
    }
    ui_text_fit(&s, p->x, foot, p->w, &UI_S, ts_live_strip(-1) ? "DECK 1/2: hide the lines on the other screens" : "DECK 1/2: show the last lines on every screen", UI_GREY, UI_BLACK);
}
static const char *page_row(void) { return P.dead ? "no log" : P.pause ? "paused" : NAME[P.filter]; }
const menu_page xrr_live_page = { "Live log", page_open, page_close, page_turn, page_push, page_back, page_tick, page_keys, draw, NULL, page_deck, NULL, NULL, page_row };
