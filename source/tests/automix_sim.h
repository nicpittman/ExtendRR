/* automix_sim.h -- ExtendRR: a player of two decks that only exists here, for tests/host_automix_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Songs are made up: beats, phrases, a length. A song starts 2 to 9 ms after it is asked to, its place is told in blocks of
 * 256 samples, its tempo goes in steps of 0.02 %, and whoever asks is late sometimes. The gains move as fade_dsp.h moves them.
 */
#ifndef AUTOMIX_SIM_H
#define AUTOMIX_SIM_H
#include "../src/mods/automix/mix_core.c"
#include "../src/mods/automix/mix_hand.c"
#undef Q
#include "../src/mods/automix/mix_run.c"
#include "../src/mods/automix/fade_dsp.h"

static uint32_t rs = 2463534242u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static double rf(void) { return rnd() / 4294967296.0; }
static int rn(int a, int b) { return a + (int)(rnd() % (unsigned)(b - a + 1)); }

#define SB 1400
struct ssong { struct mx_song s; struct bm_beat b[SB]; struct xrr_phrase p[64]; int np; double bpm; int cue_ms, bad, kind; };
struct line { double now, to, step; int left; };
struct sdeck {
    double held;                                 /* SYNC is on and the other deck is not its MASTER: this BPM stays, through every song that is loaded */
    int shut, side, song, there, loading, plays, armed, sync, level, low, mids, highs; uint32_t rec, next_rec; double load_at, pos, ppm, start_at, stop_at, told; int next;
    int hand, kept, others;                      /* LOAD by hand (src/platform/load_hand.h): its song is on its way; number + 1 of one that waits until the deck has finished; how often Automix asked meanwhile */
    struct line vol, bass, mid, high; fade_ch f; int64_t order_at; double echo_to; float ring[2 * FADE_ECHO_RING];      /* echo_to: an echo sounds until then */
};
static struct sim {
    struct sdeck d[2]; double t; struct ssong *song; int songs, next, last, step_ppm, fail_load, no_start, no_stop, auto_start; uint32_t recs, asked;
    struct mx_run m; struct mx_look l; struct mx_port p;
    int reach;                                   /* of both sliders, ppm: 60000, WIDE 1000000 */
    int style, quiet_log, loads, plays_by_us[2], stops_by_us[2], homes, sliders, hand_ppm[2]; double slope, silent, loud_max, loud_min, bass_max; int clicks, orders, tempos;
    int echoes, no_echo, clash, brief, blind; double both_mid, both_low;    /* echo_dsp.h: ones that began; there is none; blind: the beat of the old song cannot be read, ms; most of both at once */
    int master, start_late, loosed, refused;            /* the deck that is MASTER, -1 none; a start may take so many ms more; how often SYNC was taken off a deck */
    void (*each)(void); int every;               /* every: the sound itself is measured, nothing is passed over */
} S;

static int grid_read(void *c, uint32_t i, struct bm_beat *o) { struct ssong *s = c; if (i >= s->s.beats) return -1; *o = s->b[i]; return 0; }
/* kind: 0 phrases, 1 a grid only, 2 no grid, 3 played by hand (the beats wander) */
static void make_song(struct ssong *s, double bpm, int bars, int kind)
{
    double t = rn(0, 1800); int n = bars * 4, up = rn(0, 3);
    memset(s, 0, sizeof *s);
    s->bpm = bpm; s->kind = kind; if (n > SB) n = SB;
    for (int i = 0; i < n; i++) {
        double b = kind == 3 ? bpm * (1 + .004 * sin(i * .05)) : bpm;
        s->b[i] = (struct bm_beat){ (uint16_t)((i + 4 - up) % 4 + 1), (uint16_t)lrint(b * 100), (uint32_t)lrint(t) };
        t += 60000 / b;
    }
    s->s.g = (struct bm_grid){ .read = grid_read, .ctx = s, .n = (uint32_t)n };
    s->s.beats = kind == 2 ? 0 : (uint32_t)n; s->s.bpm_x100 = kind == 2 ? 0 : (uint32_t)lrint(bpm * 100);
    s->s.len_ms = (int32_t)t + rn(200, 3000);
    s->cue_ms = rn(0, 2) ? 0 : (int)s->b[up].ms;                     /* AUTO CUE: at the first sound */
    if (!kind || kind == 3) {
        int at = up; s->np = 0;
        while (at < n && s->np < 60) {
            int len = (rn(0, 3) ? 32 : rn(0, 1) ? 64 : 16);
            int left = n - at;
            s->p[s->np++] = (struct xrr_phrase){ (uint16_t)at, (uint16_t)(!s->np ? PHR_INTRO : left <= 128 ? PHR_OUTRO : rn(PHR_UP, PHR_CHORUS)) };
            at += len;
        }
    }
    mx_lines(&s->s, s->p, s->np);
}
static struct ssong *on(int d) { return &S.song[S.d[d].song]; }

