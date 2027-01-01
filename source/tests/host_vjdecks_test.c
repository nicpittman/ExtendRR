/* host_vjdecks_test.c -- VJ View with a third deck: which decks the picture is made of, the strip and what is said on it (deckc/dc_vj.c), the three
 * decks under the picture; and what LASERS, PARTY and FRACTAL promise. The songs are made up (tools/visual_demo.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/visual/visual_int.h"
#include "../src/platform/songfile.h"
#include "../tools/visual_demo.h"
#include "../src/mods/deckc/dc_core.h"
#include "../src/mods/deckc/dc_sync.h"
#include "../src/mods/deckc/dc_board.h"
#include "../src/mods/deckc/dc_face.h"
#include "../src/mods/deckc/dc_three.h"
#include "../src/mods/deckc/dc_vj.h"

int xrr_cfg(const char *k, char *o, size_t n) { (void)k; if (n) o[0] = 0; return 0; }
static int t_file;
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "cdjview_file") ? t_file : def; }
void xrr_log(const char *f, ...) { (void)f; }
long xrr_now_ms(void) { return 0; }
int xrr_inline_hook(uint32_t to, uint32_t w0, uint32_t w1, void *f, void **o) { (void)to; (void)w0; (void)w1; (void)f; (void)o; return -1; }
int xrr_call_hook_plain(uint32_t at, uint32_t to, void *f) { (void)at; (void)to; (void)f; return -1; }

static int checks, fails;
#define CHECK(c, ...) do { int good = (c); checks++; fails += !good; printf("%s ", good ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); } while (0)
enum { PX = VIS_W * VIS_H, DJ3 = CDJV_DJ_TOP(3) }; static const double BAR = 240.0 / 124;
static struct demo t[2]; static struct vis_canvas a, b; static struct vis_state s;
#define P(c) ((struct vis_priv *)(void *)(c).priv)

/* three decks at `sec`: level[d] of 256, -1 = the deck stands. More than two only where decks says so */
static void decks(double sec, const int level[3], int n, int scene)
{
    memset(&s, 0, sizeof s);
    for (int d = 0; d < 3; d++) { dm_deck(&s.deck[d], &t[d == 1], (sec + (d == 2 ? 8 * BAR : 0)) * DEMO_HZ, level[d] >= 0, (uint32_t)d + 1, 1); s.deck[d].have |= VIS_LEVEL; s.deck[d].level = level[d] > 0 ? (uint32_t)level[d] : 0; }
    s.decks = (uint8_t)n; s.now_ms = 5000u + (uint32_t)(sec * 1000); s.scene = (uint8_t)scene; s.seed = 3; s.no_text = 1;
}
static double run(struct vis_canvas *c, double from, double secs, const int level[3], int n, int scene, int strip) { double at = from; for (; at < from + secs; at += 0.05) { decks(at, level, n, scene); s.strip = (uint8_t)strip; vis_draw(&s, c); } return at; }

