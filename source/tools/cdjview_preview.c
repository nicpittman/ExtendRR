/* cdjview_preview.c -- pictures of CDJ View (src/mods/cdjview) with made-up tracks, as PNG files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For judging the layout on a computer. Needs a C compiler and nothing else. Tracks, names and
 * Beat FX values are invented here; nothing comes from a player. From source/:
 *   cc -O2 -Ithird_party/xz/upstream -o /tmp/cdjview_preview tools/cdjview_preview.c \
 *      src/mods/cdjview/cdjview_{gfx,inter,lane,upright,plan,zoom,over,ahead,phrases,phase,classic,foot,draw}.c src/platform/stocktext.c \
 *      third_party/xz/upstream/ui/layered_wave.c
 *   /tmp/cdjview_preview <folder> [scene]          all scenes, or the one with that name
 *   /tmp/cdjview_preview cost                      pixels and bytes per frame, 30 s of play
 *
 * It needs src/mods/phrases/keysec.c too: the scenes 100 to 107 show the key sections of these made-up songs.
 * The caption under each picture says which fields the scene uses; see the three tiers below.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/cdjview/cdjview_draw.h"
#include "../src/mods/cdjview/cdjview_zoom.h"
#include "ui/pixel_font.h"                /* for the captions */
#include "../src/mods/phrases/keysec.h"

/* ---------------------------------- PNG ----------------------------------- */
static uint32_t g_crc;
static void put(FILE *f, const void *p, size_t n)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) { g_crc ^= b[i]; for (int k = 0; k < 8; k++) g_crc = g_crc >> 1 ^ (0xedb88320u & (0u - (g_crc & 1))); }
    fwrite(p, 1, n, f);
}
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void chunk(FILE *f, const char *type, const uint8_t *d, uint32_t n)
{
    uint8_t b[4];
    be32(b, n); fwrite(b, 1, 4, f);
    g_crc = 0xffffffffu; put(f, type, 4); put(f, d, n);
    be32(b, ~g_crc); fwrite(b, 1, 4, f);
}
static int png(const char *path, const uint16_t *px, int w, int h)          /* RGB, stored (not compressed) */
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 1; }
    size_t row = (size_t)w * 3 + 1, raw = row * (size_t)h, o = 2;
    uint8_t *z = malloc(raw + raw / 60000 * 5 + 64), *r = malloc(raw), hd[13] = { 0 };
    if (!z || !r) { fclose(f); free(z); free(r); return 1; }
    for (int y = 0; y < h; y++) {
        uint8_t *q = r + (size_t)y * row; *q++ = 0;
        for (int x = 0; x < w; x++) {
            uint16_t c = px[y * w + x];
            *q++ = (uint8_t)((c >> 11) * 255 / 31); *q++ = (uint8_t)((c >> 5 & 63) * 255 / 63); *q++ = (uint8_t)((c & 31) * 255 / 31);
        }
    }
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw; i++) { a = (a + r[i]) % 65521; b = (b + a) % 65521; }
    z[0] = 0x78; z[1] = 1;
    for (size_t i = 0; i < raw;) {
        size_t n = raw - i > 60000 ? 60000 : raw - i;
        z[o++] = i + n == raw; z[o++] = (uint8_t)n; z[o++] = (uint8_t)(n >> 8); z[o++] = (uint8_t)~n; z[o++] = (uint8_t)(~n >> 8);
        memcpy(z + o, r + i, n); o += n; i += n;
    }
    be32(z + o, b << 16 | a); o += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(hd, (uint32_t)w); be32(hd + 4, (uint32_t)h); hd[8] = 8; hd[9] = 2;
    chunk(f, "IHDR", hd, 13); chunk(f, "IDAT", z, (uint32_t)o); chunk(f, "IEND", hd, 0);
    free(z); free(r);
    return fclose(f) != 0;
}

/* -------------------------------- tracks ---------------------------------- */
#define SECS 330
#define ENTRIES (SECS * 150)
#define BEATS 1200
struct track { uint8_t bands[ENTRIES * 3]; struct cdjv_beat beats[BEATS]; struct cdjv_cue cues[16]; uint32_t nbeats, norm, first_ms, beat_us; };
static struct track g_t[2];

static uint32_t g_seed = 1;
static uint32_t rnd(uint32_t n) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % n; }
static void make_track(struct track *t, uint32_t bpm_x100, uint32_t first_ms, uint32_t seed)
{
    memset(t, 0, sizeof *t);
    g_seed = seed; t->first_ms = first_ms; t->beat_us = (uint32_t)(6000000000ull / bpm_x100);
    for (uint32_t i = 0; i < BEATS; i++) {
        uint32_t ms = first_ms + (uint32_t)((uint64_t)i * t->beat_us / 1000);
        if (ms >= SECS * 1000) break;
        t->beats[i].ms = ms; t->beats[i].in_bar = (uint8_t)(i % 4 + 1); t->nbeats++;
    }
    for (uint32_t e = 0; e < ENTRIES; e++) {
        int64_t us = (int64_t)e * 1000000 / 150 - (int64_t)first_ms * 1000;
        uint32_t beat = us < 0 ? 0 : (uint32_t)(us / t->beat_us), in = us < 0 ? 0 : (uint32_t)(us % t->beat_us * 256 / t->beat_us), part = beat / 32 % 8;
        int kick = part != 0 && part != 4, bass = part != 0 && part != 1 && part != 4, hats = part != 4, lead = part == 3 || part == 4 || part == 6;
        uint32_t low = kick && in < 90 ? 118 - in : 0, mid = 0, high = 0;
        if (bass) { uint32_t k = (in + 128) % 256; low += k < 130 ? 46 - k / 4 : 10; mid += 12; }
        if (hats) { uint32_t k = (in + 128) % 256; high += k < 40 ? 44 - k : 0; k = in % 64; high += k < 16 ? 16 - k : 0; }
        if (beat % 2 == 1 && kick && in < 60) { mid += 58 - in / 2; high += 34 - in / 2; }
        if (lead) mid += 24 + (beat * 7 + in / 64 * 5) % 5 * 7;
        if (us < 0) low = mid = high = 0;
        uint8_t *b = t->bands + e * 3;
        b[0] = (uint8_t)(low + (low ? rnd(9) : 0)); b[1] = (uint8_t)(mid + (mid ? rnd(9) : 0)); b[2] = (uint8_t)(high + (high ? rnd(5) : 0));
        uint32_t sum = b[0] + b[1] + b[2];
        if (sum > t->norm) t->norm = sum;
    }
}
static uint32_t beat_smp(const struct track *t, double beat) { return (uint32_t)((t->first_ms + beat * t->beat_us / 1000.0) * 44.1); }

