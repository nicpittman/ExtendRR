/* host_alldecks_test.c -- ExtendRR: a line for every deck there is: under the menu (menu/deckline.c, full_draw.c, deckcol.h) with 2, 3 and
 * 4 decks, the numbers in front of a song in the lists (browse/brw_look.h) and in a warning (warn/warn_draw.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The extra decks are made up here: ask/dc_line.h says how a screen asks for them. ALLDECKS_PICS=<folder> writes the pictures (PPM).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/xrr.h"
#include "../src/platform/decks.h"
#include "../src/ui/ui.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/mods/menu/deckline.c"
static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* ---- the player's two decks and the extra ones ---- */
static struct { int st, kind, elapsed, total, plays, level; uint32_t id, bpm; const char *title; } P[2];
static int t_decks = 2; static struct xdeck X[2]; static int t_file;
int xrr_decks(void) { return t_decks; }
int xrr_xdeck(int d, struct xdeck *o) { if (d < 2 || d >= t_decks) return 0; *o = X[d - 2]; return 1; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = (uint32_t)P[d].st; *kind = P[d].kind; *id = P[d].id; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; o->elapsed_ms = P[d].elapsed; o->total_ms = P[d].total; o->playing = P[d].plays; return 0; }
float rrp_deck_bpm(int d, unsigned *raw, int *unit) { *raw = P[d].bpm; *unit = 1; return (float)P[d].bpm / 100; }
int rrp_deck_mix(int d, struct rrp_mix *m) { memset(m, 0, sizeof *m); m->level = (uint16_t)P[d].level; return 0; }
int rrp_deck_path(int d, char *p, size_t n) { return snprintf(p, n, "/made-up/deck-%d.%s", d + 1, t_file ? "flac" : "mp3") >= (int)n ? -1 : 0; }
int rrp_stock_deck_message(int d) { (void)d; return 0; }
int xrr_browse_track(int kind, uint32_t id, char *t, char *a, size_t n) { (void)kind; a[0] = 0; snprintf(t, n, "%s", id == 1 ? P[0].title : P[1].title); return 0; }
static int t_file;
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "cdjview_file") ? t_file : def; }
void xrr_log(const char *f, ...) { (void)f; }

static uint16_t a[FM_W * FM_H], b[FM_W * FM_H], c[FM_W * FM_H];
static fm_page pg, was;
static void songs(void)
{
    P[0] = (typeof(P[0])){ 18, 2, 65000, 412000, 1, 256, 1, 12600, "Midnight Harbour (Extended Mix)" };
    P[1] = (typeof(P[0])){ 18, 3, 380000, 401000, 1, 0, 2, 12600, "Paper Lanterns" };
    X[0] = (struct xdeck){ .loaded = 1, .playing = 1, .kind = 2, .id = 3, .level = 200, .bpm_x100 = 12600, .elapsed_ms = 12000, .total_ms = 372000, .title = "Copper Weather (Night Version)" };
    X[1] = (struct xdeck){ .loaded = 1, .kind = 3, .id = 4, .bpm_x100 = 12450, .total_ms = 301000, .title = "Low Tide" };
}
static void menu(uint16_t *px, int n, fm_page *keep)
{
    static fm_deck k[FM_DECKS];
    memset(&pg, 0, sizeof pg); pg.page = 3; pg.kind = FM_LIST; strcpy(pg.title.name, "Decks"); pg.foot.turn = "move"; pg.foot.push = "open"; pg.foot.back = "back";
    t_decks = n; pg.decks = deckline_all(k, 1000); memcpy(pg.deck, k, sizeof k); full_draw(px, &pg, keep);
}
static void ppm(const char *name, const uint16_t *px)
{
    const char *dir = getenv("ALLDECKS_PICS"); char p[400]; FILE *f;
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name); if (!(f = fopen(p, "wb"))) return;
    fprintf(f, "P6\n%d %d\n255\n", FM_W, FM_H); for (int i = 0; i < FM_W * FM_H; i++) { const uint8_t q[3] = { (uint8_t)(px[i] >> 11 << 3), (uint8_t)((px[i] >> 5 & 63) << 2), (uint8_t)((px[i] & 31) << 3) }; fwrite(q, 1, 3, f); } fclose(f);
}
static uint32_t sum(const uint16_t *px) { uint32_t h = 2166136261u; for (int i = 0; i < FM_W * FM_H; i++) h = (h ^ px[i]) * 16777619u; return h; }
static int apart(const uint16_t *p, const uint16_t *q, int x0, int x1) { int n = 0; for (int y = 0; y < FM_H; y++) for (int x = x0; x < x1; x++) n += p[y * FM_W + x] != q[y * FM_W + x]; return n; }

