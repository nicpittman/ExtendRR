/* dc_orders.c -- ExtendRR: what the DJ asks of an extra deck, done: PLAY, CUE, SYNC, a song, its place in the mix (deckc.c has the thread).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "deckc_int.h"
#include "dc_guard.h"
#include "deckc.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/stockui.h"
#include "../decks/xd_look.h"
#include "../decks/xd_need.h"
#include "../fxeq/fxeq.h"
#include "../../ask/deck3.h"
#include "dc_run.h"
#pragma weak xd_hop_slip                        /* the engine may be without it, as for dc_hop.c */

void dk_orders(const struct dc_do *o)
{
    if (o->volume_set) dc_loud(o->volume);
    if (o->tempo_set) xd_tempo(D.n, o->tempo);
    if (o->bend_set) xd_bend(D.n, o->bend);
    if (o->slip_set && (!xd_hop_slip || xd_hop_slip(D.n, o->slip) != XD_OK)) D.s.step = 0;          /* the song begins or ends there: by running faster or slower, then */
    if (o->seek_set && !D.busy.loops) xd_seek(D.n, o->seek);         /* it would end the emergency loop, which is on the beat as it is */
    if (o->play_set) xd_play(D.n, 1);
}
void dc_stand(int32_t pos, int move)
{
    if (D.busy.loops && !move) { move = 1; pos = D.x.pos; }           /* in the emergency loop the song itself waits at its end */
    D.held = 0; xd_play(D.n, 0); xd_bend(D.n, 0); D.s.st = DC_S_OFF;
    if (move) xd_seek(D.n, pos);
    dc_loud(1);
}
int32_t dk_late(int mt, int32_t tempo) { return mt && tempo ? (int32_t)((int64_t)TSM_MT_LATE * tempo / 100000) : 0; }
/* Where its sound goes: into the mix or to the place it asked for, and into the headphones while its CUE is on */
static void goes_to(int place)
{
    int to = place | (D.phones ? XD_PHONES : 0);
    if (to != D.sent && dk_mode != DC_OFF && !xd_out(D.n, to)) D.sent = to;
}
void dk_silent(void) { dc_cross_close(&D.xf); lh_shut(&D.st); own_shut(VOL3); D.in.pct = 0; xd_fader(D.n, 0); }          /* and its fader has to be at the silent end first */
void dk_out_of_mix(void) { D.sent = D.phones ? XD_PHONES : 0; xd_out(D.n, D.sent); }
/* Its volume, with a channel of its own: MIC EQ HI, FADER 1 or the crossfader. After a stop by the guard it is not sent into the mix again */
static float left_of_fade(void) { const long at = D.in.ms - D.fade_at; return at >= D.fade_ms ? 0 : (float)(D.fade_ms - at) / (float)D.fade_ms; }
void dk_crossfader(void)
{
    int ways = xd_ways_in(), thru = 0; float v = 0;
    D.in.own = !!(ways & XD_MIX) && D.in.mode == DC_MIX && !DS.stopped_at; D.in.right = DS.fader == DC_F_RIGHT; D.in.one = DS.fader == DC_F_ONE; D.in.knob = DS.fader == DC_F_KNOBS; D.in.decks = (uint8_t)(decks_now() > 3 ? 4 : 3);
    int where = dc_room_cross(&thru); const struct lh_ctl *const one = &D.st.c[LH_FADER];
    D.in.at = (int16_t)(where < 0 ? 0 : D.in.right ? 1000 - where : where);
    if (D.in.one) {
        if (!D.in.own && !D.teach.on) lh_shut(&D.st);        /* so it comes into the mix silent, and from the bottom */
        D.in.at = (int16_t)(one->hand > 0 ? one->hand * 1000.f : 0); D.in.fval = (int16_t)(one->val * 1000.f + 0.5f); v = lh_volume(one->val);
        if (D.teach.on) { D.teach_xf = lh_waits(&D.st, LH_FADER) ? DC_XF_LOCKED : DC_XF_OPEN; D.teach_pct = (int)(v * 100.f + 0.5f); }
        dc_cross_close(&D.xf);
    } else {
        lh_shut(&D.st);
    }
    if (D.in.knob) {
        if (!D.in.own && !D.teach.on) own_shut(VOL3);        /* the same: silent, and from the left end */
        D.in.at = (int16_t)(VOL3->hand > 0 ? VOL3->hand * 1000.f : 0); D.in.fval = (int16_t)(VOL3->val * 1000.f + 0.5f); v = lh_volume(VOL3->val);
        if (D.teach.on) { D.teach_xf = own_waits(VOL3) ? DC_XF_LOCKED : DC_XF_OPEN; D.teach_pct = (int)(v * 100.f + 0.5f); }
        dc_cross_close(&D.xf);
    }
    if (D.teach.on && !D.in.one && !D.in.knob) { float x; D.teach_xf = dc_cross_step(&D.txf, where, thru, D.in.right, &x); D.teach_pct = (int)(x * 100.f + 0.5f); }          /* only to be seen */
    if (!D.in.own && D.fade_ms && D.in.seat >= 0) dc_loud(left_of_fade());        /* under a real deck's fader, which is not ours to move */
    if (!D.in.own) { dc_cross_close(&D.xf); D.in.pct = D.in.held = 0; __atomic_store_n(&D.vol, 0, __ATOMIC_RELEASE); D.squeezed = 0; goes_to(D.place); return; }
    D.in.xf = (uint8_t)(D.in.one || D.in.knob ? (D.in.one ? lh_waits(&D.st, LH_FADER) : own_waits(VOL3)) ? DC_XF_LOCKED : DC_XF_OPEN : dc_cross_step(&D.xf, where, thru, D.in.right, &v));
    D.in.pct = (uint8_t)(v > 0 && v < 0.01f ? 1 : v * 100.f + 0.5f);
    if (xd_squeezed(D.n) < 700) D.squeezed = 100; else if (D.squeezed) D.squeezed--;                 /* a second */
    D.in.held = D.squeezed > 0;
    int vol = (int)(v * 1000.f + 0.5f); __atomic_store_n(&D.vol, v > 0 && !vol ? 1 : vol, __ATOMIC_RELEASE);
    if (D.fade_ms) v *= left_of_fade();          /* the guard's, or OFF: down over a beat */
    xd_fader(D.n, v * (float)dc_move_share() / 1000.f);        /* a real deck takes its song over: as far as that fader is up */
    goes_to(XD_MIX);
}
/* Why that deck cannot take the song now, enum dc_why; 0 = it can. *n: the deck that is named */
static int no_give(int d, int *n)
{
    *n = d + 1;
    if (D.in.mode == DC_MIX && !D.in.own) return DC_W_G_XF;
    if (D.in.x != DC_X_PLAYS || D.held || D.s.st == DC_S_COMING) { *n = D.in.x == DC_X_PLAYS && !D.held; return DC_W_G_PLAY; }
    if (D.in.d[d].plays) return DC_W_G_EMPTY;
    if (D.in.d[d].level > DC_DOWN) return DC_W_G_FADER;
    return dc_song_gone(D.song.kind, D.song.id) ? DC_W_G_STICK : 0;
}
static void give_ask(int d)                      /* SYNC held once: what cannot be is said now, else the question */
{
    int n, why = no_give(d, &n);
    if (!why) { D.h.give_deck = (int8_t)d; D.h.give_until = D.in.ms + DC_ASK_MS; }
    dc_answer(why ? why : DC_W_G_ASK, n);
}
/* Its song goes on on a real deck (dc_give.h): SYNC held twice. Held while it is on its way: called off */
void dk_give(int d)
{
    int say = 0, n = d + 1;
    if (D.in.loop == 2 && !dc_move_busy()) {     /* out of the loop first: a real deck has none of it */
        if (!D.give_at) { D.give_at = D.in.ms; D.give_to = d; dc_hop_do(DC_C_EXIT, 0, NULL); }
        return;
    }
    if (dc_move_busy()) {
        if (D.in.give != GV_GOES) { dc_move_off(); return; }
        say = DC_W_G_UP; n = D.in.give_to + 1;               /* the room hears that deck already: only its fader says how it goes on */
    } else if (!(say = no_give(d, &n))) {
        int rc = dc_move_begin(d, D.song.kind, D.song.id, D.x.tempo); say = rc == DC_G_RANGE ? DC_W_G_RANGE : rc ? DC_W_G_NOT : 0;
        if (!rc) xrr_log("DECKC deck %d gets song %u of deck %d: SYNC was held twice", d + 1, (unsigned)D.song.id, D.n + 3);
    }
    if (say) { dc_say_why(&D.h, &D.in, say, n); xrr_log("DECKC deck %d does not take the song: reason %d", d + 1, say); } else D.h.why = 0;
    D.key_at = D.in.ms;
}
void dk_giving(void)                         /* where it is, and what comes after it */
{
    if (D.give_at && (D.in.loop != 2 || D.in.ms - D.give_at > 3000)) { D.give_at = 0; if (D.in.loop == 2) dc_answer(DC_W_H_NOT, 0); else if (D.in.x == DC_X_PLAYS) dk_give(D.give_to); }
    int d, why, st = dc_move_now(&d, &why);
    D.in.give = (uint8_t)st; D.in.give_to = (uint8_t)d;
    if (st >= GV_LOADS && st < GV_DONE && D.give_n++ % 10 == 0) D.in.give_eq = D.vol ? (uint8_t)dc_room_knobs(d, D.in.low, D.in.high) : 0;
    if (st < GV_DONE || dc_move_busy()) return;
    if (st == GV_DONE) {                         /* deck 3 is empty: the left side is deck 1's again, whichever deck has the song. A hand on its way to PLAY 3 stops nothing */
        struct dc_cmd c = { DC_C_EJECT, 0 };
        dk_silent(); dk_obey(&c);
        D.h.side = -1; D.h.left = (int8_t)D.n; D.h.left_until = D.in.ms + DC_LEFT_MS;
    }
    static const uint8_t dk_watch[] = { [GV_W_LOAD] = DC_W_G_LOAD, [GV_W_TEMPO] = DC_W_G_RANGE, [GV_W_TAKEN] = DC_W_G_USED, [GV_W_OFF] = DC_W_G_OFF, [GV_W_MT] = DC_W_G_MT, [GV_W_SOON] = DC_W_G_SOON };
    dc_say_why(&D.h, &D.in, st == GV_DONE ? !dc_move_unheard() ? DC_W_G_HAS : dc_room_cue(d) == 0 ? DC_W_G_CUE : DC_W_G_QUIET : why >= 0 && why < (int)sizeof dk_watch && dk_watch[why] ? dk_watch[why] : DC_W_G_FAILED, d + 1);
    D.key_at = D.in.ms; D.in.give = 0; dc_move_seen();
}
/* The deck to be in sync with is the MASTER, never a guess by what plays: -1 = it stands or has no beats. Nobody is named: the only one that plays */
static int master_ref(void)
{
    int m = D.in.master, one = -1, n = 0;
    if (m >= 0) return DS.room[m].plays && DS.room[m].bpm ? m : -1;
    for (int d = 0; d < 2; d++) if (DS.room[d].plays && DS.room[d].bpm) { one = d; n++; }
    return n == 1 ? one : -1;
}
int dk_follows(void)                         /* enum dc_follow */
{
    int32_t t; int k2, m;
    if (D.x.state == XD_PLAYING) return D.s.st == DC_S_COMING ? DC_FW_WILL : D.s.st == DC_S_LOCKED ? DC_FW_IN : DC_FW_FREE;
    if ((D.x.state != XD_READY && D.x.state != XD_ENDED) || D.own > SY_START || (m = master_ref()) < 0) return DC_FW_FREE;
    return dc_sync_match(DS.room[m].bpm, D.x.bpm_x100, &t, &k2) ? DC_FW_FREE : DC_FW_WILL;
}
/* What the light of the SYNC button says (enum dc_sy); the rule is in dc_syrule.h */
int dk_sync_light(void)
{
    if (D.x.state < XD_READY) return DC_SY_OFF;
    int t = D.x.state == XD_PLAYING && D.s.st == DC_S_LOCKED && D.beats ? dc_sync_time(&D.s, &D.l, &D.g) : DC_T_NONE;
    const int l = sy_light(D.own, D.x.state != XD_PLAYING || D.held || D.s.st == DC_S_COMING, t);          /* COMING: it will begin on the beat */
    if (l != DC_SY_WAITS) D.sy_at = 0; else if (!D.sy_at) D.sy_at = D.in.ms;
    return l == DC_SY_WAITS && D.in.ms - D.sy_at < DC_BESIDE_MS ? DC_SY_ON : l;          /* right after PLAY, SYNC or a new MASTER it is on its way: a flash for half a second looked like a fault */
}
void dk_headphones(void) { D.in.cue = (uint8_t)(D.phones || (D.in.seat >= 0 && dc_room_cue(D.in.seat) == 1)); }
int dk_room_hears(void) { return D.in.own ? D.in.pct > 0 : D.in.seat >= 0 && D.in.d[D.in.seat].level > DC_DOWN; }
void dk_look(int64_t us)                     /* both songs, at one moment */
{
    const struct dc_room *r = D.ref >= 0 ? &DS.room[D.ref] : NULL; int32_t pos = 0;
    memset(&D.l, 0, sizeof D.l);
    D.l.us = us;
    D.l.moves = xd_where(D.n, &pos); D.l.pos = pos - dk_late(D.x.master_tempo, D.x.tempo);
    if (!r || !r->plays || r->song != D.ref_song || !r->bpm) return;
    D.l.room_bpm = r->bpm;
    D.l.room = !dc_room_beat(D.ref, r->mt ? r->tempo : 0, &D.l.room_q16, &D.l.room_bar);
}
void dk_choose_ref(void) { D.ref = master_ref(); D.ref_song = D.ref >= 0 ? DS.room[D.ref].song : 0; }
/* Why it cannot be in sync now, enum dc_why; 0 = it can. *n: the deck that is named */
static int no_sync(int *n)
{
    int32_t t; int k2, m = D.in.master;
    *n = (D.ref >= 0 ? D.ref : m) + 1;
    if (D.ref < 0) return m < 0 ? DC_W_M_NONE : !DS.room[m].plays ? DC_W_M_STANDS : DC_W_M_GRID;
    if (!D.x.bpm_x100) return DC_W_X_GRID;
    return dc_sync_match(DS.room[D.ref].bpm, D.x.bpm_x100, &t, &k2) ? DC_W_M_FAR : 0;
}
void dc_answer(int why, int n) { dc_say_why(&D.h, &D.in, why, n); D.key_at = D.in.ms; }
/* The tap that switches it off: the tempo it has stays, and the TEMPO slider moves it from there */
static void sync_off(void)
{
    D.own = SY_KEY; D.set = 0; D.in_at = 0;
    if (D.x.state == XD_PLAYING) { xd_tempo(D.n, D.x.tempo); dc_sync_tempo(&D.s, D.x.tempo); }
    dc_answer(DC_W_OWN, 0);
}
/* SYNC tapped and it was off: tempo and beat of the MASTER, at once. It stands: PLAY will do it */
static void sync_now(void)
{
    struct dc_do o; int n, why, rc = 0, ms = 0, beats = 0, was = DC_T_NONE;
    if (dc_move_busy()) return;                  /* a real deck takes it over at this moment, and is in time already */
    if (D.x.state == XD_PLAYING && D.s.st == DC_S_COMING) { dc_answer(DC_W_SYNCED, D.ref + 1); return; }
    if (sy_tap_ends(D.in.sy_player, dk_sync_light())) { sync_off(); return; }
    dk_choose_ref(); D.own = SY_ON;
    if (!(why = no_sync(&n)) && D.x.state == XD_PLAYING) {
        D.beats = dc_song_grid(D.n, &D.g); dk_look(xd_clock());
        if (D.beats && D.s.st != DC_S_OFF) was = dc_sync_beside(&D.s, &D.l, &D.g, &ms, &beats);
        if (!D.l.room) why = DC_W_M_GRID;
        else if ((rc = dc_sync_again(&D.s, &D.l, D.beats ? &D.g : NULL, D.x.bpm_x100, DC_A_STEP, &o)) < 0) why = DC_W_M_FAR;
        else dk_orders(&o);
    }
    dc_answer(why ? why : rc > 0 ? DC_W_X_BEATS : DC_W_SYNCED, why || D.x.state == XD_PLAYING ? n : -n);
    static const char *const NOT[] = { [DC_W_M_NONE] = "no MASTER", [DC_W_M_STANDS] = "the MASTER stands", [DC_W_M_GRID] = "the MASTER has no beats", [DC_W_M_FAR] = "the tempo is too far away", [DC_W_X_GRID] = "deck 3 has no beats" };
    if (why) xrr_log("DECKC SYNC: not possible with deck %d: %s", n, why < (int)(sizeof NOT / sizeof *NOT) && NOT[why] ? NOT[why] : "it cannot be read");
    else xrr_log("DECKC SYNC: %s deck %d, tempo %+d of 100000; before it %s, %+d ms and %+d beats from the MASTER's", rc > 0 ? "only the tempo of" : "with", n, (int)D.s.goal,
                 was == DC_T_IN ? "in time" : was == DC_T_BEAT ? "in time on another beat of the bar" : was == DC_T_TEMPO ? "at another tempo" : was == DC_T_NONE ? "standing" : "beside", ms, beats);
}
/* SYNC is on (until a hand takes the tempo) and it is not with the MASTER: another deck became it, it stopped and plays again, it has another song, or it
 * came later than deck 3. The player brings its own decks back by itself then, and so does this. What the room hears of deck 3 does not change its tempo
 * by more than NOTICED for that: the DJ may only be trying a song on the MASTER. Then the line says what to press. Only another MASTER while it was in
 * sync is always followed: in one step if the room hears that deck too, as the player's own decks with SYNC on do it (MEASURED on 30 December 2026:
 * deck 1 was there within 0.1 s, deck 3 took 8 s), else so that the room does not notice */
