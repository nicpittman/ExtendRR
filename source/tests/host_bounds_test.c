/* host_bounds_test.c -- ExtendRR: host test of the argument checks in src/mods/stems/stemsync.c, src/platform/decks.c
 * and src/platform/display.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Arguments that no caller uses today, but that these functions take: they must stay inside their own arrays and the
 * caller's buffer. (The two checks of the stems files are in host_stems_test.c.) See tests/host.h; uint32_t keeps
 * its 32 bits in this one, as nothing here keeps a pointer in it.
 */
#include "host.h"
#undef uint32_t
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
#include "../src/mods/stems/stemsync.c"
#include "../src/platform/decks.c"
#include "../src/platform/songfile.h"
#ifdef __linux__
void xrr_stock_whole(void) {}      /* platform/stockrest.c */
int xrr_screen_resting(void) { return 0; }      /* platform/screenrest.c */
int xrr_mods_on(void) { return 1; }
#include "../src/platform/display.c"
static int t_room = -1;
static void *t_key(void *none) { (void)none; __atomic_store_n(&t_room, rrp_fb1_sign_room(), __ATOMIC_SEQ_CST); return NULL; }        /* as told() in menu.c on the key thread */
#endif

int stc_read(int d, int r, uint32_t f, uint32_t n, int16_t *o) { (void)d; (void)r; (void)f; (void)n; (void)o; return -1; }
void stc_roles(int d, unsigned m) { (void)d; (void)m; }
void smx_confirm(int d, int32_t s) { (void)d; (void)s; }
/* a player with two decks: each word read is 0x1000 more than the one before; anything longer is a path */
static const char *t_path;
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static uint32_t w = 0x100000;
    if (t_path && a >= 1000 && a < 1000 + strlen(t_path) + 1) {
        /* A player peek may cross the string's end. Its backing memory is still readable; this stand-in is too. */
        const size_t off = a - 1000, left = strlen(t_path) + 1 - off, take = n < left ? n : left;
        memcpy(o, t_path + off, take);
        memset((char *)o + take, 0, n - take);
        return 0;
    }
    static uint32_t cell;
    if (a == PE_CELL) { cell = 2000; memcpy(o, &cell, 4); return 0; }
    if (a == 2000 + 12) { cell = 2100; memcpy(o, &cell, 4); return 0; }
    if (a == 2000 + 16) { cell = 2104; memcpy(o, &cell, 4); return 0; }
    if (a == 2100 || a == 2104) { cell = a == 2100 ? 3000 : 4000; memcpy(o, &cell, 4); return 0; }
    if (a == 3000 + 0xc8) { cell = 5000; memcpy(o, &cell, 4); return 0; }
    if (a == 5000 + 4) { cell = 1000; memcpy(o, &cell, 4); return 0; }
    if (n == 4) { w += 0x1000; memcpy(o, &w, 4); } else memset(o, '/', n);
    return 0;
}
static void file_types(void)
{
    static const struct { const char *p; int type; } T[] = {
        { "/Music/Song.flac", RRP_FILE_FLAC }, { "/Music/Song.FLAC", RRP_FILE_FLAC }, { "/Music/Song.FlAc", RRP_FILE_FLAC },
        { "/Music/Song.flac.mp3", RRP_FILE_OTHER }, { "/Music/Songflac", RRP_FILE_OTHER }, { "/Music/Song.flacx", RRP_FILE_OTHER },
        { "/Music/Song.aiff", RRP_FILE_OTHER }, { "/Music/FLAC", RRP_FILE_OTHER }, { "/Music.flac/Song", RRP_FILE_OTHER },
        { "/Music/Trick.FlAc.NotAudio", RRP_FILE_OTHER }, { "/Music/NoSuffix", RRP_FILE_OTHER },
    };
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) CHECK(rrp_file_type(T[i].p) == T[i].type, "F4 exact suffix classification");
    t_path = "/short.flac"; char p[512]; CHECK(!rrp_deck_path(0, p, sizeof p) && rrp_file_type(p) == RRP_FILE_FLAC, "F4 a complete loaded path is FLAC");
    static char long_path[600]; memset(long_path, 'a', sizeof long_path - 1); long_path[0] = '/'; memcpy(long_path + 506, ".flac.mp3", 10);
    t_path = long_path; CHECK(rrp_deck_path(0, p, sizeof p) == -1 && !strcmp(p + 506, ".flac"), "F4 a truncated path is refused, not classified from its fragment");
    t_path = NULL;
}

