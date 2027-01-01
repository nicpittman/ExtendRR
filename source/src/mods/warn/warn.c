/* warn.c -- ExtendRR: every warning, on every screen (warn.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Our screens cover the player's own, and with it its errors, its notes and its questions. This module reads the words the player's own
 * drawing code reads (platform/stockui.c), where they arise and not from what is drawn, ten times a second, and says them in one strip
 * that lies over whatever screen of ours is up (platform/display.c rrp_fb1_sign). It only stands for messages that tell something: for
 * a question, a box that waits, a page of the player or an unknown number xrr_warn_tells() says no, and the view or the menu goes away, so
 * the player's own picture is seen and its keys work. The same happens when this thread does not run: nothing is ever lost with it.
 *
 *   warnings   = on (as ExtendRR.txt comes) / off      off, or no such line: every message brings the player's own picture to the front
 *   warn_next, warn_room, warn_red, warn_stick, warn_busy, warn_fader = off (default) / on      our own six (warn_watch.c)
 *   warn_grid  = off (default) / on      a beat grid that is off (phrases/gridcheck.c); with debug = on it also starts phrases/gridlog.c
 *
 * Nothing is patched. On a thread of its own, 10 looks a second, a picture only when what it says changes.
 */
#include "../../core/xrr.h"
#include "../../platform/display.h"
#include "../../platform/stocktext.h"
#include "../../platform/stockui.h"
#include "warn_int.h"
#include "../cdjview/cdjfeed.h"
#include "../cdjview/cdjview.h"
#include "../../ask/busy.h"
#include "../../ask/menu.h"
#include "../phrases/gridcheck.h"
_Static_assert((int)STX_LINE == (int)WT_LINE && (int)STX_BOX == (int)WT_BOX && (int)STX_DECK == (int)WT_DECK, "one numbering");

#define TICK_MS  100
#define ALIVE_MS 2000                    /* no look for so long: this thread hangs, nobody may rely on it */
#define CDJ_Y    456                     /* CDJ View: over its last line, below the waveforms */
#define EMERGENCY 122
#define EMERGENCY_BOX 312

XRR_MAY_LACK(cdjv_feed_text);
struct cdjv_guest;
XRR_MAY_LACK(xrr_cdjview_shows);
XRR_MAY_LACK(xrr_demo_shows);
XRR_MAY_LACK(xrr_page_open);
XRR_MAY_LACK(xrr_menu_list_open);                 /* our song list */
XRR_MAY_LACK(xrr_gridcheck_tick);             /* phrases/gridcheck.c */
XRR_MAY_LACK(xrr_box_up);
XRR_MAY_LACK(xrr_note);
XRR_MAY_LACK(xrr_note_mine);

static struct wq g_q;                    /* under g_mx */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static int g_ready;                      /* the thread runs */
static int g_on, g_note_up, g_any, g_unread;
static long g_beat, g_next_until;
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
static unsigned g_said;                  /* for the log */

static int awake(void) { return __atomic_load_n(&g_ready, __ATOMIC_ACQUIRE) && GET(g_on) && xrr_now_ms() - GET(g_beat) < ALIVE_MS; }
int xrr_warn_tells(int what, int msg)
{
    if (what == WT_DECK) return awake();
    const struct warn_text *t = msg > 0 ? warn_text(what ? WT_BOX : WT_LINE, msg) : NULL;
    return t && t->ours && awake();
}
int xrr_warn_say(const struct xrr_warn *w)
{
    if (!w || !awake()) return 0;
    pthread_mutex_lock(&g_mx);
    int r = wq_say(&g_q, xrr_now_ms(), w);
    pthread_mutex_unlock(&g_mx);
    return r;
}
void xrr_warn_done(const char *id)
{
    pthread_mutex_lock(&g_mx);
    wq_done(&g_q, xrr_now_ms(), id);
    pthread_mutex_unlock(&g_mx);
}
void xrr_warn_next(int ms) { SET(g_next_until, ms > 0 ? xrr_now_ms() + ms : 0); }
int  xrr_warn_notes(void) { return GET(g_note_up) && awake(); }
int  xrr_warn_unread(void) { return GET(g_unread) && awake(); }

/* ------------------------------ the player's messages ------------------------------ */
static int listed(int room) { return room == RRP_SIGN_VIEW && xrr_menu_list_open && xrr_menu_list_open(); }
/* CDJ View has a line of its own at each deck for what the player says there, and so has the foot of our song list:
 * what is only good to know is not said twice. Not while the menu or a box lies over it */
