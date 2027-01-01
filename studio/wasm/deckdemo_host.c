/* deckdemo_host.c -- ExtendRR Studio: decks 3 and 4 for the deck demo (source/src/mods/deckdemo). On a player they are the engine for
 * more decks and a thread that keeps them in time (dd_play.c, dd_song.c); here they are positions only, tied to the deck that
 * plays. Its screens and keys are ExtendRR' own. Studio makes no sound, so nothing here shows what a player can do.
 *
 * JavaScript puts a song on deck 3 + x when deckdemo_song(x, turn) asks for one: write UTF-8 to studio_dd_text(), then
 * studio_dd_set(x, what) (0 title, 1 artist, 2 key); studio_dd_bands(x, count, norm) gives room for its waveform; studio_dd_grid(...) its beats.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "deck3_host.h"
#include "../../source/src/mods/deckdemo/dd_int.h"
#include "../../source/src/mods/decks/decks.h"
#include "../../source/src/mods/telemetry/tele_read.h"

enum { MAX_BANDS = 150 * 1200, MAX_BEATS = 4000, LOAD_MS = 1500 };
IMPORT(deckdemo_song) int js_deckdemo_song(int x, int turn);             /* 1 = there is a song on it now */
static struct one {
    char title[96], artist[64], key[8]; uint32_t bpm, length_ms, beats, nbands, norm; double first_ms, beat_ms;
    uint8_t *bands; struct cdjv_beat *marks;
    double ms, from; int32_t pitch; int there, tied; long at, load_at; unsigned gen, id;     /* from: its beat minus the room's */
} g_one[2];
static int g_on, g_want = 4, g_turn;
static char g_text[128];
pthread_mutex_t dd_about_m = PTHREAD_MUTEX_INITIALIZER;
struct dd_about dd_about[2];

EXPORT(studio_dd_text) char *studio_dd_text(void) { return g_text; }
EXPORT(studio_dd_set) void studio_dd_set(int x, int what)
{
    struct one *e = &g_one[x & 1];
    if (what == 0) snprintf(e->title, sizeof e->title, "%s", g_text);
    else if (what == 1) snprintf(e->artist, sizeof e->artist, "%s", g_text);
    else if (what == 2) snprintf(e->key, sizeof e->key, "%.7s", g_text);
    else e->id = (uint32_t)what;
}
EXPORT(studio_dd_bands) uint8_t *studio_dd_bands(int x, uint32_t count, uint32_t norm)
{
    struct one *e = &g_one[x & 1];
    if (!e->bands) e->bands = malloc((size_t)MAX_BANDS * 3);
    e->nbands = e->bands && count <= MAX_BANDS ? count : 0; e->norm = norm;
    return e->nbands ? e->bands : NULL;
}
EXPORT(studio_dd_grid) void studio_dd_grid(int x, uint32_t bpm_x100, double length_ms, uint32_t beats, double first_ms, double beat_ms)
{
    struct one *e = &g_one[x & 1];
    e->bpm = bpm_x100; e->length_ms = (uint32_t)length_ms; e->first_ms = first_ms; e->beat_ms = beat_ms;
    if (!e->marks) e->marks = malloc(sizeof *e->marks * MAX_BEATS);
    e->beats = !e->marks ? 0 : beats < MAX_BEATS ? beats : MAX_BEATS;
    for (uint32_t n = 0; n < e->beats; n++) { memset(&e->marks[n], 0, sizeof *e->marks); e->marks[n].ms = (uint32_t)(first_ms + beat_ms * n + 0.5); e->marks[n].in_bar = (uint8_t)(n % 4 + 1); }
}

int dd_play_loud(void) { return 0; }
int dd_play_cross(void) { struct tele_mix m; return tele_mix(&m) ? -1 : m.cross; }          /* player_fx.c has the mixer where a player has it */
void dd_play_want(int decks) { g_want = decks == 3 ? 3 : 4; }
int dd_play_start(void) { g_on = 1; g_turn = 0; for (int x = 0; x < 2; x++) g_one[x].there = 0; return 0; }
int dd_play_stop(void) { g_on = 0; for (int x = 0; x < 2; x++) g_one[x].there = 0; return 0; }
void dd_play_free(int pct[2]) { pct[0] = pct[1] = -1; }                  /* nothing to measure here */
int sim_deckdemo_on(void);
int sim_deckdemo_on(void) { return g_on; }           /* deck3_host.c: how many extra decks there are */

