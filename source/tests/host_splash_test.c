/* host_splash_test.c -- ExtendRR: host test of the start animation's pictures (src/mods/splash: splash_draw.c, splash_take.c, splash_mark.c)
 * and of the small card (splash_card.c), on made-up screens.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What has to hold whatever the screen shows and however late a picture comes: the first one is the screen as it was, the last one the next
 * screen, both pixel by pixel; rows that are not drawn again are right as they are; nothing is brighter than the screens and the name; and
 * nothing is written outside (the sanitizers). When, and what ends it: harness_splash.c, and Studio's sim-splash.test.js.
 */
#define HOST_U32
#include "host.h"
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include "../src/mods/splash/splash_draw.h"
#include "../src/mods/splash/splash.h"

#define N (SPD_W * SPD_H)
static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static unsigned g_r = 1;
static unsigned rnd(unsigned n) { g_r = g_r * 1103515245u + 12345u; return (g_r >> 8) % n; }
static uint16_t from[N], to[N], scr[N], whole[N];
static const char *const WHAT[] = { "black", "white", "noise", "a player's screen", "one line", "red" };
static void screen(uint16_t *p, int k)
{
    for (int i = 0; i < N; i++) {
        const int x = i % SPD_W, y = i / SPD_W;
        p[i] = k == 0 ? 0 : k == 1 ? 0xffff : k == 2 ? (uint16_t)rnd(65536) : k == 4 ? (uint16_t)(y == 100 ? 0xffff : 0) : k == 5 ? 0xf800 :
               y > 40 && y < 300 ? (uint16_t)(abs(y - 170) < 20 + x * 37 % 90 ? 0x3d9f : 0) : (uint16_t)((x >> 5) % 5 == 0 && y % 40 < 14 ? 0xc618 : 0);
    }
}
static double light(const uint16_t *p) { double n = 0; for (int i = 0; i < N; i++) n += (p[i] >> 11) * 2 + (p[i] >> 5 & 63) * 2 + (p[i] & 31); return n / N / 219 * 100; }
/* What the next screen has changed by itself and nobody has drawn yet, a bit for every four pixels: display.c keeps it on the player */
static uint32_t under[SPD_H][SPD_MARKS];
static void moves(void)                          /* CDJ View goes on while the letters open onto it */
{
    const int x = (int)rnd(SPD_W - 60), y = (int)rnd(SPD_H - 40), w = 1 + (int)rnd(60), h = 1 + (int)rnd(40);
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) { to[j * SPD_W + i] = (uint16_t)rnd(65536); under[j][i >> 7] |= 1u << (i >> 2 & 31); }
}
static long copied;
static int dims;                                 /* LOAD comes over a view of ours */
/* one picture into p, in strips of h rows, each in a block of just that size, full of something. Only what is marked gets into p. The rows that were asked for */
static int picture(spd *s, uint16_t *p, int t, int beat, int lit, int h)
{
    int y, n; spd_frame(s, t, beat, lit, t >= spd_open_at(s->kind) || s->dims ? to : NULL, &y, &n);
    if (y < 0 || n < 0 || y + n > SPD_H) { CHECK(0, "rows %d + %d at %d", y, n, t); return 0; }
    for (int j = y; j < y + n; j += h) {
        const int k = y + n - j < h ? y + n - j : h; uint16_t *b = malloc((size_t)k * SPD_W * 2); uint32_t (*m)[SPD_MARKS] = malloc((size_t)k * sizeof *m);
        memset(b, 0xa5, (size_t)k * SPD_W * 2); memcpy(m, under[j], (size_t)k * sizeof *m); spd_rows(s, j, k, b, m); memset(under[j], 0, (size_t)k * sizeof *m);
        for (int r = 0; r < k; r++) for (int i = 0; i < SPD_W / 4; i++) if (m[r][i >> 5] >> (i & 31) & 1) { memcpy(p + (j + r) * SPD_W + i * 4, b + r * SPD_W + i * 4, 8); copied += 8; }
        free(b); free(m);
    }
    return n;
}
static spd *begin(int kind) { spd *s = malloc(SPD_SIZE(kind)); memset(s, 0xa5, SPD_SIZE(kind)); memcpy(s->from, from, sizeof from); s->to = NULL; spd_begin(s, kind); if (kind == SPD_LOAD && dims) spd_dims(s); return s; }

