/* host_deckview_test.c -- ExtendRR: CDJ View with three and four decks (src/mods/decks/deck_rows.c, deck_columns.c) against itself, and
 * the deck demo's picture (src/mods/deckdemo/dd_show.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every picture is drawn twice, with random songs, words and moves: step by step as on the player, and from nothing. They have
 * to be the same, nothing may be written outside the canvas, and every changed pixel has to be in one of the rectangles that are
 * handed on. With a folder as second argument it leaves pictures there (PPM), those of the demo with songs of its own.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include "mods/cdjview/cdjview_upright.h"
#include "mods/decks/deck_scene.h"
void xrr_log(const char *fmt, ...) { (void)fmt; }      /* cdjview_top.c writes one line */
int xrr_cfg(const char *key, char *out, size_t n) { (void)key; (void)out; (void)n; return 0; }      /* cdjview_hide.c asks */

static uint32_t g_r = 1;
static uint32_t rnd(uint32_t n) { g_r ^= g_r << 13; g_r ^= g_r >> 17; g_r ^= g_r << 5; return n ? g_r % n : 0; }
#define ENTRIES 40000
static struct song { uint8_t bands[ENTRIES * 3]; struct cdjv_beat beats[600]; struct cdjv_cue cues[12]; struct cdjv_phrase phr[9]; } g_song[4];
static struct cdjv_canvas g_a, g_b; static uint16_t g_last[CDJV_W * CDJV_H];
static struct cdjv_state g_s; static struct dk_scene g_q;
static const char *const NAME[] = { "Night Ferry (Extended Mix)", "Glass", "", "Slow Harbour and a very long name that goes on and on (Somebody's Remix of the Dub)", "\xc3\x84ther \xe3\x81\x82", "Velvet Static" };

