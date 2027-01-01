/* host_dcsync_rig.h -- ExtendRR: deck 3's thread, one round at a time on a clock of our own, for tests/host_dcsync_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * deckc.c, dc_core.c, dc_sync.c, dc_hop.c and dc_cue.c are the real ones. The engine is a stand-in with what matters for time: 96 blocks of 1.451 ms
 * made ahead, so that a tempo or a push is heard 139 ms after it was asked for, and a new place after the first 48 of them. Decks 1 and 2 are songs
 * with beats, a tempo, a loop and a fader; their place is read with an error of up to a millisecond, as on the player. Every run is the same.
 */
#define _GNU_SOURCE
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/deckc/deckc_int.h"
#include "../src/platform/input.h"
#include "../src/platform/stockui.h"
static int64_t t_us = 1000000;
int64_t xd_clock(void) { return t_us; }
long xd_us(void) { return (long)t_us; }
long xrr_now_ms(void) { return (long)(t_us / 1000); }
static char t_said[400]; static int t_loud;
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(t_said, sizeof t_said, f, a); va_end(a); if (t_loud) printf("      %7.2f %s\n", (double)t_us / 1e6, t_said); }
#include "../src/mods/deckc/deckc.c"
#include "../src/mods/deckc/dc_orders.c"
#include "../src/mods/deckc/dc_relief.c"
#include "../src/mods/slip/slip.h"

static unsigned t_seed; static double rnd(void) { t_seed = t_seed * 1103515245u + 12345u; return (double)(t_seed >> 8) / 16777216.; }

/* ---- a song: beats of one length, from `first` on; frames ---- */
struct song { double bpm, first; int beats; };
static double one(const struct song *s) { return 60. * XD_RATE / s->bpm; }
static double beat_of(const struct song *s, double at) { return (at - s->first) / one(s); }

