/* host_songinfo_test.c -- ExtendRR: host test of INFO in the MODS browser (browser_info.c, songinfo.c)
 * with both looks, on made-up libraries that come and go.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The last part does it all at once on three threads, for ThreadSanitizer.
 * INFO_PICS=<folder> writes the pictures as raw RGB565, 800 x 310.
 */
#include <stdarg.h>
#include <time.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "mixlist_tracks.h"

#define PICS "INFO_PICS"
#include "browser_fake.h"

/* ---------------------------------- helpers -------------------------------- */
static int tick(void) { T += 50; return xrr_brw_tick(); }
static void tap(void) { if (xrr_browser_info_tap() != 1) { printf("not taken\n"); exit(2); } tick(); draw(NULL); }
static const song_info *info(void)               /* what the panel says now; NULL = it is off */
{
    const brw_now b = { &V, brl_it, (int)brl_nit, brl_sp, brl_msg, brl_msg_k, g_mark_kind, g_mark, brl_list_nr, brl_say_nr, MIXES ? brw_mix_head() : NULL };
    return brw_info_of(&b, brl_seen_gen);
}
static const char *said(const song_info *i, const char *what) { for (int k = 0; k < i->n; k++) if (!strcmp(i->line[k].what, what)) return i->line[k].text; return ""; }
/* the cursor on category c, from wherever it is on that page */
static void on_cat(int c) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == I_CAT && (int)brl_it[i].key == c) { xrr_brw_turn(-99); while (V.cur < i) xrr_brw_turn(1); return; } xrr_brw_turn(99); }
static void top(void) { while (V.lvl > L_SRC) xrr_brw_back(); xrr_brw_turn(-99); xrr_brw_push(); }
static void tracks(void) { top(); xrr_brw_turn(-99); xrr_brw_push(); }
/* does the panel say what song `it` of library l is? */
static int right(const struct lib *l)
{
    const song_info *i = info(); char a[128];
    if (!i || !i->track || V.cur >= (int)brl_nit) return 0;
    const struct trk *t = &l->t[brl_it[V.cur].key - 100];
    brw_font_text(a, sizeof a, l->pool + t->title, 999); if (strcmp(a, i->name)) return 0;
    brw_font_text(a, 96, l->pool + t->album, 999); if (a[strspn(a, " ")] ? strcmp(a, said(i, "ALBUM")) : said(i, "ALBUM")[0]) return 0;
    brw_font_text(a, 96, l->pool + t->genre, 999); if (a[strspn(a, " ")] ? strcmp(a, said(i, "GENRE")) : said(i, "GENRE")[0]) return 0;
    return i->rating == t->rating && !i->color == !t->color && !strcmp(i->keyt, brl_it[V.cur].keyt);
}
static int clear_strip(int k, int x0, int x1)    /* in the rows, only ground */
{
    for (int y = k ? 54 + BRW_CHIPS_H : 54; y < 54 + 8 * 32; y++) for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] != g_px[k][y * BRW_W + 1]) return 0;
    return 1;
}

