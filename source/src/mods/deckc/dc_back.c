/* dc_back.c -- ExtendRR, deck 3: its song is there again after deck 3 had to go away for a while.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All mods off (both SHIFT), a computer that takes the player, the load test and the deck test take deck 3 down, though its setting is still on.
 * The player is as it was built then: no thread, no hook and none of the 100 MB of ours, for that is what "all mods off" is for. What is kept is a
 * note of some kB: which song, where it was, its cue point, hot cues and loop, its fader and knobs, headphones CUE and tempo. When deck 3 comes up
 * again the song is read from the stick once more, and stands there. It never plays by itself, and the hands are on deck 1. A loop that ran is what
 * RELOOP takes. With its volume on the crossfader that has to go to its silent end first, as for every song.
 *
 * The note goes when deck 3 is switched off, when its song is taken off, and when another song comes.
 *
 * A test (ask/deck3.h) has asked the DJ before it takes deck 3 down, and says at its end what became of the song: xrr_deckc_kept(). Nothing is
 * read from the stick as long as any test measures. The song that the deck test plays on deck 3 (xrr_deckc_hear) is not the DJ's: no note of it.
 */
#include "deckc_int.h"
#include "deckc.h"
#include "../../ask/deck3.h"
#pragma weak xd_loop_keep

#define BUSY_MS 5000             /* so long the processor may be too full before the screen says so */

static struct {                  /* the lock is held */
    int on;                      /* there is a song to bring back */
    struct dc_song song;
    int fresh, phones, mt_wish, mt, all, said;           /* fresh: nobody had touched it yet, so AUTO CUE may do its work */
    int32_t at, cue, begin, tempo, in, out;
    float ctl[LH_N];
    struct xd_cue cues[XD_CUES];
    long since;
    int lent;                    /* the song on it is the deck test's */
} B_[DC_OURS];
#define B B_[D.n]
static volatile int g_kept;      /* enum xrr_dc_kept: what a test has to say, of deck 3 */
int xrr_deckc_kept(void) { return g_kept; }

static int32_t place(void)       /* where it stands, or would stand after PLAY */
{
    int32_t at = D.held ? D.cue : D.s.st == DC_S_COMING ? D.from : D.x.pos;
    if (D.x.state == XD_ENDED || (D.x.len && at >= (int32_t)D.x.len - XD_RATE / 10)) at = B.begin;
    return at > 0 ? at : 0;
}
/* The poll thread, just before deck 3 goes away with its setting on. test: a test takes it */
static void keep(int n, int test)
{
    dc_lock(n);
    if (!B.on && !B.lent && D.x.state >= XD_LOADING && D.x.state <= XD_ENDED) {          /* still waiting for the last time: that note is the right one */
        xd_get(D.n, &D.x);
        B.on = 1; B.song = D.song; B.fresh = dc_cue_is(&B.begin); B.at = place(); B.cue = D.cue; B.phones = D.phones; B.mt_wish = D.mt_wish; B.mt = D.x.master_tempo; B.tempo = D.set ? D.by_hand : D.x.tempo;
        B.all = !dc_song_reading(D.n); B.in = B.out = 0; if (D.in.loop) dc_hop_loop(&B.in, &B.out);
        for (int i = 0; i < LH_N; i++) B.ctl[i] = D.st.c[i].val;
        pthread_mutex_lock(&dc_about_m); memcpy(B.cues, dc_about[D.n].cues, sizeof B.cues); pthread_mutex_unlock(&dc_about_m);
        xrr_log("DECKC goes away for a while: song %u stood at %d ms, it comes back to there", (unsigned)B.song.id, (int)(B.at / 44.1));
    }
    if (B.on) B.on = 1;                          /* it was ordered, and is ordered again */
    B.since = 0; B.said = 0; B.lent = 0;
    if (test && !n) g_kept = B.on ? XRR_DC_KEPT_COMES : XRR_DC_KEPT_NONE;
    dc_unlock();
}
void dc_back_keep(int test) { for (int n = 0; n < DC_OURS; n++) keep(n, test); }
void dc_back_drop(void) { B.on = B.lent = 0; if (!D.n) g_kept = XRR_DC_KEPT_NONE; }
void dc_back_load(void) { if (D.hear.how) B.lent = 1; else dc_back_drop(); }
int dc_back_waits(void) { return B.on; }
static void controls(void) { for (int i = 0; i < LH_N; i++) lh_set(&D.st, i, B.ctl[i]); }
/* Every 10 ms, right after D.x was read: the song is ordered as soon as the processor is measured. Until then deck 3 shows it as loading */
void dc_back_look(void)
{
    if (D.hear.how) return;
    if (!B.on) {                                         /* it is over: how did it end? */
        if (!D.n && g_kept == XRR_DC_KEPT_COMES && D.x.state != XD_LOADING) g_kept = D.x.state == XD_READY || D.x.state == XD_PLAYING ? XRR_DC_KEPT_BACK : XRR_DC_KEPT_GONE;
        return;
    }
    if (B.on == 2) {                                     /* ordered: the engine takes a place once it has let go of the old song */
        if (D.x.state != XD_LOADING && D.x.state != XD_READY) { B.on = 0; return; }
        if (xd_seek(D.n, B.at) != XD_OK) return;
        D.x.pos = B.at; B.on = 0; controls();
        return;
    }
    if (xrr_tests_deck3 && xrr_tests_deck3()) { B.since = 0; return; }           /* deck 3 may be on already, but something is measured */
    if (dc_song_gone(B.song.kind, B.song.id)) { B.on = 0; xrr_log("DECKC its song does not come back: its stick is out"); return; }
    if (!B.since) B.since = D.in.ms;
    if (DS.measured < 1 || D.in.power == DC_P_NONE) {
        if (!B.said && D.in.ms - B.since > BUSY_MS) { B.said = 1; dc_answer(DC_W_POWER, D.in.view); }
        D.song = B.song; D.x.state = XD_LOADING; D.x.kind = B.song.kind; D.x.id = B.song.id; D.x.bpm_x100 = B.song.bpm_x100;
        memcpy(D.x.title, B.song.title, sizeof D.x.title); memcpy(D.x.artist, B.song.artist, sizeof D.x.artist);
        return;
    }
    D.pick = B.song; D.new_song = B.lent = 0;
    if (dc_load_song()) { B.on = 0; return; }
    controls(); if (xd_loop_keep) xd_loop_keep(D.n, B.in, B.out);
    D.phones = B.phones; D.mt_wish = B.mt_wish; xd_tempo(D.n, B.tempo); xd_master_tempo(D.n, B.mt && D.in.power == DC_P_ALL); D.x.tempo = B.tempo;
    dc_song_cues(D.n, B.cues, B.all);
    if (B.fresh) { B.on = 0; return; }
    dc_cue_back(B.cue, B.begin); B.on = 2;
}