#include "../src/mods/warn/warn_int.h"
#include "../src/ask/deckcol.h"
int main(void)
{
    char t[24];
    songs(); menu(a, 2, NULL); ppm("menu-2", a);
    CHECK(sum(a) == 0x4f5ce3d4u, "L1 two decks: the picture of test14, pixel for pixel (%08x)", (unsigned)sum(a));
    for (int n = 3; n <= 4; n++) {
        songs(); menu(a, n, NULL); snprintf(t, sizeof t, "menu-%d", n); ppm(t, a); CHECK(pg.decks == n, "L2 %d decks: so many columns", n);
        int ok = 1, own = 1, edge = 1;
        for (int d = 0; d < n; d++) {            /* another song on one of them: its column alone is another picture */
            songs(); if (d < 2) { P[d].title = "Quite Another Song With A Title That Does Not End"; P[d].elapsed = 1000; P[d].id += 10; } else { strcpy(X[d - 2].title, "Quite Another Song With A Title That Does Not End"); X[d - 2].elapsed_ms = 1000; X[d - 2].level = 0; }
            if (d < 2) P[1].title = P[d].title;
            was = pg; memcpy(c, a, sizeof c); menu(c, n, &was); menu(b, n, NULL); ok &= !apart(b, c, 0, FM_W);
            own &= !apart(a, b, 0, COL_X(d, n)) && !apart(a, b, COL_X(d + 1, n), FM_W) && apart(a, b, COL_X(d, n), COL_X(d + 1, n)) > 60;
            for (int y = 412; y < 448; y++) for (int x = COL_X(d + 1, n) - 8; x < COL_X(d + 1, n); x++) edge &= b[y * FM_W + x] == UI_BLACK;
            songs(); menu(c, n, NULL); memcpy(a, c, sizeof a);
        }
        CHECK(ok, "L3 %d decks: only what changed is drawn, and it is the same picture", n); CHECK(own, "L4 each has its own column"); CHECK(edge, "L5 a long title ends before the next deck");
    }
    songs(); menu(a, 3, NULL); was = pg; menu(a, 2, &was); menu(b, 2, NULL); CHECK(!apart(a, b, 0, FM_W), "L6 deck 3 goes off: the two decks as before, nothing of the three left");
    menu(a, 3, &was); menu(b, 3, NULL); CHECK(!apart(a, b, 0, FM_W), "L7 and it comes back");

    fm_deck k[FM_DECKS]; songs(); t_decks = 3; t_file = 0; int n = deckline_all(k, 5000);
    for (int d = 0; d < 2; d++) X[d].file_type = RRP_FILE_FLAC;
    CHECK(n == 3 && !k[0].flac && !k[1].flac && !k[2].flac, "F7 menu OFF has no badge on any deck");
    t_file = 1; deckline_all(k, 5000);
    CHECK(k[0].flac && k[1].flac && k[2].flac && !k[3].loaded, "F7 menu decks 1 to 3 take the loaded path and decoder evidence");
    X[0].file_type = RRP_FILE_OTHER; X[1].file_type = RRP_FILE_UNKNOWN; deckline_all(k, 5000);
    CHECK(!k[2].flac && k[0].flac && k[1].flac, "F7 other and unknown extra-deck types get no badge");
    t_file = 0;
    fm_deck k2[FM_DECKS]; songs(); t_decks = 3; int n2 = deckline_all(k2, 5000); (void)n2;
    n = deckline_all(k, 5000);
    CHECK(n == 3 && k[2].loaded && k[2].playing && k[2].air && !k[2].soon && !strcmp(k[2].left, "-6:00") && !strcmp(k[2].bpm, "126.0") && !strcmp(k[2].title, X[0].title) && !k[3].loaded, "L8 deck 3's line: %s %s %s", k[2].title, k[2].left, k[2].bpm);
    X[0].elapsed_ms = 350000; X[0].level = 5; deckline_all(k, 5000); CHECK(k[2].soon && !k[2].air, "L9 its last 30 seconds; its fader is down");
    X[0] = (struct xdeck){ .loads = 1, .kind = 2, .id = 3, .title = "Copper Weather" }; deckline_all(k, 5000); CHECK(k[2].loaded && !strcmp(k[2].left, "LOADING") && !k[2].bpm[0] && !strcmp(k[2].title, "Copper Weather"), "L10 while it loads: the title and LOADING");
    songs(); menu(a, 3, NULL); X[0] = (struct xdeck){ .loads = 1, .title = "Copper Weather" }; menu(b, 3, NULL); ppm("menu-3-loads", b);
    X[0].file_type = RRP_FILE_FLAC; X[1].file_type = RRP_FILE_FLAC;
    t_file = 0; menu(a, 3, NULL); t_file = 1; menu(b, 3, NULL); CHECK(apart(a, b, 0, FM_W) > 20, "F7 menu pixels change when [FLAC] is enabled"); t_file = 0;
    X[0] = (struct xdeck){ 0 }; n = deckline_all(k, 5000); CHECK(n == 3 && !k[2].loaded, "L11 on and empty: No song, as a deck of the player's"); menu(b, 3, NULL); ppm("menu-3-empty", b);
    t_decks = 2; songs(); n = deckline_all(k, 5000); CHECK(n == 2 && !k[2].loaded && !k[3].loaded, "L12 off: two, whatever the engine still has");
    t_decks = 9; CHECK(decks_now() == DECKS_MOST, "L13 never more than a screen has room for"); t_decks = 0; CHECK(decks_now() == 2, "L13 and never less than two");

    /* a song that is on a deck: the numbers in front of its title, 30 px in the full look */
    int w, bad = 0;
    for (int on = 1; on < 16; on++) for (int d = 0, last = -1; d < 4; d++) if (on >> d & 1) {
        int x = brw_deck_at(on, d, UI_DECK_W + 2, UI_DECK_W, &w); bad += x < 0 || x + w > 2 * UI_DECK_W + 2 || w < 6;
        for (int e = 0; e < 4; e++) if (e != d && on >> e & 1) { int q, y = brw_deck_at(on, e, UI_DECK_W + 2, UI_DECK_W, &q); bad += x < y + q && y < x + w; }
        if (d < 2 && !(on >> 2)) bad += x != d * (UI_DECK_W + 2) || w != UI_DECK_W;
        last = x; (void)last;
    }
    CHECK(!bad, "N1 all 15 ways a song can be on four decks: every number has its room, none over another, and 1 and 2 alone where they always were");
    { static const uint32_t mark[DECKS_MOST] = { 7, 0, 9, 9 }; static const int kind[DECKS_MOST] = { 2, 0, 3, 2 }; static struct item it[2]; struct brw_place v = { 0 }; brw_now q = { .v = &v, .it = it, .n = 2, .mark = mark, .mark_kind = kind };
      it[0].type = it[1].type = I_TRACK; it[0].key = 7; it[1].key = 9; v.src = 2; CHECK(brw_decks(&q, 0) == 1 && brw_decks(&q, 1) == 8, "N2 deck 1 has it, deck 4 has it"); v.src = 3; CHECK(!brw_decks(&q, 0) && brw_decks(&q, 1) == 4, "N3 the same number on the other stick is another song: deck 3"); }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAILED" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
