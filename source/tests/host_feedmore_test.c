/* host_feedmore_test.c -- ExtendRR: host test of what CDJ View reads beside the numbers (src/mods/cdjview/cdjfeed_more.c).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player is a table of words here: its cue list, its settings, its code. Every name and song is made up.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/abi/rr108.h"
static int t_sel(void *dj); static long t_place(void *engine, int ch);
#undef A_PE_GETPOS
#define A_PE_GETPOS ((uintptr_t)t_place)
#undef A_DJ_GETBFXSEL
#define A_DJ_GETBFXSEL ((uintptr_t)t_sel)
#include "../src/mods/cdjview/cdjfeed_more.c"

static int fails, checks;
#define CHECK(c, msg) do { checks++; if (c) printf("PASS %s\n", msg); else { fails++; printf("FAIL %s\n", msg); } } while (0)

/* ------------------------------ the stand-in ------------------------------ */
static uint32_t p_cue[2][VC_CUES][4], p_length[2]; static int p_gone, p_words = 1, p_sel = 5, p_acue, p_auto, p_rem[2] = { 1, 1 }, p_get = 1, p_dj = 1;
static struct xrr_filecue p_file[PHR_CUES]; static int p_nfile = -1, p_asked;
static char p_said[40]; static int p_says;
static int t_sel(void *dj) { return dj == (void *)&p_dj ? p_sel : -7; }
void *xrr_dj(void) { return p_dj ? &p_dj : NULL; }
int rrp_peek(uint32_t a, void *out, size_t n)
{
    static const uint32_t G[2] = { GETBFXSEL_W2, GETBFXSEL_W3 };
    if (a == (uint32_t)(A_DJ_GETBFXSEL + 8)) { memcpy(out, G, 8); return p_get ? 0 : -1; }
    for (int d = 0; d < 2 && !p_gone; d++) {
        if (a == A_VC_LENGTH + 4u * (unsigned)d && n == 4) { memcpy(out, &p_length[d], 4); return 0; }
        if (a == A_VC_TABLE + VC_DECK * (unsigned)d + VC_MEMORY && n == sizeof p_cue[d]) { memcpy(out, p_cue[d], n); return 0; }
    }
    return -1;
}
int xrr_autoplay_words(const uint32_t (*c)[2], int n, const char *w) { (void)c; (void)n; (void)w; return p_words; }
int xrr_acue_decks(void) { return p_acue; }
static int p_color, p_asks;                    /* the Color FX that is on (mods/beatx/fx_on.c) */
int fx_color_check(void) { p_asks++; return p_words; }
int fx_color_on(void) { return p_color; }
void fx_color_name(int type, char *o, size_t n) { snprintf(o, n, "%s", type == 2 ? "SWEEP" : type ? "A NAME LONGER THAN ITS ROOM" : ""); }
int xrr_autoplay_follows(void) { return p_auto == 1; }
int xrr_player_setting(int id, int *v) { int d = id - VC_SET_TIME; if (d < 0 || d > 1 || p_rem[d] < 0) return -1; if (p_rem[d] == 2) return 0; *v = p_rem[d] ? VC_TIME_REMAIN : 0x100; return 1; }
int rrp_deck_path(int d, char *o, size_t n) { snprintf(o, n, "/m/Contents/%d.mp3", d); return 0; }
int phr_cues(const char *s, struct xrr_filecue *o, int room) { p_asked++; if (p_nfile < 0 || strcmp(s, "/m/Contents/0.mp3")) return -1; memcpy(o, p_file, sizeof *o * (size_t)(p_nfile < room ? p_nfile : room)); return p_nfile; }
void xrr_say(const char *t) { snprintf(p_said, sizeof p_said, "both %s", t); p_says++; }
void xrr_say_deck(int d, const char *t) { snprintf(p_said, sizeof p_said, "%d %s", d, t); p_says++; }

