/* deck3_host.c -- ExtendRR Studio: a stand-in for the engine of Deck 3 (source/src/mods/decks/decks.h, xd_int.h). No sound: a song is a
 * place that moves with the clock, its tempo and the jog. Loading takes a moment, the last frame ends it, and what a player would
 * measure (time left on the processor, memory, gaps in the sound) are fixed numbers of a player that has enough of everything.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "deck3_host.h"
#include "../../source/src/platform/decks.h"

enum { READY_MS = 900, ALL_MS = 3500 };          /* ESTIMATES: until PLAY works, until the whole file is read */
enum { LEFT = 620, COST = 190, MEM_MB = 200 };   /* thousandths of a core that are left and that it takes, MB: made up, always enough */
struct sim_deck3 sim_deck3[2];
#define X sim_deck3[x]
#define EACH for (int x = 0; x < 2; x++)
#define ONE(x) do { if ((unsigned)(x) > 1 || !X.on) return XD_W_OFF; sim_deck3_run(x); } while (0)

static float loud(int x)                         /* the meter follows the picture of the song */
{
    uint32_t n, most; const uint8_t *b = sim_third_wave(X.i.kind, X.i.id, &n, &most); uint32_t at = (uint32_t)(X.i.pos < 0 ? 0 : X.i.pos) / 294;       /* 150 entries a second */
    return !b || at >= n ? 0 : 0.9f * (float)(b[3 * at] + b[3 * at + 1] + b[3 * at + 2]) / (float)most;
}
void sim_deck3_run(int x)
{
    long now = xrr_now_ms(), d = now - X.at;
    X.at = now;
    if (!X.i.kind && !X.i.id) return;
    long l = now - X.load_at;
    X.i.loaded = l >= ALL_MS ? 1000 : (uint32_t)(l * 1000 / ALL_MS);
    if (X.i.state == XD_LOADING && l >= READY_MS) X.i.state = XD_READY;
    if (X.i.state == XD_PLAYING && d > 0) {
        X.pos = sim_hop_move(x, X.pos, X.pos + d * (XD_RATE / 1000.) * (X.hand ? X.wheel : 1 + (X.i.tempo + X.bend) / 100000.));
        if (X.pos < 0) X.pos = 0;
        X.heard += d * (XD_RATE / 1000.);
        if (X.hold && X.pos >= X.hold_at) { if (X.hold_want == XD_AT_END) X.hold = 0; else { X.pos -= X.hold_len; X.hold++; } }
        if (X.hold && X.hold_want == XD_NOW && now >= X.hold_by) X.hold = 0;
        if (X.i.len && X.pos >= X.i.len) { X.pos = X.i.len; X.i.state = XD_ENDED; }
    }
    X.i.pos = (int32_t)X.pos;
    X.i.ahead = X.i.len > (uint32_t)X.i.pos ? X.i.len - (uint32_t)X.i.pos : 0;
    X.i.peak = X.i.state == XD_PLAYING ? loud(x) : 0;
}

/* ---- on, off, the ways out ---- */
static int g_ways;
int xd_start(int decks)                          /* a deck that is there already goes on as it is */
{
    EACH if ((x < decks) != X.on) { memset(&X, 0, sizeof X); X.on = x < decks; X.i.state = X.on ? XD_EMPTY : XD_OFF; X.i.volume = X.i.bass = X.i.mid = X.i.high = 1; sim_hop_song(x); }
    if (!decks) g_ways = 0;
    return XD_OK;
}
static int g_four;
const char *xd_four(int on) { g_four = on; return 0; }        /* nothing in Studio is too much for it */
int xrr_deck4_on(void) { return g_four; }
int xrr_vj_four_playing(void)
{
    return g_four && sim_deck3[0].i.state == XD_PLAYING && sim_deck3[1].i.state == XD_PLAYING
           && rrp_deck_may_play(0) && rrp_deck_may_play(1);
}
int xd_count(void) { return sim_deckdemo_on() ? XD_MAX : sim_deck3[0].on + sim_deck3[1].on; }
int xrr_xd_in_use(void) { EACH if (X.on && X.i.state > XD_EMPTY) return 1; return sim_deckdemo_on(); }
void xd_busy(int who, int on) { (void)who; (void)on; }
int xd_ways(int ways) { g_ways = ways; EACH X.want &= ways; return XD_OK; }
int xd_ways_in(void) { return g_ways; }
int xd_out(int x, int where) { ONE(x); if (where & ~g_ways) return XD_W_OFF; X.want = where; return XD_OK; }
int xd_seat(int d) { EACH if (X.want & (d ? XD_DECK2 : XD_DECK1)) return x + 1; return 0; }

