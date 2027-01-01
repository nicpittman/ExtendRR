/* cdjview_test.c -- tests for CDJ View's renderer (src/mods/cdjview), ARM under qemu and any computer.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 1. Random play, pause, jump, reverse, zoom, load, layout and field changes. After every frame:
 *    the incremental picture equals a full redraw into a canvas full of garbage, and a copy of the
 *    screen that receives only the listed rectangles equals it too.
 * 2. The same comparison with deliberate faults: it must notice every one of them.
 * 3. Every input array ends (or begins) at an unmapped page, so a read outside it stops the test;
 *    words around the canvas arrays catch writes outside them. Arrays move between frames and the
 *    old ones are unmapped: nothing may keep a pointer.
 * 4. Every "have" bit: cleared, the field's value makes no difference, and the picture is not the
 *    one for the value 0.
 * 5. The phase meter: which beat is lit, in which colour, how far the two rows are apart and to which side. Beats of the
 *    two lanes above each other. Bar numbers and the count to the next cue.
 * 6. Text: folding, cutting, missing characters. 7. Garbage in every number.
 * 8. The next 64 bars: phrases found in made-up music, whatever bar it starts on; the playhead and the count. The same with
 *    phrases that are given.
 * 9. SINGLE: the deck that is asked for, the box for the other one, and when it comes by itself. Every extra: what it changes
 *    and what it leaves alone. The quick settings on the last line.
 * 10. The zoom: every step in every layout, how many bars are there, how far apart the lines stand, the whole song; the song in small
 *    says the same as the song.
 *   cc -std=gnu17 -g -O1 -DCDJV_GUARD -fsanitize=address,undefined -Ithird_party/xz/upstream -o /tmp/cdjview_test \
 *      tests/cdjview_test.c src/mods/cdjview/cdjview_{gfx,inter,lane,upright,zoom,over,ahead,phrases,phase,foot,draw}.c third_party/xz/upstream/ui/layered_wave.c && /tmp/cdjview_test [frames]
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../src/mods/cdjview/cdjview_upright.h"
#include "../src/mods/cdjview/cdjview_zoom.h"
#include "../src/platform/stocktext.h"
#include "ui/layered_wave.h"
#define T_DECK1 deck_color(0)
#define T_DECK2 deck_color(1)
static struct cdjv_state g_s;
static uint16_t tile_of(int d, int how) { uint16_t ink; const struct cdjv_deck *k = &g_s.deck[d]; return xrr_deck_tile(d, k->have & CDJV_PLAY && k->playing && xrr_deck_set == DECK_NEUTRAL ? TILE_PLAYS : how, &ink); }      /* the ground under its number */

/* where things are: the rows are the same in DOUBLE and SINGLE */
enum { ROW2 = 228, METER = 46, LANES = 72, OWN = LANES + 62, DATA = 304, AHEAD = DATA - 4 - 28, FOOT = CDJV_H - 22, BOX = 216, BOX_END = BOX + 284, X_EVERY = 127 };

static int g_fail, g_pass;
static void check(int ok, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void check(int ok, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    printf("%s ", ok ? "PASS" : "FAIL"); vprintf(fmt, ap); putchar('\n'); va_end(ap);
    if (ok) g_pass++; else g_fail++;
}
static uint32_t g_rng = 1;
static uint32_t rnd(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
static uint32_t below(uint32_t n) { return rnd() % n; }

/* ------------------------------ guarded arrays ----------------------------- */
struct arr { char *map; size_t len; void *p; };
static size_t page(void) { static size_t n; if (!n) n = (size_t)sysconf(_SC_PAGESIZE); return n; }
static void arr_free(struct arr *a) { if (a->map) munmap(a->map, a->len); memset(a, 0, sizeof *a); }
/* n bytes; at_end: they end exactly where an unmapped page begins, else they begin right after one */
static void arr_make(struct arr *a, size_t n, int at_end)
{
    size_t pg = page(), body = (n + pg - 1) / pg * pg;
    if (!body) body = pg;
    a->len = body + 2 * pg;
    a->map = mmap(NULL, a->len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (a->map == MAP_FAILED) { perror("mmap"); exit(2); }
    mprotect(a->map, pg, PROT_NONE); mprotect(a->map + pg + body, pg, PROT_NONE);
    a->p = a->map + pg + (at_end ? body - n : 0);
}
static void arr_move(struct arr *a, size_t n)
{
    struct arr b;
    arr_make(&b, n, (int)below(2)); memcpy(b.p, a->p, n); arr_free(a); *a = b;
}

/* --------------------------------- decks ---------------------------------- */
#define NFIELD 30                                                /* the bits that come with a value; then CDJV_WAVE_SOON */
#define FIELDS (((1u << NFIELD) - 1) | CDJV_WAVE_SOON)
static struct { struct arr bands, beats, cues, title, artist, phrases; } g_a[2];
static struct cdjv_state g_s;
static uint32_t g_gen = 1;

static void relink(int d)
{
    struct cdjv_deck *k = &g_s.deck[d];
    k->bands = g_a[d].bands.p; k->beats = g_a[d].beats.p; k->cues = g_a[d].cues.p; k->title = g_a[d].title.p; k->artist = g_a[d].artist.p; k->phrases = g_a[d].phrases.p;
}
static void text_set(struct arr *a, const char *t) { arr_free(a); arr_make(a, strlen(t) + 1, 1); memcpy(a->p, t, strlen(t) + 1); }
static void cues_set(int d, uint32_t n)
{
    struct cdjv_deck *k = &g_s.deck[d];
    uint32_t at = k->pos_smp, len = k->band_count * CDJV_SMP_PER_ENTRY;
    arr_free(&g_a[d].cues); arr_make(&g_a[d].cues, n * sizeof(struct cdjv_cue), 1);
    struct cdjv_cue *q = g_a[d].cues.p;
    for (uint32_t i = 0; i < n; i++) {
        memset(&q[i], 0, sizeof q[i]);
        q[i].kind = (uint8_t)below(3); q[i].index = (uint8_t)below(9); q[i].smp = below(2) ? at + below(60000) : below(len + 1000);
        for (int j = 0; j < 3; j++) q[i].rgb[j] = (uint8_t)rnd();
        for (unsigned j = 0; j < sizeof q[i].name; j++) q[i].name[j] = (char)(below(12) ? 'A' + (int)below(26) : 0);      /* sometimes full, without a NUL */
    }
    k->ncues = n; relink(d);
}
/* n phrases from beat "at" on: whole bars of any length, now and then a few beats more */
static void phrases_set(int d, uint32_t n, uint32_t at)
{
    struct cdjv_deck *k = &g_s.deck[d];
    uint32_t t = n ? below(30) : 0;                             /* small edges behind them */
    arr_free(&g_a[d].phrases); arr_make(&g_a[d].phrases, (n + t) * sizeof(struct cdjv_phrase), 1);
    struct cdjv_phrase *p = g_a[d].phrases.p;
    for (uint32_t i = 0; i < n; i++) { p[i].beat = (uint16_t)at; p[i].kind = (uint16_t)below(CDJV_PHR_KINDS); at += below(5) ? 16 * (1 + below(4)) : 1 + below(180); }
    for (uint32_t i = n; i < n + t; i++) p[i] = (struct cdjv_phrase){ (uint16_t)below(at + 9), (uint16_t)below(CDJV_PHR_KINDS) };
    k->nphrases = n; k->nticks = t; k->phrase_end = at; relink(d);
}
static void grid_set(int d, uint32_t bpm_x100, uint32_t first, int bars)
{
    struct cdjv_deck *k = &g_s.deck[d];
    uint32_t end = k->band_count * 20 / 3, n = 0;
    uint64_t us = 6000000000ull / bpm_x100;
    while (first + n * us / 1000 < end) n++;
    if (n < 2) n = 2;
    arr_free(&g_a[d].beats); arr_make(&g_a[d].beats, n * sizeof(struct cdjv_beat), 1);
    struct cdjv_beat *b = g_a[d].beats.p;
    for (uint32_t i = 0; i < n; i++) { memset(&b[i], 0, sizeof b[i]); b[i].ms = first + (uint32_t)(i * us / 1000); b[i].in_bar = (uint8_t)(bars ? i % 4 + 1 : 0); }
    k->nbeats = n; relink(d);
}
static void load(int d, uint32_t entries)
{
    static const char *const T[] = { "Glass Signal", "A", "", "A very long title that can never fit into one pane of the screen, whatever happens", "\xe5\xa4\x9c\xe3\x81\xae", "Caf\xc3\xa9 \xe2\x80\x93 x" };
    struct cdjv_deck *k = &g_s.deck[d];
    memset(k, 0, sizeof *k);
    k->load_gen = ++g_gen; k->loaded = 1; k->have = FIELDS; k->playing = 1;
    k->band_count = entries;
    arr_free(&g_a[d].bands); arr_make(&g_a[d].bands, (size_t)entries * 3, 1);
    uint8_t *b = g_a[d].bands.p; uint32_t top = 1;
    for (uint32_t i = 0; i < entries; i++) {
        uint32_t s = 0;
        for (int j = 0; j < 3; j++) { b[i * 3 + (uint32_t)j] = (uint8_t)(below(4) ? below(60) : below(127)); s += b[i * 3 + (uint32_t)j]; }
        if (s > top) top = s;
    }
    k->band_norm = top; k->total_ms = entries * 20 / 3;
    k->pos_smp = below(entries * CDJV_SMP_PER_ENTRY); k->elapsed_ms = k->pos_smp * 10ull / 441;
    k->bpm_x100 = 9000 + below(9000); k->pitch_x100 = (int32_t)below(2001) - 1000; k->range = below(2) ? 10 : 100;
    k->master = (uint8_t)below(2); k->sync = (uint8_t)below(2); k->bpm_own_x100 = below(2) ? k->bpm_x100 : 9000 + below(9000); k->level = (uint16_t)below(257); k->quantize = (uint8_t)below(2); k->master_tempo = (uint8_t)below(2);
    memcpy(k->key, "8A", 3); memcpy(k->source, "USB1", 5);
    text_set(&g_a[d].title, T[below(6)]); text_set(&g_a[d].artist, T[below(6)]);
    grid_set(d, k->bpm_x100, below(900), below(4) != 0);
    cues_set(d, below(14));
    phrases_set(d, below(3) ? 1 + below(24) : 0, below(3) ? 0 : below(90));
}
static void state_init(void)
{
    memset(&g_s, 0, sizeof g_s);
    g_s.zoom_q8 = 512; g_s.playhead_q8 = 80; g_s.have = 15;
    memcpy(g_s.fx_name, "ECHO", 5); memcpy(g_s.fx_ch, "CH 2", 5); memcpy(g_s.fx_value, "1/2 BEAT", 9);
    load(0, 9000); load(1, 12000);
}

/* ------------------------------- comparing --------------------------------- */
static struct cdjv_canvas g_inc, g_full;
static uint16_t g_shadow[CDJV_W * CDJV_H];
static void guards_set(struct cdjv_canvas *c) { memset(c->guard0, 0x5a, sizeof c->guard0); memset(c->guard1, 0x5a, sizeof c->guard1); memset(c->guard2, 0x5a, sizeof c->guard2); memset(c->guard3, 0x5a, sizeof c->guard3); }
static int guards_ok(const struct cdjv_canvas *c)
{
    for (int i = 0; i < CDJV_W * 2; i++) if (c->guard0[i] != 0x5a5a || c->guard1[i] != 0x5a5a || c->guard2[i] != 0x5a5a || c->guard3[i] != 0x5a5a) return 0;
    return 1;
}
static int differ_own(const uint16_t *a, const uint16_t *b) { int top = g_s.layout == CDJV_DJ ? CDJV_DJ_Y * CDJV_W : 0, end = g_s.layout == CDJV_TOP ? CDJV_TOP_H - (g_s.extra & CDJV_X_LESS ? CDJV_LESS_H : 0) : CDJV_H, at = -1; for (int i = top; i < CDJV_W * end && at < 0; i++) if (a[i] != b[i]) at = i; return at; }       /* in the rows that are ours in this layout */
static void full(const struct cdjv_state *s, struct cdjv_canvas *c, int fill)
{
    memset(c, fill, sizeof *c); guards_set(c); cdjv_reset(c); cdjv_draw(s, c);
}
static int apply(const struct cdjv_canvas *c, uint16_t *to, uint32_t skip)            /* -> 0 = a rectangle leaves the screen */
{
    if (c->nrects > CDJV_MAX_RECTS) return 0;
    for (uint32_t i = 0; i < c->nrects; i++) {
        struct cdjv_rect r = c->rect[i];
        if (r.x < 0 || r.y < 0 || r.w <= 0 || r.h <= 0 || r.x + r.w > CDJV_W || r.y + r.h > CDJV_H) return 0;
        if (i == skip) continue;
        for (int y = r.y; y < r.y + r.h; y++) memcpy(to + y * CDJV_W + r.x, c->px + y * CDJV_W + r.x, (size_t)r.w * 2);
    }
    return 1;
}
static int differ(const uint16_t *a, const uint16_t *b) { for (int i = 0; i < CDJV_W * CDJV_H; i++) if (a[i] != b[i]) return i; return -1; }

/* ---------------------------------- play ----------------------------------- */
enum { OP_PLAY, OP_JUMP, OP_REVERSE, OP_ZOOM, OP_LOAD, OP_FIELDS, OP_CUES, OP_GRID, OP_LOOP, OP_HEAD, OP_LAYOUT, OP_PITCH, OP_STILL, OP_NOTE, OP_FX, OP_SLIP, OP_PAUSE, OP_QUICK, NOP };
static uint8_t g_whole[300 * 6];           /* the player's own whole song */
static const char *const OPN[NOP] = { "play", "jump", "reverse", "zoom", "load", "fields", "cues", "grid", "loop", "playhead", "layout", "pitch", "nothing", "readout", "fx", "slip", "pause", "quick" };
static void move(int d, int64_t by)
{
    struct cdjv_deck *k = &g_s.deck[d];
    int64_t p = (int64_t)k->pos_smp + by, end = (int64_t)k->band_count * CDJV_SMP_PER_ENTRY + 5000;
    k->pos_smp = (uint32_t)(p < 0 ? 0 : p > end ? end : p); k->elapsed_ms = (uint32_t)(k->pos_smp * 10ull / 441);
}
static void quick_set(void)                                      /* any number of settings, names of any length */
{
    struct cdjv_quick *q = &g_s.quick;
    memset(q, 0, sizeof *q); q->n = (uint8_t)(below(3) ? 1 + below(CDJV_QUICK) : 0); q->at = (uint8_t)below(CDJV_QUICK + 1);
    for (int i = 0; i < q->n; i++) {
        q->row[i].kind = (uint8_t)below(3);
        for (unsigned j = 0, n = below(sizeof q->row[i].label); j < n; j++) q->row[i].label[j] = (char)('A' + below(26));
        for (unsigned j = 0, n = below(sizeof q->row[i].value); j < n; j++) q->row[i].value[j] = (char)('A' + below(26));
    }
}
static int step(void)
{
    int d = (int)below(2), op = below(100) < 70 ? OP_PLAY : below(6) ? (int)below(NOP) : OP_LAYOUT;
    struct cdjv_deck *k = &g_s.deck[d];
    switch (op) {
    case OP_PLAY:
        for (int i = 0; i < 2; i++) {
            if (!g_s.deck[i].playing && g_s.deck[i].loaded && !below(20)) g_s.deck[i].playing = 1;
            if (!g_s.deck[i].playing) continue;
            move(i, 1600 + below(1600));
            if (g_s.deck[i].pos_smp >= g_s.deck[i].band_count * CDJV_SMP_PER_ENTRY) { g_s.deck[i].pos_smp = 0; move(i, below(g_s.deck[i].band_count * CDJV_SMP_PER_ENTRY + 1)); }    /* from the end to anywhere */
        }
        break;
    case OP_JUMP: move(d, (int64_t)below(4000000) - 2000000); break;
    case OP_REVERSE: move(d, -(int64_t)below(60000)); break;
    case OP_ZOOM: g_s.zoom_q8 = (uint16_t)(below(6) ? 64u << below(8) : rnd()); g_s.whole = !below(4); break;
    case OP_LOAD:
        if (k->loaded && below(3)) {                            /* another track of the same length and peak, at the same place */
            struct cdjv_deck old = *k;
            load(d, old.band_count); k->band_norm = old.band_norm; k->pos_smp = old.pos_smp; k->elapsed_ms = old.elapsed_ms; k->pitch_x100 = old.pitch_x100;
        } else if (below(5)) load(d, 1 + below(20000)); else memset(k, 0, sizeof *k);
        break;
    case OP_FIELDS: if (below(2)) k->have ^= 1u << below(NFIELD + 1); else k->have = below(3) ? FIELDS : rnd(); break;
    case OP_CUES:
        if (k->loaded) cues_set(d, below(60));
        if (below(2)) { static const char *const W[] = { "", "MIX", "CUT", "START", "IN" }; memset(k->plan, 0, sizeof k->plan); strcpy(k->plan, W[below(5)]); k->plan_smp = below(6) ? k->pos_smp + below(600000) - 200000 : rnd(); }      /* Automix's mark */
        break;
    case OP_GRID: if (k->loaded) grid_set(d, 6000 + below(14000), below(2000), (int)below(2)); if (k->loaded && !below(3)) phrases_set(d, below(40), below(300)); break;
    case OP_LOOP: k->loop_active = (uint8_t)below(2); k->loop_in_smp = k->pos_smp - below(30000); k->loop_out_smp = k->loop_in_smp + below(200000); k->loop_beats_x32 = 1u << below(12); break;
    case OP_HEAD: g_s.playhead_q8 = (uint16_t)below(300); break;
    case OP_LAYOUT: g_s.ahead = !below(3); if (below(2)) g_s.layout = (uint8_t)below(6); g_s.show ^= below(2) != 0; g_s.active = (uint8_t)below(3); g_s.extra = (uint8_t)((below(3) ? below(256) : 0) | (below(4) ? 0 : CDJV_X_LESS)); g_s.key_fits = (uint8_t)below(2); g_s.show_elapsed = (uint8_t)below(4); g_s.autoplay = (uint8_t)below(2); g_s.deck[0].blue = g_s.deck[1].blue = !below(3); break;
    case OP_PITCH: k->pitch_x100 = (int32_t)below(3201) - 1600; k->bpm_x100 = below(2) ? g_s.deck[1 - d].bpm_x100 : 6000 + below(14000); break;
    case OP_NOTE:
        for (unsigned i = 0; i < sizeof g_s.readout; i++) g_s.readout[i] = (char)(below(5) ? 'A' + (int)below(26) : 0);
        for (unsigned i = 0; i < sizeof k->msg; i++) k->msg[i] = (char)(below(9) ? 'A' + (int)below(26) : 0);
        if (below(3)) k->msg[0] = 0;
        k->msg_bad = (uint8_t)below(2); g_s.readout_deck = (uint8_t)below(5);
        break;
    case OP_FX: g_s.have = below(128); snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "%s", (const char *const[]){ "", "FILTER", "DUB ECHO", "WWWWWWWWWWWWWWW" }[below(4)]); g_s.set_s = below(3) ? g_s.set_s + 1 : below(9000); g_s.set_len_s = below(2) ? 0 : below(7200); g_s.rec_s = below(12000); g_s.fx_on = (uint8_t)below(2); break;
    case OP_SLIP: k->slipping = (uint8_t)below(2); k->slip_smp = k->pos_smp + below(90000); k->slip_armed = (uint8_t)below(2); k->reverse = (uint8_t)below(2); k->stems_off = (uint8_t)(below(2) ? 0 : below(16)); break;
    case OP_PAUSE: k->playing ^= 1; break;
    case OP_QUICK: quick_set(); break;
    }
    for (int i = 0; i < 2; i++)                                 /* the arrays live only during a call */
        if (g_s.deck[i].loaded && !below(8)) {
            arr_move(&g_a[i].bands, (size_t)g_s.deck[i].band_count * 3); arr_move(&g_a[i].beats, g_s.deck[i].nbeats * sizeof(struct cdjv_beat));
            arr_move(&g_a[i].cues, g_s.deck[i].ncues * sizeof(struct cdjv_cue)); relink(i);
        }
    return op;
}
static int g_fine; static void sm_set(void);                      /* cdjview_smooth.h */
static void test_incremental(uint32_t seed, int frames)
{
    int op = OP_LOAD, bad = -1, badr = -1, inb = 1, n; uint32_t seen = 0, most = 0, in_layout[6] = { 0 }, switches = 0, shows = 0; uint64_t extras[2] = { 0, 0 }, play_new = 0, plays = 0;
    g_rng = seed; state_init();
    memset(&g_inc, 0x33, sizeof g_inc); guards_set(&g_inc); cdjv_reset(&g_inc);
    memset(g_shadow, 0x77, sizeof g_shadow);
    for (n = 0; n < frames && bad < 0 && badr < 0 && inb; n++) {
        int was = g_s.layout, deck = g_s.show;
        if (n) op = step();
        in_layout[g_s.layout]++; switches += was != g_s.layout; shows += was == CDJV_SINGLE && g_s.layout == CDJV_SINGLE && deck != g_s.show; extras[g_s.extra >> 6 & 1] |= 1ull << (g_s.extra & 63);
        seen |= 1u << op;
        if (g_fine) sm_set();
        cdjv_draw(&g_s, &g_inc);
        if (op == OP_PLAY && (g_s.zoom_q8 >= 256 || g_s.whole)) { play_new += g_inc.px_new; plays++; }
        if (g_inc.nrects > most) most = g_inc.nrects;
        inb = apply(&g_inc, g_shadow, 999);
        full(&g_s, &g_full, n & 1 ? 0xff : 0xa5);
        bad = differ_own(g_inc.px, g_full.px); badr = differ_own(g_shadow, g_inc.px);
    }
    if (bad >= 0) printf("INFO first difference after '%s', frame %d, at x %d y %d: %04x, full redraw %04x\n", OPN[op], n - 1, bad % CDJV_W, bad / CDJV_W, g_inc.px[bad], g_full.px[bad]);
    if (badr >= 0) printf("INFO screen copy differs after '%s', frame %d, at x %d y %d\n", OPN[op], n - 1, badr % CDJV_W, badr / CDJV_W);
    check(bad < 0, "seed %u: %d frames (%u DOUBLE, %u SINGLE, %u STACKED, %u VERTICAL, %u switches), incremental = full redraw", seed, n, in_layout[0], in_layout[1], in_layout[2], in_layout[3], switches);
    if (frames >= 400) check(switches && shows && in_layout[0] > 20 && in_layout[1] > 20 && in_layout[2] > 20 && in_layout[3] > 20, "seed %u: all four layouts, the switch between them and to the other deck were compared, with %d of the 256 mixes of extras", seed, __builtin_popcountll(extras[0]) + __builtin_popcountll(extras[1]));
    check(badr < 0 && inb, "seed %u: the listed rectangles alone give the same screen (at most %u in a frame)", seed, most);
    check(guards_ok(&g_inc) && guards_ok(&g_full), "seed %u: nothing written outside the canvas", seed);
    if (frames >= 400) check(seen == (1u << NOP) - 1, "seed %u: every kind of change came up", seed);
    check(plays && play_new / plays < 2 * 12 * (CDJV_EXT_MAX + CDJV_THIN_MAX), "seed %u: playing paints %llu new waveform pixels a frame, not whole lanes", seed, (unsigned long long)(plays ? play_new / plays : 0));
}

/* More changed parts than the list can hold must mean a whole copy, not missing pixels. */
static void test_rect_overflow(void)
{
    static const struct cdjv_rect MARK = { 17, 23, 31, 9 };
    for (int kind = 0; kind < 2; kind++) {
        struct cdjv_canvas c; memset(&c, 0, sizeof c); cdjv_reset(&c);
        int good = 1;
        if (!kind) {
            cdjv_changed(&c, MARK);
            good &= c.nrects == 1 && !memcmp(&c.rect[0], &MARK, sizeof MARK);
        }
        for (int i = 0; i < CDJV_MAX_RECTS + 7; i++) {
            cdjv_changed(&c, (struct cdjv_rect){ (int16_t)(i & 3), (int16_t)(i * 7), 1, 1 });
            good &= c.nrects <= CDJV_MAX_RECTS;
        }
        const struct cdjv_rect whole = { 0, 0, CDJV_W, CDJV_H };
        good &= c.nrects == 1 && !memcmp(&c.rect[0], &whole, sizeof whole);
        cdjv_changed(&c, MARK);
        good &= c.nrects == 1 && !memcmp(&c.rect[0], &whole, sizeof whole);
        check(good, kind ? "rectangle overflow becomes one whole copy, never a truncated list" : "a real whole-picture rectangle stays one copy");
    }
    g_rng = 73; state_init();
    memset(&g_inc, 0, sizeof g_inc); cdjv_reset(&g_inc); cdjv_draw(&g_s, &g_inc); memcpy(g_shadow, g_inc.px, sizeof g_shadow);
    g_inc.nrects = CDJV_MAX_RECTS; cdjv_changed(&g_inc, (struct cdjv_rect){ 17, 23, 31, 9 });
    apply(&g_inc, g_shadow, 999); full(&g_s, &g_full, 0xa5);
    check(g_inc.nrects == 1 && differ(g_shadow, g_inc.px) < 0 && differ(g_inc.px, g_full.px) < 0 && guards_ok(&g_inc),
            "an overflowing frame hands on its whole, valid canvas: shadow = incremental = full redraw");
}

/* The comparisons above must be able to fail. Each fault is one a real bug would leave behind. */
static void test_faults(void)
{
    g_rng = 77; state_init(); g_s.deck[0].playing = g_s.deck[1].playing = 1;
    for (int fault = 0; fault < 6; fault++) {
        state_init(); g_s.extra = CDJV_X_OTHER; g_s.deck[0].pos_smp = g_s.deck[1].pos_smp = 500000; g_s.deck[0].total_ms = g_s.deck[1].total_ms = 600000;      /* far from the end: its title bar changes by itself */
        memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc); memcpy(g_shadow, g_inc.px, sizeof g_shadow);
        static const char *const WHAT[] = { "none (control)", "the waveform ring is one column out", "new analysis under an old load number", "one changed rectangle is not listed", "a piece is drawn from a stale record", "the other deck's thin lane is one column out" };
        uint32_t skip = 999;
        if (fault == 1) {
            uint16_t *r = lane_store(&g_inc, 0, 0, CDJV_LANE_W); int w = CDJV_LANE_W;
            for (int y = 0; y < CDJV_EXT_MAX; y++) memmove(r + y * w + 1, r + y * w, (size_t)(w - 1) * 2);
        }
        if (fault == 5) {
            uint16_t *r = lane_store(&g_inc, 1, 1, CDJV_LANE_W); int w = CDJV_LANE_W;
            for (int y = 0; y < CDJV_THIN_MAX; y++) memmove(r + y * w + 1, r + y * w, (size_t)(w - 1) * 2);
        }
        if (fault == 2) { uint8_t *b = g_a[0].bands.p; for (uint32_t i = 0; i < 9000 * 3; i++) b[i] = (uint8_t)(b[i] / 2); }
        for (int i = 0; i < 2; i++) move(i, 2205);
        if (fault == 4) { for (int y = 8; y < 30; y++) for (int x = 50; x < 90; x++) g_inc.px[y * CDJV_W + x] = 0x1234; }
        cdjv_draw(&g_s, &g_inc);
        if (fault == 3) skip = 0;
        apply(&g_inc, g_shadow, skip);
        full(&g_s, &g_full, 0xa5);
        int a = differ(g_inc.px, g_full.px), b = differ(g_shadow, g_inc.px), found = a >= 0 || b >= 0;
        check(found == (fault != 0), "deliberate fault, %s: the comparison %s", WHAT[fault], found ? "notices" : "agrees");
    }
}

/* The playhead column and the position move by the same amount: the waveform stays, the line does not. */
static void test_together(void)
{
    g_rng = 31; state_init(); g_s.extra = CDJV_X_OTHER;
    for (int d = 0; d < 2; d++) { g_s.deck[d].pitch_x100 = 0; g_s.deck[d].pos_smp = 588000; }
    memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc);
    int head = (CDJV_LANE_W - 1) * 80 / 256, next = (CDJV_LANE_W - 1) * 90 / 256;
    g_s.playhead_q8 = 90;
    for (int d = 0; d < 2; d++) g_s.deck[d].pos_smp += (uint32_t)(next - head) * 588;       /* 2 entries a column */
    cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5);
    int line = 1;
    for (int d = 0; d < 2; d++)
        for (int y = LANES + 30; y < DATA - 20; y += 70) if (g_inc.px[y * CDJV_W + CDJV_PANE_X(d) + next] != T_HEAD || g_inc.px[y * CDJV_W + CDJV_PANE_X(d) + next - 1] != T_BG) line = 0;      /* the first: the thin lane */
    check(!g_inc.px_new && line && differ(g_inc.px, g_full.px) < 0, "playhead and position move together: no new waveform, the line is redrawn at its new column");
}