static struct cdjv_cue g_cue[9 + CDJV_MEMS]; static struct cdjv_deck g_k;
static void deck(uint32_t gen, uint32_t total, int hot)         /* a song with hot cues A, B .. at 10, 20 .. s, and the CUE point */
{
    memset(&g_k, 0, sizeof g_k); memset(g_cue, 0, sizeof g_cue); g_k.load_gen = gen; g_k.total_ms = total; g_k.have = CDJV_TOTAL; g_k.cues = g_cue;
    for (int i = 0; i < hot; i++) g_cue[g_k.ncues++] = (struct cdjv_cue){ .smp = 441000u * (unsigned)(i + 1), .kind = CDJV_CUE_HOT, .index = (uint8_t)i };
    g_cue[g_k.ncues++] = (struct cdjv_cue){ .smp = 99, .kind = CDJV_CUE_POINT };
}
static void mem(int d, int i, uint32_t ms, uint32_t flags) { p_cue[d][i][1] = flags; p_cue[d][i][2] = ms; }
static int count(int kind) { int n = 0; for (unsigned i = 0; i < g_k.ncues; i++) n += g_cue[i].kind == kind; return n; }

static void cues(void)
{
    p_length[0] = 240000; mem(0, 0, 30000, VC_SET); mem(0, 1, 60000, VC_SET | 0x40000000u); mem(0, 2, 5, 0); mem(0, 3, 999999, VC_SET); mem(0, 9, 0, VC_SET | 0x00ffffffu);
    deck(1, 240100, 2); cdjv_more_cues(0, &g_k, g_cue, 1000);
    CHECK(g_k.ncues == 6 && count(CDJV_CUE_MEMORY) == 3 && g_cue[3].smp == 30 * 44100 && g_cue[4].smp == 60 * 44100 && g_cue[5].smp == 0 && g_k.have & CDJV_MEM, "F1 memory cues with their mark: three; an empty place and one after the end of the song: not");
    deck(1, 240100, 8); cdjv_more_cues(0, &g_k, g_cue, 1010); CHECK(g_k.ncues == 12, "F1 with eight hot cues too");
    for (int i = 0; i < VC_CUES; i++) mem(1, i, 1000u * (unsigned)i, VC_SET);
    p_length[1] = 240000; deck(1, 240000, 8); cdjv_more_cues(1, &g_k, g_cue, 1010); CHECK(g_k.ncues == 9 + CDJV_MEMS, "F1 all ten beside eight hot cues and the CUE point: the list is full, not more");
    deck(2, 180000, 1); cdjv_more_cues(0, &g_k, g_cue, 1020); CHECK(!count(CDJV_CUE_MEMORY) && !(g_k.have & CDJV_MEM), "F2 the list is still that of the song before: none");
    p_length[0] = 0; deck(2, 0, 1); cdjv_more_cues(0, &g_k, g_cue, 1030); CHECK(!count(CDJV_CUE_MEMORY), "F2 no length on both sides: none");
    p_length[0] = 240000; p_gone = 1; deck(1, 240000, 1); cdjv_more_cues(0, &g_k, g_cue, 1040); CHECK(!count(CDJV_CUE_MEMORY) && g_k.ncues == 2, "F2 the list cannot be read: none, the hot cue stays"); p_gone = 0;
}
static void names(void)
{
    long now = 5000;
    deck(7, 1, 3); cdjv_more_cues(0, &g_k, g_cue, now); CHECK(!(g_k.have & CDJV_HOT_NAME), "F3 the file is not read yet: no names");
    int was = p_asked; for (int i = 0; i < 9; i++) cdjv_more_cues(0, &g_k, g_cue, now + i * 50); CHECK(p_asked == was, "F3 and it is not asked for with every picture");
    p_file[0] = (struct xrr_filecue){ 10003, 1, { 1, 2, 3 }, "DROP" }; p_file[1] = (struct xrr_filecue){ 55000, 2, { 0 }, "MOVED" }; p_file[2] = (struct xrr_filecue){ 30000, 0, { 0 }, "MEMORY" }; p_file[3] = (struct xrr_filecue){ 30000, 3, { 0 }, "THIRTEEN LETT" }; p_nfile = 4;
    deck(7, 1, 3); cdjv_more_cues(0, &g_k, g_cue, now + 600);
    CHECK(g_k.have & CDJV_HOT_NAME && !strcmp(g_cue[0].name, "DROP") && !g_cue[1].name[0] && !strcmp(g_cue[2].name, "THIRTEEN LETT"), "F3 names for A and C; B was moved on the player: none");
    was = p_asked; for (int i = 0; i < 99; i++) { deck(7, 1, 3); cdjv_more_cues(0, &g_k, g_cue, now + 1000 * i); } CHECK(p_asked == was && !strcmp(g_cue[0].name, "DROP"), "F3 asked once for a song");
    deck(8, 1, 3); p_nfile = 0; cdjv_more_cues(0, &g_k, g_cue, now + 700); CHECK(p_asked == was + 1 && g_k.have & CDJV_HOT_NAME && !g_cue[0].name[0], "F3 the next song: its own names, here none");
    deck(8, 1, 3); cdjv_more_cues(1, &g_k, g_cue, now + 700); CHECK(!(g_k.have & CDJV_HOT_NAME), "F3 the other deck's file by itself");
}
static struct cdjv_state g_s;
static void look(long now) { memset(&g_s, 0, sizeof g_s); cdjv_more(&g_s, now); }
static void rest(void)
{
    static const struct { int n; const char *t; } CH[] = { { 0, "CH 1" }, { 1, "CH 2" }, { 2, "MIC" }, { 3, "" }, { 5, "MASTER" }, { 6, "AUX" }, { 7, "" }, { -1, "" }, { 0x7fffffff, "" } };
    int ok = 1; long t = 100000;
    look(t); CHECK(!p_says && g_s.show_elapsed == 0 && !g_s.autoplay, "F4 the first look says nothing");
    for (unsigned i = 0; i < sizeof CH / sizeof *CH; i++) { p_sel = CH[i].n; look(t); ok &= !strcmp(g_s.fx_ch, CH[i].t) && !(g_s.have & CDJV_FX_CH) == !CH[i].t[0]; }
    CHECK(ok, "F4 the Beat FX channel by its number, and nothing for one we do not know");
    p_dj = 0; look(t); CHECK(!(g_s.have & CDJV_FX_CH), "F4 no engine yet: no channel"); p_dj = 1;
    p_rem[1] = 0; look(t += 250); CHECK(g_s.show_elapsed == 2 && !strcmp(p_said, "1 ELAPSED TIME"), "F5 TIME MODE on deck 2: elapsed there, and said");
    p_rem[1] = 1; look(t += 250); CHECK(!g_s.show_elapsed && !strcmp(p_said, "1 TIME LEFT"), "F5 and back");
    p_rem[0] = 2; look(t += 250); CHECK(g_s.show_elapsed == 1, "F5 never set: the player shows elapsed time then"); p_rem[0] = -1; look(t += 250); CHECK(!g_s.show_elapsed, "F5 cannot be read: time left, as before"); p_rem[0] = 1;
    p_says = 0; p_acue = 1; look(t + 100); int soon = p_says; look(t += 250); CHECK(!soon && p_says == 1 && !strcmp(p_said, "0 AUTO CUE ON"), "F6 AUTO CUE on deck 1: said once, within 250 ms");
    look(t += 250); p_acue = 0; look(t += 250); CHECK(p_says == 2 && !strcmp(p_said, "0 AUTO CUE OFF"), "F6 off again: said");
    p_acue = 3; look(t += 250); CHECK(!strcmp(p_said, "both AUTO CUE ON"), "F6 both decks at once (My Settings, AUTO PLAY)");
    p_says = 0; p_acue = 0; p_rem[0] = 0; look(t += 60000); CHECK(!p_says && g_s.show_elapsed == 1, "F6 changed while the view was away: no news, but right");
    p_acue = -1; look(t += 250); p_acue = 1; look(t += 250); CHECK(!p_says, "F6 not known in between: nothing is said");
    p_color = 0; look(t); CHECK(g_s.have & CDJV_CFX && !g_s.cfx_name[0], "F9 no Color FX on: known, and no name"); p_color = 2; look(t); CHECK(!strcmp(g_s.cfx_name, "SWEEP"), "F9 the one that is on, by its name, with the next picture");
    p_color = 4; look(t); CHECK(strlen(g_s.cfx_name) == sizeof g_s.cfx_name - 1 && p_asks == 1, "F9 a long name is cut, and the player's code was looked at once");
    p_auto = 1; look(t += 250); CHECK(g_s.autoplay == 1, "F7 AUTO PLAY is on"); p_auto = -1; look(t += 250); CHECK(!g_s.autoplay, "F7 not known: not shown");
}
/* both decks run in step; the sound goes on by a block of 64, or a whole stall, in the middle of the reads */
static long p_at, p_stall; static int p_reads, p_when;
static long t_place(void *engine, int ch) { if (engine != (void *)&p_dj) return -1; if (++p_reads == p_when) p_at += p_stall; return p_at + ch * 7000; }
static void places(void)
{
    static struct cdjv_state s; int ok = 1, most = 0;
    for (p_when = 0; p_when < 8; p_when++) for (p_stall = 64; p_stall < 50000; p_stall *= 25) {
        p_at = 100000; p_reads = 0; s.deck[0].pos_smp = 100000; s.deck[1].pos_smp = 107000 + 13230; cdjv_places(&p_dj, &s);
        if (s.deck[1].pos_smp - s.deck[0].pos_smp != 7000) ok = 0;
        if (p_reads > most) most = p_reads;
    }
    CHECK(ok && most == 5, "F10 both decks' places are of one moment, wherever the sound comes in between: 3 reads, 5 when it did");
    p_when = 0; p_at = -9000; cdjv_places(&p_dj, &s); CHECK(!s.deck[0].pos_smp && !s.deck[1].pos_smp, "F10 before the start is the start");
}
static void sticks(void)                         /* the sign of the song's stick */
{
    static const struct { struct cdjv_stick s; const char *is; } T[] = {
        { { 2, 0, 0, -1, 0 }, "USB1" }, { { 3, 0, 0, -1, KEEP_SIGN_ALL }, "USB2" }, { { 2, 0, 0, -1, 40 }, "USB1 40%" }, { { 3, 0, 0, -1, 1 }, "USB2 1%" }, { { 2, 0, 0, -1, KEEP_SIGN_BARE }, "USB1 NOT PROTECTED" },
        { { 0, 0, 0, -1, KEEP_SIGN_BARE }, "NOT PROTECTED" }, { { 0, 0, 0, -1, KEEP_SIGN_ALL }, "" }, { { 2, 1, 0, 100, KEEP_SIGN_LEFT }, "STICK OUT 1:40 LEFT" }, { { 3, 1, 0, 7000, KEEP_SIGN_LEFT }, "STICK OUT 9:59 LEFT" },
        { { 2, 1, 0, 0, KEEP_SIGN_LEFT }, "STICK OUT 0:00 LEFT" }, { { 2, 1, 0, -2, KEEP_SIGN_LEFT }, "STICK OUT" }, { { 2, 1, 0, -1, KEEP_SIGN_OUT }, "FROM MEMORY" }, { { 3, 1, 0, -1, KEEP_SIGN_BACK }, "USB2 IS BACK" },
        { { 2, 1, 0, -1, 0 }, "USB1" }, { { 2, 1, 1, 20, KEEP_SIGN_LEFT }, "RESCUE" } };
    int ok = 1; struct cdjv_deck k;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
        int r = cdjv_stick_sign(k.source, sizeof k.source, &T[i].s); if (strcmp(k.source, T[i].is) || r != (T[i].is[0] != 0)) { ok = 0; printf("  %u: '%s', not '%s'\n", i, k.source, T[i].is); }
    }
    CHECK(ok, "F11 the words beside the disk: a part in %, NOT PROTECTED, FROM MEMORY, IS BACK, STICK OUT 1:40 LEFT, RESCUE, silent says only the stick, and each fits its room");
}
int main(int argc, char **argv)
{
    if (argc > 1) { (void)argv; p_words = 0; p_get = 0; p_length[0] = 240000; mem(0, 0, 30000, VC_SET); deck(1, 240000, 2); cdjv_more_cues(0, &g_k, g_cue, 1); look(1); return g_k.ncues == 3 && !(g_k.have & CDJV_MEM) && !(g_s.have & (CDJV_FX_CH | CDJV_CFX)) ? 0 : 1; }
    cues(); names(); rest(); places(); sticks();
    char c[600]; snprintf(c, sizeof c, "'%s' refused", argv[0]); CHECK(system(c) == 0, "F8 the player's code is not the known one: no memory cues, no channel and no Color FX, the rest as before");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
