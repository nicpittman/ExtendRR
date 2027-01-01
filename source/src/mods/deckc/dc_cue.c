/* dc_cue.c -- ExtendRR, deck 3: CUE, AUTO CUE, TRACK SEARCH, SEARCH and the memory cues, as on decks 1 and 2.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * CUE while it plays: back to the cue point, and it stands. Standing somewhere else: the cue point is here now. Standing on it: it plays as long as
 * the button is held, and PLAY meanwhile lets it go on. A new song gets its first cue point from the player's own AUTO CUE of deck 1 and its AUTO CUE
 * LEVEL: the first memory cue, or the first sound that loud. With song_start = beat or bar the first beat or bar there instead, and also while AUTO
 * CUE is off (../songstart, the same rule as on decks 1 and 2). TRACK SEARCH back: to the start of the song. CALL, while it stands: the memory cue before
 * or after this place, which is the cue point then. SEARCH held: through the song; while it plays by whole bars, so that it stays in time.
 *
 * Everything here runs on the thread that keeps it in time, with the lock.
 */
#include <math.h>
#include "deckc_int.h"
#include "../decks/xd_look.h"
#include "../songstart/songstart.h"
#pragma weak xrr_songstart
#pragma weak ss_pick
#pragma weak xd_hop_beats                        /* the engine may be without them, as for dc_hop.c */
#pragma weak xd_first_sound
#define NEAR DC_CUE_NEAR
#define BAR_MS 250                               /* SEARCH while it plays: a bar on or back so often */
#define STEP_MS 60                               /* and while it stands a new place so often */
#define LOOK XD_RATE                             /* so much of the song is looked through in one round of 10 ms */
#define FIRST_DB (-60)                           /* the player's own level when it is at MEMORY and the song has none */

static struct { int fresh, level, how; int32_t at, begin; long since; } A_[DC_OURS];    /* a song that nobody has touched yet; how far it was looked through; where TRACK SEARCH back goes */
#define A A_[D.n]

