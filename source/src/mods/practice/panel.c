/* panel.c -- ExtendRR: beatmatching practice, what it shows on the screen. See panel.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One calm line says what to do next. On the player's own screen it stands between the two waveforms, in CDJ View it
 * takes the last line. At level 1 it also has a dot for how early or late the DJ's deck is, and nothing covers the
 * waveforms, as they are what level 1 is learned with. From level 2 they are gone while the DJ matches, so that it is done
 * by ear: under a dark cover on the player's screen, and CDJ View does not draw them (xrr_practice_hides).
 * After a round a small box has the result for 12 s, then the line keeps the points.
 *
 * It is there only while the plain PLAY screen is up and the player says nothing over a deck
 * (platform/stockui.h); the practice thread asks every 20 ms. Over VJ View it is as over CDJ View: the last line, and the picture goes on.
 * SYNC does nothing meanwhile (practice.c), and the line says so for a moment.
 * What it must not tell: from level 3 on, that the beats are together.
 */
#include "panel.h"

#if __has_include("../../ui/ui.h") && __has_include("../../platform/stockui.h")
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/stockui.h"
#include "../../ui/ui.h"
#include "../../ask/view.h"
#include "../../ui/say.h"

/* The waveforms are at 132..667 x 18..285. Between them the beat marks of the upper one are at 135..140, those of the
 * lower one at 161..166 (Studio's sim/screen.js has where these come from), so 141..160 is free. Seen on a unit in test6:
 * a line over all of 135..166 hid them. */
#define COVER_W 536
#define COVER_H 268
#define LINE_H  18
#define LOW_W   796                             /* CDJ View's last line. Not all 800: that wide it would take the view away (platform/display.h) */
#define LOW_H   22
#define BOX_W   508
#define BOX_H   104

#define PAD     16
#define DOT_W   110                             /* the scale: 100 ms late to 100 ms early */
#define DOT_MS  100

struct words { char t[64]; uint16_t c; };
static volatile long g_joke_at; static volatile unsigned g_jokes; static int g_joke;      /* SYNC: when last, how often; which of them the line has now, 0 = none */
#define JOKE_MS 2500
static int round_on(const struct bm_game *g) { return g->state == BM_MATCH || g->state == BM_HOLD; }

/* ---- the sentence ---- */
static struct words words(const struct bm_game *g)
{
    struct words w = { "", UI_WHITE };
    int mine = 2 - g->ref, ref = g->ref + 1, one = g->who & 1 ? 1 : 2;
#define SAY(col, ...) do { w.c = (col); snprintf(w.t, sizeof w.t, __VA_ARGS__); } while (0)
    switch (g->state) {
    case BM_WAIT:
        switch (g->why) {
        case BM_W_LOAD: if (g->who == 3) SAY(UI_WHITE, "Load a song on each deck"); else SAY(UI_WHITE, "Load a song on deck %d", one); break;
        case BM_W_NOGRID: SAY(UI_WHITE, "Deck %d has no beat grid: load another song", one); break;
        case BM_W_SYNC: SAY(UI_WHITE, "Switch SYNC off on decks 1 and 2"); break;
        case BM_W_STOP_ONE: SAY(UI_WHITE, "Stop one deck. The other one sets the beat"); break;
        case BM_W_PLAY_ONE: SAY(UI_WHITE, "Play one deck. It sets the beat"); break;
        case BM_W_SHUFFLE: SAY(UI_WHITE, "Same tempo already: move a TEMPO slider"); break;
        case BM_W_TOO_FAR: SAY(UI_WHITE, "Tempos too far apart: load another song"); break;
        default: SAY(UI_WHITE, "Get ready");
        }
        break;
    case BM_READY: SAY(UI_WHITE, "Start deck %d and match it to deck %d", mine, ref); break;
    case BM_MATCH: case BM_HOLD:
        switch (g->hint) {
        case BM_H_FASTER: SAY(UI_WHITE, "Deck %d is too slow", mine); return w;
        case BM_H_SLOWER: SAY(UI_WHITE, "Deck %d is too fast", mine); return w;
        case BM_H_PUSH: SAY(UI_WHITE, "Deck %d is late: nudge it forward", mine); return w;
        case BM_H_BACK: SAY(UI_WHITE, "Deck %d is early: nudge it back", mine); return w;
        default: break;
        }
        if (g->state == BM_HOLD && bm_levels[g->level].says_locked) SAY(UI_GREEN, "In time. Hold it for %d more beats", (int)(bm_levels[g->level].hold - g->hold_n));
        else SAY(UI_WHITE, "Listen: match deck %d to deck %d", mine, ref);
        break;
    case BM_DONE: SAY(UI_GREEN, "%d points. Stop a deck for the next round", g->score.total); break;
    case BM_TIMEOUT: SAY(UI_WHITE, "Time is up. Stop a deck to try again"); break;
    default:
        switch (g->why) {
        case BM_V_SYNC: SAY(UI_WHITE, "No score: SYNC was switched on"); break;
        case BM_V_LOADED: SAY(UI_WHITE, "No score: another song was loaded"); break;
        case BM_V_REF_STOP: SAY(UI_WHITE, "No score: deck %d stopped", ref); break;
        case BM_V_LEFT: SAY(UI_WHITE, "No score: deck %d stopped", mine); break;
        default: SAY(UI_WHITE, "No score: a deck could not be read");
        }
    }
#undef SAY
    return w;
}