static const char *comment(uint32_t song)
{
#ifdef BRW_LIB_MORE
    return SAY[song % 4];
#else
    (void)song; return "";
#endif
}
/* the area for a view: nothing outside it, any text; and no text lies over another one */
static uint16_t t_px[2][800 * 480]; static int t_view;          /* t_view: as INFO in CDJ View has it, 2 = with room for INFO: close */
static void area_draw(int to, int k, const int *a, const song_info *i)
{
    const ui_surface s = { t_px[to], 800, 480 };
    for (int p = 0; p < 800 * 480; p++) t_px[to][p] = 0x1234;
    if (t_view) songinfo_deck(&s, a[0], a[1], a[2], a[3], i, !k, 90, t_view > 1 ? 84 : 0);
    else if (a[2] >= 640) songinfo_wide(&s, a[0], a[1], a[2], a[3], i);
    else (k ? songinfo_professional : songinfo_original)(&s, a[0], a[1], a[2], a[3], i);
}
static int area(void)
{
    static const int LIST[8][4] = { { 0, 100, 400, 280 }, { 400, 100, 400, 280 }, { 260, 5, 280, 270 }, { 14, 6, 381, 256 }, { 14, 0, 778, 93 }, { 14, 94, 778, 93 }, { 14, 0, 778, 262 }, { 160, 200, 640, 92 } };
    static const int VIEW[8][4] = { { 18, 44, 778, 93 }, { 18, 138, 778, 93 }, { 18, 237, 778, 87 }, { 18, 325, 778, 87 }, { 14, 88, 378, 114 }, { 422, 203, 378, 114 }, { 14, 44, 370, 170 }, { 430, 215, 370, 170 } };
    const int (*const A)[4] = t_view ? VIEW : LIST;
    int ok = 1;
    for (int c = 0; c < 48; c++) {
        const int *a = A[c % 8];
        static song_info i, j; memset(&i, 0, sizeof i); i.track = c % 12 < 9;
        memset(i.name, c / 8 & 1 ? 'W' : 'm', sizeof i.name - 1); memset(i.sub, 'W', sizeof i.sub - 1); if (c % 4 == 2) i.name[20] = i.name[50] = ' ';
        strcpy(i.bpm, "208.00"); strcpy(i.keyt, "~Bbm"); strcpy(i.time, "999:59"); strcpy(i.num, c & 1 ? "4294967295" : ""); i.unit = "PLAYLISTS"; memset(i.note, 'W', sizeof i.note - 1);
        i.n = 3; for (int k = 0; k < 3; k++) { i.line[k].what = k ? "ALBUM" : "GENRE"; memset(i.line[k].text, 'W', sizeof i.line[k].text - 1); }
        i.rating = 5; i.color = "PURPLE"; i.rgb = 0xf81f; memset(i.comment, 'W', sizeof i.comment - 1); if (c / 8 & 1) for (int k = 7; k < 250; k += 9) i.comment[k] = ' ';
        i.art = c % 5 > 1; i.pic = c % 5 > 2; memset(i.px, 0x77, sizeof i.px); i.strip = c / 2 % 3; memset(i.col, c & 1 ? 0xff : 0x1f, sizeof i.col); i.lists = c & 1 ? 3 : 0; for (int k = 0; k < 3; k++) memset(i.in[k], 'W', sizeof i.in[k] - 1);
        if (c / 8 % 3) { i.lists = 12; for (int k = 0; k < 3; k++) memset(i.in[k], 'W', sizeof i.in[k] - 1); }
        for (int k = 0; k < 2; k++) {
            area_draw(0, k, a, &i);
            for (int p = 0; p < 800 * 480; p++) { int x = p % 800, y = p / 800; if (t_px[0][p] != 0x1234 && (x < a[0] || x >= a[0] + a[2] || y < a[1] || y >= a[1] + a[3])) { ok = 0; printf("     look %d case %d: outside at %d, %d\n", k, c, x, y); break; } }
            if (t_view) {                                     /* its texts move up when one is missing: so the cover must be whole, and the corner for INFO: close empty */
                const int end = a[0] + a[2] - UI_PAD, row = a[2] >= 640; const uint16_t ground = t_px[0][(a[1] + a[3] - 1) * 800 + a[0]]; int bad = 0;
                if (i.pic) for (int y = 0; y < 76; y++) for (int x = end - 76; x < end; x++) bad += t_px[0][(a[1] + (row ? (a[3] - 76) / 2 : 9) + y) * 800 + x] != 0x7777;
                if (t_view > 1) for (int y = a[1] + a[3] - 18; y < a[1] + a[3]; y++) for (int x = end - (row && i.art ? 90 : 0) - 80; x < end - (row && i.art ? 90 : 0); x++) bad += t_px[0][y * 800 + x] != ground;
                if (bad) { ok = 0; printf("     look %d case %d: %d dots over the cover or in the corner\n", k, c, bad); }
                continue;
            }
            for (int f = 0; f < 5; f++) {                     /* without one text: what is there now where its ink was? only ground */
                char *t; j = i; t = f == 0 ? j.comment : f == 1 ? j.bpm : f == 2 ? j.keyt : f == 3 ? j.time : j.line[1].text; memset(t, 0, f == 0 ? sizeof j.comment : f == 4 ? sizeof j.line[1].text : 5);
                area_draw(1, k, a, &j); uint16_t ground = t_px[1][(a[1] + a[3] - 1) * 800 + a[0]]; int over = 0;
                for (int p = 0; p < 800 * 480; p++) over += t_px[0][p] != t_px[1][p] && t_px[1][p] != ground;
                if (over) { ok = 0; printf("     look %d case %d: text %d lies over another one, %d dots\n", k, c, f, over); }
            }
        }
    }
    return ok;
}

