/* looks_galaxy.c -- stills of GALAXY with made-up songs, drawn by its own code: sh tools/looks_galaxy.sh <folder>
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#include "../tests/galaxy_made_up.h"
#include "../src/mods/galaxy/gal_draw.h"
#include "../src/mods/browse/brw_look.h"

static uint16_t P[800 * 480]; static gal_board BD; static gal G; static gal_land L; static gal_space SP; static gal_back B; static int ROUTE[12];

static void save(const char *dir, const char *name)
{
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) exit(1);
    fprintf(f, "P6 800 480 255\n");
    for (int i = 0; i < 800 * 480; i++) { const int r = P[i] >> 11, g = P[i] >> 5 & 63, b = P[i] & 31; fputc(r << 3 | r >> 2, f); fputc(g << 2 | g >> 4, f); fputc(b << 3 | b >> 2, f); }
    fclose(f);
}
struct want { const char *name; uint32_t songs; int by, colour, look, level, nth, extra; const char *path; };             /* extra: 1, 2, 3 the deck box, -1: the song that plays is not on this map; path: what is shown, "USB1>Techno>Warm Up", NULL = USB1 */
static void one(const char *dir, struct want w)
{
    uint32_t *rgb; mix_ask ask; int me = -1;
    gal_free(&G); if (!made_up(&G, w.songs, 1, 7)) exit(1);
    gal_map(&G, w.by, w.look);
    uint32_t at = 0, most = 0;                   /* tonight: seven songs of one evening on the stick that go through the most islands and lead to a song with a key and a BPM */
    for (uint32_t i = 7; i < G.hists; i++) {
        uint32_t seen = 0, k = 0, c = 0; for (; k < 7 && G.hist[i - k] != GAL_END; k++) seen |= 1u << G.song[G.hist[i - k]].genre;
        for (; seen; seen &= seen - 1) c++;
        if (k == 7 && c > most && G.song[G.hist[i]].genre && G.song[G.hist[i]].key >= 0 && G.song[G.hist[i]].bpm > 12200 && G.song[G.hist[i]].bpm < 13000) { most = c; at = i; }
    }
    me = G.hists ? (int)G.hist[at] : 0;
    int m = 0;
    for (uint32_t k = 6; k > 0; k--) if (at >= k && G.hist[at - k] != GAL_END) { ROUTE[m++] = (int)G.hist[at - k]; G.lib.song[G.hist[at - k]].used = 1; }
    ROUTE[m++] = me; G.lib.song[me].used = 1;
    ask = (mix_ask){ G.song[me].key, G.song[me].bpm, 600, 0, 0 };
    if (w.extra < 0) { m = 0; for (uint32_t i = 0; i < G.n; i++) G.lib.song[i].used = 0; ask = (mix_ask){ 14, 12800, 600, 0, 0 }; }          /* what plays is not on this map */
    gal_centre(&G, 0, w.extra < 0 ? 0 : G.song[me].id, 0, "", &ask);
    if (w.look == GAL_ROWS) {                    /* closer: extra 21, 22 .. = the lane of the best song, so many times */
        for (gb_make(&BD, &G, 0); w.extra > 20; w.extra--) {
            const int lane = G.song[G.order[0]].y; uint32_t n = 0; static uint8_t in[8000]; for (uint32_t i = 0; i < G.n; i++) n += in[i] = G.song[i].y == lane; if (n == G.n) break;
            gal H = G; memset(&G, 0, sizeof G); gal_begin(&G, n, 0, 0, 0, n * 60 + 600);
            for (uint32_t i = 0; i < H.n; i++) if (in[i]) { const gal_song *q = &H.song[i]; gal_add(&G, q->id, "/x", gal_text(&H, q->title), gal_text(&H, q->artist), q->genre ? H.lib.genre[q->genre - 1] : "", q->bpm, q->key, 0); }
            const uint32_t id = H.song[me].id; gal_end(&G); gal_map(&G, w.by, w.look); gal_centre(&G, 0, id, 0, "", &ask); gal_free(&H); gb_make(&BD, &G, 0); me = G.me < 0 ? 0 : G.me; m = 0;
        }
    } else gal_levels(&G);
    rgb = calloc(w.songs + 1, 4); if (w.look == GAL_STARS) { gal_mist(&G, w.colour, rgb); if (!gal_space_make(&SP, &G, rgb)) exit(1); }
    gal_colours(&G, w.colour, rgb);
    if (w.look != GAL_ROWS && (!gal_land_shape(&L, &G) || !gal_land_tint(&L, &G, rgb, w.colour == GAL_FIT))) exit(1);
    free(rgb);
    static char part[GAL_PARTS][GAL_PART]; int parts = 0; memset(part, 0, sizeof part);
    for (const char *t = w.path ? w.path : "USB1"; *t && parts < GAL_PARTS; parts++) { const size_t k = strcspn(t, ">"); snprintf(part[parts], GAL_PART, "%.*s", (int)k, t); t += k + (t[k] != 0); }
    fm_deck d[2]; memset(d, 0, sizeof d);
    for (int k = 0; k < 2; k++) { d[k].loaded = 1; d[k].playing = !k; d[k].air = !k; snprintf(d[k].left, sizeof d[k].left, k ? "-5:48" : "-2:14"); snprintf(d[k].bpm, sizeof d[k].bpm, "%u.%u", (G.song[me].bpm + 5) / 100u, (G.song[me].bpm + 5) % 100u / 10u); snprintf(d[k].title, sizeof d[k].title, "%s", gal_text(&G, G.song[k && m > 1 ? ROUTE[m - 2] : me].title)); }
    gal_view v = { .g = &G, .l = &L, .sel = (int)G.order[w.nth - 1], .nth = w.nth, .load = w.extra > 0 && w.extra < 10 ? w.extra : 0, .loads = w.extra == 3 ? 3 : 2, .colour = w.colour, .names = w.look == GAL_TITLES, .sp = w.look == GAL_STARS ? &SP : NULL, .level = w.level, .next = { -1, -1, -1, -1 }, .tab = w.by, .cam = { GAL_W / 2, GAL_H / 2, GAL_Z[w.level] }, .deck = 0, .route = ROUTE, .routes = m, .read = w.songs, .of = w.songs, .msg = "", .part = (const char (*)[GAL_PART])part, .parts = parts, .folders = w.by == GAL_FOLDERS || parts > 1, .up = 1, .into = w.by == GAL_FOLDERS, .decks = d, .ndecks = 2 };
    if (w.level >= G.levels) v.level = G.levels - 1;
    if (w.look == GAL_ROWS) { static char push[80]; snprintf(push, sizeof push, "only %s", BD.lane[G.song[v.sel].y].name); v.rows = 1; v.bd = &BD; v.push = BD.all ? "load it" : push; v.back = "all of USB1"; v.first = w.extra == -5; v.tell = 0; if (v.load > 3) v.load = 0; }
    v.cam.z = 0; if (!v.rows) gal_see(&v.cam, &G, v.level, v.sel);
    for (int k = 0; k < 4 && !v.rows; k++) { const int to = gal_go(&G, v.level, v.sel, k); v.next[k] = to == v.sel ? -1 : to; }
    B.ok = 0; gal_draw(P, &v, &B); save(dir, w.name);
}
int main(int c, char **a)
{
    static const struct want W[] = {
        { "m1-folders", 900, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 1, 0 }, { "m2-key", 900, GAL_HARMONIC, GAL_FIT, GAL_ROWS, 0, 1, 0 }, { "m3-playlists", 900, GAL_SETS, GAL_FIT, GAL_ROWS, 0, 1, 0 }, { "m4-genre", 900, GAL_GENRE, GAL_FIT, GAL_ROWS, 0, 1, 0 },
        { "m5-5000", 5000, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 7, 0 }, { "m6-closer", 5000, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 1, 21, "USB1>Techno" }, { "m6-closer-2", 5000, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 1, 22, "USB1>Techno>124 to 126 BPM" },
        { "m7-list-30", 30, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 1, 21, "USB1>Techno>Warm Up" }, { "m8-first", 900, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 1, -5 }, { "m9-box", 900, GAL_FOLDERS, GAL_FIT, GAL_ROWS, 0, 1, 2 }, { "m9-colour-key", 900, GAL_GENRE, GAL_KEY, GAL_ROWS, 0, 1, 0 },
        { "1-whole-genre", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, 0 }, { "2-nearer", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 1, 1, 0 }, { "3-nearer-still", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 2, 1, 0 }, { "4-close", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 3, 1, 0 },
        { "5-harmonic", 600, GAL_HARMONIC, GAL_FIT, GAL_STARS, 0, 1, 0 }, { "6-sound-energy", 600, GAL_SOUND, GAL_ENERGY, GAL_STARS, 0, 1, 0 }, { "7-sets", 600, GAL_SETS, GAL_FIT, GAL_STARS, 0, 1, 0 },
        { "8-5000-whole", 5000, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, 0 }, { "9-5000-nearer", 5000, GAL_GENRE, GAL_FIT, GAL_STARS, 2, 1, 0 }, { "x-12", 12, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, 0 }, { "a-deck-box", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 1, 4, 2 }, { "a-deck-box-3", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 2, 2, 3 }, { "4b-closest", 600, GAL_GENRE, GAL_FIT, GAL_STARS, 4, 1, 0 },
        { "y-islands", 900, GAL_GENRE, GAL_FIT, GAL_ISLANDS, 0, 1, 0 }, { "y-names", 900, GAL_SOUND, GAL_FIT, GAL_TITLES, 0, 1, 0 },
        { "z-folder", 420, GAL_FOLDERS, GAL_FIT, GAL_STARS, 0, 1, 0, "USB1>Techno" }, { "z-folder-close", 420, GAL_FOLDERS, GAL_FIT, GAL_STARS, 4, 1, 0, "USB1>Techno" },
        { "z-list-1", 1, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, -1, "USB1>Techno>Warm Up" }, { "z-list-2", 2, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, -1, "USB1>Techno>Warm Up" }, { "z-list-3", 3, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, -1, "USB1>Techno>Warm Up" }, { "z-list-12", 12, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, -1, "USB1>Techno>Warm Up" },
        { "z-list-30", 30, GAL_GENRE, GAL_FIT, GAL_STARS, 0, 1, 0, "USB1>Festivals and open air parties>Summer>The long night by the river>Everything that worked at the last two parties, second part" }, { "z-list-60", 60, GAL_HARMONIC, GAL_FIT, GAL_STARS, 0, 1, 0, "USB1>Techno>Warm Up" }, { "z-list-30-islands", 30, GAL_GENRE, GAL_FIT, GAL_ISLANDS, 0, 1, 0, "USB1>Techno>Warm Up" }, { "z-list-3-islands", 3, GAL_GENRE, GAL_FIT, GAL_ISLANDS, 0, 1, 0, "USB1>Techno>Warm Up" }, { "z-sound-30", 30, GAL_SOUND, GAL_FIT, GAL_STARS, 0, 1, 0, "USB1>Techno>Warm Up" }, { "z-sound-names", 60, GAL_SOUND, GAL_FIT, GAL_TITLES, 0, 1, 0, "USB1>Festivals and open air parties>Summer>The long night by the river>Everything that worked" }, };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (c < 3 || strstr(W[i].name, a[2])) one(a[1], W[i]);
    return 0;
}
