/* stemctl.c -- ExtendRR: the stems controls (build d30 step 6; see stemctl.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Threads:
 *   key thread  (KeyManager::onKey, before stock): BEAT LOOP, pads, exits.
 *   control thread: the page and the long press for songs without stems.
 *   LED thread  (ui::Player::checkLedStat, after stock): finds the two players and their innards
 *               (identity-checked), draws the pads and the pad-mode LEDs. Never logs.
 *   poll thread: one-off log lines.
 *
 * LedStat (uif::LedStat::setLedState 0x2695b4, CODE): +0 time, +4 u16 records used, +8 records
 * (44 bytes), +12 u16 ID rows, +14 u16 channels per ID, +16 u16 index table; the record of
 * (id, ch) = index[stride * id + (ch ? ch - 1 : 0)] (0 = none yet: stock appends one). Record:
 * +0 id, +4 channel, +8 / +12 sync, +16 state (0 off, 1 on, 2 blink), +20 brightness, +24 forced,
 * +28 blink period, +32 blink phase (the LedStat time), +36, +40..42 RGB. Room: 100 records
 * (LEDSTAT_MAX_RECS; UiObjectManager::init makes 59 rows x 2 channels and 4,400 bytes of
 * records). Stock writes the pads as colour records with RGB ff ff ff and brightness 0, the
 * pad-mode LEDs with RGB 0; it makes a pad-mode LED's record only while it is lit. The LedStat is rebuilt every refresh, so leaving
 * stems mode returns every LED to exactly stock on the next refresh.
 */
#include "stemctl.h"
#include "stmdeck.h"
#include "stemmix.h"
#include "stempage.h"
#include "../../ask/dc_sign.h"
#include "../deckc/dc_core.h"
#include "../../platform/input.h"
#include "../../platform/nap.h"
#include <sys/resource.h>
#include "../../ask/tips.h"
#include "../../ask/busy.h"
XRR_MAY_LACK(xrr_fxpage_active);
XRR_MAY_LACK(xrr_samples_pads);       /* ../samples/samples.h: that side's pads are the sample pad's */
XRR_MAY_LACK(xrr_groove_pads);        /* ../groove/groove.h: or the Groovebox's */
XRR_MAY_LACK(xrr_tips_moment);

typedef void (*fn_uiled)(void *player, void *ls);

static const char *ROLE[3] = { "vocal", "drums", "harmonics" };
static const unsigned PAD_ROLE[SCP_PARTS] = { 0, 2, 1 };          /* pad 1 vocal, 2 harmonics, 3 drums */
#define GREEN 0x28ff50                                    /* it sounds; it waits: as on the FX page (beatx/fx_pads.c) */
#define AMBER 0xff9000

/* g_dk is shared by the key, control, message, LED and poll threads. Plain volatile reads and writes
 * are not synchronisation. These helpers keep accesses atomic. None of this runs on the audio thread. */
#define ALD(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define AST(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
/* firmware words shared with the player's own threads (the host stand-ins run them concurrently) */
static int fw_i32(uint32_t a) { return __atomic_load_n((int32_t *)(uintptr_t)a, __ATOMIC_ACQUIRE); }

static struct deck {
    volatile int on;                  /* stems mode */
    volatile unsigned muted;          /* bit = role muted */
    volatile uint32_t level;          /* smx_levels: how loud each is when it is on */
    volatile int bypass;
    volatile long entered;            /* ms, for the entry animation */
    volatile int bank;                /* a live bank (worker) */
    /* BEAT LOOP press (key thread → control thread) */
    volatile int pending;
    volatile long down_at;
    volatile int own[4];              /* pad presses taken (press ownership) */
    volatile int goes[SCP_PARTS];     /* its pad is down and has switched it off: the knob brings it back at its level */
    volatile int held;                /* 1 + the pad that is down, for the knob */
    volatile int why;                 /* SCW_ */
    volatile unsigned own_keys;           /* pad-mode keys whose press we kept (their releases are ours too) */
    /* found by the LED thread */
    volatile uint32_t player, inn;
    volatile int bad;                 /* identity check failed (logged by the poll) */
} g_dk[STM_DECKS] = { { .level = SMX_FULL }, { .level = SMX_FULL }, { .level = SMX_FULL }, { .level = SMX_FULL } };

/* Workers wait for successful initialization and stop when a refused start releases them. */
static volatile int g_ready;          /* sct_start(1) ran: the hooks are in */
static volatile int g_ctl_off;            /* stems = off while running */
static volatile int g_go;             /* control thread: 0 wait, 1 run, -1 end */
static volatile int g_end;            /* sct_start(0): make the control thread return (also while it sleeps) */
static rrp_nap_t g_nap;               /* control thread: BEAT LOOP is not held, it sleeps until the next press */

