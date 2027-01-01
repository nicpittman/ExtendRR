/* galaxy_cost.c -- what a picture and a map of GALAXY cost, in instructions of the player's processor: sh tools/galaxy_cost.sh. Made-up songs.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
__attribute__((noinline)) void cost_mark(void) { __asm__ volatile("" ::: "memory"); }
__attribute__((noinline)) void cost_next(void) { __asm__ volatile("nop" ::: "memory"); }
#include "../tests/galaxy_made_up.h"
#include "../src/mods/galaxy/gal_draw.h"
#include "../src/mods/browse/brw_look.h"

static uint16_t P[800 * 480]; static gal G; static gal_land L; static gal_space SP; static gal_back B; static gal_view V; static fm_deck D[2]; static FILE *g_names;
static void name(const char *what, unsigned songs) { fprintf(g_names, "galaxy %u songs %s\n", songs, what); fflush(g_names); }
static void at(int k, int z) { V.sel = (int)G.order[k]; V.nth = k + 1; V.cam = (gal_cam){ GAL_W / 2, GAL_H / 2, z }; if (z > 256) { V.cam.x = G.song[V.sel].x; V.cam.y = G.song[V.sel].y; gal_cam_hold(&V.cam); } }
static void step(int l, int i) { V.level = l; V.sel = (int)G.order[i]; gal_see(&V.cam, &G, l, V.sel); for (int k = 0; k < 4; k++) { const int to = gal_go(&G, l, V.sel, k); V.next[k] = to == V.sel ? -1 : to; } }
static const char *g_only;                       /* only what has this in its name */
#define COST(what, n, before, work) do { if (g_only && !strstr(what, g_only)) break; name(what, songs); for (int i = 0; i < (n); i++) { before; cost_mark(); work; cost_mark(); } cost_next(); } while (0)
static void all(uint32_t songs)
{
    static const char *const W[] = { "map harmonic", "map sound", "map sets", "map genre", "map folders" }; mix_ask ask = { 0 }; uint32_t *rgb = calloc(songs + 1, 4), me = 9;
    gal_free(&G); if (!made_up(&G, songs, 1, 7) || !rgb) exit(1);
    while (G.song[me].key < 0 || !G.song[me].bpm) me++;
    ask = (mix_ask){ G.song[me].key, G.song[me].bpm, 600, 0, 0 };
    for (int by = 0; by < GAL_BYS; by++) COST(W[by], 1, (void)0, gal_map(&G, by, 0));
    COST("what follows", 1, (void)0, gal_centre(&G, 0, G.song[me].id, 0, "", &ask));
    gal_colours(&G, GAL_FIT, rgb); COST("land", 1, (void)0, { if (!gal_land_shape(&L, &G) || !gal_land_tint(&L, &G, rgb, 1)) exit(1); });
    for (int k = 0; k < 2; k++) { D[k].loaded = 1; D[k].playing = !k; snprintf(D[k].bpm, sizeof D[k].bpm, "126.0"); snprintf(D[k].left, sizeof D[k].left, "-2:14"); snprintf(D[k].title, sizeof D[k].title, "Quiet Lantern"); }
    V = (gal_view){ .g = &G, .l = &L, .next = { -1, -1, -1, -1 }, .tab = GAL_GENRE, .read = songs, .of = songs, .msg = "", .decks = D, .ndecks = 2 };
    if (!g_only) at(0, 256);
    COST("picture first", 1, B.ok = 0, gal_draw(P, &V, &B));
    COST("picture knob", 6, at(i + 1, 256), gal_draw(P, &V, &B));
    COST("picture near, knob", 4, at(i + 1, 768), gal_draw(P, &V, &B));
    V.moves = 1; COST("picture glide", 6, { at(3, 256 + 60 * i); }, gal_draw(P, &V, &B)); V.moves = 0;
    if (!g_only) { at(3, 256); gal_draw(P, &V, &B); }
    COST("picture seconds", 4, snprintf(D[0].left, sizeof D[0].left, "-2:%02d", 13 - i), gal_draw(P, &V, &B));
    gal_map(&G, GAL_GENRE, GAL_STARS); gal_centre(&G, 0, G.song[me].id, 0, "", &ask); gal_mist(&G, GAL_FIT, rgb); COST("space", 1, (void)0, { if (!gal_space_make(&SP, &G, rgb)) exit(1); }); COST("space levels", 1, (void)0, gal_levels(&G)); V.sp = &SP;
    static const char *const S[] = { "space knob, whole", "space knob, group", "space knob, near", "space knob, nearer", "space knob, closest" };
    for (int l = 0; l < G.levels; l++) { gal_cam c = { 0, 0, 0 }; COST("space where to", 4, step(l, i + 1), { gal_go(&G, l, V.sel, i); gal_see(&c, &G, l, V.sel); }); COST(S[l], 6, step(l, i + 1), gal_draw(P, &V, &B)); }
    COST("space zoom, at rest", 1, { step(2, 3); B.ok = 0; }, gal_draw(P, &V, &B));
    V.moves = 1; COST("space glide", 6, { step(1, 3); V.cam.z = 512 + 60 * i; }, gal_draw(P, &V, &B)); V.moves = 0;
    step(0, 3); gal_draw(P, &V, &B); COST("space seconds", 4, snprintf(D[0].left, sizeof D[0].left, "-2:%02d", 13 - i), gal_draw(P, &V, &B));
    free(rgb);
}
int main(int c, char **a) { g_names = fopen(a[1], "w"); g_only = c > 2 ? a[2] : NULL; all(900); all(5000); return P[1234] == 0x1234; }