static const uint8_t COL[8][3] = { { 80, 230, 110 }, { 70, 190, 255 }, { 255, 210, 60 }, { 255, 110, 190 }, { 180, 140, 255 }, { 255, 140, 60 }, { 110, 240, 220 }, { 240, 90, 80 } };
static void hot(struct cdjv_deck *k, struct track *t, int i, double beat, const char *name)
{
    struct cdjv_cue *q = &t->cues[k->ncues++];
    memset(q, 0, sizeof *q);
    q->smp = beat_smp(t, beat); q->kind = CDJV_CUE_HOT; q->index = (uint8_t)i; memcpy(q->rgb, COL[i], 3);
    strncpy(q->name, name, sizeof q->name);
}
static void mark(struct cdjv_deck *k, struct track *t, int kind, double beat)
{
    struct cdjv_cue *q = &t->cues[k->ncues++];
    memset(q, 0, sizeof *q);
    q->smp = beat_smp(t, beat); q->kind = (uint8_t)kind;
}
static void set_pos(struct cdjv_deck *k, uint32_t smp) { k->pos_smp = smp; k->elapsed_ms = (uint32_t)((uint64_t)smp * 10 / 441); }

/* Three tiers (PR text, field table).
 * TODAY:   the ExtendRR source reads it on the XDJ-RR now.
 * CONFIRM: in the player's per-deck status record, whose class ExtendRR already reads; the place of
 *          these fields inside it is known for the XDJ-XZ only and must be confirmed on an XDJ-RR.
 * FILES:   in the track's analysis files on the stick; needs a parser, no firmware work. */
#define TODAY (CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_BPM | CDJV_PITCH | CDJV_KEY | CDJV_TITLE | CDJV_ARTIST | CDJV_GRID | CDJV_WAVE | \
               CDJV_PLAY | CDJV_SLIP | CDJV_LOOP | CDJV_HOT | CDJV_CUE | CDJV_SOURCE | CDJV_BPM_OWN | CDJV_MIX)
#define CONFIRM (CDJV_RANGE | CDJV_LOOP_PTS | CDJV_LOOP_BEATS | CDJV_HOT_COLOR | CDJV_MASTER | CDJV_SYNC | CDJV_QUANTIZE | CDJV_MTEMPO)
#define FILES (CDJV_HOT_NAME | CDJV_MEM)
#define ALL (TODAY | CONFIRM | FILES)