static void led(void *ls, unsigned id, unsigned ch, int state, int period, int rgb);
static void press_cancel(struct deck *k) { AST(k->pending, 0); }

/* the four pad-mode keys are contiguous; a deck may have more than one kept press at once */
static unsigned key_bit(unsigned id) { return id >= RRP_KEY_HOTCUE && id <= RRP_KEY_SLIPLOOP ? 1u << (id - RRP_KEY_HOTCUE) : 0; }

void sct_state(int d, int *on, unsigned *muted, int *bypass)
{
    if (d < 0 || d >= STM_DECKS) { if (on) *on = 0; if (muted) *muted = 0; if (bypass) *bypass = 0; return; }
    if (on) *on = ALD(g_dk[d].on);
    if (muted) *muted = ALD(g_dk[d].muted);
    if (bypass) *bypass = ALD(g_dk[d].bypass);
}

int sct_busy(int d, unsigned id)
{
    if (d < 0 || d >= STM_DECKS || !ALD(g_ready)) return 0;
    if (d < STM_STOCK_DECKS && stm4_on() && xrr_deckc_side && xrr_deckc_side(d) > 2) {
        int x = xrr_deckc_side(d) - 3;
        if (x >= 0 && x < 2 && stm_deck_enabled(x + STM_STOCK_DECKS)) d = x + STM_STOCK_DECKS;
    }
    return ALD(g_dk[d].on) || (ALD(g_dk[d].own_keys) & key_bit(id)) != 0;
}

static const char *onoff(char b[8], unsigned muted, uint32_t level, int r)
{
    unsigned p = SMX_LEVEL(level, r);
    if (!(muted & 1u << r) && p < 100) { snprintf(b, 8, "%u %%", p & 127u); return b; }
    return muted & (1u << r) ? "MUTED" : "on";
}
static uint32_t with(uint32_t level, unsigned r, unsigned p) { return (level & ~(255u << 8 * r)) | (uint32_t)p << 8 * r; }
/* what the mix gets */
static void tell(int d)
{
    struct deck *k = &g_dk[d]; uint32_t l = ALD(k->level); unsigned muted = ALD(k->muted);
    for (unsigned r = 0; r < 3; r++) if (muted >> r & 1) l = with(l, r, 0);
    smx_levels(d, ALD(k->bypass) ? SMX_FULL : l);
}

static void apply(int d, const char *why)
{
    struct deck *k = &g_dk[d];
    unsigned muted = ALD(k->muted), bypass = ALD(k->bypass); uint32_t l = ALD(k->level); char b[3][8];
    tell(d);
    xrr_log("STEMS_MUTE deck %d: vocal %s, drums %s, harmonics %s%s (%s)", d + 1, onoff(b[0], muted, l, 0), onoff(b[1], muted, l, 1),
            onoff(b[2], muted, l, 2), bypass ? "; BYPASS on (full mix heard)" : "", why);
    sct_wake();                                                /* the page shows it */
}
static void hands_off(struct deck *k) { for (int p = 0; p < SCP_PARTS; p++) AST(k->goes[p], 0); AST(k->held, 0); }
void sct_wake(void) { rrp_nap_end(&g_nap); }

void sct_set_muted(int d, unsigned muted, const char *why)
{
    if (d < 0 || d >= STM_DECKS) return;
    AST(g_dk[d].muted, muted & SMX_ALL);
    apply(d, why);
}

void sct_bank(int d, int live)
{
    if (d < 0 || d >= STM_DECKS) return;
    AST(g_dk[d].bank, live);
    if (!live) {
        press_cancel(&g_dk[d]);
        AST(g_dk[d].on, 0);
    }
}

void sct_reset(int d, const char *what)
{
    if (d < 0 || d >= STM_DECKS) return;
    struct deck *k = &g_dk[d];
    if (ALD(k->on)) xrr_log("STEMS_CTL deck %d stems mode off (%s)", d + 1, what);
    AST(k->on, 0); press_cancel(k); hands_off(k);
    int had = !sct_all_on(d) || ALD(k->bypass);
    AST(k->muted, 0); AST(k->bypass, 0); AST(k->level, SMX_FULL);
    char why[48];
    snprintf(why, sizeof why, "%s: mutes reset", what);
    if (had) apply(d, why);
    else { tell(d); sct_wake(); }
}

void sct_load(int d) { sct_reset(d, "track load"); }

/* Said again at every poll while off: a pad or the long press may have been half way through. A press
 * we kept still keeps its release (own, own_key). */
