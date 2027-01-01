/* dc_relief.c -- ExtendRR: the player is short of time or memory: what an extra deck gives up, step by step (deckc.c, GUARD; the steps: dc_ladder.h).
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
#include "../decks/xd_need.h"
#include "../fxeq/fxeq.h"
#include "../sound/sound.h"
#include "../../ask/deck3.h"
#include "dc_run.h"
#pragma weak xd_hold_less                       /* the engine may be without it */

XRR_MAY_LACK(xrr_sound_stops);     /* src/mods/sound: how often the output was started again */
XRR_MAY_LACK(xrr_keep_state);       /* src/mods/keep: 1 = a part of its song is in memory, so Song rescue may be copying the rest */

/* ---- the guard ---- */
static void silence(void) { xd_play(D.n, 0); dk_out_of_mix(); }
void dk_stop_it(const char *why)
{
    if (DS.stopped_at) return;
    if (xrr_deckc_stock_cancel) xrr_deckc_stock_cancel();
    dk_each(silence);
    snprintf(DS.stopped, sizeof DS.stopped, "%s", why); DS.stopped_at = xrr_now_ms();
    dk_mode = DC_OFF;                             /* routing still belongs to the initialized module; no LOAD may fall through */
    xrr_log("DECKC STOPPED: %s", why);
}
/* The guard stops the song. Deck C stays on, and so its keys: SHIFT + LOAD does not go to deck 1 or 2. It is out of the master at once, and
 * after that the crossfader has to go to its silent end first, as after a new song */
void dk_halted(void) { D.fade_ms = 0; dk_out_of_mix(); dc_stand(D.from, D.s.st == DC_S_COMING); dk_silent(); }          /* at the place where it is */
static void halt(const char *why, int fade_ms)
{
    dk_whose();
    if (dc_move_busy()) dc_move_off();
    if (fade_ms) { D.fade_at = D.in.ms; D.fade_ms = fade_ms; }               /* the room hears it: step_deck() stops it at the end of that */
    else dk_halted();
    snprintf(D.halted, sizeof D.halted, "%s", why); D.halted_at = D.key_at = D.in.ms;
    xrr_log("DECKC STOPPED: %s. It stays on, PLAY starts it again", why);
}
static int has_song(void) { return D.in.x != DC_X_NONE; }
int dk_sounds(void) { return D.x.state == XD_PLAYING && dk_room_hears(); }
/* OFF in the menu, also while songs play: the buttons, the lights and the pictures are the player's at once, what the room hears goes down over a beat,
 * and then all of ours is silent. Both threads come here, whichever sees it first: in test16 the poll thread stood still, and OFF did nothing at all */
