/* dc_hop.c -- ExtendRR, deck 3: what its pads and loop buttons ask for (dc_pads.c), done by the engine (../decks/xd_hop.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The engine's part is weak: without it dc_hop_there() is 0, and the buttons say that this is not on deck 3 yet.
 */
#include <math.h>
#include "deckc_int.h"
#include "../decks/xd_hop.h"
#pragma weak xd_hop_song
#pragma weak xd_hop_cues
#pragma weak xd_hop_cue
#pragma weak xd_hop_beats
#pragma weak xd_hop_get
#pragma weak xd_loop_auto
#pragma weak xd_loop_in
#pragma weak xd_loop_out
#pragma weak xd_loop_exit
#pragma weak xd_loop_size
#pragma weak xd_loop_slip_out

/* The thread that keeps it in time. slips: the loop is one of SLIP LOOP, a pad holds it; beats_of: the song the engine has the beats of; cue_turn: the hot cues it
 * has (dc_about.cue_turn); in, out: the loop that was written down, 0, 0 = none */
static struct { struct xd_hop_info i; int slips; unsigned beats_of, cue_turn; int32_t in, out; } H_[DC_OURS];
#define I H_[D.n].i
#define H H_[D.n]

int dc_hop_there(void) { return xd_hop_song && xd_hop_cues && xd_hop_cue && xd_hop_beats && xd_hop_get && xd_loop_auto && xd_loop_in && xd_loop_out && xd_loop_exit && xd_loop_size ? xd_loop_slip_out ? 2 : 1 : 0; }

/* Every 10 ms: the song's beats and hot cues to the engine once they are read, and what loops */
void dc_hop_look(void)
{
    D.in.hop = (uint8_t)dc_hop_there(); D.in.loop = D.in.loop_in = 0; D.in.n32 = 0;
    if (!D.in.hop || D.in.x < DC_X_STANDS) return;
    if (!pthread_mutex_trylock(&dc_about_m)) {                               /* else in the next round: the keys wait for this thread */
        unsigned gen = dc_about[D.n].gen;
        if (gen != H.beats_of && dc_about[D.n].nbeats && !xd_hop_song(D.n, dc_about[D.n].beats, dc_about[D.n].nbeats)) H.beats_of = gen;
        if (dc_about[D.n].cue_turn != H.cue_turn && !xd_hop_cues(D.n, dc_about[D.n].cues)) H.cue_turn = dc_about[D.n].cue_turn;
        pthread_mutex_unlock(&dc_about_m);
    }
    if (D.h.side < 0 || D.in.x != DC_X_PLAYS) { D.h.pads.n = 0; if (H.slips) dc_hop_do(DC_C_SLIP, 0, NULL); }          /* the hands left it, or it stands: nobody holds a pad any more */
    if (xd_hop_get(D.n, &I)) { memset(&I, 0, sizeof I); return; }
    D.in.loop = I.loop; D.in.loop_in = I.in_set; D.in.n32 = (int16_t)(I.n32 > 32000 ? 0 : I.n32);
    if (I.loop == 2 ? I.in != H.in || I.out != H.out : H.in != H.out) {
        if (I.loop == 2) xrr_log("DECKC loops from %d to %d ms, %d of 32 beats", (int)(I.in / 44.1), (int)(I.out / 44.1), (int)I.n32); else xrr_log("DECKC loop left");
        H.in = I.loop == 2 ? I.in : 0; H.out = I.loop == 2 ? I.out : 0;
    }
}
int dc_hop_loop(int32_t *in, int32_t *out) { *in = I.in; *out = I.out; return D.in.loop == 2; }
int xrr_deckc_slipping(int x) { return x >= 0 && x < DC_OURS && H_[x].slips; }
int dc_hop_colour(int i) { int c = I.c[i].rgb[0] << 16 | I.c[i].rgb[1] << 8 | I.c[i].rgb[2]; return !I.c[i].set ? 0 : c > 1 ? c : 1; }
/* Where a cue goes: here; with QUANTIZE on the nearest part of a beat, playing or paused, as on decks 1 and 2 (recHotCue 0x877f8 and CUE's setLoopIn
 * 0x889fc: LoopQuantize works from the place of a deck that is paused, too). Without the song's beats: here */
