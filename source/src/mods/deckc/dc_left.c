/* dc_left.c -- ExtendRR, decks 3 and 4: what the hands set their volume and EQ with: the fader and knobs of their side while the hands are on them,
 * or, where the DJ has chosen that, MIC EQ HI and LOW. The headphones CUE button of that channel goes with the hands in both.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The side's channel, as delivered: what deck 3 (left, channel 1) or deck 4 (right, channel 2) makes of it is dc_hands.h, numbers alone. The player's own deck
 * of that side keeps its volume, TRIM and EQ meanwhile (../automix/hold.c): its song sounds on as it was. When the hands go back to it each control waits
 * until the hand meets that deck's value, and the screen says where that is. Below, "deck 1" is that deck of the side in work.
 * Not taken: with deckc_fader = empty, where deck 3's sound may go through channel 1 itself, so those knobs work it already; while that deck takes
 * a song of ours over, for which its own fader is needed; for the deck test. With deckc_fader = left or right the fader stays deck 1's.
 *
 * MIC EQ HI and LOW (dc_own.h) are nobody else's, so that way decks 1 and 2 are not touched at all: no fader, no knob, no hold.
 *
 * If ours go off, or all mods, or our thread stops: nothing changes in the sound, and each control goes to the hand once that moves it.
 * Fader/knob availability is separate from CUE ownership: CUE follows the hands in every fader mode, including EMPTY and a refused fader setup.
 */
#include "deckc_int.h"
#include "../automix/fade.h"
#include "../automix/hold.h"
#include "../fxeq/fxeq.h"
#pragma weak xrr_fade_init
#pragma weak xrr_hold_init
#pragma weak xrr_hold_these
#pragma weak xrr_hold_free
#pragma weak xrr_hold_ease
#pragma weak xrr_hold_alive
#pragma weak xrr_hold_state
#pragma weak xrr_hold_hand
#pragma weak xrr_hold_value
#pragma weak xrr_leds_install
#pragma weak xrr_led_set
#pragma weak xrr_led_around
#pragma weak xrr_mic_knob_get
#pragma weak xrr_fxeq_info
#pragma weak xrr_mic_knobs_in

_Static_assert((int)LH_TRIM == (int)HOLD_TRIM && (int)LH_HI == (int)HOLD_HI && (int)LH_MID == (int)HOLD_MID && (int)LH_LOW == (int)HOLD_LOW && (int)LH_FADER == (int)HOLD_FADER && (int)LH_N == (int)HOLD_N, "one order");
#define LAMP_MS 1500                             /* so long the button's light stays ours without a word from here */

static int g_is, g_lamps;                        /* faders/knobs: 1 ready, -1 refused; lamps: the same, apart from them */
static void lamp(int s, int on);
static void lamp_ready(void)
{
    if (!g_lamps && xrr_leds_install && xrr_led_set) { g_lamps = xrr_leds_install() ? -1 : 1; if (g_lamps == 1) dc_meter_in(); }
}
static void lamp_look(int s)
{
    if (g_lamps == 1) lamp(s, dc_decks[s].in.strip ? dc_decks[s].phones && dc_decks[s].in.x != DC_X_NONE ? 2 : 1 : 0);
}
int dc_left_in(void)
{
    if (!g_is) {
        g_is = xrr_fade_init && xrr_hold_init && xrr_hold_these && !xrr_fade_init() && !xrr_hold_init() ? 1 : -1;
        if (g_is < 0) xrr_log("DECKC the faders and knobs stay decks 1 and 2's: deck 3 has the crossfader and MIC EQ, or with 4 decks MIC EQ alone");
    }
    lamp_ready();
    return g_is == 1 ? 0 : -1;
}
int dc_left_can(void) { return g_is == 1 && DS.fader != DC_F_EMPTY && DS.fader != DC_F_KNOBS; }
/* Its volume. TRIM is in it, so the headphones have that, too */
void dc_loud(float v) { D.loud = v; xd_volume(D.n, v * D.trim); }