static const char *const KIND[SPD_KINDS] = { "the name", "short", "back", "explode", "load", "page turn" };
static void run(int kind, int a, int b, int step)
{
    dims = kind == SPD_LOAD && a & 1; screen(from, a); screen(to, b); if (dims) memcpy(to, from, sizeof to);      /* there the view that goes dark is the one that comes back */
    if (kind == SPD_LOAD && !dims) memset(from, 0, sizeof from);                 /* and here the plane is black, and the player's screen behind it */
    memcpy(scr, from, sizeof scr);
    spd *s = begin(kind); static uint16_t first_to[N]; int n = 0, bad = 0, first = 0, wrong_at = -1, looked = 0; double most = 0, last = light(from), jump = 0; const double top = fmax(fmax(light(from), light(to)), 24);
    for (int t = 0;; t += step + (int)rnd(3)) {
        const int end = spd_end_at(kind); if (t > end) t = end;
        const int beat = (int)rnd(256), lit = (int)rnd(256);
        if (t >= spd_open_at(kind) && !(a & 1)) {
            if (looked) for (int i = 0; i < 3; i++) moves();
            else { memcpy(first_to, to, sizeof to); looked = 1; }      /* EXPLODE picks its points from the next screen as it is now */
        }
        picture(s, scr, t, beat, lit, 1 + (int)rnd(40));
        if (!n++) first = !memcmp(scr, from, sizeof scr);
        if (n % 4 == 1 || t == end) {                            /* another one that begins now draws all of it: the same picture */
            spd *o = begin(kind); memcpy(whole, from, sizeof whole); if (looked && kind == SPD_EXPLODE) { spd_look(o, first_to, 0, SPD_H); spd_pick(o, first_to); }      /* the same points */
            picture(o, whole, t, beat, lit, 480); if (memcmp(whole, scr, sizeof scr)) { bad++; if (wrong_at < 0) wrong_at = t; } free(o);
        }
        const double l = light(scr); if (l > most) most = l; if (step < 50 && fabs(l - last) > jump) jump = fabs(l - last); last = l;
        if (t == end) break;
    }
    CHECK(first && !memcmp(scr, to, sizeof scr), "%s, %s to %s, a picture every %d ms: it begins and ends with the screens themselves (%d pictures)", KIND[kind], WHAT[a], WHAT[b], step, n);
    CHECK(!bad, "... each picture is whole, also where nothing was drawn (%d not, the first at %d)", bad, wrong_at);
    CHECK(most <= top * 1.35, "... nothing flashes: %.1f at most, the screens have %.1f and %.1f; from one to the next %.1f", most, light(from), light(to), jump);
    free(s);
}
/* Each screen lies right behind a page nobody may read, then right before one: a row too far is a fault here, as on the player, where
 * nothing is beside it. (On 25 December the first and the last row of a letter that opens read there: the film fell at its last part) */
