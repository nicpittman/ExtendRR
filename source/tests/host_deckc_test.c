/* host_deckc_test.c -- ExtendRR: host test of deck C's rule, hands and words (dc_core.c) and of its timing (dc_sync.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Whole little sets with the mixer's rule beside it (a place changes only at fader zero or in silence, as decks/xd_out.c does
 * it), then random hands by the ten thousand. The timing runs against a stand-in of the engine that has its real delays:
 * 139 ms made ahead, 20 to 90 ms after a jump, blocks of 1.45 ms, and a thread of ours that is late now and then.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/mods/deckc/dc_core.c"
#include "../src/mods/deckc/dc_pads.c"
#include "../src/mods/deckc/dc_cross.c"
#include "../src/mods/deckc/dc_sync.c"
#include "../src/mods/practice/bm_grid.c"

static int fails, checks;
#define CHECK(c, msg) do { checks++; if (c) printf("PASS %s\n", msg); else { fails++; printf("FAIL %s\n", msg); } } while (0)
static unsigned g_seed = 3; static unsigned rnd(void) { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 8; }

/* ---- the world around the rule ---- */
static struct dc H; static struct dc_in I; static int g_ask, g_n[DC_C_LAST + 1]; static int32_t g_v[DC_C_LAST + 1];
static void step(void)                              /* 10 ms */
{
    struct dc_cmd c;
    I.ms += 10;
    dc_tick(&H, &I);
    while (dc_take(&H, &c)) {
        g_n[c.op]++; g_v[c.op] = c.v;
        if (c.op == DC_C_PLACE) g_ask = c.v;
        if (c.op == DC_C_LOAD) I.x = DC_X_LOADS;
        if (c.op == DC_C_PLAY) I.x = I.x == DC_X_PLAYS ? DC_X_STANDS : DC_X_PLAYS;
        if (c.op == DC_C_CUE) I.x = DC_X_STANDS;
        if (c.op == DC_C_EJECT) I.x = DC_X_NONE;
        if (c.op == DC_C_LOAD) I.cue = 1;
        if (c.op == DC_C_PHONES) I.cue = !I.cue;
    }
    if (g_ask != I.seat) {                          /* xd_out.c's seat() */
        int s = I.seat >= 0 ? I.seat : g_ask;
        if (I.d[s].level == 0 || (I.seat >= 0 && I.x != DC_X_PLAYS && !I.d[s].plays)) I.seat = (int8_t)(I.seat >= 0 ? -1 : g_ask);
    }
}
static void run(int ms) { for (; ms > 0; ms -= 10) step(); }
static void world(int mode) { dc_init(&H); memset(&I, 0, sizeof I); I.mode = (uint8_t)mode; I.power = DC_P_ALL; I.seat = -1; I.cue = 1; g_ask = -1; I.ms = 1000; memset(g_n, 0, sizeof g_n); }
static void deck(int d, int loaded, int plays, int level, unsigned song) { I.d[d].loaded = (uint8_t)loaded; I.d[d].plays = (uint8_t)plays; I.d[d].level = level; I.d[d].song = song; }
static const char *say(void) { static struct dc_words w; struct dc_more m = { 0 }; dc_words(&H, &I, &m, &w); return w.say; }
#define SAYS(t) (!strcmp(say(), t) ? 1 : (printf("     it says: %s\n", say()), 0))