static struct cdjv_state g_s;
/* two decks in a mix: deck 1 at 126 BPM with its tempo raised to deck 2's 128 */
static void base(uint32_t have)
{
    struct cdjv_state *s = &g_s;
    memset(s, 0, sizeof *s);
    make_track(&g_t[0], 12600, 120, 11); make_track(&g_t[1], 12800, 60, 23);
    s->zoom_q8 = 640; s->playhead_q8 = 84;
    s->have = CDJV_FX_NAME | CDJV_FX_ON | CDJV_FX_CH | CDJV_FX_VALUE;
    strcpy(s->fx_name, "ECHO"); strcpy(s->fx_ch, "CH 2"); strcpy(s->fx_value, "1/2 BEAT");
    for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &s->deck[d];
        k->have = have; k->load_gen = (uint32_t)d + 1; k->loaded = k->playing = 1; k->range = 10; k->quantize = k->master_tempo = 1; k->total_ms = SECS * 1000;
        k->bands = g_t[d].bands; k->band_count = ENTRIES; k->band_norm = g_t[d].norm;
        k->beats = g_t[d].beats; k->nbeats = g_t[d].nbeats; k->cues = g_t[d].cues;
        k->bpm_x100 = 12800; k->bpm_own_x100 = d ? 12800 : 12600; k->level = d ? 0 : 256; k->low = k->mid = k->high = 128;
    }
    struct cdjv_deck *a = &s->deck[0], *b = &s->deck[1];
    a->pitch_x100 = 159; a->title = "Night Ferry (Extended Mix)"; a->artist = "Salt Harbour"; strcpy(a->key, "8A"); strcpy(a->source, "USB1"); a->sync = 1;
    b->pitch_x100 = 0; b->title = "Glass Signal"; b->artist = "Mira Okonedo feat. The Long Wave"; strcpy(b->key, "9A"); strcpy(b->source, "USB2"); b->master = 1;
    set_pos(a, beat_smp(&g_t[0], 416.30)); set_pos(b, beat_smp(&g_t[1], 100.30));
    hot(a, &g_t[0], 0, 0, "INTRO"); hot(a, &g_t[0], 1, 128, "BREAK"); hot(a, &g_t[0], 2, 420, "DROP 2"); hot(a, &g_t[0], 3, 512, "OUTRO"); hot(a, &g_t[0], 4, 64, ""); hot(a, &g_t[0], 5, 352, "");
    mark(a, &g_t[0], CDJV_CUE_POINT, 0); mark(a, &g_t[0], CDJV_CUE_MEMORY, 432); mark(a, &g_t[0], CDJV_CUE_MEMORY, 256);
    hot(b, &g_t[1], 0, 0, "START"); hot(b, &g_t[1], 1, 104, "VOCAL"); hot(b, &g_t[1], 4, 256, "DROP"); hot(b, &g_t[1], 6, 384, ""); hot(b, &g_t[1], 7, 560, "OUT");
    mark(b, &g_t[1], CDJV_CUE_POINT, 96); mark(b, &g_t[1], CDJV_CUE_MEMORY, 128);
}
static void s_complete(void)  { base(ALL); g_s.fx_on = 1; g_s.have |= CDJV_SET | CDJV_REC; g_s.set_s = 2538; g_s.set_len_s = 3600; g_s.rec_s = 2511; }
static void s_confirm(void)   { base(TODAY | CONFIRM); g_s.fx_on = 1; }
static void s_today(void)     { base(TODAY); }
static void s_single(void)    { s_complete(); g_s.layout = CDJV_SINGLE; }
static void s_single2(void)   { s_single(); g_s.show = 1; }
static void message(int d, const char *t, int bad) { g_s.deck[d].have |= CDJV_MSG; strcpy(g_s.deck[d].msg, t); g_s.deck[d].msg_bad = (uint8_t)bad; }
static void s_messages(void)  { s_single(); message(0, "NOW LOADING", 0); message(1, "E-8302 SONG IS NOT READY", 1); }
static void s_single_today(void) { base(TODAY); g_s.layout = CDJV_SINGLE; }
static void s_late(void)      { base(ALL); set_pos(&g_s.deck[1], beat_smp(&g_t[1], 100.22)); }
static void s_single_late(void) { s_late(); g_s.layout = CDJV_SINGLE; }
static void s_offbar(void)    { base(ALL); set_pos(&g_s.deck[1], beat_smp(&g_t[1], 102.31)); }
static void s_tempos(void)    { base(ALL); g_s.deck[0].bpm_x100 = 12600; g_s.deck[0].pitch_x100 = 0; g_s.deck[0].sync = 0; set_pos(&g_s.deck[0], beat_smp(&g_t[0], 416.62)); }
static void s_far(void)       { struct cdjv_cue keep[16]; s_tempos(); memcpy(keep, g_t[1].cues, sizeof keep); make_track(&g_t[1], 14000, 60, 23); memcpy(g_t[1].cues, keep, sizeof keep); g_s.deck[1].bpm_x100 = 14000; g_s.deck[1].band_norm = g_t[1].norm; }
static void s_paused(void)    { base(ALL); g_s.deck[1].playing = 0; set_pos(&g_s.deck[1], beat_smp(&g_t[1], 96)); }
static void s_loop(void)
{
    base(ALL);
    struct cdjv_deck *k = &g_s.deck[0]; k->loop_active = 1; k->loop_in_smp = beat_smp(&g_t[0], 416); k->loop_out_smp = beat_smp(&g_t[0], 420); k->loop_beats_x32 = 128;
    k = &g_s.deck[1]; k->loop_active = 1; k->slipping = 1; k->slip_smp = beat_smp(&g_t[1], 103.3); k->loop_in_smp = beat_smp(&g_t[1], 100); k->loop_out_smp = beat_smp(&g_t[1], 100.5); k->loop_beats_x32 = 16;
}
static void s_close(void)
{
    base(ALL);
    struct cdjv_deck *k = &g_s.deck[0]; k->ncues = 0;
    for (int i = 0; i < 8; i++) hot(k, &g_t[0], i, 416.8 + i * 0.24, i & 1 ? "" : "STAB");
    mark(k, &g_t[0], CDJV_CUE_POINT, 416.8); mark(k, &g_t[0], CDJV_CUE_MEMORY, 417.3);
}
static void s_loading(void)   { base(TODAY); for (int d = 0; d < 2; d++) g_s.deck[d].have &= ~(uint32_t)CDJV_WAVE; g_s.deck[0].have |= CDJV_WAVE_SOON; }
static void s_loading1(void)  { s_loading(); g_s.layout = CDJV_SINGLE; }
static void s_nowave(void)    { base(TODAY); g_s.deck[0].have &= ~(uint32_t)CDJV_WAVE; g_s.deck[1].have &= ~(uint32_t)(CDJV_WAVE | CDJV_GRID | CDJV_BPM | CDJV_PITCH); }
static void s_unknown(void)   { base(0); g_s.have = 0; }
static void s_slip(void)      { base(ALL); struct cdjv_deck *k = &g_s.deck[1]; k->slipping = 1; k->slip_smp = beat_smp(&g_t[1], 102.6); strcpy(g_s.readout, "JUMP +8"); }
static void s_zoomin(void)    { base(ALL); g_s.zoom_q8 = 128; }
static void s_zoomout(void)   { base(ALL); g_s.zoom_q8 = 12 * 256; }
static void s_text(void)
{
    base(ALL);
    g_s.deck[0].title = "\xe5\xa4\x9c\xe3\x81\xae\xe3\x83\x95\xe3\x82\xa7\xe3\x83\xaa\xe3\x83\xbc (Caf\xc3\xa9 \xc5\x81\xc3\xb3""d\xc5\xba Remix) \xe2\x80\x93 Extended Version 2026"; g_s.deck[0].artist = "\xd0\x9d\xd0\xbe\xd1\x87\xd0\xbd\xd0\xbe\xd0\xb9 \xd0\xbf\xd0\xb0\xd1\x80\xd0\xbe\xd0\xbc";
    strcpy(g_s.deck[0].key, "F#m/Gbm"); strcpy(g_s.deck[1].key, "C"); g_s.deck[1].title = "A"; g_s.deck[1].artist = "Bj\xc3\xb6rn \xc5\xa0imi\xc4\x87 & Zo\xc3\xab O\xe2\x80\x99""Connor";
    g_s.deck[0].pitch_x100 = -1600; g_s.deck[0].range = 100; g_s.deck[1].total_ms = 7500000; g_s.deck[0].bpm_x100 = 8735; g_s.deck[1].bpm_x100 = 17470;
}
static void s_ends(void)
{
    base(ALL);
    set_pos(&g_s.deck[0], 4000); set_pos(&g_s.deck[1], (SECS * 1000 - 1300) * 441ull / 10);
}
static void s_single_hard(void) { s_close(); g_s.layout = CDJV_SINGLE; g_s.deck[1].have &= ~(uint32_t)CDJV_GRID; }
static void s_one(void)       { base(ALL); memset(&g_s.deck[1], 0, sizeof g_s.deck[1]); }
static void s_empty(void)     { base(ALL); memset(g_s.deck, 0, sizeof g_s.deck); }

