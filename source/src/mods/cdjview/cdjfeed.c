/* cdjfeed.c -- ExtendRR: CDJ View, what it shows read from the player.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Fills struct cdjv_state with what ExtendRR can read today, and sets a "have" bit only then:
 *   loaded, USB1 / USB2     the load record (platform/decks.c)
 *   position                PlayEngine::getPlayingPosition, as jump.c uses it
 *   time, playing, slip     the UI's own per-deck status (platform/decks.c)
 *   BPM, its own BPM, %     PlayEngine::getQBpmForDisplay with and without the slider; the
 *                           percentage is worked out from the two; without a beat grid it is the UI's own
 *   loop on                 PlayEngine::isLooping
 *   beat grid               Player::getBeatPosInfo, as jump.c reads it
 *   waveform                the wave module's copy (xrr_wave_hold)
 *   title, artist           the browse module's library (browse = on), by the load record
 *   file type               the loaded path, read by rrp_deck_path; no file access and no title inference
 *   key                     the text the player shows (keys module)
 *   CUE point               the deck's reader, once it has buffered it (as stems.c reads it)
 *   hot cues and colours, loop in / out / beats, tempo range, sync, master, quantize,
 *   master tempo            the same per-deck status (rrp_deck_status): what the player's screen shows
 *   the player's text       over a deck: its number (platform/stockui.c), in our own words
 *   Beat FX name, on        the rrfx and beatx modules; its beat, time or percentage: the fxtime module
 *   SLIP, reverse           the slip module; the muted stems: the stems module
 *   faders, EQ knobs        the mixer engine's own values (platform/decks.c rrp_deck_mix)
 *   Beat FX channel         cdjfeed_more.c
 *   memory cues, names of the hot cues, TIME MODE, AUTO CUE, AUTO PLAY    cdjfeed_more.c
 *
 * Everything is read with rrp_peek or through the getters above; nothing is written. The getters
 * are const, and jump.c and rrfx.c call them from threads of their own too.
 */
#include "../phrases/phrases.h"
#include "../setlist/setlist.h"
#include "../tempo/tempo.h"
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/songfile.h"
#include "../../platform/peek.h"
#include "../../platform/stocktext.h"
#include "../../platform/stockui.h"
#include "../wave/wave.h"
#include "../keep/keep.h"
#include "../keys/keys.h"
#include "../browse/browse.h"
#include "../rrfx/rrfx.h"
#include "../beatx/beatx.h"
#include "../beatx/fx_page.h"
#include "../fxtime/fxtime.h"
#include "../slip/slip.h"
#include "../../ask/busy.h"
#include "../../ask/open_library.h"
#include "cdjfeed.h"
#include "cdjstock.h"

#define MAX_BEATS   60000u                 /* 5 hours at 200 BPM */
#define NOW_LOADING 123                    /* MSG below */
#define TEXT_MS     500                    /* key (its notation can change), and a title not found yet */
#define GRID_MS     1000                   /* the grid can be adjusted while the track is on the deck */
#define HOLD_MS     300                    /* a status record caught in the middle of an update keeps the last time */


typedef long (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);

static struct deck {
    int kind; uint32_t id, stock_gen, wave_gen, gen;
    char title[160], artist[160], file[160], key[8];         /* file: for a track that is not in the stick's library */
    int texts, has_key;
    long text_at, grid_at, tr_at, st_at;
    struct rrp_transport tr;
    struct rrp_status st;
    struct cdjv_beat *beats; uint32_t nbeats, room; struct cdjv_ours ours;
    struct cdjv_cue cue[9 + CDJV_MEMS];    /* A..H, the CUE point, memory cues */
} g_d[2];
static int g_holding, g_bare;             /* g_bare: CDJ View shows no waveforms (CDJV_X_CLASSIC): 1 = none is read, 2 = only for the sections */

/* The player's texts over a deck, by number. Red: something went wrong. Its sentences are read from it at start (platform/stocktext.h);
 * where that was not possible, and for the short names of a state (SYNC ON, NO USB), these are the words. */
