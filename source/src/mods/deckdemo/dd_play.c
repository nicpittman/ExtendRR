/* dd_play.c -- ExtendRR, the deck demo: songs on decks 3 and 4, in time with the deck that plays, on the real engine. See dd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * NOTHING OF IT IS HEARD. The engine has no way out unless somebody calls xd_ways() or xd_out(); nobody does here. And its
 * volume is 0 all the time, so that even with a way out there would be nothing. dd_play_loud() looks whether that still holds.
 *
 * The songs are the ones of the stick nearest in tempo to what plays. Where there is no library: those of decks 1 and 2.
 * Master Tempo is on, as it would be in a set: that is the dearest part. Everything here and in the engine runs on the
 * second processor; the player draws its screen on the first.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../decks/xd_look.h"
#include "../deckc/dc_song.h"
#include "../deckc/dc_sync.h"
#include "../telemetry/tele_read.h"
#include "dd_int.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define STEP_MS   10
#define SONGS     12
#define REACH     100                    /* thousandths: +-10 %, Master Tempo sounds well that far */
#define AGAIN_MS  2000                   /* a song that could not be loaded: the next one after */
#define BEATS_MS  6000                   /* so long it waits for the beats of a song that is ready */
#define LOST_MS   4000                   /* so long out of time: it comes in anew */
enum { P_NONE, P_COMES, P_RUNS };

static struct { struct dt_pick song[SONGS]; int n, turn; uint32_t bpm; } S;          /* bpm: what they were chosen for */
static struct one {
    int phase, off, out_ms, time, beats_left; long since, retry; struct dt_pick song; int named;
    struct xd_info i; struct dc_sync s; struct dc_look l; struct bm_grid g;
} E[2];                                  /* the thread's; g_m for what the picture reads: phase, time, beats_left, song, i */
static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_run, g_threads, g_want = 4, g_mixer;
static struct { struct dc_room r[2]; int ref; long at; } R;

