/* fx_pads.c -- ExtendRR: the 8 pads play the 8 tiles of the FX page WITH DECKS (fx_deck.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A pad is taken in a claim, before the player and all other mods see it: at its press it is decided whose it is, and the release goes the
 * same way, whatever happened in between. So no press is half ours. What it means is fx_play.c's, on the page's own thread, which this wakes.
 *
 * Whose pads they are, for each side of its own: SAMPLES, the GROOVEBOX, the stems and Deck 3 keep them when they have them. HOT CUE, BEAT LOOP,
 * BEAT JUMP and SLIP LOOP give that side back to the player at once; if the deck is in that mode already the press is only that (the player
 * would go to the other four). Opening the page anew takes them again. SHIFT + a pad of the page chooses a bank
 * of the effect buttons (fx_btn.c); on a side that was given back it is the player's.
 *
 * Lights: as the tiles look (fx_pads.h), and the four mode buttons of that side are dark, for its pads are in none of these modes. A side that
 * is given back has the player's own lights at once. The player's LED slot is touched only once a page with pads was opened (padlights.h).
 *
 * Setting: fx_pads = on (default) / off.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../ask/dc_sign.h"
#include "../../ui/say.h"
#include "../../ask/padlights.h"
#include "fx_page.h"
#include "fx_pads.h"
#include "../../ask/busy.h"

#define N 64                                             /* presses and releases that can wait: 4 for each pad while the page's thread is held up */
rrp_nap_t fx_nap;
XRR_MAY_LACK(xrr_samples_pads);       /* ../samples/samples.h */
XRR_MAY_LACK(xrr_groove_pads);        /* ../groove/groove.h */
XRR_MAY_LACK(padl_lend);

static struct fx_pad g_ev[N]; static unsigned g_w, g_r;
static unsigned g_down;                                  /* key thread: pads that are down and ours */
static int g_up, g_given;                                /* the tiles are on the pads; sides given back, a bit each */
static uint32_t g_lit;                                   /* FXPL_, four bits for each pad */

int fx_pads_who(int d)
{
    int stems = 0, bypass = 0; unsigned muted = 0;
    if (xrr_samples_pads && xrr_samples_pads(d)) return FXP_SAMPLES;
    if (xrr_groove_pads && xrr_groove_pads(d)) return FXP_GROOVE;
    if (deck_lent(d)) return FXP_DECK3;    /* it is always the left side */
    sct_state(d, &stems, &muted, &bypass);
    if (stems) return FXP_STEMS;
    return FX_GET(&g_up) && !(FX_GET(&g_given) >> d & 1) && !xrr_page_open() ? FXP_FX : FXP_PLAYER;
}
int xrr_fxpage_active(void) { return FX_GET(&g_up) && !xrr_page_open(); }
int xrr_fxpage_pads(int d) { return FX_GET(&g_up) && fx_pads_who(d) == FXP_FX; }

/* ---- key thread ---- */
static void put(int pad, int down, int shift, long ms)              /* a full ring loses it: fx_pads_next finds the pads that are up, by g_down */
{
    unsigned w = g_w;
    if (w - FX_GET(&g_r) >= N) return;
    g_ev[w % N] = (struct fx_pad){ (uint8_t)pad, (uint8_t)down, (uint8_t)shift, ms < 0 ? 0 : ms > 60000 ? 60000 : (int)ms };
    __atomic_store_n(&g_w, w + 1, __ATOMIC_RELEASE);
}
static int mode_of(int d)                                /* the player's own, 0 .. 4; -1 = not known */
{
    uint32_t pl = 0, inn = 0, mode = 0;
    return rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_PADMODE, &mode) || mode > 4 ? -1 : (int)mode;
}
static volatile int own[2][4], over[2][4];               /* pads and mode keys whose press was taken here */
static int in_mode(int d, unsigned id)                   /* the deck is in the mode of this key already */
{
    static const unsigned OF[] = { RRP_KEY_HOTCUE, RRP_KEY_HOTCUE, RRP_KEY_BEATLOOP, RRP_KEY_SLIPLOOP, RRP_KEY_BEATJUMP };
    int mode = mode_of(d);
    return mode >= 0 && OF[mode] == id;
}
/* Every claim gets every key, in the order they were started. A mod that does something of its own with pads asks this first, at the press */
int xrr_fxpage_takes(int d, unsigned id)
{
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) return own[d][id - RRP_KEY_PAD1] || xrr_fxpage_pads(d);
    return id >= RRP_KEY_HOTCUE && id <= RRP_KEY_SLIPLOOP && (over[d][id - RRP_KEY_HOTCUE] || (xrr_fxpage_pads(d) && in_mode(d, id)));
}
int fx_pads_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3]; static long at[2][4];
    int down = op == RRP_OP_DOWN, d = (int)ch - 1;
    (void)key;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (ch < 1 || ch > 2) return 0;
    int held = shift[1] || shift[2];
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) {
        int n = (int)(id - RRP_KEY_PAD1), pad = 4 * d + n;
        if (!rrp_press(&own[d][n], op, down && xrr_fxpage_pads(d))) return 0;
        if (down) { at[d][n] = xrr_now_ms(); __atomic_fetch_or(&g_down, 1u << pad, __ATOMIC_SEQ_CST); put(pad, 1, held, 0); }
        else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) { put(pad, 0, 0, xrr_now_ms() - at[d][n]); __atomic_fetch_and(&g_down, ~(1u << pad), __ATOMIC_SEQ_CST); }
        rrp_nap_end(&fx_nap);
        return 1;
    }
    if (id < RRP_KEY_HOTCUE || id > RRP_KEY_SLIPLOOP) return 0;
    int gives = down && xrr_fxpage_pads(d), only = gives && !held && in_mode(d, id);
    if (gives) { __atomic_fetch_or(&g_given, 1 << d, __ATOMIC_SEQ_CST); rrp_nap_end(&fx_nap); }
    return rrp_press(&over[d][id - RRP_KEY_HOTCUE], op, only);
}