/* ---- drawing, on the menu's thread ---- */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;        /* the next three */
static struct bm_game g_show;                           /* the round as it is to be drawn */
static int g_next = -1;                                 /* the level for the round after it, -1 = the same */
static int g_bye;                                       /* the session is over: the line says so once more */
static uint16_t g_px[COVER_W * COVER_H];

static struct words line_words(void)
{
    static const char *const JOKE[] = { "SYNC has no effect here. Match by ear", "SYNC has no effect here. Use the jog wheel", "SYNC has no effect here. Listen to the kicks" };
    struct words w = { "", UI_AMBER };
    if (!g_joke) return words(&g_show);
    snprintf(w.t, sizeof w.t, "%s", JOKE[(g_joke - 1) % 3]);
    return w;
}
/* what the knob does: now, or for the next round while one runs */
static uint16_t level_text(char *o, size_t n)
{
    if (round_on(&g_show) && g_next >= 0) { snprintf(o, n, "Next: level %d", g_next + 1); return UI_AMBER; }
    snprintf(o, n, "Level %d", g_show.level + 1); return UI_GREY;
}
/* a dot on a line: left of the mark the DJ's deck is late, right of it early. It shows once a beat was measured */
static int has_dot(const struct bm_game *g) { return round_on(g) && bm_levels[g->level].arrows && g->t_last - g->t_start > 1000; }
static int dot_at(const struct bm_game *g)
{
    int ms = g->off_us / 1000, far = DOT_W / 2 - 4;
    ms = ms > DOT_MS ? DOT_MS : ms < -DOT_MS ? -DOT_MS : ms;
    return far * ms / DOT_MS;
}
static int dot(const ui_surface *s, int right, int base)        /* -> its left end */
{
    static const uint8_t SIDE[8] = { 2, 1, 0, 0, 0, 0, 1, 2 };
    int mid = s->h / 2, x = ui_text_right(s, right, base, &UI_S, "early", UI_GREY, UI_BLACK) - UI_GAP - DOT_W, at = x + DOT_W / 2 + dot_at(&g_show);
    int off = g_show.off_us < 0 ? -g_show.off_us : g_show.off_us;
    ui_fill(s, x, mid - 1, DOT_W, 2, UI_DIM);
    ui_fill(s, x + DOT_W / 2 - 1, mid - 6, 2, 12, UI_WHITE);
    for (int i = 0; i < 8; i++) ui_fill(s, at - 4 + SIDE[i], mid - 4 + i, 8 - 2 * SIDE[i], 1, off <= bm_levels[g_show.level].tol_us ? UI_GREEN : xrr_deck_color(!g_show.ref));
    return ui_text_right(s, x - UI_GAP, base, &UI_S, "late", UI_GREY, UI_BLACK);
}
static void line(int w, int h, int low)
{
    const ui_surface s = { g_px, w, h };
    char t[24];
    pthread_mutex_lock(&g_mx);
    struct words m = line_words();
    int base = (h - UI_S.cap) / 2, x = UI_GAP, right = w - UI_GAP;
    uint16_t c = level_text(t, sizeof t);
    ui_fill(&s, 0, 0, w, h, UI_BLACK);
    if (low || g_bye) x = ui_text(&s, x, base, &UI_S, "BEATMATCHING", UI_AMBER, UI_BLACK) + UI_GAP;
    if (g_bye) ui_text(&s, x, base, &UI_S, "is off", UI_WHITE, UI_BLACK);
    else {
        if (low && !round_on(&g_show)) right = ui_text_right(&s, right, base, &UI_S, "TURN: level   SHIFT + BACK: end it", UI_GREY, UI_BLACK) - 2 * UI_GAP;
        x = ui_text(&s, x, base, &UI_S, t, c, UI_BLACK) + 2 * UI_GAP;
        if (has_dot(&g_show)) right = dot(&s, right, base) - UI_GAP;
        ui_text_fit(&s, x, base, right - x, &UI_S, m.t, m.c, UI_BLACK);
    }
    pthread_mutex_unlock(&g_mx);
}
static void line_draw(void) { line(COVER_W, LINE_H, 0); }
static void low_draw(void) { line(LOW_W, LOW_H, 1); }

