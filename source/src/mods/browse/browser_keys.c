/* browser_keys.c -- ExtendRR: the player's keys that mean the same in our song list as in its own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   knob held        letters: turn goes from one to the next, as in the player's list
 *   BACK held        the top of the list
 *   BROWSE held      SEARCH: from the decks in the whole stick, while the list opens; with the list open already in that list
 *   MENU             the LIST MENU (the player's sort menu)
 *   MENU held        the menu of ExtendRR; BACK there leads back to the list
 *   TRACK MARK       GALAXY and back; held: the filters on top of the list, or other groups on the map. Without GALAXY: the filters, only where there are some
 *   on the map       knob held: nearer, and nearer again; pressed and turned: up and down. The jogs stay with their decks
 *                    galaxy = on: a tap of BROWSE, TAG LIST, INFO and MENU arranges the songs (brw_sky_tab); the one that is chosen already, held
 *                    or with SHIFT they do what they always do
 *   USB 1, USB 2     that stick
 *
 * Only while our list is on the screen (menu.c xrr_brw_keys), never with SHIFT, and the key thread does no more than note the time.
 * A press of the knob or BACK has to wait until it is clear what it is: as a tap it does what it always did, when it is let go. The menu
 * thread finds out that one is held. Both take the press with one exchange, so it is never both.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "browser_in.h"
#include "taglist.h"
#include "../../ask/menu.h"

#define KEY_USB1 (RRP_KEY_SRC_FIRST + 2)
#define KEY_USB2 (RRP_KEY_SRC_FIRST + 3)
#define HOLD_MS 450
#define AGAIN_MS 700                             /* on the map, held on: nearer once more */
#define FIND_MS 700                              /* BROWSE: it opened the list a moment ago */

XRR_MAY_LACK(xrr_onkey_claim);     /* not in every host test */
/* menu.c. xrr_brw_keys: our list has the keys and its thread is alive; xrr_brw_key: a tap of the knob (0) or BACK (1) for it, key thread only */
XRR_MAY_LACK(xrr_brw_keys);
XRR_MAY_LACK(xrr_brw_key);

static volatile int g_shift[3];
static volatile long g_down[3];                  /* knob, BACK, BROWSE went down at; 0 = not down, or its hold was taken */
static volatile unsigned g_want;                 /* BK_* */
static volatile int g_mine[3];                   /* the key thread's: this press is ours. The menu thread looks at BROWSE's */
static int g_cap[3];                             /* the same of the others */
static volatile long g_menu;                     /* MENU went down at; 0 = not down, or its hold was taken */

static volatile int g_beat_on, g_beats, g_beat_cap[2];           /* BEAT < and >: brw_keys_beat, brw_keys_beats; this press is ours */

static volatile int g_sky, g_turned;             /* the map is open, 2: and BROWSE arranges its songs, 4: TAG LIST does; the knob was turned while it was down */
void brw_keys_sky(int on) { __atomic_store_n(&g_sky, on, __ATOMIC_RELEASE); }
static int sky(void) { return __atomic_load_n(&g_sky, __ATOMIC_ACQUIRE) && xrr_brw_keys && xrr_brw_keys(); }
int xrr_brw_knob_down(void) { return g_mine[0] && sky(); }        /* key thread: a turn now is up and down */

static void want(unsigned bit) { __atomic_fetch_or(&g_want, bit, __ATOMIC_ACQ_REL); }
static volatile int g_mark_on; static int g_mark_cap; static volatile long g_mark_down;      /* the same for TRACK MARK; went down at, 0 = not down, or its hold was taken, or it counts at once */
void brw_keys_mark(int on) { __atomic_store_n(&g_mark_on, on, __ATOMIC_RELEASE); }
void brw_keys_beat(int on) { __atomic_store_n(&g_beat_on, on, __ATOMIC_RELEASE); }
int  brw_keys_beats(void) { return __atomic_exchange_n(&g_beats, 0, __ATOMIC_ACQ_REL); }
static int beat(int next, unsigned op)
{
    const int take = op == RRP_OP_DOWN && __atomic_load_n(&g_beat_on, __ATOMIC_ACQUIRE) && xrr_brw_keys && xrr_brw_keys() && !g_shift[1] && !g_shift[2];
    if (take) __atomic_fetch_add(&g_beats, next ? 1 : -1, __ATOMIC_ACQ_REL);
    return rrp_press(&g_beat_cap[next], op, take);
}

