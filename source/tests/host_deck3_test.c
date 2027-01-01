/* host_deck3_test.c -- ExtendRR, the screens of deck 3: every state, every sentence, every step, every layout.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * From source/: sh tools/test_host.sh deck3. Songs, names and numbers are invented here. What decides when a page is there has its
 * test in host_dcrun_test.c; here is what stands on it: that it fits, and that a picture made of small changes is the same as one drawn anew.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/deckc/dc_board.h"
#include "../src/mods/deckc/dc_box.h"
#include "../src/mods/deckc/dc_face.h"
#include "../src/mods/deckc/dc_mixer.h"
#include "../src/mods/deckc/dc_song.h"
#include "../src/mods/deckc/dc_strip.h"
#include "../src/mods/deckc/dc_sync.h"
#include "../src/mods/deckc/dc_teach.h"
#include "../src/mods/deckc/dc_three.h"
#include "../src/mods/cdjview/cdjview_file.h"

/* keys.c asks for them; the names of the keys alone do not */
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; if (n) o[0] = 0; return 0; }
static int t_file;
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "cdjview_file") ? t_file : def; }
void xrr_log(const char *f, ...) { (void)f; }
long xrr_now_ms(void) { return 0; }
int xrr_inline_hook(uint32_t to, uint32_t w0, uint32_t w1, void *f, void **o) { (void)to; (void)w0; (void)w1; (void)f; (void)o; return -1; }
int xrr_call_hook_plain(uint32_t at, uint32_t to, void *f) { (void)at; (void)to; (void)f; return -1; }

static int checks, fails;
#define CHECK(c, ...) do { int good = (c); checks++; fails += !good; printf("%s ", good ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); } while (0)
enum { PX = CDJV_W * CDJV_H, BANDS = 60 * 150, BEATS = 126 };

/* ---- 1. the state in a word, as board_three() makes it of what deck C knows ---- */
static struct dc h; static struct dc_in in; static struct dc_more m; static struct cdjv_deck k; static struct board_three bt; static struct desk_deck d3;
static void fresh(void)                          /* a song of 6:12 stands on deck 3, the left side works it, deck 1 plays */
{
    memset(&h, 0, sizeof h); memset(&in, 0, sizeof in); memset(&m, 0, sizeof m); memset(&k, 0, sizeof k); memset(&bt, 0, sizeof bt);
    h.side = 0; h.want = -1; in.ms = 100000; in.mode = DC_MIX; in.own = in.cue = 1; in.xf = DC_XF_LOCKED; in.at = 300; in.x = DC_X_STANDS; in.seat = -1; in.give_to = -1; in.d[0].plays = 1; in.d[0].level = 256;
    k.loaded = 1; k.title = "Slow Harbour"; k.have = CDJV_TITLE | CDJV_ELAPSED | CDJV_TOTAL; k.total_ms = 372000; bt.k = &k; bt.load = -1; bt.knob[0] = bt.knob[1] = -1;
}
static const char *state(void)
{
    static char t[16]; struct dc_words w; dc_words(&h, &in, &m, &w); bt.starts_in = m.starts_in; board_three(&d3, &h, &in, &w, &bt);
    return desk_word(&d3, t);
}
static void states(void)
{
    struct cdjv_deck none; memset(&none, 0, sizeof none);
    fresh(); in.x = DC_X_NONE; bt.k = &none; CHECK(!strcmp(state(), "EMPTY") && !strcmp(d3.title, "NO SONG") && !strcmp(d3.time, "--:--"), "D1 no song: EMPTY");
    fresh(); in.x = DC_X_LOADS; k.loaded = 0; bt.load = 430; CHECK(!strncmp(state(), "LOAD", 4) && d3.load == 43 && !strcmp(d3.title, "Slow Harbour"), "D1 loading: %s, with its title", state());
    fresh(); CHECK(!strcmp(state(), "READY") && d3.hand && d3.play == 1 && !strcmp(d3.time, "06:12"), "D1 it stands at its beginning: READY");
    bt.cued = 1; CHECK(!strcmp(state(), "CUED"), "D1 it stands where the DJ put it: CUED");
    in.x = DC_X_PLAYS; k.playing = 1; m.starts_in = 3; CHECK(!strcmp(state(), "STARTS IN 3"), "D1 PLAY, three beats before the bar: STARTS IN 3");
    m.starts_in = 0; CHECK(!strcmp(state(), "HEADPHONES") && d3.cue == 1 && !d3.level, "D1 it runs, the crossfader is locked: HEADPHONES");
    in.xf = DC_XF_OPEN; in.pct = 64; in.at = 700; CHECK(!strcmp(state(), "ON AIR") && d3.cue == 1 && d3.level == 640 && d3.fader.now == 640 && !d3.fader.pick, "D1 the crossfader is open: IN THE MIX, at 64 %%");
    in.xf = DC_XF_LOCKED; in.pct = 0; state(); CHECK(d3.fader.pick && !d3.fader.now && d3.fader.real == 700, "D1 a crossfader that waits: where it is, and that it has to go to its silent end");
    in.cue = 0; CHECK(!strcmp(state(), "SILENT") && !d3.cue, "D1 its CUE is off and the crossfader closed: SILENT, nobody hears it"); in.x = DC_X_STANDS; state(); CHECK(!d3.cue, "D1 it stands: the sign for the headphones says what its CUE is"); in.x = DC_X_PLAYS; in.cue = 1;
    in.xf = DC_XF_NOT_THRU; state(); CHECK(!d3.fader.there && !d3.at, "D1 CURVE not on THRU: no fader");
    in.own = 0; in.seat = 1; in.d[1].level = 128; state(); CHECK(d3.fader.there && d3.at == 2 && d3.fader.now == 500, "D1 on the fader of empty deck 2: that one is its fader");
    in.low = -100; bt.picks = DC_EQ_LOW; bt.knob[0] = 620; state(); CHECK(d3.eq[DESK_LOW].pick && d3.eq[DESK_LOW].now == 0 && d3.eq[DESK_LOW].real == 620 && !d3.eq[DESK_HI].pick && !d3.eq[DESK_MID].there, "D1 its bass is off and the knob is somewhere else; its mids have no knob");
    bt.picks = DC_EQ_LOW | DC_EQ_HIGH; bt.knob[0] = -1; state(); CHECK(d3.eq[DESK_LOW].pick == 2 && d3.eq[DESK_HI].pick == 2 && d3.eq[DESK_HI].real == d3.eq[DESK_HI].now, "D1 a knob that nobody has turned yet: no place is claimed for it");
    bt.picks = -1; state(); CHECK(!d3.eq[DESK_LOW].there && !d3.eq[DESK_HI].there, "D1 MIC is on: both knobs are the microphone's");
    char t[16]; for (int s = 0; s < 8; s++) { memset(&d3, 0, sizeof d3); d3.state = (uint8_t)s; d3.soon = 12; d3.load = 99; const char *w = desk_word(&d3, t); int wide = cv_text_w(w, T_CHIP); CHECK(w[0] && wide < 100, "D1 state %d: %s, %d px", s, w, wide); }
}

