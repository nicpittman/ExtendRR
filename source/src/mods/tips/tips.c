/* tips.c -- ExtendRR: tips, when one is said and which keys are named. The texts: tips_text.c. The look: tips_draw.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * THE LINE. A screen opens, 0.4 s later one line fades in, and it is gone after 4 s or with the first press. It comes the first two times
 * after power-on (tips = first: once; over a song list always once), and it is the last in the row for the plane (menu.c pn_tick): a box, a line, a sign or a note of another
 * mod has the place before it. It stands where the screen has nothing to read:
 *   the player's own screen   between the two waveforms, right of the playhead
 *   CDJ View                  in the bar at the foot, between the Beat FX and the clocks
 *   VJ View                   along the top, where the first line of that view always stood
 *   our song list             on the headings of its columns, as the keys of SHIFT there
 *   the player's own list     top right, where "ADDED TO UP NEXT" comes
 * Never while two decks are heard together, a message of the player's is up, or something has the knob. Screens that have a line with
 * their keys anyway (the MODS menu and all its pages, FX page, Beatmatching, tests, RR Arcade, Demo) get none.
 *
 * AT THE RIGHT MOMENT. xrr_tips_moment(): the same line and place, each once after power-on; one that had no calm moment within
 * 5 s is dropped and may come another time.
 *
 * THE SHEET. shift.c asks for it when SHIFT is held: the keys of this screen, then those with SHIFT.
 *
 * tips = off: xrr_tips_on() is 0, every call returns at once, and nobody's picture is another one. Threads: moments and xrr_tips_on from any
 * thread, xrr_tips_key on the key thread (one number is written), the rest on the menu's, which alone owns the plane.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "../../ask/dc_line.h"
#include "../browse/brw_look.h"
#include "../../ask/btnnamed.h"
#include "../../ask/menu.h"
#include "../../ask/settings.h"
#include "tips_int.h"
#include "../../ask/view.h"
#include "../../ask/busy.h"
#include "../beatx/beatx.h"
#include "../../ask/rows.h"
#include "../browse/browse.h"
#include "../../ask/full.h"
#include "../../ask/keys.h"
#include "../browse/chips.h"
#include "../../core/features.h"

/* asked of other modules, if the build has them */
XRR_MAY_LACK(xrr_cdjview_info);
XRR_MAY_LACK(xrr_cdjview_shows_any);
XRR_MAY_LACK(xrr_cdjview_foot_free);
XRR_MAY_LACK(xrr_cdjview_foot_end);         /* cdjview_foot.c: no AUTO PLAY, recording or set clock there: a tip stands at the right end */
XRR_MAY_LACK(xrr_cdjview_quick_open);
XRR_MAY_LACK(xrr_brw_where);       /* how wide our song list is, 0 = no room for a line, -1 = a box over it has the knob */
XRR_MAY_LACK(xrr_brw_stock_stems);
XRR_MAY_LACK(xrr_browse_running);
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_fxpage_up);
XRR_MAY_LACK(xrr_samples_pads);
XRR_MAY_LACK(xrr_upnext_stock_key);
XRR_MAY_LACK(xrr_gal_there);               /* galaxy/galaxy.c: the song list has a map */
/* these come with other parts of this version; what is said here is right with them and without them */
XRR_MAY_LACK(xrr_brw_key);                    /* the song list with the player's own keys */
XRR_MAY_LACK(brw_find_types);                     /* its search: letters are chosen now */
XRR_MAY_LACK(full_on);                            /* the menu over the whole screen: MENU alone opens it in our views */
XRR_MAY_LACK(both_watch);      /* both SHIFT keys: all mods off and on */