static void s_single_text(void) { s_text(); g_s.layout = CDJV_SINGLE; }
static void s_single_empty(void) { s_empty(); g_s.layout = CDJV_SINGLE; }

/* rekordbox's own phrases, of uneven length; deck 2's first is short and begins late */
static const struct cdjv_phrase PHR1[] = { { 0, CDJV_PHR_INTRO }, { 64, CDJV_PHR_UP }, { 128, CDJV_PHR_DOWN }, { 176, CDJV_PHR_UP }, { 192, CDJV_PHR_CHORUS }, { 256, CDJV_PHR_CHORUS }, { 320, CDJV_PHR_DOWN }, { 384, CDJV_PHR_UP }, { 432, CDJV_PHR_CHORUS }, { 496, CDJV_PHR_CHORUS }, { 560, CDJV_PHR_OUTRO } };
static const struct cdjv_phrase PHR2[] = { { 8, CDJV_PHR_INTRO }, { 40, CDJV_PHR_VERSE }, { 72, CDJV_PHR_VERSE }, { 104, CDJV_PHR_BRIDGE }, { 120, CDJV_PHR_CHORUS }, { 152, CDJV_PHR_CHORUS }, { 184, CDJV_PHR_VERSE }, { 216, CDJV_PHR_BRIDGE }, { 232, CDJV_PHR_CHORUS }, { 296, CDJV_PHR_OUTRO } };
static void phrases(void)
{
    g_s.deck[0].have |= CDJV_PHRASES; g_s.deck[0].phrases = PHR1; g_s.deck[0].nphrases = sizeof PHR1 / sizeof *PHR1; g_s.deck[0].phrase_end = 640;
    g_s.deck[1].have |= CDJV_PHRASES; g_s.deck[1].phrases = PHR2; g_s.deck[1].nphrases = sizeof PHR2 / sizeof *PHR2; g_s.deck[1].phrase_end = 330;
}
/* the key sections, made from these songs' own waveform as on the player: edges as rekordbox sets them, one every 4 or 8 bars */
static void sections(void)
{
    static uint32_t room[2 + 64], grid[2][BEATS]; static struct xrr_phrases *key[2]; struct xrr_phrases *raw = (struct xrr_phrases *)(void *)room;
    for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &g_s.deck[d]; raw->n = 0; raw->end = (uint16_t)(k->nbeats & ~3u);
        for (uint32_t b = 0; b + 16 < k->nbeats && raw->n < 64; b += b % 96 == 32 || b % 32 ? 16 : 32) raw->p[raw->n++] = (struct xrr_phrase){ (uint16_t)b, PHR_UP };
        for (uint32_t i = 0; i < k->nbeats; i++) grid[d][i] = k->beats[i].ms << 3 | k->beats[i].in_bar;
        free(key[d]); key[d] = key_sections(raw, grid[d], k->nbeats, k->bands, k->band_count, NULL);
        if (!key[d]) continue;
        k->have |= CDJV_PHRASES; k->phrases = (const struct cdjv_phrase *)key[d]->p; k->nphrases = key[d]->n; k->nticks = key[d]->ticks; k->phrase_end = key[d]->end;
    }
}
static void s_phrases(void)   { s_complete(); phrases(); }
static void s_phr_single(void) { s_single(); phrases(); }
static void s_phr_single2(void) { s_single2(); phrases(); }
static void s_phr_ends(void)  { s_complete(); phrases(); set_pos(&g_s.deck[0], beat_smp(&g_t[0], 600.5)); set_pos(&g_s.deck[1], beat_smp(&g_t[1], 2.5)); }
static void s_phr_one(void)   { s_phrases(); g_s.deck[1].have &= ~(uint32_t)CDJV_PHRASES; }

