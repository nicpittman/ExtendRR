/* dc_turn.c -- ExtendRR, deck C: the jog wheel, from the player's keys to the engine. The rule is in dc_wheel.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The key thread gives its order to the engine at once (one word, no wait): 10 ms later would be felt under the hand. VINYL, its two times and
 * JOG ADJUST are the player's for deck 1, whose side this is. They are read, never changed.
 */
#include "deckc_int.h"
#include "../jog/jog.h"
#include "../slip/slip.h"
#pragma weak xd_wheel                            /* the engine, or one of the two mods, may not be there */
#pragma weak xd_wheel_leads
#pragma weak xd_wheel_look
#pragma weak xrr_jog_vinyl
#pragma weak xrr_jog_adjust
#pragma weak xrr_deck_info
#pragma weak xrr_vsa_ms

static struct { int vinyl, stop_ms, start_ms, adjust; long since, said; int led; } T_[DC_OURS] = { { .vinyl = -1 }, { .vinyl = -1 } };
#define T T_[D.n]

static struct dc_wheel_in now(void)
{
    int plays = xd_wheel && D.x.state == XD_PLAYING && !D.held && D.s.st != DC_S_COMING && !D.in.give && !D.busy.loops && D.h.side >= 0;          /* in the emergency loop there is no song under the hand: it asks for it */
    return (struct dc_wheel_in){ xrr_now_ms(), T.vinyl == 1, plays, T.stop_ms, T.start_ms, T.adjust, 1.f + (float)D.x.tempo / 100000.f };
}
static void order(const struct dc_wheel_do *o) { if (o->set) xd_wheel(D.n, o->on, o->speed, o->ms); }
static void settings(void)
{
    xrr_deckset s; int ms = 0, v = xrr_jog_vinyl ? xrr_jog_vinyl(D.n) : -1;
    if (v >= 0 && T.vinyl >= 0 && v != T.vinyl && D.h.side >= 0) dc_answer(DC_W_VINYL, v);
    T.vinyl = v; T.adjust = xrr_jog_adjust ? xrr_jog_adjust() : 0;
    int ok = xrr_deck_info && xrr_vsa_ms && !xrr_deck_info(&s) && s.vsa[D.n] >= 0 && (ms = xrr_vsa_ms(s.vsa[D.n])) > 0;
    T.stop_ms = ok && s.mode != 2 ? ms : 0; T.start_ms = ok && s.mode != 1 ? ms : 0;          /* TOUCH & RELEASE, TOUCH, RELEASE */
}
void dc_turn_new(void) { memset(&D.wheel, 0, sizeof D.wheel); T.led = 0; settings(); }
void dc_turn_touch(int down)
{
    struct dc_wheel_in i = now(); struct dc_wheel_do o;
    if (down && T.vinyl == 1) dc_busy_hand();
    dc_wheel_touch(&D.wheel, &i, down, &o); order(&o);
}
int32_t dc_turn(float speed, int64_t us)
{
    struct dc_wheel_in i = now(); struct dc_wheel_do o;
    if (D.x.state != XD_PLAYING) return (int32_t)(speed * (float)us);
    if (dc_wheel_turn(&D.wheel, &i, speed, &o)) { order(&o); return 0; }
    return (int32_t)(dc_wheel_nudge(speed) * (float)us);
}
int dc_turn_hand(void) { return D.wheel.st != DC_WL_OFF; }
int dc_turn_look(unsigned n)
{
    if (n % 4 == 0) settings();
    struct dc_wheel_in i = now(); struct dc_wheel_do o; int was = D.wheel.st;
    if (D.h.side < 0) D.wheel.down = 0;          /* the hands went to another deck */
    dc_wheel_look(&D.wheel, &i, &o); order(&o);
    if (was != DC_WL_OFF && D.wheel.st == DC_WL_OFF && !o.set && xd_wheel) xd_wheel(D.n, 0, 0, T.start_ms);
    int leads = xd_wheel_leads && D.x.state == XD_PLAYING && xd_wheel_leads(D.n), over = T.led && !leads;
    if (leads && !T.led) { T.since = i.ms; xd_bend(D.n, 0); D.s.bend = 0; D.s.shift_us = 0; }
    T.led = leads;
    if (over && i.ms - T.said > 1000) {
        uint32_t missing = 0; int ahead = 0; if (xd_wheel_look) xd_wheel_look(D.n, &missing, &ahead); T.said = i.ms;
        xrr_log("DECKC the wheel led for %d ms: %u blocks not there since the song came, %d kept ahead; TOUCH %d ms, RELEASE %d ms, JOG ADJUST %d", (int)(i.ms - T.since), (unsigned)missing, ahead, T.stop_ms, T.start_ms, T.adjust);
    }
    return leads ? DC_TURN_LEADS : over && D.x.state == XD_PLAYING ? DC_TURN_OVER : DC_TURN_NOT;
}