/* ---- the engine ---- */
#define RING 96
#define BLOCK_US (64e6 / XD_RATE)
static struct { struct xd_info i; struct song s; double v[RING + 1], mk, heard; int64_t next; int in, out, go, runs, wait, on, bend, lag; double in_, out_; int loop, slip_n; float fader; int seeks; int hand; double sp, to, by; } X;
static void x_make(void)
{
    double sp = (100000. + X.i.tempo + X.bend) / 100000.;
    if (X.hand) { double to = X.hand == 2 ? sp : X.to; X.sp = X.sp < to - X.by ? X.sp + X.by : X.sp > to + X.by ? X.sp - X.by : to; if (X.hand == 2 && X.sp == sp) X.hand = 0; sp = X.sp; }
    X.v[X.in++ % (RING + 1)] = X.mk; X.mk += 64 * sp;
    if (X.loop == 2 && X.mk >= X.out_) X.mk -= X.out_ - X.in_;
}
static void x_place(double at) { X.in = X.out = 0; X.mk = X.heard = at; X.wait = X.lag; X.runs = 0; }
static void x_until(int64_t us)
{
    while (X.next <= us) {
        X.next += (int64_t)BLOCK_US;
        if (X.i.state == XD_PLAYING) {
            if (X.wait > 0) { if (!--X.wait) for (int n = 0; n < RING / 2; n++) x_make(); continue; }
            if (X.in > X.out) { X.runs = 1; X.out++; X.heard = X.v[X.out % (RING + 1)]; }
        }
        for (int n = 0; n < 4 && X.in - X.out < (X.hand ? 12 : RING); n++) x_make();
    }
    if (X.out == X.in) X.heard = X.mk; else X.heard = X.v[X.out % (RING + 1)];
    X.i.pos = (int32_t)X.heard;
}
/* The keys go through dc_core.c; the engine's calls */
int xd_start(int n) { X.on = n; return XD_OK; }
int xd_ways(int w) { (void)w; return XD_OK; }
static int x_ways = XD_PHONES | XD_MIX; int xd_ways_in(void) { return x_ways; }
int xd_out(int x, int w) { (void)x; X.i.out = (uint8_t)w; return XD_OK; }
int xd_fader(int x, float v) { (void)x; X.fader = v; return 0; }
int xd_squeezed(int x) { (void)x; return 1000; }
int xd_get(int x, struct xd_info *o) { (void)x; x_until(t_us); *o = X.i; return 0; }
int xd_where(int x, int32_t *p) { (void)x; x_until(t_us); *p = (int32_t)X.heard; return X.i.state == XD_PLAYING && X.runs; }
int xd_load_song(int x, const char *p, const struct xd_info *a) { (void)x; (void)p; X.i = *a; X.i.state = XD_READY; X.i.len = 400 * XD_RATE; x_place(0); return 0; }
int xd_eject(int x) { (void)x; memset(&X.i, 0, sizeof X.i); X.i.state = XD_EMPTY; return 0; }
int xd_play(int x, int on) { (void)x; x_until(t_us); if (on && X.i.state >= XD_READY) X.i.state = XD_PLAYING; if (!on && X.i.state == XD_PLAYING) { X.i.state = XD_READY; X.runs = 0; } return 0; }
int xd_seek(int x, int32_t p) { (void)x; x_until(t_us); X.loop = 0; X.seeks++; x_place(p); return 0; }
int xd_bend(int x, int32_t t) { (void)x; x_until(t_us); X.bend = t; return 0; }
int xd_tempo(int x, int32_t t) { (void)x; x_until(t_us); X.i.tempo = t; return 0; }
int xd_master_tempo(int x, int on) { (void)x; X.i.master_tempo = (uint8_t)on; return 0; }
int xd_volume(int x, float v) { (void)x; (void)v; return 0; }
void xd_worker_prio(void) { }
int xd_hold(int x) { (void)x; return XD_W_NOT_YET; } int xd_hold_on(int x, struct xd_hold_look *o) { (void)x; (void)o; return 0; } int xd_hold_go(int x, int how) { (void)x; (void)how; return XD_W_BUSY; } void xd_hold_less(int x) { (void)x; }
int xd_mem_left_mb(void) { return 200; }
void xd_look(struct xd_diag *o) { memset(o, 0, sizeof *o); o->least = RING; o->tempo_least[0] = o->tempo_least[1] = 9999; o->gap_us = 1600; }
void xd_real_deck(int d, struct xd_real *o) { (void)d; memset(o, 0, sizeof *o); o->ahead = -1; }
void xd_power_tick(long now) { (void)now; }
void xd_power(struct xd_power *o) { memset(o, 0, sizeof *o); o->seconds = (int)(t_us / 1000000); o->left = 500; }
int xd_hop_song(int x, const struct bm_beat *b, uint32_t n) { (void)x; (void)b; (void)n; return XD_OK; }
int xd_hop_cues(int x, const struct xd_cue *c) { (void)x; (void)c; return XD_OK; }
int xd_hop_cue(int x, int i, int snap) { (void)x; (void)i; (void)snap; return XD_W_RANGE; }
int xd_hop_beats(int x, int n) { (void)x; X.mk += n * one(&X.s); return XD_OK; }
int xd_loop_auto(int x, int n32, int snap) { (void)x; double b = beat_of(&X.s, X.heard), q = snap / 8.; if (X.loop == 2) { X.loop = 1; return XD_OK; } b = snap ? floor(b / q + .5) * q : b; X.in_ = X.s.first + b * one(&X.s); X.out_ = X.in_ + n32 / 32. * one(&X.s); X.loop = 2; X.i.why = 0; return XD_OK; }
int xd_loop_in(int x, int s) { (void)x; (void)s; return XD_W_BUSY; } int xd_loop_out(int x, int s) { (void)x; (void)s; return XD_W_BUSY; }
int xd_loop_exit(int x, int s) { (void)x; (void)s; X.loop = 1; return XD_OK; } int xd_loop_size(int x, int u) { (void)x; (void)u; return XD_OK; } int xd_loop_slip_out(int x) { (void)x; X.loop = 0; return XD_OK; }
int xd_hop_get(int x, struct xd_hop_info *o) { (void)x; memset(o, 0, sizeof *o); o->loop = (uint8_t)X.loop; o->in = (int32_t)X.in_; o->out = (int32_t)X.out_; o->n32 = (int32_t)lrint((X.out_ - X.in_) / one(&X.s) * 32); o->beats = 1; return 0; }
/* on from here by so many frames, without a gap: with xd_hop.c's KEEP, 46 ms after it was asked for */
int xd_hop_slip(int x, int32_t n) { (void)x; x_until(t_us); if (X.in - X.out > 32) { X.mk = X.v[(X.out + 32) % (RING + 1)]; X.in = X.out + 32; } X.mk += n; X.slip_n++; return X.loop == 2 ? XD_W_BUSY : XD_OK; }
/* the hand on the record, as xd_hand.c: 12 blocks ahead and no more, a ramp from block to block */
#ifndef BASE
int xd_wheel(int x, int on, float speed, int ms)
{
    (void)x; x_until(t_us);
    if (on && X.i.state != XD_PLAYING) return XD_W_BUSY;
    if (on && !X.hand) { X.sp = (100000. + X.i.tempo + X.bend) / 100000.; if (X.in - X.out > 12) { X.mk = X.v[(X.out + 12) % (RING + 1)]; X.in = X.out + 12; } }
    if (!on && X.hand != 1) return XD_OK;
    X.hand = on ? 1 : 2; X.to = speed; X.by = ms ? 1.451 / ms : 100; return XD_OK;
}
int xd_wheel_leads(int x) { (void)x; return X.i.state == XD_PLAYING && X.hand; }
void xd_wheel_look(int x, uint32_t *m, int *a) { (void)x; *m = 0; *a = 12; }
#endif
static int t_vinyl = 1; int xrr_jog_vinyl(int d) { (void)d; return t_vinyl; } int xrr_jog_adjust(void) { return 0; }
int xrr_deck_info(xrr_deckset *o) { memset(o, 0, sizeof *o); o->vsa[0] = 128; return 0; } int xrr_vsa_ms(int v) { return v == 128 ? 330 : 0; }
int xd_first_sound(int x, int32_t f, int n, float l, int32_t *at) { (void)x; (void)f; (void)n; (void)l; *at = -1; return 0; }

