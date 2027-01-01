/* gro_out.c -- ExtendRR: the groovebox: the sound thread, and two of the three ways into the player's sound. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   headphones   added after HeadphoneChannel::update has added up what has CUE on, as deck 3 does it: MIXING and LEVEL come later
 *                and work on it. That buffer goes nowhere else, so with OUT on HEADPHONES there is no way to the speakers.
 *   the room     at the master, before the MASTER knob (xrr_master.c). It comes in over one bar, from a bar's first beat on, and
 *                goes out of the headphones by as much. Away from the room: in a twentieth of a second.
 *   a fader      on the free deck's channel: gro_chan.c. In the headphones as well until that fader is open or its CUE is on.
 *
 * LOUDNESS. Where both go in, a song at full scale with TRIM in the middle has its peak at 0.25. At volume 100 so has the groove, never
 * more; at 50 half of it. Where song and groove are too much together the groove gives way (liz_fit): the music is never touched.
 *
 * OWN TIME LIMIT. Every block is timed. A mean above gro_limit_us, or a few blocks of three times that, and it is silent for good
 * until it is opened again; the own thread says so. No lock, no memory request, no log in here.
 */
#include "../lizard/lizard_voice.h"
#include "gro_mod.h"

#define TOP      0.25f
#define MEASURED 512                      /* blocks for one mean: 0.74 s */
#define PLACES   4

typedef long (*fn_pe_ch)(void *pe, int ch);
int gro_limit_us = 200;
static struct gro G; static float g_echo[2 * GRO_ECHO]; static struct gro_kit g_kit[GRO_KITS]; static int g_kit_now, g_step;
static float g_now[2 * GRO_BLOCK];        /* this round's block. Audio thread */
static int g_made; static long g_spent;   /* it is there already: the channels come before the master; ns for it. Audio thread */
static float g_room, g_phones;            /* how far each way is open, 0..1. Audio thread */
static int g_in, g_run, g_begin, g_slow, g_opens;
static int32_t g_pitch = 65536; static const struct gro_set *g_set;
static union { struct gro_place p; uint32_t w[sizeof(struct gro_place) / 4]; } g_at[PLACES]; static unsigned g_which;
static struct { int step, bar, live, runs, over, room, song; unsigned count; } g_say = { .step = -1 };
static struct { unsigned n, us, longest, high, last_mean, last_longest, all; } g_t;

/* ---- between the threads: word by word, and the last of four places, so a reader is never overtaken ---- */
void gro_out_place(const struct gro_place *p)
{
    unsigned k = (GRO_GET(g_which) + 1) % PLACES; uint32_t w[sizeof *p / 4];
    memcpy(w, p, sizeof *p);
    for (unsigned i = 0; i < sizeof *p / 4; i++) __atomic_store_n(&g_at[k].w[i], w[i], __ATOMIC_RELAXED);
    GRO_SET(g_which, k);
}
static void place(struct gro_place *p)
{
    uint32_t w[sizeof *p / 4]; unsigned k = GRO_GET(g_which);
    for (unsigned i = 0; i < sizeof *p / 4; i++) w[i] = __atomic_load_n(&g_at[k].w[i], __ATOMIC_RELAXED);
    memcpy(p, w, sizeof *p);
}
void gro_out_set(const struct gro_set *s) { GRO_SET(g_set, s); }
/* May still be heard. It was given up before (gro_out_set with another one), so no new chord begins with it once the sound thread is a
 * block further: this looks at the block's own copy and then at the chords that ring */
int gro_out_set_rings(const struct gro_set *s)
{
    if (GRO_GET(g_set) == s || GRO_GET(G.a.set) == s || GRO_GET(G.set) == s) return 1;
    for (int i = 0; i < GRO_STABS; i++) {
        const int16_t *p = GRO_GET(G.s[i].pcm);
        if (s->mem && p >= s->mem && p < s->mem + s->all && GRO_GET(G.s[i].at) < GRO_GET(G.s[i].n)) return 1;
    }
    return 0;
}
void gro_out_pitch(int32_t x) { GRO_SET(g_pitch, x); }
void gro_out_now(struct gro_now *o)
{
    o->step = GRO_GET(g_say.step); o->bar = GRO_GET(g_say.bar); o->live = GRO_GET(g_say.live); o->runs = GRO_GET(g_say.runs);
    o->over = GRO_GET(g_say.over); o->room = GRO_GET(g_say.room); o->count = GRO_GET(g_say.count);
    o->open = GRO_GET(gro_dj.room) >= GRO_FADER && gro_chan_open();
    int song = GRO_GET(g_say.song); o->most = song & 15; o->may = song >> 4 & 15; o->chord = song >> 8;
}
void gro_out_cost(struct gro_cost *c) { c->blocks = GRO_GET(g_t.all); c->mean_us = GRO_GET(g_t.last_mean); c->longest_us = GRO_GET(g_t.last_longest); c->stopped = GRO_GET(g_slow); }