#ifndef TIPS_HAS
#define TIPS_HAS(f) ((f) != NULL)         /* this build has it; the host test answers itself */
#endif
#define EVERY    200                     /* ms between two looks at which screen is up */
#define SETTLE   400
#define LATE     3000                    /* no calm moment so long after it opened: not this time */
#define STAY     4000
#define STEP     60                      /* of the fade */
#define KEEP     5000                    /* so long a moment is worth telling */
#define GONE     250                     /* nobody asked for the line: something else had the plane */

static int g_set = -1;                   /* how often: 2, 1; 0 = off; -1 = not started, or refused */
static long g_press;                     /* the last key */
static unsigned g_asked, g_told;         /* moments: a bit each */
static long g_asked_at[TM_N];            /* all five are read and written by several threads: only through these two */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_RELAXED)
#define PUT(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELAXED)
int xrr_tips_on(void) { return GET(g_set) > 0 && xrr_mods_on(); }
void xrr_tips_key(unsigned id, unsigned op)
{
    if (GET(g_set) > 0 && (op == RRP_OP_DOWN || (op == RRP_OP_TURN && id == RRP_KEY_KNOB))) { long now = xrr_now_ms(); PUT(g_press, now ? now : 1); }
}
void xrr_tips_moment(int what)
{
    if (what < 0 || what >= TM_N || !xrr_tips_on() || (GET(g_told) >> what & 1 && !tips_moments[what].each)) return;
    __atomic_store_n(&g_asked_at[what], xrr_now_ms(), __ATOMIC_RELAXED);
    __atomic_fetch_or(&g_asked, 1u << what, __ATOMIC_RELEASE);
}
const char *xrr_tips_empty(int which, const char *was) { return which >= 0 && which < TE_N && xrr_tips_on() ? tips_empty[which] : was; }

