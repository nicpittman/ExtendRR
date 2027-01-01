/* host_cover_test.c -- ExtendRR: host test of the covers for INFO (src/mods/browse/cover.c): the decoder on good,
 * damaged and hostile files, and the thread that reads them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only with AddressSanitizer does the damaged part say much. COVER_ROUNDS=<n> sets how many damaged files it tries.
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "../src/mods/browse/cover.h"
#include "../src/mods/browse/preview.h"
#include "cover_pics.h"

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static long T = 1000;
long xrr_now_ms(void) { return __atomic_load_n(&T, __ATOMIC_ACQUIRE); }
void xrr_log(const char *f, ...) { (void)f; }
void xrr_thread_tag(const char *t, const char *n) { (void)t; (void)n; }
int  xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *who) { (void)who; }

static char t_dir[200], t_file[300];
static void put(const char *name, const void *b, size_t n)
{
    snprintf(t_file, sizeof t_file, "%s/%s", t_dir, name);
    FILE *f = fopen(t_file, "wb"); if (!f || fwrite(b, 1, n, f) != n || fclose(f)) { printf("cannot write %s\n", t_file); exit(1); }
}
/* the library's part: a number of reads, and how long the stick takes */
static int t_reads, t_slow; static char t_last[300];
int xrr_browse_cover(const char *dir, const char *cover, char *out, size_t cap)
{
    __atomic_add_fetch(&t_reads, 1, __ATOMIC_ACQ_REL);
    int ms = __atomic_load_n(&t_slow, __ATOMIC_ACQUIRE); if (ms) usleep((unsigned)ms * 1000);
    snprintf(t_last, sizeof t_last, "%s", cover);
    return snprintf(out, cap, "%s%s", dir, cover) < (int)cap && !access(out, R_OK) ? 0 : -1;
}
static int t_loads;                              /* a deck loads */
int xrr_browse_loads(void) { return __atomic_load_n(&t_loads, __ATOMIC_ACQUIRE); }
int xrr_browse_preview(const char *dir, const char *path, char *out, size_t cap) { return xrr_browse_cover(dir, path, out, cap); }
static int reads(void) { return __atomic_load_n(&t_reads, __ATOMIC_ACQUIRE); }

/* ------------------------------- the decoder ------------------------------- */
static struct { uint16_t before[80], px[COVER_PX * COVER_PX], after[80]; } P;
static int near(int x, int y, int r, int g, int b)      /* within 5 % of the range */
{
    int p = P.px[y * COVER_PX + x], R = (p >> 11) * 255 / 31, G = (p >> 5 & 63) * 255 / 63, B = (p & 31) * 255 / 31;
    return abs(R - r) <= 14 && abs(G - g) <= 14 && abs(B - b) <= 14;
}
static int is_sun(void) { return near(4, 4, 32, 24, 72) && near(40, 30, 248, 144, 32) && near(8, 70, 16, 96, 112) && near(72, 70, 16, 96, 112); }
static int is_tiles(void) { return near(12, 12, 224, 40, 40) && near(68, 12, 40, 200, 80) && near(12, 68, 48, 80, 232) && near(68, 68, 232, 216, 64); }
static int go(const char *name, const void *b, size_t n) { memset(&P, 0xa5, sizeof P); if (b) put(name, b, n); else snprintf(t_file, sizeof t_file, "%s", name); return cover_read(t_file, P.px, NULL); }
static int outside(void) { for (int i = 0; i < 80; i++) if (P.before[i] != 0xa5a5 || P.after[i] != 0xa5a5) return 1; return 0; }
#define PIC(p) go("a.jpg", p, sizeof p)
static int never(void) { return 0; }
/* asked before every piece that is read, and before every step of the decoder: is a file open now, and how is the thread scheduled? */
static int t_free, t_open, t_shut, t_after, t_policy[2];
static int next_fd(void) { int fd = open("/dev/null", O_RDONLY); close(fd); return fd; }
static int policy(void)
{
#ifdef __linux__
    return sched_getscheduler(0);
#else
    return 0;
#endif
}
static int watch(void) { int o = next_fd() != t_free; if (o) { t_open++; t_after += t_shut > 0; } else t_shut++; t_policy[o] = policy(); return 1; }
static unsigned g_r = 1;
static unsigned rnd(unsigned n) { g_r = g_r * 1103515245u + 12345; return (g_r >> 8) % n; }