/* ---- its song ---- */
int xd_load_song(int x, const char *path, const struct xd_info *a)
{
    ONE(x);
    if (!path || path[0] != '/' || !a) return XD_W_NO_SONG;
    if (X.i.state == XD_PLAYING && X.want & (XD_DECK1 | XD_DECK2)) return XD_W_BUSY;
    uint32_t gen = X.i.gen + 1; struct xd_info was = X.i;
    X.i = *a; X.i.gen = gen; X.i.state = XD_LOADING; X.i.why = XD_OK;
    X.i.volume = was.volume; X.i.bass = was.bass; X.i.mid = was.mid; X.i.high = was.high; X.i.master_tempo = was.master_tempo; X.i.tempo = 0;
    X.pos = X.i.pos = 0; X.i.loaded = 0; X.bend = 0; X.hand = 0; X.hold = 0; X.heard = 0; X.fader = 0; X.load_at = X.at;
    uint32_t n, most; X.i.len = sim_third_wave(X.i.kind, X.i.id, &n, &most) ? n * 294u : 300u * XD_RATE;
    sim_hop_song(x);
    return XD_OK;
}
int xd_eject(int x) { ONE(x); uint32_t gen = X.i.gen + 1; memset(&X.i, 0, sizeof X.i); X.i.gen = gen; X.i.state = XD_EMPTY; X.i.volume = X.i.bass = X.i.mid = X.i.high = 1; X.pos = 0; X.bend = 0; X.hold = 0; sim_hop_song(x); return XD_OK; }
int xd_play(int x, int on)
{
    ONE(x);
    if (on && X.i.state != XD_READY && X.i.state != XD_ENDED && X.i.state != XD_PLAYING) return XD_W_NO_SONG;
    if (on) X.i.state = XD_PLAYING; else if (X.i.state == XD_PLAYING) X.i.state = XD_READY;
    if (!on) X.hand = X.hold = 0;
    return XD_OK;
}
int xd_seek(int x, int32_t pos) { ONE(x); X.hold = 0; X.heard = 0; X.pos = X.i.pos = pos; if (X.i.state == XD_ENDED) X.i.state = XD_READY; sim_hop_place(x); return XD_OK; }
/* The emergency loop: the last bars that were played. Studio is never too busy, so only the overload drill asks for it */
int xd_hold(int x)
{
    ONE(x);
    if (X.i.state != XD_PLAYING || X.hand) return XD_W_BUSY;
    const double one = sim_hop_beat(x) > 0 ? sim_hop_beat(x) : XD_RATE / 2; int n = 64;
    while (n > 1 && (n * one > X.heard || n * one > X.pos)) n /= 2;
    if (n < 2) return XD_W_NOT_YET;
    if (!X.hold) { X.hold = 1; X.hold_want = XD_STAY; X.hold_at = X.pos; X.hold_len = n * one; X.pos -= X.hold_len; }
    return XD_OK;
}
int xd_hold_on(int x, struct xd_hold_look *o)
{
    if ((unsigned)x > 1) return 0;
    sim_deck3_run(x);
    if (o) *o = X.hold ? (struct xd_hold_look){ sim_hop_beat(x) > 0 ? (int)(X.hold_len / sim_hop_beat(x) + .5) : 0, X.hold, (int)(X.hold_len / 44.1) } : (struct xd_hold_look){ 0, 0, 0 };
    return X.hold != 0;
}
int xd_hold_go(int x, int how) { ONE(x); if (!X.hold) return XD_W_BUSY; if (X.hold_want != XD_NOW) { X.hold_want = how; X.hold_by = xrr_now_ms() + 250; } return XD_OK; }
void xd_hold_less(int x) { (void)x; }
static int percent(int32_t *to, int32_t v) { if (v <= -100000 || v > 100000) return XD_W_RANGE; *to = v; return XD_OK; }
int xd_bend(int x, int32_t v) { ONE(x); return percent(&X.bend, v); }
/* The hand on the record while it plays. At once: the ramps are the player's */
int xd_wheel(int x, int on, float speed, int ms) { (void)ms; ONE(x); if (on && (X.i.state != XD_PLAYING || X.hold)) return XD_W_BUSY; X.hand = on; X.wheel = speed; return XD_OK; }
int xd_wheel_leads(int x) { return (unsigned)x < 2 && X.on && X.hand; }
void xd_wheel_look(int x, uint32_t *missing, int *ahead) { (void)x; *missing = 0; *ahead = 12; }
int xd_tempo(int x, int32_t v) { ONE(x); return percent(&X.i.tempo, v); }
int xd_master_tempo(int x, int on) { ONE(x); X.i.master_tempo = !!on; return XD_OK; }
int xd_volume(int x, float v) { ONE(x); if (!(v >= 0 && v <= 4)) return XD_W_RANGE; X.i.volume = v; return XD_OK; }
int xd_fader(int x, float v) { ONE(x); if (!(v >= 0 && v <= 1)) return XD_W_RANGE; X.fader = v; return XD_OK; }
int sim_deck3_loud(int x) { return X.on && X.want & XD_MIX ? (int)(X.fader * 100 + .5f) : 0; }          /* for glue/deckc.c: percent */
int xd_squeezed(int x) { (void)x; return 1000; }
int xd_eq(int x, float bass, float mid, float high) { ONE(x); X.i.bass = bass; X.i.mid = mid; X.i.high = high; return XD_OK; }
int xd_give(int x, int deck) { (void)x; (void)deck; return XD_W_NOT_YET; }
int xd_get(int x, struct xd_info *o)
{
    if ((unsigned)x > 1) { memset(o, 0, sizeof *o); return -1; }
    sim_deck3_run(x);
    *o = X.i; o->out = (uint8_t)(X.want & (XD_PHONES | XD_DECK1 | XD_DECK2));      /* as the engine says it: its own channel is not in here */
    return 0;
}
int xd_where(int x, int32_t *pos) { if ((unsigned)x > 1) return 0; sim_deck3_run(x); *pos = X.i.pos; return X.i.state == XD_PLAYING; }