/* ---- 2. the next step: over everything deck C can be in ---- */
static void quiet(void);
static int bad_text(const char *t) { for (; *t; t++) if ((unsigned char)*t < 32 || (unsigned char)*t > 126) return 1; return 0; }
static void sentences(void)
{
    static const uint8_t X[] = { DC_X_NONE, DC_X_LOADS, DC_X_FAILED, DC_X_STANDS, DC_X_PLAYS }, XF[] = { DC_XF_NOT_THRU, DC_XF_LOCKED, DC_XF_OPEN }; static const int8_t LOW[] = { -100, -40, 0, 100 };
    static char seen[96][72]; int n = 0, all = 0, wide = 0, wrong = 0, over = 0; char o[72], longest[72] = "";
    for (int x = 0; x < 5; x++) for (int mode = 0; mode < 2; mode++) for (int own = 0; own < 2; own++) for (int xf = 0; xf < 3; xf++) for (int pct = 0; pct <= 100; pct += 50) for (int side = -1; side < 2; side++)
    for (int low = 0; low < 4; low++) for (int kn = 0; kn < 6; kn++) for (int decks = 0; decks < 4; decks++) for (int why = 0; why < DC_W_LAST; why += x == 4 && !low ? 1 : 99) for (int soon = 0; soon < 6; soon += 2) for (int tm = DC_T_NONE; tm <= (x == 4 && !why ? DC_T_TEMPO : DC_T_NONE); tm++) {
        fresh(); in.x = X[x]; in.mode = mode ? DC_MIX : DC_PHONES; in.own = mode && own; in.xf = XF[xf]; in.pct = xf == 2 ? (uint8_t)pct : 0; h.side = (int8_t)side; in.low = LOW[low]; m.starts_in = soon & 2; in.cue = soon != 4; m.time = (uint8_t)tm; in.knob = kn & 1; in.mic = kn == 1; in.known = kn > 3 ? DC_KN_PLAY | DC_KN_ROOM : 0; m.listens = kn > 1; in.strip = side == 0; m.mixing_at_master = kn == 2; m.level_zero = kn == 3;
        for (int d = 0; d < 2; d++) { in.d[d].plays = decks >> d & 1; in.d[d].level = in.d[d].plays ? 256 : 0; }
        h.why = (uint8_t)why; h.why_n = (uint8_t)(1 + side * side); h.why_at = in.ms;
        struct dc_words w; dc_words(&h, &in, &m, &w); o[0] = 0; (void)board_next(o, sizeof o, &h, &in, &m, &w); all++;
        if (bad_text(o) || strstr(o, "Deck 1/2") || strstr(o, "deck 1/2") || strstr(o, ". t")) { if (wrong++ < 3) printf("    wrong: \"%s\" x %d why %d\n", o, x, why); }
        int px = cv_text_w(o, T_S); if (px > wide) { wide = px; strcpy(longest, o); }
        char b[72]; face_brief(b, sizeof b, o); int bx = cv_text_w(b, T_S), room = face_next_w(STRIP_W, STRIP_H - 39, side < 0 ? 1 : 3); if (bad_text(b) || bx > room) { int j = 0; for (; j < n && strcmp(seen[j], o); j++) { } if (j == n) { over++; printf("    too wide for the strip: %d of %d px: %s\n", bx, room, b); } }
        int i = 0; for (; i < n && strcmp(seen[i], o); i++) { }
        if (i == n && n < 96) strcpy(seen[n++], o);
    }
    CHECK(!wrong, "D2 the next step in %d cases: %d sentences, or nothing", all, n);
    static const char *const HALT[] = { "A GAP OF 123.4 ms IN THE SOUND", "THE SOUND CAME CLOSE TO A GAP", "DECK 1 RAN SHORT OF SOUND", "DECK 2 RAN SHORT OF SOUND", "MASTER TEMPO OF DECK 1 WAS LATE", "MASTER TEMPO OF DECK 2 WAS LATE", "NOT ENOUGH MEMORY", "DECK 3 COULD NOT KEEP UP" };
    for (int i = 0; i < 8; i++) for (int side = -1; side < 2; side++) for (int hand = 0; hand < 2; hand++) {
        char b[72]; board_halted(o, sizeof o, HALT[i], side, hand); face_brief(b, sizeof b, o); int bx = cv_text_w(b, T_S), room = face_next_w(STRIP_W, STRIP_H - 39, side < 0 ? 1 : 3);
        if (bx > room || !strstr(b, "PLAY") || (side < 0 && hand && !strstr(o, "DECK 1/2"))) { over++; printf("    too wide for the strip: %d of %d px: %s\n", bx, room, b); }
    }
    for (int hot = 0; hot < 6; hot++) for (int lp = 0; lp < 4; lp++) {               /* the pads' six pages, and a loop */
        char b[72]; static const int N[] = { 4, 16, 512, 100 }; fresh(); in.x = DC_X_PLAYS; h.side = 0; if (lp) { in.loop = lp == 1 ? 0 : 2; in.loop_in = lp == 1; in.n32 = (int16_t)N[hot % 4]; } else { h.why = DC_W_PADS; h.why_n = (int8_t)hot; h.why_at = in.ms; }
        struct dc_words w; dc_words(&h, &in, &m, &w); o[0] = 0; (void)board_next(o, sizeof o, &h, &in, &m, &w); face_brief(b, sizeof b, o); int bx = cv_text_w(b, T_S), room = face_next_w(STRIP_W, STRIP_H - 39, 3);
        if (bx > room || cv_text_w(o, T_S) > DC_LINE_W - 50) { over++; printf("    too wide for the strip: %d of %d px: %s\n", bx, room, b); } if (!lp || hot < 4) printf("    %s\n", o);
    }
    /* FADER 1 and the left side's knobs as deck 3's: each control, with the hands on it, off it, waiting or not */
    int ones = 0; for (int why = DC_W_ST; why <= DC_W_ST_PHONES; why++) for (int k = 0; k < 5; k++) for (int f = 0; f < 4; f++) for (int g = -100; g <= 100; g += 50) for (int full = 0; full < 2; full++) {
        fresh(); in.x = DC_X_PLAYS; in.mode = DC_MIX; in.own = in.one = in.strip = 1; h.side = 0; in.low = in.high = in.mid = in.trim = (int8_t)g; in.fval = full ? 700 : 0; h.why = (uint8_t)why; h.why_n = (int8_t)(k | (f & 1 ? DC_ST_WAITS : 0) | (f & 2 ? DC_ST_UP : 0)); h.why_at = in.ms;
        char b[72]; struct dc_words w; dc_words(&h, &in, &m, &w); (void)board_next(o, sizeof o, &h, &in, &m, &w); face_brief(b, sizeof b, o); int bx = cv_text_w(b, T_S), room = face_next_w(STRIP_W, STRIP_H - 39, 3); ones++;
        if (bad_text(o) || bad_text(b) || bx > room) { over++; printf("    too wide for the strip, or no text: %d of %d px: %s\n", bx, room, b); }
        if (!full && !g && why == DC_W_ST) printf("    %s\n", o);
    }
    for (int x = DC_X_STANDS; x <= DC_X_PLAYS; x++) for (int side = -1; side < 1; side++) for (int xf = 0; xf < 2; xf++) for (int up = 0; up < 2; up++) for (int low = 0; low < 2; low++) for (int d = 0; d < 4; d++) {
        fresh(); in.x = (uint8_t)x; in.mode = DC_MIX; in.own = in.one = 1; in.hand = DC_H_TAP; h.side = (int8_t)side; in.strip = side == 0; in.xf = xf ? DC_XF_OPEN : DC_XF_LOCKED; in.pct = up && xf ? 60 : 0; in.low = low ? -100 : 0; for (int i = 0; i < 2; i++) { in.d[i].plays = d >> i & 1; in.d[i].level = in.d[i].plays ? 256 : 0; }
        char b[72]; struct dc_words w; dc_words(&h, &in, &m, &w); (void)board_next(o, sizeof o, &h, &in, &m, &w); face_brief(b, sizeof b, o); int bx = cv_text_w(b, T_S), room = face_next_w(STRIP_W, STRIP_H - 39, side < 0 ? 1 : 3); ones++;
        if (bad_text(o) || bad_text(b) || bx > room || strstr(o, "CROSSFADER")) { over++; printf("    too wide for the strip, or not true: %d of %d px: %s\n", bx, room, b); }
        if (!d) printf("    %s\n", o);
    }
    printf("     %d more with FADER 1\n", ones);
    /* a MASTER that stands: what to press, and that is a button that works from where the hands are */
    for (int k = 0; k < 8; k++) {
        fresh(); in.x = DC_X_PLAYS; h.side = (int8_t)-(k & 1); in.d[0].plays = k >> 1 & 1; in.d[1].plays = !in.d[0].plays && k & 4; h.why = DC_W_M_STANDS; h.why_n = (int8_t)(in.d[0].plays ? 2 : 1); h.why_at = in.ms;
        char b[72]; struct dc_words w; dc_words(&h, &in, &m, &w); (void)board_next(o, sizeof o, &h, &in, &m, &w); face_brief(b, sizeof b, o); int bx = cv_text_w(b, T_S), room = face_next_w(STRIP_W, STRIP_H - 39, h.side < 0 ? 1 : 3);
        const char *want = in.d[0].plays ? h.side < 0 ? "Press MASTER on deck 1" : "VINYL, then MASTER on deck 1" : in.d[1].plays ? "Press MASTER on deck 2" : "Deck 3 waits for it";
        if (bx > room || cv_text_w(o, T_S) > DC_LINE_W - 50 || !strstr(o, want)) { over++; printf("    too wide for the strip, or not what helps: %d of %d px: %s | %s\n", bx, room, o, b); }
        if (k < 6) printf("    %s\n", o);
    }
    CHECK(!over, "D2 beside the sign every sentence also fits the strip on the stock screen, in letters that have small ones: %d do not", over);
    CHECK(wide <= DC_LINE_W - 50, "D2 the longest fits the line, %d of %d px: %s", wide, DC_LINE_W - 50, longest);
    board_say(o, sizeof o, "DECK 1: MOVE TEMPO BACK TO ITS LAST VALUE"); CHECK(!strcmp(o, "Deck 1: move TEMPO back to its last value"), "D2 capitals only for what is printed on the unit");
    quiet();
}
/* One thing at a time, only what helps now, and once */
static struct dc_words nw; static const char *says(void) { static char o[72]; dc_words(&h, &in, &m, &nw); (void)board_next(o, sizeof o, &h, &in, &m, &nw); return o; }
static void quiet(void)
{
    fresh(); in.knob = in.own = 1; in.mode = DC_MIX; in.hand = DC_H_TAP; in.cue = 1; h.side = 0; in.x = DC_X_NONE; in.xf = DC_XF_LOCKED; in.pct = 0; in.known = 0;
#define IS(t, why) CHECK(!strcmp(says(), t), "D12 " why ": \"%s\"", says())
    IS("SHIFT + LOAD 1: song to Deck 3", "no song"); in.x = DC_X_LOADS; IS("", "it loads, which its deck shows"); in.x = DC_X_STANDS; IS("PLAY 1: start Deck 3", "it stands"); in.known = DC_KN_PLAY; IS("", "it stands, and the DJ has started one before");
    in.x = DC_X_PLAYS; IS("MIC EQ HI all the way left, then up", "it plays in the headphones"); in.xf = DC_XF_OPEN; IS("MIC EQ HI up: the room hears Deck 3", "the knob is at its left end"); in.pct = 60; IS("", "the room hears it: nothing to say"); in.pct = 0; in.known |= DC_KN_ROOM; IS("", "faded out again: the DJ knows how");
    m.time = DC_T_AHEAD; IS("Deck 3 is early. Tap SYNC", "a hand pushed it"); m.time = DC_T_BEHIND; IS("Deck 3 is late. Tap SYNC", "and back"); m.time = DC_T_TEMPO; IS("Deck 3 is at another tempo. Tap SYNC", "another tempo"); m.time = DC_T_IN; IS("", "in time: its deck shows that");
    m.mixing_at_master = 1; IS("", "MIXING is at MASTER, which is where it belongs once a song is mixed in"); m.listens = 1; IS("Headphones: turn MIXING towards CUE", "only after PLAY or its CUE, when a hand wants to hear it"); m.mixing_at_master = 0; m.level_zero = 1; IS("Headphones: LEVEL is at 0", "the same for LEVEL"); m.level_zero = 0; in.cue = 0; in.strip = 1; IS("Nobody hears it. Press CUE 1 for headphones", "its CUE is off"); in.strip = 0; IS("Nobody hears it: its headphones CUE is off", "the same with the hands on deck 1, whose button that is then"); m.listens = 0; in.cue = 1;
    in.known = 0; in.mic = 1; IS("MIC is on: it has the knobs of Deck 3", "MIC is on"); in.mic = 0; in.x = DC_X_STANDS; in.xf = DC_XF_OPEN; in.pct = 40; IS("MIC EQ HI is up: the room will hear PLAY", "it stands with its volume up"); h.side = -1; IS("VINYL: left side to Deck 3", "with the hands on deck 1 the fader and PLAY are deck 1's"); h.side = 0; CHECK(board_next((char[72]){ 0 }, 72, &h, &in, &m, &nw) == 1, "D12 which is a warning"); in.pct = 0;
    in.one = 1; in.knob = 0; in.x = DC_X_PLAYS; IS("FADER 1 up: the room hears Deck 3", "the same on FADER 1"); h.side = -1; IS("VINYL, then FADER 1 up", "with the hands on deck 1"); in.one = 0; IS("CROSSFADER right: the room hears Deck 3", "and on the crossfader");
    in.mode = DC_PHONES; in.own = 0; IS("Headphones only for now", "headphones only"); fresh();
}

