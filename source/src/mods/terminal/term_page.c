/* term_page.c -- ExtendRR: MODS menu > More > Logs and tests > Terminal: the page, its keys and saving (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h over the whole screen. TURN and PUSH come from the menu. SHIFT + PUSH, SHIFT + a pad and BACK, which means
 * something else when it is held, are taken before anybody else sees them, only while this page is on the screen and its thread is
 * alive; pads alone stay the player's, and SHIFT + BACK stays the menu's.
 * Opening it takes the memory and closing it gives everything back: the text, the reader and its thread, the log.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../ui/ui.h"
#include "../../ask/page.h"
#include "../../ask/savelog.h"
#include "term.h"

#define SAID_MS 5000
#define HOLD_MS 500                              /* BACK, as INFO in menu.c: taps are up to 243 ms, holds from 630 ms on */
#define DRAW_MS 100                              /* a log that runs: at most ten pictures a second */

struct term *tt;
static int g_all;                                /* the next picture is a new one */
static struct tt_look g_look;

/* ---- the keys, on the player's key thread ---- */
#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define PUT(v, to) __atomic_store_n(&(v), to, __ATOMIC_RELEASE)
static int g_up;                                 /* the page is on the screen */
static long g_beat;                              /* and its thread was here */
static int g_held;                               /* a SHIFT is */
static unsigned g_keys;                          /* bit 0: SHIFT + PUSH; bits 1 to 8: SHIFT + a pad */
static int g_backs;                              /* so many short presses of BACK */
static long g_back_at;                           /* it went down then and nobody has answered it; whoever takes it (exchange) does */
static int back_key(unsigned op)
{
    static volatile int own; long now = xrr_now_ms(), at;
    int take = op == RRP_OP_DOWN && GET(g_up) && !GET(g_held) && now - GET(g_beat) < 1500, mine = rrp_press(&own, op, take);
    if (take) PUT(g_back_at, now ? now : 1);
    else if (mine && op != RRP_OP_HOLD && (at = __atomic_exchange_n(&g_back_at, 0, __ATOMIC_ACQ_REL)) && op == RRP_OP_UP) __atomic_fetch_add(&g_backs, 1, __ATOMIC_RELEASE);
    return mine;
}
static int term_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int own[9], side[3];
    int k = -1; (void)b;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(side, ch, op); PUT(g_held, side[1] || side[2]); return 0; }
    if (id == RRP_KEY_BACK) return back_key(op);
    if (id == RRP_KEY_KNOB && op != RRP_OP_TURN) k = 0;
    else if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4 && (ch == 1 || ch == 2)) k = 1 + (int)(ch - 1) * 4 + (int)(id - RRP_KEY_PAD1);
    if (k < 0) return 0;
    int take = op == RRP_OP_DOWN && GET(g_up) && GET(g_held) && xrr_now_ms() - GET(g_beat) < 1500;
    if (take) __atomic_fetch_or(&g_keys, 1u << k, __ATOMIC_RELEASE);
    return rrp_press(&own[k], op, take);
}

