/* host_waveidx_test.c -- ExtendRR: host test of the search for a track's analysis on the stick (XZ's
 * layered_wave_source.c with our patches, src/mods/wave/wave.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Small sticks are written into a temporary folder. Every pass over a whole USBANLZ folder is counted, and the
 * clock is the test's. The prepared XZ folder goes in with -I. See tests/host.h.
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <string.h>
#include <time.h>
#include "ui/layered_wave.h"
static int t_scans; static long t_sec = 1000000;
static void (*t_folder)(int nth); static int t_nth;     /* called for every folder that a search opens */
static DIR *t_opendir(const char *p) { size_t n = strlen(p); if (n > 8 && !strcmp(p + n - 8, "/USBANLZ")) t_scans++; if (t_folder) t_folder(++t_nth); return opendir(p); }
static time_t t_time(time_t *t) { if (t) *t = t_sec; return t_sec; }
#define opendir t_opendir
#define time t_time
#include "ui/layered_wave_source.c"
#undef opendir
#undef time
#include "host.h"
#include "../src/platform/media.h"
#include "../src/platform/peek.h"

static char t_anlz[400];                            /* what the stick's export says */
static const char *t_colors;                       /* the setting wave_colors; the others are not set */
int xrr_cfg(const char *k, char *o, size_t n) { if (!t_colors || strcmp(k, "wave_colors")) return 0; snprintf(o, n, "%s", t_colors); return 1; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
int xrr_inline_hook(uint32_t a, uint32_t b, uint32_t c, void *f, void **o) { (void)a; (void)b; (void)c; (void)f; (void)o; return -1; }
int xrr_call_hook(uint32_t a, uint32_t b, void *f) { (void)a; (void)b; (void)f; return -1; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
void xrr_screen_column_seen(void) {}
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *w) { (void)w; }
int xrr_browse_running(void) { return 1; }
#include "../src/platform/decks.h"
static int t_mods = 1, t_plays[2];
int xrr_mods_on(void) { return t_mods; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; o->elapsed_ms = o->total_ms = 0; o->playing = t_plays[d]; return 0; }
static int t_lib;                                   /* the library's state: 0 = read, else what it answers (-2, -3) */
static const char *t_known;                         /* the only track it knows (NULL = any) */
int xrr_browse_anlz(const char *s, char *o, size_t n) { if (t_lib) return t_lib; if (t_known && !strstr(s, t_known)) return -1; snprintf(o, n, "%s", t_anlz); return t_anlz[0] ? 0 : -1; }
/* the player's words, which wave.c reads through a pipe: address -> value, 4 bytes wide there and a pointer here */
static struct { uintptr_t at, v; } t_w[16]; static int t_nw, t_have; static uintptr_t t_val;
static ssize_t t_write(int fd, const void *p, size_t n)
{
    for (int i = 0; n == 4 && i < t_nw; i++) if (t_w[i].at == (uintptr_t)p) { t_val = t_w[i].v; t_have = 1; return 4; }
    return write(fd, p, n);
}
static ssize_t t_read(int fd, void *o, size_t n) { if (t_have && n == 4) { t_have = 0; memcpy(o, &t_val, sizeof t_val); return 4; } return read(fd, o, n); }
#define write t_write
#define read t_read
volatile int wave_quick_want, wave_quick_have; void wave_quick_apply(void) {} void wave_quick_poll(void) {}
#include "../src/ask/open_library.h"
static int t_ol = OL_NONE, t_ol_asks;               /* what Open Library answers */
int xrr_openlib_wave(int deck, uint32_t reader, const char *path, struct xrr_ol_wave *o)
{
    (void)deck; (void)reader; (void)path; t_ol_asks++;
    if (t_ol == OL_THERE) { o->count = 600; o->bands = malloc(1800); memset(o->bands, 40, 1800); }
    return t_ol;
}
#include "../src/mods/wave/wave.c"
#undef write
#undef read

static char t_tmp[200], t_stick[300];
static void sh(const char *fmt, ...) { char c[1200]; va_list a; va_start(a, fmt); vsnprintf(c, sizeof c, fmt, a); va_end(a); if (system(c)) { printf("FAIL %s\n", c); exit(1); } }
static void b32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
/* one track's analysis folder: ANLZ0000.DAT names the track, ANLZ0000.2EX holds 100 entries */
static void analysis(const char *dir, const char *track)
{
    uint8_t f[1000]; char p[600]; uint32_t n = (uint32_t)strlen(track) * 2 + 2;
    sh("mkdir -p '%s'", dir);
    memset(f, 0, sizeof f); memcpy(f, "PMAI", 4); b32(f + 4, 28); b32(f + 8, 28 + 16 + n);
    memcpy(f + 28, "PPTH", 4); b32(f + 32, 16); b32(f + 36, 16 + n); b32(f + 40, n);
    for (uint32_t i = 0; i < n / 2; i++) f[45 + 2 * i] = (uint8_t)track[i];
    snprintf(p, sizeof p, "%s/ANLZ0000.DAT", dir); FILE *o = fopen(p, "wb"); fwrite(f, 1, 44 + n, o); fclose(o);
    memset(f, 7, sizeof f); memcpy(f, "PMAI", 4); b32(f + 4, 28); b32(f + 8, 28 + 24 + 300);
    memcpy(f + 28, "PWV7", 4); b32(f + 32, 24); b32(f + 36, 24 + 300); b32(f + 40, 3); b32(f + 44, 100);
    snprintf(p, sizeof p, "%s/ANLZ0000.2EX", dir); o = fopen(p, "wb"); fwrite(f, 1, 28 + 24 + 300, o); fclose(o);
}
static void at(const char *sub, const char *track) { char d[500]; snprintf(d, sizeof d, "%s/PIONEER/USBANLZ/%s", t_stick, sub); analysis(d, track); }
static int find(const char *track)                  /* 1 = its 3-band data was found by the search */
{
    char s[500]; struct xz_wave_load l; snprintf(s, sizeof s, "%s%s", t_stick, track);
    int ok = xz_wave_load_three_band(s, &l) == 0 && l.count == 100; xz_wave_load_free(&l); return ok;
}
static void pass(int sec) { for (int i = 0; i < sec; i += 2) { t_sec += 2; later(2000); index_ahead(0); } }

/* ----------------------- the colour that rekordbox has set on the stick ----------------------- */
static void dev(const char *stick, const char *dir, int colour, int cut)      /* its DEVSETTING.DAT, 140 bytes; cut: only so many of them */
{
    uint8_t f[140] = { 0x60 }; char p[600];
    f[100] = 32; f[104] = 0x78; f[105] = 0x56; f[106] = 0x34; f[107] = 0x12; f[108] = 1; f[112] = f[113] = f[115] = f[116] = f[117] = 1; f[114] = (uint8_t)colour;
    sh("mkdir -p '%s/%s'", stick, dir); snprintf(p, sizeof p, "%s/%s/DEVSETTING.DAT", stick, dir); FILE *o = fopen(p, "wb"); fwrite(f, 1, cut ? (size_t)cut : sizeof f, o); fclose(o);
}
static int put_in(int colour, int cut) { sh("rm -rf '%s'", t_stick); pass(4); at("P001/1", "/Contents/one.mp3"); if (colour >= 0) dev(t_stick, "PIONEER", colour, cut); pass(4); return xrr_wave_look(); }
static void colour(void)
{
    char two[300]; snprintf(two, sizeof two, "%s/usb2/sda1", g_media);
    sh("rm -rf '%s'", t_stick); pass(4); g_says = 0; g_says_root[0] = 0; g_hooked = 1; g_mode = 1; g_look = WL_BASS;
    CHECK(put_in(WS_RGB, 0) == WL_BASS && xrr_wave_pick() == WL_BASS, "W9 what the stick says changes nothing while a look of ours is chosen");
    CHECK(!xrr_wave_set(WL_STICK) && xrr_wave_look() == WL_STOCK && xrr_wave_pick() == WL_STICK && !strcmp(xrr_wave_stick(), "RGB"), "W9 REKORDBOX, and the stick says RGB: the player's own waveform");
    CHECK(put_in(WS_BANDS, 0) == WL_BANDS && !strcmp(xrr_wave_stick(), "3-BAND"), "W9 3Band: 3-BAND");
    CHECK(put_in(WS_BLUE, 0) == WL_STOCK, "W9 BLUE: the player's own");
    CHECK(put_in(-1, 0) == WL_STOCK && put_in(2, 0) == WL_STOCK && put_in(WS_BANDS, 113) == WL_STOCK, "W9 no file, a number nobody knows, a file cut short: nothing changes");
    sh("rm -rf '%s'", t_stick); pass(4); g_says = 0; xrr_wave_set(WL_STICK);
    CHECK(xrr_wave_look() == WL_BANDS && put_in(-1, 0) == WL_BANDS && !xrr_wave_stick()[0], "W9 nothing said by any stick: 3-BAND");
    int first = put_in(WS_BANDS, 0); sh("mkdir -p '%s/PIONEER/USBANLZ'", two); dev(two, "PIONEER", WS_BLUE, 0); pass(4);
    CHECK(first == WL_BANDS && xrr_wave_look() == WL_BANDS, "W9 a second stick that says something else changes no picture");
    sh("rm -rf '%s'", t_stick); pass(4); CHECK(xrr_wave_look() == WL_BANDS, "W9 the first one out: its songs keep their colours");
    CHECK(put_in(WS_RGB, 0) == WL_STOCK, "W9 the next one in: what that says");
    wave_all(0); int off = xrr_wave_pick(); wave_all(1); CHECK(off == WL_STOCK && xrr_wave_pick() == WL_STICK, "W9 All mods OFF and ON: REKORDBOX is still chosen");
    CHECK(!xrr_wave_set(WL_LOUD) && put_in(WS_BANDS, 0) == WL_LOUD && xrr_wave_pick() == WL_LOUD, "W9 a look chosen by hand stays");
    CHECK(wave_look_named("rekordbox", WL_BANDS) == WL_STICK && !strcmp(xrr_wave_word(WL_STICK), "REKORDBOX"), "W9 its word in ExtendRR.txt and in the menu");
    xrr_wave_set(WL_BANDS); uint16_t c[3]; bands_look(); xz_layered_band_colors(c); CHECK(!c[0] && !c[1] && !c[2] && !ov_look(), "W10 wave_colors is not set: the colours as they always were");
    t_colors = "Fire"; bands_look(); xz_layered_band_colors(c); CHECK(c[0] == 0xa942 && c[1] == 0xf463 && c[2] == 0xff96 && ov_look() < 0, "W10 FIRE: three others, and the whole song is drawn again");
    t_colors = "tartan"; bands_look(); xz_layered_band_colors(c); CHECK(!c[0] && !c[1] && !c[2] && !ov_look(), "W10 a word nobody knows: STANDARD"); t_colors = NULL;
    sh("rm -rf '%s' '%s'", t_stick, two); pass(4); xrr_wave_set(WL_BANDS); g_hooked = 0;
}

/* ----------------------- waiting for a library, and searches ----------------------- */
static char t_path[2][600];                         /* what each deck plays ("" = empty) */
static void words(void)                             /* PlayEngine -> Player -> reader -> path, as deck_source follows them */
{
    static const uintptr_t E = 0x10000000, V = 0x20000000, P = 0x30000000, R = 0x40000000;
#define WORD(a, b) (t_w[t_nw].at = (a), t_w[t_nw++].v = (uintptr_t)(b))
    WORD(PE_CELL, E); WORD(E + 12, V); WORD(E + 16, V + 8);
    for (int d = 0; d < 2; d++) { WORD(V + 4 * (uintptr_t)d, P + 0x1000 * (uintptr_t)d); WORD(P + 0x1000 * (uintptr_t)d + 0xc8, R + 0x100 * (uintptr_t)d); WORD(R + 0x100 * (uintptr_t)d + 4, t_path[d]); }
}
static void play(int deck, const char *track) { snprintf(t_path[deck], sizeof t_path[0], "%s%s", track ? t_stick : "", track ? track : ""); }
static void ticks(int sec) { for (int i = 0; i < sec; i++) { later(1000); long now = xrr_now_ms(); sweep(now); deck_tick(0, now); deck_tick(1, now); } }
static int has(int deck, const char *track) { return g_live[deck] && strstr(g_live[deck]->path, track) != NULL; }
static void fresh(void) { play(0, NULL); play(1, NULL); t_folder = NULL; t_lib = 0; t_known = "/known"; ticks(3); xz_wave_index_reset(); t_nth = 0; h_nlog = 0; memset(g_track, 0, sizeof g_track); }
static void export_says(const char *sub) { snprintf(t_anlz, sizeof t_anlz, "%s/PIONEER/USBANLZ/%s/ANLZ0000.DAT", t_stick, sub); }
static int t_seen[20];                              /* what the decks showed when folder n was opened: 1 = deck 1, 2 = deck 2 */
static void other_deck(int n) { later(300); if (n < 20) t_seen[n] = (g_live[0] != NULL) | (g_live[1] != NULL) << 1; if (n == 4) play(1, "/Contents/known.mp3"); }
static void same_deck(int n) { later(300); if (n == 4) play(0, "/Contents/known.mp3"); }
static void library(int n) { later(300); if (n == 4) { t_lib = 0; t_known = "/one"; export_says("P001/1"); } }
static void waiting(void)
{
    sh("rm -rf '%s'", t_stick); t_anlz[0] = 0; pass(4); words(); g_mode = 1;
    at("P001/1", "/Contents/one.mp3"); at("P002/1", "/Contents/two.mp3"); at("P003/1", "/Contents/known.mp3");
    for (int i = 4; i <= 12; i++) { char d[20], t[40]; snprintf(d, sizeof d, "P%03d/1", i); snprintf(t, sizeof t, "/Contents/n%d.mp3", i); at(d, t); }

    fresh(); export_says("P003/1"); int n = t_scans; t_lib = -2; play(0, "/Contents/known.mp3"); ticks(5); t_lib = -3; ticks(100);
    CHECK(!g_live[0] && t_scans == n && log_has("waiting for the library") == 1, "W7 a library that takes 100 s to read: the waveform waits, without a search");
    t_lib = 0; ticks(1); CHECK(has(0, "/known") && t_scans == n && log_has("from the export's analysis path"), "W7 and is there as soon as the library is");
    fresh(); t_lib = -3; play(0, "/Contents/one.mp3"); ticks(119); int early = t_scans - n; ticks(3);
    CHECK(!early && t_scans == n + 1 && has(0, "/one") && log_has("not in a library after 120 s"), "W7 after 120 s it searches the stick all the same");
    fresh(); n = t_scans; t_lib = -3; play(0, "/Contents/one.mp3"); ticks(30); t_lib = -2; early = t_scans - n; ticks(1);
    CHECK(!early && has(0, "/one"), "W7 a library that turns out unreadable after 30 s: it searches at once");
    fresh(); t_lib = -2; play(0, "/Contents/one.mp3"); ticks(19); early = g_live[0] != NULL; ticks(3);
    CHECK(!early && has(0, "/one"), "W7 no library being read: 20 s, as before");

    fresh(); export_says("P003/1"); memset(t_seen, 0, sizeof t_seen); t_folder = other_deck; n = t_scans; play(0, "/Contents/one.mp3"); ticks(1);
    CHECK(t_scans == n + 1 && t_seen[4] == 0 && t_seen[6] == 2 && t_seen[13] == 2, "W8 while deck 1's search goes on, deck 2's waveform is loaded from the export");
    CHECK(has(0, "/one") && has(1, "/known"), "W8 and deck 1 has its own after the search");
    fresh(); t_folder = same_deck; play(0, "/Contents/one.mp3"); ticks(1);
    CHECK(has(0, "/known") && log_has("3-band loaded") == 1, "W8 another track loaded on the searching deck itself: its waveform, not the searched one's");
    fresh(); t_folder = library; t_lib = -2; play(0, "/Contents/one.mp3"); ticks(22);
    CHECK(has(0, "/one") && log_has("from the export's analysis path") == 1 && !log_has("(index search)") && log_has("3-band loaded") == 1, "W8 the library is there in the middle of the search: loaded from it, once");
    fresh(); t_folder = other_deck; t_known = NULL; export_says("P002/1"); play(0, "/Contents/one.mp3"); ticks(1);
    CHECK(log_has("names another track") <= 3 && has(0, "/one"), "W8 an export that names the wrong file is not asked over and over during a search");
    ticks(1); CHECK(has(1, "/known"), "W8 and that deck's own search comes next");
    play(0, NULL); play(1, NULL); ticks(3);
}
/* a song that no analysis is found of */
static void without(void)
{
    fresh(); t_ol = OL_NONE; t_ol_asks = 0; export_says("P003/1"); play(1, "/Contents/known.mp3"); ticks(1);
    CHECK(has(1, "/known") && !t_ol_asks, "W10 a song with an analysis: Open Library is not asked");
    play(0, "/Contents/bare.mp3"); ticks(5);
    CHECK(!g_live[0] && t_ol_asks && g_nodata_impl[0], "W10 one without, and Open Library is off: the player's own waveform, as before");
    t_ol = OL_ON_ITS_WAY; ticks(3); CHECK(!g_live[0] && g_nodata_impl[0] && !xrr_wave_reading(0), "W10 while it is made: the player's own, and nobody waits for ours");
    t_ol = OL_THERE; ticks(1); const uint32_t gen = has(0, "/bare") ? g_live[0]->gen : 0; const int asks = t_ol_asks;
    CHECK(gen && g_live[0]->data.count == 600 && g_live[0]->data.normalization == 120 && !g_live[0]->phr && !g_live[0]->key, "W10 then it is on the deck: a waveform, and no sections");
    ticks(30); CHECK(has(0, "/bare") && g_live[0]->gen == gen && t_ol_asks == asks, "W10 once, and it stays");
    play(0, "/Contents/known.mp3"); ticks(1); CHECK(has(0, "/known") && t_ol_asks == asks, "W10 the next song with an analysis gets that");
    play(0, NULL); play(1, NULL); ticks(3); CHECK(!g_live[0] && !g_live[1], "W10 empty decks have none"); t_ol = OL_NONE;
}

int main(void)
{
    const char *t = getenv("TMPDIR"); snprintf(t_tmp, sizeof t_tmp, "%s/xrr-waveidx.XXXXXX", t && *t ? t : "/tmp");
    if (!mkdtemp(t_tmp)) return 1;
    xz_wave_index_step = search_step;               /* as the worker sets it */
    snprintf(g_media, sizeof g_media, "%s/media", t_tmp); snprintf(t_stick, sizeof t_stick, "%s/usb1/sdb1", g_media);
    char away[300]; snprintf(away, sizeof away, "%s/away", t_tmp);

    at("P001/00000001", "/Contents/one.mp3"); at("P002/00000001", "/Contents/two.mp3"); pass(2);
    CHECK(find("/Contents/one.mp3") && t_scans == 1, "P04 the first search reads the analysis folders once");
    pass(60); CHECK(find("/Contents/two.mp3") && t_scans == 1, "P04 a track that is there needs no second pass");
    for (int i = 0; i < 60; i++) { pass(60); if (find("/Contents/none.mp3")) break; }
    printf("     a track without analysis, tried every 60 s for an hour: %d passes over the folders\n", t_scans);
    CHECK(t_scans == 2, "P04 a track without analysis makes them be read once more, not every minute");
    for (int i = 0; i < 20; i++) { char n[40]; snprintf(n, sizeof n, "/Contents/none%d.mp3", i); pass(60); find(n); }
    CHECK(t_scans == 2, "P04 and further tracks without analysis do not start it again");
    CHECK(find("/Contents/one.mp3") && t_scans == 2, "P04 the others are still found");

    /* another stick in the same place */
    sh("rm -rf '%s'", t_stick); pass(4); at("P001/00000009", "/Contents/new.mp3"); pass(4);
    CHECK(find("/Contents/new.mp3"), "P04 the next stick is searched on its own");
    CHECK(t_scans == 3, "P04 with one pass");
    /* a stick without the folder, then one with it */
    sh("rm -rf '%s'", t_stick); pass(4); sh("mkdir -p '%s/Contents'", t_stick); pass(4); find("/Contents/x.mp3"); pass(60); find("/Contents/x.mp3");
    sh("rm -rf '%s'", t_stick); pass(4); at("P001/00000003", "/Contents/x.mp3"); pass(4);
    CHECK(find("/Contents/x.mp3"), "P04 a stick without analysis leaves nothing behind for the next one");

    /* links out of the stick */
    sh("rm -rf '%s'", t_stick); pass(4); at("P001/00000001", "/Contents/in.mp3"); at("P003/00000001", "/Contents/half.mp3");
    analysis(away, "/Contents/out.mp3"); sh("mkdir '%s/g' && cp -R '%s' '%s.x' && mv '%s.x' '%s/g/1'", away, away, away, away, away);
    at("P004/00000001", "/Contents/file.mp3"); sh("rm '%s/PIONEER/USBANLZ/P004/00000001/ANLZ0000.DAT' && ln -s '%s/ANLZ0000.DAT' '%s/PIONEER/USBANLZ/P004/00000001/'", t_stick, away, t_stick);
    CHECK((pass(4), find("/Contents/in.mp3")) && !find("/Contents/out.mp3"), "S04 an ANLZ0000.DAT that is a link out of the stick is left out");
    sh("rm -rf '%s/PIONEER/USBANLZ/P004' && ln -s '%s' '%s/PIONEER/USBANLZ/P001/00000002'", t_stick, away, t_stick); xz_wave_index_reset();
    CHECK(find("/Contents/in.mp3") && !find("/Contents/out.mp3"), "S04 and so is a track's folder that is one");
    sh("rm '%s/PIONEER/USBANLZ/P001/00000002' && ln -s '%s/g' '%s/PIONEER/USBANLZ/P005'", t_stick, away, t_stick); xz_wave_index_reset();
    CHECK(find("/Contents/in.mp3") && !find("/Contents/out.mp3"), "S04 and a whole group of folders");
    struct xz_wave_load l; char s[500]; snprintf(s, sizeof s, "%s/Contents/half.mp3", t_stick); snprintf(t_anlz, sizeof t_anlz, "%s/PIONEER/USBANLZ/P003/00000001/ANLZ0000.DAT", t_stick);
    char dat[600]; uint32_t beats, *grid = NULL; CHECK(load_direct(s, &l, dat, &beats, &grid) == 0 && l.count == 100, "S04 the file the export names is read"); xz_wave_load_free(&l); free(grid); grid = NULL;
    sh("cd '%s/PIONEER/USBANLZ/P003/00000001' && rm ANLZ0000.2EX && ln -s '%s/ANLZ0000.2EX' .", t_stick, away);
    CHECK(load_direct(s, &l, dat, &beats, &grid) == -1, "S04 but not when the ANLZ0000.2EX next to it is a link"); free(grid);
    CHECK(!find("/Contents/half.mp3"), "S04 nor by the search");
    sh("mv '%s/PIONEER' '%s/p' && ln -s '%s/p' '%s/PIONEER'", t_stick, t_tmp, t_tmp, t_stick); xz_wave_index_reset();
    CHECK(!find("/Contents/in.mp3"), "S04 a PIONEER folder that is itself a link is not searched");
    sh("rm '%s/PIONEER'", t_stick); colour();
    waiting();
    without();
    sh("rm -rf '%s'", t_tmp);
    RESULT();
}
