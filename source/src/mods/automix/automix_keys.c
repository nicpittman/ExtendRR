/* automix_keys.c -- ExtendRR: AUTOMIX and the player's keys. See automix_keys.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the player's key thread, which must never wait: a touch is one word for automix's thread. Every key goes on to the player
 * and to the other mods as always. Only kept: SHIFT + SYNC (automix_key), and the browse knob, PUSH and turning, while the window
 * that SHIFT + SYNC opened offers it, and BACK, alone or with SHIFT, while the window can be seen: that folds it into its line and
 * never stops what runs (BUTTON-RULES 1).
 *   SHIFT + SYNC, on either deck: off, it switches on as it goes down. On, a short one (it counts when it is let go) is the
 *   window up or down and never more; held with SHIFT for KEYS_HOLD_MS it switches off, and letting go then does nothing.
 *   SHIFT let go first: no longer a long one. What a press means is settled when it goes down.
 *   What counts as a touch: fader, crossfader, EQ, TRIM, jog, PLAY, CUE, TEMPO, loops, pads, search, SYNC, and LOAD on a deck
 *   that is heard. Not: headphones, MASTER, Beat FX, Color FX, the browser; and nothing but the mixer while RR Arcade has
 *   the keys. A slider that the slider guard holds has not moved.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../ask/menu.h"
#include "../../ask/look.h"
#include "automix.h"
#include "automix_keys.h"
#include "../../ask/busy.h"
#include "../../ask/view.h"
#include "../../ask/listen.h"
XRR_MAY_LACK(xrr_fxpage_pads);        /* ../beatx/fx_pads.h */

XRR_MAY_LACK(xrr_arcade_on);
XRR_MAY_LACK(xrr_cdjview_quick_open);
XRR_MAY_LACK(xrr_cdjview_quick_back);                /* that line is open, or this BACK closed it */
XRR_MAY_LACK(xrr_listen_waits);         /* ask/listen.h */

#define NOISE     0.015f                         /* a knob wavers by itself */
#define SLIDER    0.012f                         /* glide_core.h GL_MOVE */
#define PULSES    12                             /* of the jog within 300 ms: a turn, not a knock against the table */
#define PUSH_MS   700                            /* longer is a long one */
#define KEEP_MS   1500                           /* after a push the knob stays the window's for so long */
#define AFTER_ON  500                            /* a second press so soon after the one that switched on is the same one */
#define HELD_MS   30000                          /* nobody holds a pad for longer: its release was lost */
#define GET(v)    __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define PUT(v, x) __atomic_store_n(&(v), (x), __ATOMIC_RELEASE)
enum { K_FADER, K_HI, K_MID, K_LOW, K_TRIM, K_TEMPO, K_N };
static volatile unsigned g_touch;                /* 0 = none, else what << 8 | deck | 1 << 16. The first one counts */
static volatile int g_row_at, g_row_set = -1;    /* keys_rows */
static volatile int g_turns, g_turns_push;       /* all turns so far, and how many there were at the last PUSH: a turn right after it does not move it to another row */
static volatile int g_ask, g_push, g_up, g_offer, g_rows, g_turn, g_st, g_cur, g_sync;
static volatile long g_sync_at, g_flip_at, g_used_at;            /* SHIFT + SYNC is held since; a short one was; the knob under the window */
static volatile int g_sync_no;                   /* SHIFT was let go meanwhile */
static volatile unsigned g_held;                 /* CUE and the pads that are held: eight bits for each deck */
static volatile long g_down, g_held_at;          /* PUSH is held since; the last one of g_held was pressed */
static float g_at[2][K_N], g_cross = -9;         /* key thread, but for the first value */
static volatile int g_seen[2][K_N];              /* 0 never, 1 read from the mixer, 2 moved, 3 being read */