static void new_song(struct cdjv_deck *k, struct song *g)
{
    uint32_t gen = k->load_gen + 1, len = 20 + rnd(240), bpm = 6000 + rnd(12000), cues = rnd(13); memset(k, 0, sizeof *k); k->load_gen = gen;
    if (!rnd(8)) return;
    for (uint32_t i = 0; i < ENTRIES * 3; i++) g->bands[i] = (uint8_t)(rnd(90) * ((i / 3) % 70 < 20 ? 2 : 1));
    k->loaded = 1; k->have = CDJV_TITLE | CDJV_ARTIST | CDJV_PLAY | CDJV_PITCH | CDJV_BPM; k->title = NAME[rnd(6)]; k->artist = NAME[rnd(6)];
    k->total_ms = len * 1000; k->bpm_x100 = bpm; k->pitch_x100 = (int)rnd(3200) - 1600; snprintf(k->key, sizeof k->key, "%u%c", 1 + rnd(12), 'A' + rnd(2));
    if (rnd(8)) k->have |= CDJV_KEY;
    if (rnd(8)) k->have |= CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL;
    if (rnd(8)) { k->have |= CDJV_WAVE; k->bands = g->bands; k->band_count = len * 150 < ENTRIES ? len * 150 : ENTRIES; k->band_norm = 300; } else if (rnd(2)) k->have |= CDJV_WAVE_SOON;
    if (rnd(8)) { k->have |= CDJV_GRID; k->beats = g->beats; for (k->nbeats = 0; k->nbeats < 600; k->nbeats++) { uint32_t ms = 100 + (uint32_t)((uint64_t)k->nbeats * 6000000 / bpm); if (ms > k->total_ms) break; g->beats[k->nbeats] = (struct cdjv_beat){ .ms = ms, .in_bar = (uint8_t)(1 + k->nbeats % 4) }; } }
    k->have |= CDJV_HOT | CDJV_HOT_COLOR | CDJV_CUE | CDJV_MEM | (rnd(2) ? CDJV_HOT_NAME : 0); k->cues = g->cues; k->ncues = cues;
    for (uint32_t i = 0; i < cues; i++) {
        struct cdjv_cue *u = &g->cues[i]; memset(u, 0, sizeof *u);
        u->kind = i < 8 ? CDJV_CUE_HOT : i == 8 ? CDJV_CUE_POINT : CDJV_CUE_MEMORY; u->index = i < 8 ? (uint8_t)i : 0;
        u->smp = rnd(rnd(3) ? len * 44100 : 44100 * 4); u->rgb[0] = (uint8_t)rnd(256); u->rgb[1] = (uint8_t)(64 + rnd(190)); u->rgb[2] = (uint8_t)rnd(256); if (rnd(2)) snprintf(u->name, sizeof u->name, "Drop %u", i);
    }
    if (rnd(2) && k->nbeats > 120) { k->have |= CDJV_PHRASES; k->phrases = g->phr; k->nphrases = 1 + rnd(9); k->phrase_end = k->nbeats; for (uint32_t i = 0; i < 9; i++) g->phr[i] = (struct cdjv_phrase){ (uint16_t)(i * (k->nbeats / 9)), (uint16_t)(1 + rnd(7)) }; }
}
static void place(struct cdjv_deck *k, uint32_t ms) { if (ms > k->total_ms) ms = k->total_ms; k->elapsed_ms = ms; k->pos_smp = (uint32_t)((uint64_t)ms * 441 / 10); }
static uint8_t g_side[2] = { 0, 1 }; static int g_fader[2] = { 1000, 1000 };
static struct cdjv_deck *deck(int i) { return i < 2 ? &g_s.deck[i] : &g_q.song[i]; }
static void change(void)
{
    int i = (int)rnd(4), x = (int)rnd(2), side = (int)rnd(2); struct cdjv_deck *k = deck(i); struct dh_box *b = &g_q.box[side];
    static const char *const SAY[] = { "", "PRESS PLAY 2", "PUSH FADER 1 UP", "NEXT SONG IN 3", "LOADING" };
    switch (rnd(17)) {
    case 16: g_q.silent = (uint8_t)rnd(2); g_q.cross = (int16_t)(rnd(2) ? 1 + rnd(1001) : 0); g_q.foot = rnd(2) ? "DEMO: DECKS 3 AND 4 ARE SILENT" : NULL; snprintf(g_q.foot2, sizeof g_q.foot2, "VERTICAL, 4 DECKS   CPU FREE %u, %u %%", rnd(101), rnd(101)); break;
    case 0: new_song(k, &g_song[i]); if (i > 1) g_q.there[i - 2] = k->loaded; break;
    case 1: if (k->loaded) k->playing = !k->playing; break;
    case 2: if (k->loaded) place(k, rnd(k->total_ms)); break;
    case 3: g_fader[side] = rnd(3) ? (int)rnd(1001) : 0; if (!rnd(4)) g_side[rnd(2)] ^= 1; break;
    case 4: g_q.view[side] = (int8_t)(rnd(2) ? DR_OWN : x); break;
    case 5: g_q.on[side] = (int8_t)(rnd(2) ? DR_OWN : g_q.on[!side] == x ? DR_OWN : x); break;
    case 6: memset(b, 0, sizeof *b); b->song = (int8_t)(rnd(2) ? x : DR_OWN); b->bar = (int16_t)(rnd(2) ? (int)rnd(1001) : -1); b->strong = (uint8_t)rnd(2); snprintf(b->say, sizeof b->say, "%s", SAY[rnd(5)]); if (rnd(2)) snprintf(b->sub, sizeof b->sub, "SHIFT + VINYL: DECK 2"); break;
    case 7: g_q.time[x] = (uint8_t)rnd(7); g_q.soon[x] = (uint8_t)rnd(17); g_q.next = (int8_t)(rnd(3) ? x : -1); break;
    case 8: g_q.tip[x] = (uint8_t)rnd(2); g_q.fits[i] = (uint8_t)rnd(2); break;
    case 9: if (k->loaded && k->have & CDJV_POS) { k->have |= CDJV_LOOP | CDJV_LOOP_PTS | CDJV_LOOP_BEATS; k->loop_active = (uint8_t)rnd(2); k->loop_in_smp = rnd(k->total_ms * 44); k->loop_out_smp = k->loop_in_smp + rnd(300000); k->loop_beats_x32 = 1u << rnd(11); } break;
    case 10: k->have |= CDJV_SLIP; k->slipping = (uint8_t)rnd(2); k->slip_smp = k->pos_smp + rnd(90000); break;
    case 11: if (i < 2) { k->have |= CDJV_MASTER | CDJV_SYNC; k->master = (uint8_t)rnd(2); k->sync = (uint8_t)rnd(2); } break;
    case 12: if (i < 2) { k->have ^= CDJV_MSG; snprintf(k->msg, sizeof k->msg, rnd(2) ? "CANNOT PLAY THIS TRACK(0x3)" : "EMERGENCY LOOP"); k->msg_bad = (uint8_t)rnd(2); } break;
    case 13: g_s.have = CDJV_FX_NAME | CDJV_FX_ON | (rnd(4) ? 0 : CDJV_REC) | (rnd(2) ? CDJV_CFX | CDJV_FX_CH | CDJV_FX_VALUE : 0); snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "%s", rnd(2) ? "" : "CLASSIC SWEEP"); snprintf(g_s.fx_ch, sizeof g_s.fx_ch, "MASTER"); snprintf(g_s.fx_value, sizeof g_s.fx_value, "1/2 BEAT"); snprintf(g_s.fx_name, sizeof g_s.fx_name, rnd(2) ? "Echo" : "Filter"); g_s.fx_on = (uint8_t)rnd(2); g_s.rec_s = rnd(4000); break;
    case 14: k->pitch_x100 = (int)rnd(3200) - 1600; break;
    case 15: g_q.load[x] = (uint8_t)rnd(101); break;
    }
    dk_hands(&g_q, g_side, g_fader);
}
static int guards(const struct cdjv_canvas *c) { static const uint16_t zero[CDJV_W * 2]; return !memcmp(c->guard0, zero, sizeof zero) && !memcmp(c->guard1, zero, sizeof zero) && !memcmp(c->guard2, zero, sizeof zero) && !memcmp(c->guard3, zero, sizeof zero); }
static int save(const char *name, const uint16_t *px)
{
    FILE *f = fopen(name, "wb"); if (!f) return 0; fprintf(f, "P6 %d %d 255\n", CDJV_W, CDJV_H);
    for (int i = 0; i < CDJV_W * CDJV_H; i++) { fputc((px[i] >> 11) * 255 / 31, f); fputc((px[i] >> 5 & 63) * 255 / 63, f); fputc((px[i] & 31) * 255 / 31, f); }
    return fclose(f);
}
/* cdjview_upright.c alone, as CDJ View wants it for decks 1 and 2: 260 x 340 with a strip of 36, the whole song 94 wide with letters. Nothing outside of it is touched */
static int alone(int steps, const char *out)
{
    static struct cdjv_canvas c; static struct ring_key key[2]; static struct over_cols cols[2]; static uint8_t left[CDJV_W * CDJV_H]; int bad = 0;
    for (int t = 0; t < steps; t++) {
        change();
        for (int d = 0; d < 2; d++) { struct cdjv_deck *k = &g_s.deck[d]; if (k->loaded && k->playing) place(k, k->elapsed_ms + 33); }
        for (int fill = 0x55; fill; fill = fill == 0x55 ? 0xaa : 0) {          /* on two grounds: a cue may have the colour of one */
        memset(c.px, fill, sizeof c.px);
        for (int d = 0; d < 2; d++) {
            struct lane_geom g = { .x = d ? 402 : 138, .y = 46, .w = 340, .h = 260, .ext = 130, .head = 111, .up = 1, .side = d ? 1 : -1, .how = (int)rnd(3), .rail = 36 };
            struct lane_view lv; struct over_view o; struct cdjv_rect r = { (int16_t)(d ? 702 : 4), 46, 94, 340 };
            struct cv v = { c.px, 0, 46, CDJV_W, 386, 0 }; uint16_t *ring = c.ring + d * 340 * 130;
            lane_resolve(&g_s, d, &g, &lv); if (lv.msg != 1 && lv.msg != 2) lane_ring(&g_s, d, &g, lv.first, &c.peaks[d], &key[d], ring, &c.px_new);
            v.x0 = d ? 402 : 102; v.x1 = d ? 698 : 398; upright_lane(&v, &g, &lv, ring);
            over_resolve(&g_s, d, &(struct cdjv_rect){ 0, 0, 340, (int16_t)(UPRIGHT_EXT(r.w) + OVER_FRAME) }, &c.peaks[d], &cols[d], &o);
            v.x0 = r.x; v.x1 = r.x + r.w; upright_over(&v, &r, &o, &cols[d], g.side, g.how);
        }
        for (int i = 0; i < CDJV_W * CDJV_H; i++) {
            int x = i % CDJV_W, y = i / CDJV_W, in = y >= 46 && y < 386 && ((x >= 4 && x < 98) || (x >= 102 && x < 398) || (x >= 402 && x < 698) || (x >= 702 && x < 796)), same = c.px[i] == fill * 0x101;
            if (fill == 0x55) left[i] = (uint8_t)same; else same &= left[i];
            if (in ? fill == 0x55 || !same : same) continue;
            if (!bad++) printf("alone, step %d: %s at %d, %d\n", t, in ? "not drawn" : "drawn outside", x, y);
            break;
        }
        }
        if (!guards(&c)) bad++;
        if (out && t % (steps / 4 + 1) == steps / 9) { char n[300]; snprintf(n, sizeof n, "%s/alone-%d.ppm", out, t); save(n, c.px); }
    }
    printf("cdjview_upright.c alone, 2 columns with a strip: %d steps\n", steps); return bad;
}
/* what a picture costs while all decks play, next to CDJ View's own two screens */
/* are the peaks of deck 1's whole song there? The steps above compare pictures with each other, so they do not see what is missing in all */
static int peaks(const struct cdjv_canvas *c, int w)
{
    static const struct cdjv_rect AT[5] = { { 0, 0, 0, 0 }, { 52, 128, 744, 23 }, { 52, 98, 744, 18 }, { 269, 46, 60, 300 }, { 203, 46, 40, 300 } };
    int n = 0, all = AT[w].w * AT[w].h;
    for (int y = AT[w].y; y < AT[w].y + AT[w].h; y++) for (int x = AT[w].x; x < AT[w].x + AT[w].w; x++) n += c->px[y * CDJV_W + x] != T_LANE && c->px[y * CDJV_W + x] != T_BG;
    if (w && n * 10 < all) { printf("  the whole song has no peaks: %d of %d pixels\n", n, all); return 1; }
    return 0;
}
static int cost(void)
{
    int bad = 0;
    static struct cdjv_canvas c; static const char *const WHAT[] = { "CDJ View, both decks", "rows, 3 decks", "rows, 4 decks", "upright, 3 decks", "upright, 4 decks" };
    for (int i = 0; i < 4; i++) { struct cdjv_deck *k = deck(i); do new_song(k, &g_song[i]); while (!k->loaded || k->total_ms < 120000 || !(k->have & CDJV_WAVE) || !(k->have & CDJV_GRID) || !(k->have & CDJV_POS)); k->playing = 1; place(k, 40000 + (uint32_t)i * 7000); }
    memset(g_q.box, 0, sizeof g_q.box); g_q.box[0].song = g_q.box[1].song = g_q.on[0] = g_q.on[1] = g_q.view[0] = g_q.view[1] = DR_OWN; g_fader[0] = g_fader[1] = 1000; dk_hands(&g_q, g_side, g_fader); g_s.have = CDJV_FX_NAME;
    for (int w = 0; w < 5; w++) {
        uint64_t area = 0, px = 0; clock_t t = 0; g_q.there[0] = 1; g_q.there[1] = (uint8_t)!(w & 1); cdjv_reset(&c);
        for (int f = 0; f < 600; f++) {
            for (int i = 0; i < 4; i++) place(deck(i), 40000 + (uint32_t)i * 7000 + (uint32_t)f * 50);
            clock_t a = clock(); if (!w) cdjv_draw(&g_s, &c); else (w < 3 ? dk_rows_draw : dk_columns_draw)(&g_s, &g_q, &c); t += clock() - a;
            for (uint32_t i = 0; i < c.nrects; i++) area += (uint64_t)c.rect[i].w * (uint64_t)c.rect[i].h;
            px += c.px_drawn;
        }
        printf("  %-22s %6llu pixels written, %6llu handed on, %3.0f us here\n", WHAT[w], (unsigned long long)(px / 600), (unsigned long long)(area / 600), (double)t * 1e6 / CLOCKS_PER_SEC / 600);
        bad += peaks(&c, w);
    }
    return bad;
}
/* ---- the demo's picture: the real dd_show.c, with songs that are only numbers ---- */
#include "mods/keys/keys.h"
int xrr_keys_index(const char *t) { int n = atoi(t); return n < 1 || n > 12 ? -1 : 2 * (n - 1) + (strchr(t, 'B') != NULL); }
void xrr_keys_text(const char *in, char *out, size_t cap) { snprintf(out, cap, "%s", in); }
#include "../src/mods/deckdemo/dd_show.c"
pthread_mutex_t dd_about_m = PTHREAD_MUTEX_INITIALIZER;
static struct cdjv_deck g_two[2]; static int g_there[2] = { 1, 1 }, g_free[2] = { 38, 41 };
void dd_play_scene(struct dk_scene *q) { for (int x = 0; x < 2; x++) { q->song[2 + x] = g_two[x]; q->there[x] = (uint8_t)g_there[x]; q->load[x] = 100; q->time[x] = DK_T_IN; } }
void dd_play_free(int f[2]) { f[0] = g_free[0]; f[1] = g_free[1]; }
/* a dance track of our own: kick, bass off the beat, hats, in parts of 16 bars */
static void track(struct cdjv_deck *k, struct song *g, const char *title, const char *artist, const char *key, uint32_t bpm, int pitch, uint32_t secs, uint32_t at, int kind)
{
    static const uint8_t ON[3][8] = { { 1, 3, 7, 7, 2, 7, 7, 1 }, { 1, 1, 7, 3, 2, 7, 7, 3 }, { 2, 3, 3, 7, 7, 6, 7, 1 } };
    uint32_t n = secs * 150 < ENTRIES ? secs * 150 : ENTRIES; memset(k, 0, sizeof *k);
    k->nbeats = 0; for (uint32_t b = 0; b < 600; b++) { uint32_t ms = 120 + (uint32_t)((uint64_t)b * 6000000 / bpm); if (ms >= secs * 1000) break; g->beats[b] = (struct cdjv_beat){ .ms = ms, .in_bar = (uint8_t)(b % 4 + 1) }; k->nbeats++; }
    for (uint32_t i = 0; i < n; i++) {
        double beat = (i / 150.0 - 0.12) * bpm / 6000.0, f = beat - floor(beat); int bar = (int)floor(beat / 4), on = ON[kind][(bar / 16) & 7]; if (beat < 0) { f = 1; on = 0; }
        double low = on & 1 ? 118 * exp(-f * 4.5) : 0, bass = on & 2 ? 62 * exp(-fabs(f - 0.5) * 5) : 0, mid = on & 2 ? 30 + 16 * sin(beat * 1.57 + kind) + (kind == 1 ? 14 * (f > 0.5) : 0) : 8, hi = on & 4 ? 34 * exp(-fmod(f + 0.5, 0.5) * 11) : 3;
        g->bands[i * 3] = (uint8_t)(low > bass ? low : bass); g->bands[i * 3 + 1] = (uint8_t)mid; g->bands[i * 3 + 2] = (uint8_t)hi;
    }
    k->loaded = k->playing = 1; k->load_gen = at + 1; k->title = title; k->artist = artist; snprintf(k->key, sizeof k->key, "%s", key);
    k->have = CDJV_TITLE | CDJV_ARTIST | CDJV_KEY | CDJV_PLAY | CDJV_PITCH | CDJV_BPM | CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_WAVE | CDJV_GRID | CDJV_MIX;
    k->bands = g->bands; k->band_count = n; k->band_norm = 200; k->beats = g->beats; k->total_ms = secs * 1000; k->pitch_x100 = pitch; k->bpm_x100 = (uint32_t)((int64_t)bpm * (10000 + pitch) / 10000); k->level = 256;
    place(k, g->beats[at].ms + 190);
}
static int demo(const char *out)
{
    int bad = 0; struct cdjv_state s; char n[300]; memset(&s, 0, sizeof s);
    track(&s.deck[0], &g_song[0], "Night Ferry (Extended Mix)", "Harbour Lights", "8A", 12400, 161, 262, 262, 0); track(&s.deck[1], &g_song[1], "Glass Signal", "Vera Lund", "9A", 12600, 0, 255, 134, 1);
    track(&g_two[0], &g_song[2], "Slow Harbour", "Kelp", "8B", 12500, 80, 240, 198, 2); track(&g_two[1], &g_song[3], "Velvet Static", "Mono Lake", "3A", 12700, -79, 230, 70, 0);
    s.deck[0].master = 1; s.deck[0].have |= CDJV_MASTER; s.deck[1].sync = 1; s.deck[1].have |= CDJV_SYNC;
    uint16_t *px = dd_show_open(); if (!px) return 1;
    for (int l = 0; l < DD_LAYOUTS; l++) for (int c = 0; c < 3; c++) {
        static uint16_t was[CDJV_W * CDJV_H]; int cross = c == 0 ? 630 : c == 1 ? 0 : -1, lit = 0, red = 0; g_there[1] = dd_decks(l) == 4;
        dd_show_draw(&s, l, 1, cross, 0); memcpy(was, px, sizeof was);
        for (int y = CDJV_H - 22; y < CDJV_H; y++) for (int x = 0; x < 330; x++) lit += px[y * CDJV_W + x] == T_WARN;
        if (lit < 300) { bad++; printf("%s: the line DEMO is not there (%d)\n", DD_NAME[l], lit); }
        /* no red bar beside deck 3 or 4: red is what the room hears. Decks 1 and 2 have theirs */
        for (int i = 0; i < CDJV_W * (CDJV_H - 22); i++) red += px[i] == T_AIR;
        s.deck[0].level = s.deck[1].level = 0; dd_show_draw(&s, l, 1, cross, 0); int left = 0; for (int i = 0; i < CDJV_W * (CDJV_H - 22); i++) left += px[i] == T_AIR; s.deck[0].level = s.deck[1].level = 256;
        if (!red || left) { bad++; printf("%s: red says heard, %d with the faders up, %d with them down\n", DD_NAME[l], red, left); }
        dd_show_draw(&s, l, 1, cross, 0); if (memcmp(was, px, sizeof was)) { bad++; printf("%s: not the same picture again\n", DD_NAME[l]); }
        s.whole = 1; s.zoom_q8 = 2560; s.extra ^= CDJV_X_METER | CDJV_X_OTHER; dd_show_draw(&s, l, 1, cross, 0); if (memcmp(was, px, sizeof was)) { bad++; printf("%s: the zoom of CDJ View (WHOLE SONG) changes the demo, which has its own\n", DD_NAME[l]); } s.whole = 0; s.extra ^= CDJV_X_METER | CDJV_X_OTHER;
        if (out && !c) { snprintf(n, sizeof n, "%s/demo-%d.ppm", out, l); save(n, px); }
    }
    /* nothing loaded anywhere, nothing known: it draws, and says so */
    memset(&s, 0, sizeof s); memset(g_two, 0, sizeof g_two); g_there[0] = g_there[1] = 1; g_free[0] = g_free[1] = -1;
    for (int l = 0; l < DD_LAYOUTS; l++) for (int z = -1; z < 4; z++) dd_show_draw(&s, l, z, 1000, z & 1);
    dd_show_close(); dd_show_draw(&s, 0, 1, 0, 1); dd_show_close();
    return bad;
}
/* the last line: both effects at the left and the keys of this page at the right have room between them, whatever is on */
static int foot(void)
{
    int bad = 0;
    for (int up = 0; up < 2; up++) for (int k = 0; k < 8; k++) {
        int w = cv_text_w("SHIFT + DECK 1/2: DECKS 3 AND 4", T_S), ink = 0; memset(&g_s, 0, sizeof g_s); memset(&g_q, 0, sizeof g_q); cdjv_reset(&g_a);
        g_s.zoom_q8 = 640; g_s.playhead_q8 = 84; g_q.on[0] = g_q.on[1] = g_q.view[0] = g_q.view[1] = DR_OWN; g_q.next = -1; g_q.there[0] = g_q.there[1] = 1;
        g_s.have = CDJV_CFX | CDJV_FX_NAME | CDJV_FX_ON | CDJV_FX_CH | CDJV_FX_VALUE; snprintf(g_s.cfx_name, sizeof g_s.cfx_name, "%s", k & 1 ? k & 4 ? "CLASSIC SWEEP" : "FILTER" : ""); snprintf(g_s.fx_name, sizeof g_s.fx_name, k & 4 ? "Roll+Crush" : "Echo"); g_s.fx_on = k >> 1 & 1; snprintf(g_s.fx_ch, sizeof g_s.fx_ch, "MASTER"); snprintf(g_s.fx_value, sizeof g_s.fx_value, "1/2 BEAT");
        (up ? dk_columns_draw : dk_rows_draw)(&g_s, &g_q, &g_a);
        for (int y = CDJV_H - 21; y < CDJV_H - 1; y++) for (int x = CDJV_W - 10 - w - 8; x < CDJV_W - 10 - w - 1; x++) ink += g_a.px[y * CDJV_W + x] != T_PANEL;
        if (ink) { bad++; printf("the last line, %s, effects %d: %d points of them reach the keys at the right\n", up ? "upright" : "rows", k, ink); }
    }
    return bad;
}
int main(int argc, char **argv)
{
    int steps = argc > 1 ? atoi(argv[1]) : 400, bad = 0; const char *out = argc > 2 ? argv[2] : ".";
    for (int up = 0; up < 2; up++) {
        int (*draw)(const struct cdjv_state *, const struct dk_scene *, struct cdjv_canvas *) = up ? dk_columns_draw : dk_rows_draw;
        uint64_t px = 0, area = 0, frames = 0; double run = 0, full = 0; int wrong = 0;
        memset(&g_s, 0, sizeof g_s); memset(&g_q, 0, sizeof g_q); g_r = 20261223u + (uint32_t)up; g_s.zoom_q8 = 640; g_s.playhead_q8 = 84; g_q.on[0] = g_q.on[1] = g_q.view[0] = g_q.view[1] = DR_OWN; g_q.next = -1; g_q.box[0].song = g_q.box[1].song = DR_OWN;
        for (int i = 0; i < 4; i++) { new_song(deck(i), &g_song[i]); if (i > 1) g_q.there[i - 2] = deck(i)->loaded; }
        for (int t = 0; t < steps && wrong < 3; t++) {
            for (int i = 0; i < 4; i++) { struct cdjv_deck *k = deck(i); if (k->loaded && k->playing) place(k, k->elapsed_ms + 33); }
            int calm = rnd(3) != 0; if (!calm) change();
            if (!g_q.there[0] && !g_q.there[1]) continue;
            memcpy(g_last, g_a.px, sizeof g_last);
            clock_t c0 = clock(); draw(&g_s, &g_q, &g_a); clock_t c1 = clock(); cdjv_reset(&g_b); memset(g_b.px, 0x55, sizeof g_b.px); draw(&g_s, &g_q, &g_b); clock_t c2 = clock();
            if (calm) { run += (double)(c1 - c0); px += g_a.px_drawn; frames++; for (uint32_t i = 0; i < g_a.nrects; i++) area += (uint64_t)g_a.rect[i].w * (uint64_t)g_a.rect[i].h; } full += (double)(c2 - c1);
            const char *why = NULL; int at = -1;
            for (int i = 0; i < CDJV_W * CDJV_H && !why; i++) {
                if (g_a.px[i] != g_b.px[i]) { why = "differs from the whole picture"; at = i; }
                else if (g_a.px[i] != g_last[i]) {
                    int in = 0, x = i % CDJV_W, y = i / CDJV_W;
                    for (uint32_t r = 0; r < g_a.nrects && !in; r++) in = x >= g_a.rect[r].x && x < g_a.rect[r].x + g_a.rect[r].w && y >= g_a.rect[r].y && y < g_a.rect[r].y + g_a.rect[r].h;
                    if (!in) { why = "changed outside of the rectangles"; at = i; }
                }
            }
            if (!guards(&g_a) || !guards(&g_b)) why = "wrote outside the canvas";
            if (why) { char n[300]; wrong++; bad++; printf("%s, step %d: %s, at %d, %d\n", up ? "upright" : "rows", t, why, at % CDJV_W, at / CDJV_W); snprintf(n, sizeof n, "%s/bad%d%d-a.ppm", out, up, wrong); save(n, g_a.px); snprintf(n, sizeof n, "%s/bad%d%d-b.ppm", out, up, wrong); save(n, g_b.px); memcpy(g_a.px, g_b.px, sizeof g_a.px); }
            if (argc > 2 && !why && t % (steps / 6 + 1) == steps / 7) { char n[300]; snprintf(n, sizeof n, "%s/view-%s-%d.ppm", out, up ? "upright" : "rows", t); save(n, g_a.px); }
        }
        printf("%s: %d steps; a quiet picture writes %llu pixels and hands on %llu; here %.0f us, from nothing %.0f us\n", up ? "upright" : "rows", steps, (unsigned long long)(px / (frames ? frames : 1)), (unsigned long long)(area / (frames ? frames : 1)), run / (double)frames * 1e6 / CLOCKS_PER_SEC, full / steps * 1e6 / CLOCKS_PER_SEC);
    }
    bad += foot(); bad += alone(steps, argc > 2 ? out : NULL); bad += cost(); bad += demo(argc > 2 ? out : NULL);
    printf("RESULT %s: view test, %d faults\n", bad ? "FAILED" : "ALL_PASS", bad);
    return bad != 0;
}