/* what a CDJ shows, and the extras: what = CDJV_X_*. Nothing else on the foot line */
enum { X_ALL = CDJV_X_OTHER | CDJV_X_SECTIONS | CDJV_X_BARS | CDJV_X_KEY };
static void plain(int layout, int what) { base(ALL); phrases(); g_s.fx_on = 1; g_s.layout = (uint8_t)layout; g_s.extra = (uint8_t)what; g_s.key_fits = 1; g_s.active = 1; }
static void s_base(void)      { plain(CDJV_DOUBLE, 0); }
static void s_base1(void)     { plain(CDJV_SINGLE, 0); }
static void s_two(void)       { plain(CDJV_DOUBLE, CDJV_X_METER | CDJV_X_BARS | CDJV_X_KEY); }
static void s_two1(void)      { plain(CDJV_SINGLE, CDJV_X_METER | CDJV_X_BARS | CDJV_X_KEY); }
static void s_room(void)      { plain(CDJV_DOUBLE, CDJV_X_OTHER | CDJV_X_SECTIONS); }
static void s_room1(void)     { plain(CDJV_SINGLE, CDJV_X_OTHER | CDJV_X_SECTIONS); }
static void s_all(void)       { plain(CDJV_DOUBLE, X_ALL); }
static void s_all1(void)      { plain(CDJV_SINGLE, X_ALL); }
static void s_rows(void)      { plain(CDJV_STACKED, 0); }
static void s_rows_all(void)  { plain(CDJV_STACKED, X_ALL | CDJV_X_AIR); }
static void s_rows_meter(void) { plain(CDJV_STACKED, CDJV_X_METER | CDJV_X_BARS); }
static void s_rows_meter2(void) { plain(CDJV_STACKED, X_ALL | CDJV_X_AIR | CDJV_X_METER); g_s.deck[1].pos_smp += 4000; g_s.show_elapsed = 3; g_s.autoplay = 1; }
static void s_blue(int layout, unsigned x) { plain(layout, x); g_s.deck[0].blue = g_s.deck[1].blue = 1; }
static void s_blue_rows(void) { s_blue(CDJV_STACKED, 0); }
static void s_blue_double(void) { s_blue(CDJV_DOUBLE, X_ALL); }
static void s_blue_single(void) { s_blue(CDJV_SINGLE, 0); }
static void s_blue_up(void) { s_blue(CDJV_VERTICAL, 0); }
static void s_rows_lit(void);
static void keyed(int layout, int what, double a, double b, unsigned zoom) { plain(layout, what); sections(); set_pos(&g_s.deck[0], beat_smp(&g_t[0], a)); set_pos(&g_s.deck[1], beat_smp(&g_t[1], b)); if (zoom) g_s.zoom_q8 = (uint16_t)zoom; }
static void s_sec_rows(void)  { keyed(CDJV_STACKED, CDJV_X_SECTIONS, 371.3, 140.3, 0); }
static void s_sec_rows2(void) { keyed(CDJV_STACKED, X_ALL, 382.3, 101.3, 0); }
static void s_sec_rows_far(void) { keyed(CDJV_STACKED, CDJV_X_SECTIONS, 371.3, 140.3, 5120); }
static void s_sec_two(void)   { keyed(CDJV_DOUBLE, CDJV_X_SECTIONS, 380.3, 408.3, 0); }
static void s_sec_two_all(void) { keyed(CDJV_DOUBLE, X_ALL, 380.3, 408.3, 0); }
static void s_sec_one(void)   { keyed(CDJV_SINGLE, X_ALL, 380.3, 408.3, 0); }
static void s_sec_up(void)    { keyed(CDJV_VERTICAL, X_ALL, 380.3, 408.3, 0); }
static void s_sec_up_far(void) { keyed(CDJV_VERTICAL, CDJV_X_SECTIONS, 371.3, 140.3, 5120); }
static void s_air(void)       { plain(CDJV_DOUBLE, CDJV_X_AIR); g_s.deck[1].level = 90; }
static void s_air1(void)      { plain(CDJV_SINGLE, CDJV_X_AIR | CDJV_X_OTHER); }
static void s_lit(void)
{
    s_loop(); g_s.fx_on = 1;
    struct cdjv_deck *k = &g_s.deck[0]; k->total_ms = k->elapsed_ms + 24650; k->slip_armed = k->reverse = 1; k->stems_off = 1;
}
static void s_lit1(void)      { s_lit(); g_s.layout = CDJV_SINGLE; g_s.show = 1; }        /* deck 1's box comes by itself */
static void s_up(void)        { plain(CDJV_VERTICAL, 0); }
static void s_up_all(void)    { plain(CDJV_VERTICAL, X_ALL | CDJV_X_AIR); }
static void s_up_lit(void)    { s_lit(); g_s.layout = CDJV_VERTICAL; g_s.active = 2; message(1, "E-8302 SONG IS NOT READY", 1); }
static void s_up_hard(void)   { s_close(); g_s.layout = CDJV_VERTICAL; }
static void s_up_load(void)   { s_loading(); g_s.layout = CDJV_VERTICAL; }
static void s_up_ear(void) { s_up(); g_s.deck[0].hide = g_s.deck[1].hide = 2; }
static void s_up_empty(void)  { s_empty(); g_s.layout = CDJV_VERTICAL; }
static void s_rows_lit(void)  { s_lit(); g_s.layout = CDJV_STACKED; g_s.active = 2; message(1, "E-8302 SONG IS NOT READY", 1); }
static void s_apart(void)     { plain(CDJV_DOUBLE, 0); set_pos(&g_s.deck[1], beat_smp(&g_t[1], 100.08)); }
/* every step of the knob */
static void zoom(int layout, int step) { int at = -1; plain(layout, CDJV_X_SECTIONS | CDJV_X_BARS); cdjv_zoom_fill(&g_s, step, &at); cdjv_zoom_says(g_s.readout, sizeof g_s.readout, step); }
#define Z(l, n, step) static void s_zoom_##n(void) { zoom(l, step); }
Z(CDJV_STACKED, s1, ZOOM_1) Z(CDJV_STACKED, s2, ZOOM_2) Z(CDJV_STACKED, s4, ZOOM_4) Z(CDJV_STACKED, s8, ZOOM_8) Z(CDJV_STACKED, s16, ZOOM_16) Z(CDJV_STACKED, s32, ZOOM_32) Z(CDJV_STACKED, s64, ZOOM_64) Z(CDJV_STACKED, ss, ZOOM_SONG)
Z(CDJV_DOUBLE, d1, ZOOM_1) Z(CDJV_DOUBLE, d4, ZOOM_4) Z(CDJV_DOUBLE, d16, ZOOM_16) Z(CDJV_DOUBLE, d64, ZOOM_64) Z(CDJV_DOUBLE, ds, ZOOM_SONG) Z(CDJV_SINGLE, w16, ZOOM_16) Z(CDJV_SINGLE, w64, ZOOM_64) Z(CDJV_SINGLE, ws, ZOOM_SONG)
Z(CDJV_VERTICAL, v1, ZOOM_1) Z(CDJV_VERTICAL, v4, ZOOM_4) Z(CDJV_VERTICAL, v16, ZOOM_16) Z(CDJV_VERTICAL, v64, ZOOM_64) Z(CDJV_VERTICAL, vs, ZOOM_SONG)
static void row(int kind, const char *label, const char *value) { struct cdjv_quick *q = &g_s.quick; q->row[q->n].kind = (uint8_t)kind; strcpy(q->row[q->n].label, label); strcpy(q->row[q->n++].value, value); }
static void s_quick(void)
{
    plain(CDJV_STACKED, CDJV_X_METER); g_s.quick.at = 1;
    for (int d = 0; d < 2; d++) {                                /* as the player has it with RGB: made up here */
        static uint8_t e[2][60000 * 3]; struct cdjv_deck *k = &g_s.deck[d]; uint32_t n = k->band_count < 60000 ? k->band_count : 60000;
        for (uint32_t i = 0; i < n; i++) { const uint8_t *q = k->bands + i * 3; unsigned top = q[0] > q[1] ? q[0] : q[1], h; if (q[2] > top) top = q[2]; h = top * 52 / (k->band_norm ? k->band_norm : 1); uint16_t c = top ? (uint16_t)(q[0] * 31u / top << 11 | q[1] * 63u / top << 5 | q[2] * 31u / top) : 0; e[d][i * 3] = (uint8_t)(h > 52 ? 52 : h); e[d][i * 3 + 1] = (uint8_t)(c >> 8); e[d][i * 3 + 2] = (uint8_t)c; }
        k->blue = 1; k->stock = e[d]; k->stock_count = n;
    }
    row(CDJV_Q_VALUE, "PHASE METER", "SLIDE"); row(CDJV_Q_VALUE, "WAVEFORM", "STOCK"); row(CDJV_Q_OFF, "SECTIONS", ""); row(CDJV_Q_VALUE, "LAYOUT", "VERTICAL");
}