/* ---- decks 1 and 2 ---- */
struct real { struct song s; double at, tempo, in, out; int plays, loaded, level; unsigned id; };       /* at: frames; tempo %; out > in: it loops */
static struct real R[2]; static int t_master = -1, t_noise = 1;
static void r_until(double us) { for (int d = 0; d < 2; d++) if (R[d].plays) { R[d].at += us * XD_RATE / 1e6 * (1 + R[d].tempo / 100); while (R[d].out > R[d].in && R[d].at >= R[d].out) R[d].at -= R[d].out - R[d].in; } }
int dc_room_known(void) { return 1; }
void dc_room_get(int d, struct dc_room *o) { memset(o, 0, sizeof *o); o->loaded = R[d].loaded; o->song = R[d].id; o->plays = R[d].plays; o->level = R[d].level; o->tempo = (int32_t)(R[d].tempo * 1000); o->bpm = R[d].s.beats ? (uint32_t)lrint(R[d].s.bpm * (100 + R[d].tempo)) : 0; }
int dc_room_beat(int d, int32_t mt, int64_t *q, uint32_t *bar) { (void)mt; if (!R[d].s.beats) return -1; double b = beat_of(&R[d].s, R[d].at + (t_noise ? (rnd() - .5) * 88 : 0)); *q = (int64_t)floor(b * 65536); *bar = (uint32_t)(((int64_t)floor(b) % 4 + 4) % 4) + 1; return 0; }
int32_t dc_room_offset(int d) { (void)d; return 0; }
int dc_phones(int *m, int *l) { *m = *l = 500; return 0; }
int dc_room_cue(int d) { (void)d; return 0; } int dc_room_knobs(int d, int l, int h) { (void)d; (void)l; (void)h; return 0; }
int dc_room_master(void) { return t_master; } int dc_room_lock(void) { return 0; } int dc_room_isolator(void) { return 0; } int xd_isolator(int x, int on) { (void)x; (void)on; return XD_OK; } int dc_room_active(void) { return 0; } void dc_room_awake(void) { }
int dc_room_cross(int *thru) { *thru = 1; return 500; }
static int t_snap = 8; int dc_room_snap(int d) { (void)d; return t_snap; } int dc_room_autocue(void) { return 0; }