static void decoder(void)
{
    static unsigned char b[300 * 1024]; int bad = 0, shown = 0;
    CHECK(!PIC(SUN) && is_sun(), "A1 baseline, 4:2:0, as rekordbox writes them: every colour where it belongs");
    CHECK(!PIC(TILES) && is_tiles(), "A2 4:4:4"); CHECK(!PIC(HALF) && is_tiles(), "A2 4:2:2"); CHECK(!PIC(RESTART) && is_tiles(), "A2 with restart marks");
    CHECK(!PIC(GREY) && near(4, 4, 32, 32, 32), "A2 grey");
    CHECK(PIC(PROGRESSIVE), "A3 progressive: refused"); CHECK(PIC(WIDE), "A3 88 x 80: refused");
    CHECK(go("a.jpg", "", 0) && go("a.jpg", "GIF89a", 6) && go("a.jpg", "\xff\xd8", 2) && go("a.jpg", "\xff\xd8\xff\xd9", 4), "A4 empty, a GIF, only a start, start and end: refused");
    memset(b, 0, sizeof b); CHECK(go("a.jpg", b, sizeof b), "A4 300 KB of zeros: refused");
    snprintf(t_file, sizeof t_file, "%s/none.jpg", t_dir); CHECK(cover_read(t_file, P.px, NULL), "A5 no such file"); CHECK(go(t_dir, NULL, 0), "A5 a folder");
    { char p[300]; snprintf(p, sizeof p, "%s/pipe.jpg", t_dir); mkfifo(p, 0600); CHECK(go(p, NULL, 0), "A5 a pipe nobody writes to: refused, and it does not wait"); unlink(p); }
    CHECK(go("/dev/zero", NULL, 0), "A5 a file without an end: refused");
    put("a.jpg", SUN, sizeof SUN); CHECK(cover_read(t_file, P.px, never), "A6 nobody wants it any more: stopped");
    t_free = next_fd(); int before = policy(), ok = !cover_read(t_file, P.px, watch) && is_sun();
    CHECK(ok && t_open > 0 && t_open < 4 && t_shut > 1 && !t_after && next_fd() == t_free, "A7 read in one go and closed, then decoded: open %d times asked, closed %d times", t_open, t_shut);
#ifdef __linux__
    { const struct sched_param p = { 0 }; sched_setscheduler(0, SCHED_IDLE, &p);
      t_open = t_shut = 0; t_policy[0] = t_policy[1] = -1; ok = !cover_read(t_file, P.px, watch);
      CHECK(ok && policy() == SCHED_IDLE && t_policy[0] == SCHED_IDLE && t_policy[1] == SCHED_IDLE, "A7 a thread with only idle time keeps to it, also while the file is open: the sound comes first");
      sched_setscheduler(0, before, &p); }
#else
    (void)before;
#endif

    /* what is said about the picture is a lie: at every place where a size or a number stands */
    size_t sof = 0; for (size_t i = 0; i + 1 < sizeof SUN; i++) if (SUN[i] == 0xff && SUN[i + 1] == 0xc0) { sof = i; break; }
    static const unsigned short SIZE[] = { 0, 1, 79, 81, 88, 240, 4096, 65535 };
    for (int k = 0; k < 8; k++) for (int w = 0; w < 2; w++) {
        memcpy(b, SUN, sizeof SUN); b[sof + 5 + 2 * w] = (unsigned char)(SIZE[k] >> 8); b[sof + 6 + 2 * w] = (unsigned char)SIZE[k];
        if (!go("a.jpg", b, sizeof SUN) || outside()) bad++;
    }
    CHECK(!bad, "B1 another width or height in its head, up to 65535: refused");
    for (size_t i = 2; i < sizeof SUN; i++) {                              /* every single byte, five ways */
        static const unsigned char V[5] = { 0, 0xff, 0x7f, 1, 0x80 };
        if (i > 900 && i % 5) continue;
        for (int k = 0; k < 5; k++) { memcpy(b, SUN, sizeof SUN); b[i] = V[k]; shown += !go("a.jpg", b, sizeof SUN); bad += outside(); }
    }
    CHECK(!bad, "B2 every byte of its head changed, one by one: nothing outside the picture (%d still gave one)", shown);
    bad = shown = 0; for (size_t n = 0; n < sizeof SUN - 2; n++) { int rc = go("a.jpg", SUN, n); bad += outside(); shown += !rc; }
    CHECK(!bad && shown <= 8, "B3 cut off after every byte: refused (%d of the last ones were whole)", shown);
    {   /* tables that fill the work area, over and over; and a head with 200 KB of nothing in it */
        size_t n = 2; memcpy(b, "\xff\xd8", 2);
        for (int k = 0; k < 40; k++) { static const unsigned char H[4] = { 0xff, 0xdb, 0, 67 }; memcpy(b + n, H, 4); memset(b + n + 4, 1, 65); b[n + 4] = (unsigned char)(k & 3); n += 69; }
        memcpy(b + n, SUN + 2, sizeof SUN - 2); CHECK(go("a.jpg", b, n + sizeof SUN - 2) && !outside(), "B4 40 tables: refused, the work area is what it is");
        n = 2; for (int k = 0; k < 3; k++) { b[n] = 0xff; b[n + 1] = 0xe1; b[n + 2] = 0xff; b[n + 3] = 0xff; memset(b + n + 4, 0xff, 65533); n += 65537; }
        memcpy(b + n, SUN + 2, sizeof SUN - 2); CHECK(!go("a.jpg", b, n + sizeof SUN - 2) && is_sun(), "B5 196 KB of something else before the picture: still shown");
        b[n] = 0xff; b[n + 1] = 0xe1; b[n + 2] = 0xff; b[n + 3] = 0xff; n += 65537; memcpy(b + n, SUN + 2, sizeof SUN - 2); CHECK(go("a.jpg", b, n + sizeof SUN - 2), "B5 262 KB: over the limit, refused");
    }
    const char *e = getenv("COVER_ROUNDS"); int rounds = 0; for (; e && *e >= '0' && *e <= '9' && rounds < 100000000; e++) rounds = rounds * 10 + *e - '0';
    if (!rounds) rounds = 20000;
    static const struct { const unsigned char *b; size_t n; } OF[] = { { SUN, sizeof SUN }, { TILES, sizeof TILES }, { HALF, sizeof HALF }, { RESTART, sizeof RESTART }, { GREY, sizeof GREY }, { PROGRESSIVE, sizeof PROGRESSIVE }, { WIDE, sizeof WIDE } };
    bad = shown = 0; struct timespec a, z; double worst = 0;
    for (int k = 0; k < rounds; k++) {
        int of = (int)rnd(7); size_t n = OF[of].n, head = rnd(2) ? 700 : n; memcpy(b, OF[of].b, n);
        for (unsigned c = 1 + rnd(8); c; c--) { size_t at = 2 + rnd((unsigned)head - 2); if (at >= n) continue; if (rnd(4)) b[at] = (unsigned char)rnd(256); else { size_t m = rnd(40); if (at + m < n) memmove(b + at, b + at + m, n - at - m), n -= m; } }
        put("a.jpg", b, n); memset(P.before, 0xa5, sizeof P.before); memset(P.after, 0xa5, sizeof P.after);
        clock_gettime(CLOCK_MONOTONIC, &a); shown += !cover_read(t_file, P.px, NULL); clock_gettime(CLOCK_MONOTONIC, &z); bad += outside();
        double ms = (z.tv_sec - a.tv_sec) * 1e3 + (z.tv_nsec - a.tv_nsec) * 1e-6; if (ms > worst) worst = ms;
    }
    CHECK(!bad, "B6 %d files damaged at random: nothing outside the picture, none hangs (%d gave one; the slowest %.1f ms here)", rounds, shown, worst);
}

