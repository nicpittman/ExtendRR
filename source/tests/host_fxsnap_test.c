/* host_fxsnap_test.c -- ExtendRR: SNAPSHOTS of the FX page (src/mods/beatx/fx_snap.c) and a deck's beat loop for them (fx_loop.c),
 * on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The page is played by hand: what a press asks for is on at the next picture. At the end 200,000 presses at random: the tile that is
 * lit is what sounds, and the way back always leads to where the DJ was.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/xrr.h"
#include "../src/platform/decks.h"
#include "../src/platform/peek.h"

static int done, bad;
static void check(int ok, const char *what) { done++; bad += !ok; printf("%s %s\n", ok ? "PASS" : "FAIL", what); }

/* the player, for fx_loop.c */
static struct { int plays, level, loops; uint16_t n[2]; } D[2]; static int t_stock = 1, t_starts, t_exits;
static int t_loop(void *dj, int d, const uint16_t *n, int q, int x) { (void)dj; if (q != 1 || x) abort(); D[d].loops = 1; memcpy(D[d].n, n, 4); t_starts++; return 0; }
static int t_exit(void *dj, int d, int x) { (void)dj; if (x) abort(); D[d].loops = 0; t_exits++; return 0; }
#undef DJ_BEATLOOP
#define DJ_BEATLOOP ((uintptr_t)t_loop)
#undef DJ_LOOPEXIT
#define DJ_LOOPEXIT ((uintptr_t)t_exit)
#undef CALL
#define CALL(T, a) ((T)(a))
static int t_peek(uintptr_t a, uint32_t *w) { w[0] = !t_stock ? 0 : a == DJ_BEATLOOP ? DJ_BEATLOOP_W0 : DJ_LOOPEXIT_W0; w[1] = 0xe1a05001u; return 0; }
#define rrp_peek(a, w, n) t_peek(a, w)
void xrr_log(const char *f, ...) { (void)f; }
void *xrr_dj(void) { return D; }
int rrp_deck_status(int d, struct rrp_status *s) { memset(s, 0, sizeof *s); s->looping = (uint8_t)D[d].loops; s->beats_num = D[d].n[0]; s->beats_den = D[d].n[1]; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *w) { (void)w; memset(t, 0, sizeof *t); t->playing = D[d].plays; return 0; }
int rrp_deck_mix(int d, struct rrp_mix *m) { memset(m, 0, sizeof *m); m->level = (uint16_t)D[d].level; return 0; }
#include "../src/mods/beatx/fx_snap.c"
#include "../src/mods/beatx/fx_loop.c"

/* the page, for fx_snap.c */
static struct fx_snap P; static long t_now = 1000; static char t_said[96]; static struct fx_guest_bank B;
static struct fx_snap fx(int a, int b, int color) { struct fx_snap s = FX_SNAP_NONE; s.a = (int8_t)a; s.b = (int8_t)b; s.color = (int8_t)color; if (color) strcpy(s.cname, "NOISE"); s.cbank = 1; return s; }
static void look(int cur) { t_now += 40; fx_snap_look(&P, t_now); fx_snap_bank(&B, cur); }
static int press(int i, int down, int ms) { struct fx_snap to; int r = fx_snap_press(i, down, ms, t_now, &to, t_said, down ? sizeof t_said : 0); if (r) P = to; look(i); return r; }
static void tap(int i) { press(i, 1, 0); t_now += 90; press(i, 0, 90); }
static int lit(void) { int n = -1; for (int i = 0; i < FXB_N; i++) if (B.tile[i].is == FXG_ON) n = n < 0 ? i : 99; return n; }
static int is(struct fx_snap s) { return P.a == s.a && P.b == s.b && P.color == s.color; }
static void wait_ms(int ms) { t_now += ms; look(-1); }