#define OUT_MS   500
#define OUT_MOST 1000                            /* later than this it is cut: the thread that fades does not run */
static void out_begins(void)
{
    if (dc_move_busy()) dc_move_off();
    D.h.side = D.side = -1; D.h.n = 0;
    if (dk_sounds() && !D.fade_ms) { D.fade_at = D.in.ms; D.fade_ms = OUT_MS; }
}
static int out_fades(void) { return D.fade_ms != 0; }
static void out_ends(void) { xd_out(D.n, XD_NOWHERE); xd_play(D.n, 0); D.sent = -1; D.fade_ms = 0; D.held = 0; D.s.st = DC_S_OFF; dk_silent(); }
int dk_ends(void)                            /* with the lock. 1 = quiet */
{
    const long now = xrr_now_ms();
    if (dk_mode == DC_OFF) { if (xrr_deckc_stock_cancel) xrr_deckc_stock_cancel(); return 1; }
    if (!DS.out_at) { if (xrr_deckc_stock_cancel) xrr_deckc_stock_cancel(); dk_each(out_begins); dc_left_off(); DS.mixer = 0; DS.out_at = now ? now : 1; xrr_log("DECKC switched off: %s", dk_any(out_fades) ? "what the room hears is faded out" : "the room hears nothing of it"); }
    if (dk_any(out_fades) && now - DS.out_at < OUT_MOST) return 0;
    dk_each(out_ends); dk_mode = DC_OFF; dk_choose_decks(2); DS.wish.on = 0; if (xrr_deckc_stock_cancel) xrr_deckc_stock_cancel();
    return 1;
}
int dk_is_off(void)                          /* the setting says so, and nobody else wants the extra decks */
{
    char v[16] = "";
    return !D3.hear.how && !D3.teach.on && !xrr_cfg_on("deckc_teach", 0) && !(xrr_cfg("deckc", v, sizeof v) && (!strcmp(v, "mix") || !strcmp(v, "headphones")));
}
void dk_costs(long now)
{
    struct xd_power p; int least = 1000;
    xd_power_tick(now); xd_power(&p);
    if (p.seconds != dk_watch.seconds) {
        dk_watch.seconds = p.seconds; dk_watch.costs = p.costs; if (p.seconds) DS.measured++;
        for (int i = RECENT - 1; i; i--) dk_watch.left[i] = dk_watch.left[i - 1];
        dk_watch.left[0] = dk_left >= 0 ? dk_left : p.left;
        const int song = dk_any(has_song); dk_watch.full = dk_watch.left[0] - (song ? p.costs : 0) < DC_TOO_FULL ? dk_watch.full + 1 : 0;
        if (song && p.seconds % 10 == 0) xrr_log("DECKC cost, thousandths of a core: reading %d, decoding %d, working ahead %d, Master Tempo %d, in the audio thread %d, all %d on cpu1; idle: cpu0 %d, cpu1 %d; views and library on cpu1 %d", p.cost[XD_C_READ], p.cost[XD_C_DECODE],
                p.cost[XD_C_AHEAD], p.cost[XD_C_TEMPO], p.cost[XD_C_AUDIO], p.costs, p.idle[0], p.idle[1], p.back);
    }
    for (int i = 0; i < RECENT && i < DS.measured; i++) if (dk_watch.left[i] < least) least = dk_watch.left[i];
    for (int x = DS.ours; x-- > 0; ) {                   /* deck 4 gives it up first; deck 3 is in work at the end */
    dc_in_work = &dc_decks[x];
    D.in.power = !DS.measured || least < DC_NEED ? DC_P_NONE : least < DC_NEED_MT ? DC_P_PLAIN : DC_P_ALL;
    if ((dk_watch.full >= 3 || dk_watch.g.few >= DC_FEW) && !D.busy.loops && D.x.master_tempo && D.x.tempo && D.in.x == DC_X_PLAYS && !dk_room_hears()) {
        xrr_log("DECKC Master Tempo off: the processor is full: %d of 1000 left in the last second, %d of it deck 3's, for %d s; %d looks with too few blocks ready, %d of %u at the last one; %d ms after PLAY", dk_watch.left[0], p.costs, dk_watch.full, dk_watch.g.few, dk_watch.least, XD_AHEAD, (int)(D.in.ms - D.play_at));
        dk_watch.full = dk_watch.g.few = 0; D.mt_wish = DC_MT_OFF; xd_master_tempo(D.n, 0);
        dc_say_why(&D.h, &D.in, DC_W_MT_POWER, 0);
    }
    }
}
/* The song of the deck in work goes; LOAD brings it back */
static void unload(const char *why)
{
    dk_whose(); struct dc_cmd c = { DC_C_EJECT, 0 };
    dk_silent(); dk_obey(&c);
    snprintf(D.halted, sizeof D.halted, "DECK %d UNLOADED TO SAVE %s", D.n + 3, why); D.halted_at = D.key_at = D.in.ms;
}
static struct dl_deck about(void)                /* the deck in work, for the ladder. Every new song is in the headphones: of one that stands only the DJ's own CUE counts */
{
    const int runs = D.x.state == XD_PLAYING && !D.fade_ms, up = dk_room_hears(), t = D.x.tempo;
    return (struct dl_deck){ .song = D.in.x > DC_X_FAILED, .plays = runs, .heard = runs && up, .up = up, .phones = D.phones && (runs || D.cue_at), .hand = D.h.side >= 0, .loops = D.busy.loops, .cannot = dc_busy_cannot() != 0,
        .plain = D.x.master_tempo && t && (!up || (t <= DL_SAME && t >= -DL_SAME)), .touched = D.key_at };
}
/* The song for the deck in work does not fit. If the other one of ours stands and nobody needs it, it makes room, and the song comes once more. Not a
 * third time: then there is nothing left to go */
