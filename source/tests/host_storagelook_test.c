/* host_storagelook_test.c -- ExtendRR: the look at the flash (src/loader/storage_look.c) and the library's side of it (src/core/xrr_storage.c),
 * both real, with a flash that is an array here. Nothing in the program can write to it: there is no such call in its file, which is looked at too.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#define HOST_U32                                 /* no pointers in it here */
#include "host.h"
#include "../src/platform/decks.h"
static char t_dir[64];
#define LOOK_TEST
#define LOOK_FOLDER ""
#define LOOK_PROC_MTD "proc_mtd"
static unsigned char *t_flash[8]; static const long T_SIZE[8] = { 0, 0, 0x100000, 0xa00000, 0xa00000, 0, 0xa00000, 0x800000 };
static long t_now = 5000, t_reads, t_noisy, t_slow, t_ecc_at = -1, t_badword = -1, t_opened, t_wrong, t_late; static uint32_t t_ecc[4]; static unsigned char t_bad[8][80];
static long t_plays_from = -1, t_plays_to; static int t_lib = 1;
static void library(long now);
static long now_ms(void) { return t_now; }
static void rest(int ms) { for (int i = 0; i < ms; i++) { t_now++; if (t_lib && t_now % 250 == 0) library(t_now); } }      /* and all the time that passes */
static int part_open(int nr) { if (nr < 0 || nr > 7 || !T_SIZE[nr]) { t_wrong++; return -1; } t_opened++; return 1000 + nr; }
static int part_bad(int fd, long at) { const int nr = fd - 1000; if (at < 0 || at >= T_SIZE[nr] || at % 131072) t_wrong++; return t_badword >= 0 && nr == t_badword ? -95 : t_bad[nr][at / 131072]; }
static int part_ecc(int fd, uint32_t e[4]) { (void)fd; memcpy(e, t_ecc, 16); return 0; }
static int part_read(int fd, long at, void *b)
{
    const int nr = fd - 1000; if (at < 0 || at + 2048 > T_SIZE[nr] || t_bad[nr][at / 131072]) { t_wrong++; return -1; }
    const int plays = t_plays_from >= 0 && t_now >= t_plays_from && t_now < t_plays_to; if (plays) { t_noisy++; if (t_now - t_plays_from > t_late) t_late = t_now - t_plays_from; }
    if (++t_reads == t_ecc_at) t_ecc[1]++;
    rest((int)t_slow); memcpy(b, t_flash[nr] + at, 2048); return 2048;
}
static int t_close(int fd) { return fd >= 1000 ? 0 : close(fd); }
#define close t_close
#define main look_main
#define page look_page
#include "../src/loader/storage_look.c"
#undef page
#undef main
#undef close
#undef QUIET
#define STORAGE_FOLDER ""
static int t_on = 1, t_dead, t_nodeck;
int xrr_cfg_on(const char *k, int def) { return strcmp(k, "storage_look") ? def : t_on; }
static unsigned t_keys; unsigned xrr_key_count(void) { return t_keys; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { memset(o, 0, sizeof *o); if (t_nodeck) return RRP_TR_WATCHER; if (d == 0) { *seen = 1; return RRP_TR_RANGE; } o->playing = t_plays_from >= 0 && t_now >= t_plays_from && t_now < t_plays_to; return 0; }
#define xrr_now_ms now_ms
#include "../src/core/xrr_storage.c"
#undef xrr_now_ms
static void library(long now) { (void)now; if (!t_dead) xrr_storage_tick(); }

static char t_res[8000];
static int run(void)
{
    memset(g_out, 0, sizeof g_out); g_n = 0; g_reads = g_longest = g_reading = g_waited = 0; g_fixed = 0; g_over = NULL; memset(g_bad, 0, sizeof g_bad); memset(t_ecc, 0, sizeof t_ecc); t_reads = t_noisy = t_opened = t_wrong = t_late = 0;
    g_first = 0; g_look = 0;
    const int rc = look_main(); int n = 0; FILE *f = fopen("storage.txt", "r"); if (f) { n = (int)fread(t_res, 1, sizeof t_res - 1, f); fclose(f); } t_res[n] = 0; unlink("storage.txt"); return rc;
}
#define HAS(s) (strstr(t_res, s) != NULL)
static void write_file(const char *p, const char *s) { FILE *f = fopen(p, "w"); fputs(s, f); fclose(f); }
static const char MTD[] = "dev:    size   erasesize  name\nmtd0: 00300000 00020000 \"boot\"\nmtd2: 00100000 00020000 \"env\"\nmtd3: 00a00000 00020000 \"kernel_a\"\nmtd4: 00a00000 00020000 \"kernel_b\"\nmtd6: 00a00000 00020000 \"settings\"\nmtd7: 00800000 00020000 \"pdj\"\n";
static void put32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static void env_is(const char *e, int n) { unsigned char *p = t_flash[2]; memset(p, 0, 131072); memcpy(p + 4, e, (size_t)n); const uint32_t c = crc32_of(0, p + 4, 131068); p[0] = (unsigned char)c; p[1] = (unsigned char)(c >> 8); p[2] = (unsigned char)(c >> 16); p[3] = (unsigned char)(c >> 24); }
static void archive_in(const unsigned char *a)      /* as nandwrite does it: bad blocks are left out, the last page is filled up */
{
    memset(t_flash[7], 0xff, 0x800000); int b = 0;
    for (long at = 0; at < (long)ARCHIVE; at += 131072, b++) { while (t_bad[7][b]) b++; const long n = (long)ARCHIVE - at < 131072 ? (long)ARCHIVE - at : 131072; memcpy(t_flash[7] + (long)b * 131072, a + at, (size_t)n); }
}

int main(int argc, char **argv)
{
    int real = 0;
    unsigned char *a = malloc(ARCHIVE); FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;      /* with Pioneer's own archive as the argument (never in the tree) its checksum is tested as well */
    if (f) { real = fread(a, 1, ARCHIVE, f) == ARCHIVE; fclose(f); } else for (unsigned i = 0; i < ARCHIVE; i++) a[i] = (unsigned char)(i * 2654435761u >> 24);
    snprintf(t_dir, sizeof t_dir, "/tmp/rr_look.%d", (int)getpid()); if (mkdir(t_dir, 0700) || chdir(t_dir)) return 1;
    for (int i = 0; i < 8; i++) if (T_SIZE[i]) { t_flash[i] = malloc((size_t)T_SIZE[i]); memset(t_flash[i], 0xff, (size_t)T_SIZE[i]); }
    unsigned char *k = t_flash[3]; memset(k, 0, 64); put32(k, 0x27051956u); put32(k + 8, KERNEL_TIME); { uint32_t c; put32(k + 4, 0); c = crc32_of(0, k, 64); put32(k + 4, c); }
    static const char ENVS[] = "bootdelay=0\0fec_mac=00:11:22:33:44:55\0serial_num=SECRET1234\0boot_type=normal\0kernel_bank=A\0"; env_is(ENVS, sizeof ENVS); archive_in(a);
    write_file("proc_mtd", MTD);

    run(); CHECK(!t_wrong && t_opened == 5 && HAS("LOOK pdj: 64 blocks, bad 0\n") && HAS("LOOK settings: 80 blocks, bad 0\n") && HAS("LOOK end after "), "L1 a whole player: five parts opened for reading, every read within its part");
    CHECK(HAS("LOOK start settings: checksum right, boot_type normal\n") && !HAS("SECRET") && !HAS("00:11") && !HAS("serial") && !HAS("fec") && !HAS("bank"), "L2 of the start settings one word, and nothing of this one player");
    CHECK(HAS(real ? "LOOK archive: Pioneer's of 1.08, every byte, in 22 blocks, the last is 21, nothing behind it" : "LOOK archive: NOT Pioneer's of 1.08, in 22 blocks, the last is 21, nothing behind it"), real ? "L3 Pioneer's archive is known by its checksum" : "L3 NOTE: without Pioneer's archive only the counting is tested, not the checksum");
    CHECK(HAS("LOOK behind it: 42 good blocks, 2 of them are read at the start; empty 42, the first is 22\n"), "L4 what is behind it");
    CHECK(HAS("LOOK kernel_a: another start image") && HAS("LOOK kernel_b: no start image\n"), "L5 the heads of the start images"); k[20] ^= 1; run(); CHECK(HAS("LOOK kernel_a: a start image whose head is damaged\n"), "L5b a damaged one is told"); k[20] ^= 1;
    const long whole = t_reads; CHECK(whole > 1400 && whole < 1600, "L6 about 1,500 pages, 3 MB");
    t_bad[7][3] = t_bad[7][63] = t_bad[4][0] = 1; archive_in(a); memcpy(t_flash[4] + 131072, k, 64); run();
    CHECK(!t_wrong && HAS("LOOK pdj: 64 blocks, bad 2: 3,63\n") && HAS("in 22 blocks, the last is 22, nothing") && HAS("40 good blocks, 2 of them") && HAS("LOOK kernel_b: another start image") && (!real || HAS("every byte")), "L7 bad blocks: never read, left out as the player leaves them out, and the archive is still known");
    memset(t_bad, 0, sizeof t_bad); archive_in(a); t_flash[7][2000000] ^= 4; run(); CHECK(HAS("LOOK archive: NOT Pioneer's of 1.08") && HAS("LOOK sums "), "L8 one bit changed: it says so, with a sum for each block"); t_flash[7][2000000] ^= 4;
    t_flash[7][ARCHIVE + 5] = 7; t_flash[7][23 * 131072] = 1; run(); CHECK(HAS("something behind it in its last page") && HAS("empty 41, the first is 22"), "L9 something behind the archive"); archive_in(a);
    env_is("boot_type=update\0", 18); run(); CHECK(HAS("boot_type update\n"), "L10 the mark of an update"); env_is("boot_type=SECRET1234\0", 22); run(); CHECK(HAS("boot_type another word\n") && !HAS("SECRET"), "L10b any other word is not told"); env_is("x=1\0", 5); run(); CHECK(HAS("boot_type not there\n"), "L10c none"); t_flash[2][9] ^= 1; run(); CHECK(HAS("checksum WRONG"), "L10d a wrong checksum"); env_is(ENVS, sizeof ENVS);

    static const char *const OTHER[] = { "mtd7: 00800000 00020000 \"pdj\"", "mtd2: 00100000 00020000 \"env\"" }; int refused = 0, n = 0;
    for (int o = 0; o < 2; o++) for (size_t i = 0; i < strlen(OTHER[o]); i++, n++) { char m[1024]; snprintf(m, sizeof m, "%s", MTD); strstr(m, OTHER[o])[i] ^= 1; write_file("proc_mtd", m); run(); refused += !t_opened && !t_reads && HAS("LOOK refused: the parts are not those of 1.08. Nothing was opened\n"); }
    { char w[120]; snprintf(w, sizeof w, "L11 one character changed in the list of parts, %d places: nothing is opened", n); CHECK(refused == n, w); }
    unlink("proc_mtd"); run(); CHECK(!t_opened && HAS("LOOK refused"), "L11b no list at all: the same"); write_file("proc_mtd", MTD);
    t_badword = 7; run(); CHECK(!t_reads && HAS("LOOK pdj: the kernel does not tell its bad blocks\n"), "L12 the bad blocks are not told: not one page is read"); t_badword = -1;

    int one = 1, stopped = 1; for (long e = 1; e <= whole; e += e < 80 ? 1 : 97) { t_ecc_at = e; run(); if (t_reads != e) one = 0; if (!HAS("LOOK stopped: a page that cannot be read\n")) stopped = 0; } t_ecc_at = -1; CHECK(one && stopped, "L13 a page the chip cannot repair, at any place: it was the last one");
    t_plays_from = t_now + 2000; t_plays_to = t_now + 60000; run(); CHECK(t_late <= 250 + 10 && t_noisy < 60 && HAS("LOOK behind it: 42") && !HAS("stopped"), "L14 a song starts in the middle: at the next look of the library (250 ms) the reading stops, and goes on when the song has stopped");
    t_plays_from = t_now; t_plays_to = t_now + 100000000; { const long t = t_now; run(); CHECK(t_reads <= 60 && HAS("LOOK stopped: a deck was playing\n") && t_now - t < 620000, "L15 a deck plays all the time: after ten minutes it gives up"); } t_plays_from = -1;
    t_lib = 0; { unlink("storage.quiet"); const long t = t_now; run(); CHECK(!t_reads && t_now - t < 620000, "L16 the library is not there or hangs: not one page"); } t_lib = 1;
    t_slow = 50; { const long t = t_now; run(); CHECK(HAS("LOOK stopped: it took too long\n") && t_now - t < 70000, "L17 a chip that takes 50 ms for a page: over after a minute"); } t_slow = 0;
    write_file("storage.quiet", "0000000500\n\n"); t_lib = 0; run(); CHECK(!t_reads, "L18 a file that is not whole is no word of the library's"); t_lib = 1;

    /* the library */
    g_look = 0; g_hands = 1; h_nlog = 0; memset(h_log, 0, sizeof h_log); write_file("storage.txt", "LOOK one\nLOOK two\n"); xrr_storage_tick();
    { int l = 0, hands = 0; for (int i = 0; i < 256; i++) { l += !strcmp(h_log[i], "STORAGE_LOOK one") || !strcmp(h_log[i], "STORAGE_LOOK two"); hands += strstr(h_log[i], "HANDS") != NULL; } CHECK(l == 2 && access("storage.txt", F_OK) && access("storage.quiet", F_OK) && !hands, "L19 its lines are in the log, once, and both files are gone"); }
    write_file("storage.txt", "LOOK three\n"); xrr_storage_tick(); CHECK(!access("storage.txt", F_OK) && access("storage.quiet", F_OK), "L20 and then the library has nothing more to do with it"); unlink("storage.txt");
    t_on = 0; g_look = 0; for (int i = 0; i < 10; i++) { t_now += 250; xrr_storage_tick(); } CHECK(access("storage.quiet", F_OK), "L21 the setting is off, as delivered: no file, no question"); t_on = 1;
    t_nodeck = 1; g_look = 0; xrr_storage_tick(); CHECK(!quiet(t_now), "L22 the decks cannot be read: as if one played"); t_nodeck = 0; xrr_storage_tick(); CHECK(quiet(t_now), "L22b and again when they can");
    h_nlog = 0; g_first = 0; g_hands = 0; g_look = 2; t_keys = 0; xrr_storage_tick(); t_now += 9900; xrr_storage_tick(); const int early = log_has("HANDS"); t_now += 200; xrr_storage_tick(); xrr_storage_tick(); CHECK(!early && log_has("HANDS nobody pressed a button in the first 10 s") == 1, "L23 ten seconds after the start, once: nobody pressed a button");
    h_nlog = 0; g_first = 0; g_hands = 0; t_keys = 3; xrr_storage_tick(); t_now += 11000; xrr_storage_tick(); CHECK(log_has("HANDS 3 buttons were pressed in the first 10 s") == 1, "L23b or how many");
    unlink("storage.txt"); unlink("proc_mtd"); unlink("storage.quiet"); if (chdir("/") || rmdir(t_dir)) printf("NOTE: %s is not empty\n", t_dir);
    RESULT();
}