static void touch(int what, int deck)
{
    unsigned none = 0; int st = GET(g_st);
    if (st < MXS_SETUP || st > MXS_YOURS) return;
    __atomic_compare_exchange_n(&g_touch, &none, 1u << 16 | (unsigned)what << 8 | (unsigned)(deck & 1), 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}
static int moved(float *at, float v, float by)   /* further than it wavers */
{
    if (!(v >= -1.0f && v <= 1.0f) || (v - *at <= by && *at - v <= by)) return 0;
    int first = *at < -5;
    *at = v;
    return !first;
}
static int first(int d, int k, int *was, int now) { return __atomic_compare_exchange_n(&g_seen[d][k], was, now, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); }
static void knob(int d, int k, float v, int what, float by)
{
    int s = 0;
    if (first(d, k, &s, 2)) g_at[d][k] = -9;
    else if (s == 3) return;                     /* its first value is being written right now */
    if (moved(&g_at[d][k], v, by)) touch(what, d);
}
void keys_stand(int d, float fader, float hi, float mid, float low)
{
    const float v[4] = { fader, hi, mid, low };
    for (int k = K_FADER; k <= K_LOW; k++) { int s = 0; if (first(d, k, &s, 3)) { g_at[d][k] = v[k]; PUT(g_seen[d][k], 1); } }
}
static int turned(int d, const uint8_t *key)
{
    static int32_t last[2]; static int sum[2]; static long at[2]; long now = xrr_now_ms(); int32_t n;
    memcpy(&n, key + 20, 4);
    if (now - at[d] > 300) { at[d] = now; sum[d] = 0; last[d] = n; return 0; }
    sum[d] += abs(n - last[d]); last[d] = n;
    if (sum[d] < PULSES) return 0;
    sum[d] = 0;
    return 1;
}
static int deck_key(unsigned id)                 /* MXT_, 0 = it does not touch the mix */
{
    switch (id) {
    case RRP_KEY_PLAY: return MXT_PLAY;
    case RRP_KEY_CUE: case RRP_KEY_CALLNEXT: case RRP_KEY_CALLPREV: return MXT_CUE;
    case RRP_KEY_JOGTOUCH: return MXT_JOG;
    case RRP_KEY_SYNC: case RRP_KEY_MASTER: return MXT_SYNC;
    case RRP_KEY_TEMPORANGE: return MXT_TEMPO;
    case RRP_KEY_CUEMEMORY: case RRP_KEY_CUEDELETE: return MXT_DECK;
    case RRP_KEY_TRACKFWD: case RRP_KEY_TRACKREV: case RRP_KEY_SEARCHFWD: case RRP_KEY_SEARCHREV: return MXT_SEARCH;
    }
    return (id >= RRP_KEY_LOOPIN && id <= RRP_KEY_RELOOP) || (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) ? MXT_DECK : 0;
}
static int busy(void) { return xrr_page_open() || xrr_box_up() || (xrr_arcade_on && xrr_arcade_on()) || (xrr_cdjview_lent && xrr_cdjview_lent()); }        /* another box or the menu has BACK and PUSH */
static volatile int g_shift[3];                  /* key thread */
static volatile long g_kept;                     /* the window took a turn or a push then: the next one so soon after is meant for it too, also when the choice has just gone (MIX NOW pushed twice) */
int xrr_automix_knob(int turn)
{
    long at = GET(g_kept); int just = at && GET(g_up) && xrr_now_ms() - at < KEEP_MS;
    return !(g_shift[1] || g_shift[2]) && ((turn ? GET(g_rows) : GET(g_offer)) || just) && !busy() && !(xrr_cdjview_quick_open && xrr_cdjview_quick_open());
}
static void kept(void) { long now = xrr_now_ms(); PUT(g_kept, now ? now : 1); }
static void (*g_fold)(void);                     /* keys_folds */
static volatile long g_folded = -1000;
static int folds(void) { return GET(g_up) && !busy() && !(xrr_cdjview_quick_back && xrr_cdjview_quick_back()); }
int xrr_automix_back(void) { return xrr_now_ms() - GET(g_folded) < 50 || folds(); }
void keys_folds(void (*fold)(void)) { g_fold = fold; }

static void sync_press(int d, unsigned op)       /* one that is ours */
{
    static long on_at; static int whose; long now = xrr_now_ms(), at; int st = GET(g_st);
    if (op == RRP_OP_DOWN) {
        if (st == MXS_OFF || st == MXS_LEAVE) { on_at = now; PUT(g_ask, KEYS_ON); return; }
        if (GET(g_sync_at) && d != whose && !GET(g_sync_no)) return;                 /* the other deck's as well: the first one counts */
        whose = d; PUT(g_sync_no, 0); PUT(g_sync_at, now ? now : 1);
        return;
    }
    if (d != whose || (op != RRP_OP_UP && op != RRP_OP_CANCEL)) return;
    at = __atomic_exchange_n(&g_sync_at, 0, __ATOMIC_ACQ_REL);
    if (!at || op == RRP_OP_CANCEL) return;      /* it was long, and has switched off */
    if (now - at >= KEYS_HOLD_MS) { if (!GET(g_sync_no)) PUT(g_ask, KEYS_OFF); }          /* long, and our thread was late */
    else if (at - on_at >= AFTER_ON) PUT(g_flip_at, at);
}
static int automix_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int own_sync[2], own_push, own_back; int down = op == RRP_OP_DOWN, sh = g_shift[1] || g_shift[2], d = (int)ch - 1, what;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(g_shift, ch, op); if (!g_shift[1] && !g_shift[2]) PUT(g_sync_no, 1); return 0; }
    if (id == RRP_KEY_BACK) {
        int take = down && g_fold && folds();
        if (take) { PUT(g_folded, xrr_now_ms()); PUT(g_up, 0); g_fold(); xrr_log("AUTOMIX_KEY BACK: the window is its line, it goes on"); }
        return rrp_press(&own_back, op, take);
    }
    if (id == RRP_KEY_KNOB && GET(g_up) && !sh) PUT(g_used_at, xrr_now_ms());
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN) {
        int32_t by; if (!xrr_automix_knob(1)) return 0;
        kept(); memcpy(&by, key + 12, 4); by = by > 0 ? 1 : by < 0 ? -1 : 0;
        PUT(g_turns, GET(g_turns) + by); __atomic_fetch_add(&g_turn, by, __ATOMIC_ACQ_REL);
        return 1;
    }
    if (id == RRP_KEY_KNOB) {
        int take = down && xrr_automix_knob(0), mine;
        if (take) { long now = xrr_now_ms(); PUT(g_down, now ? now : 1); }
        mine = rrp_press(&own_push, op, take);
        if (mine) kept();
        if (mine && op == RRP_OP_UP && __atomic_exchange_n(&g_down, 0, __ATOMIC_ACQ_REL)) {
            int set = GET(g_row_set);
            if (set >= 0 && GET(g_row_at) + GET(g_turn) >= set) { xrr_menu_open_at(PG_RADIO, -1); xrr_log("AUTOMIX_KEY SETTINGS: the menu, Auto"); }      /* here, on the key thread: only it may open the menu */
            else { PUT(g_turns_push, GET(g_turns)); PUT(g_push, 1); }
        }
        if (mine && op == RRP_OP_CANCEL) PUT(g_down, 0);
        return mine;
    }
    if (op == RRP_OP_ANALOG) {
        float v; memcpy(&v, key + 16, 4);
        if (id == RRP_KEY_CROSSFADER) { if (moved(&g_cross, v, NOISE)) touch(MXT_CROSS, GET(g_cur)); return 0; }
        if (d < 0 || d > 1) return 0;
        if (id == RRP_KEY_CHFADER) knob(d, K_FADER, v, MXT_FADER, NOISE);
        else if (id == RRP_KEY_TRIM) knob(d, K_TRIM, v, MXT_TRIM, NOISE);
        else if (id >= RRP_KEY_EQHI && id <= RRP_KEY_EQLOW) knob(d, K_HI + (int)(id - RRP_KEY_EQHI), v, MXT_EQ, NOISE);
        return 0;
    }
    if (d < 0 || d > 1) return 0;
    if (id == RRP_KEY_SYNC && rrp_press(&own_sync[d], op, down && sh && GET(g_sync))) { sync_press(d, op); return 1; }
    if (xrr_arcade_on && xrr_arcade_on()) return 0;                  /* a game has the deck keys */
    if ((down || op == RRP_OP_HOLD) && id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4 && xrr_fxpage_pads && xrr_fxpage_pads(d)) return 0;      /* it plays an effect, not the deck */
    if (id == RRP_KEY_CUE || (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4)) {
        unsigned bit = 1u << (d * 8 + (id == RRP_KEY_CUE ? 4 : (int)(id - RRP_KEY_PAD1)));
        if (down || op == RRP_OP_HOLD) { PUT(g_held_at, xrr_now_ms()); __atomic_fetch_or(&g_held, bit, __ATOMIC_ACQ_REL); } else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) __atomic_fetch_and(&g_held, ~bit, __ATOMIC_ACQ_REL);
    }
    if (id == RRP_KEY_LOAD && down && (GET(g_st) >= MXS_START || GET(g_st) == MXS_SETUP || d == GET(g_cur))) touch(MXT_LOAD, d);        /* on the free deck: that is the next song then */
    if (id == RRP_KEY_JOG && op == RRP_OP_TURN && turned(d, key)) touch(MXT_JOG, d);
    static int waits[2]; const int l = xrr_listen_waits ? xrr_listen_waits(&waits[d], id, ch, op, sh) : 0;
    if ((l ? l == 2 : down) && (what = deck_key(id))) touch(what, d);
    return 0;
}
static int slider_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)      /* after the slider guard */
{
    float v;
    if (id != RRP_KEY_TEMPO || op != RRP_OP_ANALOG || ch < 1 || ch > 2) return 0;
    memcpy(&v, key + 16, 4);
    knob((int)ch - 1, K_TEMPO, v, MXT_TEMPO, SLIDER);
    return 0;
}