void dc_cue_new(void) { A.fresh = 1; A.how = xrr_songstart && ss_pick ? xrr_songstart() : SS_STOCK; A.level = dc_room_autocue(); if (!A.level && A.how) A.level = dc_room_cuelevel(); A.at = A.begin = 0; A.since = 0; D.cue = 0; D.held = 0; }
int32_t dc_cue_begin(void) { return A.begin; }
int dc_cue_is(int32_t *begin) { *begin = A.begin; return A.fresh; }
void dc_cue_back(int32_t cue, int32_t begin) { A.fresh = 0; A.begin = begin; D.cue = cue; }
static void goes(int32_t at) { D.cue = at; xd_seek(D.n, at); D.x.pos = at; }
static int memories(int32_t *at)
{
    pthread_mutex_lock(&dc_about_m); int n = dc_about[D.n].nmem; memcpy(at, dc_about[D.n].mem, sizeof dc_about[D.n].mem); pthread_mutex_unlock(&dc_about_m);
    return n;
}
static int32_t on_beat(int32_t sound)            /* -1 = none near it */
{
    if (!A.how) return -1;
    D.beats = dc_song_grid(D.n, &D.g);
    return D.beats ? ss_pick(&D.g, sound, (int32_t)D.x.len, A.how) : -1;
}
void dc_cue_look(void)
{
    int32_t m[DC_MEMS], at = -1, b = -1; int mem = 0;
    if (!A.fresh || D.x.state == XD_LOADING || D.x.state == XD_EMPTY) return;
    if (D.x.state != XD_READY || !A.level || !xd_first_sound) { A.fresh = 0; return; }
    if (!A.since) A.since = D.in.ms;
    if ((A.level == DC_ACUE_MEMORY || A.how) && dc_song_reading(D.n) && D.in.ms - A.since < 4000) return;
    if (A.level == DC_ACUE_MEMORY && (mem = memories(m) > 0)) at = m[0];
    else if (A.level != DC_ACUE_MEMORY || A.how) {
        int n = xd_first_sound(D.n, A.at, LOOK, powf(10.f, (float)(A.level == DC_ACUE_MEMORY ? FIRST_DB : A.level) / 20.f), &at);
        if (at < 0 && n > 0) { A.at += n; if (A.at < 8 * XD_RATE) return; }       /* longer than that the window does not reach: it stands at the beginning */
        else if (at < 0 && !n && D.in.ms - A.since < 4000) return;
        if (at >= 0) at = (b = on_beat(at)) >= 0 ? b : at > XD_BLOCK ? at - XD_BLOCK : 0;
    }
    A.fresh = 0;
    if (at <= 0) return;
    A.begin = at; goes(at);
    xrr_log("DECKC AUTO CUE: it stands at %d ms, %s", (int)(at / 44.1), mem ? "its first memory cue" : b < 0 ? "its first sound" : A.how == SS_BAR ? "its first bar" : "its first beat");
}
static void cue(void)
{
    int32_t off = D.x.pos - D.cue;
    D.halted_at = 0;
    if (D.x.state == XD_PLAYING || D.x.state == XD_ENDED) { dc_stand(D.cue, 1); return; }
    if (off > NEAR || off < -NEAR) {             /* with QUANTIZE on the beat, and the song stands there then, as on decks 1 and 2 */
        const int snap = dc_room_snap(D.n); const int32_t was = D.x.pos, at = snap ? dc_hop_here(snap) : was;
        if (at >= 0 && at != was) goes(at); else D.cue = was;
        dc_answer(DC_W_CUE_HERE, 0); xrr_log("DECKC cue point at %d ms, QUANTIZE %d/8: %+d ms", (int)(D.cue / 44.1), snap, (int)((D.cue - was) / 44.1));
        return;
    }
    dc_sync_alone(&D.s, xd_clock(), D.x.bpm_x100, D.cue, D.x.tempo);
    D.held = 1; D.in_at = 0; dc_loud(1); xd_bend(D.n, 0);
    if (xd_play(D.n, 1)) dc_stand(D.cue, 0);
}
/* From the start again. While it plays by whole bars, so that it stays in time and there is no gap; without beats at once */
static void begin(void)
{
    D.halted_at = 0;
    if (D.x.state != XD_PLAYING) {
        int32_t off = D.x.pos - A.begin;
        if (off < NEAR && off > -NEAR && D.x.state != XD_ENDED) { dc_answer(DC_W_NO_TRACK, 0); return; }
        dc_stand(A.begin, 1); D.cue = D.x.pos = A.begin;
        return;
    }
    int k = dc_hop_begin(A.begin);
    if (k < 0) { xd_seek(D.n, A.begin); dc_sync_alone(&D.s, xd_clock(), D.x.bpm_x100, A.begin, D.x.tempo); }
    else if (!k) dc_answer(DC_W_NO_TRACK, 0);
}
static void call(int on)
{
    int32_t m[DC_MEMS]; int n = memories(m), i;
    if (!n) { dc_answer(DC_W_NO_MEM, 0); return; }
    if (on) { for (i = 0; i < n && m[i] <= D.x.pos + NEAR; i++) { } if (i == n) { dc_answer(DC_W_LAST_MEM, 1); return; } }
    else { for (i = n - 1; i >= 0 && m[i] >= D.x.pos - NEAR; i--) { } if (i < 0) { dc_answer(DC_W_LAST_MEM, 0); return; } }
    dc_stand(m[i], 1); goes(m[i]); dc_answer(DC_W_MEM, i + 1); xrr_log("DECKC memory cue %d, at %d ms", i + 1, (int)(m[i] / 44.1));
}
/* ---- SEARCH ---- */
static struct { int way; long since, last; } S_[DC_OURS];
#define S S_[D.n]
void dc_search_run(void)
{
    long now = D.in.ms; int why = 0;
    if (!S.way) return;
    if (D.h.side < 0 || D.x.state < XD_READY || D.x.state == XD_FAILED || D.in.loop == 2 || D.in.give) { S.way = 0; return; }
    if (now - S.last < (D.x.state == XD_PLAYING ? BAR_MS : STEP_MS)) return;
    if (D.x.state == XD_PLAYING) {
        int rc = xd_hop_beats ? xd_hop_beats(D.n, 4 * S.way) : XD_W_NOT_YET;
        why = rc == XD_OK || rc == XD_W_BUSY ? 0 : rc == XD_W_NOT_YET ? DC_W_H_BEATS : DC_W_H_RANGE;
    } else {
        int64_t to = D.x.pos + (int64_t)S.way * (now - S.since < 1500 ? 12 : 40) * (S.last ? now - S.last > 200 ? 200 : now - S.last : STEP_MS) * 441 / 10, most = D.x.len > XD_RATE ? D.x.len - XD_RATE : 0;
        to = to < 0 ? 0 : to > most ? most : to; if (to != D.x.pos) { xd_seek(D.n, (int32_t)to); D.x.pos = (int32_t)to; }
    }
    S.last = now;
    if (why) { S.way = 0; dc_answer(why, 0); }
}
int dc_cue_do(int op, int32_t v)
{
    if (op != DC_C_LOAD && op != DC_C_PLACE && op != DC_C_MIXER && op != DC_C_PHONES) A.fresh = 0;          /* a place in the mixer, the mixer over the screen and the headphones say nothing of the song */
    switch (op) {
    case DC_C_CUE:    cue(); return 1;
    case DC_C_CUE_UP: if (D.held) dc_stand(D.cue, 1); return 1;
    case DC_C_BEGIN:  begin(); return 1;
    case DC_C_CALL:   call((int)v); return 1;
    case DC_C_SEARCH: if (v) { S.way = (int)v; S.since = D.in.ms; S.last = 0; D.halted_at = 0; xrr_log("DECKC SEARCH %s from %d ms", v > 0 ? "on" : "back", (int)(D.x.pos / 44.1)); } else S.way = 0; return 1;
    default: return 0;
    }
}
