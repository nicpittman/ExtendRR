/* host_gfxtest_test.c -- ExtendRR: host test of src/mods/gfxtest: which windows the player copies, how much of it changed, and the part that
 * asks the graphics chip, against a stand-in that works, refuses, draws wrong, is slow, or never answers (fake_g2d.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "fake_g2d.c"
#undef ADD
#define GW_HOST 1
#include "../src/mods/gfxtest/gfx_dots.c"
#include "../src/mods/gfxtest/gfx_windows.c"
#include "../src/mods/gfxtest/gfx_chip.c"

static int fails;
#define CHECK(c, t) do { int ok_ = !!(c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", t); fflush(stdout); fails += !ok_; } while (0)

/* ---- the player, as far as it is needed ---- */
static uint32_t W[0x3000 / 4];                   /* 0x16e3000 .. 0x16e5fff */
uint32_t gw_word(uint32_t a) { return W[(a - 0x16e3000u) / 4]; }
static void w32(uint32_t a, int32_t v) { W[(a - 0x16e3000u) / 4] = (uint32_t)v; }
static void box4(uint32_t a, int x0, int y0, int x1, int y1) { w32(a, x0); w32(a + 4, y0); w32(a + 8, x1); w32(a + 12, y1); }
int rrp_peek(uint32_t a, void *v, size_t n) { (void)a; (void)v; (void)n; return -1; }
static pthread_mutex_t log_mx = PTHREAD_MUTEX_INITIALIZER; static char logged[16384];
void xrr_log(const char *f, ...) { char t[600]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); pthread_mutex_lock(&log_mx); if (strlen(logged) + strlen(t) + 2 < sizeof logged) { strcat(logged, t); strcat(logged, "\n"); } pthread_mutex_unlock(&log_mx); if (getenv("GFX_LOG")) puts(t); }
static int said(const char *t) { pthread_mutex_lock(&log_mx); const int is = strstr(logged, t) != NULL; pthread_mutex_unlock(&log_mx); return is; }
static void forget(void) { pthread_mutex_lock(&log_mx); logged[0] = 0; pthread_mutex_unlock(&log_mx); }
long xrr_now_ms(void) { return (long)(gfx_us() / 1000u) + 1000; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
static _Atomic uint32_t prof_gap, prof_late;
int xrr_prof_start(void) { return 0; }
uint32_t xrr_prof_gap(void) { uint32_t g = prof_gap; prof_gap = 0; return g; }
uint32_t xrr_prof_drops(void) { return 0; }
void xrr_prof_fine(struct xrr_prof_fine *o) { memset(o, 0, sizeof *o); o->longest_us = 900; o->blocks = 100; o->us = 60000; o->step[XRR_PROF_STEPS - 1] = prof_late; }
static int no_library;
int rrp_chip_lib(struct rrp_chip_lib *o, char *why, size_t n)
{
    if (no_library) { snprintf(why, n, "the library of the graphics chip is not loaded"); return -1; }
    *o = (struct rrp_chip_lib){ .open = fake_open, .close = fake_close, .make_current = fake_make_current, .blit = (void *)fake_blit, .finish = fake_finish, .alloc = (void *)fake_alloc, .free = (void *)fake_free, .clear = (void *)fake_clear, .cache_op = (void *)fake_cache_op };
    return 0;
}
void gfx_read(void) { xrr_log("GFXTEST_CHIP read"); }
void gfx_interrupts(const char *w) { (void)w; }
static struct gw_pic list; static int have_list;
int gs_windows(struct gw_pic *o, int whole) { if (!have_list || whole) return 0; *o = list; return 1; }

/* ---- the player's list of windows ---- */
#define LAY 0x16e3d28u
static void window(int i, int shown, int next, int x, int y, int w, int h, int x0, int y0, int x1, int y1, int keyed)
{
    const uint32_t p = 0x16e4000u + (uint32_t)i * 0x100;
    w32(p + 4, (shown ? 8 : 0) | keyed); w32(p + 0x10, 255); w32(p + 0x50, (int32_t)(p + 0xc0)); w32(p + 0x54, x); w32(p + 0x58, y);
    box4(p + 0x40, x0, y0, x1, y1); box4(p + 0xc0, 0, 0, w, h); w32(p + 0x84, next ? (int32_t)(p + 0x100) : 0);
}
static void drawn(int x0, int y0, int x1, int y1) { box4(LAY + 0x34, x0, y0, x1, y1); }        /* the layer's box: the player keeps it as it draws, round every window's own */
static void screen(void)                         /* a background, a waveform that is drawn anew, the clock over the background, one that is not shown */
{
    memset(W, 0, sizeof W); w32(LAY, 0x40000000); w32(LAY + 0x44, 0x16e5000); box4(0x16e5000, 0, 0, 800, 480); w32(LAY + 0x70, 0x16e4000);
    window(0, 1, 1, 0, 0, 800, 480, 0, 0, 0, 0, 0); window(1, 1, 1, 0, 100, 800, 100, 0, 0, 800, 100, 0);
    window(2, 0, 1, 300, 300, 100, 100, 0, 0, 100, 100, 0); window(3, 1, 0, 700, 8, 80, 32, 0, 0, 80, 32, 1); drawn(0, 8, 800, 200);
}
static void windows(void)
{
    struct gw_pic p;
    memset(W, 0, sizeof W); gw_walk(0, &p); CHECK(!p.n && !p.all, "W1 a layer that is not in use: nothing");
    screen(); gw_walk(0, &p);
    CHECK(p.all == 3 && p.owns == 2 && p.n == 3, "W2 three windows are shown, two were drawn into, all three are copied"); if (p.n != 3) printf("     all %d owns %d n %d\n", p.all, p.owns, p.n);
    CHECK(p.copy[0].w == 800 && p.copy[0].y == 8 && p.copy[0].h == 192 && p.dots == 800 * 192 + 800 * 100 + 80 * 32 && p.keyed == 80 * 32, "W3 one box round both, every window over it");
    const int known = gw_inside(p.copy, p.n, p.own, p.owns);
    CHECK(known == 800 * 100 * 2 + 80 * 32 * 2, "W4 only the boxes the player keeps: the waveform and what is under it, the clock and what is under it"); if (known != 165120) printf("     %d\n", known);
    static uint16_t a[GX_DOTS], b[GX_DOTS]; static uint8_t map[GD_BW * GD_BH];
    gd_dots(a, GX_DOTS, 5); memcpy(b, a, sizeof b); for (int y = 112; y < 160; y++) for (int x = 0; x < 800; x++) b[y * 800 + x] ^= 1;
    for (int y = 16; y < 20; y++) for (int x = 704; x < 708; x++) b[y * 800 + x] ^= 1;
    const int changed = gd_blocks(a, b, map), blocks = gd_in_blocks(p.copy, p.n, map);
    CHECK(changed == 48 * 800 + 16 && blocks == 48 * 800 * 2 + 16 * 16 * 2, "W5 only what changed: the blocks with a dot of another colour, through every window over them"); if (blocks != 77312) printf("     %d %d\n", changed, blocks);
    window(1, 1, 1, 0, 100, 800, 100, 0, 0, 0, 0, 0); window(3, 1, 0, 700, 8, 80, 32, 0, 0, 0, 0, 1); drawn(0, 0, 0, 0); gw_walk(0, &p); CHECK(!p.n && p.all == 3, "W6 nothing was drawn: no copy, the windows are known all the same");
    window(1, 1, 1, -50, 460, 800, 100, 0, 0, 800, 100, 0); drawn(0, 460, 750, 480); gw_walk(0, &p); CHECK(p.n == 2 && p.copy[1].x == 0 && p.copy[1].w == 750 && p.copy[1].h == 20, "W7 one that stands out of the screen: only what is on it");
    w32(0x16e4084, 0x16e4000); window(0, 1, 0, 0, 0, 800, 480, 0, 0, 800, 480, 0); drawn(0, 0, 800, 480); w32(0x16e4084, 0x16e4000); gw_walk(0, &p); CHECK(p.n <= GW_MOST && p.n > 0, "W8 a list that bites its tail: it ends");
    screen(); drawn(0, 0, 800, 480); gw_walk(0, &p); CHECK(gw_inside(p.copy, p.n, p.own, p.owns) == p.dots, "W9 the layer's box is larger than what the windows own up to: then all of it counts as drawn");
}
static void pictures(void)
{
    static uint16_t a[GX_DOTS], b[GX_DOTS], small[400 * 240];
    CHECK(gd_differ(0xffff, 0) == 32 - 1 + 1 || gd_differ(0xffff, 0) == 31 || gd_differ(0xffff, 0) == 32, "D1 black and white are as far apart as can be"); CHECK(gd_differ(0x1234, 0x1234) == 0 && gd_differ(0x0020, 0) == 1, "D1 a step of green counts");
    gd_flat(small, 400, 400, 240, 40, 3); gd_larger(a, small, 400, 240); gd_flat(b, 800, 800, 480, 80, 3); CHECK(!memcmp(a, b, sizeof a), "D2 twice as large, plain");
    b[100 * 800 + 82] ^= 0xffff; CHECK(!gd_compare(a, 800, b, 800, 800, 480, 80, 12) && gd_compare(a, 800, b, 800, 800, 480, 0, 0) > 20, "D3 near an edge of the squares it does not count, elsewhere it does");
    b[100 * 800 + 120] ^= 0x0800; CHECK(gd_compare(a, 800, b, 800, 800, 480, 80, 12) == 1, "D4 inside one it does");
}

/* ---- the chip ---- */
static int may = 1;
static int run(int part, int ms, int stop_at)    /* as the poll thread does it, every 20 ms. -> its state at the end; GX_RUNS = it did not end */
{
    struct gx_show s; const long from = xrr_now_ms();
    if (gc_start(part, 30)) return -9;
    for (;;) {
        gc_watch(xrr_now_ms()); gc_go(may); const int st = gc_state(part, &s);
        if (st != GX_RUNS || xrr_now_ms() - from > ms) return st;
        if (stop_at && s.at >= stop_at) gc_stop();
        usleep(20000);
    }
}
static void as_new(int how) { memset((void *)&fake_g2d, 0, sizeof fake_g2d); fake_g2d.how = how; forget(); }
static int all_back(void) { return fake_g2d.opens == fake_g2d.closes && fake_g2d.allocs == fake_g2d.frees && !fake_g2d.held && !fake_g2d.foreign && !fake_g2d.outside; }
static void chip(void)
{
    struct gx_chip c; struct gx_songs so; struct gx_show s;
    screen(); gw_walk(0, &list); have_list = 1;
    CHECK(gc_start(GX_SONGS, 30) == -2, "C1 with two songs only after a clean run");
    as_new(FG_WORKS); int st = run(GX_CHIP, 60000, 0); gc_chip(&c);
    int good = 0; for (int i = 0; i < GX_STEPS; i++) good += c.step[i].is == 1 && c.step[i].chip_us > 0 && c.step[i].cpu_us > 0;
    CHECK(st == GX_DONE && good == GX_STEPS && c.clean && c.windows == 3 && c.windows_keyed == 1 && c.write_us > 0 && c.read_us > 0, "C2 it works: every step is measured, every picture is right"); if (good != GX_STEPS) puts(logged);
    CHECK(all_back() && fake_g2d.opens == 1 && fake_g2d.allocs == 3 && fake_g2d.most < 4 << 20, "C3 one handle, three pictures, under 4 MB, all given back");
    as_new(FG_WORKS); st = run(GX_SONGS, 60000, 0); gc_songs(&so);
    CHECK(st == GX_DONE && so.load[GX_ALONE].is && !so.load[GX_ALONE].pictures && so.load[GX_AT20].pictures > 3 && so.load[GX_AT30].pictures > 5 && so.load[GX_COVERS].pictures > 5 && so.load[GX_COVERS].longest_us == 900, "C4 with songs: without the chip, 20, 30, and covers beside them"); if (st != GX_DONE) puts(logged);
    CHECK(all_back() && fake_g2d.opens == 2 && said("GFXTEST_COVERS made=") && fake_g2d.most < 4 << 20 && !xrr_span_users, "C5 the covers have a handle and a thread of their own; all given back");
    as_new(FG_WORKS); prof_gap = 0; gc_start(GX_SONGS, 30); for (int i = 0; i < 400 && gc_state(GX_SONGS, &s) == GX_RUNS; i++) { gc_go(1); gc_watch(xrr_now_ms()); if (s.at >= 2) prof_gap = 4000000; usleep(10000); }
    CHECK(gc_state(GX_SONGS, NULL) == GX_LATE && all_back() && strstr(gc_why(), "sound"), "C6 the sound comes near a gap: it stops by itself");
    may = 0; as_new(FG_WORKS); gc_start(GX_CHIP, 30); for (int i = 0; i < 20; i++) { gc_go(0); gc_watch(xrr_now_ms()); usleep(20000); } gc_state(GX_CHIP, &s);
    CHECK(!fake_g2d.calls && s.waits == 1, "C7 a deck plays: it waits, and the chip is not asked"); gc_stop(); for (int i = 0; i < 100 && gc_state(GX_CHIP, NULL) == GX_RUNS; i++) usleep(10000);
    CHECK(gc_state(GX_CHIP, NULL) == GX_STOPPED && !fake_g2d.calls && !gc_clean(), "C8 and it can be stopped there"); may = 1;
    as_new(FG_SLOW); st = run(GX_CHIP, 60000, 0); gc_chip(&c);
    CHECK(st == GX_DONE && !gc_dead() && c.step[GX_COPY100].is == 1 && c.step[GX_COPY100].n < 10 && c.step[GX_COPY1].chip_us > 100000 && c.step[GX_COPY1].free_pc > 60 && c.sleeps == 1, "C9 a slow one: fewer at once, never taken for dead, and the core is free meanwhile"); if (st != GX_DONE) puts(logged);
    as_new(FG_SLOW); st = run(GX_CHIP, 60000, 3); CHECK(st == GX_STOPPED && all_back() && !gc_clean(), "C10 stopped in the middle: all given back, and it does not count as clean");
}
static void refusals(void)
{
    static const struct { int how, after; const char *why, *say; } R[] = { { FG_NOT_OPEN, 0, "cannot be opened", "R1 it cannot be opened" }, { FG_NO_MEMORY, 0, "no memory", "R2 no memory at all" }, { FG_NO_MEMORY, 1, "no memory", "R3 memory for one picture only" },
        { FG_REFUSES, 0, "refused", "R4 it refuses every picture" }, { FG_WRONG, 0, "picture was wrong", "R5 one dot is wrong" }, { FG_SPILLS, 0, "outside", "R6 it writes behind its picture" } };
    for (unsigned i = 0; i < sizeof R / sizeof *R; i++) {
        as_new(R[i].how); fake_g2d.after = R[i].after;
        const int st = run(GX_CHIP, 60000, 0); char t[120]; snprintf(t, sizeof t, "%s: said so (%s), all given back, no songs after it", R[i].say, gc_why());
        CHECK(st == GX_NOT_CLEAN && strstr(gc_why(), R[i].why) && all_back() && gc_start(GX_SONGS, 30) == -2, t);
    }
    as_new(FG_NO_MEMORY); fake_g2d.after = 2; int st = run(GX_CHIP, 60000, 0); CHECK(st == GX_DONE && said("none with a cache") && all_back(), "R7 no memory with a cache: only that half is left out");
    no_library = 1; as_new(FG_WORKS); st = run(GX_CHIP, 5000, 0); CHECK(st == GX_CANNOT && !fake_g2d.calls && strstr(gc_why(), "not loaded"), "R8 another library, or none: not one call"); no_library = 0;
}
static void hangs(int covers)
{
    int st; long from;
    if (covers) { as_new(FG_WORKS); st = run(GX_CHIP, 60000, 0); CHECK(st == GX_DONE, "H0 clean first"); as_new(FG_HANGS_COVERS); }
    else { as_new(FG_HANGS); fake_g2d.after = 25; }
    from = xrr_now_ms(); st = run(covers ? GX_SONGS : GX_CHIP, 60000, 0);
    CHECK(st == GX_DEAD && gc_dead() && fake_g2d.hung == 1 && said("GFXTEST_DEAD no answer for 2000 ms call=\"g2d_finish\""), covers ? "H1 the covers' question is never answered: seen after 2 s, and what it was is in the log" : "H1 a question is never answered: seen after 2 s, and what it was is in the log"); (void)from;
    usleep(400000); const int calls = fake_g2d.calls, later = fake_g2d.later;
    CHECK(gc_start(GX_CHIP, 30) == -2 && gc_start(GX_SONGS, 30) == -2, "H2 it cannot be started again");
    usleep(400000); CHECK(fake_g2d.calls == calls, "H3 nobody asks the chip any more");
    CHECK(covers || !later, "H4 not once after the one that was not answered");
    CHECK(fake_g2d.held > 0 && !xrr_span_users, "H5 what the chip may still write to is not given back; the sound is not timed any more");
    fake_g2d.let_go = 1; usleep(500000);
    CHECK(fake_g2d.calls == calls && gc_state(covers ? GX_SONGS : GX_CHIP, NULL) == GX_DEAD && gc_start(GX_CHIP, 30) == -2, "H6 the answer comes after all, too late: the thread stays where it is, and it counts as dead");
}
int main(int argc, char **argv)
{
    const char *only = argc > 1 ? argv[1] : "";
    if (!*only) { char c[600]; windows(); pictures(); chip(); refusals(); fflush(stdout); snprintf(c, sizeof c, "'%s' hang; a=$?; '%s' covers; b=$?; exit $((a + b))", argv[0], argv[0]); if (system(c)) fails++; }       /* once dead, dead until power off: a process each */
    else hangs(!strcmp(only, "covers"));
    if (!*only) printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails != 0;
}