/* ---- sound thread ---- */
static long since_(long t) { long d = xrr_span_clock() - t; return d < 0 ? d + 1000000000l : d; }
static void clock_out(long us)
{
    g_t.us += (unsigned)us; g_t.n++; __atomic_fetch_add(&g_t.all, 1, __ATOMIC_RELAXED);
    if ((unsigned)us > g_t.longest) g_t.longest = (unsigned)us;
    if (us > 3 * gro_limit_us) g_t.high++;
    if (g_t.n < MEASURED && g_t.high < 6) return;
    if (g_t.high >= 6 || g_t.us / g_t.n > (unsigned)gro_limit_us) GRO_SET(g_slow, 1);
    GRO_SET(g_t.last_mean, g_t.us / g_t.n); if (g_t.longest > g_t.last_longest) GRO_SET(g_t.last_longest, g_t.longest);
    g_t.n = g_t.us = g_t.longest = g_t.high = 0;
}
static void say(void)
{
    if (G.step != g_say.step) GRO_SET(g_say.step, G.step);
    if ((int)G.bars != g_say.bar) GRO_SET(g_say.bar, (int)G.bars);
    if (G.live != g_say.live) GRO_SET(g_say.live, G.live);
    if (G.runs != g_say.runs) GRO_SET(g_say.runs, G.runs);
    if (G.over != g_say.over) GRO_SET(g_say.over, G.over);
    if (G.count != g_say.count) GRO_SET(g_say.count, G.count);
    int song = G.song.most | G.song.parts << 4 | (G.hand ? 0 : G.song.chord) << 8; if (song != g_say.song) GRO_SET(g_say.song, song);
    int r = (int)(g_room * 100 + 0.5f); if (r != g_say.room) GRO_SET(g_say.room, r);
}
/* this round's block: made by whoever comes first, a channel or the master */
static void make(void)
{
    struct gro_place p; struct gro_ask a; int32_t pos = 0; int plays = 0; long since = xrr_span_clock();
    g_made = 1;
    if (__atomic_exchange_n(&g_begin, 0, __ATOMIC_SEQ_CST)) { gro_start(&G, NULL); G.echo = g_echo; g_room = 0; g_say.over = -1; }      /* the echo's memory is clean: the own thread did that */
    place(&p);
    if (p.engine) {                               /* two plain getters of the player's (CODE): the place is the block that comes next */
        void *e = (void *)(uintptr_t)p.engine;
        plays = (CALL(fn_pe_ch, A_PE_ISPLAY)(e, p.deck) & 0xff) != 0;
        pos = (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(e, p.deck) - (int32_t)((int64_t)GRO_BLOCK * p.line.speed >> 16);
    }
    a.parts = GRO_GET(gro_dj.parts); a.energy = GRO_GET(gro_dj.energy); a.rhythm = GRO_GET(gro_dj.rhythm); a.volume = GRO_GET(gro_dj.volume); a.leave = GRO_GET(gro_dj.leave);
    a.hits = __atomic_exchange_n(&gro_dj.hits, 0, __ATOMIC_SEQ_CST); a.stabs = __atomic_exchange_n(&gro_dj.stabs, 0, __ATOMIC_SEQ_CST); a.held = GRO_GET(gro_dj.held);
    a.pitch = GRO_GET(g_pitch); a.even = GRO_GET(gro_dj.synth) >= 0; a.kit = &g_kit[GRO_GET(g_kit_now)]; a.set = GRO_GET(g_set);
    g_step = G.step;
    gro_block(&G, &a, &p.line, pos, plays, g_now);
    g_spent = since_(since);
}
int gro_out_sounds(void) { return GRO_GET(g_run) && !GRO_GET(g_slow); }
/* a channel that comes once more after the last block gets silence: the memory of the sounds may be gone (gro_out_free) */
const float *gro_out_block(void) { if (!g_made && xrr_master_runs(XRR_MASTER_GROOVE)) make(); return g_now; }
static void mix(float *lr, int n)
{
    if (n != GRO_BLOCK) { memset(g_now, 0, sizeof g_now); g_made = 0; return; }
    if (!g_made) make();
    long since = xrr_span_clock(); int last = !gro_out_sounds(), was = g_step;
    g_made = 0;
    /* the room: from a bar's first beat on, over that bar */
    int want = GRO_GET(gro_dj.room) == 1 && !last; float by;
    if (!want) g_opens = 0; else if (G.step >= 0 && G.step % 16 == 0 && was != G.step) g_opens = 1;
    by = last ? -1 : !want ? -GRO_BLOCK / (0.05f * GRO_RATE) : g_opens ? GRO_BLOCK / (4 * G.beat) : 0;
    float from = g_room, to = from + by; to = to < 0 ? 0 : to > 1 ? 1 : to; g_room = to;
    if (from > 0 || to > 0) {
        float g = from * TOP, dg = (to - from) * TOP / GRO_BLOCK;
        for (int i = 0; i < GRO_BLOCK; i++) { g += dg; lr[2 * i] += liz_fit(lr[2 * i], g_now[2 * i] * g); lr[2 * i + 1] += liz_fit(lr[2 * i + 1], g_now[2 * i + 1] * g); }
    }
    say(); clock_out(g_spent + since_(since));
    if (last) xrr_master_run(XRR_MASTER_GROOVE, 0);          /* this one faded out: from the next block on this is not called */
}
static void h_phones(void *self, int frames)
{
    CALL(void (*)(void *, int), A_HPCH_UPDATE)(self, frames);
    float *b = (float *)(uintptr_t)*(volatile uint32_t *)((char *)self + HPCH_BUFFER), g = g_phones, to = !gro_out_sounds() ? 0 : GRO_GET(gro_dj.room) < GRO_FADER ? 1 - g_room : !gro_chan_open() && !gro_chan_cue();
    if (frames != GRO_BLOCK || !b || (g == 0 && to == 0)) return;
    float d = (to - g) / GRO_BLOCK;
    for (int i = 0; i < GRO_BLOCK; i++) { g += d; b[2 * i] += liz_fit(b[2 * i], g_now[2 * i] * g * TOP); b[2 * i + 1] += liz_fit(b[2 * i + 1], g_now[2 * i + 1] * g * TOP); }
    g_phones = to;
    if (to == 0) memset(g_now, 0, sizeof g_now);
}

/* ---- on and off ---- */
static const xrr_patch IN = { HPCH_SLOT_UPDATE, A_HPCH_UPDATE, h_phones, "groovebox: HeadphoneChannel::update" };
int gro_out_in(void)
{
    static const uint32_t C[][2] = { HPCH_CODE };
    if (g_in) return 0;
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (*(const volatile uint32_t *)(uintptr_t)C[i][0] != C[i][1]) { xrr_log("GROOVE_REFUSED 0x%x is not the known code", (unsigned)C[i][0]); return -1; }
    if (xrr_master_install() || xrr_master_set_mix(XRR_MASTER_GROOVE, mix)) return -1;
    if (xrr_patch_all(&IN, 1)) return -1;
    g_in = 1;
    return 0;
}
int gro_out_away(void)
{
    static const xrr_patch OUT = { HPCH_SLOT_UPDATE, 0, (void *)A_HPCH_UPDATE, "groovebox: HeadphoneChannel::update, back" };
    xrr_patch p = OUT; p.expect = (uint32_t)(uintptr_t)h_phones;
    if (gro_chan_away()) return -1;
    if (!g_in) return 0;
    if (xrr_patch_all(&p, 1)) return -1;
    g_in = 0;
    return 0;
}
int gro_out_kits(void)
{
    static int bad; int want = GRO_GET(gro_dj.kit), k = want, done;
    if (bad) return -1;
    if (g_kit[want].made == GRO_SOUNDS) {         /* the chosen one is there: it plays from the next bar on, and the others are made meanwhile */
        if (GRO_GET(g_kit_now) != want) GRO_SET(g_kit_now, want);
        for (k = 0; k < GRO_KITS && g_kit[k].made == GRO_SOUNDS; k++) { }
        if (k == GRO_KITS) return 0;
    }
    if (!g_kit[k].mem && gro_kit_begin(k, &g_kit[k])) { bad = 1; return -1; }
    done = gro_kit_more(&g_kit[k]); if (done < 0) bad = 1;
    return g_kit[GRO_GET(g_kit_now)].made == GRO_SOUNDS && !bad ? 0 : -1;
}
int gro_out_idle(void) { return !GRO_GET(g_run) && !xrr_master_runs(XRR_MASTER_GROOVE); }
void gro_out_free(void)
{
    if (!gro_out_idle()) return;
    memset(&G, 0, sizeof G); G.echo = g_echo; G.on = -1; GRO_SET(g_set, NULL); memset(g_now, 0, sizeof g_now);
    for (int k = 0; k < GRO_KITS; k++) gro_kit_free(&g_kit[k]);
}
void gro_out_run(int on)                          /* own thread */
{
    if (on == GRO_GET(g_run)) return;
    if (!on) { GRO_SET(g_run, 0); return; }       /* the sound thread makes one more block, to nothing */
    if (xrr_master_runs(XRR_MASTER_GROOVE)) return;          /* that one is still to come: with the next look */
    memset(g_echo, 0, sizeof g_echo); g_made = 0;
    memset(&g_t, 0, sizeof g_t); GRO_SET(g_slow, 0); GRO_SET(g_say.over, 0); GRO_SET(g_say.runs, 0); GRO_SET(g_say.step, -1); GRO_SET(g_begin, 1);
    GRO_SET(g_run, 1); xrr_master_run(XRR_MASTER_GROOVE, 1);
}