static int decks_say_it(int room)
{
    if (listed(room)) return 1;
    return room == RRP_SIGN_BASE && xrr_cdjview_shows && xrr_cdjview_shows(NULL) && !(xrr_page_open && xrr_page_open()) && !(xrr_box_up && xrr_box_up());
}
static void listen(long now, int room, int text[2])                 /* under g_mx */
{
    static int was[4], said[2], raw[2]; static long since[2];
    int is[4] = { rrp_stock_line(), rrp_stock_box(), rrp_stock_deck_message(0), rrp_stock_deck_message(1) };
    for (int d = 0; d < 2; d++) {                                      /* END or NOT LOADED may stand for an hour: who saw it there is not told again under each menu */
        text[d] = is[2 + d];
        if (raw[d] != text[d]) { raw[d] = text[d]; since[d] = now; said[d] = 0; }
        else if ((room == RRP_SIGN_NOWHERE || decks_say_it(room)) && now - since[d] >= WQ_SEEN) said[d] = 1;
    }
    if (is[1] == EMERGENCY_BOX && (is[2] == EMERGENCY || is[3] == EMERGENCY)) is[1] = 0;       /* the same thing twice: the deck's says which */
    for (int i = 0; i < 4; i++) {
        int what = i == 0 ? WT_LINE : i == 1 ? WT_BOX : WT_DECK, deck = i < 2 ? 0 : i - 1;
        const struct warn_text *t = is[i] > 0 ? warn_text(what, is[i]) : NULL;
        if (!t || !t->ours || (what == WT_DECK && t->grade == XRR_WARN_INFO && (said[deck - 1] || decks_say_it(room)))) is[i] = 0;
        if (is[i] == was[i]) continue;
        if (was[i]) wq_player_gone(&g_q, now, what, was[i], deck);
        was[i] = is[i];
        if (!is[i]) continue;
        const char *words = rrp_stock_words(what, is[i]); if (!words) words = t->words ? t->words : cdjv_feed_text ? cdjv_feed_text(is[i]) : NULL;
        char number[24]; if (!words) { snprintf(number, sizeof number, "MESSAGE %d", is[i]); words = number; }
        if (!wq_player(&g_q, now, t, words, deck)) was[i] = 0;                      /* no place: again with the next look */
        else if (++g_said <= 200) xrr_log("WARN the player says %d%s%s: %s", is[i], deck ? " on deck " : "", deck == 1 ? "1" : deck ? "2" : "", words);
    }
}

/* --------------------------------- the picture --------------------------------- */
static uint16_t g_px[2][WARN_W * WARN_HIGH];                          /* one shows, the other is drawn into */
static uint16_t g_note[WARN_NOTE_W * WARN_NOTE_H];
static struct wq_item g_note_it; static int g_note_i, g_note_n;       /* what the menu's thread draws, under g_mx */
static void note_draw(void)
{
    pthread_mutex_lock(&g_mx);
    warn_draw(g_note, WARN_NOTE_W, WARN_NOTE_H, &g_note_it, g_note_i, g_note_n);
    pthread_mutex_unlock(&g_mx);
}
static const rrp_view NOTE = { WARN_NOTE_W, WARN_NOTE_H, 132, 142, 255, g_note, note_draw, "warning line", 1 };
static int plain_screen(void)            /* the player's own PLAY screen, and nothing on it that the line would lie over */
{
    return xrr_note && !(xrr_page_open && xrr_page_open()) && rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1);
}
static void show(const struct wq_item *it, int i, int n, int room, long film)    /* it is a copy */
{
    static int up, at, which, h_was, i_was, n_was, noted, note_i, note_n; static unsigned gen, note_gen;
    int cdj = room == RRP_SIGN_BASE && ((xrr_cdjview_shows && xrr_cdjview_shows(NULL)) || (xrr_demo_shows && xrr_demo_shows())), h = cdj ? WARN_LOW : WARN_HIGH;      /* the demo has CDJ View in it, and a line of its own below */
    if (film && it && room == RRP_SIGN_NOWHERE) rrp_fb1_curtain_warned(it->words);
    if (!it || room == RRP_SIGN_NOWHERE) { if (up) rrp_fb1_sign(NULL); up = 0; }
    else if (!up || gen != it->gen || h != h_was || at != cdj || i != i_was || n != n_was) {
        which = !which;
        warn_draw(g_px[which], WARN_W, h, it, i, n);
        rrp_fb1_sign(&(rrp_sign){ h, cdj ? CDJ_Y : 0, 0, g_px[which], it->words, it->grade == XRR_WARN_INFO });
        up = 1; gen = it->gen; h_was = h; at = cdj; i_was = i; n_was = n;
    }
    int note = it && !it->player && room == RRP_SIGN_NOWHERE;
    if (note) {
        int changed = !noted || note_gen != it->gen || note_i != i || note_n != n;
        pthread_mutex_lock(&g_mx); g_note_it = *it; g_note_i = i; g_note_n = n; pthread_mutex_unlock(&g_mx);
        note_gen = it->gen; note_i = i; note_n = n; SET(g_note_up, 1);     /* before the call: who has the line now lets go of it */
        xrr_note(&NOTE, changed);
    } else if (noted) { SET(g_note_up, 0); if (!xrr_note_mine || xrr_note_mine(&NOTE)) xrr_note(NULL, 0); }
    noted = note;
}

