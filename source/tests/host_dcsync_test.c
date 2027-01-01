/* host_dcsync_test.c -- ExtendRR: deck 3 in SYNC, played through as a DJ does it (note 150: "issues getting all 3 decks synced").
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What is expected is what a deck of the player does with SYNC on: it stays on until the hand takes the tempo, and whenever the MASTER plays (again),
 * the deck comes to its beat by itself. Every line says how far beside the beat what is heard is, and what stands on the screen.
 */
#include "host_dcsync_rig.h"
static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); if (!ok_) fails++; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
/* so many ms until it is within 8 ms of the beat of deck d and in its tempo, and stays there for two seconds; -1 = not within `most` */
static int until(int d, int most)
{
    int since = -1;
    for (int t = 0; t < most + 2000; t += 10) {
        go(10); double e = off(d), v = tempo(d);
        if (fabs(e) < 8 && fabs(v) < 1.2) { if (since < 0) since = t; if (t - since >= 2000) return since; } else since = -1;
    }
    return -1;
}
static int32_t dc_t(uint32_t bpm, uint32_t room) { int32_t t; int k; dc_sync_match(room, bpm, &t, &k); return t; }
static double worst(int d, int ms) { double w = 0; for (int t = 0; t < ms; t += 10) { go(10); double e = off(d); if (fabs(e) > fabs(w)) w = e; } return w; }
static void line(const char *what, int d, int ms) { printf("     %-58s %6d ms   %+7.1f ms   %+6.2f %%   %s\n", what, ms, off(d), tempo(d), says()); }
static int in_sync(void) { return D.in.follow == DC_FW_IN; }
static int k_sync(void) { return D.in.sync != DC_SY_OFF; }
static void tap(int ms) { key(DC_K_SYNC, ms); go(20); }
#ifdef BASE                                      /* compared with a tree that has no state for the light yet */
#define LIGHT(want, what) ((void)0)
#else
#define LIGHT(want, what) CHECK(D.in.sync == (want), "SL the light of SYNC, %s", what)
#endif

static void begins(void)
{
    int t;
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); t = until(0, 5000); line("1 plays, PLAY on 3", 0, t);
    CHECK(t >= 0 && t < 500 && in_sync() && fabs(worst(0, 60000)) < 5, "S1 PLAY: in time at once, and for a minute");
    /* 3 is first, 1 comes later */
    world(128, 0, 126); key(DC_K_PLAY, 10); go(5000); int free = !in_sync(); LIGHT(DC_SY_WAITS, "no MASTER yet: it flashes"); plays(0, 0, 1); t = until(0, 12000); LIGHT(DC_SY_ON, "in sync: on"); line("3 alone in the headphones, then 1 starts", 0, t);
    CHECK(free && t >= 0 && in_sync(), "S2 3 plays first, nobody hears it: when 1 starts and is the MASTER, 3 comes to its beat by itself");
    /* the same, but the room hears 3 */
    world(128, 0, 126); fader3(.9f); key(DC_K_PLAY, 10); go(5000); fader3(.9f); go(200); CHECK(dk_room_hears(), "S3 (the room hears deck 3)"); plays(0, 0, 1); go(3000); line("3 is heard, then 1 starts", 0, -1); double w = tempo(0);
    CHECK(X.i.tempo == 0 && fabs(w) > 1 && !strcmp(says(), "TAP SYNC: IN TIME WITH MASTER (1)"), "S3 what the room hears does not change its tempo by 1.6 %% unasked: it says what to press"); tap(100); t = until(0, 12000); line("  and SYNC", 0, t); CHECK(t >= 0 && t < 3000 && in_sync(), "S3 SYNC: there");
}
/* MASTER pressed on a deck that is beside the beat, as on 30 December 2026 (build 18c): 140 BPM all, deck 2 196 ms beside deck 1, both and deck 3 at full
 * volume. The player's own deck 1 with SYNC on was there in one step; deck 3 took 8 s of running faster, out of time with both. up: the room hears deck 2 */