/* Whose waveform is where: another track on one deck may only change the places that show that deck. */
static void test_places(void)
{
    int ok = 1;
    for (int n = 0; n < 16; n++) {
        int layout = n & 1, d = n >> 1 & 1, show = n >> 2 & 1, bare = n >> 3 & 1, top = bare ? LANES : OWN; uint32_t own = 0, thin = 0, wrong = 0;
        g_rng = 12; state_init(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)show; g_s.extra = (bare ? 0 : CDJV_X_OTHER) | CDJV_X_METER;
        for (int i = 0; i < 2; i++) { g_s.deck[i].pos_smp = 1000000; g_s.deck[i].elapsed_ms = 22675; }
        full(&g_s, &g_full, 0); memcpy(g_shadow, g_full.px, sizeof g_shadow);
        uint8_t *b = g_a[d].bands.p; for (uint32_t i = 0; i < g_s.deck[d].band_count * 3; i++) b[i] /= 3;
        g_s.deck[d].load_gen = ++g_gen; full(&g_s, &g_full, 0);
        for (int y = 0; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) {
            if (g_shadow[y * CDJV_W + x] == g_full.px[y * CDJV_W + x]) continue;
            int mine = layout ? show == d : (x >= 400) == d;
            if (mine && y >= top) own++; else if (!mine && !bare && y >= LANES && y < OWN) thin++; else wrong++;
        }
        if (wrong || !own != (layout && show != d) || !thin != (bare || (layout && show == d))) ok = 0;
    }
    check(ok, "a deck's waveform is in its own pane, and with OTHER DECK thin on top of the other one, nowhere else");
}

/* ------------------------------ unknown fields ------------------------------ */
static void sample(void)                                        /* every field known, on, and visible */
{
    g_rng = 5; state_init();
    for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &g_s.deck[d];
        g_s.zoom_q8 = 512;
        k->pos_smp = 22050 * 20; k->elapsed_ms = 10000; k->pitch_x100 = 250; k->bpm_x100 = 12800; k->bpm_own_x100 = 12500; k->level = 200; k->range = 10; k->master = k->sync = k->quantize = k->master_tempo = 1;
        grid_set(d, 12800, 0, 1);
        text_set(&g_a[d].title, "Title"); text_set(&g_a[d].artist, "Artist");
        k->loop_active = k->slipping = 1; k->loop_in_smp = k->pos_smp - 4000; k->loop_out_smp = k->pos_smp + 40000; k->loop_beats_x32 = 64; k->slip_smp = k->pos_smp + 60000;
        cues_set(d, 3); phrases_set(d, 3, 0);
        struct cdjv_cue *q = g_a[d].cues.p;
        for (int i = 0; i < 3; i++) { memset(&q[i], 0, sizeof q[i]); q[i].kind = (uint8_t)i; q[i].smp = k->pos_smp + 20000u * (uint32_t)(i + 1); q[i].rgb[0] = 200; q[i].rgb[2] = 250; memcpy(q[i].name, "NAME", 5); }
        relink(d);
    }
    g_s.fx_on = 1; g_s.extra = X_EVERY; g_s.key_fits = 1;
}
static void scramble(struct cdjv_deck *k, uint32_t bit, int v)
{
    uint32_t r = v == 0 ? 0 : rnd();
    switch (bit) {
    case CDJV_POS: k->pos_smp = r; break;
    case CDJV_ELAPSED: k->elapsed_ms = r; break;
    case CDJV_TOTAL: k->total_ms = r; break;
    case CDJV_BPM: k->bpm_x100 = r; break;
    case CDJV_PITCH: k->pitch_x100 = (int32_t)r; break;
    case CDJV_RANGE: k->range = (uint8_t)r; break;
    case CDJV_SOURCE: memset(k->source, v ? 'X' : 0, sizeof k->source); break;
    case CDJV_KEY: memset(k->key, v ? 'X' : 0, sizeof k->key); break;
    case CDJV_TITLE: k->title = NULL; break;
    case CDJV_ARTIST: k->artist = NULL; break;
    case CDJV_GRID: k->beats = NULL; k->nbeats = r; break;
    case CDJV_WAVE: k->bands = NULL; k->band_count = r; k->band_norm = r >> 8; break;
    case CDJV_PLAY: k->playing = (uint8_t)v; break;
    case CDJV_SLIP: k->slipping = (uint8_t)v; k->slip_smp = r; break;
    case CDJV_LOOP: k->loop_active = (uint8_t)v; break;
    case CDJV_LOOP_PTS: k->loop_in_smp = r; k->loop_out_smp = r ? r + 99999 : 0; break;
    case CDJV_LOOP_BEATS: k->loop_beats_x32 = r; break;
    case CDJV_MASTER: k->master = (uint8_t)v; break;
    case CDJV_SYNC: k->sync = (uint8_t)v; break;
    case CDJV_QUANTIZE: k->quantize = (uint8_t)v; break;
    case CDJV_MTEMPO: k->master_tempo = (uint8_t)v; break;
    case CDJV_MIX: k->level = (uint16_t)r; k->low = k->mid = k->high = (uint8_t)r; break;
    case CDJV_BPM_OWN: k->bpm_own_x100 = r; break;
    case CDJV_PHRASES: k->phrases = NULL; k->nphrases = r; k->phrase_end = r; break;
    case CDJV_MSG: memset(k->msg, v ? 'W' : 0, sizeof k->msg); k->msg_bad = (uint8_t)v; break;           /* full, without a NUL */
    }
}
static void scramble_cues(int d, uint32_t bit, int v)
{
    struct cdjv_cue *q = g_a[d].cues.p;
    uint32_t r = v ? rnd() : 0;
    if (bit == CDJV_HOT) q[0].smp = r;
    if (bit == CDJV_CUE) q[1].smp = r;
    if (bit == CDJV_MEM) q[2].smp = r;
    if (bit == CDJV_HOT_NAME) memset(q[0].name, v ? 'Q' : 0, sizeof q[0].name);
    if (bit == CDJV_HOT_COLOR) memset(q[0].rgb, (int)(r & 255), 3);
}
static void test_unknown(void)
{
    static uint16_t known[CDJV_W * CDJV_H], first[CDJV_W * CDJV_H], zero[CDJV_W * CDJV_H];
    static const char *const NAME[NFIELD] = { "position", "elapsed", "total", "BPM", "pitch", "range", "key", "title", "artist", "beat grid", "waveform", "play state", "slip", "loop", "loop points", "loop beats",
                                          "hot cues", "hot cue names", "hot cue colours", "CUE", "memory cues", "master", "sync", "quantize", "master tempo", "source", "player's text", "mixer", "own BPM", "phrases" };
    for (int b = 0; b < NFIELD; b++) {
        int same = 1, not_known = 1, not_zero = 1; uint32_t bit = 1u << b;
        for (int layout = 0; layout < 5; layout++)              /* 2: SINGLE with the other deck in the pane, this one in the box; 3, 4: STACKED, VERTICAL */
            for (int d = 0; d < 2; d++) {
                sample(); g_s.layout = (uint8_t)(layout > 2 ? layout - 1 : layout > 0); g_s.show = (uint8_t)(layout == 2 ? 1 - d : d);
                if (bit == CDJV_MSG) memcpy(g_s.deck[d].msg, "SYNC ON", 8);
                if (bit == CDJV_SYNC) g_s.deck[d].master = 0;              /* the master says MASTER in the place of SYNC */
                full(&g_s, &g_full, 0xa5); memcpy(known, g_full.px, sizeof known);
                struct cdjv_state keep = g_s;
                if (bit != CDJV_TITLE && bit != CDJV_ARTIST && bit != CDJV_GRID && bit != CDJV_WAVE && bit != CDJV_PHRASES) scramble(&g_s.deck[d], bit, 0);
                scramble_cues(d, bit, 0);
                full(&g_s, &g_full, 0xa5); memcpy(zero, g_full.px, sizeof zero);            /* known, and 0 */
                g_s = keep; g_s.deck[d].have &= ~bit;
                for (int v = 0; v < 4; v++) {
                    scramble(&g_s.deck[d], bit, v); scramble_cues(d, bit, v);
                    full(&g_s, &g_full, 0xa5);
                    if (!v) memcpy(first, g_full.px, sizeof first); else if (differ(first, g_full.px) >= 0) same = 0;
                }
                if (layout == 2 || (layout == 4 && bit == CDJV_HOT_NAME)) continue;        /* the box has only some of the fields: test_single; upright there is no room for names */
                if (differ(first, known) < 0) not_known = 0;
                /* on/off fields, a name, colour or key of nothing, and 0 BPM may look like "not there" */
                if ((bit & (CDJV_POS | CDJV_ELAPSED | CDJV_PITCH)) && differ(first, zero) < 0) not_zero = 0;
            }
        check(same && not_known && not_zero, "%s unknown: the value makes no difference, and it looks neither known nor 0", NAME[b]);
    }
    sample(); g_s.have = 63; g_s.set_s = 100; g_s.rec_s = 50; full(&g_s, &g_full, 0); memcpy(known, g_full.px, sizeof known);
    int ok = 1;
    for (int b = 0; b < 6; b++) {
        sample(); g_s.have = 63u & ~(1u << b); g_s.set_s = 100; g_s.rec_s = 50; full(&g_s, &g_full, 0); memcpy(first, g_full.px, sizeof first);
        if (b == 0) memset(g_s.fx_name, 'Z', sizeof g_s.fx_name);
        if (b == 1) g_s.fx_on = 0;
        if (b == 2) memset(g_s.fx_ch, 'Z', sizeof g_s.fx_ch);
        if (b == 3) memset(g_s.fx_value, 'Z', sizeof g_s.fx_value);
        if (b == 4) g_s.set_s = 7777, g_s.set_len_s = 99;
        if (b == 5) g_s.rec_s = 7777;
        full(&g_s, &g_full, 0);
        if (differ(first, g_full.px) >= 0 || differ(first, known) < 0) ok = 0;
    }
    check(ok, "Beat FX, set clock and recording: each can be missing on its own");
}

/* what a deck does, beside the artist; a readout in the bottom line, with its deck's name */
static void test_signs(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int ok = 1, in = 1;
    for (int layout = 0; layout < 4; layout++)
        for (int i = 0; i < 6; i++) {
            sample(); g_s.layout = (uint8_t)layout; struct cdjv_deck *k = &g_s.deck[0]; k->loop_active = k->slipping = 0;
            if (i == 1) k->slip_armed = 1;
            full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
            if (i == 0) k->slip_armed = 1;
            if (i == 1) k->slipping = 1;
            if (i == 2) k->reverse = 1;
            if (i == 3) k->stems_off = 1;
            if (i == 4) k->stems_off = 7;
            if (i == 5) memcpy(g_s.readout, "JUMP +16", 9), g_s.readout_deck = 1;
            full(&g_s, &g_full, 0); memcpy(b, g_full.px, sizeof b);
            ok &= differ(a, b) >= 0;
            for (int p = 0; p < CDJV_W * CDJV_H; p++) {
                int x = p % CDJV_W, y = p / CDJV_W;
                if (a[p] == b[p]) continue;
                if (i == 5 ? y < CDJV_H - 22 : y > 42 && i != 1) in = 0;          /* slipping also shows its place in the waveform */
                if ((layout == CDJV_DOUBLE || layout == CDJV_VERTICAL) && i < 5 && y <= 42 && x >= CDJV_LANE_W + 8) in = 0;
            }
        }
    check(ok && in, "SLIP armed, slipping, reverse, muted stems and a readout: each shows, in its own place only");
    int white = 1, amber = 1, plain = 1, framed = 1; static const char *const FROM[] = { "USB1", "FROM MEMORY", "USB1 IS BACK", "RESCUE", "USB1 NOT PROTECTED" };       /* the song is in memory: a sign in the title's second line */
    for (int layout = 0; layout < 4; layout++) for (int i = 0; i < 5; i++) {
        int n[2] = { 0, 0 }; sample(); g_s.layout = (uint8_t)layout; struct cdjv_deck *k = &g_s.deck[0]; k->loop_active = k->slipping = 0; k->have |= CDJV_SOURCE; k->have &= ~(uint32_t)CDJV_MSG; strcpy(k->source, FROM[i]); full(&g_s, &g_full, 0);
        for (int y = 23; y < 40; y++) for (int x = 40; x < 140; x++) { n[0] += g_full.px[y * CDJV_W + x] == T_TEXT; n[1] += g_full.px[y * CDJV_W + x] == T_WARN; }
        if (i == 0 && (n[0] > 60 || n[1])) plain = 0;
        if ((i == 1 || i == 2) && n[0] < 120) white = 0;
        if (i == 3 && n[1] < 400) amber = 0;
        if (i == 4 && (n[1] < 120 || n[1] > 700)) framed = 0;
        if (i > 2) printf("INFO %s, layout %d: %d amber\n", FROM[i], layout, n[1]);
    }
    check(plain && white && amber, "USB1 is small text; in memory it is a sign with a white outline, RESCUE one filled amber, in every layout");
    check(framed, "NOT PROTECTED is a sign with an amber outline, in every layout");
    /* a frame that is whole has two amber columns, its sides: also in a cell where a loop, slip, stems and the song's own BPM want the room, and red at the song's end */
    static const char *const SIGN[] = { "USB1 NOT PROTECTED", "STICK OUT 1:40 LEFT", "STICK OUT 9:59 LEFT", "STICK OUT", "USB1 IS BACK" }; static const int DISK[] = { -1, 201, 201, 201, 202 }; int closed = 1, apart = 1; static const int WIDE[] = { CDJV_LANE_W, CDJV_WIDE_W, 330, 330 };       /* where the first deck's title line ends */
    for (int layout = 0; layout < 4; layout++) for (int full_ = 0; full_ < 2; full_++) for (int i = 0; i < 5; i++) {
        sample(); g_s.layout = (uint8_t)layout; struct cdjv_deck *k = &g_s.deck[0]; k->have |= CDJV_SOURCE; k->have &= ~(uint32_t)CDJV_MSG; strcpy(k->source, SIGN[i]); k->disk = DISK[i];
        k->loop_active = k->slipping = 0; if (full_) { k->have |= CDJV_BPM_OWN | CDJV_LOOP | CDJV_LOOP_BEATS; k->loop_active = 1; k->loop_beats_x32 = 1; k->slip_armed = k->reverse = 1; k->stems_off = 6; k->bpm_own_x100 = 17480; }
        full(&g_s, &g_full, 0); int sides = 0, at[4] = { 0 }, w = WIDE[layout]; const uint16_t c = i < 4 ? T_WARN : T_TEXT;
        for (int x = 0; x < w; x++) { int n = 0; for (int y = 21; y < 40; y++) n += g_full.px[y * CDJV_W + x] == c; if (n >= 14 && (!sides || x > at[(sides - 1) & 3] + 1)) at[sides++ & 3] = x; }
        if (sides < 2 || (i < 4 && sides != 2)) closed = 0;
        if (sides >= 2 && at[1] - at[0] < 30) { apart = 0; printf("INFO %s, layout %d: %d wide\n", SIGN[i], layout, at[1] - at[0]); }
        if (sides < 2 || (i < 4 && sides != 2)) printf("INFO %s, layout %d, %s: %d sides at %d %d\n", SIGN[i], layout, full_ ? "with all the others" : "alone", sides, at[0], at[1]);
    }
    check(closed && apart, "NOT PROTECTED and STICK OUT 1:40 LEFT: the whole sign, in every layout, also when a loop, slip, stems and the song's own BPM stand in its line");
    int fills = 1, last_ = -1, dark = 0; for (int i = 0; i < 6; i++) {          /* the small disk before it: more of it is light the more of the song is here; amber when the stick is out */
        static const int IS[] = { 1, 40, 80, 100, 200, 0 }; sample(); g_s.layout = 0; struct cdjv_deck *k = &g_s.deck[0]; k->have |= CDJV_SOURCE; k->have &= ~(uint32_t)CDJV_MSG; strcpy(k->source, "USB1"); k->disk = IS[i]; full(&g_s, &g_full, 0);
        int n[2] = { 0, 0 }; for (int y = 24; y < 41; y++) for (int x = 54; x < 74; x++) { n[0] += g_full.px[y * CDJV_W + x] == T_TEXT; n[1] += g_full.px[y * CDJV_W + x] == T_WARN; }
        if (i < 4 && (n[0] <= last_ || n[1])) fills = 0; if (i == 4 && (n[1] < 50 || n[0])) fills = 0; last_ = n[0]; if (i == 5) dark = n[1]; printf("INFO disk %d: %d light, %d amber\n", IS[i], n[0], n[1]);
    }
    check(fills && !dark, "the small disk before it fills as the song comes into memory, and is amber while its stick is out");
    sample(); strcpy(g_s.deck[0].source, "USB1 NOT PROTECTED"); g_s.deck[0].disk = -1; g_s.deck[0].loop_active = 1; g_s.deck[0].loop_beats_x32 = 1; g_s.deck[0].slip_armed = g_s.deck[0].reverse = 1; g_s.deck[0].stems_off = 6;
    memset(g_s.readout, 'W', sizeof g_s.readout); g_s.readout_deck = 3; g_s.have = 63; g_s.set_s = 35999; g_s.rec_s = 35999;
    full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a); full(&g_s, &g_full, 0x5a);
    check(differ(a, g_full.px) < 0, "all of them at once, and the longest readout: still a whole picture");
}

/* ---------------------------- the phase meter -------------------------------- */
static void phase_state(void)
{
    sample(); g_s.extra = X_EVERY & ~CDJV_X_STEP;
    for (int d = 0; d < 2; d++) { grid_set(d, 12500, 0, 1); g_s.deck[d].bpm_x100 = 12500; g_s.deck[d].pitch_x100 = 0; g_s.deck[d].master = 0; }
}
static void beats_at(double b0, double b1) { g_s.deck[0].pos_smp = (uint32_t)(b0 * 480 * 44.1 + 0.5); g_s.deck[1].pos_smp = (uint32_t)(b1 * 480 * 44.1 + 0.5); }        /* 125 BPM: 480 ms a beat */
static int pane_x(int d) { return g_s.layout ? CDJV_PANE_X(0) : CDJV_PANE_X(d); }
static int pane_w(void) { return g_s.layout ? CDJV_WIDE_W : CDJV_LANE_W; }
static struct cdjv_rect row_rect(int d) { return (struct cdjv_rect){ (int16_t)pane_x(d), METER, (int16_t)pane_w(), 22 }; }

/* The player's text over a deck: all of the meter's row, nothing else, and also without a track. */
static void test_message(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H];
    int only = 1, whole = 1, empty = 1, colour = 1;
    for (int layout = 0; layout < 2; layout++)
        for (int d = 0; d < 2; d++)
            for (int loaded = 0; loaded < 2; loaded++) {
                sample(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)d;
                struct cdjv_deck *k = &g_s.deck[d];
                if (!loaded) { memset(k, 0, sizeof *k); k->have = CDJV_MSG; }
                full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
                struct cdjv_rect r = row_rect(d);
                memset(k->msg, 'O', sizeof k->msg);                       /* a wide letter, full, without a NUL: the player's own are shorter */
                k->msg_bad = 1; full(&g_s, &g_full, 0); memcpy(b, g_full.px, sizeof b);
                for (int y = 0; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) {
                    int in = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h, i = y * CDJV_W + x;
                    if (!in && a[i] != b[i]) only = 0;
                    if (in && (y == r.y || y == r.y + r.h - 1 || x == r.x || x == r.x + r.w - 1) && b[i] != T_MEM) whole = 0;       /* the edge stays free: the text fits */
                }
                k->msg_bad = 0; full(&g_s, &g_full, 0);
                if (g_full.px[r.y * CDJV_W + r.x] != CDJV_RGB(44, 50, 68)) colour = 0;
                k->msg[0] = 0; full(&g_s, &g_full, 0);
                if (differ(a, g_full.px) >= 0) empty = 0;
            }
    check(only && whole, "a text of the player's: the deck's whole row, nothing outside it, and the longest one fits");
    check(colour, "an error is lit red, anything else is white on a dark row");
    check(empty, "an empty text changes nothing");
}