void dk_make_room(void)
{
    const int n = D.n; struct dl once = { 0 }; struct dl_in in = { .ms = D.in.ms, .what = DL_MEMORY };
    if (DS.ours < 2 || D.x.why != XD_W_MEMORY) return;
    dc_in_work = &dc_decks[!n]; in.d[!n] = about(); const int idle = dl_step(&once, &in, DL_MUCH, 0).step == DL_UNLOAD;
    if (idle) { xrr_log("DECKC no memory for the song of deck %d, %d MB left: deck %d stands and nobody needs it, it is unloaded", n + 3, xd_mem_left_mb(), 4 - n); unload("MEMORY"); }
    dc_in_work = &dc_decks[n];
    if (idle) { DS.wish.song = D.song; DS.wish.n = n; DS.wish.after = 1; DS.wish.at = D.in.ms; DS.wish.on = 1; }
}
static struct { uint32_t missing, late; int begins; } g_start[DC_OURS];
static int copies(void) { return xrr_keep_state && (xrr_keep_state(0) == 1 || xrr_keep_state(1) == 1); }
static volatile long g_short_to;                 /* until then what nobody hears waits */
int xrr_deckc_short(void) { const long to = g_short_to; return to && xrr_now_ms() < to; }
static void less(void) { if (xd_hold_less) xd_hold_less(D.n); }
static int runs(void) { return D.x.state == XD_PLAYING && !D.busy.loops; }
/* One step of the ladder. -> 0 = it could not be done: the deck has no loop to go into */
int dk_act(const struct dl_do *o, const char *why, int fade_ms)
{
    char t[52]; int ok = 1;
    dc_in_work = &dc_decks[o->deck < 0 ? 0 : o->deck];
    switch (o->step) {
    case DL_WAITS: g_short_to = D.in.ms + 60000; dc_in_work = &dc_decks[DS.last]; dc_answer(DC_W_WAITS, 0); break;
    case DL_WARN: D.key_at = D.in.ms; break;     /* so the line is there on every screen; guard() says it */
    case DL_PLAIN: D.mt_wish = DC_MT_OFF; xd_master_tempo(D.n, 0); dc_answer(DC_W_MT_POWER, 0); break;
    case DL_LOOP: {
        int n = 0; for (int x = 0; x < DS.ours; x++) { dc_in_work = &dc_decks[x]; n += runs(); }
        dc_in_work = &dc_decks[o->deck]; g_short_to = D.in.ms + 60000;
        if (D.in.give && dc_move_busy()) dc_move_off();
        ok = !dc_busy_loop(why, n ? dk_watch.costs / n : dk_watch.costs); break;
    }
    case DL_UNLOAD: unload("MEMORY"); break;
    case DL_LESS: dk_each(less); break;
    case DL_PAUSE: snprintf(t, sizeof t, "DECK %d PAUSED: TOO MUCH AT ONCE", D.n + 3); D.busy.end = "and then it was paused"; halt(t, fade_ms); break;
    case DL_ON: dc_busy_ends(1); break;
    case DL_STAY: dc_busy_ends(0); break;
    default: break;
    }
    dc_in_work = &dc_decks[0];
    return ok;
}
static void named(int deck, int what) { for (int x = 0; x < DC_OURS; x++) dc_decks[x].busy.warned = (uint8_t)(x == deck && !dc_decks[x].busy.loops ? what : 0); }
static const char *const STEP[] = { "nothing", "copying waits", "a warning", "Master Tempo off", "the emergency loop", "it is unloaded", "what the loops keep is halved", "it is paused", "it continues at the end of the round", "it stays in the loop" };
void dk_guard(void)                          /* one look for both: the engine tells it once */
{
    struct xd_diag d; struct xd_real r[2]; char t[52]; const int mb = xd_mem_left_mb(), low = mb >= 0 && mb < DC_LOW_MB; int song = 0, back = 0, left = dk_watch.left[0];
    xd_look(&d); dk_watch.least = (int)d.least;
    for (int x = DS.ours; x-- > 0; ) {
        dc_in_work = &dc_decks[x]; g_start[x].missing += d.unheard; g_start[x].late += DS.ours > 1 ? d.late_of[x] : d.late; song |= D.in.x > DC_X_FAILED;
        if (D.x.state != XD_PLAYING || D.s.st == DC_S_COMING) g_start[x].begins = 1;
        else if (g_start[x].begins) { g_start[x].begins = 0; dk_whose(); xrr_log("DECKC start: %u blocks not there before it was heard (no fault), %u after", (unsigned)g_start[x].missing, (unsigned)g_start[x].late); }
        if (!g_start[x].begins || D.x.state != XD_PLAYING) g_start[x].missing = g_start[x].late = 0;
        if (D.busy.loops && D.busy.brings > back) back = D.busy.brings;
    }
    xd_real_deck(0, &r[0]); xd_real_deck(1, &r[1]);
    static struct dc_hole hole; static int forgave; uint32_t back_ms = 0, hole_ms = 0; const unsigned stops = xrr_sound_stops ? xrr_sound_stops(&back_ms, &hole_ms) : 0;
    if (dc_hole(&hole, stops, back_ms, (uint32_t)xrr_now_ms())) {
        if (d.gap_us > (uint32_t)dk_gap_us && !forgave) {
            forgave = 1;
            xrr_log("DECKC a gap of %u us, the sound was started again (%u ms): not the fault of Decks 3 and 4, they go on", (unsigned)d.gap_us, (unsigned)hole_ms);
        }
        d.gap_us = d.gaps[1] = d.late = d.late_of[0] = d.late_of[1] = 0;
    } else forgave = 0;
    const int now = dc_guard(&dk_watch.g, song, &d, r, mb, (uint32_t)dk_gap_us, t, sizeof t), bad = now ? DL_MUCH : dc_guard_near(&dk_watch.g) ? DL_NEAR : dk_watch.full >= 3 ? DL_FULL : DL_CALM;
    for (int i = 1; i < 3 && i < DS.measured; i++) if (dk_watch.left[i] < left) left = dk_watch.left[i];
    static struct dl l; struct dl_do o = { DL_NOTHING, -1, 0 };
    struct dl_in in = { .ms = D.in.ms, .what = low ? DL_MEMORY : DL_POWER, .urgent = now > 1, .room = left - dk_watch.costs - back >= DC_TOO_FULL, .bpm = D.in.master >= 0 ? DS.room[D.in.master & 1].bpm : 0 };
    for (int x = 0; x < DS.ours; x++) { dc_in_work = &dc_decks[x]; in.d[x] = about(); D.busy.short_of = !in.room; }
    dc_in_work = &dc_decks[0];
    const int only = DS.ours < 2, test = only && (D.hear.how || D.teach.on);
    /* the deck test's, "Show me how", or a song that only stands: off, as ever */
    if (only && now && (test || (D.x.state != XD_PLAYING && !low))) { if (!D.halted_at || D.in.ms - D.halted_at > 1000) dk_stop_it(t); return; }
    for (int tries = 0; tries < 3; tries++) {
        o = dl_step(&l, &in, bad, !only && !low && copies() && !xrr_deckc_short());
        if (o.step == DL_NOTHING) break;
        if (o.step == DL_PAUSE && only && D.in.seat >= 0) { dk_stop_it(t); return; }                 /* a place in the mixer under a real fader */
        xrr_log("DECKC %s: %s. Deck %d: %s, over %d ms; %d of 1000 left on cpu1, all of ours cost %d, %u late, longest time between two blocks %u us, %d of %u blocks ready, %d MB left", bad == DL_CALM ? "all is well" : bad == DL_FULL ? "the processor is full" : bad == DL_NEAR ? "close to a gap" : "too much at once",
                now ? t : bad == DL_NEAR ? "few blocks are ready" : "no gap", o.deck + 3, STEP[o.step], o.fade_ms, dk_watch.left[0], dk_watch.costs, (unsigned)d.late, (unsigned)d.gap_us, dk_watch.least, XD_AHEAD, mb);
        if (dk_act(&o, now ? t : "few blocks were ready", o.fade_ms)) break;
        in.d[o.deck].cannot = 1; l.at = 0;       /* the other one, then */
    }
    named(l.warned ? l.named : -1, l.warned);
    if (o.step == DL_NOTHING) {
        const int waits = l.at && in.ms - l.at < DL_SEE_MS;
        if (now && !waits && !in.d[0].plays && !in.d[1].plays && (low || in.urgent)) dk_stop_it(t);         /* nothing of ours plays, and still: the engine itself goes */
        if (bad > DL_FULL && waits) memset(&dk_watch.g, 0, sizeof dk_watch.g);          /* what was before the last step, and while it took effect, is no word against the next deck */
    } else if (bad > DL_FULL) memset(&dk_watch.g, 0, sizeof dk_watch.g);        /* it is looked at anew */
}
