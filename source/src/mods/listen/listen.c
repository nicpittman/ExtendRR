/* listen.c -- ExtendRR, LISTEN: the held key, and what the song's row says. See listen.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The key thread only notes that the key is down or up, and hands a short press on. The menu's thread sees a new press, looks up the song under the cursor and hands it
 * to our own thread (ls_run.c). Another row, another list: let go.
 */
#include <pthread.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../browse/library.h"
#include "../browse/onlist.h"
#include "../../ask/listen.h"
#include "../tips/tips_line.h"
#include "ls_int.h"

#pragma weak xrr_brw_keys
#pragma weak tips_line_draw
#pragma weak tips_line_w
int xrr_brw_keys(void);                          /* our list is on the screen and has the keys (../menu/menu.c) */
int xrr_browse_preview(const char *dir, const char *anlz, char *out, size_t cap);

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define PUT(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define HINT_MS 1500                             /* the cursor rests: how to hear the song */
#define HINTS   12                               /* so often since power-on, and not once it was used */
#define SAY_WAIT_MS 900                          /* so long after the press without a sound is worth a word */

static int g_on, g_known;                        /* the setting; the program has the known code */

/* -------------------------------- key thread ----------------------------- *
 * One press is one thing. Down: kept, and the song is made ready without a sound. Held for LS_HOLD_MS it is LISTEN; let go before that it is
 * the short press it always was, and goes, whole, to whom it would have gone. Whoever takes g_unsure decides which of the two: once. */
static unsigned g_presses; static unsigned next_press(void) { unsigned p; do p = __atomic_add_fetch(&g_presses, 1, __ATOMIC_ACQ_REL); while (!p); return p; }
static unsigned g_free, g_eaten;                 /* the press that plays without a hand on the key; the key whose release is ours too */
static int g_used, g_hint, g_hints;              /* menu thread. LISTEN was heard since power-on; its line is there; so often it came */
static int plays_free(void) { const unsigned p = GET(g_free); return p && GET(ls_held) == p; }
static struct { int own, up, brief; unsigned press; long at; } K[2];         /* the key's two sides */
static unsigned g_unsure[2], g_hold; static long g_down[2];
int xrr_listen_here(int shift) { return !shift && GET(g_on) && xrr_brw_keys && xrr_brw_keys() && xrr_mods_on() && rrp_computer_mode() != 1; }
/* A computer offers its songs: then the rekordbox button is the way to them, and its lamp says so. Cannot be read: the same */
static int g_song;                               /* menu thread: the cursor stands on one */
static int rb_offered(void) { uint32_t v = 0; return rrp_peek_word(RB_LINK, &v) || v; }
int xrr_listen_lamp(void)
{
    static long at; static int can; const long now = xrr_now_ms();
    if (!at || now - at >= 250) { at = now; can = xrr_listen_here(0) && !rb_offered(); }
    return !can || !g_song ? 0 : ls_is_hold(GET(ls_held)) ? 2 : 1;
}
int ls_is_hold(unsigned press)                   /* any thread: the press has become a hold. Before that nothing may sound or be said */
{
    if (!press || GET(g_hold) == press) return press != 0;
    if (GET(ls_held) != press) return 0;
    for (int s = 0; s < 2; s++) {
        unsigned p = press;
        if (GET(g_unsure[s]) != press || xrr_now_ms() - GET(g_down[s]) < LS_HOLD_MS) continue;
        if (__atomic_compare_exchange_n(&g_unsure[s], &p, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { PUT(g_hold, press); return 1; }
    }
    return GET(g_hold) == press;
}
static int brief(int s)                          /* at its release, for all who ask the same answer */
{
    if (!K[s].own) return 0;
    if (!K[s].up) {
        unsigned p = K[s].press; K[s].up = 1;
        K[s].brief = __atomic_compare_exchange_n(&g_unsure[s], &p, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE) && xrr_now_ms() - K[s].at < LS_HOLD_MS;
        ls_let_go(K[s].press);
    }
    return K[s].brief;
}
int xrr_listen_waits(int *waits, unsigned id, unsigned ch, unsigned op, int shift)
{
    if (id != RRP_KEY_CALLNEXT || ch < 1 || ch > 2) return 0;
    if (op == RRP_OP_DOWN) return *waits = xrr_listen_here(shift);
    if (!*waits || (op != RRP_OP_UP && op != RRP_OP_CANCEL)) return *waits;
    *waits = 0;
    return brief((int)ch - 1) ? 2 : 1;
}
int xrr_listen_key(unsigned id, unsigned ch, unsigned op, int list)
{
    const int s = (int)ch - 1; const unsigned key = id << 8 | (ch & 255);
    if (id == RRP_KEY_USBSTOP && op == RRP_OP_DOWN) { PUT(ls_held, 0); return 0; }
    if (g_eaten == key && op != RRP_OP_DOWN) { if (op == RRP_OP_UP || op == RRP_OP_CANCEL) g_eaten = 0; return 1; }
    if (op == RRP_OP_DOWN && plays_free()) {     /* PUSH, BACK or the key itself end it and do nothing else; LOAD ends it and loads */
        const int only = id == RRP_KEY_KNOB || id == RRP_KEY_BACK || id == RRP_KEY_CALLNEXT || (id == RRP_KEY_REKORDBOX && list);
        if (only || id == RRP_KEY_LOAD) ls_let_go(GET(g_free));
        if (only) { g_eaten = key; return 1; }
    }
    if (id == RRP_KEY_REKORDBOX && op == RRP_OP_DOWN && list && !rb_offered() && xrr_listen_start()) { g_eaten = key; return 1; }
    if (id != RRP_KEY_CALLNEXT || ch < 1 || ch > 2) return 0;
    if (op == RRP_OP_DOWN) {
        K[s].up = 0; K[s].own = list && xrr_listen_here(0);
        if (!K[s].own) return 0;
        const unsigned presses = next_press();
        K[s].press = presses; K[s].at = xrr_now_ms(); PUT(g_down[s], K[s].at); PUT(g_unsure[s], presses); PUT(ls_turns, 0); PUT(ls_held, presses);
        return 1;
    }
    if (!K[s].own || (op != RRP_OP_UP && op != RRP_OP_CANCEL)) return K[s].own;
    const int was = brief(s); K[s].own = 0;
    return was ? 2 : 1;
}

/* ------------------------------ the menu's thread ------------------------ */
static int post(int song)                        /* the song under the cursor goes to our thread: 0 = done with this press, 1 = none, -1 = later */
{
    static char dat[1024]; const struct lib *l;
    if (pthread_mutex_trylock(&g_lib_mx)) return -1;
    const int i = song ? brw_song(&l) : -1; int rc = 1;
    if (i >= 0) {
        const struct trk *t = &l->t[i]; const char *anlz = l->pool + t->anlz;
        if (!anlz[0] || xrr_browse_preview(l->dir, anlz, dat, sizeof dat)) dat[0] = 0;
        rc = ls_run_ask(GET(ls_held), l->dir, l->pool + t->path, dat, t->secs);
    }
    pthread_mutex_unlock(&g_lib_mx);
    return rc;
}
int xrr_listen_start(void)
{
    if (!xrr_listen_here(0)) return 0;
    const unsigned p = next_press();
    PUT(ls_turns, 0); PUT(g_hold, p); PUT(g_free, p); PUT(ls_held, p);
    return 1;
}
int xrr_listen_end(void) { if (!plays_free()) return 0; ls_let_go(GET(g_free)); return 1; }
enum { W_NONE, W_LISTENING, W_WAIT, W_MIXING, W_LEVEL, W_END };
static unsigned g_posted; static int g_cur_v, g_cur_i;        /* the press that has its song, and where that stands */
static const char *why_not(int why)
{
    return why == LS_NO_FORMAT ? "NO PREVIEW OF THIS FILE" : why == LS_NO_FILE ? "SONG FILE NOT FOUND" : why == LS_NO_STICK ? "THE STICK IS OUT" : "NO PREVIEW NOW";
}
int xrr_listen_tick(int song)
{
    static unsigned mark; const unsigned press = GET(ls_held); g_song = song;
    if (press && press != g_posted) {
        const int rc = post(song);
        if (rc >= 0) { g_posted = press; g_cur_v = brw_v.lvl * 100 + brw_v.cat; g_cur_i = brw_v.cur; }
        if (rc > 0 && !ls_is_hold(press)) g_posted = 0;           /* it may still be a short press: not a word */
        else if (rc > 0) { ls_let_go(press); brw_say(M_WAIT, song ? "NO PREVIEW NOW" : "CHOOSE A SONG FIRST"); return 1; }
    } else if (press && (g_cur_i != brw_v.cur || g_cur_v != brw_v.lvl * 100 + brw_v.cat)) ls_let_go(press);       /* another row: this song is not meant any more */
    struct ls_view v; ls_run_view(&v);
    if (v.state == ST_NOT) { ls_run_told(); brw_say(M_WAIT, why_not(v.why)); return 1; }
    const unsigned now = xrr_listen_mark();
    static long rest; static int at = -1, lvl; const long ms = xrr_now_ms();
    if (now >> 24 == W_LISTENING) g_used = 1;
    if (at != brw_v.cur || lvl != brw_v.lvl * 100 + brw_v.cat || !song) { at = brw_v.cur; lvl = brw_v.lvl * 100 + brw_v.cat; rest = ms; }
    const int hint = song && !now && !g_used && (g_hint || g_hints < HINTS) && ms - rest >= HINT_MS && xrr_listen_here(0);
    if (hint != g_hint) { g_hint = hint; g_hints += hint; mark = now; return 1; }
    if (now == mark) return 0;
    mark = now;
    return 1;
}
int xrr_listen_turn(int d)
{
    if (!ls_is_hold(GET(ls_held))) return 0;
    const int by = d < 0 ? -d : d, n = by >= 20 ? 4 : by >= 10 ? 2 : by;       /* 1, or 10 and 20 when it is turned fast */
    __atomic_fetch_add(&ls_turns, d < 0 ? -n : n, __ATOMIC_ACQ_REL);
    return 1;
}

/* What the row says: the state, the word, seconds, and the line in 200 steps */
static int word(struct ls_view *v)
{
    ls_run_view(v); const int st = v->state; static long since; static int was;
    if (st != was) { was = st; since = xrr_now_ms(); }
    if (st == ST_NONE || st == ST_NOT || !ls_is_hold(GET(ls_held))) return W_NONE;
    if (st == ST_WAITS || st == ST_OPENS) return xrr_now_ms() - since > SAY_WAIT_MS ? W_WAIT : W_LISTENING;
    if (st == ST_END) return W_END;
    return ls_out_mixing() == 1 ? W_MIXING : ls_out_mixing() == 2 ? W_LEVEL : W_LISTENING;
}
unsigned xrr_listen_mark(void)
{
    struct ls_view v; const int w = word(&v); const uint32_t ms = v.ms, at = v.at;
    return w == W_NONE ? 0 : (unsigned)w << 24 | (ms ? (unsigned)((uint64_t)at * 400 / ms) : 0) << 12 | (at / 1000 & 0xfff);
}
/* The word in a block, as the key of a song that fits: solid green = it sounds, amber = look here. Then the line and the place in the song.
 * Beside the INFO panel there is room for the word only, so the line lies under it. */
void xrr_listen_row(const ui_surface *s, int x, int r, int y, int h, ui_ink in)
{
    static const char *const SAYS[] = { "", "PREVIEW", "THE DECKS HAVE PRIORITY", "TURN MIXING TO CUE", "TURN LEVEL UP", "END OF THE SONG" };
    static const char *const LESS[] = { "", "PREVIEW", "DECKS FIRST", "MIXING: CUE", "LEVEL: UP", "SONG ENDS" };
    struct ls_view v; const int w = word(&v), wide = r - x > 300, c = w == W_LISTENING ? UI_GREEN : UI_AMBER; char t[16];
    if (w == W_NONE || r - x < 100) return;
    const char *say = (wide ? SAYS : LESS)[w];
    const int by = y + (wide ? (h - UI_PILL_H) / 2 : 1), ty = by + (UI_PILL_H - UI_B.cap) / 2, tw = ui_text_w(&UI_B, say) + 2 * UI_GAP, end = r - UI_PAD;
    int lx = x, lw = tw, ly = y + h - 6, lh = 4;
    ui_fill(s, x, y, r - x, h, in.bg);
    ui_block(s, x, by, tw, UI_PILL_H, (uint16_t)c, in.bg);
    ui_text(s, x + UI_GAP, ty, &UI_B, say, UI_BLACK, (uint16_t)c);
    if (wide) {
        snprintf(t, sizeof t, "%u:%02u", (unsigned)(v.at / 60000), (unsigned)(v.at / 1000 % 60));
        ui_text_right(s, end, y + (h - UI_M.cap) / 2, &UI_M, t, in.text, in.bg);
        lx = x + tw + UI_PAD; lw = end - ui_text_w(&UI_M, "00:00") - UI_PAD - lx; lh = 6; ly = y + (h - lh) / 2;
    }
    ui_fill(s, lx, ly, lw, lh, UI_GREY);
    ui_fill(s, lx, ly, v.ms ? (int)((uint64_t)v.at * (unsigned)lw / v.ms) : 0, lh, in.text);
}
void xrr_listen_head(const ui_surface *s, int y, int r)      /* what the hands do now, where the headings are: drawn as the tips' line */
{
    static const struct tips_line HELD = { 2, { { "TURN", "8 bars forward or back" }, { "LET GO", "stops" } } }, FREE = { 2, { { "TURN", "8 bars forward or back" }, { "PUSH", "stops" } } };
    const struct tips_line L = plays_free() ? FREE : HELD;
    static const char ONLY[] = "headphones only";
    const int to = r - UI_PAD - ui_text_w(&UI_S, ONLY);
    ui_fill(s, 0, y, r, 20, UI_BLACK);
    if (tips_line_draw) tips_line_draw(s, UI_PAD, y + 1, &L, UI_BLACK, TL_FADE);
    if (!tips_line_w || UI_PAD + tips_line_w(&L) + 2 * UI_PAD <= to) ui_text(s, to, y + 5, &UI_S, ONLY, UI_GREY, UI_BLACK);
}

int xrr_listen_hint(void) { return g_hint; }
int xrr_listen_hint_draw(const ui_surface *s, int y, int r)
{
    static const struct tips_line L = { 1, { { "HOLD CUE/LOOP CALL >", "preview this song in the headphones" } } };
    if (!tips_line_draw || !tips_line_w || UI_PAD + tips_line_w(&L) + UI_PAD > r) return 0;
    ui_fill(s, 0, y, r, 20, UI_BLACK); tips_line_draw(s, UI_PAD, y + 1, &L, UI_BLACK, TL_FADE);
    return 1;
}

/* ---------------------------------- module -------------------------------- */
static void listen_poll(void)
{
    const int on = xrr_mods_on() && g_known && xrr_cfg_on("preview", 1);
    PUT(g_on, on);
    if (!on) { PUT(ls_held, 0); ls_out_away(); }
}
static int listen_init(void)
{
    if (!ls_out_known()) { xrr_log("LISTEN_REFUSED the headphones' way out is not the known code"); return -1; }
    g_known = 1;
    listen_poll();
    return 0;
}
static void listen_live(int on) { (void)on; listen_poll(); }
const xrr_module xrr_mod_listen = { .name = "preview", .def_on = 1, .init = listen_init, .poll = listen_poll, .dynamic = 1, .live = listen_live };