static void cover_draw(void)
{
    const ui_surface s = { g_px, COVER_W, COVER_H };
    char t[24];
    pthread_mutex_lock(&g_mx);
    const struct bm_game *g = &g_show;
    struct words m = line_words();
    uint32_t at = (g->t_last - g->t_start) / 1000, all = bm_levels[g->level].limit_ms / 1000;
    uint16_t c = level_text(t, sizeof t);
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK);
    ui_text(&s, PAD, PAD, &UI_S, "BEATMATCHING", UI_AMBER, UI_BLACK);
    ui_text_right(&s, s.w - PAD, PAD, &UI_S, t, c, UI_BLACK);
    ui_text(&s, (s.w - ui_text_w(&UI_M, m.t)) / 2, 116, &UI_M, m.t, m.c, UI_BLACK);
    ui_fill(&s, 168, 154, 200, 3, UI_LINE);                     /* the time that is left, without a number */
    ui_fill(&s, 168, 154, (int)(200 * (at < all ? all - at : 0) / all), 3, UI_DIM);
    ui_text_right(&s, s.w - PAD, s.h - PAD - UI_S.cap, &UI_S, "TURN: level   SHIFT + BACK: end it", UI_GREY, UI_BLACK);
    pthread_mutex_unlock(&g_mx);
}

