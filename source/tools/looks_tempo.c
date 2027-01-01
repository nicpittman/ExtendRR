/* looks_tempo.c -- what the waveforms do while a tempo slider moves: films as beat lines over time, and numbers. Not part of the mod.
 * sh tools/looks.sh tempo <folder>. The songs stand at their place (only the lines' distance from the playhead is looked at), 20 pictures a second.
 * In a film one row is one picture, time goes down: a line that stands is straight, one that moves bends. Songs, names and numbers are invented.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "looks_kit.h"
#include "../src/mods/cdjview/cdjview_zoom.h"
#include "../src/mods/deckc/dc_three.h"
#include "../src/mods/deckc/dc_face.h"

enum { N = 120, W3 = 744 };                /* pictures in a film; a lane's columns in STACKED */
static struct cdjv_state s; static struct cdjv_canvas c; static struct desk k; static uint32_t base[3]; static uint16_t film[800 * 480];
struct film { const char *name; double from[3]; int plays, synced, master, takes; double (*slider)(int i); int whose; };        /* bits: decks; from: % at the start; synced: they follow the moved one; takes: at picture 60 this deck becomes MASTER */
static double slow(int i) { return i < 20 ? 0 : i < 100 ? (i - 20) * 6 / 80.0 : 6; }
static double fast(int i) { return i < 30 ? 0 : i < 33 ? (i - 29) * 3.0 : i < 80 ? 9 : i < 83 ? 9 - (i - 79) * 3.0 : 0; }
static double to_fro(int i) { return i < 10 ? 0 : 7.5 * sin((i - 10) * 0.0857); }
static double still(int i) { (void)i; return 0; }
static double crawl(int i) { return i * .02; }
static double to_16(int i) { return i < 10 ? 0 : i < 60 ? (i - 10) * 16 / 50.0 : i < 110 ? (110 - i) * 16 / 50.0 : 0; }
static double by_hand(int i) { return i < 20 ? 0 : i < 100 ? -(i - 20) * 3 / 80.0 : -3; }
static const struct film F[] = {
    { "1-deck-1-MASTER-slowly-others-free",   { 0, 0, 0 }, 7, 0, 0, -1, slow, 0 },
    { "2-deck-1-MASTER-slowly-others-SYNC",   { 0, 0, 0 }, 7, 6, 0, -1, slow, 0 },
    { "3-deck-2-slowly-not-MASTER",           { 0, 0, 0 }, 7, 0, 0, -1, slow, 1 },
    { "4-deck-3-in-hand-slowly",              { 0, 0, 0 }, 7, 0, 0, -1, slow, 2 },
    { "5-deck-1-fast-and-back",               { 0, 0, 0 }, 7, 0, 0, -1, fast, 0 },
    { "6-deck-1-to-and-fro-across-6",         { 0, 0, 0 }, 7, 0, 0, -1, to_fro, 0 },
    { "7-deck-1-slowly-deck-2-stands",        { 0, 0, 0 }, 1, 0, 0, -1, slow, 0 },
    { "8-MASTER-goes-to-deck-2-no-slider",    { 0, 3, 0 }, 7, 0, 0, 1, still, 0 },
    { "9-MASTER-and-its-SYNC-deck-3-free",    { 0, 0, 0 }, 7, 2, 0, -1, slow, 0 },
    { "10-deck-1-very-slowly-0.02-a-picture", { 0, 0, 0 }, 7, 0, 0, -1, crawl, 0 },
    { "11-deck-1-to-16-percent-and-back",     { 0, 0, 0 }, 7, 0, 0, -1, to_16, 0 },
    { "12-deck-2-brought-to-deck-1-by-hand",  { 0, 3, 0 }, 7, 0, 0, -1, by_hand, 1 },
};
static struct cdjv_deck *deck(int d) { return d < 2 ? &s.deck[d] : &lk[2].k; }
static void tempo(int d, double pct)
{
    struct cdjv_deck *q = deck(d); q->bpm_x100 = (uint32_t)lrint(base[d] * (1 + pct / 100)); q->pitch_x100 = (int32_t)lrint(q->bpm_x100 * 10000.0 / q->bpm_own_x100 - 10000);
}
static void begin(int layout, const struct film *f)
{
    lk_make(0, 0, 12600, 12800, 372, "Night Ferry (Extended Mix)", "Salt Harbour", "8A"); lk_make(1, 1, 12800, 12800, 334, "Glass Signal", "Mira Okonedo", "9A"); lk_make(2, 2, 12700, 12800, 351, "Slow Harbour", "The Long Wave", "8A");
    lk_at(0, 420.3); lk_at(1, 164.3); lk_at(2, 68.3); memset(&s, 0, sizeof s); s.deck[0] = lk[0].k; s.deck[1] = lk[1].k; s.layout = (uint8_t)layout; s.playhead_q8 = 84; s.extra = CDJV_X_AIR | CDJV_X_METER; s.active = 1;
    memset(&k, 0, sizeof k);
    for (int d = 0; d < 3; d++) { struct cdjv_deck *q = deck(d); base[d] = 12800; q->playing = f->plays >> d & 1; q->master = d == f->master; q->sync = f->synced >> d & 1; tempo(d, f->from[d]); k.d[d].n = (uint8_t)(d + 1); k.d[d].play = q->playing ? 2 : 1; k.d[d].state = DS_AIR; }
}
int main(int argc, char **a)
{
    if (argc < 2) return 1;
    printf("%-40s %s\n", "STACKED, 8 bars, all at 128.0", "deck: columns the line farthest right moved in all / pictures in which its lines moved; pixels drawn a picture");
    for (unsigned n = 0; n < sizeof F / sizeof *F; n++) {
        const struct film *f = &F[n]; int at = -1, first[3] = { 0 }, was[3], far[3] = { 0 }, moved[3] = { 0 }; static uint8_t old[3][CDJV_WIDE_W]; uint64_t drawn = 0; begin(CDJV_STACKED, f);
        for (int i = 0; i < CDJV_W * CDJV_H; i++) film[i] = T_BG;
        memset(c.priv, 0, sizeof c.priv);
        for (int i = 0; i < N; i++) {
            for (int d = 0; d < 3; d++) if (d == f->whose || f->synced >> d & 1) tempo(d, f->from[d] + f->slider(i));
            if (f->takes >= 0 && i == N / 2) for (int d = 0; d < 3; d++) deck(d)->master = d == f->takes;
            cdjv_zoom_fill(&s, ZOOM_8, &at); cdjv_zoom_third(&s, &lk[2].k); three_draw(&s, &lk[2].k, &k, 0, &c); if (i) drawn += c.px_drawn;
            if (!n && (!i || i == N - 1)) lk_save(a[1], i ? "screen-2-deck-1-at-6-percent" : "screen-1-start", c.px);
            for (int d = 0; d < 3; d++) {
                static struct cdjv_state one; struct lane_geom g; struct lane_view v; const struct cdjv_rect r = { 52, 27, W3, 80 }; one = s; one.deck[d & 1] = *deck(d); lane_geometry(&g, &r, s.playhead_q8, 0); lane_resolve(&one, d & 1, &g, &v);
                int nth = 0, x = 0; for (int q = v.head; q < W3; q++) if (v.beat[q] == 2 && ++nth == 4) x = q;      /* the fourth bar from here */
                if (!i) first[d] = was[d] = x;
                if (abs(x - first[d]) > far[d]) far[d] = abs(x - first[d]);
                if (i && memcmp(old[d], v.beat, W3)) moved[d]++;
                was[d] = x; memcpy(old[d], v.beat, W3);
                for (int q = 0; q < W3; q++) for (int y = 0; y < 1; y++) if (v.beat[q] || q == v.head) film[(d * 160 + 24 + i) * CDJV_W + 28 + q] = q == v.head ? T_HEAD : v.beat[q] == 2 ? CDJV_RGB(255, 60, 50) : CDJV_RGB(110, 120, 140);
            }
        }
        struct cv v = { film, 0, 0, CDJV_W, CDJV_H, 0 };
        for (int d = 0; d < 3; d++) { char t[2] = { (char)('1' + d), 0 }; cv_text(&v, 6, d * 160 + 74, t, T_M, T_TEXT); cv_text(&v, 28, d * 160 + 4, d == f->whose && f->slider != still ? "THIS SLIDER MOVES" : f->synced >> d & 1 ? "FOLLOWS BY SYNC" : f->plays >> d & 1 ? "PLAYS, NOT TOUCHED" : "STANDS, NOT TOUCHED", T_CHIP, d == f->whose ? T_MASTER : T_DIM); }
        lk_save(a[1], f->name, film);
        printf("%-40s 1: %2d /%4d   2: %2d /%4d   3: %2d /%4d   %7llu\n", f->name, far[0], moved[0], far[1], moved[1], far[2], moved[2], (unsigned long long)(drawn / (N - 1)));
    }
    /* every layout, with 1, 2 and 3 decks: in how many of the 119 pictures anything at all changed, and how much was drawn. The numbers on the decks are kept as they are */
    static const char *const LN[] = { "double", "single", "stacked", "vertical" }; static const int L[] = { CDJV_DOUBLE, CDJV_SINGLE, CDJV_STACKED, CDJV_VERTICAL }; static uint16_t old[CDJV_W * CDJV_H];
    printf("\n%-40s pictures that changed / pixels drawn a picture\n%-40s", "every layout, the step it comes with", ""); for (int l = 0; l < 4; l++) printf("%-24s", LN[l]); printf("\n");
    for (int decks = 1; decks < 4; decks++) for (unsigned n = 0; n < sizeof F / sizeof *F; n++) {
        const struct film *f = &F[n]; if (f->whose >= decks) continue;
        printf("%d: %-37s", decks, f->name);
        for (int l = 0; l < 4; l++) {
            int at = -1, ch = 0; uint64_t drawn = 0; begin(L[l], f); for (int d = decks; d < 3; d++) memset(deck(d), 0, sizeof(struct cdjv_deck)); memset(c.priv, 0, sizeof c.priv); memset(c.px, 0, sizeof c.px);
            for (int i = 0; i < N; i++) {
                for (int d = 0; d < decks; d++) if (d == f->whose || f->synced >> d & 1) { tempo(d, f->from[d] + f->slider(i)); if (decks < 3) deck(d)->have &= ~(uint32_t)(CDJV_BPM_OWN); }
                if (f->takes >= 0 && i == N / 2) for (int d = 0; d < decks; d++) deck(d)->master = d == f->takes;
                cdjv_zoom_fill(&s, cdjv_zoom_read("normal", L[l]), &at); if (decks == 3) { cdjv_zoom_third(&s, &lk[2].k); three_draw(&s, &lk[2].k, &k, 0, &c); } else cdjv_draw(&s, &c);
                if (!n && (!i || i == N - 1)) { char name[64]; snprintf(name, sizeof name, "all-%s-%d-%s", LN[l], decks, i ? "end" : "start"); lk_save(a[1], name, c.px); }
                if (i) { drawn += c.px_drawn; ch += memcmp(old, c.px, sizeof old) != 0; } memcpy(old, c.px, sizeof old);
            }
            printf("%4d / %-17llu", ch, (unsigned long long)(drawn / (N - 1)));
        }
        printf("\n");
    }
    return 0;
}