/* ---- 3. the songs and the player for the pictures ---- */
static uint8_t band[3][BANDS * 3]; static struct cdjv_beat beat[BEATS]; static struct cdjv_state s; static struct cdjv_deck three; static struct desk desk;
static void song(struct cdjv_deck *d, int n, const char *title)
{
    unsigned r = 5u + (unsigned)n;
    memset(d, 0, sizeof *d);
    for (int i = 0; i < BANDS * 3; i++) { r = r * 1103515245u + 12345u; band[n][i] = (uint8_t)((r >> 16) % (i % 3 ? 40 : 90)); }
    d->have = CDJV_TITLE | CDJV_PLAY | CDJV_BPM | CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_WAVE | CDJV_GRID | CDJV_MIX; d->loaded = d->playing = 1; d->title = title; d->load_gen = (uint32_t)n + 1;
    d->total_ms = 60000; d->bpm_x100 = 12600; d->bands = band[n]; d->band_count = BANDS; d->band_norm = 100; d->beats = beat; d->nbeats = BEATS; d->level = 256; d->low = d->mid = d->high = 128;
}
static void to(int ms) { struct cdjv_deck *d[3] = { &s.deck[0], &s.deck[1], &three }; for (int i = 0; i < 3; i++) { d[i]->elapsed_ms = (uint32_t)(ms + i * 700); d[i]->pos_smp = (uint32_t)((ms + i * 700) * 441 / 10); board_clock(&desk.d[i], d[i], 0); } }
static void stage(void)
{
    for (int i = 0; i < BEATS; i++) beat[i] = (struct cdjv_beat){ .ms = (uint32_t)(i * 60000 / 126), .in_bar = (uint8_t)(1 + i % 4) };
    memset(&s, 0, sizeof s); song(&s.deck[0], 0, "Night Circuit"); song(&s.deck[1], 1, "Parallel Motion"); song(&three, 2, "Slow Harbour"); s.zoom_q8 = 256; s.playhead_q8 = 90; s.extra = CDJV_X_BARS;
    fresh(); bt.k = &three; in.x = DC_X_PLAYS; state(); memset(&desk, 0, sizeof desk); memset(desk.trims, -1, sizeof desk.trims); desk.decks = 3; desk.right = 2; desk.d[2] = d3; for (int d = 0; d < 2; d++) board_real(&desk.d[d], d, &s.deck[d], 256, d); strcpy(desk.next, "Push the CROSSFADER right: mix in deck 3"); to(8000);
}
static int differ(const uint16_t *a, const uint16_t *b) { int n = 0; for (int i = 0; i < PX; i++) n += a[i] != b[i]; return n; }