/* ---- the result ---- */
static void percent(char *o, size_t n, int32_t ppm)     /* "0.12 % too fast" */
{
    int a = ((ppm < 0 ? -ppm : ppm) + 50) / 100;
    if (a) snprintf(o, n, "%d.%02d %% too %s", a / 100, a % 100, ppm < 0 ? "slow" : "fast"); else snprintf(o, n, "exact");
}
static void advice(const struct bm_game *g, char *o, size_t n)  /* where most points were lost */
{
    const struct bm_result *r = &g->res;
    const int lost[] = { 25 - g->score.time, 25 - g->score.tempo, 25 - g->score.hold, 15 - g->score.corr, r->bar_off > 0 ? 10 - g->score.one : 0 };
    char t[24];
    int most = 0;
    for (int i = 1; i < 5; i++) if (lost[i] > lost[most]) most = i;
    percent(t, sizeof t, r->tempo_ppm);
    if (lost[most] < 3) snprintf(o, n, "Tempo %s, %u ms off at most", t, (unsigned)(r->worst_us + 500) / 1000);
    else if (most == 0) snprintf(o, n, "To improve: match the beat within %u s", (unsigned)bm_levels[g->played_level].par_ms / 1000);
    else if (most == 1) snprintf(o, n, "To improve: the tempo was %s", t);
    else if (most == 2) snprintf(o, n, "To improve: keep the beat closer, it was up to %u ms off", (unsigned)(r->worst_us + 500) / 1000);
    else if (most == 3) snprintf(o, n, "To improve: fewer corrections, you made %u", (unsigned)(r->corr + r->corr_hold));
    else snprintf(o, n, "To improve: start on beat 1, you were %d beat%s off", r->bar_off, r->bar_off > 1 ? "s" : "");
}
static void box_draw(void)
{
    const ui_surface s = { g_px, BOX_W, BOX_H };
    char t[64];
    pthread_mutex_lock(&g_mx);
    const struct bm_game *g = &g_show;
    int done = g->state == BM_DONE, late = g->off_us / 1000;
    uint16_t c = done ? UI_GREEN : UI_AMBER;
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK);
    ui_outline(&s, 0, 0, s.w, s.h, UI_FRAME, c);
    ui_text(&s, PAD, 14, &UI_M, done ? "LOCKED" : g->state == BM_TIMEOUT ? "TIME IS UP" : "NO SCORE", c, UI_BLACK);
    if (done) {
        const struct bm_result *r = &g->res;
        snprintf(t, sizeof t, "%d", g->score.total);
        int x = ui_text_right(&s, s.w - PAD, 14 + UI_M.cap - UI_S.cap, &UI_S, "of 100 points", UI_GREY, UI_BLACK) - UI_GAP;
        ui_text_right(&s, x, 14 + UI_M.cap - UI_L.cap, &UI_L, t, UI_WHITE, UI_BLACK);
        snprintf(t, sizeof t, "Matched in %u s, held for %u bars", (unsigned)(r->lock_ms / 1000), (unsigned)bm_levels[g->played_level].hold / 4);
        ui_text(&s, PAD, 42, &UI_S, t, UI_WHITE, UI_BLACK);
        advice(g, t, sizeof t);
        ui_text(&s, PAD, 61, &UI_S, t, UI_WHITE, UI_BLACK);
    } else if (g->state == BM_TIMEOUT) {
        char p[24];
        percent(p, sizeof p, g->tempo_ppm);
        snprintf(t, sizeof t, "At the end: tempo %s, %d ms %s", p, late < 0 ? -late : late, late < 0 ? "late" : "early");
        ui_text(&s, PAD, 52, &UI_S, t, UI_WHITE, UI_BLACK);
    } else ui_text(&s, PAD, 52, &UI_S, words(g).t + 10, UI_WHITE, UI_BLACK);        /* behind "No score: " */
    ui_text(&s, PAD, 82, &UI_S, done ? "Stop a deck: next round" : "Stop a deck: try again", UI_GREY, UI_BLACK);
    int up = done && g->level != g->played_level;
    snprintf(t, sizeof t, up ? "Next: level %d   BACK: back" : "TURN: level   BACK: back", g->level + 1);
    ui_text_right(&s, s.w - PAD, 82, &UI_S, t, up ? UI_AMBER : UI_GREY, UI_BLACK);
    pthread_mutex_unlock(&g_mx);
}

/* ---- when it is there ---- */
enum { OWN, ROWS, PANES };                              /* the screen under it: the player's own, CDJ View STACKED, its other layouts and VJ View */
static const rrp_view LINE = { COVER_W, LINE_H, 132, 142, 255, g_px, line_draw, "practice line", 1 };
static const rrp_view LOW = { LOW_W, LOW_H, 2, 480 - LOW_H, 255, g_px, low_draw, "practice low line", 1 };
static const rrp_view COVER = { COVER_W, COVER_H, 132, 18, 255, g_px, cover_draw, "practice cover", 1 };
static const rrp_view BOX[] = {                         /* over the lower waveform */
    [OWN] = { BOX_W, BOX_H, 146, 168, 255, g_px, box_draw, "practice result", 1 }, [ROWS] = { BOX_W, BOX_H, 146, 290, 255, g_px, box_draw, "practice result", 1 },
    [PANES] = { BOX_W, BOX_H, 146, 190, 255, g_px, box_draw, "practice result", 1 },
};
static int under(void)
{
    int mode = 0;
    xrr_cdjview_info(&mode);
    return mode == 4 ? ROWS : mode ? PANES : OWN;
}
/* the box, or none: only our own is taken down, another mod may have put its own there meanwhile */
static int box_up(const rrp_view *v, int changed)
{
    static const rrp_view *up;
    if (!v && up && xrr_box_is(up)) xrr_box(NULL, 0);
    up = v;
    return v ? xrr_box(v, changed) : 0;
}
static volatile int g_result, g_seen;                   /* the result is up; the DJ has taken it away */
int pr_panel_result(int away) { int up = g_result; if (up && away) { g_seen = 1; g_result = 0; } return up; }
static int away(void) { return rrp_stock_elsewhere() || rrp_stock_deck_message(0) || rrp_stock_deck_message(1); }
int pr_panel_session(int on)
{
    g_bye = !on; g_result = 0;
    if (on) { under(); return 1; }
    int low = under() != OWN;
    box_up(NULL, 0);
    return xrr_line(away() ? NULL : low ? &LOW : &LINE, 1);        /* once: it goes by itself */
}
int pr_panel(const struct bm_game *g, int next, long now)
{
    static struct { uint8_t state, why, hint, level, ref, who; int8_t next, dot, joke; uint32_t rounds, n, sec; } was, is;
    static uint8_t state;
    int place = under();
    if (g->state != state) { state = g->state; g_seen = 0; }
    if (away()) { g_result = 0; box_up(NULL, 0); xrr_line(NULL, 0); return 0; }
    int cover = place == OWN && round_on(g) && g->level > 0, box = g->state >= BM_DONE && !g_seen;
    memset(&is, 0, sizeof is);
    is.state = g->state; is.why = g->why; is.hint = g->hint; is.level = g->level; is.ref = g->ref; is.who = g->who; is.next = (int8_t)next; is.rounds = g->rounds;
    is.joke = (int8_t)(g_jokes && now - g_joke_at < JOKE_MS ? 1 + (g_jokes - 1) % 3 : 0);
    if (has_dot(g)) is.dot = (int8_t)(1 + dot_at(g));
    if (cover) is.sec = 1 + (g->t_last - g->t_start) / 1000;
    if (g->state == BM_HOLD && bm_levels[g->level].says_locked) is.n = g->hold_n;
    int changed = memcmp(&was, &is, sizeof is) != 0;
    if (changed) { pthread_mutex_lock(&g_mx); g_show = *g; g_next = next; g_joke = is.joke; pthread_mutex_unlock(&g_mx); was = is; }
    int over = box_up(cover ? &COVER : box ? &BOX[place] : NULL, changed);
    g_result = box && !cover && over;
    return xrr_line(place == OWN ? &LINE : &LOW, changed) || over;
}