enum { NUMBER = 12 };                       /* before each row its deck's number */
static int near_to(int a, int b) { return abs(a - b) <= 1; }
/* the meter's row i in deck d's pane: where colour c begins, -1 = nowhere; n: how much of it there is */
static int lit(int d, int i, uint16_t c, int *n)
{
    int first = -1; *n = 0;
    for (int x = 0; x < pane_w() - NUMBER; x++) if (g_full.px[(METER + 5 + 12 * i) * CDJV_W + pane_x(d) + NUMBER + x] == c) { if (first < 0) first = x; ++*n; }
    return first;
}
static struct meter_view meter_at(int d, double b0, double b1)
{
    struct meter_view m; struct cdjv_rect r = row_rect(d);
    beats_at(b0, b1); meter_resolve(&g_s, d, &r, &m);
    return m;
}
static void test_meter(void)
{
    struct meter_view m; int n;
    phase_state(); g_s.layout = CDJV_SINGLE;                    /* a beat is 195 wide: a tenth of it is 20 */
    m = meter_at(0, 16.5, 8.4); int ok = m.beat[0] == 1 && m.beat[1] == 1 && near_to(m.off, 20);
    m = meter_at(1, 16.5, 8.4); ok &= near_to(m.off, -20);
    m = meter_at(0, 16.95, 8.05); ok &= near_to(m.off, -20) && m.beat[0] == 1 && m.beat[1] == 2;      /* it is about to play beat 2 */
    check(ok, "a tenth of a beat ahead: a tenth of a cell to the right, in the other deck's pane as far to the left; late: to the left");
    m = meter_at(0, 16.05, 7.95); ok = near_to(m.off, 20) && m.beat[0] == 4 && m.beat[1] == 4;
    m = meter_at(0, 18.3, 8.3); ok &= !m.off && m.beat[0] == 1 && m.beat[1] == 3;
    for (double b = 4; b < 8; b += 0.01) { m = meter_at(0, b + 1.02, b); if ((m.beat[1] - m.beat[0] + 4) % 4 != 1 || m.off != 4) ok = 0; }
    check(ok, "both rows step together, also just before a beat line; bars two beats apart stay two cells apart");

    int where = 1, colour = 1, dark = 1, none = 1, wrap = 1;
    for (int l = 0; l < 2; l++) for (int d = 0; d < 2; d++) {
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = (uint8_t)d; int cell = (pane_w() - NUMBER) / 4, tenth = (cell + 5) / 10;
        uint16_t own = d ? T_DECK2 : T_DECK1, other = d ? T_DECK1 : T_DECK2;
        beats_at(d ? 17.5 : 18.6, d ? 18.6 : 17.5); full(&g_s, &g_full, 0);          /* this deck is on beat 3, the other on 2, a tenth later in it */
        if (lit(d, 0, other, &n) != cell || n != cell - 2 || lit(d, 1, own, &n) != 2 * cell + tenth || n != cell - 2) where = 0;
        beats_at(d ? 16.5 : 19.6, d ? 19.6 : 16.5); full(&g_s, &g_full, 0);          /* on beat 4: what leaves on the right comes in on the left */
        if (lit(d, 1, own, &n) != 0 || n != cell - 2) wrap = 0;
        g_s.deck[d].master = 1; full(&g_s, &g_full, 0);
        if (lit(d, 1, own, &n) >= 0 || lit(d, 1, T_MASTER, &n) < 0 || lit(d, 0, other, &n) < 0) colour = 0;
        g_s.deck[d].master = 0; g_s.deck[1 - d].playing = 0; full(&g_s, &g_full, 0);
        if (lit(d, 0, other, &n) >= 0 || lit(d, 0, cv_mix(T_BG, other, 90), &n) != 0 || lit(d, 1, own, &n) != 3 * cell) dark = 0;
        for (int w = 0; w < 4; w++) {
            phase_state(); g_s.layout = (uint8_t)l; g_s.show = (uint8_t)d; beats_at(16.5, 17.5); struct cdjv_deck *k = &g_s.deck[d];
            if (w == 0) k->have &= ~(uint32_t)CDJV_GRID;
            if (w == 1) k->have &= ~(uint32_t)CDJV_POS;
            if (w == 2) k->loaded = 0;
            if (w == 3) { struct cdjv_beat *b = g_a[d].beats.p; for (uint32_t i = 0; i < k->nbeats; i++) b[i].in_bar = 0; }
            full(&g_s, &g_full, 0);
            if (lit(d, 1, T_PANEL, &n) != 0 || n != 4 * (cell - 2) || lit(d, 0, other, &n) < 0) none = 0;
        }
    }
    check(where, "on the screen: the other deck's beat above, this deck's below and as far beside it as it is ahead");
    check(wrap, "a beat that leaves the row at one end comes in at the other");
    check(colour, "the tempo master is amber, whichever deck it is");
    check(dark, "a deck that stands: its beat is dark, and nothing is measured against it");
    check(none, "no grid, no position, no track, no downbeats: that row is empty, the other one goes on");

    phase_state(); g_s.layout = CDJV_SINGLE; grid_set(1, 25000, 0, 1); g_s.deck[1].bpm_x100 = 25000;      /* deck 2: 240 ms a beat */
    m = meter_at(0, 17.25 + 0.05, 17.25); ok = m.beat[0] == 3 && m.beat[1] == 2 && near_to(m.off, 20);
    check(ok, "125 against 250 BPM: compared on every half beat, and each row counts its own beats (%d, %d, %d)", m.beat[0], m.beat[1], m.off);
    phase_state(); g_s.layout = CDJV_SINGLE; grid_set(0, 12500, 10000, 1); m = meter_at(0, 19.9, 8.9);       /* the grid starts at beat 20.83 of this scale */
    ok = m.beat[1] != 0; m = meter_at(0, 2, 8); ok &= !m.beat[1] && m.beat[0];
    check(ok, "just before the first beat the grid is continued, far before it there is no beat");

    /* two tracks with other tempos, played at the same one, in time: the beats stay above each other */
    phase_state();
    grid_set(0, 12000, 0, 1); g_s.deck[0].pitch_x100 = 417; grid_set(1, 12500, 0, 1); g_s.deck[0].pos_smp = 8 * 22050; g_s.deck[1].pos_smp = 8 * 21168;
    struct lane_geom g[2]; struct lane_view v[2]; struct cdjv_rect thin = { 4, LANES, CDJV_LANE_W, 62 }, big = { 4, OWN, CDJV_LANE_W, 166 }; int worst = 0, beats = 0;
    lane_geometry(&g[0], &thin, 80, 1); lane_geometry(&g[1], &big, 80, 0);
    lane_resolve(&g_s, 0, &g[0], &v[0]); lane_resolve(&g_s, 1, &g[1], &v[1]);
    for (int x = 0; x < CDJV_LANE_W; x++) {
        if (!v[0].beat[x]) continue;
        int best = 99; beats++;
        for (int i = -20; i <= 20; i++) if (x + i >= 0 && x + i < CDJV_LANE_W && v[1].beat[x + i] && abs(i) < best) best = abs(i);
        if (x > 10 && x < CDJV_LANE_W - 10 && best > worst) worst = best;
    }
    check(beats > 8 && worst <= 1 && v[0].head == v[1].head, "%d beats of a 120 BPM and a 125 BPM track at one tempo line up within %d pixel", beats, worst);
}

/* ------------------------- bars, and the next cue ---------------------------- */
static void lane_at(double beat, struct lane_view *v)           /* deck 1's large lane, 480 ms a beat */
{
    struct lane_geom g; struct cdjv_rect r = { 4, LANES, CDJV_LANE_W, 228 };
    g_s.deck[0].pos_smp = (uint32_t)(beat * 480 * 44.1 + 0.5);
    lane_geometry(&g, &r, 80, 0); lane_resolve(&g_s, 0, &g, v);
}
static void one_cue(double beat) { struct cdjv_cue *q = g_a[0].cues.p; q[0].smp = (uint32_t)(beat * 480 * 44.1 + 0.5); q[1].smp = q[2].smp = 0; }
static void test_bars(void)
{
    static struct lane_view v, w;
    static const struct { double pos; const char *t; } C[] = { { 8, "8.0" }, { 8.01, "8.0" }, { 8.5, "8.0" }, { 9.005, "7.3" }, { 36, "1.0" }, { 39.5, "0.1" }, { 40, "" }, { 41, "" } };
    phase_state(); g_s.deck[0].loop_active = 0; one_cue(40);          /* a loop that ends before the cue has no count: cdjview_more.h */
    int ok = 1;
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        lane_at(C[i].pos, &v);
        if (strcmp(v.next.t, C[i].t)) { ok = 0; printf("INFO %.3f beats: '%s', should be '%s'\n", C[i].pos, v.next.t, C[i].t); }
    }
    check(ok, "bars.beats to the next cue: 8.0 at 32 beats, counts down at every beat, gone at the cue");
    lane_at(8, &v); ok = v.next.kind == CDJV_CUE_HOT && v.next.ch == 'A';
    g_s.deck[0].have &= ~(uint32_t)CDJV_HOT; lane_at(8, &v); ok &= !v.next.t[0];
    g_s.deck[0].have |= CDJV_HOT; g_s.deck[0].have &= ~(uint32_t)CDJV_GRID; lane_at(8, &v); ok &= !v.next.t[0] && !v.nnums;
    g_s.deck[0].have |= CDJV_GRID; one_cue(4000); lane_at(8, &v); ok &= !v.next.t[0];
    check(ok, "no count without a known cue, without a grid, or to a cue outside the grid");

    phase_state(); g_s.deck[0].ncues = 0; ok = 1;
    for (int bar = 0; bar < 10; bar++) {                        /* bar n + 1 starts at beat 4 n */
        int seen = 0;
        lane_at(bar * 4, &v);
        for (int i = 0; i < v.nnums; i++) if (v.num[i].n == bar + 1 && v.num[i].x == v.head + 4) seen = 1;
        ok &= seen;
    }
    check(ok, "bar numbers: bar 1 at the first beat, then one every four beats, right of the bar's line");
    struct cdjv_beat *b = g_a[0].beats.p; b[6].in_bar = 1;      /* an extra downbeat: the grid is followed, not assumed to be 4/4 */
    lane_at(8, &v); ok = 0;
    for (int i = 0; i < v.nnums; i++) if (v.num[i].n == 4 && v.num[i].x == v.head + 4) ok = 1;
    for (uint32_t i = 0; i < g_s.deck[0].nbeats; i++) b[i].in_bar = 0;
    lane_at(8, &v);
    check(ok && !v.nnums, "bars are counted from the grid's downbeats; a grid without them has no numbers");

    /* letters, names and numbers: no overlap, and no jumping while the track scrolls */
    phase_state(); g_rng = 99; int apart = 1, still = 1; uint32_t seen = 0;
    for (int round = 0; round < 60; round++) {
        g_s.deck[0].pos_smp = 400000; cues_set(0, 14); g_s.zoom_q8 = (uint16_t)(128u << below(5));
        double at = 18.5 + below(9);
        for (int f = 0; f < 6; f++, at += 0.1) {
            int lo[64], hi[64], n = 0;
            w = v; lane_at(at, &v);
            for (int i = 0; i < v.nmarks; i++) if (v.mark[i].kind == CDJV_CUE_HOT && v.mark[i].lab != -32768) { lo[n] = v.mark[i].lab; hi[n++] = v.mark[i].lab + 16 + (v.mark[i].name[0] ? 4 + cv_text_w(v.mark[i].name, T_S) : 0); }
            for (int i = 0; i < v.nnums; i++) { char t[12]; put_num(t, v.num[i].n, 1); lo[n] = v.num[i].x; hi[n++] = v.num[i].x + cv_text_w(t, T_S); }
            for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) if (lo[i] < hi[j] && lo[j] < hi[i]) apart = 0;
            seen += (uint32_t)n;
            for (int i = 0; f && i < v.nnums; i++) for (int j = 0; j < w.nnums; j++)
                if (v.num[i].n == w.num[j].n && v.num[i].x + v.first != w.num[j].x + w.first) still = 0;
            for (int i = 0; f && i < v.nmarks; i++) for (int j = 0; j < w.nmarks; j++)
                if (v.mark[i].kind == CDJV_CUE_HOT && w.mark[j].kind == CDJV_CUE_HOT && v.mark[i].x + v.first == w.mark[j].x + w.first && v.mark[i].ch == w.mark[j].ch && v.mark[i].c == w.mark[j].c
                    && v.mark[i].lab + v.first != w.mark[j].lab + w.first && v.mark[i].lab != -32768) still = 0;
        }
    }
    check(apart && still && seen > 1000, "%u letters, names and bar numbers: none overlap, none move against the track", seen);
}

/* ----------------------------------- text ----------------------------------- */
static void test_text(void)
{
    char o[72];
    struct { const char *in, *out; int shown; } T[] = {
        { "Bj\xc3\xb6rn \xc5\xa0imi\xc4\x87", "Bjorn Simic", 1 }, { "Zoe\xcc\x88 \xe2\x80\x99n\xe2\x80\x99 \xe2\x80\x9cx\xe2\x80\x9d \xe2\x80\x93 \xc5\x81\xc3\xb3""d\xc5\xba", "Zoe 'n' \"x\" - Lodz", 1 },
        { "\xef\xbc\xa1\xef\xbc\xa2 2", "AB 2", 1 }, { "\xe5\xa4\x9c\xe3\x81\xae \xe3\x83\x95\xe3\x82\xa7 (Mix)", "\001 (Mix)", 1 }, { "\xd0\x9d\xd0\xbe\xd1\x87\xd1\x8c", "\001", 0 }, { "\xf0\x9f\x94\xa5", "\001", 0 },
        { "ok \xff\xfe", "ok \001", 1 }, { "cut \xe3\x81", "cut \001", 1 }, { "  x  ", "x", 1 },
    };
    int ok = 1;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
        int s = cv_fit(o, sizeof o, T[i].in, 256, T_S, 400);
        if (strcmp(o, T[i].out) || !s != !T[i].shown) { ok = 0; printf("INFO text %u: '%s' shown %d\n", i, o, s); }
    }
    check(ok, "accents fold to base letters, typographic marks to ASCII, a run of anything else to one mark");
    cv_fit(o, sizeof o, "A very long title that does not fit", 256, T_S, 120);
    check(cv_text_w(o, T_S) <= 120 && strlen(o) > 6 && !strcmp(o + strlen(o) - 2, ".."), "a long title is cut to its width and ends in '..': '%s'", o);
    ok = 1; g_rng = 9;
    for (int i = 0; i < 4000; i++) {                            /* random bytes against an unmapped page, with and without a NUL */
        struct arr a; size_t n = 1 + below(90); int w = 20 + (int)below(400), font = (int)below(T_FONTS);
        arr_make(&a, n, 1);
        for (size_t j = 0; j < n; j++) ((char *)a.p)[j] = (char)(below(3) ? rnd() : below(90) + 33);
        cv_fit(o, sizeof o, a.p, n, font, w);
        int dots = cv_text_w("..", font); if (strlen(o) >= sizeof o || cv_text_w(o, font) > (w > dots ? w : dots)) ok = 0;
        arr_free(&a);
    }
    check(ok, "4000 random byte strings: none read past its end, none wider than its place");
}

/* ------------------------------ the next 64 bars ---------------------------- */
/* 160 bars of 120 BPM after "lead" beats before the first downbeat; bands come and go every 8 bars from bar "from" on, most of it every 32 */
static void music(int lead, int from, int flat)
{
    struct cdjv_deck *k = &g_s.deck[0]; uint32_t n = 160 * 300 + 400;                       /* a bar = 2 s = 300 entries */
    memset(k, 0, sizeof *k); k->loaded = 1; k->load_gen = ++g_gen; k->have = CDJV_POS | CDJV_GRID | CDJV_WAVE; k->band_count = n; k->band_norm = 300;
    arr_free(&g_a[0].bands); arr_make(&g_a[0].bands, (size_t)n * 3, 1); uint8_t *b = g_a[0].bands.p;
    for (uint32_t i = 0; i < n; i++) {
        int bar = ((int)i - lead * 75 + 30000) / 300 - 100, p = bar - from, part = p < 0 ? 0 : 1 + p / 8, big = p < 0 ? 0 : 1 + p / 32, beat = (int)(i % 75) < 20;
        b[i * 3] = (uint8_t)(flat ? 40 : (beat ? 60 : 8) * (big & 1) + below(9)); b[i * 3 + 1] = (uint8_t)(flat ? 30 : 20 + 14 * (part % 3) + below(9)); b[i * 3 + 2] = (uint8_t)(flat ? 9 : 5 + 9 * (part & 1) + below(5));
    }
    arr_free(&g_a[0].beats); arr_make(&g_a[0].beats, 640 * sizeof(struct cdjv_beat), 1); struct cdjv_beat *q = g_a[0].beats.p;
    for (uint32_t i = 0; i < 640; i++) q[i] = (struct cdjv_beat){ i * 500, (uint8_t)((i + 4 - (unsigned)lead % 4) % 4 + 1), { 0, 0, 0 } };
    k->nbeats = 640; relink(0);
}
static void test_ahead(int cols)
{
    static struct ahead_cols q; static struct ahead_view v; const struct cdjv_rect r = { 4, AHEAD, (int16_t)(AHEAD_BARS * cols), 28 };
    int ok = 1, turn = 1, count = 1; char bad[60] = "";
    for (int lead = 0; lead < 4; lead++)
        for (int from = 0; from < 32; from += from < 8 ? 1 : 5) {
            music(lead, from, 0); memset(&q, 0, sizeof q); g_s.deck[0].pos_smp = 44100 * 100; ahead_resolve(&g_s.deck[0], &r, &q, &v);
            if (!v.known || q.phrase != from) { ok = 0; snprintf(bad, sizeof bad, " (%d beats, bar %d: found %d)", lead, from, q.phrase); }
        }
    check(ok, "phrases are found where the music changes, for an intro of 0 to 27 bars and 0 to 3 beats%s", bad);
    music(0, 5, 1); memset(&q, 0, sizeof q); g_s.deck[0].pos_smp = 44100 * 100; ahead_resolve(&g_s.deck[0], &r, &q, &v);
    check(v.known && q.phrase == 0, "music without changes: counted from the first bar");
    music(0, 3, 0); memset(&q, 0, sizeof q);
    int last = -9; uint16_t gen = 0; int turns = 0;
    for (uint32_t t = 0; t < 150 * 8; t++) {                   /* a quarter bar at a time: bar t / 4 */
        g_s.deck[0].pos_smp = t * 22050 + 100; ahead_resolve(&g_s.deck[0], &r, &q, &v);
        int rel = (int)(t / 4) - 3; if (rel < 0) continue;
        if (rel >= 157) break;
        if (v.left != 8 - rel % 8 || v.pos / cols != rel % 32) count = 0;
        if (t > 12 && v.gen != gen) { turns++; if (rel % 32) turn = 0; }
        if (v.pos < last && rel % 32) turn = 0;
        last = v.pos; gen = v.gen;
    }
    check(count, "the count goes 8 .. 1 through each phrase and the playhead moves %d columns a bar", cols);
    check(turn && turns == 4, "the page turns only where a phrase of 32 begins (%d times in 157 bars)", turns);
    g_s.deck[0].have &= ~(uint32_t)CDJV_GRID; ahead_resolve(&g_s.deck[0], &r, &q, &v);
    check(v.on && !v.known, "no grid: an empty strip and no count");
    music(1, 0, 0); struct cdjv_beat *g = g_a[0].beats.p; for (uint32_t i = 0; i < 640; i++) g[i].in_bar = 0;
    memset(&q, 0, sizeof q); g_s.deck[0].pos_smp = 44100 * 100; ahead_resolve(&g_s.deck[0], &r, &q, &v);
    check(v.on && !v.known, "a grid without downbeats: the same");
}

/* rekordbox's own phrases: PH[i] in bars after the first downbeat, which is "lead" beats into the grid */
static int inside(const uint16_t *a, const uint16_t *b, int x0, int y0, int x1, int y1);
/* One edge, three places: the line in the scrolling waveform, the strip and the overview. With the playhead on a section's first
 * beat all three have it at the playhead, at every zoom, lying and upright; just before it still says 1 bar */