/* ---- the page's thread ---- */
int fx_pads_next(struct fx_pad *o)
{
    static unsigned seen;                                /* pressed, as far as this side knows */
    unsigned down = __atomic_load_n(&g_down, __ATOMIC_SEQ_CST), r = g_r;       /* before the ring: a pad is up there only after its release was put in */
    if (r != __atomic_load_n(&g_w, __ATOMIC_ACQUIRE)) {
        *o = g_ev[r % N]; FX_SET(&g_r, r + 1);
        if (o->down) seen |= 1u << o->pad; else seen &= ~(1u << o->pad);
        return 1;
    }
    for (int i = 0; i < 8; i++) if (seen & ~down & 1u << i) { seen &= ~(1u << i); *o = (struct fx_pad){ (uint8_t)i, 0, 0, 60000 }; return 1; }
    return 0;
}
#define RUN_MS 100                                       /* the page opens: a light runs over the eight pads, so long on each */
static int g_beat; static long g_run;                    /* g_run: since when it runs, -1 = with the next look at the lights, 0 = never yet */
unsigned fx_pads_held(void) { return __atomic_load_n(&g_down, __ATOMIC_SEQ_CST); }
void fx_pads_beat(int thousandths) { FX_SET(&g_beat, thousandths); }
static int flash(long now)                               /* the first half of each beat; no song runs: twice a second */
{
    static int was; static long moved; const int at = FX_GET(&g_beat);
    if (at != was) { was = at; moved = now; }
    return now - moved < 150 ? at < 500 : now / 250 % 2 == 0;
}
static int lights(int d, uint32_t colour[4])
{
    if (!xrr_fxpage_pads(d)) return -1;
    static const uint32_t COLOUR[] = { 0, 0x222427, 0xffffff, 0x28ff50, 0xff9000 };       /* the palette of the page. The dim one is no pure grey: see rr108.h */
    uint32_t all = FX_GET(&g_lit) >> 16 * d; int lit = 0;
    const long now = xrr_now_ms(); if (FX_GET(&g_run) < 0) FX_SET(&g_run, now);
    const long run = FX_GET(&g_run) ? now - FX_GET(&g_run) : -1; const int on = flash(now); const unsigned down = fx_pads_held() >> 4 * d;
    for (int i = 0; i < 4; i++) {
        unsigned is = all >> 4 * i & 15;
        if (is == FXPL_ON && down >> i & 1 && !on) is = FXPL_THERE;      /* held, and it plays */
        if (run >= 0 && run < 9 * RUN_MS) { const int at = (int)(run / RUN_MS) - 4 * d - i; is = at == 0 || at == 1 ? FXPL_WHITE : FXPL_DARK; }
        colour[i] = COLOUR[is];
        lit |= (is && (is != FXPL_WAITS || xrr_now_ms() / 200 % 2 == 0)) << i;
    }
    return lit | PADL_NO_MODE;
}
void fx_pads_light(const uint8_t is[8])
{
    uint32_t all = 0;
    for (int i = 0; i < 8; i++) all |= (uint32_t)is[i] << 4 * i;
    FX_SET(&g_lit, all);
}
void fx_pads_page(int up, int opens)
{
    if (opens) FX_SET(&g_given, 0);
    if (up && !g_up && padl_lend) padl_lend(lights);
    if (up && (!g_up || opens)) FX_SET(&g_run, -1);
    FX_SET(&g_up, up);
}
const char *fx_pads_mode(int d)
{
    static const char *const NAME[] = { "HOT CUE", "HOT CUE", "BEAT LOOP", "SLIP LOOP", "BEAT JUMP" };
    int m = mode_of(d);
    return m < 0 ? "STOCK" : NAME[m];
}