/* --------------------------------- covers ---------------------------------- */
#ifdef BRW_LIB_MORE
#include "cover_pics.h"
static void put(const char *name, const void *b, size_t n) { char f[400]; snprintf(f, sizeof f, "%s%s", t_art, name); FILE *o = fopen(f, "wb"); if (!o || fwrite(b, 1, n, o) != n || fclose(o)) { printf("cannot write %s\n", f); exit(1); } }
static int dirty(int ms) { while (tick()) draw(NULL); for (int i = 0; i <= ms / 10; i++) { if (tick()) return 1; usleep(10000); } return 0; }
/* until the cover is there: the line with the playlists may come before it */
static int came(int ms) { for (int i = 0; i < 9 && dirty(ms); i++) if (info() && info()->pic) return 1; return 0; }
/* what stands in the cover's place: its dot x, y; in the browser */
static uint16_t dot(int k, int x, int y) { return g_px[k][(32 + (k ? 0 : 3) + (k ? 4 : 0) + y) * BRW_W + (k ? 512 : 512) + x]; }
static int like(uint16_t p, int r, int g, int b) { return abs((p >> 11) * 255 / 31 - r) <= 14 && abs((p >> 5 & 63) * 255 / 63 - g) <= 14 && abs((p & 31) * 255 / 31 - b) <= 14; }
static int sun(void) { int ok = 1; for (int k = 0; k < 2; k++) ok &= like(dot(k, 38, 28), 248, 144, 32) && like(dot(k, 6, 68), 16, 96, 112) && like(dot(k, 2, 2), 32, 24, 72); return ok; }
static int tiles(void) { int ok = 1; for (int k = 0; k < 2; k++) ok &= like(dot(k, 10, 10), 224, 40, 40) && like(dot(k, 66, 10), 40, 200, 80) && like(dot(k, 10, 66), 48, 80, 232) && like(dot(k, 66, 66), 232, 216, 64); return ok; }
static int quiet(void) { return dot(0, 2, 2) == UI_RGB(18, 26, 44) && dot(1, 2, 2) == UI_RGB(24, 26, 32) && dot(0, 74, 74) == dot(0, 2, 2) && dot(1, 74, 74) == dot(1, 2, 2); }
static void covers(void)
{
    static uint16_t none[2][BRW_W * BRW_H]; static song_info K; unsigned seq; int rc;
    if (!info()) tap(); tracks(); draw(NULL); memcpy(none, g_px, sizeof none);
    snprintf(t_art, sizeof t_art, "%s/info.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(t_art)) exit(1);
    put("/sun.jpg", SUN, sizeof SUN); put("/tiles.jpg", TILES, sizeof TILES); put("/bad.jpg", SUN, 600);
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick(); draw("cover-none"); CHECK(!info()->art && !memcmp(none, g_px, sizeof none), "W1 a song without a cover: the panel as it was, the whole width");
    xrr_brw_turn(1); draw("cover-wait"); CHECK(info()->art && !info()->pic && quiet(), "W2 a song with one: its place is kept, quietly");
    seq = info()->seq; CHECK(came(3000), "W3 the knob rests, and the browser says there is something to draw"); draw("cover"); CHECK(info()->seq != seq && sun(), "W3 the cover, in both looks"); dirty(1500);        /* the filters on top read the deck again */
    CHECK(!dirty(300), "W3 and nothing more to draw after that");
    xrr_brw_turn(1); draw(NULL); CHECK(quiet(), "W4 the next song: not the last one's cover"); came(3000); draw("cover-2"); CHECK(tiles(), "W4 but its own");
    xrr_brw_turn(-1); draw(NULL); CHECK(sun(), "W5 back: at once"); seq = info()->seq;
    lib_swap(0, lib_turn(lib_make(2, NTRACKS, 0, 0), 5)); tick(); draw(NULL); CHECK(info()->seq != seq && sun(), "W5 the library is read again: it does not blink");
    xrr_brw_turn(2); draw(NULL); CHECK(!came(700) && quiet(), "W6 a damaged one: the quiet place stays, and it is not tried over and over"); draw("cover-bad");
    tap(); CHECK(!info(), "W7 INFO off"); xrr_brw_turn(2); tick(); tap(); CHECK(info() && !strcmp(info()->name, TRACKS[5].title) && info()->art, "W7 and on, on another song"); came(3000); draw(NULL); CHECK(sun(), "W7 with its cover");
    D[0].st = 18; D[0].kind = 2; D[0].id = 106; strcpy(t_path[0], "/media/usb1/sda1/Contents/x/6.mp3"); rc = xrr_browser_deck_info(0, &K); CHECK(rc == 2 && K.art && !K.pic && !strcmp(K.name, TRACKS[6].title), "W8 a deck, for a view: the song, its cover not yet");
    for (rc = 1; rc == 1 && T < 2000000000; T += 50) { static int n; if (++n > 300) break; usleep(10000); rc = xrr_browser_deck_info(0, &K); } CHECK(rc == 2 && K.pic && like(K.px[10 * COVER_PX + 10], 224, 40, 40) && xrr_browser_deck_info(0, &K) == 1, "W8 then once more 'draw it again', now with it");
    D[0].id = 102; strcpy(t_path[0], "/media/usb1/sda1/Contents/x/2.mp3"); CHECK(xrr_browser_deck_info(0, &K) == 2 && K.pic, "W8 a song the list has shown before: with its cover at once");
    D[0].st = 1; D[0].id = 0; CHECK(xrr_browser_deck_info(0, &K) == 0 && !K.art && !K.pic, "W8 unloaded: gone");
    xrr_brw_turn(-99); xrr_brw_turn(1); draw(NULL); lib_swap(0, NULL); tick(); draw(NULL); tick(); CHECK(V.lvl == L_SRC, "W9 the stick is pulled: gone too"); lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick();
}
/* the small waveform at the panel's bottom: a made-up song, quiet, loud, quiet, loud */
static int blue(int k) { int n = 0; for (int x = 500; x < BRW_W; x++) for (int y = BRW_H - 32; y < BRW_H - 8; y++) n += g_px[k][y * BRW_W + x] == (k ? UI_CYAN : UI_RGB(0, 150, 230)); return n; }
static void waves(void)
{
    static uint8_t f[28 + 420]; int n; memcpy(f, "PMAI", 4); f[7] = 28; memcpy(f + 28, "PWAV", 4); f[35] = 20; f[38] = 1; f[39] = 0xa4; f[42] = 1; f[43] = 0x90;
    for (int c = 0; c < PREVIEW_W; c++) { const int part = c / 50 % 4, h = part == 1 ? 12 + c * 7 % 9 : part == 3 ? 24 + c * 5 % 8 : 4 + c * 3 % 7; f[48 + c] = (uint8_t)(h | (part == 3 ? c % 8 : 2) << 5); }
    put("/w.DAT", f, sizeof f);
    lib_swap(0, NULL); struct lib *l = lib_make(2, NTRACKS, 0, 0); for (uint32_t i = 0; i < l->n; i++) if (i != 2) l->t[i].anlz = put_(l, i == 3 ? "/none.DAT" : "/w.DAT"); lib_swap(0, l); tick();
    if (!info()) tap(); tracks(); xrr_brw_turn(-99); xrr_brw_turn(1); draw(NULL); CHECK(info()->strip == 1, "W10 a song with a waveform: its place is kept"); n = blue(1);
    for (int i = 0; i < 9 && info()->strip != 2; i++) dirty(1500);
    draw("wave"); CHECK(info()->strip == 2 && blue(1) > n + 500 && blue(0) > 500, "W10 the knob rests: it comes, in both looks"); came(1500); draw("wave-cover");
    { int dark = 0; for (int y = 32 + 226; y < 32 + 234; y++) { int all = 1; for (int x = 512; x < BRW_W - 12; x++) all &= g_px[1][y * BRW_W + x] == UI_BLACK; dark |= all; }
      CHECK(dark && info()->comment[0] && info()->lists > 0 && info()->rating && info()->n == 2, "W10 comment and playlists under each other, not on each other"); }
    CHECK(!dirty(300), "W10 and nothing more to draw after that");
    xrr_brw_turn(1); draw(NULL); CHECK(!info()->strip, "W11 a song that was never analysed: no place for it");
    xrr_brw_turn(1); draw(NULL); dirty(600); draw(NULL); CHECK(info()->strip == 1, "W12 a waveform that cannot be read: a thin line, and all the rest"); xrr_brw_turn(-2); draw(NULL); CHECK(info()->strip == 2, "W13 back: at once");
}
static void covers_away(void) { static const char *const F[] = { "/sun.jpg", "/tiles.jpg", "/bad.jpg", "/w.DAT" }; char f[400]; for (int i = 0; i < 4; i++) { snprintf(f, sizeof f, "%s%s", t_art, F[i]); unlink(f); } rmdir(t_art); }
#else
static void covers(void) { printf("     covers: not here, this version's library does not read them\n"); }
static void covers_away(void) { }
static void waves(void) { }
#endif

/* -------------------------------- all at once ------------------------------ */
static volatile int t_stop;
static void *t_worker(void *u) { (void)u; for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) { lib_swap(0, n % 5 ? lib_make(2, 40 + n % 30, n, n % 3 == 0) : NULL); usleep(300); } return NULL; }
static void *t_key(void *u) { (void)u; while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) { xrr_browser_info_tap(); usleep(700); } return NULL; }