#ifndef CDJV_ZOOMS_TEST
#define CDJV_ZOOMS_TEST(s, i) ((s)->zoom_q8 = (uint16_t)(40 << (i)), (i) < 10)           /* from 1 bar or so to 100 and more */
#endif
static void test_agree(void)
{
    static const uint8_t PH[] = { 2, 18, 34, 38, 54, 86, 94, 126 }, KIND[] = { CDJV_PHR_INTRO, CDJV_PHR_FULL, CDJV_PHR_BREAK, CDJV_PHR_BUILD, CDJV_PHR_FULL, CDJV_PHR_BREAK, CDJV_PHR_FULL, CDJV_PHR_OUTRO }; enum { N = sizeof PH };
    static struct ahead_cols q; static struct ahead_view v; static struct over_cols oc; static struct over_view o; static struct lane_view lv; const struct cdjv_rect r = { 4, AHEAD, 704, 28 }, ro = { 4, 370, 704, 80 };
    int lane = 1, strip = 1, over = 1, says = 1, drawn = 1, names = 1; unsigned zooms = 0; g_s.extra = CDJV_X_SECTIONS;
    for (int lead = 0; lead < 4; lead++) {
        music(lead, 2, 0); memset(&q, 0, sizeof q); memset(&oc, 0, sizeof oc); phrases_set(0, N, 0);
        struct cdjv_phrase *p = g_a[0].phrases.p; struct cdjv_deck *k = &g_s.deck[0];
        for (int i = 0; i < N; i++) p[i] = (struct cdjv_phrase){ (uint16_t)(PH[i] * 4 + lead), KIND[i] };
        k->nticks = 0; k->phrase_end = 150 * 4; k->have |= CDJV_PHRASES | CDJV_TOTAL; k->total_ms = 320000;
        for (int up = 0; up < 2; up++) for (int z = 0; CDJV_ZOOMS_TEST(&g_s, z); z++) for (int i = 0; i < N; i++) {
            struct lane_geom g; struct cdjv_rect rl = { 4, 60, (int16_t)(up ? 260 : 792), (int16_t)(up ? 340 : 100) }; zooms |= 1u << z;
            g_s.layout = up ? CDJV_VERTICAL : CDJV_STACKED;
            if (up) upright_geometry(&g, &rl, 84, 1, 0); else lane_geometry(&g, &rl, 84, 0);
            k->pos_smp = (uint32_t)p[i].beat * 22050 + 20; lane_resolve(&g_s, 0, &g, &lv); ahead_resolve(k, &r, &q, &v); over_resolve(&g_s, 0, &ro, NULL, &oc, &o);
            int at = 0; for (int j = 0; j < lv.nparts; j++) if (abs(lv.part[j].x - lv.head) <= 1 && lv.part[j].kind == KIND[i]) at = 1;
            if (!at) lane = 0;
            if (v.now < 0 || v.part[v.now].kind != KIND[i] || (v.part[v.now].x && abs(v.part[v.now].x - v.pos) > 1)) strip = 0;
            if (o.now < 0 || o.part[o.now].kind != KIND[i] || abs(o.part[o.now].x - o.pos) > 1) over = 0;
            if (lv.sec.next != (i + 1 < N ? KIND[i + 1] : PHR_END) + 1 || lv.sec.bars != v.left || v.left != (i + 1 < N ? PH[i + 1] - PH[i] : (int)(600 - p[i].beat + 3) / 4)) says = 0;
            struct cv c = { g_full.px, 0, 0, CDJV_W, CDJV_H, 0 }; cv_rect(&c, 0, 0, CDJV_W, CDJV_H, 0x1234); int head = lv.head; lv.sec.on = 0; lv.head = -100; phr_lane(&c, &g, &lv);          /* the line itself, and nothing beside the lane */
            uint16_t col = cv_mix(T_BG, phr_color(KIND[i]), 256); int x = up ? g.x + g.ext : g.x + head, y = up ? g.y + g.w - 1 - head : g.y + 40, seen = 0;
            for (int t = -2; t <= 2; t++) seen |= g_full.px[(up ? y + t : y) * CDJV_W + (up ? x : x + t)] == col;
            if (!seen) drawn = 0;
            k->pos_smp -= 3000; lane_resolve(&g_s, 0, &g, &lv); if (lv.sec.next != KIND[i] + 1 || lv.sec.bars != 1) says = 0;
            cv_rect(&c, 0, 0, CDJV_W, CDJV_H, 0x1234); phr_lane(&c, &g, &lv);
            for (int t = 0; t < CDJV_W * CDJV_H; t++) if (g_full.px[t] != 0x1234 && (t % CDJV_W < g.x || t % CDJV_W >= g.x + (up ? 2 * g.ext : g.w) || t / CDJV_W < g.y || t / CDJV_W >= g.y + (up ? g.w : g.h))) names = 0;
        }
    }
    check(zooms > 0x3f, "sections: seven zoom steps or more were tried");
    check(lane, "a section's line in the waveform is at the playhead on its first beat, at every zoom, lying and upright");
    check(strip && over, "the strip and the overview have it at the same place at that moment");
    check(says, "just before it the count says 1 bar, on it the next one's: the same number in the waveform and on the strip");
    check(drawn && names, "the line is drawn there in its colour, and line, band and names stay in the lane");
}
static void test_loading(void)                                   /* no waveform: being read, or there is none. Only the words differ */
{
    static uint16_t none[CDJV_W * CDJV_H];
    int words = 1, known = 1;
    for (int layout = 0; layout < 2; layout++) for (int d = 0; d < 2; d++) for (int grid = 0; grid < 2; grid++) {
        struct cdjv_deck *k = &g_s.deck[d];
        sample(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)d; if (!grid) k->have &= ~(uint32_t)CDJV_GRID;
        full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none);
        k->have &= ~(uint32_t)CDJV_WAVE_SOON; full(&g_s, &g_full, 0); known &= differ(none, g_full.px) < 0;
        k->have &= ~(uint32_t)CDJV_WAVE; full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none);
        k->have |= CDJV_WAVE_SOON; full(&g_s, &g_full, 0); words &= inside(none, g_full.px, 0, LANES, CDJV_W, DATA);      /* DOUBLE: in the other pane's top lane too */
        g_s.layout = CDJV_SINGLE; g_s.show = (uint8_t)(1 - d); full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none);      /* and as the other deck, along the top */
        k->have &= ~(uint32_t)CDJV_WAVE_SOON; full(&g_s, &g_full, 0); words &= inside(none, g_full.px, 0, LANES, CDJV_W, OWN);
    }
    check(words, "a waveform that is still being read says so, in the place of NO WAVEFORM DATA; nothing else on the screen changes");
    check(known, "with the waveform there it makes no difference");
}
static void test_making(void)                                    /* Open Library makes one: how far it is, in the same place */
{
    static uint16_t none[CDJV_W * CDJV_H], some[CDJV_W * CDJV_H];
    int words = 1, counts = 1, known = 1;
    for (int layout = 0; layout < 4; layout++) for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &g_s.deck[d];
        sample(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)d;
        full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none); k->making = 35; full(&g_s, &g_full, 0); known &= differ(none, g_full.px) < 0;
        k->have &= ~(uint32_t)(CDJV_WAVE | CDJV_WAVE_SOON); k->making = 0; full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none);
        k->making = 35; full(&g_s, &g_full, 0); memcpy(some, g_full.px, sizeof some); words &= differ(none, some) >= 0; if (layout < 2) words &= inside(none, some, 0, LANES, CDJV_W, DATA);
        k->making = 99; full(&g_s, &g_full, 0); counts &= differ(some, g_full.px) >= 0;
    }
    check(words, "a waveform that is being made: how far it is, in the place of NO WAVEFORM DATA");
    check(counts, "and the number goes on");
    check(known, "a waveform that is there hides it");
}
/* our own grid: lines of its own colour and its tempo, in every layout and both ways round. Nothing else may change, and nothing counts from it */
static int count_of(const uint16_t *px, int y0, int y1, uint16_t c) { int n = 0; for (int i = y0 * CDJV_W; i < y1 * CDJV_W; i++) n += px[i] == c; return n; }
static void test_ours(void)
{
    static uint16_t none[CDJV_W * CDJV_H], some[CDJV_W * CDJV_H]; static struct lane_view v; int shown = 1, mark = 1, red = 1, same = 1, sure = 1, counts = 1, even = 1, bars = 1, end = 1;
    for (int layout = 0; layout < 4; layout++) for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &g_s.deck[d]; const struct cdjv_ours O = { 100, 60000 / 128., 1, 1, 6000000 };
        sample(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)d; full(&g_s, &g_full, 0); memcpy(some, g_full.px, sizeof some); k->ours = O; full(&g_s, &g_full, 0); same &= differ(some, g_full.px) < 0;       /* it has a grid: ours is not looked at */
        k->have &= ~(uint32_t)(CDJV_GRID | CDJV_PHRASES); k->beats = NULL; k->nbeats = 0; g_s.show = (uint8_t)d; k->ours.beat = 0; full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none); mark &= !count_of(none, 0, CDJV_H, T_OURS);
        k->ours = O; full(&g_s, &g_full, 0); memcpy(some, g_full.px, sizeof some); shown &= count_of(some, 0, CDJV_H, T_OURS) > 100; red &= count_of(some, 0, CDJV_H, T_BAR) == count_of(none, 0, CDJV_H, T_BAR);
        k->ours.sure = 0; k->ours.one = -1; full(&g_s, &g_full, 0); sure &= differ(some, g_full.px) >= 0 && count_of(g_full.px, 0, CDJV_H, cv_mix(T_LANE, T_OURS, 150)) > 50;
        const struct lane_geom g = { .w = 700, .h = 100, .head = 300, .ext = 30 }; struct lane_view was; char t[24];
        k->ours.beat = 0; lane_resolve(&g_s, d, &g, &was); k->ours = O; lane_resolve(&g_s, d, &g, &v); counts &= !v.nnums && !v.next.t[0] && !v.ahead[0] && !v.nparts && v.first == was.first && lane_ours(t, sizeof t, &v) && !strcmp(t, "OUR GRID 128.0");
        int last = -1, gap = 0, nth = 0, ones = 0; for (int i = 0; i < g.w; i++) if (v.beat[i]) { if (last >= 0) { if (gap) even &= abs(i - last - gap) <= 1; gap = i - last; } last = i; nth++; ones += v.beat[i] == 4; } bars &= nth > 3 && ones * 4 <= nth + 3 && ones * 4 >= nth - 3;
        k->ours.end = 101; lane_resolve(&g_s, d, &g, &v); nth = 0; for (int i = 0; i < g.w; i++) nth += v.beat[i] != 0; end &= nth <= 1;
        k->ours.sure = 0; lane_resolve(&g_s, d, &g, &v); lane_ours(t, sizeof t, &v); mark &= !strcmp(t, "OUR GRID? 128.0");
    }
    check(same, "a song with a grid of its own: ours is never looked at"); check(shown, "none: our lines and OUR GRID, in their own colour, in each layout and on both decks"); check(red, "never in the red of the player's");
    check(sure, "not sure: paler, and it says so"); check(mark, "OUR GRID 128.0, OUR GRID? 128.0; without one no word and no blue"); check(counts, "nothing is counted from it: no bar numbers, no way to the next cue, no beats ahead, no sections; the zoom stays");
    check(even && bars, "the lines are evenly apart, every 4th is a bar's"); check(end, "none after the end of the song");
}
static void test_phrases(int cols)
{
    static const uint8_t PH[] = { 2, 10, 14, 30, 31, 47, 95, 97, 121 }, KIND[] = { 1, 2, 6, 3, 2, 6, 6, 2, 7 }; enum { N = sizeof PH, END = 137 };
    static struct ahead_cols q; static struct ahead_view v; const struct cdjv_rect r = { 4, AHEAD, (int16_t)(AHEAD_BARS * cols), 28 };
    int count = 1, page = 1, ahead = 1, parts = 1, kinds = 1, now = 1;
    for (int lead = 0; lead < 4; lead++) {
        music(lead, 3, 0); memset(&q, 0, sizeof q); phrases_set(0, N, 0);
        struct cdjv_phrase *p = g_a[0].phrases.p; struct cdjv_deck *k = &g_s.deck[0]; int32_t was = 0; int turned = -1;
        for (int i = 0; i < N; i++) p[i] = (struct cdjv_phrase){ (uint16_t)(PH[i] * 4 + lead), KIND[i] };
        k->phrase_end = END * 4 + (unsigned)lead; k->have |= CDJV_PHRASES;
        for (int beat = 0; beat < 158 * 4; beat++) {
            k->pos_smp = (uint32_t)(beat + lead) * 22050 + 100; ahead_resolve(k, &r, &q, &v);
            int bar = beat / 4, i = -1, in = -1; while (i + 1 < N && PH[i + 1] <= bar) i++;
            int to = i + 1 < N ? PH[i + 1] : END, left = to > bar ? to - bar : 0;
            if (!v.known || !v.real || v.left != left) count = 0;
            if (v.next != (i + 1 < N ? KIND[i + 1] : PHR_END)) kinds = 0;
            if (beat && v.page != was) { int at = 0; for (int j = 0; j < N; j++) at |= PH[j] == bar; if ((!at && bar < 121 && turned != bar - 32) || v.page != bar) page = 0; }
            if (!beat || v.page != was) turned = bar;
            was = v.page;
            if (v.pos != beat * cols / 4 - v.page * cols || v.pos >= r.w / 2) ahead = 0;
            for (int j = 0; j < v.nparts; j++) {
                if (v.part[j].x >= v.part[j].end || v.part[j].end > r.w || (j && v.part[j].x != v.part[j - 1].end)) parts = 0;
                if (v.pos >= v.part[j].x && v.pos < v.part[j].end) in = j;
            }
            if (v.now != in || (in >= 0 && v.part[in].kind != KIND[i])) now = 0;
        }
    }
    check(count, "phrases of 1 to 48 bars: the count goes down to the next one, after the last to its end, and is 0 after that (%d columns)", cols);
    check(kinds && now, "the one that plays and the one after it are the right ones");
    check(page, "the page turns only where a phrase begins, or after 32 bars without one");
    check(ahead, "at least 32 bars ahead, always");
    check(parts, "the parts on the page touch, and none leaves it");
    struct cdjv_deck *k = &g_s.deck[0]; struct cdjv_phrase *p = g_a[0].phrases.p;
    k->nticks = 0; k->nphrases = 0; ahead_resolve(k, &r, &q, &v); int none = v.known && !v.real && v.left && v.left <= 8;
    k->nphrases = N; ahead_resolve(k, &r, &q, &v); none &= v.real;
    check(none, "no phrases: our own count of 8, on the same strip");
    for (int i = 0; i < N; i++) p[i] = (struct cdjv_phrase){ (uint16_t)rnd(), (uint16_t)rnd() };
    for (int i = 0; i < 640; i += 7) { k->pos_smp = (uint32_t)i * 22050; ahead_resolve(k, &r, &q, &v); }
    check(v.known && v.left <= 99 && v.nparts <= AHEAD_PARTS, "phrases in any order and of no known kind do no harm");
    int fits = 1;
    for (int kind = -1; kind <= PHR_END + 1; kind++) for (int w = 0; w < 90; w++) if (*phr_label(kind, T_CHIP, w) && cv_text_w(phr_label(kind, T_CHIP, w), T_CHIP) > w) fits = 0;
    check(fits, "a name is never wider than its place");
}

/* ------------------------- single, and the extras ----------------------------- */
static int inside(const uint16_t *a, const uint16_t *b, int x0, int y0, int x1, int y1)      /* 1 = they differ, and only in here */
{
    int in = 0;
    for (int y = 0; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) {
        if (a[y * CDJV_W + x] == b[y * CDJV_W + x]) continue;
        if (x < x0 || x >= x1 || y < y0 || y >= y1) return 0;
        in = 1;
    }
    return in;
}
static int has(uint16_t c, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += g_full.px[y * CDJV_W + x] == c; return n; }
static void test_single(void)
{
    static uint16_t a[CDJV_W * CDJV_H];
    int chip = 1, inc = 1, box = 1;
    sample(); g_s.layout = CDJV_SINGLE; memset(&g_inc, 0, sizeof g_inc);
    for (int n = 0; n < 6; n++) {
        g_s.show = n & 1; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5);
        if (differ(g_inc.px, g_full.px) >= 0) inc = 0;
        if (g_full.px[4 * CDJV_W + 6] != tile_of(n & 1, TILE_USE) || g_full.px[(DATA + 6) * CDJV_W + BOX + 1] != tile_of(!(n & 1), xrr_deck_set == DECK_NEUTRAL ? TILE_OTHER : TILE_USE)) chip = 0;
    }
    for (int n = 0; n < 128; n++) {                            /* DOUBLE: the chosen deck's number, with every mix of extras */
        int d = n & 1, x = d ? 404 : 0;
        sample(); g_s.extra = (uint8_t)(n >> 1 & 31); g_s.deck[d].playing = (uint8_t)(n >> 6); g_s.active = 0; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
        g_s.active = (uint8_t)(d + 1); full(&g_s, &g_full, 0);
        if (!inside(a, g_full.px, x + 4, 2, x + 38, 42) || g_full.px[10 * CDJV_W + x + 6] != T_INK) chip = 0;
        g_s.layout = CDJV_SINGLE; g_s.show = (uint8_t)d; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a); g_s.active = 0; full(&g_s, &g_full, 0);
        if (!inside(a, g_full.px, 2, 2, 42, DATA)) chip = 0;    /* SINGLE too: the line, and nothing else */
    }
    check(chip && inc, "DOUBLE and SINGLE: a black line inside the chosen deck's number. SINGLE: the deck asked for is in the pane, the other one in the box, and back");
    for (int f = 0; f < 7; f++) {                              /* what the box has to follow; without the waveform above, which shows some of it too */
        sample(); g_s.layout = CDJV_SINGLE; struct cdjv_deck *k = &g_s.deck[1];
        k->pos_smp = 0; k->have &= ~(uint32_t)(CDJV_WAVE | CDJV_GRID | CDJV_CUE | CDJV_HOT | CDJV_MEM); g_s.deck[0].master = 1; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
        if (f == 0) k->elapsed_ms += 1000;
        if (f == 1) k->bpm_x100 += 100;
        if (f == 2) { text_set(&g_a[1].title, "Another"); relink(1); }
        if (f == 3) k->playing ^= 1;
        if (f == 4) k->level = 0;
        if (f == 5) k->master ^= 1;
        if (f == 6) { k->have |= CDJV_MSG; k->msg_bad = 1; memset(k->msg, 'W', sizeof k->msg); }
        full(&g_s, &g_full, 0);
        if (!inside(a, g_full.px, BOX, DATA, BOX_END, DATA + 62)) { box = 0; printf("INFO box field %d\n", f); }
        if (f == 6 && !has(T_MEM, BOX, DATA, BOX_END, DATA + 62)) box = 0;
    }
    check(box, "the box shows the other deck's time, BPM, title, play, on air, master and errors, and nothing else changes");
}
/* what each extra changes, alone, and that it changes nothing else */
static void test_extras(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H];
    int key = 1, bars = 1, air = 1, comes = 1, goes = 1, room = 1, over = 1;
    for (int layout = 0; layout < 2; layout++) for (int d = 0; d < 2; d++) {
        int x = 0, w = 0;
#define FRESH(e) do { sample(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)d; g_s.deck[0].master = g_s.deck[1].master = 0; g_s.extra = (uint8_t)((e) | CDJV_X_METER); x = pane_x(d); w = pane_w(); (void)w; } while (0)
#define SHOT(to) do { full(&g_s, &g_full, 0); memcpy(to, g_full.px, sizeof to); } while (0)
        FRESH(0); SHOT(a); int right = x + w, side = layout ? 82 : 62;
        g_s.extra = CDJV_X_KEY | CDJV_X_METER; SHOT(b);                        /* green is the play sign too, so by its own cell */
        if (!has(T_OK, right - side, DATA + 62, right, FOOT)) key = 0;
        for (int y = 0; y < CDJV_H; y++) for (int c = 0; c < CDJV_W; c++) if (a[y * CDJV_W + c] != b[y * CDJV_W + c] && (y < DATA + 62 || y >= FOOT)) key = 0;
        g_s.key_fits = 0; full(&g_s, &g_full, 0); if (differ(a, g_full.px) >= 0) key = 0;
        g_s.key_fits = 1; g_s.deck[d].master = 1; full(&g_s, &g_full, 0); if (has(T_OK, right - side, DATA + 62, right, FOOT)) key = 0;      /* the master's stays white */
        FRESH(CDJV_X_BARS); full(&g_s, &g_full, 0); if (!inside(a, g_full.px, 0, LANES, CDJV_W, LANES + 17)) bars = 0;
        FRESH(CDJV_X_AIR); SHOT(b); if (!inside(a, b, 0, 2, CDJV_W, 42) || !has(T_AIR, x + 34, 2, x + 42, 42) || !has(T_AIR, right - 60, 24, right, 42)) air = 0;
        g_s.deck[d].level = 0; full(&g_s, &g_full, 0); if (has(T_AIR, x, 0, right, 42)) air = 0;
        g_s.deck[d].have &= ~(uint32_t)CDJV_MIX; g_s.deck[d].level = 256; full(&g_s, &g_full, 0); if (has(T_AIR, x, 0, right, 42)) air = 0;      /* unknown: no light */
        FRESH(CDJV_X_SECTIONS); g_s.deck[d].have &= ~(uint32_t)CDJV_PHRASES; SHOT(b);
        g_s.deck[d].have |= CDJV_PHRASES; full(&g_s, &g_full, 0); if (!has(phr_color(g_s.deck[d].phrases[0].kind), x, AHEAD, x + w, AHEAD + 28) && differ(b, g_full.px) < 0) over = 0;
        /* the playhead's line in the deck's own waveform: what an extra needs of the height, and gives back */
        int len[4];
        for (int e = 0; e < 4; e++) {
            FRESH((uint8_t)e); full(&g_s, &g_full, 0); struct lane_geom g; struct cdjv_rect r = { 4, LANES, (int16_t)w, 100 }; lane_geometry(&g, &r, g_s.playhead_q8, 0);
            int y = e & CDJV_X_OTHER ? OWN : LANES; len[e] = 0;
            while (y < CDJV_H && g_full.px[y * CDJV_W + x + g.head] == T_HEAD) { y++; len[e]++; }
        }
        int strip = layout ? 32 : 0; if (len[0] - len[1] != 62 || len[0] - len[2] != strip || len[0] - len[3] != 62 + strip) { room = 0; printf("INFO layout %d: %d %d %d %d\n", layout, len[0], len[1], len[2], len[3]); }
        if (!layout) continue;
        /* the other deck's box without its switch: with an error, in its last 30 s while it plays, and not a moment longer */
        struct cdjv_deck *o = &g_s.deck[!d];
        FRESH(0); o->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY; o->total_ms = 400000; o->elapsed_ms = 1000; memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc);
        if (memcmp(g_inc.px + (DATA + 6) * CDJV_W + BOX, g_full.px + 1 * CDJV_W, 0)) comes = 0;
        uint16_t deck = tile_of(!d, TILE_USE);
#define BOX_IS(c) (g_inc.px[(DATA + 6) * CDJV_W + BOX + 1] == (c))
        if (!BOX_IS(T_BG)) goes = 0;
        for (int why = 0; why < 5; why++) {
            if (why == 0) o->elapsed_ms = 400000 - 29000;       /* its last 30 s */
            if (why == 1) o->elapsed_ms = 400000 - 20250;
            if (why == 2) { o->have |= CDJV_MSG; memcpy(o->msg, "E-8302 SONG IS NOT READY", 25); o->msg_bad = 1; }
            if (why == 3) { memset(o, 0, sizeof *o); o->have = CDJV_MSG; memcpy(o->msg, "NOW LOADING", 12); }       /* no track there */
            if (why == 4) { o->elapsed_ms = 400000 - 9000; cdjv_draw(&g_s, &g_inc); if (!BOX_IS(deck)) comes = 0; o->playing = 0; }      /* it is stopped: it goes */
            cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5);
            if (differ(g_inc.px, g_full.px) >= 0 || (why < 3 && !BOX_IS(deck)) || (why == 3 && BOX_IS(T_BG)) || (why == 4 && !BOX_IS(T_BG))) { comes = 0; printf("INFO box, deck %d, reason %d\n", d + 1, why); }
            FRESH(0); o->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY; o->total_ms = 400000; o->elapsed_ms = 1000;
            cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5);
            if (differ(g_inc.px, g_full.px) >= 0 || !BOX_IS(T_BG)) goes = 0;
        }
    }
    check(key, "KEY MATCH: a key that fits is green, one that does not is white, and so is the tempo master's");
    check(bars, "BAR NUMBERS: above the waveform, and nothing else changes");
    check(air, "ON AIR: the fader and the word, both red, in the title's rows only; not with the fader down, nor when that is not known");
    check(over, "SECTIONS: rekordbox's phrases show in the strip and under the overview");
    check(room, "OTHER DECK takes 62 rows from the deck's own waveform, SECTIONS 32 in SINGLE and none in DOUBLE, and all give them back");
    check(comes, "SINGLE without OTHER DECK: the box comes by itself with a message and in the last 30 s of a deck that plays");
    check(goes, "and it goes with the reason, without a trace");
}

/* what the polish of test10 is about: one size for both keys, the sign of the time left, the name of the next phrase, the last line's end */
#define HEAD2(d) ((d) ? 414 : 2)                                /* STACKED: a deck's title; deck 2 is the mirrored one */
static void test_even(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int even = 1, sign = 1;
    for (int d = 0; d < 2; d++) {
        sample(); g_s.layout = CDJV_DOUBLE; for (int i = 0; i < 2; i++) { g_s.deck[i].have |= CDJV_KEY; memcpy(g_s.deck[i].key, "Cm", 3); } SHOT(a);
        memcpy(g_s.deck[!d].key, "Gbm", 4); SHOT(b); if (!inside(a, b, 0, 366, CDJV_W, 458) || differ(a, b) < 0) even = 0;
        int x = CDJV_PANE_X(d), n = 0; for (int y = 366; y < 456; y++) for (int i = x + 326; i < x + CDJV_LANE_W; i++) n += a[y * CDJV_W + i] != b[y * CDJV_W + i];
        if (n < 40) even = 0;                                   /* this deck's own key is the smaller size now, too */
        sample(); g_s.layout = CDJV_STACKED; g_s.deck[d].have |= CDJV_ELAPSED | CDJV_TOTAL; g_s.deck[d].elapsed_ms = 100000; g_s.deck[d].total_ms = 200000; g_s.show_elapsed = 0; SHOT(a); g_s.show_elapsed = (uint8_t)(1 << d); SHOT(b);
        if (!inside(a, b, 353, HEAD2(d), 361, HEAD2(d) + 40) || differ(a, b) < 0) sign = 0;
    }
    g_s.show_elapsed = 0;
    check(even, "DOUBLE: both keys have the same size, the smaller one when one of them is long");
    check(sign, "STACKED, half way through: the time left has a minus before it, the time gone by has none, and nothing else differs");
    sample(); g_s.have |= CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE | CDJV_FX_ON; g_s.fx_on = 1; g_s.readout[0] = 0; g_s.quick.n = 0; g_s.autoplay = 0; g_s.have &= ~(uint32_t)(CDJV_SET | CDJV_REC);
    memcpy(g_s.fx_name, "Echo", 5); memcpy(g_s.fx_ch, "MASTER", 7); memcpy(g_s.fx_value, "1/2 BEAT", 9); int fits = cdjv_foot_free(&g_s); g_s.foot_lent = 1; full(&g_s, &g_full, 0); for (int y = 459; y < 479; y++) for (int x = 386; x < 646; x++) if (g_full.px[y * CDJV_W + x] != g_full.px[459 * CDJV_W + 386]) fits = 0;
    memcpy(g_s.fx_name, "WWWWWWWWWWWWWWW", 16); g_s.have |= CDJV_CFX; memcpy(g_s.cfx_name, "WWWWWWWW", 9); int full_up = !cdjv_foot_free(&g_s); memcpy(g_s.fx_name, "Echo", 5); g_s.autoplay = 1; int one = cdjv_foot_free(&g_s); g_s.have |= CDJV_REC; int two = !cdjv_foot_free(&g_s);
    check(fits && full_up && one && two, "the middle of the last line is called free only when it is (%d %d %d %d)", fits, full_up, one, two);
    g_s.autoplay = 0; g_s.have &= ~CDJV_REC; cdjv_foot_free(&g_s); int end = xrr_cdjview_foot_end(); g_s.autoplay = 1; cdjv_foot_free(&g_s); end = end && !xrr_cdjview_foot_end(); g_s.autoplay = 0; g_s.have |= CDJV_REC; cdjv_foot_free(&g_s); check(end && !xrr_cdjview_foot_end(), "and its right end only without AUTO PLAY and a recording");
    g_s.autoplay = 0;
}