/* the hands went to deck `left`: FADER 1 stands at 30 %, HI 1 at +28, the rest in the middle; deck 1 had 80 %, TRIM +12, LOW off and TEMPO +1.6 %, deck 3 60 % and LOW -20 */
static void set_back_stage(int left, int stir)
{
    static const int16_t H[5] = { 500, 640, 500, 500, 300 }, V[2][5] = { { 560, 500, 500, 0, 800 }, { 500, 500, 500, 400, 600 } }; struct desk_deck *a_ = &desk.d[0], *b_ = &desk.d[2];
    desk.left = (uint8_t)left; desk.act = 1; b_->hand = b_->mine = left == 3; b_->one = 1; memset(&desk.set, 0, sizeof desk.set); desk.stir = (uint8_t)stir; desk.care = 0; memset(desk.back, 0, sizeof desk.back); memset(&desk.tempo, 0, sizeof desk.tempo);
    for (int d = 0; d < 2; d++) for (int i = 0; i < 5; i++) {
        struct desk_deck *o = d ? b_ : a_; struct desk_ctl *c = i == 4 ? &o->fader : i ? &o->eq[i - 1] : &o->trim; const int16_t n = V[d][i], off = (int16_t)(H[i] - n); const int waits = left == (d ? 3 : 1) && (off > 20 || off < -20);
        *c = (struct desk_ctl){ 1, (uint8_t)waits, n, waits ? H[i] : n }; if (!d && waits) desk.back[i] = *c;
    }
    if (left == 1) desk.tempo = (struct desk_ctl){ 1, 1, 160, -40 };
    board_rest(&desk);
}
/* ---- 4. CDJ View in its four layouts ---- */
/* the left side works deck `left`, DECK 1/2 stands on act; the other one of 1 and 3 sounds with pct in the room, and `lies`: the fader in the hand is down */
static void hands(int left, int act, int pct, int lies)
{
    desk.left = (uint8_t)left; desk.act = (uint8_t)act; desk.d[2].hand = desk.d[2].mine = left == 3;
    desk.rest.deck = (uint8_t)(!pct ? 0 : left == 3 ? 1 : 3); desk.rest.pct = (uint8_t)pct; desk.rest.lies = (uint8_t)lies; board_rest(&desk);
}
static struct cdjv_canvas a, b;
static int same(int big, const char *what, const char *lay)          /* the picture so far, against one drawn anew */
{
    if (s.extra & CDJV_X_METER) {          /* which deck is out of time is kept from picture to picture, over a change of layout too */
        memcpy(b.priv, a.priv, sizeof b.priv); s.extra &= (uint8_t)~CDJV_X_METER; three_draw(&s, &three, &desk, big, &b); s.extra |= CDJV_X_METER;
    } else memset(b.priv, 0, sizeof b.priv);
    three_draw(&s, &three, &desk, big, &a); three_draw(&s, &three, &desk, big, &b);
    int n = differ(a.px, b.px); if (n) { int i = 0; while (i < PX && a.px[i] == b.px[i]) i++; printf("    %s, %s: %d px are not the same, the first at %d, %d\n", lay, what, n, i % CDJV_W, i / CDJV_W); }
    return !n;
}
static void layouts(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL };
    for (int l = 0; l < 4; l++) for (int big = 0; big < (LAY[l] == CDJV_SINGLE ? 3 : 1); big++) {
        int ok = 1, lit = 0; stage(); s.layout = LAY[l]; memset(a.priv, 0, sizeof a.priv); ok &= same(big, "first", NAME[l]);
        for (int i = 0; i < PX; i++) lit += a.px[i] != 0;
        for (int i = 1; i < 30; i++) { to(8000 + i * 43); ok &= same(big, "it runs", NAME[l]); }
        to(31000); ok &= same(big, "a jump", NAME[l]); desk.d[2].state = DS_AIR; desk.d[2].level = 640; desk.d[2].fader.now = 640; strcpy(desk.next, "In the mix"); ok &= same(big, "in the mix", NAME[l]);
        static const uint8_t HANDS[][4] = { { 3, 1, 80, 1 }, { 3, 1, 80, 0 }, { 1, 1, 64, 0 }, { 1, 2, 0, 0 }, { 3, 2, 100, 1 }, { 1, 1, 0, 0 } };          /* left, act, the resting deck's %, lies: the mark goes round */
        for (int i = 0; i < 6; i++) { hands(HANDS[i][0], HANDS[i][1], HANDS[i][2], HANDS[i][3]); ok &= same(big, "the hands go", NAME[l]); to(31000 + i * 43); ok &= same(big, "and it runs on", NAME[l]); }
        desk.d[2].hand = 0; desk.d[0].hand = 0; desk.d[2].eq[DESK_LOW] = (struct desk_ctl){ 1, 1, 0, 620 }; ok &= same(big, "hands off", NAME[l]); s.deck[1].playing = 0; board_real(&desk.d[1], 1, &s.deck[1], 0, 1); ok &= same(big, "deck 2 stops", NAME[l]);
        struct cdjv_deck keep = three; memset(&three, 0, sizeof three); fresh(); in.x = DC_X_NONE; bt.k = &three; state(); desk.d[2] = d3; ok &= same(big, "deck 3 is empty", NAME[l]); three = keep; three.load_gen = 9; ok &= same(big, "the next song", NAME[l]);
        CHECK(ok && lit > PX / 10, "D4 %s%s: three decks, and small changes give the whole picture", NAME[l], LAY[l] != CDJV_SINGLE ? "" : big == 0 ? ", deck 1 large" : big == 1 ? ", deck 2 large" : ", deck 3 large");
        /* deck 3 is on it: another title there changes it */
        for (int i = 0; i < 6; i++) { set_back_stage(i < 3 ? 3 : 1, i & 1 ? 1 + DM_LOW : 0); if (i == 2) desk.d[2].fader.pick = 0, board_rest(&desk); if (i == 5) memset(desk.back, 0, sizeof desk.back), memset(&desk.tempo, 0, sizeof desk.tempo), board_rest(&desk); ok &= same(big, "what to edit", NAME[l]); } CHECK(ok, "D4 %s: the list of what to edit comes, changes and goes", NAME[l]);
        /* a song on its way, to each deck in turn: LOADING, not NO SONG and how to get one (note 151) */
        for (int d = 0; d < 3; d++) {
            struct cdjv_deck *k = d == 2 ? &three : &s.deck[d], had = *k; static uint16_t empty[PX]; int out = 0; stage(); s.layout = LAY[l]; k = d == 2 ? &three : &s.deck[d]; memset(k, 0, sizeof *k); k->third = d == 2;
            if (d == 2) { fresh(); bt.k = k; in.x = DC_X_NONE; state(); desk.d[2] = d3; } else board_real(&desk.d[d], d, k, 0, 0);
            ok &= same(big, "empty", NAME[l]); memcpy(empty, a.px, sizeof empty); k->loading = 1; if (d == 2) { in.x = DC_X_LOADS; state(); desk.d[2] = d3; } else board_real(&desk.d[d], d, k, 0, 0);
            ok &= same(big, "it loads", NAME[l]); out = differ(empty, a.px); CHECK(ok && desk.d[d].state == DS_LOADS && (d == 2 || !strcmp(desk.d[d].title, "LOADING")) && out > 200, "D4 %s: a song on its way to deck %d is said on that deck (%d px)", NAME[l], d + 1, out); (void)had;
        }
        stage(); s.layout = LAY[l]; ok &= same(big, "back", NAME[l]);
        strcpy(desk.d[2].title, "Another Title"); three_draw(&s, &three, &desk, big, &a); CHECK(differ(a.px, b.px) > 20, "D4 %s: with the title of deck 3", NAME[l]);
    }
}