void sct_pause(int off)
{
    AST(g_ctl_off, off);
    if (off) for (int d = 0; d < STM_DECKS; d++) if (ALD(g_dk[d].on) || ALD(g_dk[d].pending) || !sct_all_on(d) || ALD(g_dk[d].bypass)) sct_reset(d, "stems = off");
}

/* ------------------------- the parts, for the pads and the page ------------------------- */

void sct_why(int d, int why) { if (d >= 0 && d < STM_DECKS && ALD(g_dk[d].why) != why) { AST(g_dk[d].why, why); sct_wake(); } }
int  sct_why_now(int d) { return d >= 0 && d < STM_DECKS ? ALD(g_dk[d].why) : SCW_NO_SONG; }
int  sct_heard(int d) { return d >= 0 && d < STM_DECKS && ALD(g_dk[d].bank) && smx_confirmed(d); }
int  sct_all_on(int d) { return d < 0 || d >= STM_DECKS || (!ALD(g_dk[d].muted) && ALD(g_dk[d].level) == SMX_FULL); }
int  sct_held(int d) { return d >= 0 && d < STM_DECKS ? ALD(g_dk[d].held) : 0; }
void sct_part(int d, int p, struct sct_part *o)
{
    if (!o) return;
    if (d < 0 || d >= STM_DECKS || p < 0 || p >= SCP_PARTS) { o->off = 0; o->level = 100; return; }
    unsigned r = PAD_ROLE[p];
    o->off = ALD(g_dk[d].muted) >> r & 1; o->level = (int)SMX_LEVEL(ALD(g_dk[d].level), r);
}
static unsigned roles(unsigned parts) { return (parts >> SCP_VOICE & 1) << PAD_ROLE[SCP_VOICE] | (parts >> SCP_MELODY & 1) << PAD_ROLE[SCP_MELODY] | (parts >> SCP_DRUMS & 1) << PAD_ROLE[SCP_DRUMS]; }
int sct_plays_only(int d)
{
    if (d < 0 || d >= STM_DECKS) return 0;
    unsigned on = SMX_ALL & ~ALD(g_dk[d].muted), parts = 0;
    if (on == SMX_ALL || ALD(g_dk[d].bypass)) return 0;
    for (int p = 0; p < SCP_PARTS; p++) parts |= (on >> PAD_ROLE[p] & 1) << p;
    return (int)parts;
}
static void only(int d, unsigned parts, int full, const char *why)
{
    struct deck *k = &g_dk[d]; int is = (unsigned)sct_plays_only(d) == parts; char t[48];
    if (is || full) AST(k->level, SMX_FULL);
    AST(k->muted, is ? 0 : SMX_ALL & ~roles(parts)); AST(k->bypass, 0);
    if (is) snprintf(t, sizeof t, "%s again: all back", why); else snprintf(t, sizeof t, "%s", why);
    apply(d, t);
}
void sct_only(int d, unsigned parts, const char *why) { if (d >= 0 && d < STM_DECKS) only(d, parts, 1, why); }
void sct_drums(int d, int on, const char *why)
{
    if (d < 0 || d >= STM_DECKS) return;
    struct deck *k = &g_dk[d]; const unsigned bit = 1u << PAD_ROLE[SCP_DRUMS];
    if (ALD(k->bypass)) { AST(k->muted, 0); AST(k->level, SMX_FULL); AST(k->bypass, 0); }      /* it goes on from what is heard */
    if (on) __atomic_fetch_and(&k->muted, ~bit, __ATOMIC_ACQ_REL); else __atomic_fetch_or(&k->muted, bit, __ATOMIC_ACQ_REL);
    apply(d, why);
}
int sct_turn(int d, int by)
{
    if (d < 0 || d >= STM_DECKS) return 0;
    struct deck *k = &g_dk[d]; int p = ALD(k->held) - 1, v;
    if (p < 0) return 0;
    const unsigned r = PAD_ROLE[p], bit = 1u << r; uint32_t l = ALD(k->level);
    const int back = __atomic_exchange_n(&k->goes[p], 0, __ATOMIC_ACQ_REL);      /* this press switched it off: it was meant for the knob */
    v = (ALD(k->muted) & bit && !back ? 0 : (int)SMX_LEVEL(l, r)) + 5 * by;
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    AST(k->level, with(l, r, v ? (unsigned)v : 100));
    if (v) __atomic_fetch_and(&k->muted, ~bit, __ATOMIC_ACQ_REL); else __atomic_fetch_or(&k->muted, bit, __ATOMIC_ACQ_REL);
    tell(d); sct_wake();                                           /* the line in the log comes when the pad is let go */
    return 1;
}
void sct_leave(int d, const char *why)
{
    if (d < 0 || d >= STM_DECKS) return;
    struct deck *k = &g_dk[d];
    hands_off(k);
    if (__atomic_exchange_n(&k->on, 0, __ATOMIC_ACQ_REL)) xrr_log("STEMS_CTL deck %d stems mode off (%s)", d + 1, why);
}

