/* dc_led.c -- ExtendRR, deck 3: the lights of the left side while it is deck 3's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The pads of deck 1 must not shine under a hand that works deck 3. HOT CUE, BEAT LOOP, SLIP LOOP or BEAT JUMP is lit for what the pads are now. A
 * pad is lit where it does something: a hot cue in its colour, a loop or a jump white; the loop that runs flashes. What is not on deck 3
 * is dark. On top of everything else in the player's LED round, as the groovebox (groove/gro_led.c); without deck 3 the call is passed on.
 *
 * PLAY, CUE, SYNC, MASTER, MASTER TEMPO, LOOP IN, LOOP OUT and RELOOP follow deck 3 as they follow the player's own decks (READ in
 * ui::Player::checkLedStat, which fills all of these for one deck; the same periods). MASTER stays dark: deck 3 is never the tempo master.
 * VINYL is the player's own vinyl mode, but it flashes in one case: the deck of this side that is not in the hands sounds in the room while
 * the fader in the hand is down. That is the button that gets it (dc_heard.h). Headphones CUE belongs to the mixer: dc_left.c.
 * One rule for all of them: steady = on. Flashing = it waits, or something is not as the panel looks.
 */
#include "deckc_int.h"
#include "../../platform/peek.h"
#include "../stems/stemctl.h"

#define SETTLE 12                         /* polls after power-on: the other users of the slot have had their turn */
#define WHITE  1
typedef void (*fn_led)(void *player, void *ls);
static volatile fn_led g_next;            /* what the slot held */
static volatile int g_mode_[DC_OURS] = { -1, -1 }, g_rgb_[DC_OURS][4];         /* by side: enum dc_pad_mode, -1 = none is lit; of the four pads: 0 = dark, 1 = white, else the colour; bit 30: it flashes */
#define FLASH  (1 << 30)
enum { NLIGHT = LED_RELOOP + 1, STOCK = -1, SLOW_MS = 900 };
static volatile int g_light_[DC_OURS][NLIGHT] = { [0 ... DC_OURS - 1] = { [0 ... NLIGHT - 1] = STOCK } };          /* by LED id: STOCK, 0 dark, 1 on, else it flashes: so many ms on, so many off */
static void deck_lights(void)
{
    int l[NLIGHT] = { STOCK }, there = D.in.x >= DC_X_STANDS, plays = D.in.x == DC_X_PLAYS && !D.held, loop = there ? D.in.loop : 0;
    int32_t off = D.x.pos - D.cue; const int on_cue = off < DC_CUE_NEAR && off > -DC_CUE_NEAR;
    l[LED_PLAY]        = !there ? 0 : plays ? 1 : 500;
    l[LED_CUE]         = !there ? 0 : plays || D.held || on_cue ? 1 : 250;
    l[LED_SYNC]        = !there || D.in.sync == DC_SY_OFF ? 0 : D.in.sync == DC_SY_WAITS ? 250 : 1;         /* SYNC is on until a hand takes the tempo; it flashes when the beats have not met for two seconds (sync_light() in deckc.c) */
    l[LED_MASTER]      = 0;
    l[LED_MASTERTEMPO] = there && D.in.mt;
    l[LED_LOOPIN]      = !there ? 0 : loop == 2 || D.in.loop_in ? 300 : 1;
    l[LED_LOOPOUT]     = !there ? 0 : loop == 2 ? 300 : 1;
    l[LED_RELOOP]      = loop != 0;
    l[LED_VINYL]       = SLOW_MS;                /* flashing slowly means one thing: the hands are on the second deck of this side. Its on and off is on the screen then (dc_face.c) */
    for (int i = 0; i < NLIGHT; i++) __atomic_store_n(&g_light_[D.n][i], l[i], __ATOMIC_RELAXED);
}
static void light(void *ls, unsigned id, unsigned ch)
{
    int l = __atomic_load_n(&g_light_[ch - 1][id], __ATOMIC_RELAXED);
    if (l != STOCK) sct_led(ls, id, ch, l > 1 ? 2 : l, l > 1 ? l : 0, 0);
}

/* The thread that keeps it in time, with the lock: what is to be seen, for a thread of the player that must not wait */
void dc_led_look(void)
{
    static const int16_t N32[2][2][4] = { { { 64, 128, 256, 512 }, { 4, 8, 16, 32 } }, { { 2, 4, 8, 16 }, { 32, 64, DC_THIRD, 24 } } };
    int m = D.h.pads.mode, page = D.h.pads.page[m], there = D.in.hop && D.in.x >= DC_X_STANDS;
    for (int p = 0; p < 4; p++) {
        int c = 0;
        if (there && m == DC_PADS_HOT) c = dc_hop_colour(page * 4 + p);
        else if (there && D.in.x == DC_X_PLAYS) c = WHITE | ((m == DC_PADS_LOOP || m == DC_PADS_SLIP) && D.in.loop == 2 && D.in.n32 == N32[m == DC_PADS_SLIP][page][p] ? FLASH : 0);
        __atomic_store_n(&g_rgb_[D.n][p], c, __ATOMIC_RELAXED);
    }
    deck_lights();
    __atomic_store_n(&g_mode_[D.n], D.in.hop ? m : -1, __ATOMIC_RELEASE);
}
void dc_led_show(void *player, void *ls)  /* a thread of the player */
{
    static const uint8_t KEY[] = { [DC_PADS_HOT] = LED_HOTCUE, [DC_PADS_LOOP] = LED_BEATLOOP, [DC_PADS_JUMP] = LED_BEATJUMP, [DC_PADS_SLIP] = LED_SLIPLOOP };
    unsigned ch = *((volatile uint8_t *)player + UIP_CH); int m;
    if (*(volatile uint32_t *)player != UIP_VTBL || ch < 1 || ch > (unsigned)DS.ours || dc_mode_now() == DC_OFF || (xrr_cdjview_lent && xrr_cdjview_lent())) return;
    if (dc_decks[ch - 1].side != (int)ch - 1) return;
    m = __atomic_load_n(&g_mode_[ch - 1], __ATOMIC_ACQUIRE);
    for (unsigned id = LED_PLAY; id < NLIGHT; id++) light(ls, id, ch);
    for (unsigned id = LED_HOTCUE; id <= LED_BEATJUMP; id++) sct_led(ls, id, ch, m >= 0 && m < DC_PADS_ALL && KEY[m] == id, 0, 0);
    for (unsigned p = 0; p < 4; p++) {
        int c = __atomic_load_n(&g_rgb_[ch - 1][p], __ATOMIC_RELAXED), dark = !c || (c & FLASH && xrr_now_ms() / 200 % 2);
        sct_led(ls, LED_PAD1 + p, ch, !dark, 0, c & ~FLASH);
    }
    if (sct_extra_led) sct_extra_led(player, ls, ch);       /* stems on the extra deck win these records */
}
static void h_deck3(void *player, void *ls)
{
    g_next(player, ls);
    if (player && ls) dc_led_show(player, ls);
}
void dc_led_poll(int up)                  /* nothing is hooked before deck 3 is on for the first time */
{
    static int polls, in; uint32_t was;
    if (polls < SETTLE) { polls++; return; }
    if (in || !up) return;
    in = 1;
    int bad = rrp_peek_word(UIP_SLOT_LED, &was) || !was; g_next = bad ? NULL : (fn_led)(uintptr_t)was;
    xrr_patch p = { UIP_SLOT_LED, was, (void *)h_deck3, "ui::Player::checkLedStat (deck 3)" };
    if (bad || xrr_patch_all(&p, 1)) xrr_log("DECKC no lights: the LED slot could not be patched. The pads and the screen work");
}