static void names(void)
{
    CHECK(!strcmp(vis_scene_name(VIS_JULIA), "julia") && !strcmp(vis_scene_title(VIS_JULIA), "fractal"), "V1 the settings file keeps julia, the screen says FRACTAL");
    int same = 1; for (int i = 0; i < VIS_SCENES; i++) same &= i == VIS_JULIA || !strcmp(vis_scene_name(i), vis_scene_title(i)); CHECK(same, "V1 every other picture is called on the screen as in the file");
    int party = 0, seen = 0; const int one[3] = { 256, -1, -1 }; vis_reset(&a);
    for (double at = 1; at < 150; at += 0.1) { decks(at, one, 0, VIS_AUTO); seen |= 1 << vis_draw(&s, &a); party |= a.scene == VIS_PARTY; }
    CHECK(!party && seen, "V1 AUTO never takes PARTY: it is there for whoever picks it (it took %d pictures)", __builtin_popcount((unsigned)seen));
}
static float more(float x, float y) { return x > y ? x : y; }
static void lasers(void)          /* the pair of colours of a deck changes where a phrase starts, never in the middle of one */
{
    const int one[3] = { 256, -1, -1 }; int turns = 0, wrong = 0; float was[3] = { 0 };
    vis_reset(&a);
    for (double at = 0.05; at < 156; at += 0.04) {
        decks(at, one, 0, VIS_LASERS); vis_draw(&s, &a); uint32_t c = P(a)->l.tone[0][128]; float n[3] = { (float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255) }, most = more(more(n[0], n[1]), n[2]), d = 0;
        if (most < 40) continue;
        for (int i = 0; i < 3; i++) { n[i] /= most; d = more(d, n[i] > was[i] ? n[i] - was[i] : was[i] - n[i]); }
        if (at > 1 && d > 0.10f) {         /* phrases of 32 beats, counted from a drop of the song */
            const struct track *q = &P(a)->track[0]; const double beat = at / BAR * 4; int ok = 0; turns++;
            for (uint32_t i = 0; i < q->ndrop; i++) { double in = beat - (int)((double)q->drop[i].at / EPS / BAR * 4 + 0.5) + 320; in -= 32 * (int)(in / 32); ok |= in < 1.2; }
            if (!ok) { wrong++; printf("    colours changed in the middle of a phrase, at beat %.1f\n", beat); }
        }
        memcpy(was, n, sizeof was);
    }
    CHECK(turns >= 2 && !wrong, "V2 LASERS: other colours %d times in a song, each at the start of a phrase", turns);
}
static void voices(void)
{
    const int two[3] = { 256, 200, 0 }, off[3] = { 256, 200, -1 }, with3[3] = { 256, -1, 256 }, all[3] = { 256, 220, 230 }, gone[3] = { 256, 256, -1 }; double at; int same = 1;
    vis_reset(&a); vis_reset(&b);
    for (at = 60; at < 63; at += 0.05) { decks(at, two, 0, VIS_LASERS); vis_draw(&s, &a); decks(at, off, 3, VIS_LASERS); vis_draw(&s, &b); same &= !memcmp(a.px, b.px, sizeof a.px); }
    CHECK(same, "V3 deck 3 is on and silent: the picture is the one of decks 1 and 2, to the pixel");
    vis_reset(&a); at = run(&a, 60, 3, with3, 3, VIS_LASERS, 0);
    CHECK(vis_voice_of(P(a), 0) == 0 && vis_voice_of(P(a), 2) == 1 && P(a)->m.d[1].w > 0.8f, "V3 decks 1 and 3 play: the picture is made of these two");
    at = run(&a, at, 3, all, 3, VIS_LASERS, 0); CHECK(vis_voice_of(P(a), 2) == 1 && vis_voice_of(P(a), 1) < 0, "V3 deck 2 comes in, no louder: deck 3 keeps its colours");
    vis_reset(&b); run(&b, 60, 6, with3, 3, VIS_LASERS, 0); CHECK(memcmp(P(a)->m.d[0].win, P(b)->m.d[0].win, sizeof P(b)->m.d[0].win) != 0, "V3 and the kicks of deck 2 are in the picture too");
    at = run(&a, at, 3, gone, 0, VIS_LASERS, 0); CHECK(vis_voice_of(P(a), 0) == 0 && vis_voice_of(P(a), 1) == 1 && P(a)->m.d[1].w > 0.8f, "V3 deck 3 is switched off: decks 1 and 2 as always");
}
static int colour(uint16_t c) { int r = c >> 11 << 3, g = (c >> 5 & 63) << 2, u = (c & 31) << 3, hi = imax(r, imax(g, u)), lo = imin(r, imin(g, u)); return hi - lo; }
static void strip(void)
{
    const int air[3] = { 256, -1, 256 }, phones[3] = { 256, -1, 0 }; int lit[2][3] = { { 0 } }, ink[2][3] = { { 0 } }, sum[2] = { 0 };
    CHECK(VIS_STRIP_OF(2) == 66 && VIS_STRIP_OF(3) == 98 && VIS_STRIP_OF(4) == 130, "V4 the strip: 66 rows for two decks, 98 for three, 130 for four");
    for (int k = 0; k < 2; k++) { vis_reset(&a); run(&a, 112, 3, k ? phones : air, 3, VIS_RING, 1); for (int d = 0; d < 3; d++) for (int y = VIS_H - 96 + d * 32; y < VIS_H - 68 + d * 32; y++) for (int x = 240; x < 590; x++) { uint16_t c = a.px[y * VIS_W + x]; lit[k][d] += (c >> 5 & 63) > 14; ink[k][d] += colour(c) > 70; if (d == 2) sum[k] += c >> 5 & 63; } }
    CHECK(lit[0][0] > 2000 && lit[0][2] > 2000, "V4 each has its waveform (%d and %d px)", lit[0][0], lit[0][2]);
    CHECK(ink[0][2] > 1500 && ink[1][2] > 1500 && sum[1] * 4 < sum[0] * 3, "V4 deck 3 has its colour in the mix and in the headphones, there it is darker (%d and %d px with a colour)", ink[0][2], ink[1][2]);
    {   int fam[4][3]; const int four[4] = { 256, 200, 0, 0 }; vis_reset(&a); run(&a, 112, 3, four, 4, VIS_RING, 1); for (int d = 0; d < 4; d++) { const uint32_t c = vis_sig(P(a), d)->main; fam[d][0] = c >> 16 & 255; fam[d][1] = c >> 8 & 255; fam[d][2] = c & 255; }
        int near_ = 0, red = 0; for (int d = 0; d < 4; d++) { red += fam[d][0] > 200 && fam[d][1] < 60 && fam[d][2] < 60; for (int e = 0; e < d; e++) near_ += abs(fam[d][0] - fam[e][0]) + abs(fam[d][1] - fam[e][1]) + abs(fam[d][2] - fam[e][2]) < 150; } CHECK(!near_ && !red, "V4 four decks, four colours, none of them pure red"); }
}