/* ---- its song's beats ---- */
pthread_mutex_t dc_about_m = PTHREAD_MUTEX_INITIALIZER; struct dc_about dc_about[DC_SONGS];
static int g_beat(void *c, uint32_t i, struct bm_beat *o) { (void)c; *o = (struct bm_beat){ (uint16_t)(i % 4 + 1), (uint16_t)lrint(X.s.bpm * 100), (uint32_t)lrint((X.s.first + i * one(&X.s)) / 44.1) }; return 0; }
int dc_song_grid(int x, struct bm_grid *g) { (void)x; memset(g, 0, sizeof *g); g->read = g_beat; g->n = (uint32_t)X.s.beats; return X.s.beats; }
int dc_song_find(int k, uint32_t i, struct dc_song *o) { (void)k; (void)i; (void)o; return -1; } int dc_song_gone(int k, uint32_t i) { (void)k; (void)i; return 0; }
void dc_song_read(int x, const struct dc_song *s, int (*w)(void)) { (void)x; (void)s; (void)w; } void dc_song_cue(int x, int i, int32_t a) { (void)x; (void)i; (void)a; } void dc_song_point(int x, int32_t a) { (void)x; (void)a; } void dc_song_drop(int x) { (void)x; } int dc_song_reading(int x) { (void)x; return 0; }

/* ---- nothing of these is needed ---- */
void dc_show(long n) { (void)n; } void dc_show_off(void) { } void dc_names(void) { } int dc_keys_in(void) { return 0; } void dc_led_look(void) { } void dc_led_poll(int u) { (void)u; }
int dc_left_in(void) { return 0; } void dc_left_look(void) { } void dc_left_sound(void) { } int dc_left_can(void) { return 1; } void dc_left_off(void) { } void dc_left_off_four(void) { } void dc_loud(float v) { (void)v; }
void dc_heard_look(void) { } void dc_back_keep(int test) { (void)test; } void dc_back_look(void) { } void dc_back_drop(void) { } void dc_back_load(void) { } int dc_room_cuelevel(void) { return DC_ACUE_MEMORY; }
static int m_begun; int dc_move_begin(int d, int k, uint32_t i, int32_t t) { (void)d; (void)k; (void)i; (void)t; m_begun++; return DC_G_OK; }
void dc_move_off(void) { } int dc_move_busy(void) { return 0; } int dc_move_any(void) { return 0; } int dc_move_share(void) { return 1000; } int dc_move_unheard(void) { return 0; } int dc_move_now(int *d, int *w) { *d = *w = 0; return GV_OFF; } void dc_move_seen(void) { }
int xrr_mods_on(void) { return 1; } int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "deckc")) return 0; snprintf(o, n, "mix"); return 1; }          /* it is on: deckc's own thread asks, for OFF counts at once */ int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; } int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
int teach_step(struct teach_run *r, const struct teach_in *i) { (void)r; (void)i; return 0; } void teach_begin(struct teach_run *r, long ms) { (void)r; (void)ms; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->master = t_master == d; return 0; } int rrp_computer_mode(void) { return 0; } int rrp_stock_message(void) { return 0; } const char *rrp_stock_elsewhere(void) { return NULL; } int rrp_stock_screen(void) { return 1; } int rrp_stock_menu(void) { return 0; }