#define NOTICED  1000                            /* % x 1000 */
#define STEADY   300                             /* ms that a MASTER has to be there; heard in the room: longer than a hand on CUE tries a beat */
#define STEADY_ROOM 1500
void dk_follow_master(void)
{
    struct dc_do o; int m = master_ref(), rc, k2, soft = dk_room_hears(), passed; int32_t t = 0;
    if (D.s.st == DC_S_LOCKED && D.l.room) D.in_at = D.in.ms;
    passed = D.in.ms - D.in_at <= 2000 && m != D.ref;
    if (m < 0 || D.own || D.held || !D.beats || D.s.st == DC_S_COMING || (D.s.st == DC_S_LOCKED && m == D.ref) || dc_move_busy()) { D.next_at = 0; if (D.s.st == DC_S_LOCKED) D.asked = 0; return; }
    if (!D.next_at || D.next != m || D.next_song != DS.room[m].song) { D.next = m; D.next_song = DS.room[m].song; D.next_at = D.in.ms; return; }
    if (D.in.ms - D.next_at < (soft && !passed ? STEADY_ROOM : STEADY)) return;
    int far = dc_sync_match(DS.room[m].bpm, D.x.bpm_x100, &t, &k2), ask = !far && soft && !passed && (t - D.x.tempo > NOTICED || t - D.x.tempo < -NOTICED);
    if (far || ask) {
        if (D.asked != D.next_song) { D.asked = D.next_song; dc_answer(far ? DC_W_M_FAR : DC_W_TAP, m + 1); xrr_log("DECKC the MASTER is deck %d: %s", m + 1, far ? "too far away, it keeps its tempo" : "the room hears deck 3, so it waits for SYNC"); }
        D.in_at = 0;
        return;
    }
    D.asked = 0; D.next_at = 0; D.ref = m; D.ref_song = DS.room[m].song; dk_look(D.l.us);
    if (passed && D.in.d[m].level > DC_DOWN) soft = 0;          /* the room hears the new MASTER too: both beats at once for 8 s would be worse than one step */
    if ((rc = dc_sync_again(&D.s, &D.l, &D.g, D.x.bpm_x100, soft ? DC_A_SOFT : DC_A_STEP, &o)) < 0) return;          /* it cannot be read at this moment: in the next round */
    dk_orders(&o);
    dc_answer(DC_W_SYNCED, m + 1);
    xrr_log("DECKC the MASTER is deck %d now: deck 3 follows%s", m + 1, soft ? ", slowly, the room hears it" : "");
}
static int with_mt(int32_t t) { return D.mt_wish == DC_MT_AUTO ? (t >= MT_FROM || t <= -MT_FROM) && D.in.power == DC_P_ALL : D.mt_wish == DC_MT_ON; }
/* It stands: it gets the tempo that PLAY will give it now, and Master Tempo, so that both have settled and the sound is made at that
 * speed before the hand is on PLAY. Every 250 ms; a slider that still moves is waited for. The deck stopped again: as it was */