/* ---- another mode has the decks (pr_ask.h) ---- */
static char g_modes[40]; static int g_ends;             /* g_mx */
static void ask_draw(void)
{
    const ui_surface s = { g_px, BOX_W, BOX_H };
    char t[64];
    pthread_mutex_lock(&g_mx);
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK);
    ui_outline(&s, 0, 0, s.w, s.h, UI_FRAME, UI_AMBER);
    ui_text(&s, PAD, 14, &UI_M, g_ends ? "SWITCHING OFF" : "SWITCH THE OTHER MODES OFF?", UI_AMBER, UI_BLACK);
    snprintf(t, sizeof t, g_ends ? "%s: switching off, then the round starts" : "Beatmatching needs decks 1 and 2. On now: %s", g_modes);
    ui_text_fit(&s, PAD, 48, s.w - 2 * PAD, &UI_S, t, UI_WHITE, UI_BLACK);
    if (!g_ends) ui_text(&s, PAD, 78, &UI_S, "PUSH: yes, start      BACK: cancel", UI_GREY, UI_BLACK);
    pthread_mutex_unlock(&g_mx);
}
int pr_panel_free(void) { return !away(); }
static const rrp_view ASK = { BOX_W, BOX_H, 146, 188, 255, g_px, ask_draw, "practice question", 1 };
int pr_panel_ask(const char *on, int ends)
{
    if (!on) { box_up(NULL, 0); return 0; }
    pthread_mutex_lock(&g_mx);
    int changed = ends != g_ends || strcmp(on, g_modes);
    g_ends = ends; snprintf(g_modes, sizeof g_modes, "%s", on);
    pthread_mutex_unlock(&g_mx);
    return box_up(&ASK, changed);
}

void pr_panel_joke(void) { g_joke_at = xrr_now_ms(); __atomic_add_fetch(&g_jokes, 1, __ATOMIC_RELEASE); }

/* ---- the MODS menu ---- */
int pr_menu_open(void) { return xrr_page_open(); }
#else
int  pr_panel_session(int on) { (void)on; return 0; }
int  pr_panel(const struct bm_game *g, int next, long now) { (void)g; (void)next; (void)now; return 0; }
int  pr_panel_result(int away) { (void)away; return 0; }
void pr_panel_joke(void) { }
int  pr_panel_ask(const char *on, int ends) { (void)on; (void)ends; return 0; }
int  pr_panel_free(void) { return 1; }
int  pr_menu_open(void) { return 0; }
#endif