static int hands(void)                           /* this channel's CUE button is ours now, and what else there is */
{
    if (D.in.mode == DC_OFF || DS.stopped_at || D.h.side != D.n || D.hear.how || (DS.fader == DC_F_EMPTY && D.in.seat < 0)) return 0;
    for (int x = 0; x < DS.ours; x++) { const struct dc_in *const i = &dc_decks[x].in; if (i->give >= GV_LOADS && i->give <= GV_GOES && i->give_to == D.n) return 0; }          /* the deck of this side takes a song over, from whichever of ours */
    return 1;
}
static int wants(void) { return g_is != 1 || !hands() || DS.fader == DC_F_KNOBS ? 0 : DS.fader == DC_F_ONE ? LH_ALL : D.n ? 0 : LH_KNOBS; }          /* the controls of this side that are ours now, 1 << LH_* */
static void lamp(int s, int on)                  /* headphones CUE of this side's channel: deck 3's while the hands are on it. 0 = the player's, 1 dark, 2 on */
{
    static int was_[DC_OURS]; static long at_[DC_OURS]; int *const was = &was_[s]; long *const at = &at_[s];
    if (!xrr_led_set) return;
    if (!on) { if (*was) xrr_led_set(LED_PHONES_CUE + s * XRR_LED_RIGHT, XRR_LED_STOCK, 0, 0); *was = 0; return; }
    if (*was == on && D.in.ms - *at < LAMP_MS / 3) return;
    *was = on; *at = D.in.ms; xrr_led_set(LED_PHONES_CUE + s * XRR_LED_RIGHT, on == 2 ? XRR_LED_ON : XRR_LED_DARK, 0, LAMP_MS);
}
static void say(int why, int n) { dc_say_why(&D.h, &D.in, why, n); D.key_at = D.in.ms; }
static void moved(int did)                       /* what a hand did with deck 3's controls: the screen says it, the fader before the knobs */
{
    for (int i = LH_N - 1; i >= 0; i--) if (did >> i & 1) {
        if (D.in.x == DC_X_NONE) say(DC_W_NO_SONG, 0);
        else if (i == LH_FADER && D.in.mode != DC_MIX && !D.teach.on) say(DC_W_ST_PHONES, 0);
        else if (lh_waits(&D.st, i)) say(DC_W_ST, i | DC_ST_WAITS | (lh_up(&D.st.c[i]) ? DC_ST_UP : 0));
        else if (i != LH_FADER) say(DC_W_ST, i);
        else if (D.h.why == DC_W_ST || D.h.why == DC_W_ST_PHONES) D.h.why = 0;
        return;
    }
}
static void deck_one(void)                       /* the hands are back on deck 1 (or 2): which of its controls still wait, and for what */
{
    static float told_[DC_OURS][LH_N]; float *const told = told_[D.n];
    D.in.wait1 = 0;
    for (int i = 0; i < LH_N; i++) {
        float hand = xrr_hold_hand(D.n, i), val = xrr_hold_value(D.n, i); int waits = xrr_hold_state(D.n, i) == HOLD_WAIT && val >= 0;
        D.back[i] = waits ? (struct desk_ctl){ 1, 1, (int16_t)(val * 1000.f + .5f), (int16_t)(hand * 1000.f + .5f) } : (struct desk_ctl){ 0 };
        if (!waits) { told[i] = hand; continue; }
        D.in.wait1 |= (uint8_t)(1 << i);
        if (hand - told[i] < LH_STIR && told[i] - hand < LH_STIR) continue;
        told[i] = hand; say(DC_W_ST1, i | (val > hand ? DC_ST_UP : 0));
    }
}
/* ---- the knobs that nobody else needs (dc_own.h) ---- */
int dc_knobs_in(void) { return xrr_mic_knobs_in && xrr_mic_knob_get && xrr_fxeq_info && !xrr_mic_knobs_in() ? 0 : -1; }
static void own_look(void)
{
    static unsigned seen[OWN_KNOBS]; static float told[OWN_KNOBS]; xrr_mic_knob k; int lo, hi, off = 0;
    if (!xrr_mic_knob_get || !xrr_fxeq_info) return;
    const int taken = !xrr_fxeq_info(&lo, &hi, &off), decks = decks_now();
    D.in.mic = !off;
    for (int b = 0; b < OWN_KNOBS; b++) {
        const struct own_job j = own_job(decks < 3 ? 3 : decks, b); if (j.what != OWN_VOLUME || j.deck != 3 + D.n || xrr_mic_knob_get(b, &k)) continue;          /* each deck looks after its own */
        struct own_vol *const o = &DS.own_vol[j.deck - 3];
        if (o->hand < 0 && k.events) { o->hand = told[b] = k.v; seen[b] = k.events; if (o->val <= 0) own_shut(o); }          /* deck 3 has just come: where the hand left it, but only if a hand was there at all */
        if (k.events == seen[b]) continue;
        seen[b] = k.events;
        /* Keep the physical position, but never arm a volume for an empty,
         * loading or failed deck. A new song starts from the silent end. */
        const int loaded = D.in.x >= DC_X_STANDS;
        const int waits = own_turn(o, k.v, loaded && DS.fader == DC_F_KNOBS && off && !taken && !k.riser && !D.hear.how);
        if (!loaded) own_shut(o);
        if ((k.v - told[b] < LH_STIR && told[b] - k.v < LH_STIR) || !off || DS.fader != DC_F_KNOBS || D.in.x == DC_X_NONE) continue;
        told[b] = k.v;
        if (D.in.mode != DC_MIX && !D.teach.on) say(DC_W_ST_PHONES, 0);
        else if (waits) say(DC_W_K_LEFT, o->val > LH_DOWN ? 1 + (o->val > k.v) : 0);
        else if (D.h.why == DC_W_K_LEFT || D.h.why == DC_W_ST_PHONES) D.h.why = 0;
    }
}
void dc_left_look(void)
{
    own_look();
    static unsigned n; float hand[LH_N]; int on = wants(); const int s = D.n;
    const int cue = DS.fader == DC_F_KNOBS && hands();
    if (g_is == 1) {
        if (!s && n++ % 10 == 0) xrr_hold_alive();
        if (on != D.st.on) {
            if (D.st.on) xrr_hold_free(s);
            if (on && xrr_hold_these(s, on)) on = 0;         /* no sound was made yet: at the next look */
        } else for (int i = 0; i < LH_N; i++) if (on >> i & 1 && xrr_hold_state(s, i) != HOLD_HELD) { xrr_hold_these(s, on); break; }          /* this thread stood still for more than two seconds, so they were let go: or one fader would move two decks */
        for (int i = 0; i < LH_N; i++) hand[i] = xrr_hold_hand(s, i);
        for (int d = 0; d < 2; d++) { const float v = xrr_hold_value(d, HOLD_TRIM); D.trims[d] = (int16_t)(v >= 0 && v <= 1 ? v * 1000.f + .5f : -1); }
        if (on != D.st.on) {
            lh_take(&D.st, on, hand);
            xrr_log("DECKC the %s side is deck %d's, with its %s; FADER %d stands at %d, deck %d has %d, deck %d %d of 1000", s ? "right" : "left", on ? s + 3 : s + 1, on == LH_ALL ? "fader and knobs" : on ? "knobs" : "own fader and knobs", s + 1, (int)(hand[LH_FADER] * 1000.f), s + 1, (int)(xrr_hold_value(s, LH_FADER) * 1000.f), s + 3, (int)(D.st.c[LH_FADER].val * 1000.f));
        }
        int did = lh_look(&D.st, hand);
        if (did) { D.moved_at = D.in.ms; moved(did); }
        D.in.strip = D.st.on || cue;
        deck_one();
    } else D.in.strip = hands();
    dc_meter_look(D.in.strip && DS.fader != DC_F_KNOBS);
    lamp_look(s);                                     /* without a song it is dark: deck 1's CUE is not under this hand */
    const int to = D.in.give_to & 1; D.in.lent = 0; for (int x = 0; x < DS.ours; x++) D.in.lent |= (uint8_t)((dc_decks[x].st.on >> LH_FADER & 1) << x);          /* for the words */
    D.in.first_down = to < DS.ours && dc_decks[to].in.wait1 >> LH_FADER & 1;
}
/* The controls of its side are the player's again: nothing changes in the sound, and each goes to the hand once that moves it */
static void lets_go(int s) { if (g_is == 1) xrr_hold_ease(s); dc_decks[s].st.on = 0; dc_decks[s].in.strip = dc_decks[s].in.wait1 = 0; memset(dc_decks[s].back, 0, sizeof dc_decks[s].back); if (g_lamps == 1) lamp(s, 0); struct deckc *const was = dc_in_work; dc_in_work = &dc_decks[s]; dc_meter_look(0); dc_in_work = was; }
void dc_left_off(void)                           /* with the lock */
{
    struct deckc *const was = dc_in_work;
    for (int s = 0; s < DC_OURS; s++) { dc_in_work = &dc_decks[s]; lets_go(s); }
    dc_in_work = was;
}
void dc_left_off_four(void) { dc_lock(1); lets_go(1); dc_unlock(); }