/* d30 run 2: BEAT LOOP while a stem is muted = a heartbeat (on, off, on, then a pause),
 * so it is not taken for the stock blink of the pad-mode LEDs on the second page. */
#define HB_PERIOD 1000
static int heartbeat(void)
{
    long t = xrr_now_ms() % HB_PERIOD;
    return t < 120 || (t >= 240 && t < 360);
}

/* --------------------------------- key thread --------------------------------- */

/* A physical side controls its current logical deck, but a second BEAT LOOP
 * press is always offered to the player as before, never trapped on a lent side.
 * Deck 1 or 2 whose side works Deck 3 or 4 now, or whose pads are the sample pad's
 * or the Groovebox's: the press on the other side leaves those pads alone. */
static int enterable(int d)
{
    if (d < STM_STOCK_DECKS) return !deck_lent(d) && !(xrr_samples_pads && xrr_samples_pads(d)) && !(xrr_groove_pads && xrr_groove_pads(d));
    if (!ALD(g_dk[d].bank)) return 1;
    int side = d - STM_STOCK_DECKS, held = xrr_deckc_side ? xrr_deckc_side(side) - 1 : -1;
    return held != d || stm4_on();
}

static void pad_down(int d, int p, int shifted)
{
    struct deck *k = &g_dk[d]; char why[40];
    if (p == 3) {
        int b = !ALD(k->bypass);
        if (b && sct_all_on(d)) return;                            /* the whole song plays: nothing to do, and nothing to go back to */
        AST(k->bypass, b);
        apply(d, b ? "pad 4: bypass on" : "pad 4: bypass off");
        return;
    }
    const unsigned r = PAD_ROLE[p], bit = 1u << r;
    AST(k->goes[p], 0);
    if (shifted) { snprintf(why, sizeof why, "SHIFT + pad %d: only %s", p + 1, ROLE[r]); only(d, 1u << p, 0, why); return; }
    AST(k->held, p + 1); sct_wake();
    const int off = !(__atomic_fetch_xor(&k->muted, bit, __ATOMIC_ACQ_REL) & bit);
    if (off) AST(k->goes[p], 1);
    snprintf(why, sizeof why, "pad %d: %s %s", p + 1, ROLE[r], off ? "muted" : "on");
    apply(d, why);
}
static void pad_up(int d, int p)
{
    struct deck *k = &g_dk[d]; char why[48];
    if (p == 3) return;
    const unsigned r = PAD_ROLE[p]; int mine = ALD(k->held) == p + 1;
    if (mine) { AST(k->held, 0); sct_wake(); }
    if (!__atomic_exchange_n(&k->goes[p], 0, __ATOMIC_ACQ_REL) && mine && SMX_LEVEL(ALD(k->level), r) < 100) { snprintf(why, sizeof why, "pad %d let go: %s at its level", p + 1, ROLE[r]); apply(d, why); }
}