static void hands(void)
{
    world(DC_OFF); deck(0, 1, 1, 256, 7); I.hand = DC_H_TAP; CHECK(!dc_press(&H, &I, DC_K_LOAD, 0, 1) && !dc_press(&H, &I, DC_K_VINYL, 0, 0) && !dc_press(&H, &I, DC_K_PLAY, 0, 0) && !dc_press(&H, &I, DC_K_DECK, 0, 0) && !dc_slider(&H, &I, 0, 5) && !dc_jog(&H, 0, 100), "R1 off: every key is the player's");
    world(DC_PHONES); deck(0, 1, 0, 0, 7); deck(1, 1, 1, 256, 8); step();
    CHECK(dc_press(&H, &I, DC_K_LOAD, 1, 1) && H.side == 0, "R2 SHIFT + LOAD 2, or 1: kept, and always the left side works deck 3"); step(); CHECK(g_n[DC_C_LOAD] == 1 && I.x == DC_X_LOADS && dc_press(&H, &I, DC_K_PLAY, 0, 0) && SAYS("THE SONG IS STILL LOADING"), "R2 PLAY while it loads: says so");
    I.x = DC_X_STANDS; run(3000); CHECK(SAYS("ONLY IN THE HEADPHONES") && !dc_press(&H, &I, DC_K_PLAY, 1, 0) && dc_press(&H, &I, DC_K_PLAY, 0, 0), "R3 PLAY 2 is deck 2's, PLAY 1 is deck 3's"); step(); CHECK(I.x == DC_X_PLAYS, "R3 it plays");
    CHECK(dc_press(&H, &I, DC_K_MASTER, 0, 0) && SAYS("DECK 3 CANNOT BE MASTER YET") && !dc_press(&H, &I, DC_K_MASTER, 1, 0), "R3 MASTER on its side: it says that deck 3 follows; on the right side it is the player's"); CHECK(dc_press(&H, &I, DC_K_OTHER, 0, 0) && SAYS("NOT ON DECK 3 YET") && !dc_press(&H, &I, DC_K_OTHER, 1, 0) && dc_press(&H, &I, DC_K_TOUCH, 0, 0) && dc_jog(&H, 0, 500) && dc_jog(&H, 0, 700) && !dc_jog(&H, 1, 500), "R3 pads and loops of that side say NOT ON DECK 3 YET; the other side is free");
    step(); CHECK(g_n[DC_C_JOG] == 1 && g_v[DC_C_JOG] == 1200, "R3 the wheel's way is added up");
    run(5000); CHECK(g_ask == -1 && I.seat == -1 && !g_n[DC_C_PLACE], "R4 headphones only: with deck 1 empty it never asks for a place in the mixer");
    CHECK(!dc_slider(&H, &I, 1, 100) && dc_slider(&H, &I, 0, 200) && dc_slider(&H, &I, 0, 260), "R5 the slider of its side is kept"); step(); CHECK(g_v[DC_C_TEMPO] == 60, "R5 and moves deck 3 by as much");
    CHECK(dc_press(&H, &I, DC_K_VINYL, 0, 0) && H.side == -1 && dc_slider(&H, &I, 0, 240) && SAYS("DECK 1: MOVE TEMPO BACK TO ITS LAST VALUE") && !dc_slider(&H, &I, 0, 190) && !dc_slider(&H, &I, 0, 300), "R5 back to deck 1: its slider does nothing until it is where it was, then it is the player's");
    CHECK(!dc_press(&H, &I, DC_K_VINYL, 1, 0) && !dc_press(&H, &I, DC_K_VINYL, 1, 1) && H.side == -1, "R6 VINYL 2 is the player's, with SHIFT and without"); CHECK(!dc_press(&H, &I, DC_K_VINYL, 0, 1) && H.side == -1, "R6 SHIFT + VINYL 1 with the hands on deck 1: the player's vinyl mode"); CHECK(dc_press(&H, &I, DC_K_VINYL, 0, 0) && H.side == 0 && dc_press(&H, &I, DC_K_BACK, 0, 1) && H.side == -1 && !dc_press(&H, &I, DC_K_BACK, 0, 1), "R6 SHIFT + VINYL 1, SHIFT + BACK: hands on, off; again: the player's"); step(); CHECK(I.x == DC_X_PLAYS && !g_n[DC_C_EJECT], "R6 it plays on");
    dc_press(&H, &I, DC_K_VINYL, 0, 0); dc_press(&H, &I, DC_K_PLAY, 0, 0); step(); dc_press(&H, &I, DC_K_BACK, 0, 1); step(); CHECK(I.x == DC_X_STANDS && H.side == -1 && !g_n[DC_C_EJECT], "R6 it stands: SHIFT + BACK gives the hands back, the song stays"); I.x = DC_X_NONE;
    CHECK(dc_press(&H, &I, DC_K_VINYL, 0, 0) && H.side == 0 && dc_press(&H, &I, DC_K_PLAY, 0, 0) && SAYS("NO SONG ON DECK 3: SHIFT + LOAD") && dc_slider(&H, &I, 0, 500) && dc_jog(&H, 0, 50), "R7 no song on it: the side is deck 3's all the same, and PLAY says how one comes"); step(); CHECK(!g_n[DC_C_EJECT] || I.x == DC_X_NONE, "R7 nothing else happens");
}
static void places(void)
{
    /* the plain way: deck 1 is faded out, stopped, C comes in on its fader */
    world(DC_MIX); deck(1, 1, 1, 256, 7); deck(0, 1, 1, 256, 8); run(100);
    dc_press(&H, &I, DC_K_LOAD, 1, 1); step(); I.x = DC_X_STANDS; run(100); CHECK(g_ask == -1 && SAYS("WAITS: FADE DECK 1 OUT AND STOP IT"), "S1 both busy: it waits and says so");
    dc_press(&H, &I, DC_K_PLAY, 0, 0); run(50); CHECK(I.x == DC_X_PLAYS, "S1 it runs in the headphones meanwhile");
    I.d[0].level = 0; run(500); CHECK(g_ask == -1 && SAYS("PLAY: DECK 1 STOPS, FADER 1 IS FOR DECK 3"), "S2 faded out but it still runs: not yet"); I.d[0].level = 200; run(100); CHECK(g_ask == -1 && I.seat == -1, "S2 up again before a drop: the old song");
    I.d[0].level = 0; run(100); CHECK(!dc_press(&H, &I, DC_K_PLAY, 0, 0), "S2 now PLAY is deck 1's"); I.d[0].plays = 0; run(30); CHECK(I.seat == 0 && I.x == DC_X_PLAYS && SAYS("PUSH FADER 1 UP"), "S3 it stopped: C has the place, still running");
    I.d[0].level = 256; run(50); CHECK(SAYS("THE ROOM HEARS DECK 3 ON FADER 1") && dc_press(&H, &I, DC_K_LOAD, 0, 1) && SAYS("THE ROOM HEARS IT: FADE IT OUT FIRST"), "S3 fader up: the room hears it; another song for C is refused"); step(); CHECK(g_n[DC_C_LOAD] == 1, "S3 nothing was loaded");
    I.d[0].level = 0; run(300); I.d[0].level = 256; run(50); CHECK(I.seat == 0 && I.x == DC_X_PLAYS, "S4 a cut of C itself: down and up, still C");
    CHECK(!dc_press(&H, &I, DC_K_LOAD, 0, 0) && H.side == 0, "S5 LOAD 1: the player loads deck 1, the hands stay on what the room hears"); deck(0, 1, 0, 256, 9); run(3000); CHECK(I.seat == 0 && H.side == 0 && SAYS("FADER 1 DOWN: DECK 1 RETURNS"), "S5 with the fader up C keeps the place");
    I.d[0].level = 0; run(50); CHECK(I.seat == -1 && H.side == -1 && I.x == DC_X_NONE, "S5 faded out: deck 1 has its place again, C is put away"); I.d[0].plays = 1; I.d[0].level = 256; run(1000); CHECK(I.seat == -1, "S5 deck 1 plays its next song");
    /* only deck 2 is empty: that is not deck 3's side */
    world(DC_MIX); deck(0, 1, 1, 256, 7); deck(1, 0, 0, 0, 0); run(50); dc_press(&H, &I, DC_K_LOAD, 1, 1); step(); I.x = DC_X_STANDS; run(500); CHECK(H.side == 0 && I.seat == -1 && g_ask == -1 && SAYS("WAITS: FADE DECK 1 OUT AND STOP IT"), "S6 deck 2 is empty, deck 1 is not: the left side is deck 3, so it waits for fader 1");
    world(DC_MIX); I.any = 1; deck(0, 1, 1, 256, 7); deck(1, 0, 0, 0, 0); run(50); dc_press(&H, &I, DC_K_LOAD, 0, 1); H.side = -1; step(); I.x = DC_X_PLAYS; run(50); CHECK(I.seat == 1, "S6 the deck test, which needs no buttons, takes either");
    /* a deck that stands there with a song for later */
    world(DC_MIX); deck(1, 1, 1, 256, 7); deck(0, 1, 0, 0, 8); run(50); dc_press(&H, &I, DC_K_LOAD, 0, 1); step(); I.x = DC_X_STANDS; run(50); CHECK(I.seat == 0, "S7 the hands are on deck 3: it has fader 1, also with a song waiting on deck 1"); I.d[0].plays = 1; run(50); CHECK(I.seat == -1, "S7 deck 1 starts: it has its place again"); I.d[0].plays = 0; run(500); CHECK(I.seat == -1, "S7 and C does not take it a second time");
    /* fader not quite down */
    world(DC_MIX); deck(1, 1, 1, 256, 7); deck(0, 0, 0, 1, 0); run(50); dc_press(&H, &I, DC_K_LOAD, 1, 1); step(); I.x = DC_X_STANDS; dc_press(&H, &I, DC_K_PLAY, 0, 0); step(); run(50); int one = I.seat == -1 && SAYS("PULL FADER 1 ALL THE WAY DOWN"); I.d[0].level = 0; run(20); CHECK(one && I.seat == 0, "S9 a fader that is only nearly down: it asks, and gets it at zero");
    /* headphones first: whatever the faders and decks do while it is switched on, loaded and played: nobody touched a fader, so the room hears nothing */
    int leaks = 0, seats = 0; static const int L[] = { 0, 1, 2, 3, 40, 256 };
    for (int v = 0; v < 6 * 6 * 4 * 2 * 2; v++) {
        world(v & 1 ? DC_MIX : DC_PHONES); deck(1, 1, v >> 1 & 1, L[v / 8 % 6], 7); deck(0, v >> 2 & 1, 0, L[v / 48 % 6], 8); run(50);
        dc_press(&H, &I, DC_K_LOAD, v / 8 & 1, 1); step(); I.x = DC_X_STANDS; run(100); dc_press(&H, &I, DC_K_PLAY, H.side >= 0 ? H.side : 0, 0);
        for (int n = 0; n < 500; n++) { step(); if (I.seat >= 0) { seats++; leaks += I.x == DC_X_PLAYS && I.d[I.seat].level > 0; } }
    }
    CHECK(!leaks && seats, "S11 switched on, loaded and played with no fader touched: the room never hears it");
    /* the processor */
    world(DC_MIX); deck(1, 1, 1, 256, 7); I.power = DC_P_NONE; I.view = 2; run(50); int no = dc_press(&H, &I, DC_K_LOAD, 1, 1) && SAYS("THE PLAYER IS TOO BUSY: CLOSE VJ VIEW"); step(); I.view = 0;
    CHECK(no && !g_n[DC_C_LOAD] && H.side == -1 && dc_press(&H, &I, DC_K_LOAD, 1, 1) && SAYS("THE PLAYER IS TOO BUSY FOR DECK 3"), "S10 the processor is full: no song comes, it says why and which view to close; LOAD does not reach the player either");
    I.power = DC_P_PLAIN; dc_press(&H, &I, DC_K_LOAD, 1, 1); step(); I.x = DC_X_STANDS; no = g_n[DC_C_LOAD] == 1; dc_press(&H, &I, DC_K_MT, 0, 0); step(); CHECK(no && !g_n[DC_C_MT] && SAYS("THE PLAYER IS TOO BUSY FOR MASTER TEMPO"), "S10 room for the cheap way only: the song comes, Master Tempo does not");
    I.mt = 1; dc_press(&H, &I, DC_K_MT, 0, 0); step(); CHECK(g_n[DC_C_MT] == 1, "S10 switching it off always works");
    I.x = DC_X_FAILED; struct dc_words w; struct dc_more m = { .why = XD_W_STICK }; dc_words(&H, &I, &m, &w); CHECK(!strcmp(w.say, "THE STICK WAS PULLED OUT") && w.warn, "S9 a failed song says why");
    I.x = DC_X_PLAYS; m = (struct dc_more){ .mixing_at_master = 1 }; dc_words(&H, &I, &m, &w); int q = !strstr(w.say, "MIXING"); m.listens = 1; dc_words(&H, &I, &m, &w); q &= !strcmp(w.say, "HEADPHONES: TURN MIXING TOWARDS CUE") && w.strong && !w.warn; I.d[0].level = 100; dc_words(&H, &I, &m, &w); CHECK(q && w.air == 1 && w.phones && !strstr(w.say, "MIXING"), "S9 MIXING at MASTER: what helps is said right after PLAY only, and not once the room hears it");
}
/* any hands: the rules that must hold at every moment */
static void any_hands(void)
{
    int bad_cover = 0, bad_side = 0, bad_load = 0, bad_jump = 0, took = 0, aired = 0; int32_t real[2] = { 0, 0 }, slider[2] = { 0, 0 };
    world(DC_MIX);
    for (int k = 0; k < 400000; k++) {
        int d = (int)(rnd() & 1), was = I.seat, up[2] = { I.d[0].level > DC_DOWN, I.d[1].level > DC_DOWN }, own[2] = { I.d[0].plays, I.d[1].plays }; uint8_t x = I.x;
        switch (rnd() % 24) {
        case 0: case 1: I.d[d].level = 0; break; case 2: I.d[d].level = 256; break; case 3: I.d[d].level = (int)(rnd() % 4); I.hand = (uint8_t)(rnd() % 3); I.act = (int8_t)(rnd() % 3 - 1); I.lock = rnd() & 1; break;
        case 4: I.d[d].plays = I.d[d].loaded && !I.d[d].plays; break; case 5: if (rnd() % 4 == 0) deck(d, 1, 0, I.d[d].level, 1 + rnd() % 5); break; case 6: if (rnd() % 8 == 0) deck(d, 0, 0, I.d[d].level, 0); break;
        case 7: if (I.x == DC_X_LOADS) I.x = rnd() % 5 ? DC_X_STANDS : DC_X_FAILED; break; case 8: if (I.x == DC_X_PLAYS && rnd() % 6 == 0) I.x = DC_X_STANDS; break;
        case 9: case 10: slider[d] = (int32_t)(rnd() % 2001) - 1000; if (!dc_slider(&H, &I, d, slider[d])) { if (!own[d] || H.side != d) real[d] = slider[d]; } break;
        case 11: dc_jog(&H, d, 100); break;
        default: { int key = (int)(rnd() % 9), sh = rnd() % 3 == 0, loads = g_n[DC_C_LOAD]; int took_it = dc_press(&H, &I, key, d, sh); if (!took_it && key == DC_K_PLAY && !sh && I.d[d].loaded) I.d[d].plays = !I.d[d].plays;
            (void)loads; if (key == DC_K_LOAD && sh && was >= 0 && x == DC_X_PLAYS && I.d[was].level > DC_DOWN && H.n && H.cmd[H.n - 1].op == DC_C_LOAD) bad_load++; } }
        step();
        if (was < 0 && I.seat >= 0) { took++; if (I.d[I.seat].plays) bad_cover++; }          /* only an empty deck's place is ever taken */
        if (I.seat >= 0 && was != I.seat && up[I.seat] && I.d[I.seat].level > DC_DOWN && x == DC_X_PLAYS && own[I.seat]) bad_cover++;
        if (I.seat >= 0 && H.side >= 0 && H.side != I.seat) { step(); if (I.seat >= 0 && H.side >= 0 && H.side != I.seat) bad_side++; }
        aired += I.seat >= 0 && I.d[I.seat].level > DC_DOWN && I.x == DC_X_PLAYS;
        if (H.n) bad_jump++;
    }
    char t[160]; snprintf(t, sizeof t, "T1 400000 random moves: a place was taken %d times, never one of a deck that plays (%d); buttons and fader on one side (%d); no song loaded over what the room hears (%d)", took, bad_cover, bad_side, bad_load);
    CHECK(took > 300 && aired > 300 && !bad_cover && !bad_side && !bad_load && !bad_jump, t); (void)real;
}