/* -------------------------------- the thread ------------------------------- */
static uint16_t Q[COVER_ASKERS][COVER_PX * COVER_PX];
static unsigned ask(int who, const char *path, const char *song) { return cover_ask(who, t_dir, path, song); }
static int later(long ms) { __atomic_add_fetch(&T, ms, __ATOMIC_ACQ_REL); return 1; }
static int comes(int who, unsigned nr, int ms)           /* as the browser's tick, for up to ms really */
{
    for (int i = 0; i <= ms / 10; i++) { if (cover_get(who, nr, Q[who])) { memcpy(P.px, Q[who], sizeof P.px); return 1; } usleep(10000); }
    return 0;
}
static void thread(void)
{
    char p[40]; int n;
    put("sun.jpg", SUN, sizeof SUN); put("tiles.jpg", TILES, sizeof TILES); put("bad.jpg", SUN, 700);
    CHECK(!ask(0, "", "/a.mp3") && !cover_get(0, 0, Q[0]), "C1 a song without a cover: 0");
    unsigned s = ask(0, "/sun.jpg", "/a.mp3"), t;
    CHECK(s && !cover_get(0, s, Q[0]) && !comes(0, s, 600) && !reads(), "C2 asked for, and the knob has not rested yet: not read, however long that takes");
    later(250); CHECK(comes(0, s, 3000) && is_sun() && reads() == 1, "C3 it rested: read once, here it is");
    for (int i = 0; i < 30; i++) { snprintf(p, sizeof p, "/none%d.jpg", i); t = ask(0, p, "/b.mp3"); cover_get(0, t, Q[0]); later(20); usleep(10000); }
    CHECK(reads() == 1, "C4 30 songs go by: nothing is read"); cover_drop(0); later(1000); usleep(500000); CHECK(reads() == 1, "C4 nor when the panel closes then");
    CHECK(ask(0, "/sun.jpg", "/a.mp3") == s && cover_get(0, s, Q[0]) && reads() == 1, "C5 the first again: at once, from memory");
    t = ask(0, "/sun.jpg", "/other/a.mp3"); CHECK(t != s && !cover_get(0, t, Q[0]), "C6 the same path for another song, as on another stick: not taken for the same");
    put("sun.jpg", TILES, sizeof TILES); later(250); CHECK(comes(0, t, 3000) && is_tiles(), "C6 read anew"); put("sun.jpg", SUN, sizeof SUN);

    n = reads(); t = ask(0, "/bad.jpg", "/c.mp3"); cover_get(0, t, Q[0]); later(250); CHECK(!comes(0, t, 900) && reads() == n + 1, "C7 a damaged one: no cover, and it is tried once");
    ask(0, "/sun.jpg", "/a.mp3"); usleep(600000); put("bad.jpg", TILES, sizeof TILES); t = ask(0, "/bad.jpg", "/c.mp3"); cover_get(0, t, Q[0]); later(250); CHECK(comes(0, t, 3000) && is_tiles(), "C7 the cursor comes to it again, and now it can be read: shown");

    /* the next song while the stick is still busy with the last one */
    __atomic_store_n(&t_slow, 300, __ATOMIC_RELEASE); n = reads(); t = ask(0, "/sun.jpg", "/slow.mp3"); cover_get(0, t, Q[0]); later(250); while (reads() == n) usleep(5000);
    unsigned u = ask(0, "/tiles.jpg", "/next.mp3"); struct timespec a, z; clock_gettime(CLOCK_MONOTONIC, &a); cover_get(0, u, Q[0]); clock_gettime(CLOCK_MONOTONIC, &z);
    CHECK((z.tv_sec - a.tv_sec) * 1000 + (z.tv_nsec - a.tv_nsec) / 1000000 < 100, "C8 the stick takes its time: whoever asks does not wait for it");
    later(250); CHECK(comes(0, u, 4000) && is_tiles(), "C8 the next one comes"); __atomic_store_n(&t_slow, 0, __ATOMIC_RELEASE);
    CHECK(ask(0, "/sun.jpg", "/slow.mp3") == t && !cover_get(0, t, Q[0]), "C8 the one that was left behind was dropped, not kept");

    /* three askers, and no more kept than there is room for */
    cover_drop(0); unsigned d1 = ask(1, "/sun.jpg", "/deck1.mp3"), d2 = ask(2, "/tiles.jpg", "/deck2.mp3"); cover_get(1, d1, Q[1]); cover_get(2, d2, Q[2]); later(250);
    CHECK(comes(1, d1, 3000) && is_sun() && comes(2, d2, 3000) && is_tiles(), "C9 one for each deck");
    for (int i = 0; i < 12; i++) { char f[20]; snprintf(f, sizeof f, "/l%d.mp3", i); t = ask(0, i & 1 ? "/sun.jpg" : "/tiles.jpg", f); cover_get(0, t, Q[0]); later(250); if (!comes(0, t, 3000) || (i & 1 ? !is_sun() : !is_tiles())) break; if (i == 11) t = 0; }
    CHECK(!t, "C10 12 songs one after the other: each its own");
    CHECK(cover_get(1, d1, Q[1]) && cover_get(2, d2, Q[2]), "C10 the decks' are still there: what somebody looks at is not thrown out");
    n = 0; for (int i = 0; i < 12; i++) { char f[20]; snprintf(f, sizeof f, "/l%d.mp3", i); n += cover_get(0, ask(0, i & 1 ? "/sun.jpg" : "/tiles.jpg", f), Q[0]); }
    CHECK(n == 6, "C10 8 are kept: the decks' two and the last 6 (%d)", n);
    { static char dir[600]; memset(dir, 'd', sizeof dir - 1); CHECK(!cover_ask(0, dir, "/a.jpg", "/x.mp3"), "C11 a path that does not fit: none"); }

    /* a deck loads: the stick is the player's */
    __atomic_store_n(&t_loads, 1, __ATOMIC_RELEASE); n = reads(); t = ask(0, "/sun.jpg", "/loads.mp3"); cover_get(0, t, Q[0]); later(5000);
    CHECK(!comes(0, t, 500) && reads() == n, "C13 while a deck loads nothing is read"); __atomic_store_n(&t_loads, 0, __ATOMIC_RELEASE); CHECK(comes(0, t, 3000) && is_sun(), "C13 and then it comes");

    /* everything at once, for ThreadSanitizer */
    int got = 0; for (int i = 0; i < 400; i++) { char f[20]; int who = (int)rnd(3); snprintf(f, sizeof f, "/r%u.mp3", rnd(12)); unsigned nr = ask(who, rnd(3) ? "/sun.jpg" : "/bad.jpg", f); if (rnd(5) == 0) cover_drop(who); for (int k = 0; k < 6; k++) { got += cover_get(who, nr, Q[who]); usleep(1000); } later(100); }
    CHECK(got, "C12 three askers in a hurry: still here");
    for (int who = 0; who < COVER_ASKERS; who++) cover_drop(who);
}