/* ---- time, and what a player would measure ---- */
int64_t xd_clock(void) { return (int64_t)xrr_now_ms() * 1000; }
long xd_us(void) { return (long)xd_clock(); }
void xd_worker_prio(void) { }
int xd_mem_left_mb(void) { return MEM_MB; }
void xd_look(struct xd_diag *o)
{
    memset(o, 0, sizeof *o);
    o->blocks = o->calls = 172; o->least = 82; o->gap_us = 1600; o->window_ms = 11000; o->tempo_least[0] = o->tempo_least[1] = UINT32_MAX;
}
void xd_real_deck(int d, struct xd_real *o)      /* their songs are always decoded far enough, so the stick is free */
{
    const sim_deck *s = &sim_decks[d == 1];
    *o = (struct xd_real){ .ahead = 17 * XD_RATE, .tempo = -1, .loaded = s->load_state == 18, .playing = s->playing };
}
static struct { long at; int seconds; } g_power;
void xd_power_tick(long now)
{
    if (!g_power.at || now - g_power.at > 5000) { g_power.at = now; g_power.seconds = 0; return; }
    if (now - g_power.at >= 1000) { g_power.at = now; g_power.seconds++; }
}
void xd_power(struct xd_power *o)
{
    int c = 0; EACH c += X.i.state != XD_PLAYING ? 0 : X.hold ? 5 : COST;
    *o = (struct xd_power){ .seconds = g_power.seconds, .idle = { 300, LEFT - c }, .left = LEFT, .cost = { 0, c / 3, c / 3, 0, c / 3 }, .costs = c };
}