int main(void)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1);
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); lib_swap(1, lib_make(3, 3, 5, 0));

    xrr_brw_open(); tracks(); tick(); draw("off");
    CHECK(!info() && V.lvl == L_TRK && brl_nit == NTRACKS, "S1 INFO was never pressed: no panel");
    static uint16_t was[2][BRW_W * BRW_H]; memcpy(was, g_px, sizeof was);
    xrr_brw_turn(3); draw(NULL); memcpy(was, g_px, sizeof was);
    tap(); draw("on");
    CHECK(right(g_lib[0]) && V.cur == 3 && V.lvl == L_TRK && brl_nit == NTRACKS, "S2 a tap: the panel, and the list where it was: '%s', '%s', %d stars, %s", info()->name, said(info(), "ALBUM"), info()->rating, info()->color);
    CHECK(clear_strip(0, 496, 500) || brl_nit > BRW_ROWS, "S2 and the list ends before it");
    tap(); CHECK(!info() && !memcmp(was, g_px, sizeof was), "S3 the second tap: exactly the picture from before");
    xrr_browser_info_tap(); xrr_browser_info_tap(); tick(); CHECK(!info(), "S3 two taps at once: as before");
    tap();
    int ok = 1; unsigned r = 7; for (int i = 0; i < 1500; i++) { r = r * 1103515245u + 12345; xrr_brw_turn((int)(r >> 16) % 41 - 20); ok &= right(g_lib[0]); if (i % 50 == 0) draw(NULL); }
    CHECK(ok, "S4 1500 turns of the knob: always the song under the cursor");
    xrr_brw_turn(-999); xrr_brw_turn(22); draw("unknown");       /* Field Recording: no BPM; White Label B2: neither */
    CHECK(right(g_lib[0]) && !info()->bpm[0], "S5 no BPM: left out"); xrr_brw_turn(1); CHECK(right(g_lib[0]) && !info()->bpm[0] && !info()->keyt[0] && !info()->sub[0], "S5 nor a key, nor an artist");
    xrr_brw_turn(-23); CHECK(right(g_lib[0]) && !info()->rating && !info()->color, "S5 no stars and no colour: left out");
    for (int k = 0; k < 4; k++) { xrr_keys_set(k); tick(); draw(k == 2 ? "classic" : NULL); CHECK(info()->keyt[0] && !strcmp(info()->keyt, brl_it[V.cur].keyt), "S6 notation %s: %s, as in the list", xrr_keys_name(k), info()->keyt); }
    xrr_keys_set(1); tick();

    /* load, close, open */
    xrr_brw_turn(2); xrr_brw_load(1); CHECK(t_deck == 1 && t_id == brl_it[V.cur].key, "S7 LOAD 2 loads the song under the cursor");
    D[1].st = 18; D[1].kind = 2; D[1].id = t_id; T += 400; tick(); draw("loaded"); xrr_brw_open(); CHECK(right(g_lib[0]), "S7 closed and opened again: the panel is still on");
    D[1].st = 1; D[1].id = 0;

    /* not songs */
    while (V.lvl > L_SRC) xrr_brw_back();
    draw("stick"); CHECK(!info()->track && !strcmp(info()->sub, "USB STICK") && atoi(info()->num) == NTRACKS && !strcmp(info()->unit, "TRACKS") && !info()->bpm[0] && info()->n == 1 && !strcmp(info()->line[0].text, "3 PLAYLISTS"), "S8 a stick: %s %s", info()->num, info()->unit);
    top(); for (int c = 0; c < 4; c++) { xrr_brw_turn(-9); xrr_brw_turn(c); draw(c == 3 ? "mixes-row" : NULL); CHECK(!strcmp(info()->name, brw_cat_name(c)) && (c == 3 ? info()->note[0] && !info()->num[0] : info()->num[0]), "S8 category %s: %s%s%s", info()->name, info()->num, info()->num[0] ? " " : info()->note, info()->unit ? info()->unit : ""); }
    xrr_brw_turn(-9); xrr_brw_turn(1); xrr_brw_push(); draw("folder");
    CHECK(!strcmp(info()->sub, "FOLDER") && !strcmp(info()->note, "2 PLAYLISTS, 36 SONGS") && info()->n == 2 && !strcmp(info()->line[0].text, "2 PLAYLISTS") && !strcmp(info()->line[1].text, "1 FOLDER") && atoi(info()->num) == NTRACKS, "S9 a folder: %s", info()->note);
    xrr_brw_turn(1); draw("playlist"); CHECK(!strcmp(info()->sub, "PLAYLIST") && !strcmp(info()->num, "1") && !strcmp(info()->unit, "TRACK") && !info()->note[0], "S9 a playlist with one track: %s %s", info()->num, info()->unit);
    xrr_brw_turn(1); CHECK(!strcmp(info()->note, "EMPTY"), "S9 an empty folder says so");
    xrr_brw_push(); CHECK(!brl_nit && !info(), "S10 inside it: no panel"); draw("empty"); xrr_browser_info_tap(); tick(); CHECK(!strcmp(brl_msg, "NOTHING TO SHOW"), "S10 and INFO says there is nothing to show"); draw(NULL);
    xrr_brw_back(); CHECK(info() && !strcmp(info()->note, "EMPTY"), "S10 back out: it is still on");
    top(); xrr_brw_turn(-9); xrr_brw_turn(2); xrr_brw_push(); CHECK(!strcmp(info()->sub, "ARTIST") && atoi(info()->num) == NTRACKS, "S11 an artist: %s %s", info()->num, info()->unit); draw(NULL);

    /* the library is read again: the numbers mean other songs now */
    tracks(); xrr_brw_turn(4); CHECK(right(g_lib[0]), "S12 before"); draw(NULL);
    lib_swap(0, lib_make(2, NTRACKS, 9, 0)); CHECK(!strcmp(info()->name, TRACKS[4].title) && !strcmp(said(info(), "ALBUM") + 3, TRACKS[4].title), "S12 read again, the list not yet: still the song it shows");
    xrr_brw_turn(1); CHECK(!strcmp(info()->name, TRACKS[5].title) && !said(info(), "ALBUM")[0] && !info()->rating, "S12 one further: what the list knows, nothing of the new library's song with that number"); draw("between");
    tick(); CHECK(right(g_lib[0]) && !strcmp(info()->name, TRACKS[14].title), "S12 a tick later: all of it, of the right song"); draw(NULL);
    lib_swap(0, NULL); xrr_brw_turn(1); draw(NULL); CHECK(info() && !said(info(), "ALBUM")[0], "S13 the stick is pulled: only what the list still knows"); tick(); draw("pulled"); CHECK(V.lvl == L_SRC && !info()->track && atoi(info()->num) == 3, "S13 a tick later: the sources, and the other stick in the panel");
    lib_swap(1, NULL); tick(); draw(NULL); CHECK(!brl_nit && !info(), "S13 that one too: nothing");

    /* names that make trouble */
    lib_swap(0, lib_make(2, 30, 0, 1)); tick(); tracks(); g_again_too = 1; ok = 1;
    for (int i = 0; i < 12; i++) { char n[8]; snprintf(n, sizeof n, "odd%d", i); ok &= right(g_lib[0]); draw(i > 0 && i < 9 ? n : NULL); xrr_brw_turn(1); }
    CHECK(ok, "S14 very long, without a space, Japanese, emoji, broken UTF-8, control letters, empty, only spaces");

    /* BEST MATCHES */
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick(); D[0].st = 18; D[0].kind = 2; D[0].id = 100; D[0].plays = 1;
    top(); on_cat(C_MIX); xrr_brw_push(); T += 2000; tick(); T += 2000; tick(); brw_mix_work(T); tick(); draw("mixes");
    CHECK(MIXES && brl_nit > 8 && right(g_lib[0]) && !strcmp(info()->line[0].what, "WHY") && !strcmp(info()->line[0].text, "SAME GENRE"), "S15 BEST MATCHES: why it fits comes first: '%s'", info()->line[0].text);
    int half = 0; for (uint32_t i = 0; i < brl_nit; i++) { ok = right(g_lib[0]); if (!ok) break; if (strstr(info()->line[0].text, "HALF TIME")) half++; xrr_brw_turn(1); }
    CHECK(ok && half > 0, "S15 on every row, half time in words");
    uint32_t wide = (uint32_t)sp_add("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 40);
    static const int GAP[2][2][3][2] = { { { { 280, 288 }, { 334, 342 }, { 412, 420 } }, { { 344, 354 }, { 424, 440 }, { 486, 496 } } }, { { { 313, 317 }, { 423, 425 }, { 489, 492 } }, { { 346, 357 }, { 422, 432 }, { 484, 492 } } } };
    ok = 1;
    for (int m = 0; m < 2; m++) {
        if (m) { tracks(); wide = (uint32_t)sp_add("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 40); }
        for (int c = 0; c < (m ? 1 : MIX_RELS); c++) {
            for (int i = 0; i < 8; i++) { struct item *it = &brl_it[i]; if (!m) it->cnt = (uint32_t)i, g_got.fit[i] = (mix_fit){ .tempo = -1604, .rel = (uint8_t)c, .off = (int8_t)(i % 3 * 40 - 40), .beat = (uint8_t)(i % 3) }; it->name = it->artist = wide; it->bpm_x100 = 20800; strcpy(it->keyt, m ? "Bbm" : "~Bbm"); it->stems = i & 1; }
            V.cur = 0; V.top = 0; brl_list_nr++; draw(c == 1 ? "widest-mix" : m ? "widest" : NULL);
            for (int k = 0; k < 2; k++) for (int g = 0; g < 3; g++) if (!clear_strip(k, GAP[k][m][g][0], GAP[k][m][g][1])) { ok = 0; printf("     %s, list %d: something at x %d\n", LOOK[k].name, m, GAP[k][m][g][0]); }
        }
    }
    CHECK(ok, "S16 both looks, both lists: with the widest words the columns never touch");
    /* a deck, for a view */
    static song_info K[2]; int rc; tracks();
    D[0].st = D[1].st = 1; D[0].id = D[1].id = 0; CHECK(xrr_browser_deck_info(0, &K[0]) == 0 && !K[0].seq, "V1 no song on the deck");
    D[0].st = 7; D[0].kind = 2; D[0].id = 104; strcpy(t_path[0], "/media/usb1/sda1/Contents/x/77.mp3");
    rc = xrr_browser_deck_info(0, &K[0]); CHECK(rc == 2 && !strcmp(K[0].name, TRACKS[4].title), "V2 it loads: the song already, whatever file was there before");
    D[0].st = 18; strcpy(t_path[0], "/media/usb1/sda1/Contents/x/4.mp3"); rc = xrr_browser_deck_info(0, &K[0]); xrr_brw_turn(-99); xrr_brw_turn(4); if (!info()) tap();
    CHECK(rc == 2 && xrr_browser_deck_info(0, &K[0]) == 1 && !strcmp(K[0].name, info()->name) && !strcmp(K[0].sub, info()->sub) && !strcmp(K[0].bpm, info()->bpm) && !strcmp(K[0].keyt, info()->keyt) && !strcmp(K[0].time, info()->time) && K[0].n == info()->n && !strcmp(K[0].line[1].text, info()->line[1].text) && K[0].rating == info()->rating && K[0].color == info()->color && !strcmp(K[0].comment, info()->comment), "V3 loaded: all the browser's panel says of it, and no news after that");
    CHECK(!strcmp(K[0].comment, comment(4)), "V3 comment '%s'", K[0].comment);
    { song_info f; int fine = 1; static const char *const P[][2] = { { "/Contents/a/b.flac", "FLAC" }, { "/x.y/no end", "" }, { "/x/a.Mp3", "MP3" }, { "", "" }, { "/x/a.", "" }, { "/x/a.verylong", "" }, { "/x/a.b c", "" }, { ".aiff", "AIFF" } };
      for (unsigned k = 0; k < sizeof P / sizeof *P; k++) { memset(&f, 0, sizeof f); songinfo_type(&f, P[k][0]); fine &= !strcmp(f.type, P[k][1]); }
      CHECK(fine && !K[0].type[0], "V3b the file's type from its name, and only in the list's info"); }
    unsigned q = K[0].seq; lib_swap(0, lib_make(2, NTRACKS, 0, 0)); CHECK(xrr_browser_deck_info(0, &K[0]) == 2 && K[0].seq == q + 1 && !strcmp(K[0].name, TRACKS[4].title), "V4 the library is read again: filled again, the same song");
    xrr_keys_set(2); CHECK(xrr_browser_deck_info(0, &K[0]) == 2 && !strcmp(K[0].keyt, "Em"), "V4 another key notation: %s", K[0].keyt); xrr_keys_set(1);
    lib_swap(0, lib_make(2, NTRACKS, 9, 0)); rc = xrr_browser_deck_info(0, &K[0]); CHECK(rc == 2 && !strcmp(K[0].name, "4") && !K[0].n && !K[0].bpm[0], "V5 the number means another song now: the file's name, nothing of the other one");
    lib_swap(0, NULL); rc = xrr_browser_deck_info(0, &K[0]); CHECK(rc == 2 && !strcmp(K[0].name, "4"), "V5 the stick is pulled: the same"); lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick();
    D[1].st = 18; D[1].kind = 3; D[1].id = 0; snprintf(t_path[1], sizeof t_path[1], "/media/usb2/sda1/My Mixes/%0200d.v2.flac", 7); rc = xrr_browser_deck_info(1, &K[1]); CHECK(rc == 2 && strlen(K[1].name) == 127 && K[1].track, "V6 from a folder, a very long name: cut");
    D[1].st = 6; CHECK(xrr_browser_deck_info(1, &K[1]) == 0 && !K[1].track && !K[1].name[0] && xrr_browser_deck_info(1, &K[1]) == 0, "V7 unloaded: nothing"); D[0].st = D[1].st = 1; D[0].id = 0;
    {   static song_info X[2]; t_decks = 4; memset(t_xdk, 0, sizeof t_xdk); CHECK(!xrr_browser_deck_info(2, &X[0]) && !xrr_browser_deck_info(3, &X[1]) && !xrr_browser_deck_info(4, &X[1]), "V9 decks 3 and 4 without a song, and no deck 5");
        for (int d = 0; d < 2; d++) { struct xdeck *x = &t_xdk[d]; x->loaded = 1; x->kind = 2; x->id = 104 + (uint32_t)d; snprintf(x->title, sizeof x->title, "%s", TRACKS[4 + d].title); }
        for (int d = 0; d < 2; d++) CHECK(xrr_browser_deck_info(2 + d, &X[d]) == 2 && xrr_browser_deck_info(2 + d, &X[d]) == 1 && X[d].track && X[d].bpm[0] && X[d].time[0] && !strcmp(X[d].name, TRACKS[4 + d].title), "V9 deck %d: its song in full (%s, %s BPM)", 3 + d, X[d].name, X[d].bpm);
        strcpy(t_xdk[0].title, "Another"); t_xdk[0].id = 103; CHECK(xrr_browser_deck_info(2, &X[0]) == 2 && !strcmp(X[0].name, "Another") && !X[0].bpm[0], "V9 its number means another song now: its title, nothing of the other one"); t_decks = 2; CHECK(!xrr_browser_deck_info(2, &X[0]) && !X[0].track, "V9 deck 3 is off: nothing"); }

    /* comments */
    tracks(); xrr_brw_turn(-99); ok = 1; for (uint32_t i = 0; i < NTRACKS; i++) { ok &= info() && !strcmp(info()->comment, comment(i)); if (i == 2) draw("comment"); if (i == 3) draw("comment-short"); xrr_brw_turn(1); }
    CHECK(ok, "C1 the comment of every song, and none where there is none");

    covers(); waves();

    CHECK(area(), "S17 drawn into a part of a view: nothing outside it, with the longest texts");
    t_view = 1; CHECK(area(), "S18 INFO in CDJ View: the same, with the cover at the right");
    t_view = 2; CHECK(area(), "S18 and with room for INFO: close"); t_view = 0;
    CHECK(!g_bad, "S18 every picture is the same whether it is drawn over the last one or from nothing");

    /* what a turn costs */
    g_again_too = 0; lib_swap(0, lib_make(2, 20000, 0, 0)); tick(); tracks(); if (!info()) tap();
    struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 400; i++) { xrr_brw_turn(1); xrr_brw_draw(g_px[1], &LOOK[1]); } clock_gettime(CLOCK_MONOTONIC, &b);
    double on = ((b.tv_sec - a.tv_sec) * 1e6 + (b.tv_nsec - a.tv_nsec) * 1e-3) / 400; tap(); tap();
    clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 400; i++) { xrr_brw_turn(1); xrr_brw_draw(g_px[1], &LOOK[1]); } clock_gettime(CLOCK_MONOTONIC, &b);
    double off = ((b.tv_sec - a.tv_sec) * 1e6 + (b.tv_nsec - a.tv_nsec) * 1e-3) / 400;
    printf("     a turn in 20,000 tracks, professional: %.0f us with the panel, %.0f us without (here)\n", on, off);

    pthread_t th[2]; pthread_create(&th[0], NULL, t_worker, NULL); pthread_create(&th[1], NULL, t_key, NULL);
    int n = 0; r = 3; for (int i = 0; i < 3000; i++) { r = r * 1103515245u + 12345; tick(); unsigned w = r >> 16; if (w % 7 == 0) xrr_brw_push(); else if (w % 11 == 0) { if (xrr_brw_back()) xrr_brw_open(); } else xrr_brw_turn((int)(w % 21) - 10); if (i % 3 == 0) { xrr_brw_draw(g_px[i & 1], &LOOK[i & 1]); n++; } }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(th[0], NULL); pthread_join(th[1], NULL);
    CHECK(n == 1000, "S19 the library comes and goes, INFO is pressed and the knob turned, all at once: still here");
    lib_swap(0, NULL); covers_away();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