/* ---- the menu's thread from here on ---- */
void tt_note(const char *t) { snprintf(tt->said, sizeof tt->said, "%.79s", t); tt->said_ms = xrr_now_ms(); }
int tt_ask(int what, const char *path, uint32_t at)
{
    tt->asked = 2;
    if (!li_ask(what, path, at)) return 0;
    tt->asked = 0;
    tt_say(TC_RED, "%s: no answer. Three reads are blocked. Remove the stick, or switch the power off and on\n", tt->run ? tt->run->name : "");
    return -1;
}
void tt_save(void)
{
    size_t n = tt_all(NULL, 0) + 1; char *b = tt->saving ? NULL : malloc(n);
    if (b) tt_all(b, n);
    if (!b || savelog_put("terminal", b)) tt_note(b ? "not saved: another text is still being saved" : "wait: the last text is still being saved");
    else { tt->saving = 1; tt_note("saving"); }
    free(b);
}
static int saved(void)                           /* 1 = there is something new to say */
{
    char t[80]; int st;
    const char *file = savelog_put_said(&st);
    if (!tt->saving || !st) return 0;
    tt->saving = 0;
    snprintf(t, sizeof t, st > 0 ? "saved: ExtendRR_LOG/%.50s" : st == -1 ? "not saved: no stick with ExtendRR.txt" : "not saved: the stick cannot be written", file);
    tt_note(t);
    return 1;
}
static int decks(void)                           /* what each does: the player's own screen is under this page. 1 = it changed */
{
    static long last; long now = xrr_now_ms(); struct tt_look was = g_look; struct rrp_transport t; uint32_t st, id, seen; int kind;
    g_look.shift = GET(g_held);
    if (now - last >= 500 || now < last) for (int d = 0; last = now, d < DECKS_MOST; d++) {
        struct xdeck x; int rc = d > 1 ? -1 : rrp_deck_rec(d, &st, &kind, &id) || st != RRP_DECK_LOADED ? -1 : rrp_deck_transport(d, &t, &seen);
        if (d > 1 && d < decks_now() && xdeck_now(d, &x) && x.loaded) { t.playing = x.playing; t.elapsed_ms = x.elapsed_ms; t.total_ms = x.total_ms; rc = 0; }
        if (rc == RRP_TR_MOVING) continue;
        g_look.deck[d][0] = 0; g_look.soon[d] = 0;
        if (rc || t.total_ms <= 0) continue;
        int s = t.total_ms > t.elapsed_ms ? (t.total_ms - t.elapsed_ms) / 1000 : 0;
        snprintf(g_look.deck[d], sizeof g_look.deck[d], t.playing ? "%d -%d:%02d" : "%d stop", d + 1, s / 60 % 1000, s % 60);
        g_look.soon[d] = t.playing && s < 30;
    }
    return memcmp(&was, &g_look, sizeof was) != 0;
}
static void page_open(void)
{
    static int claimed, seen;
    void *m = mmap(NULL, sizeof *tt, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    g_all = 1; PUT(g_keys, 0u); PUT(g_backs, 0); PUT(g_back_at, 0L);
    memset(&g_look, 0, sizeof g_look);
    if (m == MAP_FAILED) { xrr_log("TERMINAL_REFUSED no memory"); return; }
    tt = m;
    tt->first = tt->last = 1; PUT(g_beat, xrr_now_ms());
    if (!claimed) { claimed = !xrr_onkey_install() && !xrr_onkey_claim(term_key); if (!claimed) xrr_log("TERMINAL no place to see SHIFT + PUSH: save and the pads are left out"); }
    tt_say(TC_GREEN, "ExtendRR %s", XRR_VERSION); tt_say(TC_TEXT, "  Choose a command. The terminal is read-only.\n\n");
    tt_begin();
    if (!seen) seen = tt->keys = 1;              /* the first time since the power came on */
    PUT(g_up, 1);
}
static void page_close(void)
{
    PUT(g_up, 0);
    li_leave();
    if (!tt) return;
    loglive_close(tt->log);
    munmap(tt, sizeof *tt); tt = NULL;
}
static int key_down(void)                        /* any key. 1 = it only took the picture of the keys away */
{
    int was = tt->keys;
    tt->said[0] = 0; tt->keys = 0;
    return was;
}
static void look_back(int rows)                  /* in the text; tt_draw stops at the first line */
{
    int most = (int)(tt->last - tt->first);
    tt->up = tt->up + rows < 0 ? 0 : tt->up + rows > most ? most : tt->up + rows;
}
static int page_turn(int d, int fast)
{
    if (!tt || key_down()) return !!tt;
    if (!tt->run) { int was = tt->up; tt->up = 0; return tt_turn(d, fast) || was; }
    if (tt->run->go == go_files) { tt_files_turn(fast ? TT_FAST * d : d); return 1; }
    if (tt->run->go != go_top) { if (!tt->log && !tt->run->push && tt->run->go != go_cpu) return 0; look_back(fast ? -TT_FAST * d : -d); return 1; }
    tt->turn += fast ? TT_FAST * d : d;
    tt_after(tt->run->go(TS_TURN));
    return 1;
}
static int page_push(void)
{
    if (!tt || key_down()) return !!tt;
    tt->up = 0;
    if (!tt->run) return tt_push();
    if (tt->run->go == go_files) { tt_after(tt->run->go(TS_PUSH)); return 1; }
    if (tt->run->push) tt_after(tt->run->go(TS_PUSH));
    return 1;
}
static int page_back(void)                       /* one step. 0 = out of the page */
{
    if (!tt) return 0;
    if (key_down()) return 1;
    tt->up = 0;
    if (tt->run) { if (tt->run->go != go_files || !tt_files_back()) { tt_stop(); if (tt->came) tt_files_again(); } return 1; }
    return tt_back();
}
static int page_out(void)                        /* BACK is held: all the steps to the empty line. 0 = we are there: out of the page */
{
    if (!tt) return 0;
    int there = !tt->run && !tt->n;
    if (key_down()) return 1;
    tt->up = tt->came = 0;
    if (tt->run) tt_stop(); else if (!there) { while (tt->n && tt_back()) {} }
    return !there;
}
static int page_shift_turn(int d)                /* back in the text; the longer it is turned, the faster */
{
    static long last; static int speed; long now = xrr_now_ms();
    if (!tt) return 0;
    speed = now - last < 120 ? speed + 1 : 0; last = now;
    if (key_down()) return 1;
    if (tt->run && tt->run->go == go_files) { tt_files_turn(d * (TT_ROWS - 3)); return 1; }
    if (tt->run && tt->run->go == go_top) { tt->turn += d * (TT_ROWS - 3); tt_after(tt->run->go(TS_TURN)); return 1; }
    look_back(-d * (speed > 12 ? 12 : speed > 4 ? 6 : 2));
    return 1;
}
static int page_tick(long now)
{
    static int waits, dirty; static long drawn; int deck;
    if (!tt) return 0;
    PUT(g_beat, now);
    unsigned keys = __atomic_exchange_n(&g_keys, 0, __ATOMIC_ACQ_REL);
    int files = tt->run && tt->run->go == go_files; long at = GET(g_back_at);
    if (keys) dirty = 1;
    if (keys && key_down()) keys = 0;
    if (keys & 1) { if (files) tt_note("only the text at the prompt can be saved: open a file, PUSH, cat"); else tt_save(); }
    for (int k = 0; k < 8; k++) if (keys & 2u << k) { if (files) tt_files_place(k); else { tt->came = 0; tt_start(tt_pads[k / 4][k % 4]); } break; }
    for (int n = __atomic_exchange_n(&g_backs, 0, __ATOMIC_ACQ_REL); n > 0; n--) { dirty = 1; if (!page_back()) return 2; }
    if (at && now - at >= HOLD_MS && __atomic_exchange_n(&g_back_at, 0, __ATOMIC_ACQ_REL)) { dirty = 1; if (!page_out()) return 2; }
    if (tt->asked && li_take(tt->asked == 1 ? &tt->names : &tt->a)) {
        int whose = tt->asked;
        tt->asked = 0; dirty = 1;
        if (whose == 1) tt_names(); else if (tt->run) tt_after(tt->run->go(TS_ANSWER));
    }
    if (tt->run) {                               /* a line more in the log, or none: only then a new picture */
        long last = tt->last; int at = tt->at;
        tt_after(tt->run->go(TS_TICK));
        if (!tt->run || tt->last != last || tt->at != at) dirty = 1;
    }
    if (saved()) dirty = 1;
    if (tt->said[0] && !tt->saving && now - tt->said_ms > SAID_MS) { tt->said[0] = 0; dirty = 1; }
    if (decks()) dirty = 1;
    int w = tt->asked ? (int)(li_waits(&deck) / 500) : 0;      /* the words for it change after a while */
    if (tt->run && now - tt->began > 300) w += 1000;
    if (w != waits) { waits = w; dirty = 1; }
    if (!dirty || (now - drawn < DRAW_MS && now >= drawn)) return 0;
    dirty = 0; drawn = now;
    return 1;
}
static void page_whole(uint16_t *px)
{
    if (tt) { tt_draw(px, &g_look, g_all); g_all = 0; return; }
    ui_surface s = { px, 800, 480 };
    ui_fill(&s, 0, 0, 800, 480, UI_BLACK);
    ui_text(&s, 24, 40, &UI_B, "Not enough memory for this page. BACK: back", UI_AMBER, UI_BLACK);
}
static void page_new(void) { g_all = 1; }        /* the picture is lost: all of it again */
const menu_page xrr_term_page = { "Terminal", page_open, page_close, page_turn, page_push, page_back, page_tick, NULL, NULL, page_shift_turn, NULL, page_whole, page_new };

/* The part itself is only a name in the list, so that it can be left out */
int xrr_term_there(void) { return xrr_cfg_on("terminal", 1); }
static int term_init(void) { return 0; }
const xrr_module xrr_mod_terminal = { .name = "terminal", .def_on = 1, .init = term_init, .dynamic = 1 };