/* a row for each deck: what is whose, and what is not there */
static void test_stacked(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int own = 1, says = 1, air = 1, nothing = 1, lit = 1, inc = 1, whole = 1;
    for (int d = 0; d < 2; d++) {
        int y = d * ROW2; struct cdjv_deck *k = &g_s.deck[d];
#define ROWS(e) do { sample(); g_s.layout = CDJV_STACKED; g_s.extra = (e); } while (0)
        for (int f = 0; f < 6; f++) {
            ROWS(0); SHOT(a);
            if (f == 0) { uint8_t *w = g_a[d].bands.p; for (uint32_t i = 0; i < k->band_count * 3; i++) w[i] /= 3; k->load_gen = ++g_gen; }
            if (f == 1) k->elapsed_ms += 61000;
            if (f == 2) k->bpm_x100 += 300;
            if (f == 3) k->pitch_x100 -= 111;
            if (f == 4) g_s.active = (uint8_t)(d + 1);
            if (f == 5) k->loaded = 0;
            SHOT(b); if (f == 4 ? !inside(a, b, 0, 0, 42, CDJV_H) : !inside(a, b, 0, y, CDJV_W, y + ROW2)) { own = 0; printf("INFO row %d, field %d\n", d + 1, f); }
        }
        ROWS(0); SHOT(a); k->have |= CDJV_MSG; k->msg_bad = 1; memcpy(k->msg, "E-8302 SONG IS NOT READY", 25); SHOT(b); if (!inside(a, b, 52, HEAD2(d) + 21, 334, HEAD2(d) + 40)) says = 0;
        ROWS(0); memset(k, 0, sizeof *k); SHOT(a); k->have = CDJV_MSG; memcpy(k->msg, "NOW LOADING", 12); SHOT(b); if (!inside(a, b, 52, HEAD2(d) + 21, 334, HEAD2(d) + 40)) says = 0;
        for (int l = 0; l < 3; l++) {                          /* CDJ View's own longest text: its last letter is there. A small one (the smallest font has none), and no narrower */
            ROWS(0); g_s.layout = (uint8_t)l; g_s.show = (uint8_t)d; k->have |= CDJV_MSG; k->msg_bad = 0; strcpy(k->msg, "SHIFT + TRACK MARK: settings"); SHOT(a); k->msg[27] = 'm'; SHOT(b); if (differ(a, b) < 0) whole = 0;
        }
        ROWS(0); SHOT(a); g_s.extra = CDJV_X_AIR; g_s.deck[!d].level = 0; k->level = 256; SHOT(b); if (has(T_AIR, 42, y, 47, y + ROW2) != 5 * (ROW2 - 1) || has(T_AIR, 42, (1 - d) * ROW2, 47, (1 - d) * ROW2 + ROW2) || !has(T_AIR, 280, HEAD2(d) + 22, 334, HEAD2(d) + 40)) air = 0;
        ROWS(0); SHOT(a); g_s.extra = CDJV_X_OTHER; SHOT(b); if (differ(a, b) >= 0) nothing = 0;      /* so no switch for it in the quick settings */
        ROWS(0); k->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY; k->playing = 1; k->total_ms = 400000; memset(&g_inc, 0, sizeof g_inc);
        k->elapsed_ms = 400000 - 20650; cdjv_draw(&g_s, &g_inc); k->elapsed_ms = 400000 - 20250; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5); inc &= differ(g_inc.px, g_full.px) < 0;
        k->elapsed_ms = 400000 - 20650; full(&g_s, &g_full, 0); int n = has(T_END, 0, 0, CDJV_W, CDJV_H); if (n < 3000 || n != has(T_END, 52, HEAD2(d), 484, HEAD2(d) + 40)) lit = 0;
    }
    check(own, "STACKED: each deck has its own row, and nothing of it shows in the other one; only which deck is chosen shows in both bars");
    check(says, "a text of the player's stands under the title, also without a track");
    check(whole, "a text of 27 characters is never cut, in no layout");
    check(air, "the fader beside the number, as high as the row");
    check(nothing, "OTHER DECK adds nothing there: both waveforms are on the screen anyway");
    check(lit && inc, "the last 30 s: title and time of that row flash red");
}