static int keys(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    (void)b;
    brw_tag_watch(id, op);
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(g_shift, ch, op); return 0; }
    if (id == RRP_KEY_BEATL || id == RRP_KEY_BEATR) return beat(id == RRP_KEY_BEATR, op);
    if (id == RRP_KEY_TRACKMARK) {
        const int take = op == RRP_OP_DOWN && __atomic_load_n(&g_mark_on, __ATOMIC_ACQUIRE) && xrr_brw_keys && xrr_brw_keys() && !g_shift[1] && !g_shift[2];
        if (take && g_mark_on == 2) { const long at = xrr_now_ms(); g_mark_down = at ? at : 1; }
        else if (take) want(BK_MARK);
        else if ((op == RRP_OP_UP || op == RRP_OP_CANCEL) && __atomic_exchange_n(&g_mark_down, 0, __ATOMIC_ACQ_REL) && op == RRP_OP_UP) want(BK_MARK);
        return rrp_press(&g_mark_cap, op, take);
    }
    if (id == RRP_KEY_TAGLIST) {                 /* also where the rule for the screen buttons does not hold: the field below it says so */
        static int cap; const int take = op == RRP_OP_DOWN && __atomic_load_n(&g_sky, __ATOMIC_ACQUIRE) & 4 && sky() && !g_shift[1] && !g_shift[2];
        if (take) want(BK_TAB2);
        return rrp_press(&cap, op, take);
    }
    const int k = id == RRP_KEY_KNOB ? 0 : id == RRP_KEY_BACK ? 1 : id == RRP_KEY_BROWSE ? 2 : -1;
    const int m = id == RRP_KEY_MENU ? 0 : id == KEY_USB1 ? 1 : id == KEY_USB2 ? 2 : -1;
    if (k < 0 && m < 0) return 0;
    const long now = xrr_now_ms();
    if (op == RRP_OP_DOWN) {
        const int ours = xrr_brw_keys && xrr_brw_keys() && !g_shift[1] && !g_shift[2];
        if (k == 2 && !ours) { g_mine[2] = 0; g_down[2] = g_shift[1] || g_shift[2] ? 0 : now ? now : 1; return 0; }       /* it opens the list */
        if (m == 0) g_menu = ours ? now ? now : 1 : 0;
        if (m >= 0) { g_cap[m] = ours; if (ours && m) want(m == 1 ? BK_USB1 : BK_USB2); return ours; }
        g_mine[k] = ours; if (!k) g_turned = 0;
        g_down[k] = ours ? now ? now : 1 : 0;
        return ours;
    }
    if (m >= 0) {
        const int was = g_cap[m];
        if (op != RRP_OP_UP && op != RRP_OP_CANCEL) return was;
        g_cap[m] = 0;
        if (!m && __atomic_exchange_n(&g_menu, 0, __ATOMIC_ACQ_REL) && was) want(BK_MENU);
        return was;
    }
    if (!k && op == RRP_OP_TURN && xrr_brw_knob_down()) { g_turned = 1; g_down[0] = 0; }      /* then it is no PUSH */
    if (op != RRP_OP_UP && op != RRP_OP_CANCEL) return op != RRP_OP_TURN && g_mine[k];
    const long down = __atomic_exchange_n(&g_down[k], 0, __ATOMIC_ACQ_REL);
    const int was = g_mine[k];
    g_mine[k] = 0;
    if (was && down && k == 2 && __atomic_load_n(&g_sky, __ATOMIC_ACQUIRE) & 2 && sky()) want(BK_TAB);
    else if (was && down && xrr_brw_key) xrr_brw_key(k);
    return was;
}

void brw_keys_init(void)
{
    if (!xrr_onkey_claim || xrr_onkey_claim(keys)) xrr_log("BRW_KEYS no place left to see the keys: the holds, MENU and USB 1 / 2 stay as they were");
}
void brw_keys_fresh(void) { __atomic_store_n(&g_want, 0, __ATOMIC_RELEASE); brw_keys_beats(); }
unsigned brw_keys_take(long now)
{
    const struct { long ms; unsigned bit; } HELD[3] = { { HOLD_MS, BK_JUMP }, { HOLD_MS, BK_TOP }, { g_mine[2] ? HOLD_MS : FIND_MS, g_mine[2] ? BK_HERE : BK_FIND } };
    unsigned w = __atomic_exchange_n(&g_want, 0, __ATOMIC_ACQ_REL);
    const long m = g_menu, t = g_mark_down;
    if (t && now - t >= HOLD_MS && __atomic_exchange_n(&g_mark_down, 0, __ATOMIC_ACQ_REL)) w |= BK_MARKED;
    if (m && now - m >= HOLD_MS && __atomic_exchange_n(&g_menu, 0, __ATOMIC_ACQ_REL)) w |= BK_MAIN;
    for (int k = 0; k < 3; k++) {
        const long d = g_down[k];
        if (d && now - d >= HELD[k].ms && __atomic_exchange_n(&g_down[k], 0, __ATOMIC_ACQ_REL)) w |= HELD[k].bit;
    }
    static long again;                           /* the map: the knob is held on */
    if (!g_sky || !g_mine[0] || g_turned) again = 0; else if (w & BK_JUMP) again = now + AGAIN_MS; else if (again && now >= again) { w |= BK_JUMP | BK_AGAIN; again = now + AGAIN_MS; }
    return w;
}