/* ---- what automix does ---- */
static int sp_load(void *c, int f, int which)
{
    struct sdeck *k = &S.d[f]; (void)c;
    if (k->hand) { k->others++; return 0; }
    if (which == MXL_AGAIN) S.next = S.last; else if (which == MXL_NEXT || which == MXL_OTHER) { if (S.next >= S.songs) return -1; }
    S.loads++; S.asked = ++S.recs;
    k->loading = 1; k->there = 0; if (which == MXL_HERE) k->next = k->song; else k->next = S.last = S.next++; k->next_rec = S.asked; k->load_at = S.t + rn(300, 4000);
    return 1;
}
static void hand_starts(struct sdeck *k, int song) { k->hand = 1; k->kept = 0; k->loading = 1; k->there = k->plays = 0; k->next = song; k->next_rec = ++S.recs; k->load_at = S.t + rn(300, 4000); }
static void hand_loads(int d, int song) { struct sdeck *k = &S.d[d]; k->hand = 1; if (k->loading) k->kept = song + 1; else hand_starts(k, song); }          /* somebody presses LOAD */
static uint32_t sp_asked(void *c) { (void)c; return S.asked; }
static int sp_play(void *c, int d, int play)
{
    (void)c;
    if (play) { S.plays_by_us[d]++; if (S.no_start) { S.no_start--; return 0; } if (!S.d[d].armed) { S.d[d].start_at = S.t + 2 + 7 * rf() + S.start_late; S.d[d].armed = 1; } }
    else { S.stops_by_us[d]++; if (S.no_stop) { S.no_stop--; return 0; } if (S.d[d].armed) { S.d[d].stop_at = S.t + 2 + 4 * rf(); if (S.d[d].start_at > S.d[d].stop_at - 1) S.d[d].stop_at = S.d[d].start_at + 1; S.d[d].armed = 0; } }
    return 0;
}
static void aim(struct line *l, double to, int ms) { if (l->to == to && (l->left || l->now == to)) return; if (ms < 20) ms = 20; l->to = to; l->left = ms; l->step = (to - l->now) / ms; }
static void sp_fade(void *c, int d, float v, float b, int ms) { (void)c; S.orders++; S.d[d].order_at = (int64_t)S.t; aim(&S.d[d].vol, v, ms); aim(&S.d[d].bass, b, ms); fade_order(&S.d[d].f, v, b, ms); }
static int sp_heard(void *c, int d, float *v, float *b) { struct sdeck *k = &S.d[d]; (void)c; if (v) *v = (float)k->vol.now; if (b) *b = (float)k->bass.now; return k->vol.now == 1 && k->bass.now == 1; }
static void sp_tempo(void *c, int d, int32_t ppm) { (void)c; if (S.d[d].sync || ppm > S.reach || ppm < -S.reach) { S.refused++; return; } S.tempos++; S.d[d].ppm = lrint((double)ppm / S.step_ppm) * S.step_ppm; }
static int  sp_home(void *c, int d) { (void)c; if (S.step_ppm >= 5000) return 0; S.homes++; S.d[d].ppm = 0; return 1; }
static void sp_tone(void *c, int d, float mid, float high, int ms) { (void)c; aim(&S.d[d].mid, mid, ms); aim(&S.d[d].high, high, ms); fade_tone(&S.d[d].f, mid, high, ms); }
static void sp_echo(void *c, int d, int what, int us, float level)
{
    (void)c; if (!S.d[d].f.order) fade_order(&S.d[d].f, 1, 1, 20);
    S.d[d].f.echo.ring = S.d[d].ring; fade_echo(&S.d[d].f.echo, what, (int)(us * .0441), level);
    if (what == ECHO_GO) { S.echoes++; S.d[d].echo_to = S.t + FADE_ECHO_TIMES * us / 1000.; aim(&S.d[d].vol, 0, 20); }
}
static void sp_slider(void *c, int d) { (void)c; S.sliders++; S.d[d].ppm = S.hand_ppm[d]; }
static void hold_tempo(int d) { struct sdeck *k = &S.d[d]; if (k->sync && k->held > 0 && k->there && on(d)->s.beats) k->ppm = (k->held / on(d)->bpm - 1) * 1e6; }
static int follows(int d) { return S.d[d].sync && S.master == !d && S.d[!d].plays && on(d)->s.beats && on(!d)->s.beats; }
#ifndef SIM_BASE
static int sp_loose(void *c, int d) { (void)c; S.loosed++; S.d[d].sync = 0; return 0; }          /* the tempo stays as it is until somebody sets it */
#endif
static void sp_say(void *c, const char *w, int a, int b) { (void)c; if (!S.quiet_log) printf("    %8.2f s  %s %d %d\n", S.t / 1000, w, a, b); }