/* upright, side by side: what is whose, and that the two waveforms meet */
static void test_vertical(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int own = 1, says = 1, air = 1, nothing = 1, lit = 1, inc = 1, meet = 1;
    for (int d = 0; d < 2; d++) {
        int x = CDJV_PANE_X(d); struct cdjv_deck *k = &g_s.deck[d];
#define UP(e) do { sample(); g_s.layout = CDJV_VERTICAL; g_s.extra = (e); } while (0)
        for (int f = 0; f < 7; f++) {
            UP(CDJV_X_BARS | CDJV_X_SECTIONS); SHOT(a);
            if (f == 0) { uint8_t *w = g_a[d].bands.p; for (uint32_t i = 0; i < k->band_count * 3; i++) w[i] /= 3; k->load_gen = ++g_gen; }
            if (f == 1) k->elapsed_ms += 61000;
            if (f == 2) k->bpm_x100 += 300;
            if (f == 3) k->pitch_x100 -= 111;
            if (f == 4) g_s.active = (uint8_t)(d + 1);
            if (f == 5) k->loaded = 0;
            if (f == 6) k->pos_smp += 441000;
            SHOT(b); if (!inside(a, b, d ? 400 : 0, 0, d ? CDJV_W : 400, FOOT - 4)) { own = 0; printf("INFO deck %d, field %d\n", d + 1, f); }
        }
        UP(0); SHOT(a); k->have |= CDJV_MSG; k->msg_bad = 1; memcpy(k->msg, "E-8302 SONG IS NOT READY", 25); SHOT(b); if (!inside(a, b, x + 41, 23, x + 326, 42)) says = 0;
        UP(0); memset(k, 0, sizeof *k); SHOT(a); k->have = CDJV_MSG; memcpy(k->msg, "NOW LOADING", 12); SHOT(b); if (!inside(a, b, x + 41, 23, x + 326, 42)) says = 0;
        UP(CDJV_X_AIR); g_s.deck[!d].level = 0; k->level = 256; SHOT(b); if (has(T_AIR, x + 36, 2, x + 41, 40) != 5 * 38 || has(T_AIR, CDJV_PANE_X(1 - d) + 36, 2, CDJV_PANE_X(1 - d) + 41, 40)) air = 0;
        UP(0); SHOT(a); g_s.extra = CDJV_X_OTHER; SHOT(b); if (differ(a, b) >= 0) nothing = 0;      /* so no switch for it in the quick settings */
        UP(0); k->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY; k->playing = 1; k->total_ms = 400000; memset(&g_inc, 0, sizeof g_inc);
        k->elapsed_ms = 400000 - 20650; cdjv_draw(&g_s, &g_inc); k->elapsed_ms = 400000 - 20250; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0xa5); inc &= differ(g_inc.px, g_full.px) < 0;
        k->elapsed_ms = 400000 - 20650; full(&g_s, &g_full, 0); int n = has(T_END, 0, 0, CDJV_W, CDJV_H); if (n < 3000 || n != has(T_END, x + 41, 2, x + 326, 42) + has(T_END, x, 392, x + 152, 450)) lit = 0;
        UP(0); g_s.deck[1 - d] = *k; SHOT(a);                   /* the same song at the same place */
        for (int y = 46; y < 386; y++) for (int c = 0; c < 264; c++) if (a[y * CDJV_W + 136 + c] != a[y * CDJV_W + 400 + c]) meet = 0;
        int bars = has(T_BAR, 386, 46, 400, 386); if (bars < 14 * 3 || bars != has(T_BAR, 400, 46, 414, 386)) { meet = 0; printf("INFO %d pixels of bar lines at the seam\n", bars); }
    }
    check(own, "VERTICAL: each deck has its own half, and nothing of it shows in the other one");
    check(says && air, "a text of the player's stands under the title, also without a track; the fader beside the number");
    check(nothing, "OTHER DECK adds nothing there");
    check(lit && inc, "the last 30 s: title and time of that half flash red");
    check(meet, "the same song at the same place: both waveforms are the same, and their bars meet in the middle of the screen");
}
/* the upright painter on its own, in every size it is used in: the ring is the lying one, turned; and no pixel beside its box */
static int only_in(const uint16_t *px, uint16_t was, int x, int y, int w, int h)         /* every pixel in there is painted, none beside it */
{
    for (int i = 0; i < CDJV_W * CDJV_H; i++) { int c = i % CDJV_W, l = i / CDJV_W; if ((px[i] != was) != (c >= x && c < x + w && l >= y && l < y + h)) { printf("INFO x %d y %d, box %d %d, %d x %d\n", c, l, x, y, w, h); return 0; } }
    return 1;
}
/* ----------------- both decks side by side: beats, names, the meter ----------------- */
/* how often the text stands in the picture, in any colour on any ground: its full ink is one colour, and none of what it leaves free has that */
static int texts(const char *t, int font, int x0, int y0, int x1, int y1)
{
    static uint16_t ink[40 * 300]; struct { int16_t x, y; } in[1200], out[1200]; int w = cv_text_w(t, font), h = cv_text_h(font), ni = 0, no = 0, n = 0;
    memset(ink, 0, sizeof ink); static uint16_t page[CDJV_W * 40]; memset(page, 0, sizeof page); struct cv c = { page, 0, 0, CDJV_W, 40, 0 }; cv_text(&c, 0, 0, t, font, 0xffff);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint16_t p = page[y * CDJV_W + x]; if (p == 0xffff && ni < 1200) { in[ni].x = (int16_t)x; in[ni++].y = (int16_t)y; } else if (!p && no < 1200) { out[no].x = (int16_t)x; out[no++].y = (int16_t)y; } }
    for (int y = y0; y + h <= y1; y++) for (int x = x0; x + w <= x1; x++) {
        const uint16_t *p = g_full.px + y * CDJV_W + x; uint16_t k = p[in[0].y * CDJV_W + in[0].x]; int ok = 1;
        for (int i = 1; i < ni && ok; i++) ok = p[in[i].y * CDJV_W + in[i].x] == k;
        for (int i = 0; i < no && ok; i++) ok = p[out[i].y * CDJV_W + out[i].x] != k;
        n += ok;
    }
    return n;
}
static void test_once(void)                                     /* a section's name stands once, and nothing else shows the song a second time */
{
    static const char *const L[] = { "DOUBLE", "SINGLE", "STACKED", "VERTICAL" }; int once = 1, still = 1;
    for (int l = 0; l < 4; l++) for (int other = 0; other < 2; other++) for (int d = 0; d < 2; d++) {
        if (l == CDJV_SINGLE) continue;                         /* there they stand over the next 64 bars, for one deck */
        sample(); g_s.layout = (uint8_t)l; g_s.extra = (uint8_t)(CDJV_X_SECTIONS | CDJV_X_METER | (other ? CDJV_X_OTHER : 0)); g_s.zoom_q8 = 640;
        struct cdjv_deck *k = &g_s.deck[d]; struct cdjv_phrase *p = g_a[d].phrases.p; k->ncues = 0; k->loop_active = k->slipping = 0; k->have &= ~(uint32_t)(CDJV_LOOP_PTS | CDJV_CUE | CDJV_HOT | CDJV_MEM);
        g_s.deck[!d].have &= ~(uint32_t)CDJV_PHRASES; g_s.deck[!d].loop_active = g_s.deck[!d].slipping = 0; g_s.deck[!d].have &= ~(uint32_t)(CDJV_LOOP_PTS | CDJV_CUE | CDJV_HOT | CDJV_MEM);
        p[0] = (struct cdjv_phrase){ 0, CDJV_PHR_VERSE }; p[1] = (struct cdjv_phrase){ 48, CDJV_PHR_CHORUS }; p[2] = (struct cdjv_phrase){ 304, CDJV_PHR_OUTRO }; k->nphrases = 3; k->nticks = 0; k->phrase_end = 400; k->have |= CDJV_PHRASES;
        full(&g_s, &g_full, 0); int now = texts("VERSE", T_CHIP, 0, 0, CDJV_W, FOOT), next = texts("CHORUS", T_CHIP, 0, 0, CDJV_W, FOOT);
        if (now != 1 || next != 1) { once = 0; printf("INFO %s%s, deck %d: the section that plays is named %d times, the next one %d times\n", L[l], other ? " with OTHER DECK" : "", d + 1, now, next); }
        /* the playhead of the whole song is the only thing beside the waveform that says where it is: no page of 64 bars with one of its own */
        int at[2] = { -1, -1 }; if (l == CDJV_DOUBLE) for (int x = pane_x(d) + 319; x >= pane_x(d); x--) for (int i = 0; i < 2; i++) if (g_full.px[(AHEAD + (i ? 20 : -20)) * CDJV_W + x] == T_HEAD) at[i] = x;
        if (at[0] != at[1] || (l == CDJV_DOUBLE && at[0] < 0)) still = 0;
    }
    check(once, "DOUBLE, STACKED, VERTICAL: the section that plays and the next one are each named once, with and without OTHER DECK");
    check(still, "DOUBLE: under the waveform no second one with a playhead of its own");
}
static int seam_reds(int up, int at, int from, int to, int need)          /* red lines that go through the edge at row (upright: column) at: `need` each way without a gap. -1 = one ends at the edge */
{
    int n = 0;
    for (int i = from; i < to; i++) {
        int before = 0, after = 0;
#define AT(q) g_full.px[up ? i * CDJV_W + at + (q) : (at + (q)) * CDJV_W + i]
        while (before < 40 && AT(-1 - before) == T_BAR) before++;
        while (after < 40 && AT(after) == T_BAR) after++;
#undef AT
        if (!before && !after) continue;
        if (before < need || after < need) return -1;
        n++;
    }
    return n;
}
static void test_meet(void)
{
    static const struct { int layout, extra, at, from, to; const char *t; } S[] = { { CDJV_STACKED, 0, 228, 52, 796, "STACKED" }, { CDJV_STACKED, CDJV_X_METER, 237, 52, 796, "STACKED with the meter" }, { CDJV_DJ, 0, 349, 52, 796, "the decks under a picture" }, { CDJV_DJ, CDJV_X_METER, 358, 52, 796, "the same with the meter" }, { CDJV_VERTICAL, 0, 400, 46, 386, "VERTICAL" }, /* VERTICAL with the meter: it stands between them (test_meter_up) */
        { CDJV_DOUBLE, CDJV_X_OTHER, 108, 4, 392, "DOUBLE with OTHER DECK" }, { CDJV_SINGLE, CDJV_X_OTHER, 108, 4, 796, "SINGLE with OTHER DECK" }, { CDJV_DOUBLE, CDJV_X_OTHER | CDJV_X_METER, 134, 4, 392, "DOUBLE with both" } };
    int one = 1, apart = 1;
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) for (int e = 0; e < 2; e++) {
        phase_state(); g_s.layout = (uint8_t)S[i].layout; g_s.extra = (uint8_t)(S[i].extra | (e ? CDJV_X_SECTIONS | CDJV_X_BARS : 0)); g_s.show = 0; g_s.zoom_q8 = 512;
        for (int d = 0; d < 2; d++) { g_s.deck[d].loop_active = g_s.deck[d].slipping = 0; g_s.deck[d].have &= ~(uint32_t)(CDJV_LOOP_PTS | CDJV_HOT | CDJV_HOT_COLOR); struct cdjv_cue *q = g_a[d].cues.p; for (uint32_t c = 0; c < g_s.deck[d].ncues; c++) q[c].smp = 22050 * 18; }        /* a CUE and a memory cue on a first beat, too */
        beats_at(18, 18); full(&g_s, &g_full, 0); int n = seam_reds(S[i].layout == CDJV_VERTICAL, S[i].at, S[i].from, S[i].to, 9);
        if (n < 2) { one = 0; printf("INFO %s: %d\n", S[i].t, n); }
        beats_at(18, 18.25); full(&g_s, &g_full, 0); if (seam_reds(S[i].layout == CDJV_VERTICAL, S[i].at, S[i].from, S[i].to, 1) != -1) apart = 0;
    }
    check(one, "in time the red lines of both decks are one line, 9 and more pixels into each waveform with no gap between: STACKED, VERTICAL, and with OTHER DECK in DOUBLE and SINGLE");
    check(apart, "a quarter of a beat apart they are two, and one sees it");
}
/* the two decks under a picture that is not ours (VJ View): the lower half only, and all that one mixes by */
static void test_dj(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int half = 1, own = 1, says = 1, all = 1, meter = 1, foot = 1;
    for (int n = 0; n < 64; n++) { sample(); g_s.layout = CDJV_DJ; g_s.extra = (uint8_t)n; g_s.active = (uint8_t)(n % 3); memset(&g_full, 0, sizeof g_full); for (int i = 0; i < CDJV_W * CDJV_H; i++) g_full.px[i] = 0x1234; cdjv_draw(&g_s, &g_full); for (int i = 0; i < CDJV_W * CDJV_DJ_Y; i++) if (g_full.px[i] != 0x1234) { half = 0; break; } }
#define DJ(e) do { sample(); g_s.layout = CDJV_DJ; g_s.extra = (e); } while (0)
    for (int m = 0; m < 2; m++) for (int d = 0; d < 2; d++) {
        int seam = m ? 358 : 349, y0 = d ? seam : CDJV_DJ_Y, y1 = d ? 458 : seam; struct cdjv_deck *k = &g_s.deck[d];
        for (int f = 0; f < 9; f++) {
            DJ(CDJV_X_SECTIONS | (m ? CDJV_X_METER | CDJV_X_STEP : 0)); if (m) { g_s.deck[0].have &= ~(uint32_t)CDJV_PLAY; g_s.deck[1].have &= ~(uint32_t)CDJV_PLAY; if (f == 4 || f == 7 || f == 8) continue; } if (f == 8) k->playing = 0; SHOT(a);
            if (f == 0) { uint8_t *w = g_a[d].bands.p; for (uint32_t i = 0; i < k->band_count * 3; i++) w[i] /= 3; k->load_gen = ++g_gen; }
            if (f == 1) k->elapsed_ms += 61000;
            if (f == 2) k->bpm_x100 += 300;
            if (f == 3) k->pitch_x100 -= 111;
            if (f == 4) k->loaded = 0;
            if (f == 5) { k->have |= CDJV_KEY; k->key[0] = k->key[0] == '1' ? '2' : '1'; }
            if (f == 6) k->loop_active ^= 1;
            if (f == 7) k->pos_smp += 200000;
            if (f == 8) k->playing = 1;
            SHOT(b); if (differ(a, b) < 0) { all = 0; printf("INFO deck %d, field %d is not there\n", d + 1, f); }
            if (!inside(a, b, 0, y0, CDJV_W, y1)) { own = 0; printf("INFO deck %d, field %d is in the other one too\n", d + 1, f); }
        }
        { DJ(m ? CDJV_X_METER : 0); SHOT(a); k->have |= CDJV_MSG; k->msg_bad = 1; memcpy(k->msg, "E-8302 SONG IS NOT READY", 25); SHOT(b); if (differ(a, b) < 0 || !inside(a, b, 52, y0, 334, y1)) says = 0; }
    }
    phase_state(); g_s.layout = CDJV_DJ; g_s.extra = CDJV_X_METER | CDJV_X_STEP; SHOT(a); g_s.deck[0].pos_smp += 21168; SHOT(b); int top = 0, low = 0; for (int x = 64; x < 796; x++) { top += a[244 * CDJV_W + x] != b[244 * CDJV_W + x]; low += a[253 * CDJV_W + x] != b[253 * CDJV_W + x]; } if (!top || low) { meter = 0; printf("INFO the meter's rows: %d and %d changed\n", top, low); }
    DJ(0); g_s.have &= ~(uint32_t)CDJV_FX_ON; g_s.fx_on = 0; g_s.quick.n = 0; g_s.readout[0] = 0; SHOT(a); g_s.have |= CDJV_FX_NAME | CDJV_FX_ON; g_s.fx_on = 1; SHOT(b); if (differ(a, b) < 0 || !inside(a, b, 0, 458, CDJV_W, CDJV_H)) foot = 0;
    check(half, "decks under a picture: nothing is drawn in the upper half, with every extra");
    check(all && own, "waveform, place, time, BPM, tempo, song, key, loop and play: each deck's are there and in its own rows");
    check(says, "an error stands under that deck's title"); check(meter, "the phase meter is above them, deck 1 in the upper row"); check(foot, "Beat FX in the last line");
}
/* both decks above the FX page: its rows are never touched, the waveforms meet, and a line less at the foot is free for the sample pad */
static void test_top(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int below_it = 1, all = 1, less = 1;
    for (int n = 0; n < 256; n++) {
        int end = CDJV_TOP_H - (n & CDJV_X_LESS ? CDJV_LESS_H : 0);
        sample(); g_s.layout = CDJV_TOP; g_s.extra = (uint8_t)n; g_s.active = (uint8_t)(n % 3); memset(&g_full, 0, sizeof g_full); for (int i = 0; i < CDJV_W * CDJV_H; i++) g_full.px[i] = 0x1234;
        cdjv_draw(&g_s, &g_full); for (int i = CDJV_W * end; i < CDJV_W * CDJV_H; i++) if (g_full.px[i] != 0x1234) { below_it = 0; if (n & CDJV_X_LESS) less = 0; break; }
    }
#define TOP(e) do { sample(); g_s.layout = CDJV_TOP; g_s.extra = (e); } while (0)
    for (int d = 0; d < 2; d++) for (int f = 0; f < 4; f++) {
        struct cdjv_deck *k = &g_s.deck[d]; TOP(0); SHOT(a);
        if (f == 0) k->elapsed_ms += 61000;
        if (f == 1) k->bpm_x100 += 300;
        if (f == 2) k->loaded = 0;
        if (f == 3) k->pos_smp += 200000;
        SHOT(b); if (differ(a, b) < 0) { all = 0; printf("INFO deck %d, field %d is not there\n", d + 1, f); }
    }
    check(below_it, "both decks above the FX page: nothing is drawn in its rows, with every extra"); check(less, "nor in the line above them that the sample pad needs");
    check(all, "time, BPM, song and waveform of both decks are there");
}
static void test_meters(void)                                   /* OFF, STEP, SLIDE: the same three in every layout */
{
    static const struct { int y0, y1, x, w; } M[] = { [CDJV_DOUBLE] = { METER + 5, METER + 17, 4 + NUMBER, CDJV_LANE_W - NUMBER }, [CDJV_SINGLE] = { METER + 5, METER + 17, 4 + NUMBER, CDJV_WIDE_W - NUMBER }, [CDJV_STACKED] = { 114, 123, 52 + NUMBER, 744 - NUMBER }, [CDJV_DJ] = { 244, 253, 52 + NUMBER, 744 - NUMBER }, [CDJV_VERTICAL] = { 393, 406, 46, 340 } };      /* VERTICAL: columns, and along them from the top */
#define ALONG(y, x) g_full.px[l == CDJV_VERTICAL ? (M[l].x + (x)) * CDJV_W + (y) : (y) * CDJV_W + M[l].x + (x)]
    static uint16_t none[CDJV_W * CDJV_H]; int off = 1, step = 1, slide = 1, frame = 1;
    for (int l = 0; l < 5; l++) for (int how = 0; how < 3; how++) {
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = how == 0 ? 0 : how == 1 ? CDJV_X_METER | CDJV_X_STEP : CDJV_X_METER; int d = l == CDJV_DOUBLE ? 0 : 1, cell = M[l].w / 4, places = 0, last = -1, wrong = 0;
        for (int i = 0; i < 80; i++) {                          /* this deck a third of a beat behind; four beats, a twentieth at a time */
            double other = 16.02 + i / 20.0, own = other - 0.35; memset(&g_inc, 0, sizeof g_inc);
            beats_at(d ? other : own, d ? own : other); full(&g_s, &g_full, 0);
            uint16_t c = deck_color(d), up = deck_color(!d); int at = -1, top = -1;
            for (int x = 0; x < M[l].w && how; x++) { if (at < 0 && ALONG(M[l].y1, x) == c) at = x; if (top < 0 && ALONG(M[l].y0, x) == up) top = x; }
            if (!how) { int n = 0; for (int x = 0; x < M[l].w; x++) n += ALONG(M[l].y0, x) == up || ALONG(M[l].y1, x) == c; if (n > (l == CDJV_VERTICAL ? 8 : 0)) wrong = 1; continue; }        /* upright the white line is there */
            if (at != last) { places++; last = at; }
            int first = l == CDJV_VERTICAL ? 2 : 0, beat = ((int)floor(own) + first) & 3, lead = ((int)floor(other) + first) & 3;       /* upright the light is on the white line with the first beat, and falls */
            if (how == 1 && (at != beat * cell || top != lead * cell)) wrong = 1;
            if (how == 2 && top != lead * cell) wrong = 1;
        }
        if (!how) { if (wrong) off = 0; SHOT(none); continue; }
        if (how == 1 && (wrong || places != 5)) { step = 0; printf("INFO layout %d: %d places\n", l, places); }
        if (how == 2 && (wrong || last % cell == 0)) { slide = 0; printf("INFO layout %d: slides to %d\n", l, last % cell); }
        g_s.extra = 0; full(&g_s, &g_full, 0); if (differ(none, g_full.px) >= 0) frame = 0;
    }
    check(off && frame, "phase meter OFF: gone, in every layout, and its rows are the waveforms' again");
    check(step, "STEP: a block for each beat and nothing between, each deck its own, in every layout");
    check(slide, "SLIDE: this deck's beat stands beside the other one's as far as it is off, in every layout");
}
/* upright, in VERTICAL: between the waveforms, which give up 14 columns each and nothing else moves; the light falls, and lower = ahead */
static void test_meter_up(void)
{
    static uint16_t a[CDJV_W * CDJV_H]; int only = 1, fall = 1, ahead = 1, line = 1, was = -1;
    phase_state(); g_s.layout = CDJV_VERTICAL; beats_at(16.1, 16.1); g_s.extra = 0; full(&g_s, &g_full, 0); SHOT(a); g_s.extra = CDJV_X_METER; full(&g_s, &g_full, 0);
    for (int i = 0; i < CDJV_W * CDJV_H; i++) if (a[i] != g_full.px[i] && (i / CDJV_W < 46 || i / CDJV_W >= 386 || i % CDJV_W < 100 || i % CDJV_W >= 700)) only = 0;
    #define TOP_OF(x, c) ({ int y_ = 46; while (y_ < 386 && g_full.px[y_ * CDJV_W + (x)] != (c)) y_++; y_; })
    for (int b = 0; b < 8; b++) {
        beats_at(16.1 + b, 16.1 + b); full(&g_s, &g_full, 0); int y = TOP_OF(393, deck_color(0)); if (y != TOP_OF(406, deck_color(1))) ahead = 0;
        if (b % 4 == 0 && !(y <= 46 + 234 && y + 83 > 46 + 234)) line = 0;
        if (was >= 0 && y != (was + 85 >= 386 ? was + 85 - 340 : was + 85)) fall = 0;
        was = y;
    }
    beats_at(16.1, 16.35); full(&g_s, &g_full, 0); if (TOP_OF(406, deck_color(1)) != TOP_OF(393, deck_color(0)) + 21) ahead = 0;
    beats_at(16.4, 16.15); full(&g_s, &g_full, 0); if (TOP_OF(406, deck_color(1)) != TOP_OF(393, deck_color(0)) - 21) ahead = 0;
    int across = 1; for (int x = 136; x < 664; x++) across &= g_full.px[(46 + 234) * CDJV_W + x] == T_TEXT;
    check(only, "VERTICAL: the meter stands between the waveforms, and nothing outside of them moves for it");
    check(fall && line, "it falls a cell with every beat, and is on the white line with the first beat of a bar"); check(across, "the white line goes through it: one line over both decks");
    check(ahead, "in time the lights are at one height; a quarter of a beat ahead = 21 rows lower, behind = higher");
}
/* CLASSIC: no waveforms */
static int whites(void) { int n = 0; for (int i = 44 * CDJV_W; i < FOOT * CDJV_W; i++) n += g_full.px[i] == T_TEXT; return n; }
static void test_classic(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; static const char *const L[] = { "DOUBLE", "SINGLE", "STACKED", "VERTICAL" };
    int bare = 1, free = 1, turn = 1, off = 1, says = 1, dj, cost = 1, near = 1, pulse = 1, hid = 1, on = CDJV_X_CLASSIC | CDJV_X_METER;
    for (int l = 0; l < 4; l++) {
        /* the waveform can be anything, also none: the same picture, and nothing of it painted */
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = (uint8_t)on; full(&g_s, &g_full, 0); SHOT(a); if (g_full.px_new) free = 0;
        for (int d = 0; d < 2; d++) { g_s.deck[d].bands = NULL; g_s.deck[d].band_count = 0; g_s.deck[d].have &= ~(uint32_t)CDJV_WAVE; } full(&g_s, &g_full, 0); if (differ(a, g_full.px) >= 0) bare = 0;
        /* half a turn on: another picture; a whole one, 1.8 s at the same time of the song's bar .. the mark is where it was */
        struct cdjv_deck *k = &g_s.deck[1]; g_s.extra = CDJV_X_CLASSIC; k->have &= ~(uint32_t)(CDJV_ELAPSED | CDJV_TOTAL); full(&g_s, &g_full, 0); SHOT(a);
        uint32_t at = k->pos_smp; k->pos_smp = at + 79380 / 2; full(&g_s, &g_full, 0); if (differ(a, g_full.px) < 0) turn = 0; k->pos_smp = at + 79380; full(&g_s, &g_full, 0); if (differ(a, g_full.px) >= 0) turn = 0;
        /* meter OFF: what the decks' beats do makes no difference */
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = CDJV_X_CLASSIC; beats_at(16.1, 16.1); full(&g_s, &g_full, 0); SHOT(a); g_s.deck[0].nbeats = g_s.deck[1].nbeats = 0; g_s.deck[0].have &= ~(uint32_t)CDJV_GRID; g_s.deck[1].have &= ~(uint32_t)CDJV_GRID; full(&g_s, &g_full, 0); if (differ(a, g_full.px) >= 0) off = 0;
        /* the light: full on the beat, less and less until the next, never as dark as a cell that is not lit */
        int64_t sum[8]; for (int i = 0; i < 8; i++) { phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = (uint8_t)on; beats_at(16.05 + i / 8., 16.05 + i / 8.); full(&g_s, &g_full, 0); sum[i] = 0; for (int p = 44 * CDJV_W; p < FOOT * CDJV_W; p++) sum[i] += g_full.px[p] >> 5 & 63; }
        if (sum[1] < sum[2] * 101 / 100 || sum[2] < sum[3] * 101 / 100 || sum[3] < sum[4] * 101 / 100 || sum[4] < sum[5] || sum[0] < sum[2]) { pulse = 0; printf("INFO %s: light %lld %lld %lld %lld %lld\n", L[l], (long long)sum[0], (long long)sum[1], (long long)sum[2], (long long)sum[3], (long long)sum[4]); }
        /* the words */
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = (uint8_t)on; g_s.deck[1].have &= ~(uint32_t)CDJV_GRID; full(&g_s, &g_full, 0); if (!texts("NO BEAT GRID", T_S, 0, 40, CDJV_W, FOOT) && !texts("NO GRID", T_CHIP, 0, 40, CDJV_W, FOOT) && !texts("NO GRID", T_S, 0, 40, CDJV_W, FOOT)) says = 0;
        memset(&g_s.deck[1], 0, sizeof g_s.deck[1]); full(&g_s, &g_full, 0); if (!texts("NO SONG", T_M, 0, 40, CDJV_W, FOOT) || !texts("BROWSE, THEN LOAD 2", T_S, 0, 40, CDJV_W, FOOT)) says = 0;
        g_s.deck[1].loading = 1; full(&g_s, &g_full, 0); if (!texts("LOADING", T_M, 0, 40, CDJV_W, FOOT) || texts("NO SONG", T_M, 0, 40, CDJV_W, FOOT)) says = 0;
        /* practice: no beat, no number */
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = (uint8_t)on; g_s.deck[0].hide = g_s.deck[1].hide = 2; full(&g_s, &g_full, 0); SHOT(a); g_s.deck[1].bpm_x100 += 700; g_s.deck[1].pitch_x100 += 100; full(&g_s, &g_full, 0); if (differ(a, g_full.px) >= 0 || !texts("BY EAR", T_S, 0, 40, CDJV_W, FOOT) || texts("HIDDEN", T_S, 0, 40, CDJV_W, FOOT) < 2) hid = 0;
        /* the last 15 s: the bar is there and not there, by the quarter of a second */
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = CDJV_X_CLASSIC; k = &g_s.deck[1]; k->elapsed_ms = k->total_ms - 10400; k->pos_smp = (uint32_t)((uint64_t)k->elapsed_ms * 441 / 10); full(&g_s, &g_full, 0); int n0 = whites(); k->elapsed_ms += 250; full(&g_s, &g_full, 0); int n1 = whites(); if (abs(n0 - n1) < 1500) { near = 0; printf("INFO %s: %d, %d white\n", L[l], n0, n1); }
        /* 10 s of play: pixels copied, with and without */
        uint64_t px[2] = { 0, 0 };
        for (int c = 0; c < 2; c++) { sample(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = (uint8_t)(c ? on : CDJV_X_METER); memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc); for (int i = 0; i < 200; i++) { for (int d = 0; d < 2; d++) { g_s.deck[d].pos_smp += 2205; g_s.deck[d].elapsed_ms += 50; } int n = cdjv_draw(&g_s, &g_inc); for (int r = 0; r < n; r++) px[c] += (uint64_t)g_inc.rect[r].w * (uint64_t)g_inc.rect[r].h; } }
        printf("INFO %s: %llu pixels a picture with waveforms, CLASSIC %llu\n", L[l], (unsigned long long)(px[0] / 200), (unsigned long long)(px[1] / 200)); if (px[1] * 2 >= px[0]) cost = 0;
    }
    sample(); g_s.layout = CDJV_DJ; g_s.extra = CDJV_X_METER; full(&g_s, &g_full, 0); SHOT(b); g_s.extra = (uint8_t)on; full(&g_s, &g_full, 0); dj = differ(b, g_full.px) < 0;
    check(bare && free, "CLASSIC, every layout: the waveform is not looked at, and no pixel of one is painted"); check(turn, "the ring: once round in 1.8 s of the song, and the same place again"); check(off, "with the meter OFF nothing shows a beat");
    check(pulse, "a deck's light is full on the beat, then less"); check(says, "NO BEAT GRID, NO SONG, LOADING"); check(hid, "practice: BY EAR, and no number can be read off"); check(near, "the bar blinks at the end of the song");
    check(cost, "it costs less than half of the waveforms"); check(dj, "the decks under VJ View's picture keep their waveforms");
}
/* how easy to read, as WCAG counts it: 1 = the same .. 21 = black on white */
static double light(uint16_t c) { double p[3] = { (c >> 11) / 31., (c >> 5 & 63) / 63., (c & 31) / 31. }, y = 0; static const double W[3] = { .2126, .7152, .0722 }; for (int i = 0; i < 3; i++) y += W[i] * (p[i] <= .04045 ? p[i] / 12.92 : pow((p[i] + .055) / 1.055, 2.4)); return y; }
static double contrast(uint16_t a, uint16_t b) { double x = light(a), y = light(b); return x > y ? (x + .05) / (y + .05) : (y + .05) / (x + .05); }
static int chroma(uint16_t c) { int r = (c >> 11) * 255 / 31, g = (c >> 5 & 63) * 255 / 63, b = (c & 31) * 255 / 31, hi = r > g ? r : g, lo = r < g ? r : g; if (b > hi) hi = b; if (b < lo) lo = b; return hi - lo; }
static void test_neutral(void)             /* the looks of the stock screen: no deck has a colour, the one that plays is light */
{
    int read = 1, grey = 1, pop = 1, apart = 1; uint16_t ink;
    check(DECK_NEUTRAL == 0 && xrr_deck_set_read("") == DECK_NEUTRAL, "deck colours: NEUTRAL without a word in the file");
    for (int s = 0; s < DECK_SETS; s++) { xrr_deck_set = (uint8_t)s; for (int d = 0; d < 4; d++) {
        for (int t = 0; t < DECK_TILES; t++) { uint16_t g = xrr_deck_tile(d, t, &ink); double c = contrast(g, ink); if (c < 4.5) { read = 0; printf("INFO set %d deck %d tile %d: %.1f\n", s, d + 1, t, c); } }
        if (contrast(xrr_deck_color(d), T_INK) < 4.5) { read = 0; printf("INFO set %d deck %d as text: %.1f\n", s, d + 1, contrast(xrr_deck_color(d), T_INK)); } } }
    check(read, "every tile's number and every deck's mark: contrast 4.5 or more, in every set");
    xrr_deck_set = DECK_NEUTRAL; for (int d = 0; d < 4; d++) { if (chroma(xrr_deck_color(d)) > 80) grey = 0; for (int e = 0; e < d; e++) if (contrast(xrr_deck_color(d), xrr_deck_color(e)) < 1.15) apart = 0; for (int t = 0; t < DECK_TILES; t++) if (chroma(xrr_deck_tile(d, t, &ink)) > 80 || xrr_deck_tile(d, t, &ink) != xrr_deck_tile(0, t, &ink)) grey = 0; }
    check(grey && contrast(xrr_deck_color(0), xrr_deck_color(1)) > 1.8 && apart, "NEUTRAL: greys and slate only, the same tile for each deck; the marks of 1 and 2 are light and steel, 3 and 4 between them");
    for (int l = 0; l < 4; l++) for (int on = 0; on < 4; on++) {      /* which of them play */
        phase_state(); g_s.layout = (uint8_t)l; g_s.show = 0; g_s.active = 1; for (int d = 0; d < 2; d++) { g_s.deck[d].loaded = 1; g_s.deck[d].have |= CDJV_PLAY; g_s.deck[d].playing = on >> d & 1; } full(&g_s, &g_full, 0);
        int lit = has(xrr_deck_tile(0, TILE_PLAYS, &ink), 0, 0, 40, CDJV_H) + (l == CDJV_DOUBLE || l == CDJV_VERTICAL ? has(xrr_deck_tile(0, TILE_PLAYS, &ink), 400, 0, 440, CDJV_H) : 0), most = l == CDJV_SINGLE ? on & 1 : (on & 1) + (on >> 1);
        if ((lit > 400) != (most > 0)) { pop = 0; printf("INFO layout %d, playing %d: %d light pixels\n", l, on, lit); }
    }
    check(pop, "the bar of a deck that plays is light, that of one that stands is dark, in every layout");
    for (int l = 0; l < 4; l++) { phase_state(); g_s.layout = (uint8_t)l; g_s.show = 0; g_s.active = 1; g_s.deck[0].playing = 1; cdjv_draw(&g_s, &g_inc); g_s.deck[0].playing = 0; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0); if (differ(g_inc.px, g_full.px) >= 0) pop = 0; }
    check(pop, "it changes at once when the deck stops");
}
static void test_colors(void)
{
    static uint16_t a[CDJV_W * CDJV_H]; int all = 1;
    for (int l = 0; l < 4; l++) {
        phase_state(); g_s.layout = (uint8_t)l; memset(&g_inc, 0, sizeof g_inc); xrr_deck_set = 0; cdjv_draw(&g_s, &g_inc); memcpy(a, g_inc.px, sizeof a);
        for (int s = 1; s <= DECK_SETS; s++) { xrr_deck_set = (uint8_t)(s % DECK_SETS); cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0); if (differ(g_inc.px, g_full.px) >= 0 || (differ(g_inc.px, a) < 0) != (s == DECK_SETS)) all = 0; }
    }
    check(all, "another set of deck colours is there at once, all over the picture, and the first one again");
    test_neutral();
    {   /* a colour of its own for each deck */
        static const char *const W[] = { "mint", "lemon", "cyan", "blue", "pink", "magenta", "violet", "white" }; int words = !xrr_deck_own_read("") && !xrr_deck_own_read("min") && !xrr_deck_own_read("mints") && !xrr_deck_own_read("red"), legible = 1, own = 1, now = 1; uint16_t ink;
        xrr_deck_set = DECK_OWN;
        for (int i = 0; i < 8; i++) { words &= xrr_deck_own_read(W[i]) == i + 1; xrr_deck_own = (uint16_t)((i + 1) * 0x1111); for (int t = 0; t < DECK_TILES; t++) { uint16_t g = xrr_deck_tile(1, t, &ink); if (contrast(g, ink) < 4.5) { legible = 0; printf("INFO %s, tile %d: %.1f\n", W[i], t, contrast(g, ink)); } } if (contrast(xrr_deck_color(1), T_INK) < 4.5) { legible = 0; printf("INFO %s as text: %.1f\n", W[i], contrast(xrr_deck_color(1), T_INK)); } }
        xrr_deck_own = 0; uint16_t d1 = xrr_deck_color(0), d2 = xrr_deck_color(1); xrr_deck_own = 0x0073; own &= xrr_deck_color(0) != xrr_deck_color(1) && xrr_deck_color(0) != d1 && xrr_deck_color(1) != d2; xrr_deck_set = DECK_MINT; own &= xrr_deck_color(0) == d1 && xrr_deck_color(1) == d2;
        for (int l = 0; l < 5; l++) { phase_state(); g_s.layout = (uint8_t)l; xrr_deck_set = DECK_OWN; xrr_deck_own = 0x21; memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc); memcpy(a, g_inc.px, sizeof a); xrr_deck_own = 0x36; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0); if (differ_own(g_inc.px, g_full.px) >= 0 || differ(g_inc.px, a) < 0) now = 0; }
        xrr_deck_set = 0; xrr_deck_own = 0;
        check(words, "deck_color_1: its eight words, and nothing for any other"); check(legible, "each of the eight can be read, as text and as a tile, 4.5 or more"); check(own, "each deck has its own, and that of mint + magenta until it is chosen"); check(now, "another one is there at once, in every layout");
    }
    check(xrr_deck_set_read("neutral") == DECK_NEUTRAL && xrr_deck_set_read("mint-magenta") == DECK_MINT && xrr_deck_set_read("lemon-violet") == DECK_LEMON && xrr_deck_set_read("cyan-pink") == DECK_CYAN && xrr_deck_set_read("custom") == DECK_OWN && !xrr_deck_set_read(""), "the words of the setting");
}
static void test_upright(int rounds)
{
    static uint16_t lying[CDJV_WIDE_W * (CDJV_EXT_MAX + CDJV_THIN_MAX)], up[CDJV_WIDE_W * (CDJV_EXT_MAX + CDJV_THIN_MAX)]; static struct over_cols cols; static struct cdjv_peaks small;
    static const struct { int16_t ext, len; } SIZE[] = { { 130, 340 }, { 95, 300 }, { 92, 300 }, { 69, 300 }, { 50, 300 } };
    const uint16_t NONE = 0x1234; int turned = 1, rows = 1, box = 1, song = 1; unsigned seen = 0; uint32_t px = 0;
    g_rng = 909; state_init();
    for (int n = 0; n < rounds && turned && box && song; n++) {
        int z = (int)below(5), ext = SIZE[z].ext, len = SIZE[z].len, side = below(2) ? 1 : -1, rail = below(2) ? 36 : 0, d = (int)below(2), how = (int)below(3), w = 2 * ext + rail, ow = 40 + (int)below(60);
        step(); g_s.extra = (uint8_t)below(256); memset(&small, 0, sizeof small); if (below(2)) wave_peaks(&g_s.deck[d], &small); if (!below(3)) g_s.deck[d].pos_smp = (uint32_t)below(60000000);          /* far in: bar numbers of three digits */
        struct cdjv_rect r = { (int16_t)below((uint32_t)(CDJV_W - w)), 60, (int16_t)w, (int16_t)len }; struct lane_geom g, l; struct lane_view v; struct ring_key ku, kl;
        upright_geometry(&g, &r, g_s.playhead_q8, side, rail); g.how = how; lane_resolve(&g_s, d, &g, &v); if (!below(6)) v.msg = (uint8_t)(1 + below(5)); seen |= 1u << v.msg;
        memset(&ku, 0, sizeof ku); memset(&kl, 0, sizeof kl); l = g; l.up = l.how = 0;
        lane_ring(&g_s, d, &g, v.first, &small, &ku, up, &px); lane_ring(&g_s, d, &l, v.first, &small, &kl, lying, &px);
        for (int m = 0; m < len; m++) for (int q = 0; q < ext; q++) if (up[m * ext + q] != wave_shade(lying[q * len + m], how)) turned = 0;
        g.how = (how + 1) % 3; if (!lane_ring(&g_s, d, &g, v.first, &small, &ku, up, &px)) turned = 0;         /* the deck is heard now, or no more: all of it anew, and back */
        for (int q = 0; q < ext; q++) if (up[q] != wave_shade(lying[q * len], g.how)) turned = 0;
        g.how = how; lane_ring(&g_s, d, &g, v.first, &small, &ku, up, &px);
        struct cv c = { g_full.px, 0, 0, CDJV_W, CDJV_H, 0 };
        for (int i = 0; i < CDJV_W * CDJV_H; i++) g_full.px[i] = NONE;
        upright_lane(&c, &g, &v, up); box = only_in(g_full.px, NONE, r.x, r.y, w, len);
        v.nmarks = v.nnums = v.msg = v.nparts = 0; memset(&v.sec, 0, sizeof v.sec); v.loop_a = 1; v.loop_b = 0; v.slip = -1; v.slip_off = 0; memset(v.ahead, 0, sizeof v.ahead); memset(&v.plan, 0, sizeof v.plan); v.next.t[0] = 0; memset(v.beat, 0, sizeof v.beat); upright_lane(&c, &g, &v, up);         /* the waveform alone: column m from the bottom is row m */
        for (int m = 0, at = (v.first % len + len) % len; m < len; m++) for (int q = 0; q < ext && (m < v.head - 3 || m > v.head + 2); q++) {
            const uint16_t *o = g_full.px + (r.y + len - 1 - m) * CDJV_W + g.x + ext, want = wave_shade(lying[q * len + (at + m) % len], how);
            if (o[q] != want || o[-1 - q] != want) rows = 0;
        }
        struct over_view o; r.w = (int16_t)ow; struct cdjv_rect rc = upright_cols(&r); memset(&cols, 0, sizeof cols); over_resolve(&g_s, d, &rc, &small, &cols, &o);
        for (int i = 0; i < CDJV_W * CDJV_H; i++) g_full.px[i] = NONE;
        upright_over(&c, &r, &o, &cols, side, how); song = only_in(g_full.px, NONE, r.x, r.y, ow, len);
    }
    check(turned && rows, "upright: the ring is the lying one, turned, in all three brightnesses; every row on the screen is the right moment, the same to both sides");
    check(box && seen == 0x3f, "five sizes, both sides, with and without a strip, with every message: all of the box is drawn, and nothing beside it");
    check(song, "the whole song upright, 40 to 99 wide: the same");
}

/* practice: the tempo is not on the screen, and from level 2 nothing of the waveforms either, in any layout */
static void test_hide(void)
{
    static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H]; int gone = 1, tempo = 1, ear = 1, back = 1;
    for (int l = 0; l < 4; l++) for (int hide = 1; hide < 3; hide++) {
#define NOW(h) do { sample(); g_s.layout = (uint8_t)l; g_s.show = 1; g_s.extra = CDJV_X_OTHER; g_s.deck[0].hide = g_s.deck[1].hide = (uint8_t)(h); } while (0)
        NOW(0); SHOT(a); NOW(hide); SHOT(b); if (differ(a, b) < 0) gone = 0;
        NOW(hide); g_s.deck[1].bpm_x100 += 700; g_s.deck[1].bpm_own_x100 += 300; SHOT(a); if (differ(a, b) >= 0) tempo = 0;
        NOW(hide); g_s.deck[1].pos_smp += 2000; SHOT(a); if ((differ(a, b) < 0) != (hide == 2)) ear = 0;      /* 45 ms on: only the waveform shows that */
        NOW(hide); g_s.zoom_q8 *= 2; SHOT(a); if ((differ(a, b) < 0) != (hide == 2)) ear = 0;      /* nor does the start of the song stand there */
        NOW(0); SHOT(a); NOW(hide); memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc); NOW(0); cdjv_draw(&g_s, &g_inc); if (memcmp(g_inc.px, a, sizeof a)) back = 0;
    }
    check(gone && tempo, "practice: neither the BPM nor the track's own one can be read off, in no layout");
    check(ear, "from level 2 the waveforms are gone");
    check(back, "and after it everything is there again");
    int away = 1, same = 1, waves = 1, step_by = 1;         /* cdjview_hide: no BPM, no key; and the looks BASS and LOUDNESS (the field look) */
    for (int l = 0; l < 4; l++) {
        NOW(0); SHOT(a); NOW(0); g_s.deck[0].no_bpm = g_s.deck[1].no_bpm = 1; SHOT(b); if (differ(a, b) < 0) away = 0;
        NOW(0); g_s.deck[0].no_bpm = g_s.deck[1].no_bpm = 1; g_s.deck[1].bpm_own_x100 += 300; SHOT(a); if (differ(a, b) >= 0) same = 0;
        NOW(0); g_s.deck[0].no_bpm = g_s.deck[1].no_bpm = 1; g_s.deck[1].pos_smp += 2000; SHOT(a); if (differ(a, b) < 0) waves = 0;
        memset(&g_inc, 0, sizeof g_inc);
        for (int i = 0; i < 24; i++) {      /* one after the other without a fresh start: as drawn anew */
            NOW(0); g_s.deck[0].no_bpm = i & 1; g_s.deck[1].no_bpm = i >> 1 & 1; g_s.deck[0].look = (uint8_t)(i % 3 + 1); g_s.deck[1].look = (uint8_t)(i % 4); if (i % 5 == 4) for (int d = 0; d < 2; d++) g_s.deck[d].have &= ~(uint32_t)CDJV_KEY;
            cdjv_draw(&g_s, &g_inc); SHOT(a); if (memcmp(g_inc.px, a, sizeof a)) step_by = 0;
        }
    }
    check(away && same, "Hide: neither the BPM nor the track's own one can be read off, in no layout");
    check(waves, "and the waveforms go on");
    check(step_by, "Hide and the looks of the waveform changed at any moment: the same picture as drawn anew");
}