static int wait_stick(void) { struct xd_real r; for (int d = 0; d < 2; d++) { xd_real_deck(d, &r); if (r.needs) return 1; } return 0; }
static void room(int64_t us, long now, struct dc_look *l)               /* the deck to be in time with: it plays and has beats; the louder one */
{
    if (now - R.at >= 50 || !R.at) {
        R.at = now; R.ref = -1;
        for (int d = 0; d < 2; d++) { dc_room_get(d, &R.r[d]); if (R.r[d].plays && R.r[d].bpm && (R.ref < 0 || R.r[d].level > R.r[R.ref].level)) R.ref = d; }
    }
    memset(l, 0, sizeof *l); l->us = us;
    if (R.ref < 0) return;
    l->room_bpm = R.r[R.ref].bpm;
    l->room = !dc_room_beat(R.ref, R.r[R.ref].mt ? R.r[R.ref].tempo : 0, &l->room_q16, &l->room_bar);
}
static void orders(int x, const struct dc_do *o)         /* all but the volume: that stays at nothing */
{
    if (o->tempo_set) xd_tempo(x, o->tempo);
    if (o->bend_set) xd_bend(x, o->bend);
    if (o->seek_set) xd_seek(x, o->seek);
    if (o->play_set) xd_play(x, 1);
}
static void phase(struct one *e, int p, long now) { pthread_mutex_lock(&g_m); e->phase = p; e->since = now; e->time = DC_T_NONE; e->beats_left = 0; pthread_mutex_unlock(&g_m); }
static int fits(uint32_t own, uint32_t bpm)              /* can its tempo be brought to that one, or to half or double of it? */
{
    for (int k = 1; k <= 4 && own; k *= 2) { int64_t want = (int64_t)bpm * k * 500 / own; if (want >= 1000 - REACH && want <= 1000 + REACH) return 1; }
    return 0;
}
static void next_song(int x, long now)
{
    struct one *e = &E[x]; struct xd_info a; int rc = XD_W_NO_SONG;
    if (now < e->retry) return;
    e->retry = now + AGAIN_MS;
    uint32_t bpm = R.ref >= 0 ? R.r[R.ref].bpm : S.bpm;
    if (!S.n || (bpm > S.bpm ? bpm - S.bpm : S.bpm - bpm) > 300) { S.n = dt_songs(S.song, SONGS, bpm); S.bpm = bpm; }          /* 3 BPM further: others may be nearer */
    memset(&a, 0, sizeof a);
    if (S.n) {
        struct dt_pick p = *dt_song_turn(S.song, S.n, S.turn++);
        for (int i = 1; i < S.n && bpm && !fits(p.bpm_x100, bpm); i++) p = *dt_song_turn(S.song, S.n, S.turn++);
        a.kind = p.kind; a.id = p.id; a.bpm_x100 = p.bpm_x100; memcpy(a.title, p.title, sizeof a.title); memcpy(a.artist, p.artist, sizeof a.artist);
        pthread_mutex_lock(&g_m); e->song = p; e->named = 1; pthread_mutex_unlock(&g_m);
        if (!(rc = xd_load_song(x, p.path, &a))) dd_song_read(x, &p, wait_stick);
    } else {                                                             /* no library: what is on decks 1 and 2 */
        char path[512]; int d = x;
        if (rrp_deck_path(d, path, sizeof path) && rrp_deck_path(d = !x, path, sizeof path)) return;
        pthread_mutex_lock(&g_m); memset(&e->song, 0, sizeof e->song); e->named = 0; pthread_mutex_unlock(&g_m);
        rc = xd_load_song(x, path, NULL); dd_song_drop(x);
    }
    if (rc) { xrr_log("DECKDEMO deck %d: song not taken (%d)", x + 3, rc); return; }
    xd_volume(x, 0); xd_tempo(x, 0); xd_bend(x, 0); xd_master_tempo(x, 1);
    xrr_log("DECKDEMO deck %d: song %u of USB%d comes", x + 3, (unsigned)a.id, a.kind ? a.kind - 1 : 0);
    phase(e, P_COMES, now);
}
static int32_t entry(int x, int32_t from)                /* the first bar at or after that frame */
{
    int32_t f = from;
    pthread_mutex_lock(&dd_about_m);
    const struct dd_about *a = &dd_about[x];
    for (uint32_t i = 0; i < a->nbeats; i++) { int64_t at = (int64_t)a->beats[i].ms * 441 / 10; if (at >= from && a->beats[i].bar == 1) { f = (int32_t)at; break; } }
    pthread_mutex_unlock(&dd_about_m);
    return f;
}
static void come_in(int x, int32_t from, long now)
{
    struct one *e = &E[x]; struct dc_do o; uint32_t n = dd_song_grid(x, &e->g);
    int timed = dc_sync_start(&e->s, &e->l, n ? &e->g : NULL, e->i.bpm_x100, entry(x, from), e->i.tempo, &o);
    orders(x, &o); e->off = 0;
    if (e->phase != P_RUNS) { xrr_log("DECKDEMO deck %d plays, %s, tempo %+d of 100000", x + 3, timed ? "on the bar" : "by itself", o.tempo_set ? (int)o.tempo : (int)e->i.tempo); phase(e, P_RUNS, now); }
}
static void step(int x, const struct dc_look *room_now, long now)
{
    struct one *e = &E[x]; struct dc_do o; struct xd_info i;
    if (xd_get(x, &i)) return;
    pthread_mutex_lock(&g_m); e->i = i; pthread_mutex_unlock(&g_m);
    if (x >= g_want - 2) {
        if (i.state != XD_EMPTY) { xd_play(x, 0); xd_eject(x); }
        if (e->phase != P_NONE) { dd_song_drop(x); phase(e, P_NONE, now); e->retry = 0; }
        return;
    }
    e->l = *room_now; e->l.moves = xd_where(x, &e->l.pos);
    if (e->l.moves && i.master_tempo && i.tempo) e->l.pos -= (int32_t)((int64_t)TSM_MT_LATE * i.tempo / 100000);
    if (e->phase == P_NONE) { next_song(x, now); return; }
    if (i.state == XD_FAILED || i.state == XD_ENDED || i.state == XD_EMPTY) {
        if (i.state == XD_FAILED) xrr_log("DECKDEMO deck %d: that song cannot be used (%d), the next one", x + 3, i.why);
        dd_song_drop(x); phase(e, P_NONE, now); return;
    }
    if (e->phase == P_COMES) {
        if (i.state == XD_READY && (!dd_song_reading(x) || now - e->since > BEATS_MS + 30000)) come_in(x, 0, now);
        return;
    }
    dc_sync_step(&e->s, &e->l, &e->g, &o); orders(x, &o);
    int t = dc_sync_time(&e->s, &e->l, &e->g), left = dc_sync_beats(&e->s, &e->l), wrong = e->l.room && e->s.st != DC_S_COMING && t != DC_T_IN;
    pthread_mutex_lock(&g_m); e->time = t; e->beats_left = left; pthread_mutex_unlock(&g_m);
    e->off = wrong ? e->off + STEP_MS : 0;
    if (e->off > LOST_MS) come_in(x, i.pos + 3 * XD_RATE < (int32_t)i.len ? i.pos + 2 * XD_RATE : i.pos, now);          /* another song on deck 1, a jump, a pause: it comes in again */
}
static void *player(void *arg)
{
    struct dc_look l;
    (void)arg;
    xrr_thread_tag("deckdemo", "xrr-deckdemo"); xrr_thread_set_affinity(1ul << XD_CORE);
    while (g_run) {
        usleep(STEP_MS * 1000);
        long now = xrr_now_ms();
        room(xd_clock(), now, &l);
        for (int x = 0; x < 2; x++) step(x, &l, now);
        xd_power_tick(now);
    }
    __atomic_store_n(&g_threads, 0, __ATOMIC_RELEASE);
    return NULL;
}
int dd_play_cross(void) { struct tele_mix m; return g_mixer && !tele_mix(&m) ? m.cross : -1; }
int dd_play_loud(void) { return xd_ways_in() != 0; }
void dd_play_want(int decks) { g_want = decks == 3 ? 3 : 4; }
int dd_play_start(void)
{
    if (!dc_room_known()) return XD_W_OFF;
    g_mixer = tele_known();                                              /* once: it writes a line to the log if not */
    if (xd_ways_in()) return XD_W_BUSY;                                  /* somebody else has a way out: not with us */
    int rc = xd_start(2);
    if (rc) return rc;
    pthread_mutex_lock(&g_m); memset(E, 0, sizeof E); pthread_mutex_unlock(&g_m);
    memset(&S, 0, sizeof S); memset(&R, 0, sizeof R); R.ref = -1;
    for (int x = 0; x < 2; x++) xd_volume(x, 0);
    pthread_t t; pthread_attr_t a;
    g_run = 1; __atomic_store_n(&g_threads, 1, __ATOMIC_RELEASE);
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    rc = pthread_create(&t, &a, player, NULL);
    pthread_attr_destroy(&a);
    if (rc) { g_run = g_threads = 0; xd_start(0); return XD_W_MEMORY; }
    return 0;
}
int dd_play_stop(void)
{
    g_run = 0;
    if (__atomic_load_n(&g_threads, __ATOMIC_ACQUIRE)) return 1;
    for (int x = 0; x < 2; x++) { xd_play(x, 0); xd_eject(x); dd_song_drop(x); }
    return xd_start(0) == XD_W_BUSY;
}