/* Automix's mark: where the mix begins on the song that plays, where it comes in on the next one; close = a hot cue on the same beat */
static void planned(int layout, int what, const char *word, double at, double in, int close)
{
    keyed(layout, what, 371.3, 0.3, 0); g_s.deck[1].playing = 0;
    strcpy(g_s.deck[0].plan, word); g_s.deck[0].plan_smp = beat_smp(&g_t[0], at); strcpy(g_s.deck[1].plan, "IN"); g_s.deck[1].plan_smp = beat_smp(&g_t[1], in);
    if (close) { g_s.deck[0].ncues = g_s.deck[1].ncues = 0; hot(&g_s.deck[0], &g_t[0], 0, at, "DROP"); mark(&g_s.deck[0], &g_t[0], CDJV_CUE_MEMORY, at + 1); hot(&g_s.deck[1], &g_t[1], 0, in, ""); mark(&g_s.deck[1], &g_t[1], CDJV_CUE_POINT, in); }
}
static void s_plan_rows(void)  { planned(CDJV_STACKED, X_ALL, "MIX", 376, 4, 0); }
static void s_plan_rows2(void) { planned(CDJV_STACKED, 0, "START", 376, 4, 1); }
static void s_plan_two(void)   { planned(CDJV_DOUBLE, X_ALL, "MIX", 376, 4, 0); }
static void s_plan_two2(void)  { planned(CDJV_DOUBLE, 0, "CUT", 376, 4, 1); }
static void s_plan_one(void)   { planned(CDJV_SINGLE, X_ALL, "MIX", 376, 4, 1); }
static void s_plan_up(void)    { planned(CDJV_VERTICAL, X_ALL, "MIX", 374, 4, 1); }

/* deck_colors = neutral: deck 1 plays, deck 2 stands */
static void neutral(int layout) { plain(layout, CDJV_X_METER | CDJV_X_SECTIONS); g_s.active = 1; g_s.deck[0].playing = 1; g_s.deck[1].playing = 0; }
static void s_neutral(void) { neutral(CDJV_STACKED); }
static void s_neutral_v(void) { neutral(CDJV_VERTICAL); }
static void s_dj(void) { neutral(CDJV_DJ); g_s.extra |= CDJV_X_SECTIONS | CDJV_X_KEY; }      /* the upper half is VJ View's picture: empty here */

/* without waveforms */
enum { CLS = CDJV_X_CLASSIC | CDJV_X_METER };
static void classic(int layout, int what) { plain(layout, CDJV_X_CLASSIC | what); set_pos(&g_s.deck[0], beat_smp(&g_t[0], 418.1)); set_pos(&g_s.deck[1], beat_smp(&g_t[1], 102.32)); }
static void s_cls_rows(void) { classic(CDJV_STACKED, CDJV_X_METER); }
static void s_cls_two(void)  { classic(CDJV_DOUBLE, CDJV_X_METER); }
static void s_cls_one(void)  { classic(CDJV_SINGLE, CDJV_X_METER); }
static void s_cls_up(void)   { classic(CDJV_VERTICAL, CDJV_X_METER); }
static void s_cls_rows0(void) { classic(CDJV_STACKED, 0); }
static void s_cls_two0(void) { classic(CDJV_DOUBLE, 0); }
static void s_cls_one0(void) { classic(CDJV_SINGLE, CDJV_X_OTHER); }
static void s_cls_up0(void)  { classic(CDJV_VERTICAL, 0); }
static void s_cls_loop(void) { s_lit(); g_s.layout = CDJV_STACKED; g_s.extra = CLS | CDJV_X_SECTIONS | CDJV_X_AIR; }
static void s_cls_loop2(void) { s_lit(); g_s.layout = CDJV_DOUBLE; g_s.extra = CLS | CDJV_X_SECTIONS; }
static void s_cls_text(void) { s_text(); g_s.layout = CDJV_STACKED; g_s.extra = CLS; g_s.deck[1].have &= ~(uint32_t)CDJV_GRID; }
static void s_cls_text2(void) { s_text(); g_s.layout = CDJV_VERTICAL; g_s.extra = CLS; g_s.deck[1].have &= ~(uint32_t)CDJV_GRID; }
static void s_cls_empty(void) { s_empty(); g_s.layout = CDJV_STACKED; g_s.extra = CLS; g_s.deck[1].loading = 1; }
static void s_cls_ear(void)  { classic(CDJV_DOUBLE, CDJV_X_METER); g_s.deck[0].hide = g_s.deck[1].hide = 2; }
static void s_cls_cue(void)  { classic(CDJV_SINGLE, CDJV_X_METER | CDJV_X_OTHER); struct cdjv_deck *k = &g_s.deck[0]; k->playing = 0; for (uint32_t i = 0; i < k->ncues; i++) if (k->cues[i].kind == CDJV_CUE_POINT) set_pos(k, k->cues[i].smp); }
static void s_up_apart(void) { plain(CDJV_VERTICAL, CDJV_X_METER); set_pos(&g_s.deck[1], beat_smp(&g_t[1], 100.35)); }
static void s_up_step(void)  { plain(CDJV_VERTICAL, CDJV_X_METER | CDJV_X_STEP); }