#define FIRST_MSG 101
static const struct { const char *t; int bad; } MSG[] = {
    { "E-7206 PLAYER FAULT", 1 }, { "E-8302 SONG NOT PLAYED", 1 }, { "E-8304 WRONG KIND OF FILE", 1 }, { "E-8305 WRONG KIND OF FILE", 1 }, { "E-8306 FILE IS GONE", 1 },
    { "END", 0 }, { "NO DEVICE", 0 }, { "MEMORY (USB)", 0 }, { "MEMORY (REKORDBOX)", 0 }, { "DELETED (USB)", 0 }, { "DELETED (REKORDBOX)", 0 },
    { "USB FULL", 1 }, { "USB FULL (REKORDBOX)", 1 }, { "CUE/LOOP POINTS FULL", 1 }, { "CUE/LOOP POINTS FULL", 1 },
    { "NO POINTS SAVED", 0 }, { "EMPTY PAD", 0 }, { "GETTING SONG READY", 0 }, { "SYNC ON", 0 }, { "SYNC OFF", 0 }, { "OUT OF RANGE", 0 },
    { "EMERGENCY LOOP", 1 }, { "NOW LOADING", 0 }, { "BPM SYNC ON", 0 }, { "NOT LOADED", 0 }, { "UNAVAILABLE", 0 }, { "LOOP AT ITS LIMIT", 0 },
    { "OUT OF LOOP", 0 }, { "UNAVAILABLE IN REVERSE", 0 }, { "UNAVAILABLE IN REVERSE", 0 }, { "INPUT: LINE", 0 }, { "INPUT: PHONO", 0 },
    { "INPUT: DECK", 0 }, { "NEEDLE LOCK", 0 }, { "NO USB", 0 },
};
const char *cdjv_feed_text(int msg) { if (msg <= 0 || !cdjv_feed_knows(msg)) return NULL; const char *t = rrp_stock_words(STX_DECK, msg); return t ? t : MSG[msg - FIRST_MSG].t; }
const char *cdjv_feed_says(int msg, int *bad) { if (msg <= 0 || !cdjv_feed_knows(msg)) return NULL; *bad = MSG[msg - FIRST_MSG].bad; return cdjv_feed_text(msg); }
int cdjv_feed_knows(int msg) { return msg == 0 || (msg >= FIRST_MSG && msg < FIRST_MSG + (int)(sizeof MSG / sizeof *MSG)); }

const char *cdjv_feed_check(void)
{
    static const struct { uint32_t a, w0, w1; const char *n; } C[] = {
        { A_PE_GETPOS, PE_GET_W0, PE_GET_W1, "PlayEngine::getPlayingPosition" },
        { A_PE_ISLOOP, PE_GET_W0, PE_GET_W1, "PlayEngine::isLooping" },
        { A_PL_BEATPOS, PL_BEATPOS_W0, PL_BEATPOS_W1, "Player::getBeatPosInfo" },
    };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w[2];
        if (rrp_peek(C[i].a, w, 8) || w[0] != C[i].w0 || w[1] != C[i].w1) return C[i].n;
    }
    return NULL;
}