/* ---- automix's thread ---- */
int  keys_start(void) { return xrr_onkey_install() || xrr_onkey_claim(automix_key) ? -1 : (xrr_onkey_subscribe(slider_key), 0); }
int  keys_holds(void) { long at = GET(g_sync_at); return at && !GET(g_sync_no) ? (int)(xrr_now_ms() - at) + 1 : 0; }
int  keys_ask(void)
{
    long at = GET(g_sync_at);
    if (keys_holds() > KEYS_HOLD_MS && __atomic_compare_exchange_n(&g_sync_at, &at, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return KEYS_OFF;
    return __atomic_exchange_n(&g_ask, KEYS_NONE, __ATOMIC_ACQ_REL);
}
int  keys_flip(long *at) { return (*at = __atomic_exchange_n(&g_flip_at, 0, __ATOMIC_ACQ_REL)) != 0; }
long keys_used(void) { return GET(g_used_at); }
void keys_clear(void) { PUT(g_touch, 0); PUT(g_push, 0); PUT(g_flip_at, 0); }
void keys_sync(int ours) { PUT(g_sync, ours); }
void keys_state(int st, int cur) { PUT(g_cur, cur); PUT(g_st, st); }
void keys_window(int up, int push, int turn) { PUT(g_up, up); PUT(g_offer, push); PUT(g_rows, turn); }
void keys_rows(int row, int settings) { PUT(g_row_at, row); PUT(g_row_set, settings); }
int  keys_turned(int *push)
{
    static int seen; int by = __atomic_exchange_n(&g_turn, 0, __ATOMIC_ACQ_REL);
    *push = GET(g_turns_push) - seen; seen += by;
    return by;
}
void keys_take(struct mx_look *l)
{
    unsigned t = __atomic_exchange_n(&g_touch, 0, __ATOMIC_ACQ_REL), h = GET(g_held); long at = GET(g_down);
    if (h && xrr_now_ms() - GET(g_held_at) > HELD_MS) h = 0;
    l->down = (uint8_t)((h & 0xff ? 1 : 0) | (h >> 8 ? 2 : 0));
    l->touch = (uint8_t)(t >> 8); l->touched = (uint8_t)(t & 1);
    l->push = (uint8_t)__atomic_exchange_n(&g_push, 0, __ATOMIC_ACQ_REL);
    l->hold = 0;
    if (at && xrr_now_ms() - at >= PUSH_MS && __atomic_compare_exchange_n(&g_down, &at, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) l->hold = 1;      /* the player sends no HOLD for a press that is kept */
}