static sigjmp_buf g_back;
static void fault(int sig) { (void)sig; siglongjmp(g_back, 1); }
static uint8_t *fenced(size_t n, int at_end, uint8_t **all, size_t *size)
{
    const size_t pg = (size_t)sysconf(_SC_PAGESIZE), in = (n + pg - 1) / pg * pg;
    *size = in + 2 * pg; *all = mmap(NULL, *size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (*all == MAP_FAILED) return NULL;
    mprotect(*all, pg, PROT_NONE); mprotect(*all + pg + in, pg, PROT_NONE);
    return *all + pg + (at_end ? in - n : 0);
}
static void fences(void)
{
    static uint16_t strip[SPD_W * SPD_STRIP]; uint32_t marks[SPD_STRIP][SPD_MARKS] = { { 0 } };
    struct sigaction sa = { 0 }, segv, bus; sa.sa_handler = fault; sigaction(SIGSEGV, &sa, &segv); sigaction(SIGBUS, &sa, &bus);
    screen(from, 3); screen(to, 2);
    for (int kind = 0; kind < SPD_KINDS; kind++) for (int end = 0; end < 2; end++) {
        uint8_t *a, *b; size_t na, nb; volatile int bad = 0, first = -1; volatile int t;
        uint16_t *next = (uint16_t *)(void *)fenced(sizeof to, end, &a, &na); spd *s = (spd *)(void *)fenced(SPD_SIZE(kind), 0, &b, &nb);
        memcpy(next, to, sizeof to); memset(s, 0xa5, SPD_SIZE(kind)); memcpy(s->from, from, sizeof from);      /* memory as malloc gives it: full of something */
        if (sigsetjmp(g_back, 1)) { bad++; first = -2; } else spd_begin(s, kind);
        for (t = 0; t <= spd_end_at(kind); t += 7) {
            if (sigsetjmp(g_back, 1)) { bad++; if (first < 0) first = t; continue; }
            int y, h; spd_frame(s, t, t % 256, t % 256, t >= spd_open_at(kind) ? next : NULL, &y, &h);
            for (int j = y; j < y + h; j += SPD_STRIP) spd_rows(s, j, y + h - j < SPD_STRIP ? y + h - j : SPD_STRIP, strip, marks);
        }
        CHECK(!bad, "%s: nothing is read %s the next screen, nor before the one that was (%d pictures did, the first at %d ms)", KIND[kind], end ? "behind" : "before", bad, first);
        munmap(a, na); munmap(b, nb);
    }
    sigaction(SIGSEGV, &segv, NULL); sigaction(SIGBUS, &bus, NULL);
}
static void name(void)
{
    for (int div = 1; div <= 4; div++) {
        const int w = MARK_W / div + 20, h = MARK_H / div + 20; uint16_t *p = malloc((size_t)(w * h) * 2); int ink = 0, out = 0, blue = 0;
        for (int i = 0; i < w * h; i++) p[i] = 0x1082;
        spd_name(p, w, h, 10, 10, div, 0x1082);
        for (int i = 0; i < w * h; i++) if (p[i] != 0x1082) { const int x = i % w, y = i / w; ink++; out += x < 10 || y < 10 || x >= w - 10 || y >= h - 10; blue += (p[i] >> 11) < 16 && (p[i] & 31) > 24; }
        CHECK(!out && ink > w * h / 8 && blue > ink / 6, "the name at 1/%d: %d pixels, %d of them blue, none outside its box", div, ink, blue);
        free(p);
    }
    uint16_t *p = malloc(40 * 40 * 2); memset(p, 0, 3200); spd_name(p, 40, 40, -100, -20, 1, 0); spd_name(p, 40, 40, 30, 30, 2, 0); spd_name(p, 40, 40, 900, 900, 1, 0); free(p);
    CHECK(1, "half outside a small surface: cut, and nothing is written beside it");
}
static void card(void)
{
    uint16_t *a = malloc(CARD_W * CARD_H * 2), *b = malloc(CARD_W * CARD_H * 2); int n = 0, red = 0;
    splash_card(a, 0, 3000, 30, 0); splash_card(b, 1500, 3000, 30, 0); CHECK(!memcmp(a, b, CARD_W * CARD_H * 2), "the small card stands still");
    splash_card(b, 0, 3000, 28, 2); for (int i = 0; i < CARD_W * CARD_H; i++) { n += a[i] != b[i]; red += (b[i] >> 11) > 24 && (b[i] >> 5 & 63) < 30; }
    CHECK(n > 40 && red > 40, "and says in red that a part refused"); free(a); free(b);
}
int main(void)
{
    CHECK(SPD_SIZE(SPD_NAME) < 1100000 && sizeof(spd) < 1300000, "one piece of memory: %zu bytes, with points %zu", SPD_SIZE(SPD_NAME), sizeof(spd));
    for (int kind = 0; kind < SPD_KINDS; kind++) for (int a = 0; a < 6; a++) run(kind, a, (a * 5 + 3) % 6, 33);
    for (int i = 0; i < 18; i++) run((int)rnd(SPD_KINDS), (int)rnd(6), (int)rnd(6), 60 + (int)rnd(700));      /* a player that is late */
    static const struct { int kind, kb; } COPY[] = { { SPD_NAME, 320 }, { SPD_EXPLODE, 220 }, { SPD_LOAD, 200 }, { SPD_PAGE, 150 } };
    for (int i = 0; i < 4; i++) {      /* how much goes to the plane: 768 KB is all of it */
        const int kind = COPY[i].kind; screen(from, 3); screen(to, 3); dims = 0; spd *o = begin(kind); int n = 0; copied = 0; memcpy(scr, from, sizeof scr);
        for (int t = 0; t <= spd_end_at(kind); t += 33, n++) picture(o, scr, t, t % 428 / 2, t / SPD_LIGHT * SPD_LIGHT % 428 / 2, SPD_STRIP);
        CHECK(copied / n < COPY[i].kb * 1000, "%s: %ld KB a picture go to the plane", KIND[kind], copied / n / 1000); free(o);
    }
    fences(); name(); card();
    screen(from, 3); screen(to, 2); spd *s = begin(SPD_NAME); struct timespec t0, t1; double sum = 0, most = 0; int n = 0; static uint16_t strip[SPD_W * SPD_STRIP]; uint32_t marks[SPD_STRIP][SPD_MARKS] = { { 0 } };
    for (int t = 0; t <= SPD_END; t += 33, n++) {
        int y, h; clock_gettime(CLOCK_MONOTONIC, &t0); spd_frame(s, t, 100, 100, to, &y, &h); for (int j = y; j < y + h; j += SPD_STRIP) spd_rows(s, j, y + h - j < SPD_STRIP ? y + h - j : SPD_STRIP, strip, marks); clock_gettime(CLOCK_MONOTONIC, &t1);
        const double ms = (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6; sum += ms; if (ms > most) most = ms;
    }
    printf("%d pictures, %.2f ms each, %.2f at most (this computer, with its checks: not the player)\n", n, sum / n, most); free(s);
    printf("\nRESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
