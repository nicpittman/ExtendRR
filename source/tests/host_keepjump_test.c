/* host_keepjump_test.c -- ExtendRR: TRACK SEARCH back to the beginning of a song in memory (src/mods/keep/keep_jump.c): when it jumps, when the
 * player does it, and what a deck without its stick does.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/abi/rr108.h"
static uintptr_t t_pe, t_dj = 77; static uint8_t t_work[2][32];
static void s_setpos(uintptr_t p, int32_t ms, int x); static uintptr_t s_getcue(uintptr_t r, int n); static int s_loopexit(uintptr_t dj, int d, int x), s_cueback(uintptr_t dj, int d, int x); static uintptr_t s_time(void);
#undef PE_CELL
#define PE_CELL ((uintptr_t)&t_pe)
#undef PE_PLAYERS
#define PE_PLAYERS 16
#undef DJIF_CELL
#define DJIF_CELL ((uintptr_t)&t_dj)
#undef TS_WORK
#define TS_WORK ((uintptr_t)t_work)
#undef TS_TIME
#define TS_TIME ((uintptr_t)s_time)
#undef DJ_CUEBACK
#define DJ_CUEBACK ((uintptr_t)s_cueback)
#undef DJ_LOOPEXIT
#define DJ_LOOPEXIT ((uintptr_t)s_loopexit)
#undef A_PL_SETPOS
#define A_PL_SETPOS ((uintptr_t)s_setpos)
#undef A_PR_GETCUE
#define A_PR_GETCUE ((uintptr_t)s_getcue)
#undef SS_PL_AUTOSET                             /* a pointer is 8 bytes here */
#define SS_PL_AUTOSET 0xf28u
#undef KEEP_JUMP_CODE
#define KEEP_JUMP_CODE { 16, 0xe92d41f0u }
#include "../src/mods/keep/keep_jump.c"

