/* practice.c -- ExtendRR: beatmatching practice, the module around the game in bm_core.c.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One deck plays, the DJ matches the other one by ear while the BPM and tempo numbers are blank, and
 * gets a score. Nothing here changes the sound: this module reads the decks, says one line on the player's
 * PLAY screen or in CDJ View (panel.c; the menu's small readout where that cannot be), and answers "none" when the
 * screen asks for a number.
 *
 *   practice = 1..5       makes it available, from that level (on = 1; off by default). Read while it runs.
 *   MODS menu             choosing a level starts a session, once the menu is closed.
 *   the knob              the level, while the line is on the screen. A round that runs keeps its own; the next one has it.
 *   SHIFT + BACK          ends it, at any time (a short press, as for the views; in CDJ View a second one leaves that). So does practice = off, or 10 minutes without a round.
 *
 * Threads: the key thread only sets g_want. The practice thread owns the game: about every 20 ms it
 * reads both decks back to back (as jump.c's follower does, a reading that was interrupted is thrown
 * away) and feeds the game. The screen's thread asks xrr_practice_hides(), which also wants a sign of life from the
 * practice thread less than 1.5 s old: if that thread ever stalls, the numbers come back by themselves.
 */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../ui/say.h"
#include "../../ask/busy.h"
#include "panel.h"
#include "pr_ask.h"
#include "../arcade/arcade_mod.h"
XRR_MAY_LACK(xrr_automix_on); XRR_MAY_LACK(xrr_automix_deck); XRR_MAY_LACK(xrr_arcade_on); XRR_MAY_LACK(xrr_arcade_close);

#define STEP_US    20000
#define SLOW_EVERY 5                /* the things that rarely change are read every 5th step, 100 ms */
#define ALIVE_MS   1500
#define SHOW_MS    500              /* the readout goes away 1.5 s after the last call */
#define IDLE_MS    600000
#define SAY_MS     1200             /* PRACTICE at the start; less than the 1.5 s, so the readout never goes away in between */

typedef long (*fn_pe_ch)(void *, int);
typedef void *(*fn_pl_ptr)(void *);
typedef int (*fn_ui)(int, int, int, int);

static volatile int g_want;         /* a session runs: while the setting has a level. The keys can only end it */
static volatile int g_leave;        /* key thread: SHIFT + BACK, the setting goes off too */
static volatile int g_hide;         /* practice thread: 1 = blank the numbers, 2 = CDJ View's waveforms too */
static volatile long g_alive;
static struct bm_game g_game;
static int g_level;                 /* the level of the setting that the game has */
static volatile int g_box;          /* practice thread: the line is on the screen, so the knob is ours */
static volatile int g_sync[2] = { 1, 1 };      /* practice thread: SYNC is on, or that is not known */
static volatile int g_turn;         /* key thread: turns of the knob not yet taken */
static int g_next = -1;             /* the level the knob chose, until the game has it */
static volatile int g_asks, g_answer;          /* practice thread: the question has PUSH and BACK; key thread: PRK_, which it was */

static int level_set(void)          /* the setting: 0..4, -1 = off */
{
    char v[8];
    if (!xrr_mods_on() || !xrr_cfg("practice", v, sizeof v)) return -1;
    if (*v >= '1' && *v <= '5' && !v[1]) return *v - '1';
    return xrr_cfg_on("practice", 0) ? 0 : -1;
}

/* ---- the screen's thread: the player's own calls, answered with "none" while hiding ---- */
int xrr_practice_hides(void) { return g_want && xrr_now_ms() - g_alive < ALIVE_MS ? g_hide : 0; }
int xrr_practice_on(void) { return g_want; }
static int h_tempo_bpm(int d, int b, int c, int e) { return xrr_practice_hides() ? UI_NO_BPM : CALL(fn_ui, UI_TEMPOBPM_FN)(d, b, c, e); }
static int h_bpm_valid(int d, int b, int c, int e) { return xrr_practice_hides() ? UI_NO_BPM : CALL(fn_ui, UI_BPMVALID_FN)(d, b, c, e); }
static int h_bfx_bpm(int a, int b, int c, int e) { return xrr_practice_hides() ? -1 : CALL(fn_ui, UI_BFXBPM_FN)(a, b, c, e); }

/* ---- reading the decks ---- */
struct src {
    void *pl;                       /* playengine::Player, identity-checked */
    uint32_t bp, beats, track, bpm_x100;
    int loaded, grid;
    struct bm_grid g;
};
static struct src g_src[2];
static void *g_pe;
static unsigned g_fed, g_dropped;