static int sct_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3];
    (void)b;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (ch != 1 && ch != 2) return 0;
    if (!ALD(g_ready)) return 0;
    int d = (int)ch - 1;
    if (stm4_on() && xrr_deckc_side && xrr_deckc_side(d) > 2) return 0; /* deckc's claim routes this side here */
    struct deck *k = &g_dk[d];
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) {
        int p = (int)(id - RRP_KEY_PAD1);
        if (!rrp_press(&k->own[p], op, ALD(k->on))) return 0;    /* not ours: stock (incl. a release of a stock press) */
        if (op == RRP_OP_DOWN) pad_down(d, p, shift[1] || shift[2]); else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) pad_up(d, p);
        return 1;
    }
    if (id < RRP_KEY_HOTCUE || id > RRP_KEY_SLIPLOOP) return 0;
    if ((ALD(k->own_keys) & key_bit(id)) && op != RRP_OP_DOWN) {  /* the release of a press we kept */
        if (op == RRP_OP_UP || op == RRP_OP_CANCEL) AST(k->own_keys, ALD(k->own_keys) & ~key_bit(id));
        if (id == RRP_KEY_BEATLOOP) press_cancel(k);
        return 1;
    }
    if (id == RRP_KEY_BEATLOOP && (op == RRP_OP_UP || op == RRP_OP_CANCEL)) { press_cancel(k); return 0; }
    if (op != RRP_OP_DOWN) return 0;
    if (ALD(g_ctl_off)) return 0;
    if (ALD(k->on)) {                                            /* a pad-mode key leaves stems mode */
        AST(k->on, 0); press_cancel(k); hands_off(k);
        if (stp_pads_gone) stp_pads_gone();                        /* the button that opened the page closes it, too */
        const char *nm = id == RRP_KEY_HOTCUE ? "HOT CUE" : id == RRP_KEY_BEATLOOP ? "BEAT LOOP" : id == RRP_KEY_BEATJUMP ? "BEAT JUMP" : "SLIP LOOP";
        /* d30 run 3: the key of the mode the deck is already in would flip its page in the
         * player (HOT CUE → page 2). That press only leaves stems mode; any other mode key is the
         * player's as before. Pad mode +0x74: 0/1 hot cue, 2 beat loop, 3 slip loop, 4 beat jump. */
        uint32_t inn = ALD(k->inn);
        int mode = inn ? fw_i32(inn + PI_PADMODE) : -1;
        int same = (id == RRP_KEY_HOTCUE && (mode == 0 || mode == 1)) || (id == RRP_KEY_BEATLOOP && mode == 2) ||
                   (id == RRP_KEY_SLIPLOOP && mode == 3) || (id == RRP_KEY_BEATJUMP && mode == 4);
        if (same && id != RRP_KEY_BEATLOOP) {
            AST(k->own_keys, ALD(k->own_keys) | key_bit(id));
            xrr_log("STEMS_CTL deck %d stems mode off (%s pressed; kept: the deck is in that mode already, page unchanged)", d + 1, nm);
            return 1;
        }
        xrr_log("STEMS_CTL deck %d stems mode off (%s pressed; passed to the player)", d + 1, nm);
        return 0;
    }
    if (id != RRP_KEY_BEATLOOP) { press_cancel(k); return 0; }
    uint32_t inn = ALD(k->inn);
    if (!inn) { press_cancel(k); return 0; }                 /* players not found (yet): stock only */
    /* The FX page uses BEAT LOOP to return a side to stock before our key handler runs. */
    if (xrr_fxpage_active && xrr_fxpage_active()) return 0;
    if (!ALD(k->bank)) {
        /* The player gets its own BEAT LOOP. A hold still offers the song list. */
        AST(k->down_at, xrr_now_ms());
        AST(k->pending, 1);
        sct_wake();
        return 0;
    }

    /* Take the whole press before stock can change the pad mode or flip its page.
     * With stems4 off this is the old pair, bit for bit. With it on, each
     * physical side opens its currently addressed extra deck, not a phantom
     * third stock player. */
    for (int side = 0; side < STM_STOCK_DECKS; side++) {
        struct deck *other = &g_dk[side];
        if (!ALD(other->inn) || !ALD(other->bank) || ALD(other->on) || !enterable(side)) continue;
        press_cancel(other);
        AST(other->entered, xrr_now_ms());
        AST(other->on, 1);
        if (!ALD(other->bank) || ALD(g_ctl_off)) {
            AST(other->on, 0);
            continue;
        }
        xrr_log("STEMS_CTL deck %d stems mode on (BEAT LOOP)", side + 1);
    }
    if (!ALD(k->on)) return 0;
    AST(k->own_keys, ALD(k->own_keys) | key_bit(id));
    if (stp_opens) stp_opens(d, 1);
    return 1;
}