static uint8_t g_player[2][0x1000] __attribute__((aligned(16))), g_auto[64] __attribute__((aligned(8))), g_cue[64] __attribute__((aligned(8))), g_reader[8]; static uintptr_t g_list[2], g_eng[4], g_code = 0xe92d41f0u;
int rrp_peek(uint32_t a, void *o, size_t n)
{
    if (a == 16) { *(uintptr_t *)o = g_code; return 0; }
    if (a < 4096) return -1;
    if (a >= TS_WORK && a < TS_WORK + sizeof t_work) { *(uintptr_t *)o = *(unsigned *)a; return 0; }      /* a word of the player's, not a pointer */
    if (a == (uintptr_t)g_cue + SS_CUE_AT) { *(uintptr_t *)o = *(unsigned *)a; return 0; }
    memcpy(o, (const void *)a, n == 4 ? sizeof(uintptr_t) : n); return 0;
}
static int g_pos, g_cueback, g_exit, g_at = 60000, g_state = 18, g_keep = KEEP_ALL, g_here = 1, g_plays = 1, g_loop, g_loads, g_slips, g_said, g_mode_rev, g_id = 9; static struct kp_song g_song;
static void s_setpos(uintptr_t p, int32_t ms, int x) { g_pos += p == (uintptr_t)g_player[0] && !ms && !x; }
static uintptr_t s_getcue(uintptr_t r, int n) { return r == (uintptr_t)g_reader && !n ? (uintptr_t)g_cue : 0; }
static int s_loopexit(uintptr_t dj, int d, int x) { g_exit += dj == 77 && !d && !x; return 0; }
static int s_cueback(uintptr_t dj, int d, int x) { g_cueback += dj == 77 && !d && !x; return 0; }
static uintptr_t s_time(void) { return 123456; }
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = (uint32_t)(d ? 6 : g_state); *kind = 2; *id = (uint32_t)g_id; return 0; }
int rrp_deck_loads(int d, int *kind, uint32_t *id) { (void)d; (void)kind; (void)id; return g_loads; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; (void)seen; o->elapsed_ms = g_at; o->total_ms = 300000; o->playing = g_plays; return 0; }
int rrp_deck_slip(int d, int *s, int32_t *ms) { (void)d; *s = g_slips; *ms = 0; return 0; }
int xrr_slip_deck(int d, int *s, int *rev) { (void)d; *s = 0; *rev = g_mode_rev; return 0; }
struct kp_song *kp_of(int d, int kind) { (void)kind; return d ? NULL : &g_song; }
int kp_here(struct kp_song *k, uint32_t from, uint32_t to) { (void)k; (void)to; return g_here && !from; }
uint32_t kp_byte_of(int d, uint32_t page, int32_t frame, uint32_t size) { (void)d; (void)page; (void)size; return (uint32_t)frame; }
int kp_plays(int d) { (void)d; return g_plays; }
int kp_loop(int d, int32_t *in, int32_t *out) { (void)d; *in = *out = 0; return g_loop; }
int xrr_keep_state(int d) { return d ? KEEP_NOT : g_keep; }
int xrr_warn_say(const struct xrr_warn *w) { (void)w; g_said++; return 1; }
void xrr_warn_done(const char *id) { (void)id; }
int xrr_onkey_install(void) { return 0; } int xrr_onkey_claim(xrr_onkey_fn f) { (void)f; return 0; }
static void again(void)
{
    g_pos = g_cueback = g_exit = g_said = g_loads = g_slips = g_mode_rev = g_loop = 0; g_at = 60000; g_state = 18; g_keep = KEEP_ALL; g_here = g_plays = 1; g_song.gone = g_song.back = g_song.seen = g_song.check = 0; g_song.state = KP_WHOLE; g_song.size = 9000000; g_song.page = 5;
    memset(t_work, 0, sizeof t_work); memset(g_player, 0, sizeof g_player); memset(g_auto, 0, sizeof g_auto); memset(g_cue, 0, sizeof g_cue); later(5000);
    uint8_t *p = g_player[0]; static uint8_t none[16]; p[SS_PL_LOADED] = 1; *(uintptr_t *)(p + PL_F04) = 0; *(uintptr_t *)(p + SS_PL_AUTOCUE) = (uintptr_t)g_auto; *(uintptr_t *)(p + PL_E9C) = (uintptr_t)none; *(uintptr_t *)(p + SS_PL_READER) = (uintptr_t)g_reader;
}
static int nothing(void) { return !xrr_keep_track(0, -1) && !g_pos && !g_cueback; }
int main(void)
{
    for (int d = 0; d < 2; d++) g_list[d] = (uintptr_t)g_player[d];
    g_eng[PE_PLAYERS / 8] = (uintptr_t)g_list; t_pe = (uintptr_t)g_eng;
    again(); CHECK(nothing(), "J1 not wanted: the player's");
    g_code = 1; xrr_keep_keys(1); CHECK(g_known < 0 && nothing() && log_has("stays a load"), "J2 another program: never, and the log says so");
    g_code = 0xe92d41f0u; g_known = 0; xrr_keep_keys(1);
    again(); CHECK(xrr_keep_track(0, -1) && g_pos == 1 && !g_cueback && !g_exit, "J3 AUTO CUE off: to 0:00, and the key is kept");
    CHECK(!xrr_keep_track(1, -1), "J4 a deck without a song: the player's");
    again(); CHECK(!xrr_keep_track(0, 1) && !g_pos, "J5 TRACK SEARCH on: the player's");
    again(); g_at = 1500; CHECK(nothing(), "J6 at the beginning: the player's, the song before");
    again(); xrr_keep_track(0, -1); g_at = 300; later(600); g_pos = 0; int again_ = xrr_keep_track(0, -1); CHECK(!again_ && !g_pos && *(unsigned *)(t_work[0] + TS_WORK_PRESS) == 123456, "J7 once more soon after: the player's, and it is told that the last press was just now");
    again(); g_at = 300; xrr_keep_track(0, -1); CHECK(!*(unsigned *)(t_work[0] + TS_WORK_PRESS), "J8 but not without a jump of ours");
    again(); g_loop = 1; CHECK(xrr_keep_track(0, -1) && g_exit == 1 && g_pos == 1, "J9 a loop is left first");
    static const char *const W[] = { "J10 a load runs", "J11 a search runs", "J12 slip", "J13 reverse", "J14 the engine loads", "J15 the beginning is not here", "J16 the copy is not compared yet", "J17 no song is loaded" };
    for (int i = 0; i < 8; i++) {
        again(); if (i == 0) g_loads = RRP_LOADS; else if (i == 1) *(unsigned *)t_work[0] = 1; else if (i == 2) g_slips = 1; else if (i == 3) g_mode_rev = 1; else if (i == 4) g_player[0][SS_PL_LOADING] = 1; else if (i == 5) { g_here = 0; g_song.state = KP_COPY; } else if (i == 6) g_song.check = 1; else g_state = 7;
        CHECK(nothing(), W[i]);
    }
    again(); g_song.state = KP_COPY; CHECK(xrr_keep_track(0, -1) && g_pos == 1, "J18 not all of it is here, but its beginning is");
    again(); g_auto[SS_AC_ON] = 1; CHECK(nothing(), "J19 AUTO CUE on, and the DJ has set the cue: the player's, it sets the cue anew");
    again(); g_auto[SS_AC_ON] = 1; g_player[0][SS_PL_AUTOSET] = 1; CHECK(xrr_keep_track(0, -1) && g_cueback == 1 && !g_pos, "J20 AUTO CUE on, and its own cue: there, in standby, as after the load");
    again(); g_song.gone = 1; g_keep = KEEP_ALONE; CHECK(xrr_keep_track(0, -1) && g_pos == 1 && !g_said, "J21 its stick is out: the beginning comes from memory");
    again(); g_song.gone = 1; g_keep = KEEP_ALONE; CHECK(xrr_keep_track(0, 1) && !g_pos && g_said == 1, "J22 its stick is out and TRACK SEARCH on: it would only stop the song. It plays on, and the deck says why");
    again(); g_song.gone = 1; g_keep = KEEP_ALONE; g_plays = 0; CHECK(!xrr_keep_track(0, 1), "J23 it does not play: the player's");
    again(); g_song.gone = 1; g_song.seen = 1; g_keep = KEEP_ALONE; CHECK(!xrr_keep_track(0, 1) && !g_said, "J24 the stick is in again: the player's");
    xrr_keep_keys(0); again(); CHECK(nothing(), "J25 switched off: the player's");
    RESULT();
}