/* ------------------------------- what is right now ------------------------- */
static int g_wide, g_filled = 1;         /* our song list; something is in it */
static int row_of(const char *key) { for (int i = 0; i < set_count(); i++) if (!strcmp(set_at(i)->key, key)) return i; return -1; }
static int is_on(const char *key) { int i = row_of(key); return i >= 0 && set_usable(i) > 0 && set_is_on(i); }
static int runs(const char *module) { int on; return xrr_module_switch(module, &on) == 1 && on; }
static int library(void) { return xrr_browse_running && xrr_browse_running(); }
static int cfg_is(const char *key, const char *word, int unset) { char v[24]; return xrr_cfg(key, v, sizeof v) ? !strcmp(v, word) : unset; }
static int sampling(void) { return xrr_samples_pads && (xrr_samples_pads(0) || xrr_samples_pads(1)); }
static int rule(void) { return xrr_screen_keys && xrr_screen_keys(); }       /* the key alone is ours, with SHIFT stock (menu/keyrule.c) */
static int stemming(void)
{
    int on = 0, bypass; unsigned muted;
    if (!runs("stems")) return 0;
    for (int d = 0; d < 2 && !on; d++) sct_state(d, &on, &muted, &bypass);
    return on;
}
XRR_MAY_LACK(xrr_brw_tags_on);      /* browse/taglist_page.c */
XRR_MAY_LACK(xrr_automix_on);       /* automix/automix.h */
XRR_MAY_LACK(xrr_deckc_sign);       /* ask/dc_sign.h */
XRR_MAY_LACK(brw_chips_row);     /* browse/chips.h */
int tips_stands(const struct tips_key *k, int screen)
{
    if (screen < 0 || screen >= TS_N || !(k->on >> screen & 1)) return 0;
    switch (k->when) {
    case TW_FILLED:   return g_filled != 0;
    case TW_SET:      return is_on(k->set);
    case TW_EXTRA:    return decks_now() > 2;
    case TW_ROW:      return row_of(k->set) >= 0;
    case TW_NO_ROW:   return row_of(k->set) < 0;
    case TW_VIEWS:    { int i = row_of("view"); return i >= 0 && set_usable(i) > 0; }
    case TW_OUR_LIST: return menu_list_mods() && library();
    case TW_NEW_LIST: return TIPS_HAS(xrr_brw_key) && (screen >= TS_PLACES || (menu_list_mods() && library()));
    case TW_OLD_LIST: return !TIPS_HAS(xrr_brw_key);
    case TW_MENU_KEY: return !rule() && TIPS_HAS(full_on);
    case TW_NO_MENU_KEY: return !rule() && !TIPS_HAS(full_on);
    case TW_VJ_PADS:  return !cfg_is("vj_pads", "off", 0) && !cfg_is("vj_decks", "on", 0) && !sampling();      /* with both decks under the picture knob, INFO and pads are for mixing (ask/view.h) */
    case TW_VJ_PICS: case TW_VJ_DECKS: return cfg_is("vj_decks", "on", 0) == (k->when == TW_VJ_DECKS) && (!k->set || row_of(k->set) >= 0);
    case TW_AUTOMIX: case TW_NO_AUTOMIX: return is_on("automix_key") && (xrr_automix_on && xrr_automix_on()) == (k->when == TW_AUTOMIX);
    case TW_HAND3: case TW_MIC3: return xrr_deckc_sign && xrr_deckc_sign() == 3 && (k->when == TW_MIC3) != cfg_is("deckc_fader", "fader 1", 1);      /* the left side works deck 3 (ask/dc_sign.h), with its fader and knobs or, where that is chosen, the MIC's */
    case TW_HOT:      return runs("sample_pad") && cfg_is("sample_key", "hot cue", 1) && !sampling();
    case TW_SLIPLOOP: return runs("sample_pad") && cfg_is("sample_key", "slip loop", 0) && !sampling();
    case TW_JUMP:     return runs("sample_pad") && cfg_is("sample_key", "beat jump", 0) && !sampling();
    case TW_SAMPLING: return sampling();
    case TW_STEMMING: return !sampling() && stemming();
    case TW_QUEUE:    return !rule() && xrr_upnext_stock_key && library();      /* where the key rule holds, a stock page keeps all its keys */
    case TW_RULE:     return rule();
    case TW_NO_RULE:  return !rule();
    case TW_RULE_LIST: return rule() && library();
    case TW_TAGS: case TW_NO_TAGS:      /* TAG TRACK and TAG LIST are for our tag list, or for Up Next */
        if ((xrr_brw_tags_on && xrr_brw_tags_on()) != (k->when == TW_TAGS)) return 0;
        return screen >= TS_PLACES ? TIPS_HAS(xrr_brw_key) : rule() && library();
    case TW_WAVES:    return !cfg_is("cdjview_look", "classic", 0);
    case TW_GALAXY:   return xrr_gal_there && xrr_gal_there();
    case TW_FILTERS: case TW_FILTERS_HELD: return (xrr_gal_there && xrr_gal_there()) == (k->when == TW_FILTERS_HELD) && TIPS_HAS(brw_chips_row) && brw_chips_row() != NULL;           /* not in TAG LIST and in one's own playlists */
    case TW_STRIP:    return rule() && xrr_cdjview_quick_open != NULL;
    default:          return 1;
    }
}

/* -------------------------------- which screen ------------------------------ */
static int over_all(void)                /* the plane is free for a line: TS_, -1 = none that has one */
{
    int mode = 0;
    if (xrr_cdjview_lent && xrr_cdjview_lent()) return -1;
    if (xrr_cdjview_shows_any && xrr_cdjview_shows_any()) {
        if (xrr_cdjview_quick_open && xrr_cdjview_quick_open()) return TS_QUICK;
        if (xrr_cdjview_info(&mode) < 0) return -1;
        return mode == 3 ? TS_VJ : mode == 4 ? TS_STACKED : mode == 5 ? TS_VERTICAL : mode == 2 ? TS_SINGLE : TS_DOUBLE;
    }
    if (!rrp_stock_elsewhere()) return TS_STOCK;
    return xrr_brw_stock_stems && xrr_brw_stock_stems() >= 0 ? TS_PLAYERS_LIST : -1;
}
static int list_screen(void)
{
    int lvl = 0, cat = 0;
    g_wide = xrr_brw_where ? xrr_brw_where(&lvl, &cat, &g_filled) : 0;
    if (TIPS_HAS(brw_find_types) && brw_find_types()) return TS_SEARCH;
    if (lvl != L_TRK) return TS_PLACES;
    return cat == C_UP ? TS_UPNEXT : cat == C_MIX ? TS_BEST : cat == C_HIST ? TS_HISTORY : TS_SONGS;
}
static int in_list(void) { int s = list_screen(); return g_wide > 0 && !g_filled ? -1 : g_wide > 0 ? s : g_wide - 1; }          /* -1: no line there (nothing in it: that place speaks itself); -2: not now */