#include "host_deck3_signs.h"
#include "host_deck3_marks.h"
#include "host_deck3_meter.h"
#include "host_deck3_text.h"
#include "host_deck3_smooth.h"

/* ---- 5. the mixer, the strip, the guide ---- */
static uint16_t p[PX], q[PX], first_[PX];
/* ---- decks 3 and 4 on the player's own screen (dc_stock.c): the same two panels as decks 1 and 2, and nothing of theirs left between ---- */
static uint8_t t_ext[12 + 24 + 400 * 2 + 24 + 1200 * 6];
static size_t anlz(void)                         /* an ANLZ0000.EXT made here: 400 entries, and the whole song in small */
{
    uint8_t *o = t_ext; memset(o, 0, sizeof t_ext); memcpy(o, "PMAI", 4); o[7] = 12; o[10] = (uint8_t)(sizeof t_ext >> 8); o[11] = (uint8_t)sizeof t_ext; o += 12;
    for (int i = 0; i < 2; i++) {
        const uint32_t w = i ? 6 : 2, n = i ? 1200 : 400, all = 24 + n * w; memcpy(o, i ? "PWV4" : "PWV5", 4); o[7] = 24; o[10] = (uint8_t)(all >> 8); o[11] = (uint8_t)all; o[15] = (uint8_t)w; o[18] = (uint8_t)(n >> 8); o[19] = (uint8_t)n;
        for (uint32_t e = 0; e < n; e++) { uint8_t *p_ = o + 24 + e * w; if (i) { p_[0] = 1; p_[3] = e < 600 ? 127 : 0; p_[4] = 0; p_[5] = e < 600 ? 0 : 63; } else { const unsigned v = (e & 8 ? 7u << 13 | 20u << 2 : 7u << 7 | 31u << 2); p_[0] = (uint8_t)(v >> 8); p_[1] = (uint8_t)v; } }
        o += all;
    }
    return (size_t)(o - t_ext);
}
static int left_over(int x0, int y0, int w, int h_) { int n = 0; for (int y = y0; y < y0 + h_; y++) for (int x = x0; x < x0 + w; x++) n += p[y * CDJV_W + x] == 0x1234; return n; }
static void swaps(void)
{
    static struct swap_keep a_[2], b_[2]; uint32_t n = 0; int small = 0, ok = 1; const size_t len = anlz(); uint8_t *tint = dc_tint_read(t_ext, len, &n, &small);
    CHECK(tint && n == 400 && small && tint[0] == 46 && tint[1] == 0 && tint[2] == 28 && tint[24] == 30 && tint[25] == 0xe0 && !tint[26], "SW1 the stick's colours: heights and colours as the player makes them of PWV5");
    const uint8_t *whole = tint ? tint + n * 3 : t_ext; CHECK(tint && whole[0] == 32 && whole[4] == 0xf8 && !whole[5] && whole[299 * 6] == 15 && whole[299 * 6 + 1] == 15 && whole[299 * 6 + 5] == 0x1f, "SW1 and the whole song in small, of PWV4");
    for (size_t cut = 0; cut < len; cut += 97) { uint32_t c; int sm; uint8_t *half = malloc(cut + 1), *t; memcpy(half, t_ext, cut); if (cut > 11) { half[10] = (uint8_t)(cut >> 8); half[11] = (uint8_t)cut; } t = dc_tint_read(half, cut, &c, &sm); ok &= !sm; free(t); free(half); }
    CHECK(ok, "SW1 a file that ends too early gives no picture of the whole, and is not read past its end");

    stage(); s.zoom_q8 = 512; desk.left = 3; desk.right = 4; desk.decks = 4; desk.act = 1; board_rest(&desk); desk.d[3] = desk.d[2]; desk.d[3].n = 4; for (int i = 0; i < PX; i++) p[i] = 0x1234;
    swap_draw(p, SWAP_Y, SWAP_H, 144, &s, &three, &desk, 2, &a_[0]); int out = 0; for (int i = 0; i < PX; i++) out += p[i] != 0x1234 && !(i % CDJV_W < SWAP_W && i / CDJV_W >= SWAP_Y && i / CDJV_W < SWAP_Y + SWAP_H);
    CHECK(!out && !left_over(0, SWAP_Y, SWAP_W, SWAP_H), "SW2 Deck 3 has all of deck 1's panel above, and no more");
    swap_draw(p, SWAP_Y + SWAP_H, SWAP_H2, 144, &s, &three, &desk, 3, &a_[1]); swap_foot(p, 0, &s, &three, &desk, 2, &a_[0]);
    CHECK(!left_over(0, SWAP_FOOT_Y, SWAP_FOOT_W, SWAP_FOOT_H) && left_over(SWAP_FOOT_W, SWAP_FOOT_Y, SWAP_FOOT_W, SWAP_FOOT_H) == SWAP_FOOT_W * SWAP_FOOT_H, "SW2 below all of deck 1's side, where up to 18c its name, time and marks came through; deck 2's is left alone");
    swap_foot(p, SWAP_FOOT_W, &s, &three, &desk, 3, &a_[1]); CHECK(!left_over(0, SWAP_Y, SWAP_W, SWAP_H + SWAP_H2) && !left_over(0, SWAP_FOOT_Y, CDJV_W, SWAP_FOOT_H), "SW2 Deck 4: the same on the right");
    CHECK(p[60 * CDJV_W + SWAP_WAVE + 144] == T_HEAD && p[60 * CDJV_W + SWAP_WAVE + 145] == T_HEAD && p[200 * CDJV_W + SWAP_WAVE + 144] == T_HEAD, "SW3 now is where the player's waveform has it");
    const char *to_ = getenv("SWAP_PIC"); FILE *f = to_ ? fopen(to_, "wb") : NULL; if (f) { fwrite(p, 2, PX, f); fclose(f); }

    if (tint) {                                  /* SW1 says so if there are none */
        three.blue = 1; three.stock = tint; three.stock_count = n; three.stock_whole = whole; three.have |= CDJV_WAVE; to(1000); swap_draw(p, SWAP_Y, SWAP_H, 144, &s, &three, &desk, 2, &a_[0]); int red = 0, blue = 0;
        for (int y = SWAP_Y + 18; y < SWAP_Y + 122; y++) for (int x = SWAP_WAVE; x < SWAP_WAVE + SWAP_LANE; x++) { red += p[y * CDJV_W + x] == 0xe000; blue += p[y * CDJV_W + x] == 0x001c; }
        swap_foot(p, 0, &s, &three, &desk, 2, &a_[0]); CHECK(red > 500 && blue > 500 && p[450 * CDJV_W + 100] == 0xb800 && p[450 * CDJV_W + 250] == 0x001f, "SW4 the waveform and the whole song have the song's own colours (%d, %d px)", red, blue);
    }
    /* step by step is the same as drawn anew */
    ok = 1; for (int ms = 1000; ms < 4000; ms += 370) { to(ms); memset(b_, 0, sizeof b_); memcpy(q, p, sizeof q); swap_draw(p, SWAP_Y, SWAP_H, 144, &s, &three, &desk, 2, &a_[0]); swap_draw(q, SWAP_Y, SWAP_H, 144, &s, &three, &desk, 2, &b_[0]); swap_foot(p, 0, &s, &three, &desk, 2, &a_[0]); swap_foot(q, 0, &s, &three, &desk, 2, &b_[0]); ok &= !differ(p, q); }
    CHECK(ok, "SW5 a picture made of small changes is the same as one drawn anew");
    /* the time alone, as it goes with every picture */
    to(5000); memcpy(q, p, sizeof q); swap_clock(p, 0, &three, &desk, 2); out = 0; for (int i = 0; i < PX; i++) if (p[i] != q[i]) out += !(i % CDJV_W >= SWAP_CLOCK_X && i % CDJV_W < SWAP_CLOCK_X + SWAP_CLOCK_W && i / CDJV_W >= SWAP_CLOCK_Y && i / CDJV_W < SWAP_CLOCK_Y + SWAP_CLOCK_H);
    CHECK(!out && differ(p, q), "SW6 the time goes on in its own small place");
    /* a fader that waits: only the small sign, before the title */
    desk.d[2].fader.pick = 0; swap_foot(p, 0, &s, &three, &desk, 2, &a_[0]); desk.d[2].fader = (struct desk_ctl){ 1, 1, 0, 700 }; memcpy(q, p, sizeof q); swap_foot(p, 0, &s, &three, &desk, 2, &a_[0]); out = 0; for (int i = 0; i < PX; i++) if (p[i] != q[i]) out += i / CDJV_W > 341;
    CHECK(differ(p, q) && !out, "SW7 a fader that waits shows in the title's bar and nowhere else");
    memset(desk.next, 0, sizeof desk.next); desk.care = desk.stir = 0; ok = !swap_says(&desk); strcpy(desk.next, "Its bass is off"); CHECK(ok && swap_says(&desk), "SW7 no line between the waveforms unless there is something to do");
    struct cdjv_deck was = three; memset(&three, 0, sizeof three); for (int i = 0; i < PX; i++) p[i] = 0x1234;
    swap_draw(p, SWAP_Y, SWAP_H, 144, &s, &three, &desk, 2, &a_[0]); swap_foot(p, 0, &s, &three, &desk, 2, &a_[0]); CHECK(!left_over(0, SWAP_Y, SWAP_W, SWAP_H) && !left_over(0, SWAP_FOOT_Y, SWAP_FOOT_W, SWAP_FOOT_H), "SW8 without a song it is empty, and deck 1 is not seen through it"); three = was; free(tint);
}