/* the quick settings: in the last line only, the chosen one always there and on white */
static void test_quick(void)
{
    static uint16_t a[CDJV_W * CDJV_H]; int place = 1, chosen = 1, over = 1; struct cdjv_quick q;
    memset(&q, 0, sizeof q); q.n = CDJV_QUICK;
    for (int i = 0; i < q.n; i++) { q.row[i].kind = (uint8_t)(i % 3); memcpy(q.row[i].label, "SETTING NUMBER1", 16); memcpy(q.row[i].value, "WWWWWWWWWWWWWW", 15); }      /* more than the line holds */
    for (int layout = 0; layout < 4; layout++) for (int i = 0; i < CDJV_QUICK; i++) {
        sample(); g_s.layout = (uint8_t)layout; memcpy(g_s.readout, "JUMP +16", 9); full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
        g_s.quick = q; g_s.quick.at = (uint8_t)i; full(&g_s, &g_full, 0);
        if (!inside(a, g_full.px, 0, FOOT, CDJV_W, CDJV_H)) place = 0;
        int n = 0; for (int x = 0; x < CDJV_W; x++) n += g_full.px[(FOOT + 2) * CDJV_W + x] == T_TEXT;
        if (n < 60) chosen = 0;                                 /* its ground, all of it */
        /* on a picture that is not ours: a panel in one place, its rows below each other, the chosen one on its own white ground */
        static uint16_t p[CDJV_W * CDJV_H]; for (int k = 0; k < CDJV_W * CDJV_H; k++) p[k] = (uint16_t)(k * 40503u >> 3 | 0x2104);
        memcpy(a, p, sizeof a); cdjv_quick_over(&g_s.quick, "VJ VIEW", a);
        int x0 = CDJV_W, x1 = 0, y0 = CDJV_H, y1 = 0, light = 0, first = -1;
        for (int k = 0; k < CDJV_W * CDJV_H; k++) if (a[k] != p[k]) { int x = k % CDJV_W, y = k / CDJV_W; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        for (int y = y0; y <= y1; y++) if (a[y * CDJV_W + x0 + 5] == T_TEXT) { if (first < 0) first = y; light++; }
        if (x1 - x0 > 366 || y0 < 90 || y1 >= CDJV_H || light != 26 || (first - y0) != 26 + 26 * i) over = 0;
    }
    check(place && chosen, "the quick settings: only the last line changes, and the chosen one is on it, also when not all fit");
    /* numbers that no caller sends: more rows than there are, and a chosen one behind them all */
    sample(); g_s.quick = q; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a); g_s.quick.n = 250; g_s.quick.at = 240; full(&g_s, &g_full, 0);
    check(differ(a, g_full.px) < 0, "the quick settings: a chosen row behind the last one there is, is the first");
    check(over, "on another picture: a panel of at most 366 columns that stays inside it, also with twelve rows, and the chosen row is the white one");
    /* every setting there is, with its longest value: in words what each key does, all of it inside the line */
    sample(); memset(&g_s.quick, 0, sizeof g_s.quick); static const char *const W[][2] = { { "PHASE METER", "SLIDE" }, { "WAVEFORM", "3-BAND" }, { "SECTIONS", "" }, { "LAYOUT", "VERTICAL" }, { "ZOOM", "16 BARS" }, { "BAR NUMBERS", "" }, { "OTHER DECK", "" }, { "SECTION NAMES", "REKORDBOX" }, { "DECK LOOK", "WAVEFORMS" }, { "ZOOM", "WHOLE SONG" } };
    static const char *const KEY[] = { "TURN: change", "PUSH: next setting", "BACK: back" }; int words = 1, N = sizeof W / sizeof *W;
    g_s.quick.n = (uint8_t)N; for (int i = 0; i < N; i++) { strcpy(g_s.quick.row[i].label, W[i][0]); strcpy(g_s.quick.row[i].value, W[i][1]); g_s.quick.row[i].kind = W[i][1][0] ? CDJV_Q_VALUE : CDJV_Q_OFF; }
    for (int i = 0; i < N; i++) {
        g_s.quick.at = (uint8_t)i; full(&g_s, &g_full, 0);
        for (int k = 0; k < 3; k++) words &= texts(KEY[k], T_S, 0, FOOT, CDJV_W, CDJV_H) == 1;           /* T_S: T_CHIP has capitals only */
        words &= texts(W[i][0], T_CHIP, 0, FOOT, CDJV_W, CDJV_H) >= 1 && texts(W[i][1][0] ? W[i][1] : "OFF", T_S, 0, FOOT, CDJV_W, CDJV_H) == 1;
        for (int y = FOOT; y < CDJV_H; y++) for (int x = CDJV_W - 8; x < CDJV_W; x++) words &= g_full.px[y * CDJV_W + x] == g_full.px[(FOOT + 1) * CDJV_W + CDJV_W - 1];
        if (!words) { printf("     %s %s\n", W[i][0], W[i][1]); break; }
    }
    check(words, "the line says what turning, PUSH and BACK do now, beside the setting and its value, and nothing is cut off");
    memset(&q, 0, sizeof q); memcpy(a, g_full.px, sizeof a); cdjv_quick_over(&q, "VJ VIEW", a); check(differ(a, g_full.px) < 0, "closed: that picture stays as it is");
}

/* A deck without a song says so once and how to get one; one that loads says LOADING and nothing else */
static void test_empty(void)
{
    static const char *const HOW[2] = { "BROWSE, THEN LOAD 1", "BROWSE, THEN LOAD 2" }; int bar = 1, says = 1, how = 1, load = 1, word = 1, back = 1; static uint16_t a[CDJV_W * CDJV_H];
    for (int l = 0; l < 5; l++) for (int d = 0; d < 2; d++) {
        if (l == CDJV_SINGLE && d) continue;                    /* there the shown deck is the empty one; the other one's box below */
        sample(); g_s.layout = (uint8_t)l; g_s.show = 0; g_s.extra = CDJV_X_METER; memset(&g_s.deck[d], 0, sizeof g_s.deck[d]); full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
        int navy = 0; for (int k = l == CDJV_DJ ? CDJV_DJ_Y * CDJV_W : 0; k < CDJV_W * CDJV_H; k++) navy += g_full.px[k] == T_NAVY;
        int one = navy; g_s.deck[d] = g_s.deck[1 - d]; full(&g_s, &g_full, 0); navy = 0; for (int k = l == CDJV_DJ ? CDJV_DJ_Y * CDJV_W : 0; k < CDJV_W * CDJV_H; k++) navy += g_full.px[k] == T_NAVY;
        bar &= l == CDJV_SINGLE ? !one && navy > 2000 : one > 1000 && navy > one + 1000; memcpy(g_full.px, a, sizeof a);
        int font = l == CDJV_DJ ? T_S : T_M;
        says &= texts("NO SONG", font, 0, 0, CDJV_W, CDJV_H) == 1; how &= texts(HOW[d], T_S, 0, 0, CDJV_W, CDJV_H) == (l != CDJV_DJ);
        memset(&g_s.deck[d], 0, sizeof g_s.deck[d]); g_s.deck[d].loading = 1; full(&g_s, &g_full, 0);
        load &= texts("LOADING", font, 0, 0, CDJV_W, CDJV_H) == 1 && !texts("NO SONG", font, 0, 0, CDJV_W, CDJV_H) && !texts(HOW[d], T_S, 0, 0, CDJV_W, CDJV_H);
        if (!load || !how || !says || !bar) { printf("     layout %d deck %d: bar %d says %d how %d load %d (%d %d)\n", l, d + 1, bar, says, how, load, one, navy); break; }
        g_s.deck[d].loading = 0; cdjv_draw(&g_s, &g_full); back &= differ(a, g_full.px) < 0;
    }
    check(bar, "no song: no bare title bar either"); check(says, "no song: NO SONG, once"); check(how, "and how to get one, with that deck's key; in VJ View the row is too low for it");
    check(load, "a song on its way: LOADING, once, and no NO SONG"); check(back, "and it goes again when there is none after all");
    sample(); g_s.layout = CDJV_SINGLE; g_s.show = 0; g_s.extra = 0; memset(&g_s.deck[1], 0, sizeof g_s.deck[1]); full(&g_s, &g_full, 0); int none = !texts("NO SONG", T_S, 0, 300, CDJV_W, 370);
    g_s.deck[1].loading = 1; full(&g_s, &g_full, 0); check(none && texts("LOADING", T_S, 0, 300, CDJV_W, 370) == 1, "SINGLE: the other deck's box comes while a song loads there, and says it");
    /* the next section's count says of what, in every layout */
    for (int l = 0; l < 4; l++) for (int b = 3; b < 8; b += 2) {
        static struct cdjv_phrase p[2]; sample(); g_s.layout = (uint8_t)l; g_s.show = 0; g_s.extra = CDJV_X_SECTIONS; struct cdjv_deck *k = &g_s.deck[0];
        int64_t at; uint8_t bar4; if (!grid_at(k, k->pos_smp, &at, &bar4)) continue;
        p[0].beat = 0; p[0].kind = CDJV_PHR_BUILD; p[1].beat = (uint16_t)(((at >> 16) / 4 + b) * 4); p[1].kind = CDJV_PHR_CHORUS; k->phrases = p; k->nphrases = 2; k->nticks = 0; k->phrase_end = k->nbeats; k->have |= CDJV_PHRASES; full(&g_s, &g_full, 0);
        char t[24]; int cut = 0; for (int n = b - 1; n <= b + 1; n++) { snprintf(t, sizeof t, "CHORUS IN %d", n); int bare = texts(t, T_CHIP, 0, 0, CDJV_W, CDJV_H); snprintf(t, sizeof t, "CHORUS IN %d BAR", n); if (bare > texts(t, T_CHIP, 0, 0, CDJV_W, CDJV_H) && n > 2) cut = n; }
        if (cut && word) { word = 0; printf("     layout %d: CHORUS IN %d without its word\n", l, cut); }
    }
    check(word, "CHORUS IN 4 BARS: never without the word");
}

#define SAYS(t, font) texts(t, font, 0, FOOT, CDJV_W, CDJV_H)
/* Which COLOR FX and which BEAT FX is set: in the last line of every layout, on or off, and brighter while it is on */
static long bright(int x0, int x1)
{
    long n = 0;
    for (int y = FOOT; y < CDJV_H; y++) for (int x = x0; x < x1; x++) { uint16_t p = g_full.px[y * CDJV_W + x]; n += (p >> 11) * 2 + (p >> 5 & 63) + (p & 31) * 2; }
    return n;
}
static void test_effects(void)
{
    int off = 1, lit = 1, own = 1, room = 1, none; static uint16_t a[CDJV_W * CDJV_H], b[CDJV_W * CDJV_H];
    for (int l = 0; l < 5; l++) {
        sample(); g_s.layout = (uint8_t)l; g_s.quick.n = 0; g_s.readout[0] = 0; g_s.autoplay = 0; g_s.have = CDJV_CFX | CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE | CDJV_FX_ON;
        snprintf(g_s.fx_name, sizeof g_s.fx_name, "Echo"); snprintf(g_s.fx_ch, sizeof g_s.fx_ch, "MASTER"); snprintf(g_s.fx_value, sizeof g_s.fx_value, "1/2 BEAT"); g_s.fx_on = 0; g_s.cfx_name[0] = 0;
        SHOT(a); off &= SAYS("COLOR FX", T_S) == 1 && SAYS("OFF", T_S) == 1 && SAYS("BEAT FX", T_S) == 1 && SAYS("ECHO", T_S) == 1 && SAYS("MASTER", T_S) == 1 && SAYS("1/2 BEAT", T_S) == 1;
        int x0 = CDJV_W, x1 = 0; long was = bright(0, CDJV_W);
        snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "FILTER"); SHOT(b); lit &= SAYS("FILTER", T_S) == 1 && SAYS("OFF", T_S) == 0 && bright(0, CDJV_W) > was + 4000;
        for (int y = FOOT; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) if (a[y * CDJV_W + x] != b[y * CDJV_W + x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; }
        g_s.cfx_name[0] = 0; g_s.fx_on = 1; SHOT(b); lit &= SAYS("ECHO", T_S) == 1 && bright(0, CDJV_W) > was + 4000;
        for (int y = 0; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) if (a[y * CDJV_W + x] != b[y * CDJV_W + x]) own &= y >= FOOT && x > x1;        /* the one that is lit is the one that is on */
        g_s.have &= ~(uint32_t)CDJV_CFX; SHOT(b); none = SAYS("COLOR FX", T_S) == 0 && SAYS("ECHO", T_S) == 1; own &= none;
        /* with all the clocks: nothing runs into the next, and the names stay */
        g_s.have |= CDJV_CFX | CDJV_SET | CDJV_REC; g_s.autoplay = 1; g_s.set_len_s = 0; g_s.set_s = 9000; g_s.rec_s = 9000;
        snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "FILTER"); SHOT(b); room &= SAYS("FILTER", T_S) == 1 && SAYS("ECHO", T_S) == 1 && SAYS("AUTO PLAY", T_S) == 1 && SAYS("REC", T_CHIP) == 1 && SAYS("SET", T_S) == 1;
        snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "CLASSIC SWEEP"); snprintf(g_s.fx_name, sizeof g_s.fx_name, "SPIRAL+FLANGER");      /* the longest we have */
        SHOT(b); room &= SAYS("CLASSIC SWEEP", T_S) == 1 && SAYS("SPIRAL+FLANGER", T_S) == 1 && SAYS("REC", T_CHIP) == 1 && SAYS("SET", T_S) == 1;
        g_s.autoplay = 0; g_s.have &= ~(uint32_t)(CDJV_SET | CDJV_REC); SHOT(b); room &= SAYS("CLASSIC SWEEP", T_S) == 1 && SAYS("SPIRAL+FLANGER", T_S) == 1 && SAYS("MASTER", T_S) == 1 && SAYS("1/2 BEAT", T_S) == 1;
    }
    int lent = 1; static const char *const C[] = { "", "FILTER", "NOISE", "DUB ECHO", "PITCH", "SWEEP", "TREMOLO", "GATE COMP", "FILTER ECHO", "CLASSIC SWEEP" }, *const B[] = { "Delay", "Echo", "Spiral", "Reverb", "Pitch", "Trans", "Roll", "Flanger", "ECHO+GATE" };
    for (unsigned i = 0; i < 10; i++) for (unsigned j = 0; j < 9; j++) for (int on = 0; on < 2; on++) {        /* the line of the Radio, of Deck 3 or of the clip wants its middle */
        sample(); g_s.layout = CDJV_STACKED; g_s.quick.n = 0; g_s.readout[0] = 0; g_s.autoplay = 0; g_s.have = CDJV_CFX | CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE | CDJV_FX_ON | CDJV_SET; g_s.set_len_s = 0; g_s.set_s = 9000;
        snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "%s", C[i]); snprintf(g_s.fx_name, sizeof g_s.fx_name, "%s", B[j]); snprintf(g_s.fx_ch, sizeof g_s.fx_ch, "MASTER"); snprintf(g_s.fx_value, sizeof g_s.fx_value, "1/2 BEAT"); g_s.fx_on = (uint8_t)on;
        char big[16]; snprintf(big, sizeof big, "%s", B[j]); for (char *p = big; *p; p++) if (*p >= 'a') *p = (char)(*p - 32);
        int is_free = cdjv_foot_free(&g_s), clear = 1, long_one = j == 8 && i > 7; g_s.foot_lent = 1; full(&g_s, &g_full, 0); for (int y = 459; y < 479; y++) for (int x = 386; x < 646; x++) clear &= g_full.px[y * CDJV_W + x] == g_full.px[459 * CDJV_W + 640];
        int ok = is_free ? clear && texts(big, T_S, 0, FOOT, 386, CDJV_H) >= 1 && texts(C[i][0] ? C[i] : "OFF", T_S, 0, FOOT, 386, CDJV_H) >= 1 : long_one; if (!ok) printf("INFO lent: %s, %s: free %d, clear %d\n", C[i], big, is_free, clear); lent &= ok; g_s.foot_lent = 0;
    }
    check(lent, "another line wants its middle (Radio, Deck 3): both names stand before it, short, with every effect of the player and ours");
    check(off, "the last line names the COLOR FX and the BEAT FX in every layout, also while both are off");
    check(lit, "and each is brighter while it is on"); check(own, "only the one that is on, and a player that does not say its COLOR FX has no word about it");
    check(room, "the longest names, with REC and SET, and the usual ones with AUTO PLAY too: every one can be read");
}

/* A loop on the whole song too: where it begins and ends, also a short one with the playhead in it, whatever else is there */
static void test_loop_over(void)
{
    static const struct { int x0, y0, x1, y1, from, len, up; } W[4] = { { 4, 366, 324, 456, 4, 320, 0 }, { 4, 366, 708, 456, 4, 704, 0 }, { 52, 46, 796, 108, 52, 744, 0 }, { 0, 46, 96, 386, 385, 340, 1 } };
    int none = 1, there = 1, same = 1, gone = 1; static uint16_t a[CDJV_W * CDJV_H];
    for (int l = 0; l < 4; l++) for (int big = 0; big < 3; big++) for (int stock = 0; stock < 2; stock++) {
        sample(); g_s.layout = (uint8_t)l; g_s.show = 0; g_s.extra = CDJV_X_METER; struct cdjv_deck *k = &g_s.deck[0]; k->ncues = 0; k->blue = (uint8_t)stock; k->loop_active = 0; k->have &= ~(uint32_t)CDJV_LOOP_PTS; k->have |= CDJV_LOOP;
        uint32_t len = (uint32_t)((uint64_t)k->total_ms * 441 / 10); k->pos_smp = len / 2; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
        for (int y = W[l].y0; y < W[l].y1; y++) for (int x = W[l].x0; x < W[l].x1; x++) none &= a[y * CDJV_W + x] != T_LOOP;
        k->loop_active = 1; k->have |= CDJV_LOOP_PTS; k->loop_in_smp = len / 2 - 4000; k->loop_out_smp = k->loop_in_smp + (big == 2 ? len / 4 : big ? 44100 * 5 : 5000); full(&g_s, &g_full, 0);
        int lo = 9999, hi = -1, in = (int)((uint64_t)k->loop_in_smp * (unsigned)W[l].len / len), out = (int)((uint64_t)k->loop_out_smp * (unsigned)W[l].len / len), mid = 0;
        for (int y = W[l].y0; y < W[l].y1; y++) for (int x = W[l].x0; x < W[l].x1; x++) if (g_full.px[y * CDJV_W + x] == T_LOOP) { int c = W[l].up ? W[l].from - y : x - W[l].from; if (c < lo) lo = c; if (c > hi) hi = c; mid++; }
        int ok = lo >= in - 3 && lo <= in && hi >= out - 1 && hi <= (out > in + 4 ? out : in + 4) + 3 && mid > 60; there &= ok;
        if (!ok) printf("     layout %d, loop %d: %d .. %d, wanted %d .. %d, %d pixels\n", l, big, lo, hi, in, out, mid);
        cdjv_draw(&g_s, &g_full); k->pos_smp += len / 100; cdjv_draw(&g_s, &g_full); memcpy(a, g_full.px, sizeof a); full(&g_s, &g_full, 0); same &= differ(a, g_full.px) < 0;      /* the playhead moves on over it */
        k->loop_active = 0; full(&g_s, &g_full, 0); for (int y = W[l].y0; y < W[l].y1; y++) for (int x = W[l].x0; x < W[l].x1; x++) gone &= g_full.px[y * CDJV_W + x] != T_LOOP;
    }
    check(none && there, "a loop on the small waveform of the whole song: where it begins and where it ends, in every layout, also a short one under the playhead");
    check(same, "and the playhead that moves on leaves it whole"); check(gone, "no loop runs: nothing of it there");
}

/* the last seconds of the track: who flashes, how fast, and that it stays in the title bar, the time and SINGLE's box */
static void test_end(void)
{
    static uint16_t a[CDJV_W * CDJV_H];
    int calm = 1, lit = 1, only = 1, rate = 1, inc = 1;
    for (int n = 0; n < 4; n++) {
        int layout = n & 1, d = n >> 1, x = layout ? 4 : CDJV_PANE_X(d), w = layout ? CDJV_WIDE_W : CDJV_LANE_W, edges[2] = { 0, 0 }, last = -1;
        sample(); g_s.layout = (uint8_t)layout; g_s.show = (uint8_t)d; struct cdjv_deck *k = &g_s.deck[d], *o = &g_s.deck[!d];
        k->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY; o->have |= CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY; k->total_ms = o->total_ms = 400000; o->elapsed_ms = 1000; k->playing = o->playing = 1;
        k->elapsed_ms = 370000; full(&g_s, &g_full, 0); if (has(T_END, 0, 0, CDJV_W, CDJV_H)) calm = 0;               /* 30.0 s left: not yet */
        k->playing = 0;
        for (uint32_t left = 250; left < 30000; left += 250) { k->elapsed_ms = 400000 - left; full(&g_s, &g_full, 0); if (has(T_END, 0, 0, CDJV_W, CDJV_H)) calm = 0; }       /* a deck that stands never flashes */
        k->playing = 1; memset(&g_inc, 0, sizeof g_inc);
        for (uint32_t left = 29990; left > 10; left -= 20) {
            k->elapsed_ms = 400000 - left; cdjv_draw(&g_s, &g_inc);
            int on = g_inc.px[30 * CDJV_W + x + 43] == T_END;
            if (last >= 0 && on != last) edges[left < 15000]++;
            last = on;
            if (left % 1000 != 990 && left % 1000 != 490) continue;
            full(&g_s, &g_full, 0xa5); if (differ(g_inc.px, g_full.px) >= 0) inc = 0;
        }
        if (edges[0] < 29 || edges[0] > 31 || edges[1] < 58 || edges[1] > 61) { rate = 0; printf("INFO layout %d deck %d: %d, %d changes\n", layout, d + 1, edges[0], edges[1]); }
        k->elapsed_ms = 400000 - 20250; full(&g_s, &g_full, 0); memcpy(a, g_full.px, sizeof a);
        k->elapsed_ms = 400000 - 20650; full(&g_s, &g_full, 0);
        if (!has(T_END, x + 34, 2, x + w, 42) || !has(T_END, x, DATA, x + 152, DATA + 62)) lit = 0;
        for (int y = 0; y < CDJV_H; y++) for (int c = 0; c < CDJV_W; c++) if (g_full.px[y * CDJV_W + c] == T_END && !(c >= x && c < x + w && y < 42) && !(c >= x && c < x + 200 && y >= DATA && y < DATA + 62)) only = 0;
        if (layout) {                                          /* the one in the box */
            g_s.show = (uint8_t)!d; full(&g_s, &g_full, 0);
            if (!has(T_END, BOX, DATA, BOX_END, DATA + 62) || has(T_END, 0, 0, BOX, CDJV_H)) lit = 0;
        }
    }
    check(calm, "no flash with 30 s left, and none on a deck that stands");
    check(lit && only, "the last 30 s of a playing deck: its title bar and time turn red, in SINGLE also the other deck's box, and nothing else");
    check(rate && inc, "it flashes once a second, for the last 15 s twice, and incremental = full redraw");
}

