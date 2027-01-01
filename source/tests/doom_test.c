/* doom_test.c -- ExtendRR: DoomRR with the real program beside it: src/mods/arcade/doom.c and doom_port.c, and what tools/doom_build.sh makes.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * tests/doom_test.sh builds and runs it. doom_test <media folder> <game file as a whole path> <what it takes for /proc/meminfo> [folder for pictures]
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../src/mods/arcade/arc_gfx.h"
#include "../src/mods/arcade/doom.h"

static int fails; static char g_log[65536]; static const char *g_root;
#define CHECK(x, ...) do { int ok_ = !!(x); if (!ok_) fails++; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); puts(""); fflush(stdout); } while (0)
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000; }
void xrr_log(const char *f, ...) { size_t n = strlen(g_log); va_list a; va_start(a, f); if (n < sizeof g_log - 300) { vsnprintf(g_log + n, 298, f, a); strcat(g_log, "\n"); } va_end(a); }
const char *rrp_media_root(void) { return g_root; }

static uint32_t g_late; static int g_loads, g_unwatched;
int xrr_prof_audio(int in) { (void)in; return g_unwatched ? -1 : 0; }
uint32_t xrr_prof_late(void) { return g_late; }
static uint8_t g_state[4096]; static struct arc_canvas *g_c; static struct arc_music g_m; static long g_polled; static int g_poll = 1;
static int g_push; static struct doom_look at(void) { struct doom_look l; arc_doom_table->look(&l); return l; }
static int run(int ms, unsigned held, int jog, int knob)      /* as the arcade does it: steps by the clock, a picture every 50 ms, the poll thread's look every 250 */
{
    int over = 0;
    for (int t = 0; t < ms && !over; t += 50) {
        for (int i = 0; i < 5; i++) {
            struct arc_input in[2] = { { .held = (uint8_t)held, .down = (uint8_t)(!t && !i ? held : 0), .jog = i ? 0 : jog, .knob = (int8_t)(!t && !i ? knob : 0), .panel = g_push ? ARC_PUSH : 0 }, { 0 } }; g_push = 0;
            over |= arc_doom.step(g_state, in, &g_m);
        }
        arc_canvas_begin(g_c, 1); arc_doom.draw(g_state, g_c, &g_m); arc_canvas_end(g_c);
        if (g_poll && xrr_now_ms() - g_polled >= 250) { doom_port_poll(g_loads); g_polled = xrr_now_ms(); }
        usleep(50000);
    }
    return over;
}
static void picture(const char *dir, const char *name)
{
    char p[300]; if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) return;
    const uint16_t *q = arc_canvas_px(g_c); fprintf(f, "P6\n800 480\n255\n");
    for (int i = 0; i < 800 * 480; i++) { fputc((q[i] >> 11) * 255 / 31, f); fputc((q[i] >> 5 & 63) * 255 / 63, f); fputc((q[i] & 31) * 255 / 31, f); }
    fclose(f);
}
static uint16_t *copy(void) { uint16_t *c = malloc(800 * 480 * 2); memcpy(c, arc_canvas_px(g_c), 800 * 480 * 2); return c; }
static int differ(uint16_t *a) { const uint16_t *b = arc_canvas_px(g_c); int n = 0; for (int y = 0; y < 380; y++) for (int x = 80; x < 720; x++) n += a[y * 800 + x] != b[y * 800 + x]; free(a); return n; }      /* not the status bar */
static int child(void) { const char *p = strstr(g_log, "DOOM starts: process "), *q = p; while (q) { p = q; q = strstr(q + 1, "DOOM starts: process "); } return p ? atoi(p + 21) : 0; }
static int status(int pid, const char *key)
{
    char p[64], l[256]; int v = -1; snprintf(p, sizeof p, "/proc/%d/status", pid); FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) if (!strncmp(l, key, strlen(key))) v = atoi(l + strlen(key));
    if (f) fclose(f);
    return v;
}
static int stands(int pid) { char p[64], l[256]; int v = 0; snprintf(p, sizeof p, "/proc/%d/status", pid); FILE *f = fopen(p, "r"); while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "State:", 6)) v = strchr(l, 'T') != NULL; if (f) fclose(f); return v; }
static const char *g_mem; static void memory(int mb) { FILE *f = mb ? fopen(g_mem, "w") : NULL; if (f) { fprintf(f, "MemTotal: 500000 kB\nMemFree: %d kB\nBuffers: 0 kB\nCached: 0 kB\nShmem: 0 kB\n", mb * 1024); fclose(f); } else unlink(g_mem); }      /* 0: as if there were no such file */
static int lives(int pid) { return pid > 0 && !kill(pid, 0); }
static int files(int pid) { char p[64]; int n = 0; snprintf(p, sizeof p, "/proc/%d/fd", pid); DIR *d = opendir(p); if (!d) return -1; while (readdir(d)) n++; closedir(d); return n - 2; }
static void begin(int level) { memset(g_state, 0, sizeof g_state); arc_doom.start(g_state, 1, level, 1); }
static int until_on(void) { for (int i = 0; i < 600; i++) { run(50, 0, 0, 0); if (at().is >= DOOM_IS_ON) break; } return at().is; }