/* ---- its EQ ---- */
/* With the volume on the crossfader or on a real fader, bass and highs are MIC EQ LOW and HI's, too (dc_eq.h), also while the hands are on deck 3: the
 * same values, with a meeting of their own. With the side's own channel they are the microphone's, FX EQ's and RISER's as ever. Only
 * read: the player gets every turn as ever, for the mic's own EQ */
static void mic(void)
{
    static const uint8_t IS[2] = { LH_LOW, LH_HI };
    float v[2], g[2], had[2]; unsigned n[2]; int lo, hi, off = 0, did; xrr_mic_knob k[2]; const int own = DS.fader == DC_F_KNOBS, one = DS.fader == DC_F_ONE || own;          /* as on a deck: all of the song from the start */
    const int mine = DS.fader == DC_F_ONE ? 0 : !own ? DC_EQ_LOW | DC_EQ_HIGH : own_knob(decks_now() < 3 ? 3 : decks_now(), 3 + D.n, OWN_BASS) == OWN_LOW ? DC_EQ_LOW : 0;
    if (!xrr_mic_knob_get || !xrr_fxeq_info || xrr_mic_knob_get(0, &k[0]) || xrr_mic_knob_get(1, &k[1])) { D.picks = -2; return; }
    int taken = !xrr_fxeq_info(&lo, &hi, &off) || k[0].riser;
    for (int b = 0; b < 2; b++) { v[b] = k[b].v; n[b] = k[b].events; }
    if (D.new_song && (one || D.eq.init)) {      /* who could not bring the bass in keeps it. On FADER 1 it is a deck as the others: all of the song */
        D.new_song = 0;
        if (!one) { dc_eq_song(&D.eq, off && !taken && (D.in.mode == DC_MIX || D.teach.on)); for (int b = 0; b < 2; b++) lh_set(&D.st, IS[b], D.eq.p[b].val); }
    }
    for (int b = 0; b < 2; b++) { if (D.eq.init && D.eq.p[b].val != D.st.c[IS[b]].val) { D.eq.p[b].val = D.st.c[IS[b]].val; D.eq.p[b].live = 0; } had[b] = D.eq.init ? D.eq.p[b].val : D.st.c[IS[b]].val; }
    did = dc_eq_step(&D.eq, v, n, off && !taken && !D.hear.how && D.in.x != DC_X_NONE ? mine : 0, g);
    for (int b = 0; b < 2; b++) if (D.eq.p[b].val != had[b]) lh_set(&D.st, IS[b], D.eq.p[b].val);
    D.picks = taken || !mine ? -2 : !off ? -1 : dc_eq_waits(&D.eq) & mine;
    for (int b = 0; b < 2; b++) D.knob[b] = n[b] ? (int)(v[b] * 1000.f) : -1;
    if (did) say(DC_W_EQ, did);
}
void dc_left_sound(void)
{
    static const uint8_t IS[4] = { LH_LOW, LH_MID, LH_HI, LH_TRIM }; float g[4]; int8_t *const to[4] = { &D.in.low, &D.in.mid, &D.in.high, &D.in.trim };
    mic();
    for (int i = 0; i < 4; i++) { g[i] = dc_eq_gain(D.st.c[IS[i]].val); *to[i] = (int8_t)((int)(g[i] * 100.f + 0.5f) - 100); }
    if (memcmp(g, D.eq_was, sizeof D.eq_was)) { memcpy(D.eq_was, g, sizeof D.eq_was); xd_eq(D.n, g[0], g[1], g[2]); }
    if (g[3] != D.trim) { D.trim = g[3]; dc_loud(D.loud); }
}