int sct_extra_key(int x, unsigned id, unsigned ch, unsigned op, int shifted)
{
    if (x < 0 || x >= 2 || (ch != 1 && ch != 2) || !stm4_on() || !ALD(g_ready)) return 0;
    int d = x + STM_STOCK_DECKS;
    struct deck *k = &g_dk[d];
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) {
        int p = (int)(id - RRP_KEY_PAD1);
        if (!rrp_press(&k->own[p], op, ALD(k->on))) return 0;
        if (op == RRP_OP_DOWN) pad_down(d, p, shifted); else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) pad_up(d, p);
        return 1;
    }
    if (id < RRP_KEY_HOTCUE || id > RRP_KEY_SLIPLOOP) return 0;
    if ((ALD(k->own_keys) & key_bit(id)) && op != RRP_OP_DOWN) {
        if (op == RRP_OP_UP || op == RRP_OP_CANCEL) AST(k->own_keys, ALD(k->own_keys) & ~key_bit(id));
        if (id == RRP_KEY_BEATLOOP) press_cancel(k);
        return 1;
    }
    if (id == RRP_KEY_BEATLOOP && (op == RRP_OP_UP || op == RRP_OP_CANCEL)) { press_cancel(k); return 0; }
    if (op != RRP_OP_DOWN || ALD(g_ctl_off)) return 0;
    if (ALD(k->on)) {
        AST(k->on, 0); press_cancel(k); hands_off(k);
        if (stp_pads_gone) stp_pads_gone();
        int mode = xrr_deckc_padmode ? xrr_deckc_padmode(x) : -1;
        int same = (id == RRP_KEY_HOTCUE && mode == DC_PADS_HOT) || (id == RRP_KEY_BEATLOOP && mode == DC_PADS_LOOP) ||
                   (id == RRP_KEY_BEATJUMP && mode == DC_PADS_JUMP) || (id == RRP_KEY_SLIPLOOP && mode == DC_PADS_SLIP);
        if (same && id != RRP_KEY_BEATLOOP) {
            AST(k->own_keys, ALD(k->own_keys) | key_bit(id));
            xrr_log("STEMS_CTL deck %d stems mode off (same pad mode; page unchanged)", d + 1);
            return 1;
        }
        xrr_log("STEMS_CTL deck %d stems mode off (pad mode key; passed to deckc)", d + 1);
        return 0;
    }
    if (id != RRP_KEY_BEATLOOP) { press_cancel(k); return 0; }
    if (!ALD(k->inn) || !ALD(k->bank)) return 0;             /* deckc keeps its ordinary pad mode */
    for (int side = 0; side < 2; side++) {
        int q = side + STM_STOCK_DECKS; struct deck *other = &g_dk[q];
        if (!ALD(other->inn) || !ALD(other->bank) || ALD(other->on) || !enterable(q)) continue;
        AST(other->entered, xrr_now_ms()); AST(other->on, 1);
        xrr_log("STEMS_CTL deck %d stems mode on (BEAT LOOP)", q + 1);
    }
    if (!ALD(k->on)) return 0;
    AST(k->own_keys, ALD(k->own_keys) | key_bit(id));
    if (stp_opens) stp_opens(d, 1);
    return 1;
}

/* The extra-deck LED hook runs after the ordinary stems hook. It needs only the
 * physical side's checked LED records, not a nonexistent channel 3/4. */
void sct_extra_led(void *player, void *ls, unsigned ch)
{
    if (!player || !ls || ch < 1 || ch > 2 || !stm4_on() || !ALD(g_ready)) return;
    int x = (int)ch - 1, d = x + STM_STOCK_DECKS;
    if (xrr_deckc_side && xrr_deckc_side(x) - 1 != x) return;
    struct deck *k = &g_dk[d];
    unsigned muted = ALD(k->muted), bypass = ALD(k->bypass);
    int eff = !sct_all_on(d) && !bypass && ALD(k->bank) && smx_confirmed(d);
    if (ALD(k->on)) {
        led(ls, LED_HOTCUE, ch, 0, 0, 0); led(ls, LED_SLIPLOOP, ch, 0, 0, 0); led(ls, LED_BEATJUMP, ch, 1, 0, 0);
        led(ls, LED_BEATLOOP, ch, eff ? heartbeat() : 1, 0, 0);
        long t = xrr_now_ms() - ALD(k->entered);
        for (int p = 0; p < 4; p++) {
            int s, rgb = 1, off = p < 3 && muted >> PAD_ROLE[p] & 1;
            if (t < 400) s = t / 100 == p;
            else if (t < 800) s = (t - 400) / 100 % 2 == 0;
            else if (p == 3) { s = bypass ? xrr_now_ms() / 250 % 2 == 0 : sct_all_on(d); rgb = GREEN; }
            else if (off && !bypass && !smx_confirmed(d)) { s = xrr_now_ms() / 200 % 2 == 0; rgb = AMBER; }
            else { s = !off; rgb = GREEN; }
            led(ls, LED_PAD1 + (unsigned)p, ch, s, 0, rgb);
        }
    } else if (eff) led(ls, LED_BEATLOOP, ch, heartbeat(), 0, 0);
}

/* ------------------------------ control thread ------------------------------ */

static void *ctl_thread(void *arg)
{
    (void)arg;
    if (!sct_wait_go(&g_go)) return NULL;
    xrr_thread_tag("stemctl", "xrr-stemctl");
    for (;;) {
        const unsigned seen = rrp_nap_seen(&g_nap);
        if (__atomic_load_n(&g_end, __ATOMIC_ACQUIRE)) return NULL;
        long now = xrr_now_ms();
        for (int d = 0; d < STM_DECKS; d++) {
            struct deck *k = &g_dk[d];
            if (!ALD(k->pending) || now - ALD(k->down_at) < SCT_HOLD_MS) continue;
            if (!__atomic_exchange_n(&k->pending, 0, __ATOMIC_ACQ_REL) || ALD(k->bank)) continue;
            xrr_log("STEMS_CTL deck %d BEAT LOOP held: no stems for this track (stock)", d + 1);
            if (!(stp_opens && stp_opens(d, 0)) && xrr_tips_moment) xrr_tips_moment(TM_NO_STEMS);
        }
        int soon = stp_tick ? stp_tick(now) : 0;                 /* the page is there: so many us until its next look */
        int held = 0; for (int d = 0; d < STM_DECKS; d++) held |= ALD(g_dk[d].pending);      /* the hold is timed to 10 ms */
        if (soon > 0 || held || !rrp_nap(&g_nap, seen, 1000)) usleep(soon > 0 && (soon < 10000 || !held) ? (unsigned)soon : 10000);
    }
    return NULL;
}