/* Two decks are heard, or ExtendRR cannot tell: no time to read */
static int in_a_mix(void)
{
    int heard = 0;
    for (int d = 0; d < 2; d++) {
        static uint8_t plays[2];
        struct rrp_transport t; struct rrp_mix m; uint32_t seen;
        int rc = rrp_deck_transport(d, &t, &seen);
        if (rc != RRP_TR_MOVING) plays[d] = !rc && t.playing;        /* caught in the middle of a change: as it was */
        heard += plays[d] && (rrp_deck_mix(d, &m) || m.level > 8);
    }
    struct xdeck x;
    for (int d = 2; d < decks_now(); d++) heard += xdeck_now(d, &x) && x.playing && x.level > 8;
    return heard > 1;
}
static int no_message(void) { return rrp_stock_message() <= 0 && rrp_stock_deck_message(0) <= 0 && rrp_stock_deck_message(1) <= 0; }      /* of the player's, on its own screen */
static int calm(int screen)
{
    if (in_a_mix() || rrp_stock_message() > 0) return 0;
    if (screen >= TS_STOCK && screen <= TS_VJ) for (int d = 0; d < 2; d++) if (rrp_stock_deck_message(d) > 0) return 0;
    return screen < TS_STACKED || screen > TS_VERTICAL || !xrr_cdjview_foot_free || (xrr_cdjview_foot_free() && (!xrr_cdjview_foot_end || xrr_cdjview_foot_end()));
}

/* ----------------------------------- the line ------------------------------- */
void tips_word(char *o, size_t n, const char *what, int line)
{
    snprintf(o, n, "%s", what);
    if (line && o[0] >= 'A' && o[0] <= 'Z' && o[1] >= 'a' && o[1] <= 'z') o[0] += 32;
}
const char *tips_key_is(const char *key)
{
    static char o[4][sizeof ((struct tips_cell *)0)->key]; static int at;
    if (key[0] != '=') return key;
    at = (at + 1) % 4; btn_named(key + 1, o[at], sizeof o[0]);
    return o[at];
}
XRR_MAY_LACK(xrr_left_out);      /* core/features.h */
static const char *words_of(const struct tips_key *k)            /* as btn_what(): without Radio in a build that does not have it */
{ return !strcmp(k->what, "Automix, Radio") && xrr_left_out && xrr_left_out("radio") ? "Automix" : k->what; }
static const char *with_shift(const char *key, int screen)            /* what the sheet says of it; NULL = nothing now */
{
    const char *k, *what; int rc;
    for (int i = 0; i < tips_nkeys; i++) if (tips_keys[i].part == TK_SHIFT && !strcmp(tips_keys[i].key, key) && tips_stands(&tips_keys[i], screen)) return words_of(&tips_keys[i]);
    for (int i = 0; (rc = shift_row(i, 0, &k, &what)) >= 0; i++) if (rc && !strcmp(tips_key_name(k), key)) return what;
    return NULL;
}
static void line_of(struct tips_line *l, int screen, int most)       /* as many of its keys as there is room for, and always the last one */
{
    memset(l, 0, sizeof *l);
    const struct tips_key *k[TL_ITEMS + 1]; int n = 0;
    for (int at = 1; at <= 9; at++)
        for (int i = 0; i < tips_nkeys && n <= TL_ITEMS; i++) if (tips_keys[i].line == at && tips_stands(&tips_keys[i], screen)) { k[n++] = &tips_keys[i]; break; }
    if (n < 2 && (!n || k[0]->line == 9) && screen != TS_STOCK) return;       /* it would say nothing about this screen */
    while (n) {
        l->n = 0;
        for (int i = 0; i < n && l->n < TL_ITEMS; i++) {
            snprintf(l->it[l->n].key, sizeof l->it[0].key, "%s", tips_key_is(k[i]->key));
            tips_word(l->it[l->n++].what, sizeof l->it[0].what, k[i]->what, 1);
        }
        if (n <= TL_ITEMS && tips_line_w(l) <= most) return;
        if (n < 2) break;
        k[n - 2] = k[n - 1]; n--;                                    /* the one before the last goes */
    }
    l->n = 0;
}