/* ---- time goes on ---- */
static unsigned t_n;
static void go(int ms) { for (; ms > 0; ms -= 10) { t_us += 10000; r_until(10000); step(t_n++); } }
static void key(int k, int ms) { dc_lock(0); D.in.ms = xrr_now_ms(); dc_press(&D.h, &D.in, k, 0, 0); dc_unlock(); go(ms); if (k == DC_K_SYNC) { dc_lock(0); dc_sync_up(&D.h); dc_unlock(); } }
static const char *says(void) { static char t[52]; struct dc_words w; struct dc_more m = { 0 }; dc_words(&D.h, &D.in, &m, &w); snprintf(t, sizeof t, "%s", w.say); return t; }
/* what is heard, against the beat of deck d: ms late (+) or early (-); half: a beat of deck 3 may lie between two of its */
static double off(int d)
{
    x_until(t_us);
    double a = beat_of(&R[d].s, R[d].at), b = beat_of(&X.s, X.heard), sp = 60000. / (R[d].s.bpm * (1 + R[d].tempo / 100)), mine = 60000. / X.s.bpm / (1 + X.i.tempo / 100000.);
    double r = sp / mine; int half = r > 1.5, dbl = r < .67;
    double e = dbl ? a / 2 - b : half ? a * 2 - b : a - b, by = 1;
    if (dbl) by = .5;                            /* one of its beats lies on every second one of the room's: either will do */
    e -= floor(e / by + .5) * by;
    return e * mine;
}
static double tempo(int d) { double want = R[d].s.bpm * (1 + R[d].tempo / 100), is = X.s.bpm * (1 + (X.i.tempo + X.bend) / 100000.), r = want / is; return (r > 1.5 ? is * 2 : r < .67 ? is / 2 : is) / want * 100 - 100; }
static void world(double b1, double b2, double b3)
{
    memset(&D.h, 0, sizeof D.h); dc_init(&D.h); memset(&D.in, 0, sizeof D.in); memset(&D.s, 0, sizeof D.s); memset(&D.l, 0, sizeof D.l); memset(&dk_watch, 0, sizeof dk_watch); memset(&X, 0, sizeof X); memset(R, 0, sizeof R); lh_init(&D.st);
    t_seed = 1; t_n = 0; t_vinyl = 1; t_snap = 8; m_begun = 0; X.lag = 20; X.s = (struct song){ b3, 4000, 600 }; X.next = t_us; X.i.state = XD_EMPTY;
    D.in.seat = D.in.act = D.in.master = -1; D.ref = -1; D.own = 0; D.in_at = D.next_at = D.key_at = DS.awake = D.halted_at = 0; D.set = 0; DS.fader = DC_F_ONE; D.phones = 1; D.sent = XD_PHONES; DS.measured = 9; D.trim = D.loud = 1; dk_mode = DC_MIX; dk_state = UP; for (int i = 0; i < RECENT; i++) dk_watch.left[i] = 500;
    double b[2] = { b1, b2 }; for (int d = 0; d < 2; d++) R[d] = (struct real){ .s = { b[d], 3000 + 777 * d, 600 }, .loaded = b[d] > 0, .id = 100u + (unsigned)d };
    t_master = -1; X.i.bpm_x100 = (uint32_t)lrint(b3 * 100); D.pick = (struct dc_song){ .kind = 2, .id = 11, .bpm_x100 = X.i.bpm_x100, .path = "/a" };
    go(1100); dc_lock(0); dc_press(&D.h, &D.in, DC_K_LOAD, 0, 1); dc_unlock(); go(600);
}
static void plays(int d, double at, int master) { R[d].at = at; R[d].plays = 1; if (master) t_master = d; }
static void fader3(float v) { D.st.on = LH_ALL; D.st.c[LH_FADER].val = D.st.c[LH_FADER].hand = v; D.st.c[LH_FADER].live = 1; }