/* ---- the timing ---- */
struct song { struct bm_beat b[700]; int n; };
static int g_read(void *c, uint32_t i, struct bm_beat *o) { *o = ((struct song *)c)->b[i]; return 0; }
static void song(struct song *s, double bpm, int first, int bars) { s->n = 700; for (int i = 0; i < 700; i++) s->b[i] = (struct bm_beat){ (uint16_t)(bars ? i % 4 + 1 : 0), (uint16_t)(bpm * 100 + 0.5), (uint32_t)fmax(0, first + i * 60000.0 / bpm + 0.5) }; }          /* a beat before the start of the song: at its start */
#define AHEAD 96
static struct { double t, tempo, bend, mk; double ring[AHEAD]; int in, out; double go; double go_at; int went, play, vol; double heard; int moves; double opened; double sped; } E;      /* t: s */
static void engine_to(double t)                     /* blocks come in time; what is made is made at once, so far ahead as there is room */
{
    while (E.t < t) {
        if (!E.went && E.t >= E.go_at) { E.mk = E.go; E.in = E.out = 0; E.went = 1; }
        while (E.went && E.in - E.out < AHEAD) { E.ring[E.in++ % AHEAD] = E.mk; E.mk += 64 * (1 + (E.tempo + E.bend) / 1e5); }
        if (E.play && E.went) { E.heard = E.ring[E.out++ % AHEAD]; E.moves = 1; E.sped = 1 + E.tempo / 1e5; }
        E.t += 64 / 44100.0;
    }
}
static void orders(const struct dc_do *o)
{
    if (o->tempo_set) E.tempo = o->tempo;
    if (o->bend_set) E.bend = o->bend;
    if (o->seek_set) { E.go = o->seek; E.go_at = E.t + 0.02 + (rnd() % 70) / 1000.0; E.went = 0; E.moves = 0; }
    if (o->volume_set) { E.vol = o->volume; if (o->volume && E.opened == 0) E.opened = E.t; }
    if (o->play_set) E.play = 1;
}
static double g_slide, g_slide_at, g_slide_for;      /* the other deck's slider: to so many % more, from then on, in so many seconds */
static double slid(double t) { double x = t - g_slide_at; return !g_slide || x < 0 ? 0 : x < g_slide_for ? x * x / 2 / g_slide_for * g_slide / 100 : (x - g_slide_for / 2) * g_slide / 100; }      /* s that it is further */
static double slid_now(double t) { double x = t - g_slide_at; return !g_slide || x < 0 ? 0 : x < g_slide_for ? x / g_slide_for * g_slide / 100 : g_slide / 100; }
/* One start, and then 40 s. -> how far the first beat is from the room's, at the bar; worst later; in ms */
static int one(double room_bpm, double room_tempo, double bpm, int bars, double cue_beats, double press, double jump_at, double jump_beats, double *at_bar, double *later, double *waits, int *time)
{
    static struct song r, c; struct bm_grid gr = { .read = g_read, .ctx = &r, .n = 700 }, gc = { .read = g_read, .ctx = &c, .n = 700 };
    song(&r, room_bpm, 213, bars); song(&c, bpm, 77, bars); memset(&E, 0, sizeof E);
    static struct dc_sync s; struct dc_do o; struct dc_look l = { 0 }; double t = press, off = 20000; int32_t cue = (int32_t)((77 + cue_beats * 60000 / bpm) * 44.1); int st = -1; double jumped = 0;
    *at_bar = 1e9; *later = 0; E.t = t;
    for (double end = press + 40; t < end; t += rnd() % 40 ? 0.0101 : 0.035) {
        engine_to(t);
        double sp = room_tempo * 44100; if (jump_at > 0 && t > press + jump_at && jumped == 0) jumped = jump_beats * 60 / room_bpm * 44100;
        double rp = off + (floor(t * 44100 / 64) * 64 / 44100 + slid(t)) * sp + jumped; uint32_t bar = 0; int64_t q = 0;
        l.us = (int64_t)(t * 1e6); l.room = !bm_grid_at(&gr, (int32_t)rp, &q, &bar); l.room_q16 = q; l.room_bar = bar; l.room_bpm = (uint32_t)(room_bpm * room_tempo * (1 + slid_now(t - 0.03)) * 100 + 0.5);
        l.moves = E.moves; l.pos = (int32_t)(E.heard + 64 * E.sped);
        if (st < 0) { st = dc_sync_start(&s, &l, &gc, (uint32_t)(bpm * 100 + 0.5), cue, 0, &o); orders(&o); continue; }
        dc_sync_step(&s, &l, &gc, &o); orders(&o);
        if (!st) return 0;
        if (E.opened > 0 && E.moves) {                                         /* true distance: song beats against room beats, exact */
            double rb = (rp / 44.1 - 213) / (60000 / room_bpm), cb = (l.pos / 44.1 - 77) / (60000 / bpm), k = s.k2 / 2.0, e = rb - (cb / k), whole = bars && k == 1 ? 4 : k == 2 ? 0.5 : 1; e -= floor(e / whole + 0.5) * whole; double ms = fabs(e) * 60000 / (room_bpm * room_tempo);
            if (*at_bar > 1e8) { *at_bar = ms; *waits = E.opened - press; }
            else if ((jumped == 0 || t > press + jump_at + 1) && ms > *later) *later = ms;
            if (t > press + 5) *time = dc_sync_time(&s, &l, &gc);
        }
    }
    return 1;
}
/* PLAY at once. beside: so many of the room's beats after a beat of it the hand comes. -> dc_sync_now; *sound: ms until something is heard, *first: ms beside the beat then,
 * *place: ms of the song between where it stood and what is heard first, *late: ms until it is on the beat for good, *worst: ms beside after 3 s */
