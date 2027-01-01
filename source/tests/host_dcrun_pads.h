/* host_dcrun_pads.h -- ExtendRR: deck 3's pads and loop buttons with all its threads, for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* the lights: what one round of the player's shows after deck 3's part of it; -1 = left as they are */
#include <math.h>
#include "../src/abi/rr108.h"
static int l_st[64], l_rgb[64];
int rrp_peek(uint32_t at, void *to, size_t n) { (void)at; (void)to; (void)n; return -1; }          /* no player here: the hook itself is tests/harness_deckc.c's */
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; (void)n; return -1; }
void sct_led(void *ls, unsigned id, unsigned ch, int state, int period, int rgb) { (void)ls; (void)ch; (void)period; l_st[id] = state; l_rgb[id] = rgb; }
static const char *lights(int ch)
{
    static char o[80]; static uint32_t pl[0x480 / 4]; pl[0] = UIP_VTBL; ((uint8_t *)pl)[UIP_CH] = (uint8_t)ch; int ls = 0;
    for (int i = 0; i < 64; i++) l_st[i] = -1;
    dc_led_show(pl, &ls);
    snprintf(o, sizeof o, "%d%d%d%d %d%d%d%d", l_st[LED_HOTCUE], l_st[LED_BEATLOOP], l_st[LED_SLIPLOOP], l_st[LED_BEATJUMP], l_st[LED_PAD1], l_st[LED_PAD1 + 1], l_st[LED_PAD1 + 2], l_st[LED_PAD1 + 3]); return o;
}
#define L(ch, t) (!strcmp(lights(ch), t))
#define dk_watch(t) (!strcmp(word(), t))
static int32_t cue_at(int c) { E_IN; int32_t at = N.i.c[c].set ? N.i.c[c].at : -1; E_OUT; return at; }
static int loops(void) { E_IN; int l = N.i.loop; E_OUT; return l; }
/* The queue of one round: LOAD, and a pad or PLAY that was pressed while the old song was still there; and the same after the song was taken off */
static void same_moment(void)
{
    static const struct { int op; int32_t v; } P[] = { { DC_C_HOT, 0 }, { DC_C_PLAY, 0 }, { DC_C_CUE, 0 }, { DC_C_JUMP, 4 }, { DC_C_SYNC, 0 } };
    struct xd_info i; int ok = 1, said = 0, l; char t[160];
    set("off"); is_down(4000); set("mix"); polls(900); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); song_on_3(); polls(300);
    for (unsigned k = 0; k < sizeof P / sizeof *P; k++) {
        l = loads(); dc_lock(0); dc_order(&D3.h, DC_C_LOAD, 0); dc_order(&D3.h, P[k].op, P[k].v); dc_unlock();
        polls(20); said += !strcmp(word(), "THE SONG IS STILL LOADING"); polls(400); xd_get(0, &i); if (loads() != l + 1 || i.state != XD_READY || LK(D3.s.st) != DC_S_OFF) { ok = 0; printf("    %d: loads %d, state %d, sync %d\n", P[k].op, loads() - l, i.state, LK(D3.s.st)); }
    }
    snprintf(t, sizeof t, "G25 LOAD, and a pad, PLAY, CUE or SYNC in the same moment: the new song comes and stands, nothing starts; it says STILL LOADING, %d of 5", said); CHECK(ok && said == 5, t);
    int p = X.plays; dc_lock(0); dc_order(&D3.h, DC_C_EJECT, 0); dc_order(&D3.h, DC_C_HOT, 0); dc_unlock(); polls(300); xd_get(0, &i); CHECK(i.state == XD_EMPTY && X.plays == p && LK(D3.s.st) == DC_S_OFF, "G25 the song is taken off, and a pad in the same moment: nothing starts");
}
/* CDJ View's painter has the song's lock for 0.4 s, as a thread with little time may: no key waits for it. And what it draws stays, whatever is loaded */
static volatile int t_holds;
static void *holds(void *a) { (void)a; pthread_mutex_lock(&dc_about_m); __atomic_store_n(&t_holds, 1, __ATOMIC_SEQ_CST); usleep(400000); __atomic_store_n(&t_holds, 0, __ATOMIC_SEQ_CST); pthread_mutex_unlock(&dc_about_m); return NULL; }
static void painter(void)
{
    static struct cdjv_deck k; pthread_t th; char t[120]; int64_t most = 0; int n = 0;
    song_on_3(); polls(300); key(RRP_KEY_PLAY, 0); comes_in();
    __atomic_store_n(&t_holds, 2, __ATOMIC_SEQ_CST); pthread_create(&th, NULL, holds, NULL); while (__atomic_load_n(&t_holds, __ATOMIC_SEQ_CST) == 2) usleep(200);
    usleep(30000); for (; __atomic_load_n(&t_holds, __ATOMIC_SEQ_CST); n++) { int64_t at = xd_clock(); key(RRP_KEY_HOTCUE, 0); at = xd_clock() - at; if (at > most) most = at; usleep(5000); }
    pthread_join(th, NULL); snprintf(t, sizeof t, "G26 somebody has the song's lock for 0.4 s: %d keys, the longest took %.1f ms", n, most / 1000.); CHECK(n > 3 && most < 150000, t);
    memset(&k, 0, sizeof k); dc_song_pin(0, &k); uint32_t nb = k.nbeats, a = nb ? k.beats[0].ms : 0, z = nb ? k.beats[nb - 1].ms : 0, nc = k.ncues, c = nc ? k.cues[0].smp : 0;
    for (int i = 0; i < 2; i++) { int l = loads(); dc_lock(0); dc_order(&D3.h, DC_C_LOAD, 0); dc_unlock(); for (int w = 0; w < 100 && loads() == l; w++) polls(20); }
    polls(300); CHECK(nb == 400 && nc && k.beats[0].ms == a && k.beats[nb - 1].ms == z && k.cues[0].smp == c, "G26 two songs come while a picture is drawn: its beats and cues stay where they are"); dc_song_unpin();
    dc_song_pin(0, &k); song_on_3(); polls(300); n = LK(D3.beats); dc_song_pin(0, &k); CHECK(k.nbeats == 400, "G26 a painter that fell and never let go: the next song comes, and the next picture has it"); dc_song_unpin(); (void)n;
}
/* The player calls a press off (op 3) when something else took it: nothing comes of it, neither a tap nor what holding it does */
static void called_off(void)
{
    uint8_t b[32] = { 0 }; struct xd_info i; int side, l;
    #define OFF_(id, ch) (t_key(id, ch, RRP_OP_DOWN, b), polls(100), t_key(id, ch, RRP_OP_CANCEL, b), polls(1100))
    set("off"); is_down(4000); set("mix"); set_fader("left"); polls(900); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST);
    song_on_3(); polls(300);
    t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); OFF_(RRP_KEY_LOAD, 1); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); polls(300); xd_get(0, &i); CHECK(i.state >= XD_READY && i.state != XD_FAILED, "G27 SHIFT + LOAD called off: the song is not taken off");
    song_on_3(); polls(300); key(RRP_KEY_PLAY, 0); comes_in(); on_bar(); l = m_begun; side = LK(D3.side);
    OFF_(RRP_KEY_SYNC, 1); CHECK(m_begun == l && LK(D3.h.sync_at) == 0 && state3() == XD_PLAYING, "G27 SYNC called off: no deck gets the song");
    OFF_(RRP_KEY_DECKSELECT, 0); CHECK(LK(D3.side) == side && !LK(DS.mixer), "G27 DECK 1/2 called off: the hands stay where they are, no mixer");
    int kept = t_key(RRP_KEY_TEMPORANGE, 1, RRP_OP_DOWN, b) && t_key(0x4124, 1, RRP_OP_DOWN, b); kept &= t_key(RRP_KEY_TEMPORANGE, 1, RRP_OP_UP, b); kept &= t_key(0x4124, 1, RRP_OP_UP, b); CHECK(kept, "G27 TEMPO RANGE and DELETE over each other: deck 1 gets the end of neither");
    #undef OFF_
    /* deck 1's song is there before its stick has been read */
    __atomic_store_n(&t_nolib, 1, __ATOMIC_SEQ_CST); t_rec = 70; __atomic_store_n(&DS.mixer, 1, __ATOMIC_SEQ_CST); polls(900); int none = !strstr(t_desk.d[0].title, "Song"); __atomic_store_n(&t_nolib, 0, __ATOMIC_SEQ_CST);
    WANT(!strcmp(t_desk.d[0].title, "Song 70") && !strcmp(t_desk.d[1].title, "Song 71"), "G28 the library comes later than the song: the mixer has its title then"); CHECK(none, "G28 before that it has none"); t_rec = 40; __atomic_store_n(&DS.mixer, 0, __ATOMIC_SEQ_CST); polls(700);
}
/* SLIP LOOP: a pad held, let go, called off, and the hands that leave */
static void slip_loop(void)
{
    uint8_t b[32] = { 0 }; struct xd_info i; int n;
    set("off"); is_down(4000); set("mix"); polls(900); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); song_on_3(); polls(300); key(RRP_KEY_PLAY, 0); comes_in(); on_bar();
    #define PAD_(p, op) (t_key(RRP_KEY_PAD1 + (p), 1, op, b), polls(60))
    #define LOOP_ (dc_t2 = N.i, dc_t2.loop == 2 ? dc_t2.n32 : 0)
    struct xd_hop_info dc_t2; CHECK(t_key(RRP_KEY_SLIPLOOP, 1, RRP_OP_DOWN, b) && t_key(RRP_KEY_SLIPLOOP, 1, RRP_OP_UP, b), "G29 SLIP LOOP is deck 3's"); polls(60); n = N.slips;
    PAD_(2, RRP_OP_DOWN); int one = LOOP_; PAD_(0, RRP_OP_DOWN); int two = LOOP_; PAD_(0, RRP_OP_UP); CHECK(one == 8 && two == 2 && LOOP_ == 8 && N.slips == n, "G29 pad 3 held: a quarter beat, pad 1 beside it: a sixteenth, and let go: the quarter again");
    PAD_(2, RRP_OP_UP); xd_get(0, &i); CHECK(!LOOP_ && N.slips == n + 1 && i.state == XD_PLAYING, "G29 both let go: out of it by the way of SLIP, it plays on");
    PAD_(1, RRP_OP_DOWN); PAD_(1, RRP_OP_CANCEL); CHECK(!LOOP_ && N.slips == n + 2, "G29 the press called off: the same");
    PAD_(1, RRP_OP_DOWN); keep(RRP_KEY_VINYL, 1); polls(100); CHECK(!LOOP_ && N.slips == n + 3 && !LK(D3.h.pads.n), "G29 the hands go back to deck 1 with a pad held: the loop ends"); PAD_(1, RRP_OP_UP); CHECK(N.slips == n + 3, "G29 the pad let go later does nothing"); keep(RRP_KEY_VINYL, 1); polls(100);
    /* two pads held, and SYNC held: deck 2 takes the song. The later pad let go must not begin a loop again */
    if (LK(D3.side) != 0) { keep(RRP_KEY_VINYL, 1); polls(100); }
    __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST); n = m_begun; PAD_(2, RRP_OP_DOWN); PAD_(0, RRP_OP_DOWN); one = LOOP_; sync_held(); WANT(m_begun == n + 1, "G29 two pads held, SYNC held: out of the loop, and deck 2 is asked to take the song");
    PAD_(0, RRP_OP_UP); polls(200); two = LOOP_; PAD_(2, RRP_OP_UP); CHECK(one == 2 && !two && !LOOP_, "G29 the pads let go meanwhile begin no loop"); m_st = GV_OFF; m_busy = 0; polls(200);
    t_key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN, b); t_key(RRP_KEY_HOTCUE, 1, RRP_OP_UP, b); polls(60);
    #undef PAD_
    #undef LOOP_
}
static void pads(void)
{
    struct xd_info i; int ok, n; static struct dc_seen e;
    set("off"); is_down(4000); set("mix"); polls(900); song_on_3(); polls(200);
    WANT(N.beats == 400 && N.cues > 0, "G17 the song's beats and hot cues are with the engine"); CHECK(LK(D3.in.hop) == 2, "G17 and the buttons know it");
    WANT(L(1, "1000 1010") && l_rgb[LED_PAD1] == 0xff0000, "G17 the lights: HOT CUE, and pads A and C in their colour"); CHECK(L(2, "-1-1-1-1 -1-1-1-1"), "G17 deck 2's lights are the player's");
    shifted(RRP_KEY_PAD1 + 1, 1); WANT(dk_watch("THIS SONG HAS NO HOT CUE B"), "G17 SHIFT + pad 2: there is no hot cue B to delete"); int32_t stood; xd_get(0, &i); stood = i.pos;
    const int snaps = t_snap; t_snap = 0;      /* with QUANTIZE it would lie on the beat: G41 */
    key(RRP_KEY_PAD1 + 1, 0); WANT(dk_watch("HOT CUE B SET, UNTIL THE NEXT SONG"), "G17 pad 2, an empty one: it sets hot cue B"); xd_get(0, &i); CHECK(i.state == XD_READY && i.pos == stood, "G17 and nothing starts or moves");
    WANT(cue_at(1) == stood && cue_at(0) == 441000 && cue_at(4) == 441000 * 5, "G17 the engine has it beside the song's own"); WANT(L(1, "1000 1110"), "G17 and its pad is lit");
    pthread_mutex_lock(&dc_about_m); ok = dc_about[0].ncues == 4 && dc_about[0].hot[1].index == 1 && (int32_t)dc_about[0].hot[1].smp == stood; pthread_mutex_unlock(&dc_about_m); t_snap = snaps; CHECK(ok, "G17 and the waveform");
    shifted(RRP_KEY_PAD1 + 1, 1); WANT(dk_watch("HOT CUE B DELETED ON DECK 3 ONLY") && cue_at(1) < 0 && cue_at(2) == 1323000, "G17 SHIFT + pad 2: it is gone, the others stay");
    key(RRP_KEY_PAD1 + 2, 0); on_bar(); xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.pos > 441000 * 3 - 44100 && i.pos < 441000 * 3 + 44100 * 9, "G17 it stands, hot cue C: it starts from there, as with PLAY");
    n = N.cue; key(RRP_KEY_PAD1, 0); polls(60); xd_get(0, &i); CHECK(N.cue == n + 1 && N.snap == 8 && i.pos >= 441000 && i.pos < 441000 + 44100, "G17 it plays, hot cue A: there, with the player's QUANTIZE");
    key(RRP_KEY_PAD1 + 3, 0); WANT(cue_at(3) > 0, "G17 it plays, pad 4: hot cue D is set"); { double beat = (cue_at(3) / 44.1 - dc_about[0].beats[0].ms) / (dc_about[0].beats[1].ms - (double)dc_about[0].beats[0].ms); xd_get(0, &i); CHECK(fabs(beat - floor(beat + 0.5)) < 0.01 && abs(i.pos - cue_at(3)) < 30000, "G17 with QUANTIZE on the nearest beat"); }
    key(RRP_KEY_BEATJUMP, 0); WANT(dk_watch("PADS: JUMP 1 OR 2 BEATS, AGAIN: 4, 8"), "G17 BEAT JUMP: the line says what the pads are now"); WANT(L(1, "0001 1111") && l_rgb[LED_PAD1] == 1, "G17 the lights: BEAT JUMP, four white pads"); n = N.by; key(RRP_KEY_PAD1 + 3, 0); polls(60); CHECK(N.by == n + 2, "G17 two beats on");
    key(RRP_KEY_BEATLOOP, 0); key(RRP_KEY_PAD1 + 1, 0); WANT(loops() == 2 && dk_watch("LOOP 4 BEATS. RELOOP/EXIT: END THE LOOP"), "G17 BEAT LOOP, pad 2: a loop of 4 beats, and the way out of it");
    WANT(dc_seen_get(&e) && e.k.loop_active && e.k.loop_beats_x32 == 128 && e.k.loop_out_smp - e.k.loop_in_smp == 84000, "G17 the waveform has it, with its size"); ok = 0; n = 0; for (int i = 0; i < 60; i++) { ok += L(1, "0100 1011"); n += L(1, "0100 1111"); usleep(10000); } CHECK(ok > 5 && n > 5 && ok + n == 60, "G17 the lights: BEAT LOOP, and the pad of the loop that runs flashes"); CHECK(e.k.ncues == 0, "G17 no pointer to the song's cues leaves the lock");
    pthread_mutex_lock(&dc_about_m); dc_waveform(0, &e.k, dc_about[0].gen); ok = e.k.ncues == 7 && e.k.cues[1].index == 2 && e.k.cues[1].smp == 1323000 && e.k.cues[2].index == 3 && e.k.have & CDJV_HOT; pthread_mutex_unlock(&dc_about_m); CHECK(ok, "G17 the painter gets hot cues A, C and E of the song and D, the DJ's");
    key(RRP_KEY_CALLNEXT, 0); polls(60); ok = N.i.n32 == 256; key(RRP_KEY_CALLPREV, 0); key(RRP_KEY_CALLPREV, 0); polls(60); CHECK(ok && N.i.n32 == 64, "G17 CALL > doubles it, CALL < halves it");
    key(RRP_KEY_RELOOP, 0); polls(60); ok = loops() == 1; key(RRP_KEY_RELOOP, 0); polls(60); CHECK(ok && loops() == 2, "G17 RELOOP/EXIT: out, and into it again");
    key(RRP_KEY_LOOPIN, 0); WANT(dk_watch("NOT NOW: THE LOOP CONTINUES"), "G17 LOOP IN inside a loop: it says so, and it loops on"); key(RRP_KEY_RELOOP, 0); polls(3000); key(RRP_KEY_LOOPIN, 0); WANT(dk_watch("LOOP START SET. LOOP OUT: SET THE END"), "G17 LOOP IN: it waits for LOOP OUT"); key(RRP_KEY_LOOPOUT, 0); polls(60); CHECK(loops() == 2, "G17 and it loops");
    /* a swap out of a loop: first out of it, then the deck is asked */
    __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST); m_st = GV_OFF; m_busy = 0; polls(200); n = m_begun; int out = N.moved; sync_held(); WANT(m_begun == n + 1, "G17 hold SYNC in a loop: deck 2 is asked to take the song"); CHECK(N.moved == out + 1 && loops() == 1, "G17 after it is out of the loop, once");
    n = N.by; key(RRP_KEY_BEATJUMP, 0); key(RRP_KEY_PAD1 + 1, 0); WANT(dk_watch("NOT NOW: SONG MOVES TO DECK 2"), "G17 a pad meanwhile: not now, and why"); CHECK(N.by == n, "G17 the song's place did not jump");
    dc_move_off(); m_st = GV_OFF; polls(100); key(RRP_KEY_RELOOP, 0); polls(100); N.stuck = 1; n = m_begun; sync_held(); WANT(dk_watch("NOT NOW: THE LOOP CONTINUES"), "G17 the loop does not end: it says so after three seconds"); CHECK(m_begun == n && state3() == XD_PLAYING, "G17 and nothing was begun"); N.stuck = 0;
    key(RRP_KEY_CUE, 0); polls(100); key(RRP_KEY_PAD1 + 1, 0); WANT(dk_watch("FIRST: PLAY DECK 3"), "G17 it stands: a jump says what comes first");
    uint8_t b[32] = { 0 }; CHECK(!t_key(RRP_KEY_PAD1, 2, RRP_OP_DOWN, b) && !t_key(RRP_KEY_PAD1, 2, RRP_OP_UP, b), "G17 deck 2's pads are the player's");
    WANT(L(1, "0001 0000"), "G17 the lights: it stands, a jump does nothing: the pads are dark"); keep(RRP_KEY_DECKSELECT, 0); polls(60); CHECK(L(1, "-1-1-1-1 -1-1-1-1"), "G17 back on deck 1: its lights are the player's");
    set("off"); is_down(4000); CHECK(L(1, "-1-1-1-1 -1-1-1-1"), "G17 off: the same");
}
#undef dk_watch