int32_t dc_hop_here(int snap)
{
    struct xd_info x; if (xd_get(D.n, &x)) return -1;
    int32_t at = x.pos; if (!snap) return at;
    double ms = at / 44.1;
    pthread_mutex_lock(&dc_about_m);
    uint32_t n = dc_about[D.n].nbeats, lo = 0, hi = n ? n - 1 : 0; const struct bm_beat *b = dc_about[D.n].beats;
    while (lo + 1 < hi) { uint32_t mid = (lo + hi) / 2; if (b[mid].ms <= ms) lo = mid; else hi = mid; }
    if (n > 1 && b[lo + 1].ms > b[lo].ms) { double one = b[lo + 1].ms - (double)b[lo].ms, part = one * snap / 8; ms = b[lo].ms + floor((ms - b[lo].ms) / part + 0.5) * part; at = (int32_t)(ms * 44.1 + 0.5); }
    pthread_mutex_unlock(&dc_about_m);
    return at < 0 ? 0 : x.len && at >= (int32_t)x.len ? x.pos : at;
}
static double beat_at(double ms)                 /* dc_about_m is held, there are two beats at least */
{
    uint32_t n = dc_about[D.n].nbeats, lo = 0, hi = n - 1; const struct bm_beat *b = dc_about[D.n].beats;
    while (lo + 1 < hi) { uint32_t mid = (lo + hi) / 2; if (b[mid].ms <= ms) lo = mid; else hi = mid; }
    return lo + (ms - b[lo].ms) / ((double)b[lo + 1].ms - b[lo].ms);
}
int dc_hop_begin(int32_t to)
{
    double by; int k, why;
    pthread_mutex_lock(&dc_about_m);
    int there = dc_about[D.n].nbeats > 1 && D.in.hop; by = there ? beat_at(D.x.pos / 44.1) - beat_at(to / 44.1) : 0;
    pthread_mutex_unlock(&dc_about_m);
    if (!there) return -1;
    if ((k = (int)by & ~3) < 4 || by < 0) return 0;
    if ((why = dc_hop_do(DC_C_JUMP, -k, NULL))) dc_answer(why, 0);
    return 1;
}
/* -> 0 = it comes, 1 = it stands and is to start from *from, else why not (enum dc_why) */
int dc_hop_do(int op, int32_t v, int32_t *from)
{
    int rc = XD_OK, snap = dc_room_snap(D.n);
    switch (op) {
    case DC_C_HOT:
        if (v < 0 || v >= XD_CUES) return 0;
        if (!I.c[v].set) { int32_t at = dc_hop_here(snap); if (at < 0) return DC_W_UNSURE; dc_song_cue(D.n, v, at); xrr_log("DECKC pads: hot cue %c set at %d ms, QUANTIZE %d/8: %+d ms, %u beats", 'A' + (int)v, (int)(at / 44.1), snap, (int)((at - D.x.pos) / 44.1), dc_about[D.n].nbeats); return DC_W_H_SET; }
        if (D.x.state != XD_PLAYING) { *from = I.c[v].at; return 1; }
        if (dc_turn_hand()) { xd_seek(D.n, I.c[v].at); break; }     /* a hand holds it: it is held there, and plays from there when it is let go */
        rc = xd_hop_cue(D.n, v, snap && D.s.st == DC_S_LOCKED ? 8 : snap); break;          /* in SYNC on a whole beat: at half a one it would lie beside the MASTER, and dc_sync takes that for the DJ's own hand */
    case DC_C_UNCUE:
        if (v < 0 || v >= XD_CUES || !I.c[v].set) return DC_W_H_CUE;
        dc_song_cue(D.n, v, -1); xrr_log("DECKC pads: hot cue %c deleted", 'A' + (int)v); return DC_W_H_GONE;
    case DC_C_LOOP: rc = xd_loop_auto(D.n, v, snap); break;
    case DC_C_JUMP: rc = xd_hop_beats(D.n, v); break;
    case DC_C_IN:   rc = xd_loop_in(D.n, snap); break;
    case DC_C_OUT:  rc = xd_loop_out(D.n, snap); break;
    case DC_C_EXIT: rc = xd_loop_exit(D.n, snap); H.slips = D.h.pads.n = 0; break;          /* pads of SLIP LOOP that are held still hold nothing now */
    case DC_C_SLIP:
        if (v) { rc = xd_loop_auto(D.n, v, snap); if (rc == XD_OK) H.slips = 1; }
        else { if (!H.slips) return 0; H.slips = 0; rc = xd_loop_slip_out(D.n); if (rc != XD_OK && D.in.loop != 2) rc = XD_OK; }          /* it stands or has another song: nothing to leave */
        break;
    case DC_C_SIZE: rc = xd_loop_size(D.n, v); break;
    default: return 0;
    }
    xrr_log("DECKC pads: %d %d, answer %d", op, (int)v, rc);
    return rc == XD_OK ? 0 : rc == XD_W_NOT_YET ? DC_W_H_BEATS : rc == XD_W_RANGE ? DC_W_H_RANGE : D.in.loop == 2 ? DC_W_H_NOT : DC_W_UNSURE;
}