/* the engine and the deck's playengine::Player (identity-checked, as jump.c far_player), or NULL */
static void *engine_player(int d, void **pe)
{
    uint32_t e = 0, v[2] = { 0, 0 }, pl = 0, vt = 0;
    if (rrp_peek_word(PE_CELL, &e) || !e || rrp_peek(e + PE_PLAYERS, v, 8) || !v[0] || v[1] < v[0] || (uint32_t)d >= (v[1] - v[0]) / 4) return NULL;
    if (rrp_peek_word(v[0] + 4u * (unsigned)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return NULL;
    *pe = (void *)(uintptr_t)e;
    return (void *)(uintptr_t)pl;
}

/* The grid, copied: how many beats, or 0. A grid that is being built or thrown away reads as
 * rubbish or not at all; then there is none until the next look. */
static uint32_t copy_grid(void *pl, struct cdjv_beat **to, uint32_t *room)
{
    uint32_t bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)(pl), has = 0, off = 0, v[2], raw[256];
    if (!bp || rrp_peek_word(bp, &has) || !has || rrp_peek_word(bp + BP_OFFSET, &off) || rrp_peek(bp + BP_BEATS, v, 8)) return 0;
    if (!v[0] || v[1] <= v[0] || (v[1] - v[0]) % 8) return 0;
    uint32_t n = (v[1] - v[0]) / 8;
    if (n < 2 || n > MAX_BEATS) return 0;
    if (n > *room) {
        struct cdjv_beat *b = realloc(*to, n * sizeof *b);
        if (!b) return 0;
        *to = b; *room = n;
    }
    int64_t last = -1;
    for (uint32_t i = 0; i < n; i++) {
        if (i % 128 == 0 && rrp_peek(v[0] + 8 * i, raw, (n - i < 128 ? n - i : 128) * 8)) return 0;
        int64_t ms = (int64_t)raw[i % 128 * 2 + BEAT_MS / 4] + (int32_t)off;
        uint32_t bar = raw[i % 128 * 2] & 0xffff;                          /* 1..4; the player draws the 1 red (rr108.h BP_BEATS) */
        if (ms < 0) ms = 0;                                                /* an offset can move the first beat before the start */
        if (ms < last || ms > 24 * 3600 * 1000) return 0;
        (*to)[i] = (struct cdjv_beat){ (uint32_t)ms, (uint8_t)(bar <= 4 ? bar : 0), { 0, 0, 0 } };
        last = ms;
    }
    return n;
}
XRR_MAY_LACK(xrr_openlib_grid); XRR_MAY_LACK(xrr_openlib_song); XRR_MAY_LACK(xrr_openlib_makes);
static void read_grid(struct deck *g, int d, void *pl)      /* the player's; where there is none, ours, which cdjv_feed_grid() never gives */
{
    struct xrr_ol_grid o; int is = 0;
    g->nbeats = copy_grid(pl, &g->beats, &g->room);
    if (g->nbeats || !xrr_openlib_grid || !(is = xrr_openlib_grid(d, &o))) g->ours.beat = 0;
    else if (is > 0) g->ours = (struct cdjv_ours){ o.first, o.beat, o.one, (uint8_t)o.sure, o.end };
}
uint32_t cdjv_feed_grid(int d, struct cdjv_beat **to, uint32_t *room) { void *pe, *pl = engine_player(d, &pe); return pl ? copy_grid(pl, to, room) : 0; }

/* the CUE point, once the deck's reader has it buffered (rr108.h PCMR_CUE_STATE) */
static int read_cue(void *pl, uint32_t *smp)
{
    uint32_t rd = 0, c[2];
    return !rrp_peek_word((uint32_t)(uintptr_t)pl + PLAYER_PCMREADER, &rd) && rd && !rrp_peek(rd + PCMR_CUE_STATE, c, 8)
        && c[0] == PCMR_CUE_READY && (*smp = c[1]) < 0x7fffffffu;
}

static uint32_t smp_of(uint32_t ms) { return ms > 48u * 3600000u ? UINT32_MAX : (uint32_t)((uint64_t)ms * 441 / 10); }
/* what the player's own screen says about the deck */
static void feed_status(struct deck *g, int d, struct cdjv_deck *k, long now)
{
    struct rrp_status st;
    int rc = rrp_deck_status(d, &st);
    if (!rc) { g->st = st; g->st_at = now; }
    else if (rc != RRP_TR_MOVING) g->st_at = 0;
    if (!g->st_at || now - g->st_at >= HOLD_MS) return;
    const struct rrp_status *s = &g->st;
    if (s->range == 6 || s->range == 10 || s->range == 16 || s->range == 100) { k->range = xrr_tempo_range(s->range); k->have |= CDJV_RANGE; }
    k->sync = s->sync; k->master = s->master; k->quantize = s->quantize; k->master_tempo = s->master_tempo;
    k->have |= CDJV_SYNC | CDJV_MASTER | CDJV_QUANTIZE | CDJV_MTEMPO | CDJV_HOT | CDJV_HOT_COLOR;
    if (s->loop_in_ms != RRP_NO_MS) { k->loop_in_smp = smp_of(s->loop_in_ms); k->loop_out_smp = smp_of(s->loop_out_ms); k->have |= CDJV_LOOP_PTS; }
    if (s->looping && s->beats_num && s->beats_den) { k->loop_beats_x32 = 32u * s->beats_num / s->beats_den; k->have |= CDJV_LOOP_BEATS; }
    for (int i = 0; i < 8; i++) {
        const struct rrp_hotcue *h = &s->hot[i];
        if (h->in_ms == RRP_NO_MS) continue;
        struct cdjv_cue *q = &g->cue[k->ncues++];
        *q = (struct cdjv_cue){ .smp = smp_of(h->in_ms), .kind = CDJV_CUE_HOT, .index = (uint8_t)i };
        memcpy(q->rgb, h->rgb, 3);
    }
}

/* The loop as the engine has it now. The player's own record of it, which feed_status() read, can be a step behind after 1/2X, 2X or a moved
 * end (rr108.h PL_LOOPS): then the picture would show the old one. Anything unexpected: that record stays */
static void read_loop(void *pl, struct cdjv_deck *k)
{
    static const uint32_t C[][2] = PL_LOOP_CODE; static volatile int known;      /* 1 yes, -1 no */
    uint32_t m, v[4], at, w[3];
    if (!known) { int ok = 1; for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (rrp_peek_word(C[i][0], &m) || m != C[i][1]) ok = 0; known = ok ? 1 : -1; if (!ok) xrr_log("CDJVIEW_LOOP the engine's loop is not where we know it: the player's record of it instead"); }
    if (known < 0 || rrp_peek_word((uint32_t)(uintptr_t)pl + PL_LOOPS, &m) || !m || rrp_peek(m, v, 16) || !v[0] || !(v[2] & 255) || v[3] >= v[1]) return;
    if (rrp_peek_word(v[0] + v[3] * PL_LOOP_SIZE, &at) || !at || rrp_peek(at, w, 12)) return;
    if ((int32_t)w[0] < 0 || w[1] == PL_LOOP_NONE || (int32_t)w[0] >= (int32_t)w[1]) return;
    k->loop_in_smp = w[0]; k->loop_out_smp = w[1]; k->have |= CDJV_LOOP_PTS;
    uint32_t num = w[2] & 0xffff, den = w[2] >> 16;
    if (num && den) { k->loop_beats_x32 = 32u * num / den; k->have |= CDJV_LOOP_BEATS; } else k->have &= ~(uint32_t)CDJV_LOOP_BEATS;
}
static int bpm_ok(unsigned v) { return v >= 100 && v < 100000; }      /* PE_BPM_NONE is far above */
static void file_name(int d, char *o, size_t cap)      /* "" = not known yet */
{
    char path[512], *a, *z;
    o[0] = 0;
    if (rrp_deck_path(d, path, sizeof path)) return;
    a = strrchr(path, '/'); a = a ? a + 1 : path; z = strrchr(a, '.');
    if (z && z > a) *z = 0;
    snprintf(o, cap, "%.*s", (int)cap - 1, a);
}
static int file_kind(int d) { char path[512]; return rrp_deck_path(d, path, sizeof path) ? RRP_FILE_UNKNOWN : rrp_file_type(path); }
_Static_assert(sizeof(struct cdjv_phrase) == sizeof(struct xrr_phrase) && (int)CDJV_PHR_KINDS == (int)PHR_KINDS && (int)CDJV_PHR_CHORUS == (int)PHR_CHORUS && (int)CDJV_PHR_VERSE == (int)PHR_VERSE && (int)CDJV_PHR_FULL == (int)PHR_FULL && (int)CDJV_PHR_BUILD == (int)PHR_BUILD, "one list, two names");
/* the name of the song on its way; the view with three decks has it in the title already (deckc/dc_board.c) */
static void coming(int d, struct cdjv_deck *k, int kind, uint32_t id)
{
    static struct { int kind, found; uint32_t id; char title[160], artist[160]; } was[2];
    if (was[d].kind != kind || was[d].id != id) { was[d].kind = kind; was[d].id = id; was[d].found = !xrr_browse_track(kind, id, was[d].title, was[d].artist, sizeof was[d].title); }
    if (was[d].found) { k->title = was[d].title; k->artist = was[d].artist; k->have |= CDJV_TITLE | CDJV_ARTIST; }
}
static void feed_deck(int d, struct cdjv_deck *k, long now)
{
    struct deck *g = &g_d[d];
    uint32_t state = 0, id = 0, seen, smp;
    int kind = 0, unit, unit0;
    unsigned bpm, bpm0;
    struct xrr_wave_bands w = { NULL, 0, 0, 0 };
    void *pe = NULL, *pl;

    memset(k, 0, sizeof *k);
    k->cues = g->cue;
    int msg = rrp_stock_deck_message(d);
    int read = !rrp_deck_rec(d, &state, &kind, &id); int its = 0; uint32_t new_id = 0; const int way = rrp_loads_now(d, &its, &new_id); k->loading = way == RRP_LOADS || (read && state == RRP_DECK_LOADING);
    if (msg > 0 && cdjv_feed_knows(msg) && !(k->loading && msg == NOW_LOADING)) {      /* the view says that itself, in large */ snprintf(k->msg, sizeof k->msg, "%s", MSG[msg - FIRST_MSG].t); k->msg_bad = (uint8_t)MSG[msg - FIRST_MSG].bad; k->have |= CDJV_MSG; }
    else if (way > RRP_LOADS) { snprintf(k->msg, sizeof k->msg, "%s", rrp_loads_say(way)); k->msg_bad = 1; k->have |= CDJV_MSG; }
    /* from the press until its record changes the old song is still there: a deck that stands says LOADING at once, one that plays keeps its picture */
    if (k->loading && read && state == RRP_DECK_LOADED) { if (!rrp_deck_may_play(d)) state = RRP_DECK_LOADING; }
    int out = read && state != RRP_DECK_LOADED && state != RRP_DECK_LOADING ? xrr_keep_sounds(d, &kind, &id) : -1;
    /* its stick has gone and the player took the song off its screens, and plays on: a deck that sounds is never shown as empty */
    if (out == -1 && (!read || state != RRP_DECK_LOADED)) { g->kind = 0; g->id = 0; g->nbeats = 0; if (way == RRP_LOADS) coming(d, k, its, new_id); return; }
    if (kind != g->kind || id != g->id) {
        g->kind = kind; g->id = id; g->gen++;
        g->texts = g->has_key = 0; g->file[0] = 0; g->nbeats = 0; g->ours.beat = 0; g->text_at = g->grid_at = g->tr_at = g->st_at = 0;
    }
    k->loaded = 1;
    k->file_type = (uint8_t)file_kind(d);
    if (k->file_type == RRP_FILE_FLAC) k->have |= CDJV_FLAC;
    int mem = xrr_keep_state(d), gone = mem == KEEP_ALONE || out != -1;      /* the song is in memory: its stick may go, or it has gone */
    const struct cdjv_stick st = { kind, gone, mem == KEEP_ALONE && xrr_keep_loops(d), mem == KEEP_ALONE ? xrr_keep_left(d) : out, k->disk = xrr_keep_sign ? xrr_keep_sign(d) : 0 };
    if (cdjv_stick_sign(k->source, sizeof k->source, &st)) k->have |= CDJV_SOURCE;

    if (!g->text_at || now - g->text_at >= TEXT_MS) {
        g->text_at = now;
        if (!g->texts) g->texts = !xrr_browse_track(kind, id, g->title, g->artist, sizeof g->title);
        if (!g->texts && xrr_openlib_song) g->texts = xrr_openlib_song(d, g->title, g->artist, sizeof g->title);       /* not in a rekordbox library: what its file says */
        if (!g->texts && !g->file[0]) file_name(d, g->file, sizeof g->file);
        char key[sizeof g->key]; int now_key = !xrr_keys_deck(d, key, sizeof key);
        if (now_key) memcpy(g->key, key, sizeof key);
        if (now_key || !gone) g->has_key = now_key;              /* its library went with the stick: what we knew stays */
    }
    if (!g->texts && g->file[0]) { k->title = g->file; k->have |= CDJV_TITLE; }
    if (g->texts) { k->title = g->title; k->artist = g->artist; k->have |= CDJV_TITLE | CDJV_ARTIST; }
    if (g->has_key) { memcpy(k->key, g->key, sizeof k->key); k->have |= CDJV_KEY; }

    int bands = 1;
    xrr_wave_info(&bands); k->blue = !bands; k->look = (uint8_t)(bands ? xrr_wave_look() : 0);                    /* Waveform: STOCK, or wave = off: the colours of the player's own screen */
    if (g_bare) k->blue = 0;                                    /* no waveform on the screen: its sections only, if they are wanted */
    if (g_bare == 1) ; else if (!xrr_wave_hold(d, &w)) {
        g_holding++;
        k->bands = w.bands; k->band_count = w.count; k->band_norm = w.norm; k->have |= CDJV_WAVE;
        const struct xrr_phrases *ph = xrr_wave_phrases(d, w.gen);
        if (ph && ph->n) { k->phrases = (const struct cdjv_phrase *)ph->p; k->nphrases = ph->n; k->nticks = ph->ticks; k->phrase_end = ph->end; k->have |= CDJV_PHRASES; }
    } else if (xrr_openlib_makes && (k->making = (uint8_t)xrr_openlib_makes(d))) ;
    else if (xrr_wave_reading(d)) k->have |= CDJV_WAVE_SOON;
    if (k->blue) {
        uint32_t gen; k->stock = cdjv_stock_hold(d, &k->stock_count, &gen);
        k->stock_whole = cdjv_stock_whole(d);
        if (k->stock) k->have |= CDJV_WAVE;
        if (gen != g->stock_gen) { g->stock_gen = gen; g->gen++; }
    }
    if (w.gen != g->wave_gen) { g->wave_gen = w.gen; g->gen++; }
    k->load_gen = g->gen;

    struct rrp_transport tr;
    int rc = rrp_deck_transport(d, &tr, &seen);
    if (!rc) { g->tr = tr; g->tr_at = now; }
    else if (rc != RRP_TR_MOVING) g->tr_at = 0;
    if (g->tr_at && now - g->tr_at < HOLD_MS) {
        k->elapsed_ms = (uint32_t)g->tr.elapsed_ms; k->total_ms = (uint32_t)g->tr.total_ms; k->playing = g->tr.playing != 0;
        k->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY;
    }
    if (out != -1) { k->playing = 1; k->have |= CDJV_PLAY; k->have &= ~(uint32_t)(CDJV_ELAPSED | CDJV_TOTAL); }     /* the time comes from the engine, below */
    feed_status(g, d, k, now);
    struct rrp_mix mix;
    if (!rrp_deck_mix(d, &mix)) { k->level = mix.level; k->low = mix.low; k->mid = mix.mid; k->high = mix.high; k->have |= CDJV_MIX; }
    int slipping; int32_t slip_ms;
    if (!rrp_deck_slip(d, &slipping, &slip_ms) && slip_ms >= 0) {
        k->slipping = slipping != 0; k->slip_smp = (uint32_t)((uint64_t)slip_ms * 441 / 10); k->have |= CDJV_SLIP;
    }
    int slip, rev, stems, bypass; unsigned muted;
    if (!xrr_slip_deck(d, &slip, &rev)) { k->slip_armed = slip == 1; k->reverse = rev == 1; }
    sct_state(d, &stems, &muted, &bypass);
    k->stems_off = bypass ? 0 : (uint8_t)(muted & 7);
    rrp_deck_bpm(d, &bpm, &unit); rrp_deck_bpm_grid(d, &bpm0, &unit0);
    /* always x 100 (CODE: BpmSync::getQBpmForDisplay), so 25.60 in WIDE is not 256.0: taken as it is, not by its range */
    if (bpm_ok(bpm)) { k->bpm_x100 = bpm; k->have |= CDJV_BPM; }
    if (bpm_ok(bpm0)) { k->bpm_own_x100 = bpm0; k->have |= CDJV_BPM_OWN; }
    if (bpm_ok(bpm) && bpm_ok(bpm0)) {
        int64_t p = ((int64_t)bpm - bpm0) * 20000;
        k->pitch_x100 = (int32_t)((p + (p < 0 ? -(int64_t)bpm0 : (int64_t)bpm0)) / (2 * (int64_t)bpm0)); k->have |= CDJV_PITCH;
    } else if (g->st_at && now - g->st_at < HOLD_MS && g->st.rate_x100 > -10001 && g->st.rate_x100 < 10001) { k->pitch_x100 = g->st.rate_x100; k->have |= CDJV_PITCH; }

    if (!(pl = engine_player(d, &pe))) return;
    long pos = CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
    if (out != -1) { k->elapsed_ms = pos > 0 ? (uint32_t)((uint64_t)pos * 10 / 441) : 0; k->have |= CDJV_ELAPSED; if (g->tr.total_ms > (int32_t)k->elapsed_ms) { k->total_ms = (uint32_t)g->tr.total_ms; k->have |= CDJV_TOTAL; } }
    k->pos_smp = pos > 0 ? (uint32_t)pos : 0; k->have |= CDJV_POS;        /* before the start: the start. cdjv_places() reads it once more */
    k->loop_active = CALL(fn_pe_ch, A_PE_ISLOOP)(pe, d) != 0; k->have |= CDJV_LOOP;
    if (k->loop_active) read_loop(pl, k);
    if (!g->grid_at || now - g->grid_at >= (g->nbeats ? GRID_MS : GRID_MS / 4)) { g->grid_at = now; read_grid(g, d, pl); }
    if (g->nbeats) { k->beats = g->beats; k->nbeats = g->nbeats; k->have |= CDJV_GRID; } else if (g->ours.beat > 0) k->ours = g->ours;
    if (read_cue(pl, &smp)) {
        g->cue[k->ncues++] = (struct cdjv_cue){ .smp = smp, .kind = CDJV_CUE_POINT };
        k->have |= CDJV_CUE;
    }
    cdjv_more_cues(d, k, g->cue, now);
}

/* Do the two go together, as they are heard? The same key, its major or minor, or one step round the wheel. Numbers as in
 * keys.h: 0..23 = 1A, 1B .. 12B; a semitone is 7 of the wheel's 12 steps, and 5.95 % of tempo without Master Tempo */
XRR_MAY_LACK(xrr_keys_index);
static int heard(const struct cdjv_deck *k)
{
    int n = xrr_keys_index && k->have & CDJV_KEY ? xrr_keys_index(k->key) : -1, p = k->have & CDJV_PITCH ? k->pitch_x100 : 0;
    if (n < 0 || (k->have & CDJV_MTEMPO && k->master_tempo)) return n;
    if (p < -1700 || p > 1700) return -1;                       /* WIDE: more than three semitones */
    return (n + 14 * ((p + (p < 0 ? -297 : 297)) / 595) + 48) % 24;
}
static int keys_fit(int a, int b)
{
    int steps = (a / 2 - b / 2 + 12) % 12;
    return a >= 0 && b >= 0 && (!steps || (a % 2 == b % 2 && (steps == 1 || steps == 11)));
}

uint32_t cdjv_us(void)
{
    struct { int32_t sec, nsec; } t = { 0, 0 };
    syscall(263, 1 /* CLOCK_MONOTONIC */, &t);
    return (uint32_t)t.sec * 1000000u + (uint32_t)t.nsec / 1000u;
}
void cdjv_feed(struct cdjv_state *s, long now)
{
    int x = 0, type = 0, gesture, on = xrr_beatfx_on();
    const char *name = NULL;
    g_bare = s->extra & CDJV_X_CLASSIC ? s->extra & CDJV_X_SECTIONS ? 2 : 1 : 0;
    memset(s, 0, sizeof *s);
    for (int d = 0; d < 2; d++) feed_deck(d, &s->deck[d], now);
    void *pe; if (s->deck[0].have & s->deck[1].have & CDJV_POS && engine_player(0, &pe)) cdjv_places(pe, s);
    s->pos_us = cdjv_us();
    s->key_fits = (uint8_t)keys_fit(heard(&s->deck[0]), heard(&s->deck[1]));
    if (!xrr_beatx_info(&x) && x > 0) name = xrr_beatx_name(x);           /* an extra takes the place of the type on the switch */
    else if (!xrr_rrfx_info(&type, &gesture) && type > 0) name = xrr_rrfx_name(type);
    if (xrr_fxpage_chain(s->fx_name, sizeof s->fx_name)) s->have |= CDJV_FX_NAME;      /* two effects in a row: the player knows the first at most */
    else if (name) { snprintf(s->fx_name, sizeof s->fx_name, "%s", name); s->have |= CDJV_FX_NAME; }
    if (on >= 0) { s->fx_on = on != 0; s->have |= CDJV_FX_ON; }
    int set = xrr_set_clock(&s->set_s, &s->set_len_s, &s->rec_s);
    if (set & XRR_SET_RUNS) s->have |= CDJV_SET;
    if (set & XRR_SET_REC) s->have |= CDJV_REC;
    cdjv_more(s, now);
    if (xrr_fxpage_says(s->fx_value, sizeof s->fx_value) ? s->fx_value[0] != 0 : xrr_fxtime_says(s->fx_value, sizeof s->fx_value)) s->have |= CDJV_FX_VALUE;
}
void cdjv_feed_done(void) { cdjv_stock_done(); for (; g_holding > 0; g_holding--) xrr_wave_release(); }
void cdjv_feed_forget(void)
{
    for (int d = 0; d < 2; d++) {
        int kind; uint32_t id;
        free(g_d[d].beats); g_d[d].beats = NULL; g_d[d].room = g_d[d].nbeats = 0; g_d[d].grid_at = 0;
        if (xrr_keep_state(d) != KEEP_ALONE && xrr_keep_sounds(d, &kind, &id) == -1) { g_d[d].id = 0; g_d[d].kind = 0; }      /* its stick is gone: nobody can tell its title and key again */
    }
}