static int beat_read(void *ctx, uint32_t i, struct bm_beat *out) { return rrp_peek(((struct src *)ctx)->beats + 8 * i, out, 8); }

static int players(void)            /* the engine and both of its players, or 0 */
{
    uint32_t e = 0, b = 0, en = 0, vt = 0, pl[2] = { 0, 0 };
    if (rrp_peek_word(PE_CELL, &e) || !e || rrp_peek_word(e + PE_PLAYERS, &b) || rrp_peek_word(e + PE_PLAYERS + 4, &en)) return 0;
    if (!b || en < b || (en - b) / 4 < 2 || rrp_peek(b, pl, sizeof pl)) return 0;
    for (int d = 0; d < 2; d++) {
        if (!pl[d] || rrp_peek_word(pl[d], &vt) || vt != PLE_VTBL) return 0;
        g_src[d].pl = (void *)(uintptr_t)pl[d];
    }
    g_pe = (void *)(uintptr_t)e;
    return 1;
}
static void slow_read(int d)        /* load record, beat grid, BPM */
{
    struct src *s = &g_src[d];
    uint32_t st = 0, id = 0, bp, w[6];
    int kind = 0, unit = 0;
    unsigned raw = 0;
    s->loaded = !rrp_deck_rec(d, &st, &kind, &id) && st == 18;
    s->track = id ^ (uint32_t)kind << 28;
    s->grid = 0; s->bpm_x100 = 0;
    if (!s->loaded) { s->g.have = 0; return; }
    bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)(s->pl);
    if (!bp || rrp_peek(bp, w, sizeof w) || !w[0]) { s->g.have = 0; return; }
    uint32_t b = w[BP_BEATS / 4], e = w[BP_BEATS / 4 + 1];
    if (!b || e <= b || (e - b) % 8) { s->g.have = 0; return; }
    if (s->bp != bp || s->beats != b || s->g.n != (e - b) / 8 || s->g.offset_ms != (int32_t)w[BP_OFFSET / 4]) {
        s->bp = bp; s->beats = b;
        s->g = (struct bm_grid){ .read = beat_read, .ctx = s, .n = (e - b) / 8, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    }
    if (rrp_deck_bpm(d, &raw, &unit) > 0) s->bpm_x100 = raw * (unit == 10 ? 10u : 1u);
    s->grid = s->bpm_x100 != 0;
}
static int read_decks(struct bm_sample *o)      /* 1 = a good sample */
{
    static unsigned n;
    memset(o, 0, sizeof *o);
    if (n++ % SLOW_EVERY == 0) {
        g_pe = NULL;
        if (players()) { slow_read(0); slow_read(1); }
    }
    if (!g_pe) { g_sync[0] = g_sync[1] = 1; return 0; }
    long t = xrr_now_ms();
    int32_t p[2] = { (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(g_pe, 0), (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(g_pe, 1) };
    if (xrr_now_ms() - t > 1) { g_dropped++; return 0; }    /* interrupted between the two decks */
    o->t_ms = (uint32_t)t;
    for (int d = 0; d < 2; d++) {
        struct src *s = &g_src[d];
        struct bm_deck *k = &o->d[d];
        k->track = s->track; k->bpm_x100 = s->bpm_x100;
        k->flags = (s->loaded ? BM_LOADED : 0) | (s->grid ? BM_GRID : 0);
        if (CALL(fn_pe_ch, A_PE_ISPLAY)(g_pe, d) & 0xff) k->flags |= BM_PLAYING;
        if (CALL(fn_pe_ch, A_PE_ISSYNC)(g_pe, d) & 0xff) k->flags |= BM_SYNC;
        g_sync[d] = (k->flags & BM_SYNC) != 0;
        if (s->grid && !bm_grid_at(&s->g, p[d], &k->beat_q16, &k->bar)) k->flags |= BM_POS;
    }
    g_fed++;
    return 1;
}

/* ---- the session ---- */
static void log_event(unsigned ev)
{
    static const char *const WHY[] = { [BM_V_SYNC] = "SYNC", [BM_V_LOADED] = "a load", [BM_V_REF_STOP] = "the reference stopped", [BM_V_LEFT] = "the DJ's deck stopped", [BM_V_NO_DATA] = "no readings" };
    const struct bm_game *g = &g_game;
    const struct bm_result *r = &g->res;
    if (ev & BM_E_START) xrr_log("PRACTICE round: level %d, deck %d against deck %d, %+ld ppm", g->level + 1, 2 - g->ref, g->ref + 1, (long)g->tempo_ppm);
    if (ev & BM_E_VOID) xrr_log("PRACTICE void: %s", WHY[g->why]);
    if (ev & BM_E_TIMEOUT) xrr_log("PRACTICE time up: last beat %+ld us, tempo %+ld ppm, %lu corrections", (long)g->off_us, (long)g->tempo_ppm, (unsigned long)r->corr);
    if (ev & BM_E_DONE)
        xrr_log("PRACTICE done: level %d, %d points (time %d, tempo %d, beats %d, corrections %d, one %d); lock %lu ms, tempo %+ld ppm, worst %ld us, drift %+ld us, corrections %lu + %lu, lost %lu, bar %d; "
                "readings within a beat: middle half %ld us, widest %ld us; %u read, %u dropped",
                g->played_level + 1, g->score.total, g->score.time, g->score.tempo, g->score.hold, g->score.corr, g->score.one, (unsigned long)r->lock_ms, (long)r->tempo_ppm, (long)r->worst_us, (long)r->drift_us,
                (unsigned long)r->corr, (unsigned long)r->corr_hold, (unsigned long)r->lost, r->bar_off, (long)r->spread_us, (long)r->range_us, g_fed, g_dropped);
    if (ev & (BM_E_LEVEL_UP | BM_E_LEVEL_DOWN)) xrr_log("PRACTICE level %d now", g->level + 1);
}
static struct session { long start, active, said; unsigned rounds, points; char shown[9]; } g_s;

static void session_start(void)
{
    int level = level_set();
    if (level >= 0 && level != g_level) g_game.level = (uint8_t)(g_level = level);     /* else it goes on where it was */
    g_game.state = BM_WAIT; g_game.why = BM_W_NONE; g_game.any = 0;     /* level and points stay */
    g_s = (struct session){ .start = xrr_now_ms(), .rounds = g_game.rounds, .points = g_game.points };
    g_s.active = g_s.start;
    g_src[0].bp = g_src[1].bp = 0;
    g_turn = 0; g_next = -1;
    g_fed = g_dropped = 0;
    xrr_log("PRACTICE on, level %d (SHIFT + BACK ends it)", g_game.level + 1);
    pr_panel_session(1);
    if (!pr_panel(&g_game, -1, g_s.start)) xrr_say("MATCHING");
}
static void turned(int by)          /* the setting follows, so the menu shows the same */
{
    char v[8];
    int from = g_next >= 0 ? g_next : g_game.level, to = from + by < 0 ? 0 : from + by >= BM_LEVELS ? BM_LEVELS - 1 : from + by;
    if (to == from) return;
    snprintf(v, sizeof v, "%d", to + 1);
    g_next = to;
    xrr_cfg_set("practice", v);
    g_s.active = xrr_now_ms();
}
static void session_step(void)
{
    struct bm_sample s;
    char text[9];
    long now = xrr_now_ms();
    int by = __atomic_exchange_n(&g_turn, 0, __ATOMIC_RELAXED), level = level_set();
    if (by && level >= 0) { turned(by); level = level_set(); }
    if (level < 0) { g_want = 0; xrr_log("PRACTICE ends: switched off"); return; }
    if (level != g_next) g_next = -1;                       /* the menu has the last word */
    if ((level != g_level || g_next >= 0) && g_game.state != BM_MATCH && g_game.state != BM_HOLD) { g_game.level = (uint8_t)(g_level = level); g_next = -1; }
    if (read_decks(&s)) {
        unsigned ev = bm_feed(&g_game, &s);
        if (ev) log_event(ev);
        if (ev & (BM_E_START | BM_E_DONE)) g_s.active = now;
    }
    g_alive = now;
    g_hide = !bm_hides(&g_game) ? 0 : g_game.level > 0 && (g_game.state == BM_MATCH || g_game.state == BM_HOLD) ? 2 : 1;
    g_box = pr_panel(&g_game, g_next, now);
    if (g_box) g_s.shown[0] = 0;
    else if (now - g_s.start >= SAY_MS) {
        const char *t = bm_text(&g_game, (uint32_t)now, text);
        if (!*t) t = "MATCHING";                        /* never on without a word on the screen */
        if (strcmp(t, g_s.shown) || now - g_s.said >= SHOW_MS) { xrr_say(t); snprintf(g_s.shown, sizeof g_s.shown, "%s", t); g_s.said = now; }
    }
    if (now - g_s.active > IDLE_MS && g_game.state != BM_MATCH && g_game.state != BM_HOLD) { g_leave = 1; xrr_log("PRACTICE ends by itself: 10 minutes without a round"); }
}
static void session_end(void)
{
    g_hide = g_box = 0;
    if (!pr_panel_session(0)) xrr_say("BPM BACK");
    xrr_log("PRACTICE off after %ld s: %u rounds, %u points, best %u", (xrr_now_ms() - g_s.start) / 1000, (unsigned)g_game.rounds - g_s.rounds, (unsigned)g_game.points - g_s.points, (unsigned)g_game.best);
}
/* ---- another mode has the decks: it is asked first (pr_ask.h) ---- */
int xrr_practice_asks(void) { return g_asks; }
static int modes(char *names, size_t n)
{
    static const struct { int bit; const char *name; } M[] = { { PRM_RADIO, "RADIO" }, { PRM_AUTOMIX, "AUTOMIX" }, { PRM_ARCADE, "ARCADE" } };
    int m = 0;
    if (xrr_automix_on && xrr_automix_on()) m |= xrr_cfg_on("radio", 0) ? PRM_RADIO : PRM_AUTOMIX;
    if (xrr_arcade_on && xrr_arcade_on()) m |= PRM_ARCADE;
    if (xrr_automix_deck && !m && (xrr_automix_deck(0) || xrr_automix_deck(1))) m = PRM_AUTOMIX;       /* switched off, and it still gives the decks back */
    names[0] = 0;
    for (unsigned i = 0; i < 3; i++) if (m & M[i].bit) { size_t at = strlen(names); snprintf(names + at, n - at, "%s%s", at ? ", " : "", M[i].name); }
    return m;
}
static int may_start(int wanted)    /* 1 = nothing else has the decks */
{
    static struct pr_ask a; char names[40]; int m = wanted ? modes(names, sizeof names) : 0, was = a.st;
    int todo = pr_ask_step(&a, wanted, m, __atomic_exchange_n(&g_answer, PRK_NONE, __ATOMIC_ACQ_REL), pr_panel_free(), xrr_now_ms());
    if (a.st == PRA_ASKS && was != PRA_ASKS) xrr_log("PRACTICE asks: %s on, switch off?", names);
    if (a.st || was) g_asks = pr_panel_ask(a.st ? names : NULL, a.st == PRA_ENDS) && a.st == PRA_ASKS;
    if (todo == PRD_SWITCH) {
        xrr_log("PRACTICE yes: %s off", names);
        if (m & PRM_RADIO) xrr_cfg_set("radio", "off");
        if (m & (PRM_AUTOMIX | PRM_RADIO) && xrr_cfg_on("automix", 0)) xrr_cfg_set("automix", "off");
        if (m & PRM_ARCADE && xrr_arcade_close) xrr_arcade_close();
    }
    if (todo == PRD_NO) { xrr_cfg_set("practice", "off"); xrr_say("NO START"); xrr_log("PRACTICE not started: %s on", names); }
    return todo == PRD_START;
}
static void *practice_thread(void *arg)
{
    int on = 0, told = 0;
    (void)arg;
    xrr_thread_tag("PRACTICE", "xrr-practice");
    for (;;) {
        if (g_leave) { xrr_cfg_set("practice", "off"); g_want = g_leave = 0; }
        else if (!g_want && may_start(level_set() >= 0 && !pr_menu_open())) {
            if (xrr_say_ok()) g_want = 1;
            else if (xrr_core_ready() && !told) { told = 1; xrr_log("PRACTICE not started: no readout to show that it is on (menu = off?)"); }
        }
        if (g_want && !on) { session_start(); on = 1; }
        if (g_want) session_step();
        else if (on) { session_end(); on = 0; }
        usleep(on ? STEP_US : 100 * 1000);
    }
    return NULL;
}

/* ---- keys: the knob is kept, while a session shows its line, and SYNC while it runs: it would do what is to be learned.
 * A deck whose SYNC is on still gets the press that switches it off. ---- */
static int practice_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3];
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (id == RRP_KEY_KNOB || id == RRP_KEY_BACK) {                   /* the question: PUSH is yes, BACK is no, with SHIFT too */
        static volatile int mine[2]; int k = id == RRP_KEY_BACK;
        if (op != RRP_OP_TURN && rrp_press(&mine[k], op, op == RRP_OP_DOWN && g_asks && !pr_menu_open())) { if (op == RRP_OP_DOWN) g_answer = k ? PRK_BACK : PRK_YES; return 1; }
    }
    if ((id == RRP_KEY_KNOB || id == RRP_KEY_BACK) && op != RRP_OP_TURN) {      /* a round's result: PUSH or BACK takes it away, and nothing else happens */
        static volatile int seen[2];
        if (rrp_press(&seen[id == RRP_KEY_BACK], op, op == RRP_OP_DOWN && g_want && !(shift[1] || shift[2]) && xrr_now_ms() - g_alive < ALIVE_MS && !pr_menu_open() && pr_panel_result(1))) return 1;
    }
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN) {
        if (!g_want || !g_box || xrr_now_ms() - g_alive >= ALIVE_MS || pr_menu_open()) return 0;
        __atomic_fetch_add(&g_turn, *(const int32_t *)(key + 12) > 0 ? 1 : -1, __ATOMIC_RELAXED);
        return 1;
    }
    if (id == RRP_KEY_SYNC && (ch == 1 || ch == 2)) {
        static volatile int own[2];
        if (!rrp_press(&own[ch - 1], op, op == RRP_OP_DOWN && g_want && !g_sync[ch - 1] && xrr_now_ms() - g_alive < ALIVE_MS && !pr_menu_open())) return 0;
        if (op != RRP_OP_DOWN) return 1;
        if (g_box) pr_panel_joke(); else xrr_say("NICE TRY");
        xrr_log("PRACTICE SYNC on deck %u: kept from the player", ch);
        return 1;
    }
    if (id == RRP_KEY_BACK && op == RRP_OP_DOWN && g_want && (shift[1] || shift[2]) && !pr_menu_open()) { g_leave = 1; g_want = 0; }
    return 0;
}