/* -------------------------------- LED thread -------------------------------- */

static fn_uiled g_orig_led = (fn_uiled)(uintptr_t)UIP_ORIG_LED;

/* the record of (id, ch), made the way stock makes one when create and there is none */
static char *rec(void *ls, unsigned id, unsigned ch, int create)
{
    unsigned used = *(volatile uint16_t *)((char *)ls + 4), rows = *(volatile uint16_t *)((char *)ls + 12);
    unsigned stride = *(volatile uint16_t *)((char *)ls + 14);
    char *recs = (char *)(uintptr_t)U32(ls, 8), *tbl = (char *)(uintptr_t)U32(ls, 16);
    if (!recs || !tbl || !stride || id >= rows || ch - 1 >= stride) return NULL;
    volatile uint16_t *ix = (volatile uint16_t *)(tbl + 2u * (stride * id + ch - 1));
    unsigned i = *ix;
    if (i) return i <= used && i <= LEDSTAT_MAX_RECS ? recs + 44u * (i - 1) : NULL;
    if (!create || used >= LEDSTAT_MAX_RECS) return NULL;
    char *r = recs + 44u * used;
    memset(r, 0, 44);
    U32(r, 0) = id; U32(r, 4) = ch;
    *(volatile uint16_t *)((char *)ls + 4) = (uint16_t)(used + 1);
    *ix = (uint16_t)(used + 1);
    return r;
}

/* state 0 off, 1 on, 2 blink (period ms); rgb: pads ff ff ff, the pad-mode LEDs 0 (as stock) */
void sct_led(void *ls, unsigned id, unsigned ch, int state, int period, int rgb);
static void led(void *ls, unsigned id, unsigned ch, int state, int period, int rgb)
{
    char *r = rec(ls, id, ch, state != 0);
    if (!r || U8(r, 24)) return;                            /* none (off anyway) / forced by rbp */
    I32(r, 8) = 0; I32(r, 12) = 0;
    I32(r, 16) = state; I32(r, 20) = 0;
    I32(r, 28) = state == 2 ? period : 0;
    U32(r, 32) = state == 2 ? U32(ls, 0) : 0;
    uint8_t c = rgb ? 0xff : 0;
    U8(r, 40) = rgb > 1 ? (uint8_t)(rgb >> 16) : c; U8(r, 41) = rgb > 1 ? (uint8_t)(rgb >> 8) : c; U8(r, 42) = rgb > 1 ? (uint8_t)rgb : c;
}

void sct_led(void *ls, unsigned id, unsigned ch, int state, int period, int rgb) { led(ls, id, ch, state, period, rgb); }