static struct dc_sync N;                         /* one deck: what a start has shown of the way to its first sound is there at the next */
static int now(double room_bpm, double bpm, double cue_beats, double beside, int made, double *sound, double *first, double *place, double *late, double *worst)
{
    static struct song r, c; struct bm_grid gr = { .read = g_read, .ctx = &r, .n = 700 }, gc = { .read = g_read, .ctx = &c, .n = 700 };
    song(&r, room_bpm, 213, 1); song(&c, bpm, 77, 1); memset(&E, 0, sizeof E);
    struct dc_do o; struct dc_look l = { 0 }; int32_t cue = (int32_t)((77 + cue_beats * 60000 / bpm) * 44.1), t0 = 0; int k2 = 2, st = -1; double press = (213 + (12 + beside) * 60000 / room_bpm) / 1000, t = press;
    if (dc_sync_match((uint32_t)(room_bpm * 100 + 0.5), (uint32_t)(bpm * 100 + 0.5), &t0, &k2)) t0 = 0;
    E.t = t - 0.3; E.go = cue; E.go_at = t - 0.25; E.tempo = t0; *sound = -1; *late = *worst = 0;          /* it stands there, its sound is made */
    for (double end = press + 12; t < end; t += rnd() % 40 ? 0.0101 : 0.035) {
        engine_to(t);
        double rp = floor(t * 44100 / 64) * 64; uint32_t bar = 0; int64_t q = 0;
        l.us = (int64_t)(t * 1e6); l.room = !bm_grid_at(&gr, (int32_t)rp, &q, &bar); l.room_q16 = q; l.room_bar = bar; l.room_bpm = (uint32_t)(room_bpm * 100 + 0.5); l.moves = E.moves; l.pos = (int32_t)(E.heard + 64 * E.sped);
        if (st < 0) { if (!made) { o = (struct dc_do){ .seek_set = 1, .seek = cue }; orders(&o); } st = dc_sync_now(&N, &l, &gc, (uint32_t)(bpm * 100 + 0.5), cue, t0, made, &o); orders(&o); E.moves = 0; continue; }
        if (!E.moves) { dc_sync_step(&N, &l, &gc, &o); orders(&o); continue; }
        double rb = (rp / 44.1 - 213) / (60000 / room_bpm), cb = (l.pos / 44.1 - 77) / (60000 / bpm), k = N.k2 / 2.0, e = rb - cb / k, whole = k == 2 ? 0.5 : 1; e -= floor(e / whole + 0.5) * whole; double ms = fabs(e) * 60000 / room_bpm;
        if (*sound < 0) { *sound = (t - press) * 1000; *first = ms; *place = (l.pos - cue) / 44.1; }
        if (ms > 6) *late = (t - press) * 1000;
        if (t > press + 3 && ms > *worst) *worst = ms;
        dc_sync_step(&N, &l, &gc, &o); orders(&o);
    }
    return st;
}
static void at_once(void)
{
    double s, f, p, la, w, ms = 0, mf = 0, mp = 0, ml = 0, mw = 0, js = 0, jf = 0, jl = 0, jp = 0; int n = 0, j = 0, bad = 0; char t[260];
    memset(&N, 0, sizeof N);
    for (int k = 0; k < 120; k++) {              /* the hand is on the beat, within 25 ms: nothing of the song is left out */
        double rb = 85 + rnd() % 90, cb = rb * (0.88 + (rnd() % 240) / 1000.0), by = ((int)(rnd() % 50) - 25) / 60000.0 * rb;
        bad += now(rb, cb, rnd() % 40, by, 1, &s, &f, &p, &la, &w) != 1; n++;
        if (s > ms) ms = s; if (f > mf) mf = f; if (fabs(p) > mp) mp = fabs(p); if (la > ml) ml = la; if (w > mw) mw = w;
    }
    snprintf(t, sizeof t, "U7 PLAY on the beat, %d times: heard after %.0f ms at most, from where it stands (%.1f ms), %.0f ms beside the beat at most; on it after %.1f s, then within %.1f ms", n, ms, mp, mf, ml / 1000, mw);
    CHECK(!bad && ms < 40 && mp < 45 && mf < 30 && ml < 900 && mw < 6, t);
    for (int k = 0; k < 120; k++) {              /* the hand is anywhere, and hot cues, whose sound has to be made first */
        double rb = 85 + rnd() % 90, cb = rb * (0.88 + (rnd() % 240) / 1000.0);
        bad += now(rb, cb, 4 + rnd() % 40, (rnd() % 100) / 100.0, k & 1, &s, &f, &p, &la, &w) != 1; j++;
        if (s > js) js = s; if (f > jf) jf = f; if (fabs(p) * 2 * cb / 60000 > jp) jp = fabs(p) * 2 * cb / 60000; if (la > jl) jl = la; if (w > mw) mw = w;
    }
    snprintf(t, sizeof t, "U7 PLAY anywhere, and a hot cue, %d times: heard after %.0f ms at most, never more than half a beat away (%.2f of it), %.0f ms beside the beat at most; on it after %.1f s, then within %.1f ms", j, js, jp, jf, jl / 1000, mw);
    CHECK(!bad && js < 140 && jp < 1.35 && jf < 60 && jl < 1300 && mw < 6, t);
    int one2 = now(140, 72, 8, 0.4, 1, &s, &f, &p, &la, &w), a = w < 6 && s < 140, two = now(70, 138, 9, 0.45, 1, &s, &f, &p, &la, &w); snprintf(t, sizeof t, "U7 half and twice the tempo as well: %.0f ms, within %.1f ms", s, w); CHECK(one2 == 1 && two == 1 && a && w < 6 && s < 140 && fabs(p) < 60000 / 138.0 * 0.8, t);
    struct dc_look l = { .us = 1000000 }; struct dc_do o; static struct song c; song(&c, 128, 77, 1); struct bm_grid gc = { .read = g_read, .ctx = &c, .n = 700 };
    CHECK(!dc_sync_now(&N, &l, &gc, 12800, 5000, 1500, 1, &o) && o.play_set && !o.seek_set && !o.tempo_set && o.volume && N.st == DC_S_FREE, "U8 nothing plays: at once, from the very place, with its own tempo and nothing made anew");
    l.room = 1; l.room_bpm = 12800; l.room_q16 = 65536 * 8 + 30000; l.room_bar = 1;
    CHECK(!dc_sync_now(&N, &l, NULL, 12800, 5000, 0, 1, &o) && o.play_set && !o.seek_set && !o.bend && N.st == DC_S_FREE, "U8 QUANTIZE off: exactly from where it stands, at once");
    CHECK(!dc_sync_now(&N, &l, NULL, 12600, 5000, 0, 1, &o) && o.seek_set && o.seek == 5000 && o.tempo_set && o.tempo > 1500, "U8 and with the MASTER's tempo if it had another one");
    CHECK(!dc_sync_now(&N, &l, &gc, 16500, 5000, 0, 1, &o) && o.play_set && !o.seek_set && !o.tempo_set, "U8 too far apart: at once with its own");
}
static void timing(void)
{
    double a, l, w, wa = 0, wl = 0, ww = 0, sa = 0; int time = 0, in = 0, n = 0; char t[200];
    for (int k = 0; k < 120; k++) {
        double rb = 85 + rnd() % 90, rt = 1 + ((int)(rnd() % 1600) - 800) / 1e4, cb = rb * rt * (0.88 + (rnd() % 240) / 1000.0);
        if (!one(rb, rt, cb, k % 5 != 0, rnd() % 40, 5 + (rnd() % 4000) / 1000.0, 0, 0, &a, &l, &w, &time)) continue;
        n++; sa += a; if (a > wa) wa = a; if (l > wl) wl = l; if (w > ww) ww = w; in += time == DC_T_IN;
    }
    snprintf(t, sizeof t, "U1 %d starts at 85 to 174 BPM: on the bar within %.1f ms at worst, %.2f ms on average; 40 s later never more than %.1f ms off; heard after %.1f s at most", n, wa, sa / n, wl, ww); CHECK(n == 120 && wa < 5 && sa / n < 1.6 && wl < 6 && in == n, t);
    one(140, 1, 72, 1, 8, 6, 0, 0, &a, &l, &w, &time); snprintf(t, sizeof t, "U2 half the tempo, 72 against 140: %.1f ms, later %.1f", a, l); CHECK(a < 5 && l < 6 && time == DC_T_IN, t);
    one(70, 1, 138, 1, 8, 6, 0, 0, &a, &l, &w, &time); snprintf(t, sizeof t, "U2 twice the tempo, 138 against 70: %.1f ms, later %.1f", a, l); CHECK(a < 5 && l < 6 && time == DC_T_IN, t);
    int st = one(100, 1, 135, 1, 8, 6, 0, 0, &a, &l, &w, &time); CHECK(!st && E.vol && E.play && E.tempo == 0, "U2 100 against 135: too far apart, it starts at once with its own tempo");
    one(125, 1.013, 128, 1, 0, 6, 12, 8, &a, &l, &w, &time); snprintf(t, sizeof t, "U3 the room jumps two bars while both play: still %.1f ms", l); CHECK(l < 6 && time == DC_T_IN, t);
    one(125, 1, 128, 1, 0, 6, 0.7, 4, &a, &l, &w, &time); snprintf(t, sizeof t, "U3 the room jumps a bar while it waits: %.1f ms at the bar, later %.1f", a, l); CHECK(a < 6 && l < 6 && time == DC_T_IN, t);
    one(125, 1, 128, 1, 0, 6, 0.4, 1.37, &a, &l, &w, &time); snprintf(t, sizeof t, "U3 or to somewhere else: %.1f ms, later %.1f", a, l); CHECK(l < 8 && time == DC_T_IN, t);
    one(125, 1, 128, 1, 0, 6, 12, 0.3, &a, &l, &w, &time); CHECK(time == DC_T_AHEAD || time == DC_T_BEHIND, "U4 the other deck is moved off its beat: the screen says so, and it is not chased");
    g_slide = 2; g_slide_at = 18; g_slide_for = 0.001;
    one(125, 1, 128, 1, 0, 6, 0, 0, &a, &l, &w, &time); snprintf(t, sizeof t, "U6 the other deck gets 2 %% faster at once: at most %.1f ms off for a moment, in time again", l); CHECK(l < 8 && time == DC_T_IN && E.tempo < -300 && E.tempo > -500, t);
    g_slide = -6; g_slide_for = 3; one(125, 1.03, 128, 1, 0, 6, 0, 0, &a, &l, &w, &time); snprintf(t, sizeof t, "U6 or 6 %% slower within 3 seconds: at most %.1f ms", l); CHECK(l < 9 && time == DC_T_IN, t);
    /* 6 % in a second is made up for only when it is heard: 0.14 s are made already, 0.03 s until it shows in the reading, 0.035 s for
     * a late look of ours. So for that second it runs up to 0.06 x 0.205 = 1.23 % beside, 12.3 ms in all */
    double wia = 0, wil = 0; int out = 0; g_slide_at = 6.8; g_slide_for = 1;
    for (int k = 0; k < 60; k++) { one(125, 1.03, 128, 1, 0, 6, 0, 0, &a, &l, &w, &time); if (a > wia) wia = a; if (l > wil) wil = l; out += time != DC_T_IN; }
    snprintf(t, sizeof t, "U6 or within a second, while it runs in, 60 times: %.1f ms at the bar at worst, later %.1f, always in time in the end", wia, wil); CHECK(wia < 9 && wil < 12.4 && !out, t);
    g_slide = -30; g_slide_at = 18; g_slide_for = 2; one(125, 1, 128, 1, 0, 6, 0, 0, &a, &l, &w, &time); CHECK(time == DC_T_TEMPO && E.play && E.vol, "U6 or 30 % slower: it goes on by itself, and the screen says OTHER TEMPO"); g_slide = 0;
    struct dc_look none = { .us = 1000000 }; struct dc_sync s; struct dc_do o; static struct song c; song(&c, 128, 77, 1); struct bm_grid gc = { .read = g_read, .ctx = &c, .n = 700 };
    CHECK(!dc_sync_start(&s, &none, &gc, 12800, 5000, 1500, &o) && o.volume && o.play_set && o.seek == 5000 && !o.tempo_set && s.st == DC_S_FREE, "U5 no deck plays: it starts at once, from where it stands");
    s.was_us = 1000000; dc_sync_push(&s, 4000); double way = 0; for (int i = 1; i < 60; i++) { none.us += 10000; dc_sync_step(&s, &none, &gc, &o); way += s.bend * 0.01 / 1e5 * 1e6; } snprintf(t, sizeof t, "U5 the wheel pushes it 4 ms: it runs %.2f ms further, then as before", way / 1000); CHECK(fabs(way - 4000) < 300 && !s.bend, t);
}
static void next_try(void)                       /* what went wrong at the last LOAD is not what goes wrong now */
{
    struct dc h; struct dc_in in; struct dc_more m = { XD_W_NO_SONG, 0, 0, 0 }; struct dc_words w; struct dc_cmd c;
    dc_init(&h); memset(&in, 0, sizeof in); in.mode = DC_PHONES; in.seat = -1; in.ms = 1000; in.power = DC_P_NONE;
    dc_press(&h, &in, DC_K_LOAD, 1, 1); dc_words(&h, &in, &m, &w); CHECK(!strncmp(w.say, "THE PLAYER IS TOO BUSY", 22) && !dc_take(&h, &c), "V1 too little power: it says so, and no song comes");
    in.power = DC_P_ALL; in.ms = 1200; dc_press(&h, &in, DC_K_LOAD, 1, 1); in.x = DC_X_FAILED; dc_words(&h, &in, &m, &w);
    CHECK(dc_take(&h, &c) && c.op == DC_C_LOAD && !strcmp(w.say, "THE SONG IS NOT ON THE STICK"), "V2 the next try fails for another reason: it says that one");
}
#include "host_deckc_cross.h"
#include "host_deckc_side.h"
#include "host_deckc_pads.h"
#include "host_deckc_left.h"
int main(void)
{
    next_try(); hands(); slider_stays(); places(); crossfader(); deck_key(); load_keys(); lock_and_keys(); takes_off(); left_strip(); track_search(); pads(); sync_again(); any_hands(); own_cue(); timing(); at_once();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