/* the beat a deck is on, counted from its first; the bars of both begin on a multiple of 4 */
static int beat_of(const struct cdjv_deck *k, double *beat)
{
    uint32_t i = 0;
    if (!k->playing || !(k->have & CDJV_GRID) || k->nbeats < 2 || !k->bpm_x100) return -1;
    while (i + 2 < k->nbeats && k->beats[i + 1].ms <= k->elapsed_ms) i++;
    double len = (double)k->beats[i + 1].ms - k->beats[i].ms;
    if (len <= 0) return -1;
    *beat = i + (k->beats[i].in_bar ? k->beats[i].in_bar - 1 - (int)(i % 4) : 0) + ((double)k->elapsed_ms - k->beats[i].ms) / len;
    return 0;
}
static double whole_bars(double v) { long n = (long)(v / 4 + (v < 0 ? -0.5 : 0.5)); return (double)n * 4; }
static void run(int x, const struct cdjv_deck *room, long now)
{
    struct one *e = &g_one[x]; double beat; long d = now - e->at;
    e->at = now;
    if (!e->there) { if (!js_deckdemo_song(x, g_turn++)) return; e->there = 1; e->tied = 0; e->gen++; e->ms = e->first_ms > 0 ? e->first_ms : 0; e->load_at = now; e->pitch = 0; }
    if (now - e->load_at < LOAD_MS || !e->bpm || e->beat_ms <= 0) return;
    if (room && !beat_of(room, &beat)) {
        double mine = (e->ms - e->first_ms) / e->beat_ms;
        int32_t pitch = (int32_t)((int64_t)room->bpm_x100 * 10000 / e->bpm) - 10000;
        if (pitch > -2000 && pitch < 2000) {
            if (!e->tied || mine - beat - e->from > 2 || mine - beat - e->from < -2) { e->from = whole_bars(mine - beat); e->tied = 1; }        /* another song there, or a jump */
            e->pitch = pitch; e->ms = e->first_ms + (beat + e->from) * e->beat_ms;
        } else { e->tied = 0; e->ms += d; }
    } else { e->tied = 0; if (d > 0) e->ms += d * (1 + e->pitch / 10000.0); }
    if (e->ms < 0) e->ms = 0;
    if (e->ms >= e->length_ms) e->there = 0;                             /* the next song */
}
void dd_play_scene(struct dk_scene *q)
{
    long now = xrr_now_ms(); int ref = -1;
    for (int d = 0; d < 2; d++) if (q->song[d].playing && (ref < 0 || q->song[d].level > q->song[ref].level)) ref = d;
    for (int x = 0; x < 2; x++) {
        struct one *e = &g_one[x]; struct cdjv_deck *k = &q->song[2 + x]; long l;
        memset(k, 0, sizeof *k); q->there[x] = x < g_want - 2;
        if (!g_on || !q->there[x]) { e->there = 0; sim_deck3[x].on = 0; sim_deck3[x].i.state = XD_EMPTY; continue; }
        run(x, ref < 0 ? NULL : &q->song[ref], now);
        if (!e->there) continue;
        l = now - e->load_at; q->load[x] = l >= LOAD_MS ? 100 : (uint8_t)(l * 100 / LOAD_MS);
        q->time[x] = e->tied ? DK_T_IN : ref >= 0 && l >= LOAD_MS ? DK_T_TEMPO : DK_T_NONE;
        k->loaded = 1; k->playing = l >= LOAD_MS; k->load_gen = e->gen * 2 + (unsigned)x + 1; k->title = e->title; k->artist = e->artist; memcpy(k->key, e->key, sizeof k->key);
        k->pos_smp = (uint32_t)(e->ms * 44.1); k->elapsed_ms = (uint32_t)e->ms; k->total_ms = e->length_ms;
        k->bpm_own_x100 = e->bpm; k->pitch_x100 = e->pitch; k->bpm_x100 = (uint32_t)((int64_t)e->bpm * (10000 + e->pitch) / 10000);
        k->have = CDJV_TITLE | CDJV_ARTIST | CDJV_PLAY | CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_BPM | CDJV_BPM_OWN | CDJV_PITCH | (e->key[0] ? CDJV_KEY : 0);
        if (e->beats) { k->beats = e->marks; k->nbeats = e->beats; k->have |= CDJV_GRID; }
        if (e->nbands) { k->bands = e->bands; k->band_count = e->nbands; k->band_norm = e->norm; k->have |= CDJV_WAVE; }
        /* The same made-up song is also the extra-deck engine's state. Stems
         * uses xd_get(), not the scene's pixels, for its opt-in model. */
        sim_deck3[x].on = 1;
        sim_deck3[x].i.kind = 2; sim_deck3[x].i.id = e->id;
        sim_deck3[x].i.state = l >= LOAD_MS ? XD_PLAYING : XD_LOADING;
        sim_deck3[x].i.bpm_x100 = e->bpm;
        sim_deck3[x].i.len = (uint32_t)(e->length_ms * XD_RATE / 1000);
        sim_deck3[x].i.pos = (int32_t)(e->ms * XD_RATE / 1000);
        sim_deck3[x].i.gen = e->gen;
        sim_deck3[x].pos = sim_deck3[x].i.pos;
        snprintf(sim_deck3[x].i.title, sizeof sim_deck3[x].i.title, "%s", e->title);
        snprintf(sim_deck3[x].i.artist, sizeof sim_deck3[x].i.artist, "%s", e->artist);
    }
}