/* ---------------------------------- the thread ---------------------------------- */
static void look(void)
{
    static struct ww w; static long asked; static unsigned on;
    int text[2] = { 0, 0 }, i = 0, n = 0, room = rrp_fb1_sign_room();
    long now = xrr_now_ms(), film = rrp_fb1_curtain_since();             /* after the room: display.h */
    struct ww_in in; struct wq_item it; const struct wq_item *p;
    if (!asked || now - asked >= 500) { asked = now; on = 0; for (int k = 0; k < WW_N; k++) on |= (unsigned)xrr_cfg_on(WW_KEY[k], 0) << k; }
    pthread_mutex_lock(&g_mx);
    listen(now, room, text);
    pthread_mutex_unlock(&g_mx);
    SET(g_beat, now);                                                      /* from here on it can be relied on */
    ww_read(&in, now, text, on);
    if (now - GET(g_next_until) < 0) in.helped = 1;
    ww_look(&w, &in, on, xrr_warn_say, xrr_warn_done);
    if (xrr_gridcheck_tick && !listed(room)) xrr_gridcheck_tick(now);         /* the grid can wait until the list is closed */
    pthread_mutex_lock(&g_mx); int mine = wq_ours(&g_q); pthread_mutex_unlock(&g_mx);
    int who = film ? WQ_NEW : listed(room) ? WQ_LIST : room != RRP_SIGN_NOWHERE ? WQ_ALL : mine && plain_screen() ? WQ_OURS : WQ_NONE;       /* only this thread takes one away */
    int stay = room == RRP_SIGN_BASE && !(xrr_cdjview_shows && xrr_cdjview_shows(NULL));
    pthread_mutex_lock(&g_mx);
    g_q.stay = stay; g_q.film = film;
    p = wq_pick(&g_q, now, who, &i, &n);
    if (p) it = *p;
    const int unread = wq_unread(&g_q);
    pthread_mutex_unlock(&g_mx);
    SET(g_unread, unread);
    SET(g_any, p != NULL || mine);
    show(p ? &it : NULL, i, n, room, film);
}
static void *thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("warn", "xrr-warn");
    int was = 0;
    for (;;) {
        if (GET(g_on)) { look(); was = 1; }
        else if (was) {
            was = 0;
            pthread_mutex_lock(&g_mx); wq_init(&g_q); pthread_mutex_unlock(&g_mx);
            SET(g_unread, 0); show(NULL, 0, 0, RRP_SIGN_NOWHERE, 0);
        }
        usleep(TICK_MS * 1000);
    }
    return NULL;
}
static void warn_live(int on)
{
    if (on == GET(g_on)) return;
    SET(g_on, on);
    xrr_log("WARN %s", on ? "on" : "off: each message brings the player's own picture to the front");
}
static int warn_init(void)
{
    if (rrp_stock_message() < 0) { xrr_log("WARN_REFUSED the player's messages cannot be read: not the known code"); return -1; }
    wq_init(&g_q);
    pthread_t th; pthread_attr_t a;
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 64 * 1024);
    int rc = pthread_create(&th, &a, thread, NULL);
    pthread_attr_destroy(&a);
    if (rc) { xrr_log("WARN_REFUSED no thread (%d)", rc); return -1; }
    warn_live(xrr_cfg_on("warnings", 0));
    __atomic_store_n(&g_ready, 1, __ATOMIC_RELEASE);
    return 0;
}
const xrr_module xrr_mod_warnings = { "warnings", 0, warn_init, NULL, 1, warn_live };