static void words(void)
{
    char o[64]; struct fx_snap s = fx(1, -1, 0);
    { struct fx_snap none = FX_SNAP_NONE; check(none.loop_deck == -1 && !none.loop[0] && !none.loop[1], "an empty snapshot has no loop, and no deck for one"); }
    fx_snap_name(&s, o, sizeof o); check(!strcmp(o, "ECHO"), "one effect: its name"); s.beat = 3; fx_snap_words(&s, o, sizeof o); check(!strcmp(o, "ECHO 1/2 BEAT"), "with its BEAT at the foot");
    s.b = 7; s.pick[0] = -1; fx_snap_name(&s, o, sizeof o); check(!strcmp(o, "ECHO GATE"), "two: a line each");
    s.color = 2; strcpy(s.cname, "DUB ECHO"); fx_snap_name(&s, o, sizeof o); check(!strcmp(o, "ECHO +2 MORE"), "more: the first one, and how many"); fx_snap_words(&s, o, sizeof o);
    check(strstr(o, "COLOR DUB ECHO") != NULL, "all of them at the foot"); s = fx(-1, -1, 2); strcpy(s.cname, "DUB ECHO"); s.loop[0] = 1; s.loop[1] = 2; fx_snap_name(&s, o, sizeof o);
    check(!strcmp(o, "DUBECHO LOOP 1/2"), "a Color FX of two words and a loop: cut where the tile cuts"); s = fx(-1, -1, 0); s.loop[0] = 16; s.loop[1] = 1; fx_snap_name(&s, o, sizeof o); check(!strcmp(o, "LOOP 16"), "a loop alone");
    int fits = 1; for (int a = 0; a < FXT_N; a++) for (int b = -1; b < FXT_N; b++) for (int c = 0; c < 2; c++) { struct fx_guest_bank g; s = fx(a, b, c * 3); s.beat = 9; s.loop[0] = 1; s.loop[1] = 32; fx_snap_name(&s, o, sizeof o); fits &= strlen(o) < sizeof g.tile[0].name; }
    check(fits, "every name has room on its tile");
}
static void presses(void)
{
    P = FX_SNAP_NONE; look(0); check(B.tile[0].is == FXG_CANNOT && !strcmp(B.tile[0].name, "KEEP"), "nothing on: KEEP is dim"); tap(0); check(strstr(t_said, "Nothing is on: start") && lit() < 0, "a press keeps nothing");
    P = fx(1, -1, 0); look(0); check(B.tile[0].is == FXG_IDLE && strstr(B.help, "Press KEEP"), "ECHO on: KEEP can be pressed"); press(0, 1, 0); check(strstr(t_said, "Saved: ECHO") != NULL && lit() == 0 && is(fx(1, -1, 0)), "kept: its tile is lit, the sound is as it was");
    t_now += 2000; check(!press(0, 0, 2000), "that press held long: nothing ends");
    tap(0); check(is(fx(-1, -1, 0)) && lit() < 0, "again: it is off"); tap(0); check(is(fx(1, -1, 0)) && lit() == 0, "again: it is on"); wait_ms(5000); check(lit() == 0, "and stays lit");
    tap(0); P = fx(5, -1, 3); look(1); tap(1); P = fx(8, -1, 0); wait_ms(2000); check(lit() < 0, "the DJ chose another effect: no tile is lit");
    tap(0); check(is(fx(1, -1, 0)), "called back over ROLL"); tap(1); check(is(fx(5, -1, 3)) && lit() == 1, "from one snapshot to the next"); tap(1); check(is(fx(8, -1, 0)) && lit() < 0, "one push back: ROLL, as before the first of them");
    press(1, 1, 0); check(is(fx(5, -1, 3)), "held: on at once"); t_now += 700; press(1, 0, 700); check(is(fx(8, -1, 0)) && lit() < 0, "let go: as before");
    tap(0); press(1, 1, 0); t_now += 700; press(1, 0, 700); check(is(fx(1, -1, 0)) && lit() == 0, "held over another snapshot: that one is back"); tap(0); check(is(fx(8, -1, 0)), "and its own way back is not lost");
    P.beat = 7; look(0); tap(0); P.beat = 2; wait_ms(3000); check(lit() == 0, "BEAT moved meanwhile: it is still that snapshot"); tap(0);
    look(0); check(fx_snap_empty(0, t_said, sizeof t_said) && !fx_snap_empty(0, t_said, sizeof t_said), "SHIFT + PUSH empties it, once"); look(0); check(!strcmp(B.tile[0].name, "KEEP"), "KEEP again");
    check(!fx_snap_press(-1, 1, 0, 0, NULL, t_said, sizeof t_said) && !fx_snap_press(8, 1, 0, 0, NULL, t_said, sizeof t_said), "no such pad"); fx_snap_empty(1, t_said, sizeof t_said);
}
static void loops(void)
{
    uint16_t n[2], half[2] = { 1, 2 }, four[2] = { 4, 1 }, none[2] = { 0, 0 };
    t_stock = 0; check(!fx_loop_check() && !fx_loop_set(0, four) && !t_starts, "the player's calls are not the known ones: no loop is touched"); t_stock = 1; check(fx_loop_check(), "they are");
    D[0].plays = 1; D[0].level = 100; D[1].plays = 1; D[1].level = 200; check(fx_loop_deck(FXC_DECK1) == 0 && fx_loop_deck(FXC_DECK2) == 1 && fx_loop_deck(FXC_MASTER) == 1, "CH SELECT says which deck, at MASTER the louder one");
    D[1].plays = 0; check(fx_loop_deck(FXC_MASTER) == 0, "one that stands is not heard"); check(!fx_loop_set(1, half) && !D[1].loops, "no loop on a deck that stands");
    check(fx_loop_set(0, half) && D[0].loops && fx_loop_now(0, n) && n[0] == 1 && n[1] == 2, "half a beat, on deck 1"); int s = t_starts; fx_loop_set(0, half); check(t_starts == s, "it runs already: it is not started again");
    check(fx_loop_set(0, none) && !D[0].loops, "out of it"); int x = t_exits; fx_loop_set(0, none); check(t_exits == x, "once");
    fx_loop_set(0, half); t_loop(D, 0, four, 1, 0); fx_loop_set(0, none); check(D[0].loops && t_exits == x, "the DJ made another one of it: it goes on"); fx_loop_mine(0); fx_loop_set(0, none); check(!D[0].loops, "one that was kept ends with its snapshot");
    t_loop(D, 0, four, 1, 0); s = t_starts; x = t_exits; fx_loop_set(0, four); fx_loop_set(0, none); check(D[0].loops && t_starts == s && t_exits == x, "the DJ's own loop of the same length: not started again, and not ended with the snapshot"); D[0].loops = 0;
    D[0].loops = 1; D[0].n[0] = 7; D[0].n[1] = 0; check(!fx_loop_now(0, n) && !n[0], "a loop made by hand has no length in beats: it is not kept"); D[0].loops = 0;
}
/* on which deck the loop of a snapshot starts */
static struct fx_snap looped(int deck, int ch) { struct fx_snap s = fx(1, -1, 0); s.loop[0] = 1; s.loop[1] = 2; s.loop_deck = (int8_t)deck; s.loop_ch = (uint8_t)ch; return s; }
static void decks(void)
{
    struct fx_snap to; for (int i = 0; i < FXB_N; i++) fx_snap_empty(i, t_said, sizeof t_said);
    P = looped(0, 1); wait_ms(3000); tap(5); P = fx(8, -1, 0); wait_ms(3000);
    check(fx_snap_press(5, 1, 0, t_now, &to, t_said, sizeof t_said) == 1 && to.loop_deck == -1 && to.loop[1] == 2, "kept with its loop on the deck of CH SELECT: called back, it goes to the deck CH SELECT is at then"); P = to; look(5);
    P = looped(1, 0); wait_ms(3000); tap(6); P = looped(0, 1); P.a = 8; wait_ms(3000);
    check(fx_snap_press(6, 1, 0, t_now, &to, t_said, sizeof t_said) == 1 && to.loop_deck == 1, "kept with its loop on the other deck: it goes back to that one"); P = to; look(6); t_now += 90; fx_snap_press(6, 0, 90, t_now, &to, t_said, 0);
    check(fx_snap_press(6, 1, 0, t_now, &to, t_said, sizeof t_said) == 1 && to.loop_deck == 0, "the way back: a loop goes to the deck it was on, wherever CH SELECT is"); P = FX_SNAP_NONE; look(-1); fx_snap_press(6, 0, 90, t_now, &to, t_said, 0);
    fx_snap_empty(5, t_said, sizeof t_said); fx_snap_empty(6, t_said, sizeof t_said);
}
static void many(void)
{
    unsigned r = 7; int ok = 1, back = 1, base_known = 0; struct fx_snap base = FX_SNAP_NONE; P = FX_SNAP_NONE; wait_ms(9000);
    for (int k = 0; k < 200000; k++) {
        r = r * 1664525u + 1013904223u; int i = (int)(r >> 13 & 7), what = (int)(r >> 20 & 15), was = lit();
        if (what < 9) { if (was < 0) { base = P; base_known = 1; } int kept = strcmp(B.tile[i].name, "KEEP") != 0; if (!kept) { base = FX_SNAP_NONE; } tap(i); if (was == i && base_known) back &= is(base); if (lit() == 99) ok = 0; }
        else if (what < 11) { int from = lit(); struct fx_snap f = P; if (strcmp(B.tile[i].name, "KEEP") && from != i) { press(i, 1, 0); t_now += 500; press(i, 0, 500); ok &= is(f) && lit() == from; } }
        else if (what == 11) { fx_snap_empty(i, t_said, sizeof t_said); look(i); }
        else if (what == 12) { P = fx((int)(r >> 5 & 15) - 1, -1, (int)(r >> 9 & 3)); wait_ms(2000); }
        if (lit() >= 0 && lit() < 8 && !strcmp(B.tile[lit()].name, "KEEP")) ok = 0;
    }
    check(ok, "200,000 presses: at most one tile is lit, never an empty one, and a held one leaves everything as it was"); check(back, "and a second push always leads back");
}
int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    words(); presses(); loops(); decks(); many();
    printf("%s (%d checks, %d failures)\n", bad ? "RESULT FAIL" : "RESULT ALL_PASS", done, bad);
    return bad != 0;
}