static const struct { const char *name; void (*make)(void); } SCENE[] = {
    { "120_classic_stacked", s_cls_rows }, { "121_classic_double", s_cls_two }, { "122_classic_single", s_cls_one }, { "123_classic_vertical", s_cls_up },
    { "124_classic_stacked_no_meter", s_cls_rows0 }, { "125_classic_double_no_meter", s_cls_two0 }, { "126_classic_single_no_meter", s_cls_one0 }, { "127_classic_vertical_no_meter", s_cls_up0 },
    { "128_classic_loop_end", s_cls_loop }, { "129_classic_loop_end_double", s_cls_loop2 }, { "130_classic_long_text", s_cls_text }, { "131_classic_long_text_vertical", s_cls_text2 },
    { "132_classic_empty_loading", s_cls_empty }, { "133_classic_by_ear", s_cls_ear }, { "134_classic_at_the_cue", s_cls_cue }, { "63_vertical_apart", s_up_apart }, { "64_vertical_step", s_up_step },
    { "110_automix_stacked", s_plan_rows }, { "111_automix_stacked_cues", s_plan_rows2 }, { "112_automix_double", s_plan_two }, { "113_automix_double_cues", s_plan_two2 }, { "114_automix_single", s_plan_one }, { "115_automix_vertical", s_plan_up },
    { "54_neutral_stacked", s_neutral }, { "55_neutral_vertical", s_neutral_v }, { "56_dj_in_vj_view", s_dj },
    { "40_base_double", s_base }, { "41_base_single", s_base1 }, { "42_bars_key_double", s_two }, { "43_bars_key_single", s_two1 }, { "44_other_sections_double", s_room }, { "45_other_sections_single", s_room1 },
    { "46_all_double", s_all }, { "47_all_single", s_all1 }, { "48_on_air_double", s_air }, { "49_on_air_single", s_air1 }, { "50_lit_double", s_lit }, { "51_lit_single", s_lit1 }, { "52_apart", s_apart }, { "53_quick", s_quick }, { "54_stacked", s_rows }, { "55_stacked_all", s_rows_all }, { "64_stacked_meter", s_rows_meter }, { "65_stacked_meter_all", s_rows_meter2 }, { "66_blue_stacked", s_blue_rows }, { "67_blue_double", s_blue_double }, { "68_blue_single", s_blue_single }, { "69_blue_vertical", s_blue_up }, { "56_stacked_lit", s_rows_lit },
    { "57_vertical", s_up }, { "58_vertical_all", s_up_all }, { "59_vertical_lit", s_up_lit }, { "60_vertical_cues_close", s_up_hard }, { "61_vertical_loading", s_up_load }, { "62_vertical_empty", s_up_empty }, { "63_vertical_practice", s_up_ear },
    { "100_sections_stacked", s_sec_rows }, { "101_sections_stacked_all", s_sec_rows2 }, { "102_sections_stacked_far", s_sec_rows_far }, { "103_sections_double", s_sec_two }, { "104_sections_double_all", s_sec_two_all }, { "105_sections_single", s_sec_one }, { "106_sections_vertical", s_sec_up }, { "107_sections_vertical_far", s_sec_up_far },
    { "30_phrases_double", s_phrases }, { "31_phrases_single", s_phr_single }, { "32_phrases_single_deck_2", s_phr_single2 }, { "33_phrases_start_and_end", s_phr_ends }, { "34_phrases_on_one_deck", s_phr_one },
    { "01_double_complete", s_complete }, { "02_double_today", s_today }, { "03_single_complete", s_single }, { "04_out_of_time", s_late }, { "05_two_tempos", s_tempos },
    { "06_cues_close", s_close }, { "07_loops", s_loop }, { "08_long_text_and_keys", s_text }, { "09_one_paused", s_paused }, { "10_track_start_and_end", s_ends },
    { "11_double_offsets_confirmed", s_confirm }, { "12_single_today", s_single_today }, { "13_single_out_of_time", s_single_late }, { "14_single_cues_close_no_grid", s_single_hard },
    { "15_bars_apart", s_offbar }, { "16_tempos_far_apart", s_far }, { "17_slip", s_slip }, { "18_zoomed_in", s_zoomin }, { "19_zoomed_out", s_zoomout },
    { "70_zoom_stacked_1", s_zoom_s1 }, { "71_zoom_stacked_2", s_zoom_s2 }, { "72_zoom_stacked_4", s_zoom_s4 }, { "73_zoom_stacked_8", s_zoom_s8 }, { "74_zoom_stacked_16", s_zoom_s16 }, { "75_zoom_stacked_32", s_zoom_s32 }, { "76_zoom_stacked_64", s_zoom_s64 }, { "77_zoom_stacked_song", s_zoom_ss },
    { "80_zoom_double_1", s_zoom_d1 }, { "81_zoom_double_4", s_zoom_d4 }, { "82_zoom_double_16", s_zoom_d16 }, { "83_zoom_double_64", s_zoom_d64 }, { "84_zoom_double_song", s_zoom_ds }, { "85_zoom_single_16", s_zoom_w16 }, { "86_zoom_single_64", s_zoom_w64 }, { "87_zoom_single_song", s_zoom_ws },
    { "90_zoom_vertical_1", s_zoom_v1 }, { "91_zoom_vertical_4", s_zoom_v4 }, { "92_zoom_vertical_16", s_zoom_v16 }, { "93_zoom_vertical_64", s_zoom_v64 }, { "94_zoom_vertical_song", s_zoom_vs },
    { "35_loading_waveform", s_loading }, { "36_loading_waveform_single", s_loading1 }, { "20_no_waveform", s_nowave }, { "21_all_unknown", s_unknown }, { "22_one_deck_empty", s_one }, { "23_both_empty", s_empty },
    { "24_single_deck_2", s_single2 }, { "27_single_messages", s_messages }, { "28_single_long_text", s_single_text }, { "29_single_empty", s_single_empty },
};
#define NSCENE ((int)(sizeof SCENE / sizeof *SCENE))