static void *starter(void *is) { begin(ARC_EASY); *(int *)is = until_on(); return NULL; }

int main(int argc, char **argv)
{
    const char *wad = argc > 2 ? argv[2] : "", *dir = argc > 4 ? argv[4] : NULL; char aside[400]; g_mem = argc > 3 ? argv[3] : "/none"; memory(0);
    g_root = argc > 1 ? argv[1] : "/none"; mkdir("/dev/shm/extendrr", 0700);
    g_c = calloc(1, arc_canvas_bytes()); arc_canvas_clear(g_c); snprintf(aside, sizeof aside, "%s.away", wad);

    rename(wad, aside); CHECK(!doom_port_there() && !arc_doom_table, "D1 no game file on a stick: there is no DoomRR"); rename(aside, wad);
    CHECK(doom_port_there() && arc_doom_table, "D2 there is one: it is found"); if (!arc_doom_table) return 1;
    char bad[400]; snprintf(bad, sizeof bad, "%.*s/doom.wad", (int)(strrchr(wad, '/') - wad), wad);
    if (access(bad, F_OK)) {              /* the first name of all, and it is broken */
        FILE *f = fopen(bad, "w"); for (int i = 0; f && i < 4000; i++) fputc('x', f);
        if (f) fclose(f);
        CHECK(doom_port_there() && strstr(g_log, "does not begin with IWAD"), "D2b a broken file before the good one: the good one is found all the same"); unlink(bad);
    }
    doom_port_poll(g_loads); CHECK(!strstr(g_log, "DOOM starts"), "D3 nothing is started before a game is");
    rename("/dev/shm/extendrr", "/dev/shm/extendrr.away"); begin(ARC_NORMAL); run(700, 0, 0, 0);
    CHECK(at().is == DOOM_IS_GONE && strstr(at().why, "share"), "D3b no room for the block they share: the page says so, \"%s\"", at().why ? at().why : "nothing"); rename("/dev/shm/extendrr.away", "/dev/shm/extendrr"); doom_port_stop(); run(300, 0, 0, 0);
    memory(70); arc_doom.missing(); usleep(20000); doom_port_poll(0); const char *no = arc_doom.missing(); int short_ = no && strstr(no, "memory");
    memory(400); usleep(1100000); arc_doom.missing(); doom_port_poll(0); CHECK(short_ && !arc_doom.missing(), "D3c the start page knows that there is too little memory, and when there is enough"); memory(0);

    begin(ARC_NORMAL); run(100, 0, 0, 0); picture(dir, "1-loading");
    int is = until_on(), pid = child(); CHECK(is == DOOM_IS_ON && lives(pid), "D4 a game: its program runs and sends a picture (%s)", is == DOOM_IS_GONE ? at().why : "on");
    if (is != DOOM_IS_ON) { puts(g_log); return 1; }
    run(3000, 0, 0, 0); picture(dir, "2-first");
    CHECK(status(pid, "Uid:") == 65534 && files(pid) <= 3, "D5 it has given up its rights and holds no file but the empty ones (user %d, %d files)", status(pid, "Uid:"), files(pid));
    int kb = status(pid, "VmRSS:"); printf("INFO its memory: %d MB\n", kb / 1024);
    uint16_t *a = copy(); run(1200, 0, 15, 0); picture(dir, "3-turned"); int n = differ(a); CHECK(n > 40000, "D6 the wheel turns the marine: %d of 243200 pixels are others", n);
    a = copy(); run(1500, ARC_PAD2, 0, 0); picture(dir, "4-walked"); n = differ(a); CHECK(n > 20000, "D7 PAD 2 walks: %d", n);
    a = copy(); int most = 0; for (int i = 0; i < 6; i++) { a = copy(); run(100, ARC_PLAY, 0, 0); if (i == 2) picture(dir, "5-fires"); n = differ(a); if (n > most) most = n; }
    CHECK(most > 500, "D8 PLAY fires: %d", most); run(800, 0, 0, 0);

    /* the map: PUSH opens it, the marine walks on in it, PUSH closes it */
    a = copy(); g_push = 1; run(600, 0, 0, 0); picture(dir, "8-map"); n = differ(a); a = copy(); run(900, ARC_PAD3, 40, 0); picture(dir, "8b-map-moved"); int moved = differ(a); a = copy(); g_push = 1; run(600, 0, 0, 0); picture(dir, "9-map-closed"); int back = differ(a);
    CHECK(n > 60000 && moved > 100 && back > 60000, "D8b PUSH opens the map, PAD 3 and the wheel move in it, PUSH closes it: %d, %d, %d", n, moved, back);

    /* covered or paused: no step is made */
    doom_port_poll(g_loads); usleep(300000); a = copy(); run(50, 0, 0, 0); free(copy()); free(a);
    struct doom_look l0 = at(); uint8_t *px = malloc(DOOM_W * DOOM_H); memcpy(px, l0.px, DOOM_W * DOOM_H);
    for (int i = 0; i < 8; i++) { usleep(150000); doom_port_poll(g_loads); }
    l0 = at(); memcpy(px, l0.px, DOOM_W * DOOM_H); for (int i = 0; i < 6; i++) { usleep(150000); doom_port_poll(g_loads); }
    CHECK(!memcmp(px, at().px, DOOM_W * DOOM_H) && lives(pid), "D9 paused: the picture stands and the program waits"); free(px);

    /* the music first */
    g_loads = 1; run(700, 0, 0, 0); unsigned one = at().waits; uint8_t *stand = malloc(DOOM_W * DOOM_H); memcpy(stand, at().px, DOOM_W * DOOM_H); run(1500, ARC_PAD2, 20, 0); picture(dir, "7-waits");
    CHECK(one && !memcmp(stand, at().px, DOOM_W * DOOM_H) && lives(pid), "D21 a deck loads: it stands still"); free(stand);
    CHECK(stands(pid), "D21b and it is stopped, not only asked");
    g_loads = 0; run(1700, 0, 0, 0); a = copy(); run(1200, 0, 15, 0); n = differ(a); CHECK(!at().waits && !stands(pid) && n > 40000 && strstr(g_log, "DOOM goes on after") && strstr(g_log, "DOOM first picture"), "D22 loaded: it goes on (%d)", n);
    g_late++; run(400, 0, 0, 0); one = at().waits; run(3600, 0, 0, 0); CHECK(one && !at().waits && lives(pid), "D23 the sound came late once: a rest, and on");

    /* it dies: the page says so, everybody else goes on */
    kill(pid, SIGSEGV); int over = run(600, 0, 0, 0); picture(dir, "6-died");
    CHECK(!over && at().is == DOOM_IS_GONE && !lives(pid) && at().why[0], "D10 it crashes: seen at once, \"%s\"", at().why);
    CHECK(run(4000, 0, 0, 0), "D11 and the game is over by itself after a moment");

    begin(ARC_HARD); is = until_on(); int tired = child(); for (int i = 0; i < 3; i++) { g_late++; run(400, 0, 0, 0); run(i < 2 ? 3400 : 300, 0, 0, 0); }      /* the last: one more look, that takes the ended one away */
    CHECK(is == DOOM_IS_ON && !lives(tired) && at().is == DOOM_IS_GONE && strstr(at().why, "music"), "D24 the sound came late three times: it is ended, \"%s\"", at().why);
    g_unwatched = 1; begin(ARC_HARD); is = until_on(); CHECK(is == DOOM_IS_GONE && child() == tired, "D25 the sound can not be watched: it is not started"); g_unwatched = 0;
    begin(ARC_HARD); is = until_on(); int second = child(); CHECK(is == DOOM_IS_ON && second != pid, "D12 again: a new one");
    begin(ARC_EASY); run(700, 0, 0, 0); CHECK(!lives(second), "D13 a new game while one runs: the old one is ended first");
    is = until_on(); second = child(); doom_port_stop(); doom_port_poll(g_loads); usleep(300000); doom_port_poll(g_loads);
    CHECK(is == DOOM_IS_ON && !lives(second), "D14 the arcade closes: the program is gone by the second look");

    begin(ARC_EASY); is = until_on(); second = child(); long t0 = xrr_now_ms(); g_poll = 0;      /* nobody moves the beat */
    while (xrr_now_ms() - t0 < 16000 && status(second, "VmRSS:") > 0) usleep(200000);
    CHECK(is == DOOM_IS_ON && status(second, "VmRSS:") <= 0, "D15 nobody looks after it any more: it ends itself after %ld ms", xrr_now_ms() - t0); g_poll = 1; run(600, 0, 0, 0);
    begin(ARC_EASY); is = until_on(); second = child(); memory(30); run(1600, 0, 0, 0);
    CHECK(is == DOOM_IS_ON && !lives(second) && at().is == DOOM_IS_GONE && strstr(at().why, "memory"), "D26 the memory gets short while it runs: it goes, \"%s\"", at().why); memory(0);
    pthread_t th; is = 0; t0 = 0; if (!pthread_create(&th, NULL, starter, &is)) { pthread_join(th, NULL); t0 = xrr_now_ms(); } second = child();
    while (xrr_now_ms() - t0 < 3000 && status(second, "VmRSS:") > 0) usleep(50000);
    CHECK(is == DOOM_IS_ON && status(second, "VmRSS:") <= 0, "D27 the thread that started it ends: it is gone at once (%ld ms), not after ten seconds", xrr_now_ms() - t0); run(600, 0, 0, 0);

    for (int i = 0; i < 12; i++) { begin(i % 3); run(50 * (i % 5), ARC_PLAY, 30, 1); if (i & 1) doom_port_stop(); }      /* started and left as fast as somebody can press */
    doom_port_stop(); for (int i = 0; i < 6; i++) { doom_port_poll(g_loads); usleep(200000); }
    CHECK(waitpid(-1, NULL, WNOHANG | __WALL) < 0 && errno == ECHILD, "D16 started and left twelve times in a row: no program is left behind");
    DIR *d = opendir("/dev/shm/extendrr"); int left = 0; for (struct dirent *e; d && (e = readdir(d));) left += !strncmp(e->d_name, "doom", 4);
    if (d) closedir(d);
    CHECK(!left, "D17 no file of it is left in memory");

    FILE *f = fopen(wad, "r+b"); if (f) { char was[4]; if (fread(was, 1, 4, f) != 4) return 1; rewind(f); fwrite("PWAD", 1, 4, f); fflush(f);
        begin(1); is = until_on(); CHECK(is == DOOM_IS_GONE && strstr(at().why, "whole"), "D18 a file that is only an addition to the game: \"%s\"", at().why); rewind(f); fwrite(was, 1, 4, f); fclose(f); }
    doom_port_stop(); run(600, 0, 0, 0);
    puts("---- log"); puts(g_log); printf("RESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails != 0;
}