#include "cdjview_more.h"
#include "cdjview_marks.h"
/* ---------------------------------- garbage --------------------------------- */
static void test_garbage(int rounds)
{
    g_rng = 4242; state_init();
    int bad = -1, inb = 1;
    memset(&g_inc, 0, sizeof g_inc); guards_set(&g_inc); memset(g_shadow, 0, sizeof g_shadow);
    for (int i = 0; i < rounds && bad < 0 && inb; i++) {
        for (int d = 0; d < 2; d++) {
            struct cdjv_deck *k = &g_s.deck[d], old;
            if (!below(20)) load(d, 1 + below(300));
            old = *k;
            uint32_t *w = (uint32_t *)(void *)k;
            for (unsigned j = 0; j < offsetof(struct cdjv_deck, title) / 4; j++) if (below(2)) w[j] = below(3) ? rnd() : below(2) ? 0xffffffffu : 0x80000000u;
            k->title = old.title; k->artist = old.artist; k->load_gen = old.load_gen; k->loaded = old.loaded;
            k->stock = below(2) ? k->bands : NULL; k->stock_count = k->band_count; k->stock_whole = below(2) ? g_whole : NULL;
            k->band_norm = below(2) ? rnd() : 1 + below(700);
            struct cdjv_beat *b = g_a[d].beats.p;
            if (k->nbeats && old.loaded) b[below(old.nbeats)].ms = rnd();                  /* not even sorted */
        }
        g_s.zoom_q8 = (uint16_t)rnd(); g_s.whole = (uint8_t)below(2); g_s.playhead_q8 = (uint16_t)rnd(); g_s.layout = (uint8_t)(below(3) ? below(5) : rnd()); g_s.show = (uint8_t)rnd(); g_s.active = (uint8_t)rnd(); g_s.extra = (uint8_t)(below(2) ? rnd() : 0); g_s.have = rnd(); g_s.ahead = (uint8_t)below(2); quick_set(); if (!below(3)) g_s.quick.n = (uint8_t)rnd(); if (!below(3)) g_s.quick.at = (uint8_t)rnd();
        cdjv_draw(&g_s, &g_inc);
        inb = apply(&g_inc, g_shadow, 999);
        full(&g_s, &g_full, 0xa5);
        bad = differ_own(g_inc.px, g_full.px);
        if (bad < 0) bad = differ_own(g_shadow, g_inc.px);
        if (bad >= 0) printf("INFO garbage round %d differs at x %d y %d\n", i, bad % CDJV_W, bad / CDJV_W);
    }
    check(bad < 0 && inb && guards_ok(&g_inc), "%d frames of garbage numbers: no stray read or write, incremental = full redraw", rounds);
}

/* ---------------------------------- the zoom -------------------------------- */
static void test_small(void)                                     /* the loudest of any stretch, with and without the song in small */
{
    static struct cdjv_peaks q; int ok = 1, sooner = 0;
    static const uint32_t LEN[] = { 1, 7, 8, 9, 300, 60000, 65535, 65536, 65537, 140000 };
    for (unsigned n = 0; n < sizeof LEN / sizeof *LEN; n++) {
        g_rng = 91 + n; load(0, LEN[n]); struct cdjv_deck *k = &g_s.deck[0]; struct xz_layered_data d; wave_painter(k, &d); wave_peaks(k, &q);
        if (!q.shift || (k->band_count >> q.shift) >= CDJV_PEAKS || (LEN[n] == 60000 && q.shift != 3)) ok = 0;
        for (int i = 0; i < 3000; i++) {
            uint32_t a = below(LEN[n]), b = a + below(i & 1 ? 40 : LEN[n] + 2); struct xz_layered_col x, y; memset(&x, 7, sizeof x); memset(&y, 7, sizeof y);
            int rx = xz_layered_heights(&d, a, b, 97, &x), ry = wave_heights(&d, &q, a, b, 97, &y);
            if (rx != ry || memcmp(&x, &y, sizeof x)) ok = 0;
            sooner += b - a >= 2u << q.shift;
        }
    }
    check(ok && sooner > 5000, "the song in small gives the same heights as the song, songs of 1 to 140,000 entries");
}
static int reds(int layout, int *least, int *most, int *odd)                /* the red lines of deck 1's lane: how many, and how far apart */
{
    int n = 0, last = -1, up = layout == CDJV_VERTICAL, was = 0; *least = 9999; *most = *odd = 0;
    for (int i = 0; i < cdjv_lane_length(layout); i++) {
        int x = up ? 399 : layout == CDJV_STACKED ? 52 + i : 4 + i, y = up ? 385 - i : layout == CDJV_STACKED ? 112 + 17 : METER + 17;
        if (up) x = 390;
        if (g_full.px[y * CDJV_W + x] != T_BAR || (i && last == i - 1)) { if (g_full.px[y * CDJV_W + x] == T_BAR) last = i; continue; }
        if (last >= 0) { if (i - last < *least) *least = i - last; if (i - last > *most) *most = i - last; if (was && abs(i - last - was) > 3) ++*odd; was = i - last; }
        last = i; n++;
    }
    return n;
}
/* Waveform: STOCK is one blue wave in every layout: no amber, and lighter where the highs are; back again: the picture from before */
static void test_blue(void)
{
    static uint16_t was[CDJV_W * CDJV_H]; int amber[2] = { 0, 0 }, blue[2] = { 0, 0 }, tones = 0, same = 1; uint8_t seen[32] = { 0 };
    for (int l = 0; l < 4; l++) {
        sample(); g_s.extra = 0; g_s.layout = (uint8_t)l;
        for (int k = 0; k < 3; k++) {
            g_s.deck[0].blue = g_s.deck[1].blue = k == 1; cdjv_draw(&g_s, &g_inc);
            if (!k) memcpy(was, g_inc.px, sizeof was);
            if (k == 2) { same &= !memcmp(was, g_inc.px, sizeof was); continue; }
            for (int y = 145; y < (l == CDJV_STACKED ? 172 : 255); y++) for (int x = 320; x < 388; x++) {
                uint16_t p = g_inc.px[y * CDJV_W + x]; int r = p >> 11, b = p & 31;
                amber[k] += r > 20 && b < 14; if (p != T_LANE && b >= 20 && b > r) { blue[k]++; if (k && !seen[p >> 5 & 31]) { seen[p >> 5 & 31] = 1; tones++; } }
            }
        }
    }
    printf("INFO amber %d before, %d blue; blue %d, %d; %d tones\n", amber[0], amber[1], blue[0], blue[1], tones);
    check(amber[0] > 2000 && amber[1] < amber[0] / 5, "Waveform STOCK: no amber in any layout but that of cues");
    check(blue[1] > blue[0] && tones >= 3, "Waveform STOCK: blue, in lighter and darker tones");
    check(same, "Waveform 3-BAND again: the same picture as before");
}

/* STOCK with the player's own entries: a height and a colour each, the same from the middle to the edge */
static int run_of(uint16_t c, int x, int y, int dx, int dy, int most) { int n = 0; while (n < most && g_full.px[y * CDJV_W + x] == c) { n++; x += dx; y += dy; } return n; }
static void test_stock(void)
{
    enum { N = 40000 }; static uint8_t e[N * 3]; static const uint8_t H[4] = { 26, 0, 52, 13 }; static const uint16_t C[4] = { 0xd9a6, 0x4fe3, 0x067f, 0xfe00 };
    int height = 1, over = 1, none = 1, live = 1, whole = 1;
    for (int l = 0; l < 4; l++) {
        /* one kind all along: its colour and its height, and nothing else */
        for (int k = 0; k < 4; k++) {
            for (int i = 0; i < N; i++) { e[i * 3] = H[k]; e[i * 3 + 1] = (uint8_t)(C[k] >> 8); e[i * 3 + 2] = (uint8_t)C[k]; }
            phase_state(); g_s.layout = (uint8_t)l; g_s.show = 0; g_s.extra = 0; g_s.zoom_q8 = 512; struct cdjv_deck *q = &g_s.deck[0];
            q->loop_active = q->slipping = 0; q->ncues = 0; q->have &= ~(uint32_t)(CDJV_LOOP_PTS | CDJV_CUE | CDJV_HOT); q->have |= CDJV_WAVE; q->blue = 1; q->stock = e; q->stock_count = N;
            if (k == 3) q->bands = NULL;                         /* our own waveform is not read yet, or there is none */
            full(&g_s, &g_full, 0);
            struct lane_geom g; int up = l == CDJV_VERTICAL, best = 0, want;
            int cx = up ? 268 : l == CDJV_STACKED ? 500 : 300, cy = up ? 90 : 0;
            if (!up) { int first = -1, last = -1; for (int y = l == CDJV_STACKED ? 112 : 44; y < 300; y++) if (g_full.px[y * CDJV_W + cx] == C[k]) { if (first < 0) first = y; last = y; if (l == CDJV_STACKED && y > 227) break; } best = first < 0 ? 0 : (last - first) / 2 + 1; }
            else for (int x = 136; x < 400; x++) if (g_full.px[cy * CDJV_W + x] == C[k]) { int n = run_of(C[k], x, cy, 1, 0, 300); best = (n + 1) / 2; break; }
            int ext = l == CDJV_STACKED ? 41 : up ? 120 : 0; (void)g; want = H[k] ? H[k] : 1;
            static int full_h[4]; if (k == 0) full_h[l] = best * 2;                /* 26 of 52: half of it */
            if (k == 0 ? best < 15 : abs(best - (full_h[l] * want / 52 > 1 ? full_h[l] * want / 52 : 1)) > 2) { height = 0; printf("INFO layout %d, height %d: %d rows, all is %d\n", l, H[k], best, full_h[l]); }
            (void)ext;
            if (has(C[k], 0, 0, CDJV_W, 230) < 300) over = 0;
        }
        /* its own whole song: 300 columns, two parts each. Left half high, right half low */
        for (int i = 0; i < 300; i++) { uint8_t *w = g_whole + i * 6; w[0] = i < 150 ? 34 : 12; w[1] = i < 150 ? 17 : 6; w[2] = 0xf8; w[3] = 0x1f; w[4] = 0x07; w[5] = 0xef; }
        g_s.deck[0].stock_whole = g_whole; g_s.deck[0].load_gen++; full(&g_s, &g_full, 0); { int out = has(0xf81f, 0, 0, CDJV_W, FOOT) + has(cv_mix(T_LANE, 0xf81f, 96), 0, 0, CDJV_W, FOOT) + has(cv_mix(T_LANE, 0xf81f, 97), 0, 0, CDJV_W, FOOT), in = has(0x07ef, 0, 0, CDJV_W, FOOT) + has(cv_mix(T_LANE, 0x07ef, 96), 0, 0, CDJV_W, FOOT) + has(cv_mix(T_LANE, 0x07ef, 97), 0, 0, CDJV_W, FOOT);
          if (out < 2000 || in < 2000 || out < in * 8 / 10 || out > in * 13 / 10) { whole = 0; printf("INFO layout %d: outer %d, inner %d\n", l, out, in); } } g_s.deck[0].stock_whole = NULL;
        /* the DJ changes the colour in UTILITY: another copy comes, with another gen */
        g_s.deck[0].bands = g_a[0].bands.p; memset(&g_inc, 0, sizeof g_inc); cdjv_draw(&g_s, &g_inc);
        for (int i = 0; i < N; i++) { e[i * 3 + 1] = 0x03; e[i * 3 + 2] = 0x7f; }
        g_s.deck[0].load_gen++; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0); if (differ(g_inc.px, g_full.px) >= 0 || !has(0x037f, 0, 0, CDJV_W, 230)) live = 0;
        /* and none of it: the blue of our own rule, no hole */
        g_s.deck[0].stock = NULL; g_s.deck[0].stock_count = 0; cdjv_draw(&g_s, &g_inc); full(&g_s, &g_full, 0); int blue = 0; for (int i = 0; i < CDJV_W * 230; i++) { uint16_t p = g_full.px[i]; int is = 0; for (int b = 0; b < 8; b++) is |= p == rrp_stock_blue[STX_BLUE_LANE][b]; blue += is; }
        if (differ(g_inc.px, g_full.px) >= 0 || blue < 1000) none = 0;
    }
    check(height, "Waveform STOCK with the player's entries: a column is as high as the player's, 0 is one row, in every layout, also before our own waveform is read");
    check(over, "and in the player's colour, in the whole song too");
    check(whole, "the whole song as the player draws it: its columns, an outer and an inner part, each in its colour, in every layout");
    check(live, "BLUE or RGB changed on the player: the picture follows");
    check(none, "the player has no entries: blue by our own rule, no hole");
}

static void test_zoom(void)
{
    static const char *const L[] = { "DOUBLE", "SINGLE", "STACKED", "VERTICAL" }; static const int OF[4] = { ZOOM_4, ZOOM_8, ZOOM_8, ZOOM_4 };
    static const struct { const char *w; int by; } OLD[] = { { "near", -1 }, { "normal", 0 }, { "", 0 }, { "far", 1 }, { "nonsense", 0 }, { "3 bars", 0 }, { "0", 0 } };
    int words = 1;
    for (int l = 0; l < 4; l++) {
        for (unsigned i = 0; i < sizeof OLD / sizeof *OLD; i++) if (cdjv_zoom_read(OLD[i].w, l) != OF[l] + OLD[i].by) words = 0;
        for (int z = 0; z < ZOOMS; z++) if (cdjv_zoom_read(cdjv_zoom_word(z), l) != z) words = 0;
        if (cdjv_zoom_read("16", l) != ZOOM_16 || cdjv_zoom_read("song", l) != ZOOM_SONG) words = 0;
    }
    char t[16]; cdjv_zoom_says(t, sizeof t, ZOOM_64); if (strcmp(t, "ZOOM 64 BARS")) words = 0;
    cdjv_zoom_says(t, sizeof t, ZOOM_SONG); if (strcmp(t, "WHOLE SONG")) words = 0;
    check(words, "the zoom's words: each step, those from before, and what nobody knows");

    for (int l = 0; l < 4; l++) {
        int ok = 1, gaps = 1, last_px = 0; g_rng = 15; state_init(); g_s.layout = (uint8_t)l; g_s.extra = 0;
        for (int d = 0; d < 2; d++) { struct cdjv_deck *k = &g_s.deck[d]; load(d, 63000); k->pitch_x100 = 0; k->bpm_x100 = 12500; k->pos_smp = 200 * 44100; k->elapsed_ms = 200000; k->total_ms = 420000; k->loop_active = k->slipping = 0; k->have &= ~(uint32_t)(CDJV_MSG | CDJV_LOOP_PTS); grid_set(d, 12500, 0, 1); cues_set(d, 0); }
        for (int z = 0; z < ZOOMS; z++) {
            int at = -1, a, b, odd; cdjv_zoom_fill(&g_s, z, &at); full(&g_s, &g_full, 0xa5);
            int n = reds(l, &a, &b, &odd), bars = 1 << z;              /* 125 BPM: a bar is 288 entries, the song 218.75 bars */
            if (z == ZOOM_SONG) { if (!g_s.whole || a < 20 || n < 5) ok = 0; }
            else if (g_s.whole || n > bars + 1 || (n > 1 && (b * (n + 1) < cdjv_lane_length(l) * 9 / 10))) ok = 0;
            double width = (double)cdjv_lane_length(l) * g_s.zoom_q8 / 256 / 288;
            if (z < ZOOM_SONG && (width < bars * 0.93 || width > bars * 1.07)) ok = 0;          /* a bar has a whole number of columns: 5 or 6 at 64 bars in VERTICAL */
            if (n > 1 && (a < 18 || b > 2 * a + 4 || odd > 2)) gaps = 0;        /* evenly, never too close; one of them may be under the playhead */
            last_px = n; if (getenv("ZOOMS")) printf("INFO %s %s: %d red lines, %d to %d apart, %.1f bars\n", L[l], cdjv_zoom_word(z), n, n > 1 ? a : 0, b, width);
        }
        check(ok && last_px, "%s: each step shows as many bars as it says, to 7 %%", L[l]);
        check(gaps, "%s: red lines stand evenly and at least 20 columns apart at every step", L[l]);
    }

    /* the whole song: it stands, the playhead goes; far out playing paints nothing or a column or two */
    int ok = 1, still = 1; uint32_t most = 0;
    for (int l = 0; l < 4; l++) {
        int anew = 0; g_rng = 15; state_init(); g_s.layout = (uint8_t)l; g_s.whole = 1; g_s.extra = 0; load(0, 63000); load(1, 40000); cues_set(0, 0); cues_set(1, 0);
        for (int d = 0; d < 2; d++) { g_s.deck[d].have &= ~(uint32_t)(CDJV_MSG | CDJV_LOOP_PTS); g_s.deck[d].slipping = 0; g_s.deck[d].pos_smp = 0; }
        full(&g_s, &g_inc, 0);
        for (int i = 0; i <= 10; i++) {
            uint32_t end = 63000u * CDJV_SMP_PER_ENTRY; g_s.deck[0].pos_smp = i == 10 ? end + 99999 : end / 10 * (unsigned)i; g_s.deck[1].pos_smp = g_s.deck[0].pos_smp / 2;
            cdjv_draw(&g_s, &g_inc); if (g_inc.px_new) still = 0;
            int w = cdjv_lane_length(l), want = i == 10 ? w - 1 : w * i / 10, up = l == CDJV_VERTICAL, near = 0;
            for (int j = -2; j <= 2; j++) { int c = want + j; if (c < 0 || c >= w) continue; if (g_inc.px[up ? (385 - c) * CDJV_W + 300 : (l == CDJV_STACKED ? 170 : LANES + 30) * CDJV_W + (l == CDJV_STACKED ? 52 : 4) + c] == T_HEAD) near = 1; }
            if (!near) ok = 0;
        }
        g_s.whole = 0; g_s.zoom_q8 = 24 * 256; g_s.deck[0].pos_smp = g_s.deck[1].pos_smp = 9000000; full(&g_s, &g_inc, 0);
        for (int i = 0; i < 40; i++) { move(0, 2205); move(1, 2205); cdjv_draw(&g_s, &g_inc); if (g_inc.px_new > 20000 && anew < 2) anew++; else if (g_inc.px_new > most) most = g_inc.px_new; }      /* every 64 beats a deck's columns are counted anew: all of its lane, once */
    }
    check(ok, "the whole song: the playhead is where the song is, from the first column to the last, in every layout");
    check(still && most <= 2 * 2 * CDJV_EXT_MAX * 2, "the whole song stands still while it plays, and 64 bars take at most %u new pixels a picture", most);
    int at = -1, go = 1; g_rng = 3; state_init(); g_s.layout = CDJV_STACKED;
    cdjv_zoom_fill(&g_s, ZOOM_8, &at); unsigned from = g_s.zoom_q8;
    for (int z = ZOOM_1; z < ZOOM_SONG; z++) { cdjv_zoom_fill(&g_s, z, &at); if (at != z || !g_s.bar_px || g_s.whole) go = 0; }
    cdjv_zoom_fill(&g_s, ZOOM_16, &at);
    check(go && g_s.zoom_q8 >= 2 * from * 93 / 100 && g_s.zoom_q8 <= 2 * from * 107 / 100, "a step is there with the next picture, and in every one a bar is a whole number of columns");
    { int was_l = g_s.layout; g_s.layout = was_l == CDJV_STACKED ? CDJV_DOUBLE : CDJV_STACKED; cdjv_zoom_fill(&g_s, ZOOM_2, &at); check(at == ZOOM_2, "another layout: its own zoom at once");
      g_s.layout = (uint8_t)was_l; cdjv_zoom_fill(&g_s, ZOOM_16, &at); }
}

#include "cdjview_sync.h"
#include "cdjview_tempo.h"
#include "cdjview_smooth.h"

/* Automix's mark: in every layout, in the waveform and in the whole song, on the very place of a cue there; dashed, neutral, gone without a trace */
static void test_plan(void)
{
    static uint16_t none[CDJV_W * CDJV_H], cue[CDJV_W * CDJV_H]; int place = 1, own = 1, gone = 1, grey = 1, seen[2] = { 0, 0 };
    for (int l = 0; l < 4; l++) for (int d = 0; d < 2; d++) for (int far = 0; far < 2; far++) {        /* far: only in the whole song */
        sample(); g_s.layout = (uint8_t)l; g_s.show = (uint8_t)d; g_s.extra = CDJV_X_SECTIONS;
        struct cdjv_deck *k = &g_s.deck[d]; for (int i = 0; i < 2; i++) { g_s.deck[i].loop_active = g_s.deck[i].slipping = 0; cues_set(i, 0); g_s.deck[i].have &= ~(uint32_t)CDJV_LOOP_PTS; } relink(d);
        k->plan_smp = far ? k->band_count * CDJV_SMP_PER_ENTRY / 4 * 3 : k->pos_smp + 22000;
        full(&g_s, &g_full, 0); memcpy(none, g_full.px, sizeof none); full(&g_s, &g_inc, 0);
        cues_set(d, 1); struct cdjv_cue *q = g_a[d].cues.p; memset(q, 0, sizeof *q); q->kind = CDJV_CUE_HOT; q->smp = k->plan_smp; q->rgb[1] = 255; relink(d); full(&g_s, &g_full, 0); memcpy(cue, g_full.px, sizeof cue);
        cues_set(d, 0); relink(d); strcpy(k->plan, "MIX"); full(&g_s, &g_full, 0);
        int up = l == CDJV_VERTICAL, a = up ? CDJV_H : CDJV_W, b = up ? CDJV_W : CDJV_H, hits = 0, lines = 0;
        for (int x = 0; x < a; x++) {                    /* the mark's line: many of our white dashes in one column (upright: row); a hot cue's line is on it */
            int dash = 0, line = 0;
            for (int y = 0; y < b; y++) { int i = up ? x * CDJV_W + y : y * CDJV_W + x; dash += g_full.px[i] == T_TEXT && none[i] != T_TEXT; line += cue[i] != none[i]; if (g_full.px[i] != none[i] && chroma(g_full.px[i]) > 24 && g_full.px[i] != T_BG) grey = 0; }
            if (dash < 12) continue;
            lines++; for (int s = -1; s <= 1 && !hits; s++) { int n = 0; for (int y = 0; y < b && x + s >= 0; y++) { int i = up ? (x + s) * CDJV_W + y : y * CDJV_W + x + s; n += cue[i] != none[i]; } hits |= n >= 6; } (void)line;
        }
        if (!lines || !hits) place = 0;
        seen[far] += lines;
        strcpy(k->plan, "MIX"); cdjv_draw(&g_s, &g_inc); if (differ(g_inc.px, g_full.px) >= 0) gone = 0;
        k->plan[0] = 0; memset(k->plan, 0, sizeof k->plan); cdjv_draw(&g_s, &g_inc); if (differ(g_inc.px, none) >= 0) gone = 0;
        for (int i = 0; i < CDJV_W * CDJV_H; i++) if (g_full.px[i] != none[i] && l != CDJV_SINGLE && l != CDJV_STACKED && (i % CDJV_W >= 400) != d) own = 0;
    }
    check(place && seen[0] > seen[1], "Automix's mark is where a hot cue at that place is, in the waveform and in the whole song, in every layout");
    check(grey, "it has no colour"); check(own, "it stays on its own deck's half"); check(gone, "it comes with the plan and goes with it, and leaves nothing behind");
}

int main(int argc, char **argv)
{
    int frames = argc > 1 ? atoi(argv[1]) : 600;
    if (frames < 1) frames = 1;
    for (uint32_t seed = 1; seed <= 4; seed++) test_incremental(seed, frames);
    test_faults();
    test_together();
    test_places();
    test_unknown(); test_signs();
    test_message();
    test_meter();
    test_bars();
    test_text();
    test_ahead(5); test_ahead(11);
    test_loading();
    test_making(); test_ours(); test_agree(); test_sync(); test_tempo(); test_letters();
    test_phrases(5); test_phrases(11);
    test_single(); test_extras(); test_even(); test_stacked(); test_vertical(); test_once(); test_meet(); test_dj(); test_top(); test_meters(); test_meter_up(); test_classic(); test_colors(); test_upright(frames < 1500 ? frames : 1500); test_hide(); test_quick(); test_empty(); test_loop_over(); test_marks(); test_effects();
    test_end(); test_small(); test_blue(); test_stock(); test_zoom(); test_plan();
    test_smooth(frames);
    test_more(); test_garbage(frames);
    printf("INFO canvas %u bytes\n", (unsigned)(sizeof(struct cdjv_canvas) - 4 * CDJV_W * 2 * 2));
    printf("RESULT %s (%d passed, %d failed)\n", g_fail ? "FAIL" : "ALL_PASS", g_pass, g_fail);
    return g_fail != 0;
}