static void sync_window(void)
{
    static float x[SSY_CAP], y[SSY_CAP + 2 * SSY_RANGE]; struct ssy_res r; uint32_t s = 1;
    for (uint32_t i = 0; i < SSY_CAP + 2 * SSY_RANGE; i++) { s = (uint32_t)((s * 1103515245u + 12345u) & 0x7fffffff); y[i] = (float)s / 0x40000000 - 1.0f; }
    memcpy(x, y + 4000, sizeof x);
    int rc = ssy_correlate(x, SSY_CAP, y, SSY_CAP + 2 * SSY_RANGE, &r);
    CHECK(rc == SSY_OK && r.o == 4000, "S09 the window the stems use: placed exactly");
    memcpy(x, y + 4000, 1024 * sizeof *x);
    rc = ssy_correlate(x, 1024, y, 1024 + 2 * SSY_RANGE, &r);
    CHECK(rc == SSY_OK && r.o == 4000, "S09 a shorter one with the full range: placed exactly");
    CHECK(ssy_correlate(x, 128, y, SSY_CAP + 2 * SSY_RANGE, &r) == SSY_QUIET, "S09 more placements than the table holds: refused");
}

int main(void)
{
    char c[3] = { 'a', 'b', 'c' };
    CHECK(rrp_deck_path(0, c + 1, 0) == -1 && c[0] == 'a' && c[1] == 'b', "S09 rrp_deck_path: no room at all is refused, nothing is written");
    CHECK(rrp_deck_path(-1, c, sizeof c) == -1, "S09 rrp_deck_path: deck -1 is refused");
#ifdef __linux__
    uint16_t *img = malloc(800 * 480 * 2), px[12]; char what[80];
    for (int i = 0; i < 12; i++) px[i] = (uint16_t)(i + 1);
    memset(img, 0, 800 * 480 * 2);
    g_v = (rrp_view){ .name = "t", .w = 4, .h = 3, .x = -2, .y = -1, .px = px, .alpha = 255 }; g_shown = 1;
    rrp_fb1_overlay(img, what, sizeof what);
    CHECK(img[0] == 7 && img[1] == 8 && !img[2] && img[800] == 11 && img[801] == 12 && !img[1600] && !img[798] && !img[799], "S09 a view that starts left of and above the screen: only its visible part is copied");
    memset(img, 0, 800 * 480 * 2); g_v.x = 798; g_v.y = 478; rrp_fb1_overlay(img, what, sizeof what);
    CHECK(img[478 * 800 + 798] == 1 && img[479 * 800 + 799] == 6 && !img[0], "S09 and one that ends past the right and lower edges");
    g_v.x = g_v.y = 0;
    px[0] = 0;
    img[0] = 0x1234;
    g_keyed = 1;
    rrp_fb1_overlay(img, what, sizeof what);
    CHECK(img[0] == 0x1234 && img[1] == 2, "F3 a keyed deck overlay preserves the stock screen under transparent pixels");
    g_keyed = 0;
    rrp_fb1_overlay(img, what, sizeof what);
    CHECK(!img[0], "F3 an opaque view still draws black");
    free(img);
    pthread_t k; g_base_on = 1; pthread_mutex_lock(&g_mx); pthread_create(&k, NULL, t_key, NULL);
    for (int i = 0; i < 400 && __atomic_load_n(&t_room, __ATOMIC_SEQ_CST) < 0; i++) usleep(5000);
    int room = __atomic_load_n(&t_room, __ATOMIC_SEQ_CST); pthread_mutex_unlock(&g_mx); pthread_join(k, NULL);
    CHECK(room == RRP_SIGN_BASE, "F2 a view's thread copies its picture and has the lock: a key that asks where a sign is seen has its answer at once"); g_base_on = 0;
    CHECK(rrp_fb1_sign_room() == RRP_SIGN_NOWHERE, "F2 over the player's own screen: nowhere");
    const rrp_view passive[] = {
        { 792, 24, 4, 456, 255, NULL, NULL, "performance", 1 },
        { 800, 80, 0, 400, 255, NULL, NULL, "deck 3", 1 }
    };
    g_curtain = g_night = 1;
    for (int i = 0; i < 2; i++) {
        rrp_fb1_hide();
        CHECK(!rrp_fb1_show(&passive[i]) && rrp_fb1_black_up() && g_shown && g_v.name == passive[i].name,
              i == 0 ? "F5 performance stays behind black and is ready on wake-up"
                     : "F5 deck 3 stays behind black and is ready on wake-up");
    }
    rrp_fb1_hide();
    CHECK(rrp_fb1_black_up() && !g_shown, "F5 a removed note does not return after wake-up");
    g_curtain = g_night = 0;
#endif
    sync_window();
    file_types();
    RESULT();
}