/* ---- what is said on it ---- */
static struct desk k; static struct vj_seen w; static uint16_t px[PX];
static void hands(int left) { k.left = (uint8_t)left; k.act = 1; k.d[2].hand = left == 3; board_rest(&k); }
static void stage(void)
{
    memset(&k, 0, sizeof k); memset(&w, 0, sizeof w);
    for (int d = 0; d < 3; d++) { k.d[d].n = (uint8_t)(d + 1); k.d[d].state = DS_READY; k.d[d].play = 1; snprintf(k.d[d].title, sizeof k.d[d].title, "Song %d", d + 1); }
    k.next[0] = 0; hands(1);
}
static int rows(long now) { for (int i = 0; i < PX; i++) px[i] = 0x1234; int line = vj_look(&w, &k, 3, now); vj_strip_draw(px, &k, 3, &w, line, now); return line; }
static int count(int x, int y, int wide, int high, uint16_t c) { int n = 0; for (int j = y; j < y + high; j++) for (int i = x; i < x + wide; i++) n += px[j * VIS_W + i] == c; return n; }
static int changed(int x, int y, int wide, int high) { return wide * high - count(x, y, wide, high, 0x1234); }
#define ROW(d, line) (VIS_H - (line) - 96 + (d) * 32)
static void words(void)
{
    stage(); int line = rows(1000);
    CHECK(!line && !changed(0, 0, VIS_W, VIS_H - 96) && !changed(36, VIS_H - 96, VIS_W - 36, 96), "V5 nothing to say: only the three number boxes are drawn, no line, no title");
    CHECK(count(0, ROW(0, 0), 28, 30, F_LIGHT) > 200 && count(0, ROW(2, 0), 28, 30, F_LIGHT) < 60, "V5 the light number is the deck in hand");
    hands(3); rows(2000); CHECK(count(0, ROW(2, 0), 28, 30, F_LIGHT) > 200 && count(0, ROW(0, 0), 28, 30, F_LIGHT) < 60, "V5 the hands go to deck 3: its number is the light one (%d, %d)", count(0, ROW(2, 0), 28, 30, F_LIGHT), count(0, ROW(0, 0), 28, 30, F_LIGHT));
    CHECK(changed(36, ROW(2, 0), 194, 30) > 3000 && !changed(36, ROW(0, 0), 194, 62), "V5 and its title shows, only its own"); rows(5900); CHECK(changed(36, ROW(2, 0), 194, 30) > 3000, "V5 for four seconds"); rows(6100); CHECK(!changed(36, ROW(2, 0), 194, 30), "V5 then the waveform is free again");
    strcpy(k.d[1].title, "Another Song"); rows(7000); CHECK(changed(36, ROW(1, 0), 194, 30) > 3000 && !changed(36, ROW(2, 0), 194, 30), "V5 a song is loaded on deck 2: its title"); k.d[1].state = DS_EMPTY; k.d[1].title[0] = 0; rows(7200); CHECK(!changed(36, ROW(1, 0), 194, 30), "V5 the deck is empty again: no title");
    k.d[0].state = DS_AIR; k.d[0].level = 1000; rows(12000); CHECK(count(28, ROW(0, 0), 5, 30, T_AIR) == 150 && !count(28, ROW(2, 0), 5, 30, T_AIR), "V5 red beside the number: the room hears it");
    for (int d = 0; d < 3; d++) { int up[3]; for (int i = 0; i < 3; i++) { k.d[d].state = DS_AIR; k.d[d].play = 2; k.d[d].level = (int16_t)(i * 500); k.d[d].fader = (struct desk_ctl){ 1, 0, (int16_t)(i * 500), 0 }; rows(12020); up[i] = count(28, ROW(d, 0), 5, 30, T_AIR); } CHECK(!up[0] && up[1] == 75 && up[2] == 150, "V5 deck %d: the bar is as high as it is loud (%d, %d, %d px)", d + 1, up[0], up[1], up[2]); k.d[d].level = 0; rows(12040); CHECK(!count(28, ROW(d, 0), 5, 30, T_AIR) && count(28, ROW(d, 0), 5, 30, T_EDGE) == 150, "V5 deck %d: its fader is up and the room hears nothing: grey", d + 1); k.d[d].level = d ? 0 : 1000; k.d[d].play = 1; k.d[d].state = d ? DS_READY : DS_AIR; }
    k.d[2].cue = 1; k.d[0].cue = 2; rows(12100); CHECK(changed(596, ROW(2, 0), 16, 30) > 30 && !changed(596, ROW(0, 0), 16, 30), "V5 the headphones only where CUE is known to be on");
}
static void beside(void)          /* a deck that sounds and is not in the hands is named here, too (dc_heard.h) */
{
    int red[2], amber[2]; stage(); k.d[0].state = DS_AIR; k.d[2].state = DS_READY; hands(3); rows(1000); hands(3); rows(9000); CHECK(!changed(36, ROW(0, 0), 194, 30), "V8 deck 1 in the mix, nothing to say of it");
    for (int i = 0; i < 2; i++) { k.rest.deck = 1; k.rest.pct = 80; k.rest.lies = (uint8_t)i; hands(3); rows(9100); red[i] = count(500, ROW(0, 0), 92, 30, T_END); amber[i] = count(36, ROW(0, 0), 194, 30, T_WARN); }
    CHECK(red[0] > 300 && red[1] == red[0] && !amber[0] && amber[1] > 500 && !changed(234, ROW(0, 0), 290, 30) && !changed(36, ROW(1, 0), 194, 62), "V8 the hands on 3, deck 1 at 80 %%: how loud at the right end; VINYL: TAKE IT on what has been played, amber once FADER 1 is down (%d, %d)", red[0], amber[1]);
    k.rest.deck = 0; hands(3); rows(9200); CHECK(!changed(36, ROW(0, 0), 556, 30), "V8 its fader is down: the signs go");
}
static void the_line(void)
{
    stage(); rows(1000); strcpy(k.next, "Push FADER 1 up: mix in deck 3"); int l1 = rows(1100); CHECK(l1 == VJ_LINE_H && changed(0, VIS_H - 22, VIS_W, 22) == VIS_W * 22 && !changed(0, 0, VIS_W, VIS_H - 22 - 96), "V6 a next step: the line is under the strip, over the whole width");
    k.next[0] = 0; int l2 = rows(1200), l3 = rows(2500), l4 = rows(2700); CHECK(l2 == VJ_LINE_H && l3 == VJ_LINE_H && !l4, "V6 nothing more to do: it goes 1.5 s later, and the picture gets its rows");
    k.care = 1; CHECK(rows(3000) == VJ_LINE_H, "V6 a warning always has it"); k.care = 0; k.row = 1; CHECK(rows(9000) == VJ_LINE_H, "V6 DECK 1/2 was tapped: it says whose the left side is"); k.row = 0; k.next[0] = 0; CHECK(!rows(19000), "V6 no words: no line");
    /* the words of the board itself: with both in the mix there is nothing to do */
    struct dc h; struct dc_in in; struct dc_more m; struct dc_words dw; memset(&h, 0, sizeof h); memset(&in, 0, sizeof in); memset(&m, 0, sizeof m); memset(&dw, 0, sizeof dw); h.side = 0; in.ms = 100000; in.x = DC_X_PLAYS; in.mode = DC_MIX; in.own = in.one = in.cue = 1; in.xf = DC_XF_OPEN; in.pct = 100; in.master = -1; in.d[0].plays = in.d[1].plays = 1; in.d[0].level = in.d[1].level = 256; m.time = DC_T_IN;
    board_next(k.next, sizeof k.next, &h, &in, &m, &dw); CHECK(!vj_says(&k), "V6 all three play in the mix: no line (%s)", k.next); in.pct = 0; board_next(k.next, sizeof k.next, &h, &in, &m, &dw); CHECK(vj_says(&k), "V6 deck 3 not yet: %s", k.next);
}
/* ---- the three decks under the picture ---- */
static struct cdjv_canvas one, two; static struct cdjv_state cs; static struct cdjv_deck three;
static void under(void)
{
    int ok = 1, over = 0; stage(); memset(&cs, 0, sizeof cs); cs.layout = CDJV_DJ; cs.zoom_q8 = 256; cs.playhead_q8 = 90;
    for (int i = 0; i < 40; i++) {
        for (int d = 0; d < 3; d++) {
            struct cdjv_deck *c = d == 2 ? &three : &cs.deck[d]; const struct demo *q = &t[d == 1]; const uint32_t ms = 40000 + (uint32_t)(i * 43 + d * 700); memset(c, 0, sizeof *c);
            c->have = CDJV_TITLE | CDJV_PLAY | CDJV_BPM | CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_WAVE | CDJV_GRID | CDJV_MIX; c->loaded = c->playing = 1; c->third = d == 2; c->title = k.d[d].title; c->load_gen = (uint32_t)d + 1; c->total_ms = 160000; c->elapsed_ms = ms; c->pos_smp = ms * 441 / 10; c->bpm_x100 = 12400;
            c->bands = q->bands; c->band_count = q->nbands; c->band_norm = 100; c->beats = (const struct cdjv_beat *)(const void *)q->beats; c->nbeats = q->nbeats; c->level = 256; c->low = c->mid = c->high = 128; board_clock(&k.d[d], c, 0);
        }
        if (i == 20) hands(3); if (i == 30) k.d[2].state = DS_AIR;
        three_draw(&cs, &three, &k, 0, &one); memset(two.priv, 0, sizeof two.priv); three_draw(&cs, &three, &k, 0, &two); ok &= !memcmp(one.px + DJ3 * CDJV_W, two.px + DJ3 * CDJV_W, (size_t)(CDJV_H - DJ3) * CDJV_W * 2);
    }
    for (int d = 0; d < 3; d++) { int n = 0; for (int y = DJ3 + d * 74; y < DJ3 + d * 74 + 73; y++) for (int x = 0; x < CDJV_W; x++) n += one.px[y * CDJV_W + x] != 0; ok &= n > 6000; }
    for (int i = 0; i < DJ3 * CDJV_W; i++) over += one.px[i] != 0;
    CHECK(ok, "V7 DJ decks: three of them, and what changes gives the same as drawn anew"); CHECK(!over, "V7 nothing of them in the picture's rows (%d px)", over);
    for (int in = 1; in <= 3; in += 2) { hands(in); memset(one.priv, 0, sizeof one.priv); three_draw(&cs, &three, &k, 0, &one); int n = 0, top = DJ3 + (in - 1) * 74 - (in > 1); for (int x = 0; x < CDJV_W; x++) n += one.px[top * CDJV_W + x] == F_LIGHT; over = 0; for (int i = 0; i < DJ3 * CDJV_W; i++) over += one.px[i] != 0; CHECK(n == CDJV_W && !over, "V7 the white line all around deck %d, and nothing of it over the picture", in); }
}
static void four(void) { int n = 0; memset(px, 0xff, sizeof px); vis_says(px, VIS_FOUR_BIG, VIS_FOUR_SMALL); for (int i = 0; i < PX; i++) n += px[i] != 0; int edge = 0; for (int y = 0; y < VIS_H; y++) edge += px[y * VIS_W] || px[y * VIS_W + VIS_W - 1]; CHECK(n > 1500 && n < 20000 && !edge, "V8 four decks: two lines on a dark screen, inside it (%d px)", n); }
static void flac_title(void)
{
    char title[96];
    memset(title, 'A', sizeof title - 1);
    title[sizeof title - 1] = 0;
    vis_reset(&a);
    struct vis_priv *p = P(a);
    p->title = 0; p->title_light = 1;
    s.deck[0].have = VIS_TITLE;
    s.deck[0].file_type = RRP_FILE_FLAC;
    for (int i = 0; i < 2; i++) {
        /* Compare the visible end of the scroll for the long title. */
        p->text_at[0] = i ? 2 : 60;
        s.deck[0].title = i ? "Song" : title;
        s.deck[0].flac = 0;
        memset(a.px, 0, sizeof a.px);
        memset(b.px, 0, sizeof b.px);
        vis_titles(&s, p, a.px);
        s.deck[0].flac = 1;
        vis_titles(&s, p, b.px);
        CHECK(memcmp(a.px, b.px, sizeof a.px) && strlen(title) == 95, "V9 the %s title shows its FLAC badge", i ? "short" : "long");
    }
}
int main(void)
{
    dm_both(t); names(); lasers(); voices(); strip(); words(); beside(); the_line(); under(); four(); flac_title();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