/* --------------------------- the small waveform ---------------------------- */
static void wave_rgb(void);
static uint8_t g_an[9000]; static size_t g_anl;
static void w32(size_t at, uint32_t v) { for (int i = 0; i < 4; i++) g_an[at + (size_t)i] = (uint8_t)(v >> (24 - 8 * i)); }
/* an analysis file as rekordbox writes them: PPTH, PQTZ (long), PWAV with the columns n, n + 1 .., PWV2 */
static void anlz(int n)
{
    static const struct { const char *name; uint32_t head, len; } PART[] = { { "PPTH", 16, 200 }, { "PQTZ", 24, 24 + 8 * 700 }, { "PWAV", 20, 420 }, { "PWV2", 20, 120 } };
    size_t at = 28; memset(g_an, 0, sizeof g_an); memcpy(g_an, "PMAI", 4); w32(4, 28);
    for (int k = 0; k < 4; k++) {
        memcpy(g_an + at, PART[k].name, 4); w32(at + 4, PART[k].head); w32(at + 8, PART[k].len);
        if (k == 2) { w32(at + 12, PREVIEW_W); w32(at + 16, 0x00100000); for (int c = 0; c < PREVIEW_W; c++) g_an[at + 20 + (size_t)c] = (uint8_t)(n + c); }
        at += PART[k].len;
    }
    g_anl = at; w32(8, (uint32_t)at);
}
#define WAV (28 + 200 + 24 + 8 * 700)
static struct { uint8_t before[64], col[PREVIEW_W], after[64]; } W;
static int wave_of(size_t n) { memset(&W, 0xa5, sizeof W); put("a.DAT", g_an, n); return preview_read(t_file, W.col); }
static int wave_is(int n) { for (int c = 0; c < PREVIEW_W; c++) if (W.col[c] != (uint8_t)(n + c)) return 0; return 1; }
static int wave_over(void) { for (int i = 0; i < 64; i++) if (W.before[i] != 0xa5 || W.after[i] != 0xa5) return 1; return 0; }
static int wave_comes(unsigned nr, int ms) { for (int i = 0; i <= ms / 10; i++) { if (preview_get(PREVIEW_BROWSER, nr, W.col)) return 1; usleep(10000); } return 0; }
/* and its colours: PWV3 (long), PWV4 with 1,200 columns of 6 bytes; column c of ours has red c / 4, green 100 and blue 50 */
static struct { uint8_t before[64], rgb[PREVIEW_W][3], after[64]; } R;
#define RGB_AT (28 + 24 + 600)
#define RGB_N  (RGB_AT + 24 + 7200)
static void ext(void)
{
    memset(g_an, 0, sizeof g_an); memcpy(g_an, "PMAI", 4); w32(4, 28); w32(8, RGB_N);
    memcpy(g_an + 28, "PWV3", 4); w32(32, 24); w32(36, 624);
    memcpy(g_an + RGB_AT, "PWV4", 4); w32(RGB_AT + 4, 24); w32(RGB_AT + 8, 7224); w32(RGB_AT + 12, 6); w32(RGB_AT + 16, 1200);
    for (int c = 0; c < 1200; c++) { uint8_t *b = g_an + RGB_AT + 24 + c * 6; b[0] = b[1] = b[2] = 255; b[3] = (uint8_t)(c / 12); b[4] = 100; b[5] = 50; }
}
static int rgb_of(size_t n) { char p[600]; memset(&R, 0xa5, sizeof R); put("a.EXT", g_an, n); snprintf(p, sizeof p, "%s/a.DAT", t_dir); return preview_read_rgb(p, R.rgb); }
static int rgb_over(void) { for (int i = 0; i < 64; i++) if (R.before[i] != 0xa5 || R.after[i] != 0xa5) return 1; return 0; }
static void wave_rgb(void)
{
    int bad = 0, over = 0, wrong = 0;
    ext(); CHECK(!rgb_of(RGB_N) && !rgb_over(), "W7 the colours in the file beside it");
    for (int c = 0; c < PREVIEW_W; c++) wrong += R.rgb[c][1] != 255 || R.rgb[c][2] != 127 || abs(R.rgb[c][0] - (c / 4) * 255 / 100) > 1;
    CHECK(!wrong, "W7 each column's own, the strongest full (%d wrong)", wrong);
    for (int c = 0; c < 1200; c++) memset(g_an + RGB_AT + 24 + c * 6, 0, 6);
    CHECK(!rgb_of(RGB_N) && R.rgb[0][0] == 255 && R.rgb[399][2] == 255, "W7 silence has no colour: white, and nothing is divided by 0");
    ext(); for (size_t k = 0; k < RGB_N; k += k < RGB_AT ? 41 : 97) { bad += !rgb_of(k); over += rgb_over(); }
    CHECK(!bad && !over, "W8 it ends anywhere before its end: none");
    ext(); w32(RGB_AT + 16, 1201); CHECK(rgb_of(RGB_N), "W8 another number of columns: none");
    ext(); w32(RGB_AT + 12, 2); CHECK(rgb_of(RGB_N), "W8 columns of another size: none");
    CHECK(preview_read_rgb("/none/a.DAT", R.rgb) && preview_read_rgb("a", R.rgb) && preview_read_rgb("/none/a.TXT", R.rgb), "W8 no file, no such name: none");
    for (int i = 0; i < 1500; i++) { ext(); for (uint32_t k = 1 + rnd(4); k; k--) g_an[rnd(2) ? rnd(52) : RGB_AT + rnd(24)] = (uint8_t)rnd(256); rgb_of(RGB_N); over += rgb_over(); }
    CHECK(!over, "W8 1,500 damaged ones: nothing beside its place");
}
static void wave(void)
{
    wave_rgb();
    char p[40]; int n, bad = 0, over = 0, got = 0; unsigned t;
    anlz(7); CHECK(!wave_of(g_anl) && wave_is(7) && !wave_over(), "W1 the small waveform of an analysis file");
    for (size_t k = 0; k < WAV + 420; k += k < WAV - 40 && k > 60 ? 37 : 1) { bad += !wave_of(k); over += wave_over(); }
    CHECK(!bad && !over, "W2 the file ends anywhere before its end: none");
    anlz(7); w32(WAV + 12, 401); CHECK(wave_of(g_anl), "W3 another number of columns: none");
    anlz(7); w32(WAV + 8, 300); CHECK(wave_of(g_anl), "W3 a part too short for its columns: none");
    anlz(7); w32(28 + 8, 0); CHECK(wave_of(g_anl), "W3 a part without a length: none, and it does not hang");
    anlz(7); w32(28 + 8, 0xfffffff0u); CHECK(wave_of(g_anl), "W3 a part longer than any file: none");
    anlz(7); w32(4, 0xffffffffu); CHECK(wave_of(g_anl), "W3 a head longer than any file: none");
    CHECK(preview_read(t_dir, W.col) && preview_read("/none/at/all", W.col), "W3 a folder, no file: none");
    for (int i = 0; i < 20000; i++) { anlz(7); for (uint32_t k = 1 + rnd(4); k; k--) g_an[rnd(2) ? rnd(28) : rnd(2) ? 28 + rnd(16) : WAV + rnd(20)] = (uint8_t)rnd(256); if (i % 10 == 0) { got += !wave_of(g_anl); over += wave_over(); } }
    CHECK(!over, "W4 2,000 damaged ones: nothing beside its place (%d gave one all the same)", got);

    /* asked for */
    anlz(9); put("w.DAT", g_an, g_anl); put("short.DAT", g_an, WAV + 100);
    CHECK(!preview_ask(PREVIEW_BROWSER, t_dir, "") && !preview_get(PREVIEW_BROWSER, 0, W.col), "W5 a song that was never analysed: 0");
    n = reads(); t = preview_ask(PREVIEW_BROWSER, t_dir, "/w.DAT"); CHECK(t && !preview_get(PREVIEW_BROWSER, t, W.col) && !wave_comes(t, 400) && reads() == n, "W6 the knob has not rested yet: not read");
    __atomic_store_n(&t_loads, 1, __ATOMIC_RELEASE); later(3000); CHECK(!wave_comes(t, 400) && reads() == n, "W6 it rests, but a deck loads: not read");
    __atomic_store_n(&t_loads, 0, __ATOMIC_RELEASE); CHECK(wave_comes(t, 3000) && wave_is(9) && reads() == n + 1, "W6 it has loaded: read once, here it is");
    for (int i = 0; i < 30; i++) { snprintf(p, sizeof p, "/none%d.DAT", i); preview_get(PREVIEW_BROWSER, preview_ask(PREVIEW_BROWSER, t_dir, p), W.col); later(20); usleep(5000); }
    CHECK(reads() == n + 1, "W7 30 songs go by: nothing is read"); CHECK(preview_ask(PREVIEW_BROWSER, t_dir, "/w.DAT") == t && preview_get(PREVIEW_BROWSER, t, W.col) && reads() == n + 1, "W7 the first again: at once, from memory");
    unsigned s = preview_ask(PREVIEW_BROWSER, t_dir, "/short.DAT"); preview_get(PREVIEW_BROWSER, s, W.col); later(250); CHECK(!wave_comes(s, 700) && reads() == n + 2, "W8 a damaged one: none, and it is tried once");
    preview_ask(PREVIEW_BROWSER, t_dir, "/w.DAT"); later(250); usleep(400000); put("short.DAT", g_an, g_anl); preview_ask(PREVIEW_BROWSER, t_dir, "/short.DAT"); preview_get(PREVIEW_BROWSER, s, W.col); later(250); CHECK(wave_comes(s, 3000), "W8 the cursor comes to it again, and now it can be read: shown");
    got = 0; for (int i = 0; i < 400; i++) { snprintf(p, sizeof p, rnd(3) ? "/w.DAT" : "/none%u.DAT", rnd(9)); s = preview_ask(PREVIEW_BROWSER, t_dir, p); later(120); for (int k = 0; k < 4; k++) { got += preview_get(PREVIEW_BROWSER, s, W.col); usleep(rnd(3) * 1000); } if (!rnd(5)) preview_drop(PREVIEW_BROWSER); }
    CHECK(got, "W9 in a hurry: still here"); preview_drop(PREVIEW_BROWSER);
    unsigned d1 = preview_ask(PREVIEW_DECK1, t_dir, "/w.DAT"), d2 = preview_ask(PREVIEW_DECK2, t_dir, "/short.DAT"); s = preview_ask(PREVIEW_BROWSER, t_dir, "/none7.DAT"); got = 0;
    for (int i = 0; i < 300 && got != 3; i++) { got |= preview_get(PREVIEW_DECK1, d1, W.col) | preview_get(PREVIEW_DECK2, d2, W.col) << 1; preview_get(PREVIEW_BROWSER, s, W.col); later(20); usleep(10000); }
    CHECK(got == 3 && !preview_get(PREVIEW_BROWSER, s, W.col), "W9 both decks and the cursor ask at once: each gets its own");
    n = reads(); later(300); usleep(300000); CHECK(reads() - n <= 1, "W9 and the one that has none is not tried over and over: %d", reads() - n);
    preview_drop(PREVIEW_BROWSER); CHECK(preview_get(PREVIEW_DECK1, d1, W.col) && preview_get(PREVIEW_DECK2, d2, W.col), "W9 the list lets go of its song: the decks keep theirs"); preview_drop(PREVIEW_DECK1); preview_drop(PREVIEW_DECK2);
}

int main(void)
{
    snprintf(t_dir, sizeof t_dir, "%s/cover.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (!mkdtemp(t_dir)) return 1;
    if (!getenv("COVER_ONLY_THREAD")) decoder();
    thread(); wave();
    static const char *const F[] = { "a.jpg", "sun.jpg", "tiles.jpg", "bad.jpg", "a.DAT", "w.DAT", "short.DAT" };
    for (int i = 0; i < 7; i++) { snprintf(t_file, sizeof t_file, "%s/%s", t_dir, F[i]); unlink(t_file); }
    rmdir(t_dir);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