/* ---- start: always, as the setting may come on later. Until then its hooks only pass the calls on ---- */
static int stock(void)
{
    static const struct { uint32_t a, w0, w1; const char *n; } C[] = {
        { A_PE_GETPOS, PE_GET_W0, PE_GET_W1, "PlayEngine::getPlayingPosition" },
        { A_PE_ISPLAY, PE_GET_W0, PE_GET_W1, "PlayEngine::isPlaying" },
        { A_PE_ISSYNC, PE_ISSYNC_W0, PE_ISSYNC_W1, "PlayEngine::isSyncOn" },
        { A_PL_BEATPOS, PL_BEATPOS_W0, PL_BEATPOS_W1, "Player::getBeatPosInfo" },
    };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w[2] = { 0, 0 };
        if (rrp_peek(C[i].a, w, 8) || w[0] != C[i].w0 || w[1] != C[i].w1) { xrr_log("PRACTICE refused: %s not stock (0x%x 0x%x)", C[i].n, w[0], w[1]); return 0; }
    }
    return 1;
}
static int hide_install(void)       /* all five calls are looked at before the first one is changed */
{
    static const struct { uint32_t site, fn; void *hook; } H[] = {
        { UI_TEMPOBPM_SITE1, UI_TEMPOBPM_FN, (void *)h_tempo_bpm }, { UI_TEMPOBPM_SITE2, UI_TEMPOBPM_FN, (void *)h_tempo_bpm },
        { UI_BPMVALID_SITE1, UI_BPMVALID_FN, (void *)h_bpm_valid }, { UI_BPMVALID_SITE2, UI_BPMVALID_FN, (void *)h_bpm_valid },
        { UI_BFXBPM_SITE, UI_BFXBPM_FN, (void *)h_bfx_bpm },
    };
    for (unsigned i = 0; i < sizeof H / sizeof *H; i++) {
        uint32_t w = 0, want = 0xeb000000u | (((H[i].fn - H[i].site - 8) >> 2) & 0x00ffffffu);
        if (rrp_peek_word(H[i].site, &w) || w != want) { xrr_log("PRACTICE refused: the call at 0x%x is not stock (0x%x, expected 0x%x)", H[i].site, w, want); return -1; }
    }
    for (unsigned i = 0; i < sizeof H / sizeof *H; i++)
        if (xrr_call_hook_plain(H[i].site, H[i].fn, H[i].hook) != 0) return -1;    /* those already in only pass the call on */
    return 0;
}
static int practice_init(void)
{
    pthread_t th;
    pthread_attr_t at;
    g_level = level_set() < 0 ? 0 : level_set();
    bm_init(&g_game, g_level);
    if (!stock()) return -1;
    if (xrr_onkey_install() != 0) { xrr_log("PRACTICE refused: KeyManager::onKey not stock"); return -1; }
    if (hide_install() != 0) return -1;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 64 * 1024);
    int rc = pthread_create(&th, &at, practice_thread, NULL);
    pthread_attr_destroy(&at);
    if (rc) { xrr_log("PRACTICE refused: no thread (%d)", rc); return -1; }
    pthread_detach(th);
    xrr_onkey_subscribe(practice_key);
    xrr_log("PRACTICE ready: %s%d", level_set() < 0 ? "off, level " : "on, SHIFT + BACK ends it, level ", g_level + 1);
    return 0;
}

const xrr_module xrr_mod_practice = { "practice", 0, practice_init, NULL, 1 };