enum { NONE, UP, LEAVES };
static struct {
    int st; long at;                     /* since when */
    int step, screen, each;              /* of the fade; whose line it is; it answers a key, so it comes in any case */
    struct tips_line l;
    int here; long since; int done;      /* the screen now, since when, and that it had its line or missed it */
    long called, looked;
    uint8_t times[TS_N];
} T = { .here = -1 };
#define PX_N ((TL_TOP + 24) * 32)       /* the biggest of them */
static uint16_t g_px[PX_N];
static rrp_view g_v[2];                  /* two in turn: the menu takes another one for another size */
static int g_at_v;
#define FOOT UI_RGB(24, 28, 40)          /* CDJ View's bar (cdjview_int.h T_PANEL) */
static void render_line(void)
{
    const rrp_view *v = &g_v[g_at_v]; const ui_surface s = { g_px, v->w, v->h };
    const uint16_t ground = T.screen >= TS_STACKED && T.screen <= TS_VERTICAL ? FOOT : UI_BLACK;
    ui_fill(&s, 0, 0, v->w, v->h, ground);
    tips_line_draw(&s, (v->w - tips_line_w(&T.l)) / 2, (v->h - TL_H) / 2, &T.l, ground, T.step);
}
static void place(void)                  /* the plane takes even places and widths */
{
    int w = (tips_line_w(&T.l) + 2 * UI_GAP + 7) & ~7, h = TL_H, x, y;
    switch (T.screen) {
    case TS_STOCK:        x = 668 - w; y = 142; break;
    case TS_VJ:           x = (800 - w) / 2; y = 6; h = 22; break;
    case TS_PLAYERS_LIST: x = 800 - w; y = 0; h = 32; break;         /* as brw_toast */
    default:              x = 792 - w; y = 460; break;          /* the right end of the foot, which is empty then (cdjv_foot_free): the Beat FX end at 382 at most */
    }
    if (w * h > PX_N) h = PX_N / w;
    g_at_v ^= 1;
    g_v[g_at_v] = (rrp_view){ w, h, x & ~1, y, 255, g_px, render_line, "tip", 1 };
}