static struct cdjv_canvas g_c;
#define CAP_H 26
static uint16_t g_out[CDJV_W * (CDJV_H + CAP_H)];
/* the screen with a caption under it (not part of the screen): which tiers of fields the scene uses */
static void caption(const char *name)
{
    uint32_t h = g_s.deck[0].have | g_s.deck[1].have;
    char t[160];
    snprintf(t, sizeof t, "%s: %s", name, !h ? "NOTHING KNOWN" : h & FILES ? "ALL FIELDS (SOME TO CONFIRM)" : h & CONFIRM ? "TODAY + TO CONFIRM ON A UNIT" : "ONLY WHAT IS READABLE TODAY");
    memcpy(g_out, g_c.px, sizeof g_c.px);
    for (int i = CDJV_W * CDJV_H; i < CDJV_W * (CDJV_H + CAP_H); i++) g_out[i] = 0xffff;
    int x = 8;
    for (const char *c = t; *c; c++, x += 12)
        for (unsigned r = 0; r < 7; r++)
            for (int k = 0; k < 5; k++)
                if (xz_pixel_font_row((unsigned char)*c, r) & (16 >> k))
                    for (int q = 0; q < 4; q++) if (x + k * 2 + (q & 1) < CDJV_W) g_out[(CDJV_H + 6 + (int)r * 2 + (q >> 1)) * CDJV_W + x + k * 2 + (q & 1)] = 0;
}
/* 30 s of play at 20 frames/s, as the player would draw it */
static void cost(const char *name, int layout, uint32_t have, uint32_t bpm0, int extra)
{
    base(have & ~(uint32_t)CDJV_PHRASES); if (have & CDJV_PHRASES) phrases();
    g_s.layout = (uint8_t)layout; g_s.extra = (uint8_t)extra; g_s.deck[0].bpm_x100 = bpm0;
    cdjv_reset(&g_c);
    cdjv_draw(&g_s, &g_c);
    uint32_t first = g_c.px_new, firstd = g_c.px_drawn;
    uint64_t news = 0, drawn = 0, copied = 0; uint32_t most = 0, mostn = 0, n = 600;
    uint32_t hist[20000]; (void)hist;
    for (uint32_t i = 1; i <= n; i++) {
        set_pos(&g_s.deck[0], g_s.deck[0].pos_smp + (uint32_t)(2205ull * bpm0 / 12600)); set_pos(&g_s.deck[1], g_s.deck[1].pos_smp + 2205);
        cdjv_draw(&g_s, &g_c);
        uint32_t px = 0;
        for (uint32_t k = 0; k < g_c.nrects; k++) px += (uint32_t)g_c.rect[k].w * (uint32_t)g_c.rect[k].h;
        hist[i] = px; news += g_c.px_new; drawn += g_c.px_drawn; copied += px;
        if (px > most) most = px;
        if (g_c.px_new > mostn) mostn = g_c.px_new;
    }
    uint32_t lo = 0, hi = 0xffffffffu;                          /* median */
    while (lo < hi) { uint32_t m = lo + (hi - lo) / 2, c = 0; for (uint32_t i = 1; i <= n; i++) c += hist[i] <= m; if (c * 2 >= n) hi = m; else lo = m + 1; }
    printf("%-28s new %4llu/frame (most %u), drawn %6llu, copied: typical %u bytes, average %llu, most while playing %u, at 20/s %.2f MB/s\n", name,
           (unsigned long long)(news / n), mostn, (unsigned long long)(drawn / n), lo * 2, (unsigned long long)(copied * 2 / n), most * 2, (double)copied * 2 / n * 20 / 1e6);
    printf("%-28s worst case (first frame or layout change): new %u, drawn %u, copied %u bytes\n", "", first, firstd, CDJV_W * CDJV_H * 2);
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "cost")) {
        static const struct { const char *name; int extra; } X[] = { { "base", 0 }, { "bars, key", CDJV_X_BARS | CDJV_X_KEY }, { "other, sections", CDJV_X_OTHER | CDJV_X_SECTIONS }, { "all extras", X_ALL } };
        static const char *const L[] = { "DOUBLE", "SINGLE", "STACKED", "VERTICAL", "DJ in VJ View" };
        for (int l = 0; l < 5; l++) for (int i = 0; i < 4; i++) { char t[40]; snprintf(t, sizeof t, "%s, %s", L[l], X[i].name); cost(t, l, ALL | CDJV_PHRASES, 12800, X[i].extra); }
        for (int l = 0; l < 4; l++) { char t[40]; snprintf(t, sizeof t, "%s, with the meter", L[l]); cost(t, l, ALL | CDJV_PHRASES, 12800, CDJV_X_METER); snprintf(t, sizeof t, "%s, CLASSIC", L[l]); cost(t, l, ALL | CDJV_PHRASES, 12800, CLS); }
        cost("DOUBLE, base, two tempos", CDJV_DOUBLE, ALL | CDJV_PHRASES, 12400, 0); cost("SINGLE, base, two tempos", CDJV_SINGLE, ALL | CDJV_PHRASES, 12400, 0);
        return 0;
    }
    if (argc < 2) { fprintf(stderr, "usage: %s <folder> [scene] | cost\n", argv[0]); return 2; }
    int rc = 0, n = 0;
    for (int i = 0; i < NSCENE; i++) {
        if (argc > 2 && strcmp(argv[2], SCENE[i].name)) continue;
        char path[1024];
        SCENE[i].make();
        cdjv_reset(&g_c);
        cdjv_draw(&g_s, &g_c);
        snprintf(path, sizeof path, "%s/%s.png", argv[1], SCENE[i].name);
        caption(SCENE[i].name);
        rc |= png(path, g_out, CDJV_W, CDJV_H + CAP_H); n++;
        printf("%s\n", path);
    }
    if (!n) { fprintf(stderr, "no scene named %s\n", argv[2]); return 2; }
    return rc;
}