/* ---- for the picture ---- */
void dd_play_free(int pct[2])
{
    struct xd_power p; xd_power(&p);
    pct[0] = p.seconds ? p.idle[0] / 10 : -1; pct[1] = p.seconds ? p.left / 10 : -1;
}
void dd_play_scene(struct dk_scene *q)
{
    static const uint8_t T[] = { [DC_T_NONE] = DK_T_NONE, [DC_T_IN] = DK_T_IN, [DC_T_BEAT] = DK_T_BEAT, [DC_T_AHEAD] = DK_T_AHEAD, [DC_T_BEHIND] = DK_T_BEHIND, [DC_T_TEMPO] = DK_T_TEMPO };
    static char title[2][96], artist[2][64];
    pthread_mutex_lock(&g_m);
    for (int x = 0; x < 2; x++) {
        const struct one *e = &E[x]; const struct dd_about *a = &dd_about[x]; struct cdjv_deck *k = &q->song[2 + x];
        memset(k, 0, sizeof *k);
        q->there[x] = x < g_want - 2;                                    /* its place stays while the next song comes */
        q->load[x] = (uint8_t)(e->i.loaded / 10 > 100 ? 100 : e->i.loaded / 10);
        q->time[x] = e->beats_left > 0 ? DK_T_SOON : e->time >= 0 && e->time < (int)sizeof T ? T[e->time] : DK_T_NONE; q->soon[x] = (uint8_t)e->beats_left;
        if (!q->there[x] || e->phase == P_NONE) continue;
        k->loaded = 1; k->load_gen = a->gen * 2 + (unsigned)x + 1; k->have = CDJV_PLAY;
        if (e->i.state == XD_LOADING) q->load[x] = q->load[x] > 99 ? 99 : q->load[x];
        k->playing = e->i.state == XD_PLAYING && e->phase == P_RUNS;
        if (e->named) {
            memcpy(title[x], e->song.title, sizeof title[x]); memcpy(artist[x], e->song.artist, sizeof artist[x]);
            k->title = title[x]; k->artist = artist[x]; k->have |= CDJV_TITLE | CDJV_ARTIST;
            if (e->song.key[0]) { memcpy(k->key, e->song.key, sizeof k->key); k->have |= CDJV_KEY; }          /* as the stick has it; dd_show.c puts it into the chosen notation */
        }
        if (e->i.len) {
            int32_t pos = e->i.pos < 0 ? 0 : e->i.pos > (int32_t)e->i.len ? (int32_t)e->i.len : e->i.pos;
            k->pos_smp = (uint32_t)pos; k->elapsed_ms = (uint32_t)((uint64_t)(uint32_t)pos * 10 / 441); k->total_ms = (uint32_t)((uint64_t)e->i.len * 10 / 441);
            k->have |= CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL;
        }
        if (e->i.bpm_x100) { k->bpm_own_x100 = e->i.bpm_x100; k->bpm_x100 = (uint32_t)((int64_t)e->i.bpm_x100 * (100000 + e->i.tempo) / 100000); k->have |= CDJV_BPM | CDJV_BPM_OWN; }
        k->pitch_x100 = e->i.tempo / 10; k->have |= CDJV_PITCH;
        if (a->marks && a->nbeats) { k->beats = a->marks; k->nbeats = a->nbeats; k->have |= CDJV_GRID; }
        if (a->bands && a->nbands) { k->bands = a->bands; k->band_count = a->nbands; k->band_norm = a->norm; k->have |= CDJV_WAVE; } else if (a->soon) k->have |= CDJV_WAVE_SOON;
    }
    pthread_mutex_unlock(&g_m);
}