static void pages(void)
{
    struct desk was; struct cdjv_rect r[12]; int ok = 1, n;
    stage(); mixer_draw(p, &desk, NULL, r); was = desk; desk.d[2].level = 640; desk.d[2].state = DS_AIR; desk.d[2].fader.now = 640; n = mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r + 6);
    CHECK(n == 1 && r[0].y == MIXER_HEAD + 2 * MIXER_ROW && r[0].h == MIXER_ROW && !differ(p, q), "D5 the mixer: deck 3's volume moves its row only, and that is all there is to draw");
    for (int d = 0; d < 3; d++) for (int c = 0; c < 4; c++) for (int v = 0; v <= 1000; v += 250) { was = desk; struct desk_ctl *x = c < 3 ? &desk.d[d].eq[c] : &desk.d[d].fader; x->there = v != 750; x->pick = v == 250 ? 1 : v == 500 ? 2 : 0; x->now = (int16_t)v; x->real = (int16_t)(1000 - v); mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r); ok &= !differ(p, q); }
    was = desk; strcpy(desk.next, "Its bass is off"); mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r); CHECK(ok && !differ(p, q), "D5 every knob and fader of the three, in each place, also one that waits or is not there");
    /* which deck do my hands hold: the sign, the boxes, and the other one stands back */
    stage(); desk.left = 1; desk.act = 1; board_rest(&desk); mixer_draw(p, &desk, NULL, r); was = desk; desk.left = 3; board_rest(&desk); n = mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r); CHECK(!differ(p, q) && n >= 3, "D5 the hands go to deck 3: the sign, and both decks' strips change");
    was = desk; desk.row = 1; mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r); ok = !differ(p, q); was = desk; desk.act = 2; mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r); ok &= !differ(p, q); was = desk; desk.row = 0; mixer_draw(p, &desk, &was, r); mixer_draw(q, &desk, NULL, r); CHECK(ok && !differ(p, q), "D5 DECK 1/2: the hands' deck changes, and nothing is left behind");
    {   static uint16_t w[8][24 * CDJV_W]; int lit[4] = { 0 }; stage(); desk.act = 1;
        for (int k = 0; k < 4; k++) { struct cv v = { w[k], 0, 0, CDJV_W, 24, 0 }; memset(w[k], 0, sizeof w[k]); desk.left = k == 0 ? 1 : 3; desk.row = k == 2; if (k == 3) desk.left = 0; face_next(&v, 0, 0, CDJV_W, 24, &desk); for (int i = 0; i < 24 * 200; i++) lit[k] += w[k][i / 200 * CDJV_W + i % 200] == F_LIGHT; }
        CHECK(memcmp(w[0], w[1], sizeof w[0]) && lit[1] > 1000 && lit[1] > lit[0] * 2 && memcmp(w[3], w[1], sizeof w[1]), "D5 the sign: LEFT SIDE = DECK 3 is light, = DECK 1 is not (%d, %d px), and there is none while deck 3 is off", lit[1], lit[0]); }
    stage();
    {   struct desk_deck d = { .n = 3 }; ok = !strcmp(desk_fader(&d), "CROSSFADER") && strstr(desk_knob(&d, DESK_LOW), "MIC") && !desk_knob(&d, DESK_MID)[0]; CHECK(ok, "D5 what works deck 3 while the hands are on deck 1, on the crossfader: CROSSFADER, MIC EQ, and none for its mids");
        d.one = 1; ok = !strcmp(desk_fader(&d), "FADER 1") && strstr(desk_knob(&d, DESK_LOW), "MIC"); d.mine = 1; ok &= !strcmp(desk_knob(&d, DESK_LOW), "LOW 1") && !strcmp(desk_knob(&d, DESK_MID), "MID 1") && !strcmp(desk_knob(&d, DESK_HI), "HI 1"); d.at = 2; ok &= !strcmp(desk_fader(&d), "FADER 2"); CHECK(ok, "D10 on the left side: FADER 1, and with the hands on it HI 1, MID 1, LOW 1; on an empty deck's fader that one"); }

    static struct cdjv_peaks pk; int out = 0; stage(); s.zoom_q8 = STRIP_ZOOM; for (int i = 0; i < PX; i++) p[i] = 0x1234;
    strip_draw(p, STRIP_X, STRIP_Y, STRIP_HEAD, &s, &three, &desk, &pk); n = 0;
    for (int y = 0; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) { int inside = x >= STRIP_X && x < STRIP_X + STRIP_W && y >= STRIP_Y && y < STRIP_Y + STRIP_H; if (!inside) out += p[y * CDJV_W + x] != 0x1234; else n += p[y * CDJV_W + x] != 0x1234; }
    CHECK(!out && n > STRIP_W * STRIP_H * 9 / 10, "D5 the strip on the stock screen stays in its place, %d x %d", STRIP_W, STRIP_H);
    ok = 1; for (int hd = 64; hd < 500; hd += 68) { strip_draw(p, STRIP_X, STRIP_Y, hd, &s, &three, &desk, &pk); ok &= p[(STRIP_Y + 28) * CDJV_W + STRIP_X + hd] == T_HEAD; }
    CHECK(ok, "D5 its line for now is where the stock waveform has it, also with the playhead at the left");
    swaps(); stage(); s.zoom_q8 = STRIP_ZOOM;
    memset(&three, 0, sizeof three); strip_draw(p, STRIP_X, STRIP_Y, STRIP_HEAD, &s, &three, &desk, &pk); CHECK(p[(STRIP_Y + 28) * CDJV_W + STRIP_X + STRIP_HEAD] != 0x1234, "D5 also without a song");
}
/* the full menu's title: the same sign */
#include "../src/core/xrr.h"
#include "../src/ask/full.h"
static void menu_sign(void)
{
    static fm_page now, was; int ok = 1; struct { int l, n; } S[] = { { 0, 0 }, { 1, 0 }, { 3, 0 }, { 0, 0 } };
    for (int i = 0; i < 4; i++) {
        memset(&now, 0, sizeof now); now.page = 5; now.kind = FM_LIST; snprintf(now.title.name, sizeof now.title.name, "Tempo and practice"); now.title.at = 11; now.title.n = 12; now.left = S[i].l; now.foot.turn = "move"; now.foot.push = "open"; now.foot.back = "go back";
        full_draw(p, &now, i ? &was : NULL); if (!i) { was = now; memcpy(first_, p, sizeof first_); } full_draw(q, &now, NULL); ok &= !differ(p, q); S[i].n = differ(q, first_);
        for (int y = 54; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) ok &= q[y * CDJV_W + x] == first_[y * CDJV_W + x];
    }
    CHECK(ok && S[1].n > 200 && S[2].n > 1500 && !S[3].n, "D8 the menu says it in its title too: LEFT SIDE = DECK 1, 3, and nothing once deck 3 is off (%d, %d px)", S[1].n, S[2].n);
}
static void guide(void)
{
    static uint16_t first[PX]; int ok = 1, apart = 1; struct teach t;
    stage();
    for (int step = 0; step < TEACH_STEPS; step++) for (int side = 0; side < 2; side++) for (int right = 0; right < 2; right++) for (int wait = 0; wait < TW_WAITS; wait++) for (int done = 0; done < 2; done++) {
        t = (struct teach){ (uint8_t)step, (uint8_t)done, (uint8_t)side, (uint8_t)wait, (uint8_t)right }; teach_draw(p, &t, &desk, NULL);
        for (int y = 0; y < CDJV_H; y++) if (p[y * CDJV_W + CDJV_W - 1] != p[y * CDJV_W + CDJV_W - 2] && y > 40) ok = 0;          /* nothing runs out at the right */
        if (!side && !right && !wait && !done) { if (step) apart &= differ(p, first) > 1000; memcpy(first, p, sizeof first); }
    }
    CHECK(ok, "D6 Show me how: all %d steps, for each side and each thing that can be missing", TEACH_STEPS); CHECK(apart, "D6 no two steps look the same");
    t = (struct teach){ TEACH_FADER, 0, 0, 0, 0 }; teach_draw(p, &t, &desk, NULL); desk.d[2].fader.now = 380; teach_draw(p, &t, &desk, &t); teach_draw(q, &t, &desk, NULL); CHECK(!differ(p, q), "D6 while deck 3 moves only its own part is drawn, with the same picture");
}
/* While the hands are on deck 3 it says beside it which knobs are its EQ and which keys its CUE; with the hands on deck 1 it does not */
static int lit(const uint16_t *a, int x, int y, int w, int h) { int n = 0; for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) n += a[j * CDJV_W + i] != a[y * CDJV_W + x]; return n; }
static void its_knobs(void)
{
    static struct cdjv_canvas c; static struct cdjv_peaks pk; int n[3][3];
    for (int k = 0; k < 3; k++) {                /* the hands on 1; on 3; on 3 with something to say */
        int *o = n[k]; stage(); desk.left = k ? 3 : 1; desk.act = 1; desk.d[2].knob = 1; desk.d[2].fader.pick = 0; board_rest(&desk); strcpy(desk.next, k == 2 ? "PLAY 1: start Deck 3" : ""); s.layout = CDJV_STACKED;
        for (int row = 0; row < 2; row++) { desk.row = (uint8_t)row; memset(c.priv, 0, sizeof c.priv); three_draw(&s, &three, &desk, 2, &c); if (row) o[1] = !strcmp(left_what(&desk), "MIC EQ: HI = VOLUME, LOW = BASS"); else o[0] = lit(c.px, 660, 437, 135, 16); }
        desk.row = 0; memset(p, 0, sizeof p); s.zoom_q8 = STRIP_ZOOM; strip_draw(p, STRIP_X, STRIP_Y, STRIP_HEAD, &s, &three, &desk, &pk); o[2] = lit(p, STRIP_X + STRIP_W - 124, STRIP_Y + STRIP_H - 17, 120, 15);
    }
    CHECK(n[1][0] > 200 && !n[0][0], "D9 the line: what MIC EQ HI and LOW are, while the hands are on deck 3 and nothing is to be said (%d, %d px)", n[1][0], n[0][0]); CHECK(n[1][1] && !n[0][1] && !n[2][1], "D9 the row of boxes the same");
    CHECK(n[1][2] > 150 && !n[0][2], "D9 the strip on the stock screen (%d, %d px)", n[1][2], n[0][2]); CHECK(!n[2][0] && !n[2][2], "D9 one thing at a time: not beside a next step (%d, %d px)", n[2][0], n[2][2]);
    {   struct desk_deck d = { .n = 3, .knob = 1 }; int ok = !strcmp(desk_fader(&d), "MIC EQ HI") && !strcmp(desk_knob(&d, DESK_LOW), "MIC EQ LOW") && !desk_knob(&d, DESK_HI)[0]; d.knob = 2; ok &= !strcmp(desk_fader(&d), "MIC EQ HI") && !desk_knob(&d, DESK_LOW)[0]; d.n = 4; ok &= !strcmp(desk_fader(&d), "MIC EQ LOW"); CHECK(ok, "D10 as delivered: MIC EQ HI is deck 3's volume, LOW its bass; with four decks LOW is deck 4's volume"); }
}
/* the rule: what a hand does, and what the page waits for */
static struct teach_run run; static struct teach_in ti;
static int go(int ms) { int end = 0; for (int i = 0; i < ms / 100; i++) { ti.ms += 100; end |= teach_step(&run, &ti); } return end; }
static void rule(void)
{
    memset(&ti, 0, sizeof ti); ti.ms = 5000; ti.x = DC_X_NONE; ti.xf = DC_XF_LOCKED; ti.mixing = 1000; ti.level = 0; ti.low = -100; ti.picks = DC_EQ_LOW; ti.side = -1; ti.cue = 1; teach_begin(&run, ti.ms);
    go(60000); CHECK(run.t.step == TEACH_LOAD && run.t.wait == TW_YOU, "D7 1 of 8: a minute of nothing, and it still waits");
    ti.x = DC_X_FAILED; go(200); CHECK(run.t.wait == TW_FAILED, "D7 a song that cannot be loaded: it says so"); ti.x = DC_X_LOADS; go(200); CHECK(run.t.wait == TW_LOADS, "D7 loading");
    ti.x = DC_X_STANDS; ti.side = 1; go(200); CHECK(run.t.done && run.t.step == TEACH_LOAD && run.t.side == 1, "D7 it is there: DONE, for a moment"); go(1500); CHECK(run.t.step == TEACH_PLAY && !run.t.done, "D7 2 of 8 by itself");
    ti.x = DC_X_PLAYS; ti.coming = 1; go(3000); CHECK(run.t.step == TEACH_PLAY && run.t.wait == TW_BAR, "D7 PLAY: it waits for the bar"); ti.coming = 0; go(1500); CHECK(run.t.step == TEACH_HEAR, "D7 3 of 8 when it runs");
    ti.mixing = 200; ti.cue = 0; go(3000); CHECK(run.t.step == TEACH_HEAR && run.t.wait == TW_CUE, "D7 its CUE is off: the page says so"); ti.cue = 1;
    go(3000); CHECK(run.t.wait == TW_SILENT, "D7 MIXING is right, LEVEL is at 0: it says so"); ti.level = 500; go(1500); CHECK(run.t.step == TEACH_TIME, "D7 4 of 8: in time?");
    ti.time = DC_T_BEHIND; go(20000); CHECK(run.t.step == TEACH_TIME && run.t.wait == TW_LATE, "D7 it is late: it says so and waits"); ti.time = DC_T_AHEAD; go(200); CHECK(run.t.wait == TW_EARLY, "D7 or early");
    ti.time = DC_T_IN; go(5000); CHECK(run.t.wait == TW_LISTEN && !run.t.done, "D7 in time: a moment to listen"); go(5000); CHECK(run.t.step == TEACH_FADER, "D7 5 of 8");
    ti.xf = DC_XF_NOT_THRU; go(300); CHECK(run.t.wait == TW_THRU, "D7 the CURVE switch first"); ti.xf = DC_XF_OPEN; ti.pct = 30; go(3000); CHECK(run.t.step == TEACH_FADER && !run.t.done, "D7 a third of the way is not enough");
    ti.x = DC_X_STANDS; go(300); CHECK(run.t.wait == TW_NOT_PLAYING, "D7 deck 3 was stopped: start it first"); ti.x = DC_X_PLAYS; ti.pct = 80; go(1500); CHECK(run.t.step == TEACH_BASS, "D7 6 of 8");
    ti.picks = -1; go(300); CHECK(run.t.wait == TW_MIC, "D7 MIC is on: switch it off"); ti.picks = DC_EQ_LOW; go(300); CHECK(run.t.wait == TW_LEFT, "D7 the knob is somewhere: first all the way left"); ti.picks = 0; ti.low = 0; go(4000); CHECK(run.t.step == TEACH_OUT, "D7 7 of 8: take it out"); go(9000); CHECK(run.t.step == TEACH_OUT && run.t.wait == TW_YOU, "D7 it is still loud"); ti.pct = 0; go(1500); CHECK(run.t.step == TEACH_BACK, "D7 8 of 8");
    ti.side = -1; ti.over = 1; go(10000); CHECK(run.on, "D7 a list over the page: it does not run away behind it"); ti.over = 0; CHECK(go(5000) && !run.on, "D7 the last one: over");
}
#include "host_deck3_left.h"
#include "host_deck3_hands.h"
#include "host_deck3_way.h"
int main(void)
{
#ifdef DECK3_MARKS
    marks3(DECK3_MARKS, DECK3_MARKS + 2);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
#endif
    if (getenv("DECK3_ONLY")) { smooth4(); texts(); file_badges(); printf("RESULT ONLY (%d checks, %d failures)\n", checks, fails); return fails != 0; }
    states(); sentences(); layouts(); texts(); time_mode(); low_lanes(); file_badges(); signs(); meters(); smooth4(); pages(); menu_sign(); guide(); its_knobs(); rule(); left_side(); left_teach(); hands_all(); the_way();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