/* d36: one more LED user on this slot (the beat jump pages), called after stock, before ours */
static void (*volatile g_led_extra)(void *player, void *ls);
static volatile int g_led_patched;
int sct_led_chain(void (*fn)(void *player, void *ls))
{
    if (!ALD(g_led_patched) || *(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED == UIP_ORIG_LED) return -1;
    __atomic_store_n(&g_led_extra, fn, __ATOMIC_RELEASE);
    return 0;
}

static void h_uiled(void *player, void *ls)
{
    g_orig_led(player, ls);
    AST(g_led_patched, 1);
    void (*x)(void *, void *) = __atomic_load_n(&g_led_extra, __ATOMIC_ACQUIRE);
    if (x && player && ls) x(player, ls);
    if (!player || !ls || !ALD(g_ready)) return;
    unsigned ch = U8(player, UIP_CH);
    if (ch != 1 && ch != 2) return;
    struct deck *k = &g_dk[ch - 1];
    if (!ALD(k->player) && !ALD(k->bad)) {                      /* find this deck's player once, identity-checked */
        uint32_t inn = U32(player, UIP_INNARDS);
        if (U32(player, 0) == UIP_VTBL && inn && U32(inn, 0) == PI_VTBL && U8(inn, PI_DECK_BYTE) == ch) {
            AST(k->inn, inn);
            AST(k->player, (uint32_t)(uintptr_t)player);
        } else AST(k->bad, 1);
    }
    int lent = stm4_on() && xrr_deckc_side && xrr_deckc_side((int)ch - 1) > 2;
    if (lent) {
        int d = xrr_deckc_side((int)ch - 1) - 1;
        struct deck *x = &g_dk[d];
        AST(x->inn, ALD(k->inn));
        AST(x->player, ALD(k->player));
        return;                                  /* deckc's later LED chain draws this side's extra deck */
    }
    if (!lent) for (int x = 0; x < 2; x++) if (ALD(g_dk[x + STM_STOCK_DECKS].player) == (uint32_t)(uintptr_t)player) {
        AST(g_dk[x + STM_STOCK_DECKS].player, 0);
        AST(g_dk[x + STM_STOCK_DECKS].inn, 0);
    }
    if (ALD(k->player) != (uint32_t)(uintptr_t)player) return;
    unsigned muted = ALD(k->muted), bypass = ALD(k->bypass);
    int eff = !sct_all_on((int)ch - 1) && !bypass && ALD(k->bank) && smx_confirmed(ch - 1);   /* a stem is really muted (step 12: and heard: timing confirmed) */
    if (ALD(k->on)) {
        /* step 8: BEAT LOOP and BEAT JUMP lit together = stems mode (stock never lights two) */
        led(ls, LED_HOTCUE, ch, 0, 0, 0); led(ls, LED_SLIPLOOP, ch, 0, 0, 0); led(ls, LED_BEATJUMP, ch, 1, 0, 0);
        led(ls, LED_BEATLOOP, ch, eff ? heartbeat() : 1, 0, 0);
        long t = xrr_now_ms() - ALD(k->entered);
        for (int p = 0; p < 4; p++) {
            int s, rgb = 1, off = p < 3 && muted >> PAD_ROLE[p] & 1;
            if (t < 400) s = t / 100 == p;                                 /* chase 1-2-3-4 */
            else if (t < 800) s = (t - 400) / 100 % 2 == 0;                /* all blink twice */
            else if (p == 3) { s = bypass ? xrr_now_ms() / 250 % 2 == 0 : sct_all_on((int)ch - 1); rgb = GREEN; }      /* step 11: pad 4 blinks while bypass is on */
            else if (off && !bypass && !smx_confirmed(ch - 1)) { s = xrr_now_ms() / 200 % 2 == 0; rgb = AMBER; }        /* set, and still heard */
            else { s = !off; rgb = GREEN; }
            led(ls, LED_PAD1 + (unsigned)p, ch, s, 0, rgb);
        }
    } else if (eff)
        led(ls, LED_BEATLOOP, ch, heartbeat(), 0, 0);
}

xrr_patch sct_led_patch(void)
{
    xrr_patch p = { UIP_SLOT_LED, UIP_ORIG_LED, (void *)h_uiled, "ui::Player::checkLedStat" };
    return p;
}

/* -------------------------------- poll / init -------------------------------- */

void sct_poll(void)
{
    static int said[STM_DECKS];
    for (int d = 0; d < STM_DECKS; d++) {
        if (said[d]) continue;
        uint32_t inn = ALD(g_dk[d].inn);
        if (ALD(g_dk[d].player)) { said[d] = 1; xrr_log("STEMS_CTL deck %d player found (pad mode %d): press BEAT LOOP for stems on the pads", d + 1, fw_i32(inn + PI_PADMODE)); }
        else if (ALD(g_dk[d].bad)) { said[d] = 1; xrr_log("STEMS_CTL deck %d refused: ui::Player / PlayerInnards not as expected (controls stay off for this deck)", d + 1); }
    }
}

int sct_wait_go(const volatile int *go)
{
    int v;
    while (!(v = __atomic_load_n(go, __ATOMIC_ACQUIRE))) usleep(10000);
    return v > 0;
}

int sct_init(void)
{
    pthread_t t; pthread_attr_t a;
    __atomic_store_n(&g_go, 0, __ATOMIC_RELEASE); __atomic_store_n(&g_end, 0, __ATOMIC_RELEASE);
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 64 * 1024);
    int rc = pthread_create(&t, &a, ctl_thread, NULL);
    pthread_attr_destroy(&a);
    if (rc) { xrr_log("STEMS_CTL refused: control thread not started (%d)", rc); return -1; }
    return 0;
}

void sct_start(int ok)
{
    if (ok) {
        if (stp_start) stp_start();
        AST(g_ready, 1);
        __atomic_store_n(&g_go, 1, __ATOMIC_RELEASE);
        xrr_onkey_subscribe(sct_key);
    } else {
        AST(g_ready, 0);
        __atomic_store_n(&g_end, 1, __ATOMIC_RELEASE); rrp_nap_end(&g_nap);
        __atomic_store_n(&g_go, -1, __ATOMIC_RELEASE);
    }
}