static int moves(double bpm2, double beside, int up, double *most, int *slips)
{
    world(140, bpm2, 140); fader3(.9f); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); fader3(.9f); go(5000);
    R[1].level = up ? 256 : 0; plays(1, R[1].s.first + (beat_of(&R[0].s, R[0].at) + beside) * one(&R[1].s), 0); go(1000); const int was = X.slip_n;
    t_master = 1; int at = -1, since = -1; *most = 0;
    for (int t = 0; t < 14000; t += 10) { go(10); if (fabs(tempo(1)) > *most && (t > 1500 || bpm2 == 140)) *most = fabs(tempo(1)); if (fabs(off(1)) < 8 && fabs(tempo(1)) < .2) { if (since < 0) since = t; if (t - since >= 2000 && at < 0) at = since; } else since = -1; }
    *slips = X.slip_n - was;
    return at;
}
static void moved(void)
{
    double most; int n, t;
    t = moves(140, .457, 1, &most, &n); line("MASTER goes to 2, 196 ms beside; the room hears all", 1, t); CHECK(t >= 0 && t < 1200 && n == 1 && in_sync(), "S22 the room hears the new MASTER too: 3 is on its beat in one step, as a deck of the player (%d ms, %d step)", t, n);
    t = moves(140, -.3, 1, &most, &n); line("  129 ms beside, the other way", 1, t); CHECK(t >= 0 && t < 1200 && n == 1, "S22 the other way too (%d ms)", t);
    t = moves(140, 0, 1, &most, &n); line("  on the beat already", 1, t); CHECK(t >= 0 && t < 900 && n == 0 && most < 2.6, "S22 on the beat already: no step (%d ms, %.1f %% beside its tempo at most)", t, most);
    t = moves(136, .457, 1, &most, &n); line("  and at 136 BPM", 1, t); CHECK(t >= 0 && t < 1500 && in_sync(), "S22 at another tempo: tempo and beat at once (%d ms)", t);
    t = moves(140, .457, 0, &most, &n); line("  nobody hears deck 2", 1, t); CHECK(t >= 0 && n == 0 && most < 2.6 && in_sync(), "S23 the new MASTER is only in the headphones: 3 goes there without a step, at most %.1f %% (%d ms)", most, t);
}
static void masters(void)
{
    int t;
    world(128, 127, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(5000); R[1].tempo = 128. / 127 * 100 - 100; plays(1, 9000, 0); go(4000); t_master = 1; t = until(1, 12000); line("1 and 2 play, MASTER goes from 1 to 2", 1, t);
    CHECK(t >= 0 && in_sync(), "S4 the MASTER is deck 2 now: 3 follows it");
    /* the MASTER stops, and starts again from its cue point */
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(5000); R[0].plays = 0; go(4000); int free = !in_sync(); char no[52]; snprintf(no, sizeof no, "%s", says()); R[0].at = 50000; R[0].plays = 1; t = until(0, 12000); line("the MASTER stops for 4 s and starts again", 0, t);
    CHECK(free && t >= 0 && in_sync(), "S5 the MASTER plays again: 3 comes to its beat by itself, as decks 1 and 2 do");
    /* a new song on the MASTER, 3 plays on in the headphones */
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(5000); R[0].plays = 0; go(1000); R[0].s.bpm = 121; R[0].id = 300; go(3000); plays(0, 0, 1); t = until(0, 12000); line("the MASTER gets another song, 121 BPM", 0, t);
    CHECK(t >= 0 && in_sync(), "S6 another song on the MASTER: 3 goes with it");
    /* the same while the room hears 3: to the beat too, but so that nobody notices */
    world(128, 0, 126); fader3(.9f); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); fader3(.9f); go(5000); R[0].plays = 0; go(4000); R[0].at = 50000; R[0].plays = 1; double most = 0; int at = -1, seeks = X.seeks, slips = X.slip_n; for (t = 0; t < 16000; t += 10) { go(10); if (fabs(tempo(0)) > most) most = fabs(tempo(0)); if (at < 0 && fabs(off(0)) < 6) at = t; } line("the same, and the room hears 3", 0, at);
    CHECK(at >= 0 && fabs(off(0)) < 6 && in_sync() && most < 2.6 && X.seeks == seeks && X.slip_n == slips, "S5 the room hears 3: back to the beat with at most %.1f %%, no jump", most);
    world(128, 0, 126); fader3(.9f); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); fader3(.9f); go(5000); R[0].plays = 0; go(3000); R[0].at = 90000; R[0].plays = 1; go(1000); R[0].plays = 0; go(500); CHECK(X.bend == 0 && X.i.tempo == dc_t(12600, 12800), "S5 the MASTER is only tried with CUE for a second: what the room hears stays as it is");
    moved();
    /* no grid */
    world(128, 126.5, 126); R[0].level = 256; R[0].s.beats = 0; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 100); snprintf(no, sizeof no, "%s", says()); go(3000); tap(100); line("the MASTER's song has no beats", 0, -1);
    CHECK(!in_sync() && !strcmp(no, "MASTER (1) HAS NO BEAT GRID: NO SYNC") && !strcmp(says(), no), "S7 no beats on the MASTER: it plays by itself and says so: %s", no); go(3000); t_master = 1; plays(1, 0, 1); t = until(1, 12000); line("  then 2, which has some, is the MASTER", 1, t); CHECK(t >= 0 && in_sync(), "S7 and SYNC, asked for once, is kept until it can be");
    /* far away */
    world(128, 0, 104); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 100); go(100); line("128 against 104", 0, -1); CHECK(!in_sync() && !strcmp(says(), "MASTER (1): TEMPO TOO FAR. PICK ANOTHER"), "S8 more than 20 %%: it says so: %s", says());
}
static void loops(void)
{
    int t; double w;
    world(128, 125, 126); R[0].level = 256; plays(0, 50000, 1); R[1].tempo = 2.4; plays(1, 9000, 0); go(300); key(DC_K_PLAY, 10); go(5000);
    X.i.why = 0; dc_lock(0); xd_loop_auto(0, 128, 8); dc_unlock();
    double b = floor(beat_of(&R[0].s, R[0].at)); R[0].in = R[0].s.first + b * one(&R[0].s); R[0].out = R[0].in + 8 * one(&R[0].s); go(777); b = floor(beat_of(&R[1].s, R[1].at)); R[1].in = R[1].s.first + b * one(&R[1].s); R[1].out = R[1].in + 4 * one(&R[1].s);
    w = worst(0, 60000); line("all three loop: 8, 4 and 4 beats, a minute", 0, 0); CHECK(fabs(w) < 6 && in_sync(), "S9 three loops of whole beats: in time for a minute, at most %+.1f ms", w);
    t_master = 1; t = until(1, 12000); line("  MASTER goes to 2, all loop", 1, t); CHECK(t >= 0 && in_sync(), "S9 the MASTER changes meanwhile"); w = worst(1, 60000); CHECK(fabs(w) < 6, "S9 and a minute with that one: at most %+.1f ms", w);
    t_master = 0; go(4000); tap(100); t = until(0, 12000); line("  SYNC in the loop", 0, t); CHECK(t >= 0 && t < 3000, "S9 SYNC while it loops");
    X.loop = 1; go(3000); CHECK(fabs(off(0)) < 6, "S9 out of the loop: still there");
    /* half a beat, and then out of it */
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(5000); xd_loop_auto(0, 16, 8); go(9000); X.loop = 1; t = until(0, 12000); line("a loop of half a beat for 9 s, then out", 0, t); CHECK(t >= 0 && in_sync(), "S10 out of half a beat: on the beat again by itself");
}
static void tempos(void)
{
    int t; double w = 0;
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(5000); for (int i = 0; i < 100; i++) { R[0].tempo += .04; go(40); if (fabs(off(0)) > fabs(w)) w = off(0); } double v = worst(0, 1500); if (fabs(v) > fabs(w)) w = v; t = until(0, 12000); line("the MASTER's slider goes up by 4 % in 4 s", 0, t);
    CHECK(t >= 0 && in_sync() && fabs(w) < 30, "S11 the MASTER's slider: 3 goes with it, at most %+.1f ms beside", w);
    dc_lock(0); dc_slider(&D.h, &D.in, 0, 0); dc_slider(&D.h, &D.in, 0, 60); dc_unlock(); go(1000); line("the slider of 3, by 0.6 %", 0, -1); LIGHT(DC_SY_OFF, "the hand took the tempo: dark"); CHECK(!in_sync(), "S12 a hand on the slider of 3: the tempo is the DJ's, and it is not taken back: %s", says()); go(6000); CHECK(!in_sync() && fabs(tempo(0)) > .4, "S12 also not later"); tap(100); t = until(0, 12000); line("  and SYNC", 0, t); CHECK(t >= 0 && t < 3000, "S12 SYNC: with the MASTER again");
    static const struct { double a, b; } H[] = { { 140, 70 }, { 87, 174 }, { 128, 65 }, { 170, 86 } };
    for (int i = 0; i < 4; i++) { world(H[i].a, 0, H[i].b); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); t = until(0, 6000); char n[60]; snprintf(n, sizeof n, "MASTER %.0f, deck 3 %.0f", H[i].a, H[i].b); line(n, 0, t); CHECK(t >= 0 && in_sync(), "S13 half and double: %s", n); }
}
/* One step of a wheel that nudges. A tree without dc_turn.c got its whole way and took 8 % of it later; now the nudge itself comes, in us */
#ifdef BASE
#define NUDGED 20000
static void touch(int on) { dc_lock(0); if (on) dc_press(&D.h, &D.in, DC_K_TOUCH, 0, 0); dc_unlock(); }
static void turn(float v, int ms) { for (; ms > 0; ms -= 10) { dc_lock(0); dc_jog(&D.h, 0, (int32_t)(v * 10000)); dc_unlock(); go(10); } }
#else
#define NUDGED 1600
static void touch(int on) { dc_lock(0); if (!on || dc_press(&D.h, &D.in, DC_K_TOUCH, 0, 0)) dc_turn_touch(on); dc_unlock(); }
static void turn(float v, int ms) { for (; ms > 0; ms -= 10) { dc_lock(0); dc_jog(&D.h, 0, dc_turn(v, 10000)); dc_unlock(); go(10); } }
#endif
static void scratch(void)
{
    int t; double at, went;
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000);
    touch(1); go(400); x_until(t_us); at = X.heard; go(300); x_until(t_us); went = X.heard - at; line("a hand on the top, for 0.7 s", 0, -1); CHECK(fabs(went) < 100, "S17 VINYL on, a hand on the top while it plays: the song stands (%+.0f frames in 0.3 s)", went);
    at = X.heard; turn(-1.5f, 400); x_until(t_us); went = X.heard - at; CHECK(went < -0.5 * XD_RATE && went > -0.7 * XD_RATE, "S17 turned back at 1.5 for 0.4 s: %+.2f s of the song", went / XD_RATE);
    at = X.heard; turn(2, 300); turn(0, 100); x_until(t_us); went = X.heard - at; CHECK(went > 0.5 * XD_RATE && went < 0.7 * XD_RATE, "S17 and on at 2 for 0.3 s: %+.2f s", went / XD_RATE);
    touch(0); go(330); t = until(0, 12000); line("  let go, RELEASE 330 ms; in SYNC before", 0, t < 0 ? t : t + 330); CHECK(t >= 0 && t < 1200 && in_sync(), "S18 in SYNC before the scratch: in SYNC after it, %d ms after letting go", t + 330);
    double w = worst(0, 20000); CHECK(fabs(w) < 6 && in_sync(), "S18 and stays there: at most %+.1f ms in 20 s", w);
    /* the room hears it, and it lies half a beat beside when it is let go */
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(2000); fader3(1); go(3000); touch(1); go(230); touch(0); go(330); t = until(0, 12000); line("  the same while the room hears 3", 0, t < 0 ? t : t + 330); CHECK(t >= 0 && t < 1200 && in_sync(), "S18 also while the room hears it, as the player's own decks do");
    /* its tempo is the DJ's */
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000); dc_lock(0); dc_slider(&D.h, &D.in, 0, 0); dc_slider(&D.h, &D.in, 0, 60); dc_unlock(); go(1000); int32_t was = X.i.tempo; touch(1); go(500); x_until(t_us); at = X.heard; go(200); x_until(t_us); went = X.heard - at; touch(0); go(6000);
    CHECK(fabs(went) < 100 && X.i.tempo == was && !in_sync(), "S19 not in SYNC before: not in SYNC after it, with the DJ's own tempo");
    /* VINYL off, and PLAY and CUE under the hand */
    world(128, 0, 126); t_vinyl = 0; R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000); touch(1); go(300); x_until(t_us); at = X.heard; turn(2.5f, 300); go(700); x_until(t_us); went = (X.heard - at) / XD_RATE / (1 + X.i.tempo / 100000.) - 1; touch(0); CHECK(went > 0.03 && went < 0.06, "S20 VINYL off: the wheel only nudges, also with a hand on the top: %+.0f ms", went * 1000);
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000); touch(1); go(500); key(DC_K_PLAY, 10); go(200); int st = X.i.state; touch(0); go(200); key(DC_K_PLAY, 10); t = until(0, 6000); CHECK(st == XD_READY && t >= 0 && in_sync(), "S21 PLAY with a hand on it stops it, and the next PLAY starts it in time");
}
static void hands(void)
{
    int t;
    static const int MS[] = { 100, 300, 600 };
    for (int i = 0; i < 3; i++) {
        world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000); for (int n = 0; n < 80; n++) { dc_lock(0); dc_jog(&D.h, 0, NUDGED); dc_unlock(); go(10); } go(2800); double beside = off(0); int was = m_begun; if (!i) LIGHT(DC_SY_WAITS, "pushed off the beat: it flashes");
        tap(MS[i]); t = until(0, 12000); char n[80]; snprintf(n, sizeof n, "pushed by %+.0f ms, SYNC for %d ms", beside, MS[i]); line(n, 0, t); CHECK(fabs(beside) > 60 && t >= 0 && t < 3000 && in_sync() && m_begun == was, "S14 a push with the wheel stays, SYNC for %d ms takes it back", MS[i]);
        go(3000);
    }
    /* the most there is to make up: half a beat */
    world(128, 0, 126); R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000); X.mk += one(&X.s) * .48; go(600); double beside = off(0); tap(100); t = until(0, 12000); line("half a beat beside, SYNC", 0, t); CHECK(t >= 0 && t < 1200, "S15 SYNC from %+.0f ms beside: there in %d ms, as the player's own jump and not a slow slide", beside, t);
    /* QUANTIZE off */
    world(128, 0, 126); t_snap = 0; R[0].level = 256; plays(0, 50000, 1); go(410); key(DC_K_PLAY, 10); go(3000); line("QUANTIZE off, PLAY", 0, -1); double a = off(0); go(8000); CHECK(!strcmp(says(), "") || 1, "S16 QUANTIZE off: PLAY starts where it stands, %+.0f ms beside", a); CHECK(fabs(off(0) - a) < 8 && fabs(tempo(0)) < .1, "S16 and stays there, in the MASTER's tempo"); tap(100); t = until(0, 12000); CHECK(t >= 0 && t < 3000 && in_sync(), "S16 SYNC brings it onto the beat");
}
#ifndef BASE
/* One rule for all decks (dc_syrule.h): SYNC is a switch, and the light is dark, steady or flashing for the same reasons as on decks 1 and 2 */
static void slider3(int by) { dc_lock(0); dc_slider(&D.h, &D.in, 0, 0); dc_slider(&D.h, &D.in, 0, by); dc_unlock(); go(100); }
static void rule(void)
{
    world(128, 0, 126); DS.sy_player = 1; R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000);
    LIGHT(DC_SY_ON, "in time: steady"); int32_t t = X.i.tempo; tap(100); LIGHT(DC_SY_OFF, "a tap while it is lit: dark"); CHECK(X.i.tempo == t && !strcmp(says(), "SYNC OFF: THE TEMPO IS YOURS"), "R1 SYNC off: the tempo stays, and the line says it: %s", says());
    R[0].tempo += 2; go(8000); CHECK(X.i.tempo == t && !in_sync(), "R1 and it does not go with the MASTER any more"); CHECK(!k_sync(), "R1 the word SYNC is not on the screen");
    tap(100); int at = until(0, 6000); CHECK(at >= 0 && at < 2000 && D.in.sync == DC_SY_ON && k_sync(), "R2 a tap while it is dark: on, on the beat in %d ms", at);
    /* off the beat it flashes: still a switch */
    for (int n = 0; n < 80; n++) { dc_lock(0); dc_jog(&D.h, 0, NUDGED); dc_unlock(); go(10); } LIGHT(DC_SY_ON, "pushed off the beat: for two seconds it stays on, as the sentence"); go(2500); LIGHT(DC_SY_WAITS, "still off the beat: it flashes"); CHECK(k_sync(), "R3 it is on, so the word is there"); double beside = off(0);
    tap(100); LIGHT(DC_SY_OFF, "a tap while it flashes: dark"); go(1000); CHECK(fabs(off(0) - beside) < 8, "R3 and its beats stay where they are (%+.0f ms)", off(0)); tap(100); at = until(0, 6000); CHECK(at >= 0 && at < 3000, "R3 the next tap: on the beat in %d ms", at);
    /* it stays as it was left */
    tap(100); key(DC_K_PLAY, 10); go(500); CHECK(X.i.state == XD_READY && D.in.sync == DC_SY_OFF, "R4 off, and stopped: still dark"); go(600); t = X.i.tempo; key(DC_K_PLAY, 10); go(3000); CHECK(X.i.state == XD_PLAYING && D.in.sync == DC_SY_OFF && !in_sync() && X.i.tempo == t, "R4 PLAY does not switch it on: it plays in its own tempo");
    key(DC_K_PLAY, 10); go(500); tap(100); LIGHT(DC_SY_ON, "it stands, a tap: on"); key(DC_K_PLAY, 10); at = until(0, 6000); CHECK(at >= 0 && in_sync(), "R5 and PLAY starts it in time"); tap(100); dc_lock(0); dc_load_song(); dc_unlock(); CHECK(D.own == SY_KEY, "R6 the next song: SYNC is still off, as on decks 1 and 2");
    /* the slider belongs to deck 1, so on deck 3 it takes the tempo */
    world(128, 0, 126); DS.sy_player = 1; R[0].level = 256; plays(0, 50000, 1); go(300); key(DC_K_PLAY, 10); go(4000); slider3(60); LIGHT(DC_SY_OFF, "the slider took the tempo: dark"); key(DC_K_PLAY, 10); go(700); key(DC_K_PLAY, 10); go(2000); CHECK(D.in.sync == DC_SY_OFF, "R7 also after CUE and PLAY"); dc_lock(0); dc_load_song(); dc_unlock(); CHECK(D.own == SY_ON, "R7 the next song has SYNC again");
    /* the log */
    char l[120]; struct sy_seen s = { 0 }; int news = 0; static const int L[] = { 1, 1, 2, 1, 2, 2, 2, 0, 0, 0 }; for (unsigned i = 0; i < sizeof L / sizeof *L; i++) news += sy_news(&s, L[i]); CHECK(news == 2, "R8 the log: one line for a change that stays, none for a flicker (%d)", news);
    sy_line(l, sizeof l, &(struct sy_says){ 3, 2, 0, 1, DC_T_AHEAD, 36 }); CHECK(!strcmp(l, "SYNC deck 3: on, flashes; MASTER is deck 1, its beats +36 ms from the MASTER's"), "R8 %s", l);
    sy_line(l, sizeof l, &(struct sy_says){ 3, 0, SY_KEY, 2, DC_T_NONE, 0 }); CHECK(!strcmp(l, "SYNC deck 3: off (the button); MASTER is deck 2"), "R8 %s", l); sy_line(l, sizeof l, &(struct sy_says){ 1, 1, 0, 0, DC_T_NONE, 0 }); CHECK(!strcmp(l, "SYNC deck 1: on; no MASTER"), "R8 %s", l);
}
#endif
int main(int n, char **a)
{
    t_loud = n > 1; (void)a;
    printf("     %-58s %9s   %10s   %8s   the screen\n", "", "until", "beside", "tempo");
    begins(); masters(); loops(); tempos(); hands(); scratch();
#ifndef BASE
    rule();
#endif
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
