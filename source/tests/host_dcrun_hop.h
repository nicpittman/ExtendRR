/* host_dcrun_hop.h -- ExtendRR: from a pad to the engine and back to the screen (dc_hop.c), for tests/host_dcrun_test.c. The engine's part is a
 * stand-in that keeps a loop as a number; the sound of it is tests/host_hop_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/decks/xd_hop.h"
#include "../src/mods/songstart/songstart.h"
static struct { struct xd_hop_info i; int beats, songs, cues, cue, by, snap, stuck, moved, slips; } N_[DC_OURS];           /* e_m */
#define N N_[0]
#define H_IN E_IN; e_run(x); if (X_[x].i.state != XD_PLAYING) { E_OUT; return XD_W_BUSY; } if (!N_[x].beats) { E_OUT; return XD_W_NOT_YET; }
static void h_loop(int x, int n32) { int32_t l = (int32_t)(21000LL * n32 / 32); N_[x].i.loop = 2; N_[x].i.n32 = n32; N_[x].i.in = X_[x].i.pos; N_[x].i.out = X_[x].i.pos + l; }         /* 126 BPM: 21000 frames a beat */
int xd_hop_song(int x, const struct bm_beat *b, uint32_t n) { (void)b; E_IN; N_[x].beats = (int)n; N_[x].songs++; E_OUT; return XD_OK; }
int xd_hop_cues(int x, const struct xd_cue c[XD_CUES]) { E_IN; memcpy(N_[x].i.c, c, sizeof N_[x].i.c); N_[x].cues++; E_OUT; return XD_OK; }
int xd_cues_read(const uint8_t *f, uint32_t n, struct xd_cue c[XD_CUES]) { (void)f; (void)n; memset(c, 0, XD_CUES * sizeof *c); for (int i = 0; i < 6; i += 2) c[i] = (struct xd_cue){ .at = 441000 * (i + 1), .set = 1, .rgb = { 255, 0, 0 } }; return 3; }
int xd_hop_cue(int x, int i, int snap) { H_IN; if (X_[x].hold) { E_OUT; return XD_W_BUSY; } if (!N_[x].i.c[i].set) { E_OUT; return XD_W_RANGE; } X_[x].i.pos = N_[x].i.c[i].at; N_[x].i.loop = 0; N_[x].cue++; N_[x].snap = snap; E_OUT; return XD_OK; }
int xd_hop_beats(int x, int n) { H_IN; if (X_[x].hold) { E_OUT; return XD_W_BUSY; } int32_t to = X_[x].i.pos + n * 21000; int rc = to < 0 ? XD_W_RANGE : XD_OK; if (!rc) { X_[x].i.pos = to; N_[x].by += n; } E_OUT; return rc; }
int xd_loop_auto(int x, int n32, int snap) { H_IN; if (X_[x].hold) { E_OUT; return XD_W_BUSY; } N_[x].snap = snap; if (N_[x].i.loop == 2 && N_[x].i.n32 == n32) N_[x].i.loop = 1; else h_loop(x, n32); E_OUT; return XD_OK; }
int xd_loop_in(int x, int snap) { (void)snap; H_IN; int rc = N_[x].i.loop == 2 ? XD_W_BUSY : XD_OK; if (!rc) { N_[x].i.in_set = 1; N_[x].i.in = X_[x].i.pos; } E_OUT; return rc; }
int xd_loop_out(int x, int snap) { (void)snap; H_IN; int rc = N_[x].i.in_set ? XD_OK : XD_W_BUSY; if (!rc) { N_[x].i.in_set = 0; h_loop(x, 128); } E_OUT; return rc; }
int xd_loop_exit(int x, int snap) { (void)snap; H_IN; if (!N_[x].stuck) N_[x].i.loop = N_[x].i.loop == 2 ? 1 : N_[x].i.loop == 1 ? 2 : 0; N_[x].moved++; E_OUT; return XD_OK; }
void xd_loop_keep(int x, int32_t in, int32_t out) { E_IN; if (out > in) { N_[x].i.loop = 1; N_[x].i.in = in; N_[x].i.out = out; } E_OUT; }
int xd_loop_slip_out(int x) { H_IN; N_[x].slips++; N_[x].i.loop = 0; E_OUT; return XD_OK; }
int xd_loop_size(int x, int up) { H_IN; N_[x].i.n32 = up ? N_[x].i.n32 * 2 : N_[x].i.n32 / 2; E_OUT; return XD_OK; }
int xd_hop_get(int x, struct xd_hop_info *o) { E_IN; *o = N_[x].i; o->beats = N_[x].beats > 0; E_OUT; return 0; }
static volatile int t_snap = 8, t_snaps[2] = { -1, -1 }; int dc_room_snap(int d) { return t_snaps[d & 1] >= 0 ? t_snaps[d & 1] : t_snap; }          /* t_snaps: a side of its own */
static volatile int t_autocue; int dc_room_autocue(void) { return t_autocue; }
static volatile int t_cuelevel = DC_ACUE_MEMORY; int dc_room_cuelevel(void) { return t_cuelevel; }
static volatile int t_how; int xrr_songstart(void) { return t_how; }
static volatile int t_awake; void dc_room_awake(void) { t_awake++; }
static volatile int32_t t_sound = -1;            /* the song's first sound; 8 s of it are decoded */
int xd_first_sound(int x, int32_t from, int n, float level, int32_t *at) { (void)level; *at = -1; if (from >= 8 * XD_RATE) return 0; if (from + n > 8 * XD_RATE) n = 8 * XD_RATE - from; if (t_sound >= from && t_sound < from + n) *at = t_sound; return n; }
static void h_drop(int x) { N_[x].i.loop = N_[x].i.loop != 0; N_[x].i.in_set = 0; }     /* e_m: another place: out of the loop, and RELOOP still has it */
static void h_new(int x) { N_[x].i.loop = N_[x].i.in_set = 0; N_[x].i.n32 = 0; memset(N_[x].i.c, 0, sizeof N_[x].i.c); N_[x].beats = 0; }          /* e_m: a new song */
