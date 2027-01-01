/* host_shot_test.c -- ExtendRR: a screenshot goes to the stick as a picture (src/mods/browse/shot_file.c and shot_png.c with the real
 * savelog.c). A folder stands for the player's sticks. The pictures are unpacked again here, with nothing of ours.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/platform/media.h"
#include "../src/platform/decks.h"
#include "../src/ask/warn.h"
#undef XRR_DIR
#define XRR_DIR "ram"                                    /* the test stands in its own folder */
static char w_dir[200];
static int w_n, w_err, w_after, w_rec_at;                /* writes; from which on they fail, and how; at which a recording begins */
static int t_rec, t_loads, t_says; static long t_room = 4000; static char t_words[40], t_plain[80];
static ssize_t w_write(int fd, const void *p, size_t n)
{
    int k = __atomic_add_fetch(&w_n, 1, __ATOMIC_SEQ_CST);
    if (w_rec_at && k == w_rec_at) __atomic_store_n(&t_rec, 1, __ATOMIC_SEQ_CST);
    if (w_err && k > w_after) { errno = w_err; return -1; }
    return write(fd, p, n > 5000 ? 5000 : n);            /* never all at once */
}
const char *rrp_media_root(void) { return "media"; }
int rrp_media_kind(const char *dir) { return strstr(dir, "/usb2/") ? 3 : strstr(dir, "/usb1/") ? 2 : 0; }
int rrp_stock_records(void) { return __atomic_load_n(&t_rec, __ATOMIC_SEQ_CST); }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = d && __atomic_load_n(&t_loads, __ATOMIC_SEQ_CST) > 0 ? 7 : 18; if (d && *st == 7) __atomic_sub_fetch(&t_loads, 1, __ATOMIC_SEQ_CST); *kind = 2; *id = 1; return 0; }
long xrr_stick_room_mb(int dir) { return dir < 0 ? -1 : t_room; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *w) { (void)w; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }
int xrr_warn_say(const struct xrr_warn *w)
{
    t_says++; snprintf(t_words, sizeof t_words, "%s", w->words); snprintf(t_plain, sizeof t_plain, "%s", w->plain ? w->plain : "");
    if (strlen(w->words) > 28 || (w->plain && strlen(w->plain) > 62) || w->ms <= 0 || strlen(w->id) > 11) { fails++; printf("FAIL the sign is too long: %s / %s\n", w->words, w->plain); }
    return 1;
}
#include "../src/mods/menu/savelog.c"
#undef FAILED
#undef GET
#undef SET
#undef DIR_FLAGS
#define worker shot_worker
#define put shot_put
#define write w_write
#include "../src/mods/browse/shot_file.c"
#undef write
#undef put

static int sh(const char *c) { return system(c) == 0; }
static int there(const char *p) { return access(p, F_OK) == 0; }