void dk_stands_ready(void)
{
    int32_t t = 0; int k2;
    if (D.x.state != XD_READY || D.s.st != DC_S_OFF || D.own > SY_START) return;       /* SYNC is off: the tempo is the DJ's */
    dk_choose_ref();
    if (D.ref >= 0 && !dc_sync_match(DS.room[D.ref].bpm, D.x.bpm_x100, &t, &k2)) { if (!D.set) D.by_hand = D.x.tempo; D.set = 1; }
    else if (D.set) { t = D.by_hand; D.set = 0; D.ready_was = t; }
    else return;
    if (t != D.ready_was) { D.ready_was = t; return; }
    int mt = with_mt(t);
    if (t == D.x.tempo && mt == D.x.master_tempo) return;
    xd_master_tempo(D.n, mt); xd_tempo(D.n, t); xd_seek(D.n, D.x.pos);
}
/* PLAY, as on decks 1 and 2: it is heard at once. QUANTIZE on: on the nearest beat of the MASTER, off: exactly from where it stands. Only the deck test
 * and "Show me how" wait for the bar. stands: its sound is made for this place */
static void start_playing(int stands)
{
    struct dc_do o; int n, why;
    int32_t from = D.x.state == XD_ENDED ? dc_cue_begin() : D.x.pos; int bar = D.hear.how || D.teach.on, beat = bar || dc_room_snap(D.n);
    const int off = !bar && D.own > SY_START;   /* SYNC is off, and stays it: it starts where it stands, in its own tempo */
    dk_choose_ref(); dk_look(xd_clock()); if (off) D.l.room = 0;
    D.beats = dc_song_grid(D.n, &D.g);
    struct bm_grid *g = D.beats && beat ? &D.g : NULL;
    int timed = bar ? dc_sync_start(&D.s, &D.l, g, D.x.bpm_x100, from, D.x.tempo, &o) : dc_sync_now(&D.s, &D.l, g, D.x.bpm_x100, from, D.x.tempo, stands && D.x.state == XD_READY, &o);
    int32_t t = o.tempo_set ? o.tempo : D.x.tempo;
    if (D.mt_wish == DC_MT_AUTO) xd_master_tempo(D.n, with_mt(t));
    D.from = from; D.set = 0; D.halted_at = 0; D.fade_ms = 0; D.own = off ? D.own : !beat && D.ref >= 0 ? SY_START : SY_ON; D.in_at = timed ? D.in.ms : 0; D.play_at = D.in.ms;
    dk_orders(&o);
    if (!timed && !off && (DS.room[0].plays || DS.room[1].plays) && ((why = no_sync(&n)) || !beat)) dc_answer(why ? why : DC_W_AT_ONCE, n);          /* it starts at once, and says why not in time */
    xrr_log("DECKC plays from %d ms, %s deck %d (%d ms on its beats), tempo %+d of 100000, Master Tempo %s", (int)(from / 44.1), timed ? bar ? "on the bar of" : "on the beat of" : off ? "SYNC is off; beside" : D.l.room && !no_sync(&n) ? "at the tempo of" : "by itself; beside",
            D.ref + 1, D.ref >= 0 ? (int)dc_room_offset(D.ref) : 0, (int)t, D.mt_wish == DC_MT_OFF ? "off" : D.mt_wish == DC_MT_ON ? "on" : t >= MT_FROM || t <= -MT_FROM ? "by itself" : "not needed");
}
static void goes_on(void)                        /* PLAY while CUE is held: it plays on from here, in time with the MASTER if it can */
{
    struct dc_do o; int n;
    D.held = 0; dk_choose_ref(); if (D.own < SY_SLIDER) D.own = SY_ON; D.beats = dc_song_grid(D.n, &D.g); dk_look(xd_clock());
    if (!D.own && dc_room_snap(D.n) && !no_sync(&n) && D.l.room && dc_sync_again(&D.s, &D.l, D.beats ? &D.g : NULL, D.x.bpm_x100, DC_A_STEP, &o) >= 0) dk_orders(&o);
    xrr_log("DECKC plays on from a held CUE");
}
int dc_load_song(void)                          /* the song in D.pick. 0 = it comes */
{
    struct xd_info a; int rc;
    memset(&a, 0, sizeof a);
    D.song = D.pick;
    a.kind = D.song.kind; a.id = D.song.id; a.bpm_x100 = D.song.bpm_x100;
    memcpy(a.title, D.song.title, sizeof a.title); memcpy(a.artist, D.song.artist, sizeof a.artist);
    dc_stand(0, 0); D.phones = 1; D.cue_at = 0; memset(&D.full, 0, sizeof D.full); D.mt_wish = DC_MT_AUTO; dc_cue_new(); D.beats = 0; D.set = 0; D.halted_at = 0; D.fade_ms = 0; if (D.own != SY_KEY) D.own = SY_ON;
    xd_tempo(D.n, 0); xd_master_tempo(D.n, 0);
    if ((rc = xd_load_song(D.n, D.song.path, &a))) { xrr_log("DECKC song %u: not taken (%d)", (unsigned)D.song.id, rc); return -1; }
    D.x.state = XD_LOADING; D.in.x = DC_X_LOADS;                             /* at once: a pad of the same moment is not for the old song */
    D.asked_at = xrr_now_ms();
    dc_song_read(D.n, &D.song, xd_decks_need);
    dk_count_shown();
    xrr_log("DECKC song %u of USB%d comes, side %d", (unsigned)D.song.id, D.song.kind - 1, D.h.side + 1);
    return 0;
}
static int needs_song(int op) { return op == DC_C_PLAY || op == DC_C_CUE || op == DC_C_JOG || op == DC_C_SYNC || (op >= DC_C_HOT && op != DC_C_SEARCH && op != DC_C_CUE_UP && op != DC_C_PHONES); }
void dk_obey(const struct dc_cmd *c)
{
    if (c->op != DC_C_JOG) dk_whose();
    if (D.x.state < XD_READY && needs_song(c->op) && !(c->op == DC_C_SLIP && !c->v)) { if (c->op != DC_C_JOG) dc_answer(D.x.state == XD_LOADING ? DC_W_LOADS : DC_W_NO_SONG, 0); return; }          /* it was pressed for the song that has just gone */
    int32_t t;
    if (dc_busy_key(c)) return;
    if (dc_cue_do(c->op, c->v)) return;
    switch (c->op) {
    case DC_C_LOAD:
        if ((t = xd_mem_left_mb()) >= 0 && t < DC_LOW_MB) { dc_answer(DC_W_LOW_MEM, 0); xrr_log("DECKC no new song: %d MB left", (int)t); break; }          /* the one that is there stays */
        DS.used = 1;
        dc_back_load(); D.new_song = 1; lh_song(&D.st); if (D.in.knob && D.eq.p[OWN_LOW].live && !D.eq.p[OWN_LOW].away) lh_set(&D.st, LH_LOW, D.eq.p[OWN_LOW].val); dk_silent(); dc_load_song(); break;
    case DC_C_PLAY:
        if (D.held) { goes_on(); break; }
        if (D.x.state != XD_PLAYING && D.halted_at && DS.ours > 1 && D.in.power == DC_P_NONE) { dc_answer(DC_W_POWER, D.in.view); break; }          /* it was paused, and there is still no room */
        if (D.x.state != XD_PLAYING) { start_playing(1); break; }
        dc_stand(D.from, D.s.st == DC_S_COMING);     /* still unheard: as if it had not been pressed */
        break;
    case DC_C_EJECT: dc_back_drop(); xrr_log("DECKC the song is taken off"); D.halted_at = 0; dc_stand(0, 0); xd_eject(D.n); D.x.state = XD_EMPTY; D.in.x = DC_X_NONE; dc_song_drop(D.n); D.beats = dc_song_grid(D.n, &D.g); break;          /* none: its own copy goes, too */
    case DC_C_MT:
        D.x.master_tempo = !D.x.master_tempo; D.mt_wish = D.x.master_tempo ? DC_MT_ON : DC_MT_OFF; xd_master_tempo(D.n, D.x.master_tempo);
        xrr_log("MASTER_TEMPO deck %d: %s", D.n + 3, D.x.master_tempo ? "on" : "off");               /* as decks 1 and 2: src/core/xrr_mt.c */
        break;
    case DC_C_TEMPO:
        t = D.x.tempo + c->v * SLIDER; t = t > 20000 ? 20000 : t < -20000 ? -20000 : t; D.set = 0;
        if (D.own < SY_SLIDER) D.own = D.in.sy_player && D.x.state == XD_PLAYING ? SY_SLIDER : SY_START;
        xd_tempo(D.n, t); dc_sync_tempo(&D.s, t); D.x.tempo = t;
        break;
    case DC_C_JOG:
        if (D.x.state == XD_PLAYING) { dc_sync_push(&D.s, c->v); break; }
        t = D.x.pos + (int32_t)((int64_t)c->v * 441 / 10000); if (t < 0) t = 0; if (D.x.len && t > (int32_t)D.x.len - XD_RATE) t = (int32_t)D.x.len - XD_RATE;
        xd_seek(D.n, t); D.x.pos = t;
        break;
    case DC_C_GIVE: dk_give(c->v); break;
    case DC_C_GIVE_ASK: give_ask(c->v); break;
    case DC_C_SYNC: sync_now(); break;
    case DC_C_MIXER:                             /* over the decks, not over a list, the menu or a warning */
        if (DS.mixer) DS.mixer = 0;
        else if (dc_covered()) xrr_log("DECKC the mixer does not open: a box has the screen");
        else if (!D.teach.on && !(xrr_page_open && xrr_page_open()) && rrp_computer_mode() != 1 && rrp_stock_message() <= 0 && (D.in.view || !rrp_stock_elsewhere())) DS.mixer = 1;
        break;
    case DC_C_HOT: case DC_C_LOOP: case DC_C_JUMP: case DC_C_IN: case DC_C_OUT: case DC_C_EXIT: case DC_C_SIZE: case DC_C_UNCUE: case DC_C_SLIP: {
        int why = dc_hop_do(c->op, c->v, &t);
        if (why == 1) { xd_seek(D.n, t); D.x.pos = D.cue = t; D.x.state = XD_READY; start_playing(0); }          /* a hot cue of a deck that stands or has ended: from there, as with PLAY */
        else if (why) dc_answer(why, c->op == DC_C_HOT || c->op == DC_C_UNCUE ? c->v : 0);
        break;
    }
    case DC_C_PLACE: D.place = c->v == 0 ? XD_DECK1 : c->v == 1 ? XD_DECK2 : 0; if (!D.in.own) goes_to(D.place); break;
    case DC_C_PHONES:                            /* the channel whose place it has keeps its own CUE */
        D.phones = !D.phones; D.cue_at = D.in.ms; hd_cue_press(&D.full); goes_to(D.in.own ? XD_MIX : D.place); dk_headphones();
        dc_answer(D.phones ? DC_W_CUE_ON : D.in.cue ? DC_W_CUE_CH : DC_W_CUE_OFF, D.phones || !D.in.cue ? dk_room_hears() : D.in.seat + 1);
        xrr_log("DECKC headphones CUE %s", D.phones ? "on" : "off");
        break;
    default: break;
    }
}