static void start(int screen, long now, int each)
{
    T.st = UP; T.at = now; T.step = 1; T.screen = screen; T.each = each;
    if (screen < TS_PLACES) place();
}
static void drop(void) { T.st = NONE; T.step = 0; }
static int say_moment(int screen, long now)
{
    unsigned a = __atomic_load_n(&g_asked, __ATOMIC_ACQUIRE);
    for (int m = 0; a && m < TM_N; m++) {
        if (!(a >> m & 1)) continue;
        const int cdj = screen >= TS_STACKED && screen <= TS_VERTICAL;
        const int fits = m == TM_STOCK_LIST ? screen == TS_PLAYERS_LIST : m == TM_BACK_CDJ || m == TM_BACK_VJ ? screen == TS_STOCK && no_message()
            : m == TM_NO_PHRASES ? cdj && is_on("cdjview_phrase") : m == TM_WAY_OUT ? cdj || screen == TS_VJ : screen < TS_PLAYERS_LIST;
        if (now - __atomic_load_n(&g_asked_at[m], __ATOMIC_RELAXED) > KEEP) { __atomic_fetch_and(&g_asked, ~(1u << m), __ATOMIC_ACQ_REL); continue; }
        if (!fits || (!tips_moments[m].each && !calm(screen))) continue;
        __atomic_fetch_and(&g_asked, ~(1u << m), __ATOMIC_ACQ_REL); PUT(g_told, GET(g_told) | 1u << m);      /* only this thread writes it */
        const char *what = tips_moments[m].what ? tips_moments[m].what : with_shift("BACK", screen);
        if (!what) continue;
        memset(&T.l, 0, sizeof T.l); T.l.n = 1;
        snprintf(T.l.it[0].key, sizeof T.l.it[0].key, "%s", tips_key_is(tips_moments[m].key));
        tips_word(T.l.it[0].what, sizeof T.l.it[0].what, what, tips_moments[m].key[0] != 0);
        if (!tips_moments[m].each) xrr_log("TIPS said: %s", what);
        start(screen, now, tips_moments[m].each);
        return 1;
    }
    return 0;
}
int xrr_tips_answers(void) { return xrr_tips_on() && (__atomic_load_n(&g_asked, __ATOMIC_ACQUIRE) & (1u << TM_BACK_CDJ | 1u << TM_BACK_VJ) || (T.st != NONE && T.each && T.screen == TS_STOCK)); }
/* One look. 0 = nothing to be seen, 1 = as before, 2 = to be drawn */
static int room(int screen) { return screen >= TS_PLACES ? g_wide - 2 * UI_PAD : screen == TS_PLAYERS_LIST ? TL_TOP : screen == TS_VJ ? TL_VJ : TL_MOST; }
static int turn(int (*where)(void), long now)
{
    if (now - T.called > GONE) drop();
    T.called = now;
    if (T.st == NONE || now - T.looked >= EVERY) {
        if (now - T.looked < EVERY) return 0;
        T.looked = now;
        int is = where();
        if (is == -2) { T.done = 1; drop(); return 0; }
        if (is != T.here) {
            T.here = is; T.since = now; T.done = 0; drop();
            if (is == TS_PLAYERS_LIST && menu_list_mods()) xrr_tips_moment(TM_STOCK_LIST);
        }
        if (is < 0 || is == TS_QUICK) { drop(); return 0; }
        if (T.st == NONE) {
            if (GET(g_press) > T.since || now - T.since > LATE) T.done = 1;
            if (now - T.since < SETTLE) return 0;
            if (say_moment(is, now)) { T.done = 1; return 2; }
            if (T.done || T.times[is] >= (is >= TS_PLACES && is <= TS_SEARCH ? !!GET(g_set) : GET(g_set)) || !calm(is)) return 0;          /* over a song list once is enough */
            line_of(&T.l, is, room(is));
            T.done = 1;
            if (!T.l.n) return 0;
            T.times[is]++;
            xrr_log("TIPS line: %s%s%s", tips_screens[is].name, tips_screens[is].more[0] ? ", " : "", tips_screens[is].more);      /* twice for each screen at most */
            start(is, now, 0);
            return 2;
        }
        if (T.st == UP && (T.each ? is == TS_STOCK && !no_message() : !calm(is))) { T.st = LEAVES; T.at = now; }
    }
    if (T.st == UP && (now - T.at >= STAY || GET(g_press) > T.at)) { T.st = LEAVES; T.at = now; }
    int s = (int)((now - T.at) / STEP) + 1, step = s > TL_FADE ? TL_FADE : s;
    if (T.st == LEAVES) { step = TL_FADE - step; if (!step) { drop(); return 0; } }
    if (step == T.step) return 1;
    T.step = step;
    return 2;
}
const rrp_view *xrr_tips_line(int *changed)
{
    if (!xrr_tips_on()) { if (T.st) drop(); return NULL; }
    int r = turn(over_all, xrr_now_ms());
    if (!r) return NULL;
    if (r == 2) *changed = 1;
    return &g_v[g_at_v];
}
int xrr_tips_list(int held)
{
    static int up;                       /* a line is in the list's picture */
    int r = 0, was = up;
    if (held || !xrr_tips_on()) { if (T.st) drop(); } else r = turn(in_list, xrr_now_ms());
    up = r != 0;
    return was && !up ? 2 : r == 2;
}
void xrr_tips_list_draw(uint16_t *px, int w, int h)
{
    const ui_surface s = { px, w, h };
    if (T.st == NONE || T.screen < TS_PLACES || !T.step) return;
    ui_fill(&s, 0, 32, g_wide > 0 && g_wide < w ? g_wide : w, TL_H + 3, UI_BLACK);
    tips_line_draw(&s, UI_PAD, 34, &T.l, UI_BLACK, T.step);
}