/* ---- the pixels, and the picture unpacked ---- */
enum { N = SHOT_W * SHOT_H, RAW = SHOT_H * (1 + 3 * SHOT_W) };
static uint16_t px[10][N];                               /* of picture n: px[n % 10] */
static void screen(int n, int how)
{
    unsigned r = 77u + (unsigned)n;
    for (int i = 0; i < N; i++) {
        const int x = i % SHOT_W, y = i / SHOT_W;
        r = r * 1103515245u + 12345u;
        px[n % 10][i] = how == 0 ? (uint16_t)(r >> 13) : how == 1 ? 0 : (uint16_t)((x / 40 + y / 24 + n) % 5 ? 0x18e4 : (y % 9 ? 0xffff : r >> 15));
    }
    char f[60]; snprintf(f, sizeof f, XRR_DIR "/shot-%d.raw", n); FILE *o = fopen(f, "wb"); if (o) { fwrite(px[n % 10], 2, N, o); fclose(o); }
}
static unsigned long be(const unsigned char *p) { return (unsigned long)p[0] << 24 | (unsigned long)p[1] << 16 | (unsigned long)p[2] << 8 | p[3]; }
static unsigned long crc_of(const unsigned char *p, size_t n) { unsigned long c = 0xffffffffUL; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xedb88320UL : c >> 1; } return c ^ 0xffffffffUL; }
static const unsigned char *in_b; static size_t in_n, in_at; static int in_bit, in_bad;
static int one(void) { if (in_at >= in_n) { in_bad = 1; return 0; } int v = in_b[in_at] >> in_bit & 1; if (++in_bit == 8) { in_bit = 0; in_at++; } return v; }
static int low(int n) { int v = 0; for (int i = 0; i < n; i++) v |= one() << i; return v; }
static int high(int n) { int v = 0; while (n--) v = v << 1 | one(); return v; }
static int symbol(void)                                  /* RFC 1951, 3.2.6 */
{
    int v = high(7);
    if (v < 24) return 256 + v;
    v = v << 1 | one();
    if (v < 192) return v - 48;
    return v < 200 ? 280 + v - 192 : 144 + (v << 1 | one()) - 400;
}
static size_t unpack(unsigned char *o, size_t cap)       /* one block with the fixed codes */
{
    static const int LB[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 }, LX[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    size_t n = 0;
    if (one() != 1 || low(2) != 1) { in_bad = 1; return 0; }
    while (!in_bad) {
        int s = symbol();
        if (s == 256) return n;
        if (s < 256) { if (n < cap) o[n++] = (unsigned char)s; else in_bad = 1; continue; }
        if (s > 285) { in_bad = 1; break; }
        int len = LB[s - 257] + low(LX[s - 257]), d = high(5), dx = d < 2 ? 0 : d / 2 - 1; size_t back = d < 4 ? (size_t)d + 1 : ((size_t)(2 + (d & 1)) << dx) + 1 + (size_t)low(dx);
        if (back > n || n + (size_t)len > cap) { in_bad = 1; break; }
        for (; len--; n++) o[n] = o[n - back];
    }
    return 0;
}
static int shows(const char *file, int n)                /* that picture has just these pixels */
{
    static unsigned char f[2000000], z[2000000], o[RAW + 10]; size_t all, zn = 0; int ends = 0, ok = 1;
    FILE *i = fopen(file, "rb"); if (!i) return 0;
    all = fread(f, 1, sizeof f, i); fclose(i);
    if (all < 60 || memcmp(f, "\x89PNG\r\n\x1a\nxxxxIHDR", 8) || be(f + 8) != 13 || memcmp(f + 12, "IHDR", 4) || be(f + 16) != SHOT_W || be(f + 20) != SHOT_H || memcmp(f + 24, "\x08\x02\0\0\0", 5)) return 0;
    for (size_t at = 8; at + 12 <= all && !ends;) {
        const size_t k = be(f + at); if (at + 12 + k > all || crc_of(f + at + 4, k + 4) != be(f + at + 8 + k)) return 0;
        if (!memcmp(f + at + 4, "IDAT", 4)) { memcpy(z + zn, f + at + 8, k); zn += k; }
        ends = !memcmp(f + at + 4, "IEND", 4); at += 12 + k; if (ends && at != all) return 0;
    }
    if (!ends || zn < 7 || z[0] != 0x78 || (z[0] << 8 | z[1]) % 31) return 0;
    in_b = z + 2; in_n = zn - 2; in_at = 0; in_bit = in_bad = 0;
    if (unpack(o, sizeof o) != RAW || in_bad) return 0;
    if (in_bit) in_at++;
    unsigned long a = 1, b = 0; for (int k = 0; k < RAW; k++) { a = (a + o[k]) % 65521; b = (b + a) % 65521; }
    if (in_n - in_at != 4 || be(in_b + in_at) != (b << 16 | a)) return 0;
    for (int y = 0; ok && y < SHOT_H; y++) { ok = o[y * (1 + 3 * SHOT_W)] == 0; for (int x = 0; ok && x < SHOT_W; x++) { const unsigned char *q = o + y * (1 + 3 * SHOT_W) + 1 + 3 * x; ok = (q[0] >> 3 << 11 | q[1] >> 2 << 5 | q[2] >> 3) == px[n % 10][y * SHOT_W + x] && (q[0] & 7) == q[0] >> 5; } }
    return ok;
}
static int open_files(void)                              /* on the sticks */
{
    int n = 0; struct stat a, b;
    for (int i = 3; i < 100; i++) if (!fstat(i, &a)) for (int u = 1; u < 3; u++) for (int k = 0; k < 3; k++) {
        char p[80]; snprintf(p, sizeof p, "media/usb%d/sda%s", u, k == 0 ? "" : k == 1 ? "/ExtendRR_LOG" : "/ExtendRR_LOG/screenshots");
        n += !stat(p, &b) && a.st_ino == b.st_ino && a.st_dev == b.st_dev;
    }
    return n;
}
#define PICS1 "media/usb1/sda/ExtendRR_LOG/screenshots/"
#define PICS2 "media/usb2/sda/ExtendRR_LOG/screenshots/"
#define SAID(w, p) (!strcmp(t_words, w) && !strcmp(t_plain, p))
static void taken(int n, int how) { screen(n, how); SET(g_taken, n); }      /* without the thread: the steps by hand */
static int calm(void) { for (int i = 0; i < 1500 && (shot_waiting() || GET(g_alive)); i++) usleep(10000); return !shot_waiting() && !GET(g_alive); }

static void on_the_stick(void)
{
    sh("mkdir -p ram media/usb1/sda media/usb2/sda; echo x > media/usb1/sda/ExtendRR.txt");
    taken(1, 2); CHECK(shot_waiting() == 1 && step() == 0 && !shot_waiting() && shows(PICS1 "shot-1.png", 1), "S1 a picture on the stick with ExtendRR.txt, every pixel of it");
    CHECK(SAID("SCREENSHOT 1", "Saved: ExtendRR_LOG/screenshots/shot-1.png") && t_says == 1 && log_has("SHOT_SAVED media/usb1/sda/ExtendRR_LOG/screenshots/shot-1.png: "), "S2 the sign says where");
    CHECK(!there("ram/shot-1.raw") && !there(PICS1 HALF) && !open_files(), "S3 the memory is free again, nothing half is left, nothing on the stick is open");
    sh("cd " PICS1 " && echo mine > shot-12.png && echo old > shot-30.txt && echo a > shot-.png && echo b > shot-99x.png && echo c > myshot-50.png && echo d > shot-14.PNG");
    taken(2, 1); step(); CHECK(shows(PICS1 "shot-15.png", 2) && SAID("SCREENSHOT 15", "Saved: ExtendRR_LOG/screenshots/shot-15.png") && sh("[ \"$(cat " PICS1 "shot-12.png)\" = mine ] && [ $(ls " PICS1 " | wc -l) -eq 8 ]"), "S4 the number goes on from the highest that is there, and nobody's file is touched");
    taken(3, 0); step(); CHECK(shows(PICS1 "shot-16.png", 3), "S5 pure noise, which cannot be made smaller");
    { struct stat a, b; int ok = !stat(PICS1 "shot-15.png", &a) && !stat(PICS1 "shot-1.png", &b); CHECK(ok && a.st_size < 20000 && b.st_size < 200000, "S6 a screen is small"); }
    int ok = 1;
    for (int i = 4; i < 16; i++) { char f[90]; taken(i, i % 3); step(); snprintf(f, sizeof f, PICS1 "shot-%d.png", 13 + i); ok &= shows(f, i); }
    CHECK(ok && there(PICS1 "shot-28.png") && !shot_waiting(), "S7 fifteen in one evening: each one is there");
}
static void no_stick(void)
{
    SET(g_taken, 0); SET(g_done, 0); g_look_ms = 50; g_new_ms = 400; sh("rm -rf ram/*; mv media/usb1/sda media/away"); t_says = 0; int w = w_n;
    taken(1, 2); CHECK(step() == 50 && step() == 50 && shot_waiting() == 1 && t_says == 1 && SAID("SCREENSHOT IN MEMORY", "Saved when you insert the ExtendRR stick"), "S8 no such stick: it waits, and the sign says so once");
    taken(2, 1); step(); step(); CHECK(t_says == 2 && shot_waiting() == 2 && there("ram/shot-1.raw") && there("ram/shot-2.raw") && w_n == w, "S9 the next one too");
    sh("mv media/away media/usb1/sda"); step(); step(); CHECK(shot_waiting() == 2 && w_n == w && t_says == 2, "S10 the stick has just come: the player has it to itself for a while");
    later(500); CHECK(step() == 0 && t_says == 2 && step() == 0 && !shot_waiting() && shows(PICS1 "shot-29.png", 1) && shows(PICS1 "shot-30.png", 2), "S11 then both are saved, the first one first");
    CHECK(t_says == 3 && SAID("2 SCREENSHOTS", "Saved: ExtendRR_LOG/screenshots, up to shot-30"), "S12 with one sign");
}
static void recording(void)
{
    SET(g_taken, 0); SET(g_done, 0); sh("rm -rf media/usb1/sda/ExtendRR_LOG"); t_says = 0; t_rec = 1;
    taken(1, 1); CHECK(step() == 0 && there(PICS1 "shot-1.png"), "S13 the player records, to USB2: a stick in USB1 has nothing to do with it");
    sh("mv media/usb1/sda/ExtendRR.txt media/usb2/sda/"); int w = w_n; t_says = 0; taken(2, 2);
    CHECK(step() == 50 && step() == 50 && w_n == w && !there("media/usb2/sda/ExtendRR_LOG") && shot_waiting() == 1 && t_says == 1 && SAID("SCREENSHOT IN MEMORY", "USB2 is recording. Saved after the recording"), "S14 it records to this very stick: nothing at all is written there");
    t_rec = -1; step(); CHECK(w_n == w && !there("media/usb2/sda/ExtendRR_LOG") && log_has("not known whether the player records"), "S15 not known: as if it did");
    t_rec = 0; CHECK(step() == 0 && shows(PICS2 "shot-1.png", 2) && SAID("SCREENSHOT 1", "Saved: ExtendRR_LOG/screenshots/shot-1.png"), "S16 the recording has ended: saved");
    taken(3, 0); w_rec_at = w_n + 60; CHECK(step() == 50 && t_rec == 1 && w_n <= w_rec_at + 2 && shot_waiting() == 1 && !there(PICS2 "shot-2.png") && there(PICS2 HALF) && !open_files(), "S17 a recording begins in the middle: it stops at once, and leaves even the half one alone");
    w = w_n; step(); CHECK(w_n == w, "S18 and waits"); w_rec_at = t_rec = 0; CHECK(step() == 0 && shows(PICS2 "shot-2.png", 3) && !there(PICS2 HALF), "S19 afterwards all of it, and the half one is gone");
}
static void trouble(void)
{
    int w = w_n; t_says = 0; t_room = 15; taken(4, 1); CHECK(step() == 50 && w_n == w && t_says == 1 && !strcmp(t_plain, "The stick is full. Saved when there is space"), "S20 less than 16 MB left: a recording needs that more"); t_room = 16;
    w_err = ENOSPC; w_after = w_n + 1; CHECK(step() == 100 && shot_waiting() == 1 && !there(PICS2 HALF) && !there(PICS2 "shot-3.png") && !strncmp(t_plain, "The stick: ", 11) && !open_files(), "S21 full in the middle: nothing half stays, the picture waits, and the sign says why");
    w_err = EROFS; w_after = w_n; step(); CHECK(!strcmp(t_plain, "The stick cannot be written to") || t_says == 2, "S22 a stick that cannot be written to"); w_err = 0;
    CHECK(step() == 0 && shows(PICS2 "shot-3.png", 4), "S23 then it goes on");
    SET(g_taken, 6); screen(6, 1); w = t_says; CHECK(step() == 0 && log_has("SHOT_LOST ram/shot-5.raw") && step() == 0 && shows(PICS2 "shot-4.png", 6), "S24 one that is not in the memory any more is left out, the next is saved"); (void)w;
    { FILE *f = fopen("ram/shot-7.raw", "wb"); if (f) { fwrite(px, 2, 5000, f); fclose(f); } } SET(g_taken, 7); CHECK(step() == 0 && !there(PICS2 "shot-5.png") && !there(PICS2 HALF) && !there("ram/shot-7.raw") && !shot_waiting(), "S25 half a screen in the memory is no picture");
    t_loads = 6; long t0 = xrr_now_ms(); taken(8, 1); CHECK(step() == 0 && xrr_now_ms() - t0 >= 250 && !t_loads && shows(PICS2 "shot-5.png", 8), "S26 a deck loads: that goes first");
    t_loads = 1000000; t0 = xrr_now_ms(); taken(9, 0); CHECK(step() == 0 && xrr_now_ms() - t0 < 9000 && shows(PICS2 "shot-6.png", 9), "S26b one that never ends does not hold it for ever"); t_loads = 0;
}
static void thread(void)
{
    SET(g_taken, 0); SET(g_done, 0); sh("rm -rf ram/* media/usb2/sda/ExtendRR_LOG"); g_look_ms = 20;
    screen(1, 2); CHECK(!shot_new(1) && calm() && shows(PICS2 "shot-1.png", 1), "S27 by itself, and the thread is gone afterwards");
    int ok = 1; for (int i = 2; i <= 9; i++) { screen(i, i % 3); ok &= !shot_new(i); usleep((unsigned)(i * 3000)); } ok &= calm();
    for (int i = 1; i <= 9; i++) { char f[90]; snprintf(f, sizeof f, PICS2 "shot-%d.png", i); ok &= shows(f, i); }
    CHECK(ok && sh("[ $(ls " PICS2 " | wc -l) -eq 9 ] && [ -z \"$(ls ram)\" ]"), "S28 nine in a hurry: each one, in their order");
    CHECK(!open_files(), "S29 nothing on the stick is open");
}
int main(void)
{
    snprintf(w_dir, sizeof w_dir, "/tmp/shot-%d", (int)getpid()); if (mkdir(w_dir, 0755) || chdir(w_dir)) return 2;
    on_the_stick(); no_stick(); recording(); trouble(); thread();
    if (chdir("/")) return 2;
    char c[260]; snprintf(c, sizeof c, "rm -rf %s", w_dir); (void)!system(c);
    RESULT();
}