/* ---- time ---- */
static int64_t true_beat(int d)                  /* where it really is, q16 */
{
    int64_t b = 0; uint32_t bar; struct bm_grid g = on(d)->s.g; double p = S.d[d].pos; int32_t s = (int32_t)(p * 44.1);
    return bm_grid_at(&g, s, &b, &bar) ? -1 : b;
}
static double level(int d) { return S.d[d].plays && !S.d[d].shut ? S.d[d].vol.now * S.d[d].level / 256 : 0; }
static void line_ms(struct line *l) { if (l->left && !--l->left) l->now = l->to; else if (l->left) l->now += l->step; }
static void ms(void)                             /* one more */
{
    double was[2] = { level(0), level(1) }, sum = 0, low = 0;
    S.t += 1;
    for (int d = 0; d < 2; d++) {
        struct sdeck *k = &S.d[d]; int began = 0, ended = 0;
        if (k->loading && S.t >= k->load_at) {
            k->loading = 0; if (!k->kept) k->hand = 0;
            if (S.fail_load > 0 || S.song[k->next].bad) { if (S.fail_load) S.fail_load--; k->there = 0; }
            else { k->song = k->next; k->rec = k->next_rec; k->there = 1; k->pos = S.song[k->song].cue_ms; k->ppm = S.hand_ppm[d]; if (k->armed) k->start_at = S.t; else if (S.auto_start) { k->armed = 1; k->start_at = S.t + rn(1, 120); } k->plays = 0; hold_tempo(d); }
        }
        if (k->kept && !k->loading && S.t >= k->load_at + 15) hand_starts(k, k->kept - 1);
        if (k->start_at > 0 && S.t >= k->start_at) { k->start_at = 0; if (k->there && k->pos < on(d)->s.len_ms) { k->plays = 1; began = 1; } }
        if (k->stop_at && S.t >= k->stop_at) { k->stop_at = 0; ended = k->plays; k->plays = 0; }
        if (k->sync && !follows(d)) hold_tempo(d);
        if (k->plays && follows(d)) {         /* the player's own SYNC: as fast as the other deck, beat on beat */
            double e = (double)((true_beat(d) - true_beat(!d)) & 0xffff) / 65536; if (e > .5) e -= 1;
            k->held = on(!d)->bpm * (1 + S.d[!d].ppm * 1e-6); k->ppm = (k->held / on(d)->bpm * (1 - e * .2) - 1) * 1e6;
        }
        if (k->plays) { k->pos += 1 + k->ppm * 1e-6; if (k->pos >= on(d)->s.len_ms) k->plays = 0; }
        line_ms(&k->vol); line_ms(&k->bass); line_ms(&k->mid); line_ms(&k->high);
        double v = level(d), by = fabs(v - was[d]);
        if ((began && v > 0 && S.m.plan.kind != MX_END) || (ended && was[d] > 0)) S.clicks++;
        else if (!began && !ended && k->plays && by > S.slope) S.slope = by;
        sum += v * v; low += v * v * k->bass.now * k->bass.now;
        if ((int64_t)S.t - k->order_at > 2000 && (k->vol.to < 1 || k->bass.to < 1)) S.clicks += 1000;        /* the lease ran out */
    }
    double low2 = fmin(level(0) * S.d[0].bass.now, level(1) * S.d[1].bass.now), mid2 = fmin(level(0) * S.d[0].mid.now, level(1) * S.d[1].mid.now);
    if (low2 > S.both_low) S.both_low = low2;
    if (mid2 > S.both_mid) S.both_mid = mid2;
    if (sum > S.loud_max) S.loud_max = sum;
    if (sum < S.loud_min) S.loud_min = sum;
    if (low > S.bass_max) S.bass_max = low;
    if (sum < .05) S.silent += 1;
    if (S.each) S.each();
}
/* nothing changes for so long but the places in the songs: pass over it at once */
static int calm(int n)
{
    if (S.m.st == MXS_START || S.m.st == MXS_MIX || S.m.st == MXS_OUT) return 0;
    for (int d = 0; d < 2; d++) {
        const struct sdeck *k = &S.d[d]; double end = S.t + n;
        if (k->kept || k->vol.left || k->bass.left || k->mid.left || k->high.left || k->echo_to > S.t || k->sync || (k->loading && k->load_at <= end) || (k->start_at > 0 && k->start_at <= end) || (k->stop_at && k->stop_at <= end)) return 0;
        if ((k->vol.to < 1 || k->bass.to < 1) && end - k->order_at > 1900) return 0;
        if (k->plays && k->pos + 1.2 * n >= on(d)->s.len_ms) return 0;
    }
    return 1;
}
static void pass(int n)
{
    if (n < 2 || S.every || !calm(n)) { ms(); return; }
    for (int d = 0; d < 2; d++) if (S.d[d].plays) S.d[d].pos += n * (1 + S.d[d].ppm * 1e-6);
    S.t += n - 1; for (int d = 0; d < 2; d++) if (S.d[d].plays) S.d[d].pos -= 1 + S.d[d].ppm * 1e-6;
    ms();                                        /* the last one as always: the levels are looked at */
}
static void see(void)
{
    struct mx_look *l = &S.l;
    l->now = (int64_t)(S.t * 1000); l->style = (uint8_t)S.style; l->clash = (uint8_t)S.clash; l->brief = (uint8_t)S.brief; l->echo = !S.no_echo;
    for (int d = 0; d < 2; d++) {
        struct sdeck *k = &S.d[d]; struct mx_deck *o = &l->d[d]; struct ssong *s = on(d); uint32_t bar;
        double told = floor((k->pos * 44.1 + 256. * d / 3) / 256) * 256 - 256. * d / 3;
        *o = (struct mx_deck){ .there = (uint8_t)k->there, .loading = (uint8_t)k->loading, .plays = (uint8_t)k->plays, .armed = (uint8_t)k->armed, 
#ifndef SIM_BASE
            .led = (uint8_t)(k->sync && S.master == !d), .hand = (uint8_t)(k->hand != 0),
#endif
            .sync = (uint8_t)k->sync, .rec = k->rec, .level = k->level, .low = k->low, .mid = k->mids, .high = k->highs, .step = S.step_ppm >= 5000 ? S.step_ppm : 0, .shut = (uint8_t)k->shut, .side = (uint8_t)k->side, .reach = S.reach };
        l->song[d] = NULL;
        if (!k->there) continue;
        l->song[d] = &s->s;
        o->pos_ms = (int32_t)k->pos; o->left_ms = s->s.len_ms - o->pos_ms;
        o->known = s->s.beats && !(S.blind > S.t && d == S.m.cur) && !bm_grid_at(&s->s.g, (int32_t)told, &o->beat, &bar);
        if (o->known) { uint32_t i = o->beat < 0 ? 0 : (uint32_t)(o->beat >> 16); if (i >= s->s.beats) i = s->s.beats - 1; o->own_x100 = s->b[i].bpm_x100; o->bpm_x100 = (uint32_t)lrint(s->b[i].bpm_x100 * (1 + k->ppm * 1e-6)); }
    }
}
static void run_ms(double n)                     /* the module's thread for so long */
{
    static double wake; double to = S.t + n;
    static int slow;
    if (wake > S.t + 100) wake = S.t;
    while (S.t < to) {
        if (S.t >= wake) {
            see(); S.l.slow = ++slow % 5 == 0;
            int us = mx_step(&S.m, &S.l, &S.p);
            S.l.touch = S.l.push = S.l.hold = S.l.soon = S.l.later = 0;
            if (S.m.st == MXS_OFF) S.l.want = 0;                     /* the module puts the setting off, too */
            wake = S.t + us / 1000. + (rn(0, 200) ? rf() * 1.5 : 25);
        }
        pass((int)((wake < to ? wake : to) - S.t));
    }
}
static void sim_new(struct ssong *s, int n, int style)
{
    memset(&S, 0, sizeof S);
    S.song = s; S.songs = n; S.style = style; S.step_ppm = 200; S.quiet_log = 1; S.recs = 100; S.reach = 60000;
    S.p = (struct mx_port){ sp_load, sp_asked, sp_play, sp_fade, sp_heard, sp_tempo, sp_home, sp_slider, sp_say, sp_tone, sp_echo,
#ifndef SIM_BASE
        sp_loose,
#endif
        0 };
    for (int d = 0; d < 2; d++) { struct sdeck *k = &S.d[d]; k->vol = k->bass = k->mid = k->high = (struct line){ 1, 1, 0, 0 }; k->level = 256; k->low = k->mids = k->highs = 128; }
    S.d[0].there = 1; S.d[0].rec = 1; S.d[0].plays = S.d[0].armed = 1; S.next = 1; S.loud_min = 9;
    S.l.want = 1;
}
#endif