/* ---------------------------------- the sheet ------------------------------- */
static struct tips_sheet g_sheet;
const char *tips_key_name(const char *key) { return !strcmp(key, "TURN") ? "TURN" : !strcmp(key, "PUSH") ? "PUSH" : key; }
static int no_room(int from)
{
    const struct tips_sheet *t = &g_sheet; const int n = t->here + t->with;
    return n >= TT_MOST || tips_sheet_rows(from ? t->here : n + 1, from ? t->with + 1 : 0) > TT_ROWS;
}
static int add(int from, const char *key, const char *what)          /* one row for each key: the first one stays */
{
    struct tips_sheet *t = &g_sheet; int n = t->here + t->with;
    for (int i = from; i < n; i++) if (!strcmp(t->c[i].key, key)) return 0;
    if (no_room(from)) { xrr_log("SHIFT_NO_ROOM %s", key); return 0; }
    snprintf(t->c[n].key, sizeof t->c[n].key, "%s", key);
    snprintf(t->c[n].what, sizeof t->c[n].what, "%s", what);
    return 1;
}
static int sheet_screen(int list)
{
    if (list) return list_screen();
    if (xrr_fxpage_up && xrr_fxpage_up()) return TS_FXPAGE;
    int s = over_all();
    return s >= 0 && s < TS_PLAYERS_LIST && xrr_practice_on && xrr_practice_on() ? TS_PRACTICE : s;
}
/* with an extra deck the sheet has many keys, and lies over two decks that play: then a target stands there once, and what the player's own buttons do with SHIFT is left to the page Buttons */
static int spare(int crowded, const char *key, const char *what)
{
    const struct tips_sheet *t = &g_sheet;
    if (!crowded) return 0;
    if (!strncmp(what, "Stock ", 6) && strcmp(key, "BACK")) return 1;
    for (int i = 0; i < t->here; i++) if (!strcmp(t->c[i].what, what)) return 1;
    return 0;
}
/* WITH SHIFT begins with what belongs to the screen one is on */
static void sorted(struct tips_sheet *t, int screen)
{
    static const char *const FIRST[3][5] = {          /* the player's screen, CDJ View, VJ View */
        { "TURN", "MEMORY", "SYNC", "LEVEL/DEPTH" }, { "TURN", "BACK", "TEMPO", "MEMORY", "SYNC" }, { "TURN", "PADS", "BACK", "SYNC" } };
    if (screen < TS_STOCK || screen > TS_VJ) return;
    const char *const *key = FIRST[screen == TS_STOCK ? 0 : screen == TS_VJ ? 2 : 1]; int to = t->here; const int end = t->here + t->with;
    for (int k = 0; k < 5 && key[k]; k++) for (int i = to; i < end; i++) if (!strcmp(t->c[i].key, key[k])) {
        const struct tips_cell c = t->c[i]; memmove(&t->c[to + 1], &t->c[to], (size_t)(i - to) * sizeof c); t->c[to++] = c; break;
    }
}
int xrr_tips_sheet(int list, int *w, int *h)
{
    static char picture[16];
    struct tips_sheet *t = &g_sheet; const char *key, *what, *shot = NULL, *vinyl = NULL; int screen, rc;
    if (!xrr_tips_on() || (screen = sheet_screen(list)) < 0) return 0;
    memset(t, 0, sizeof *t);
    t->name = tips_screens[screen].name; t->more = tips_screens[screen].more;
    if (screen == TS_VJ && xrr_cfg("vj_picture", picture, sizeof picture)) { ui_caps(picture, sizeof picture, picture); t->more = strcmp(picture, "JULIA") ? picture : "FRACTAL"; }      /* as the menu writes it */
    t->close = TIPS_HAS(both_watch) ? tips_both_off : tips_close;
    /* a box of another mod has the knob: what TURN and PUSH do then, it says itself */
    const int crowded = !list && decks_now() > 2;
    int boxed = !list && screen != TS_FXPAGE && screen != TS_PRACTICE && xrr_knob_taken();
    for (int i = 0; i < tips_nkeys && !boxed && t->here < TT_COL * 5; i++) if (tips_keys[i].part == TK_HERE && tips_stands(&tips_keys[i], screen)) t->here += add(0, tips_key_is(tips_keys[i].key), tips_keys[i].what);
    for (int i = 0; i < tips_nkeys; i++) if (tips_keys[i].part == TK_SHIFT && tips_stands(&tips_keys[i], screen)) t->with += add(t->here, tips_keys[i].key, words_of(&tips_keys[i]));
    for (int i = 0; (rc = shift_row(i, list, &key, &what)) >= 0; i++) {
        if (rc && !strcmp(key, "REC")) shot = what; else if (rc && !strcmp(key, "VINYL")) vinyl = what; else if (rc && !spare(crowded, key, what)) t->with += add(t->here, tips_key_name(key), what);
    }
    if (crowded) vinyl = shot = NULL;
    if (vinyl && !no_room(t->here)) t->with += add(t->here, "VINYL", vinyl);     /* these two last, and only where there is room */
    if (shot && !no_room(t->here)) t->with += add(t->here, "REC", shot);         /* the screenshot last: on a full sheet the buttons of a set are worth more, and its menu row names the button */
    sorted(t, screen);
    int col[TT_COL];
    if (tips_sheet_cols(t, col) < 0) xrr_log("SHIFT_NO_ROOM %s", t->name);
    *w = TT_W; *h = tips_sheet_h(t);
    return t->here + t->with;
}
void xrr_tips_sheet_draw(const ui_surface *s, int x0, int y0) { tips_sheet_draw(s, x0, y0, &g_sheet); }

/* ---------------------------------- the module ------------------------------ */
static void tips_poll(void)
{
    char v[12];
    int was = GET(g_set);
    if (was < 0) return;
    int to = !xrr_cfg("tips", v, sizeof v) || !strcmp(v, "on") ? 2 : !strncmp(v, "first", 5) ? 1 : !strcmp(v, "off") ? 0 : 2;
    if (to != was) xrr_log("TIPS %s", to == 2 ? "on" : to ? "first time only" : "off");
    PUT(g_set, to);
}
static int tips_init(void)
{
    if (!xrr_say_ok()) { xrr_log("TIPS_REFUSED the menu does not run: no place for a line"); return -1; }
    PUT(g_set, 0);
    tips_poll();
    return 0;
}
const xrr_module xrr_mod_tips = { "tips", 1, tips_init, tips_poll, 1 };
