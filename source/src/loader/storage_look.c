/* storage_look.c -- ExtendRR: is the player's flash as Pioneer left it, block by block? A look, nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For one question: could ExtendRR ever be installed? A stick with this program in it, and storage_look = on, starts it once per power-on, beside the
 * player and behind everything else (autoexec.in.sh, nice 19). In no public package. It ends by itself; its lines are taken into the log by the library.
 *
 * It cannot write to the flash. It opens only /dev/mtdNro, the kernel's read-only twin of a part (the kernel itself refuses to open that one for
 * writing: mtd_open), for reading, after /proc/mtd says that the parts are those of a 1.08 player, name, place and size. The only files it
 * makes are its two in our own folder in RAM.
 *
 * How it stays out of the way (READ in the kernel of 1.08): the chip answers one at a time, and a read holds it as long as it lasts. So it reads one
 * page of 2 KB, then rests PAUSE_MS. The player's own file system waits for the same chip in the same queue: at most one page longer. No page is read
 * unless the library has said within the last FRESH_MS that no deck plays (it writes the time into a file, 4 times a second). Should the chip report
 * a page it cannot repair, that is the last one: the kernel writes such a thing to its console, and that takes time. After MOST_MS it is over, whatever is left.
 * Bad blocks are not looked for on the chip: the kernel has their list in memory.
 *
 * What it tells: which blocks are bad, if the archive with the player's programs is Pioneer's to the last byte, what lies behind it, which start image is
 * 1.08's, and one word of the start settings (normal or update). Those also hold the player's serial and network number: nothing else of them leaves this
 * program, and its copy is wiped. */
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "sha1.h"

#ifndef LOOK_FOLDER
#define LOOK_FOLDER "/dev/shm/extendrr/"
#endif
#define QUIET LOOK_FOLDER "storage.quiet"         /* the library's: the time (ms since power-on) when no deck was playing */
#define OUT   LOOK_FOLDER "storage.txt"           /* ours, whole or not there */
enum { PAGE = 2048, BLOCK = 131072, PAUSE_MS = 4, FRESH_MS = 700, WAIT_MS = 50, MOST_MS = 600000, READ_MS = 60000 };
#define ARCHIVE 2855082u                          /* pdj.tar.gz of 1.08, bytes, and its SHA-1 */
#define ARCHIVE_SHA1 "a27e48e372cf7d98c268fb6d9c5eaff1ccc31678"
#define KERNEL_TIME 0x67ce5fccu                   /* of the start image of 1.08: when it was made, and the checksum of its own head */
#define KERNEL_HEAD 0xef898ee5u

/* ---- the player's side; the test (tests/host_storagelook_test.c) has its own ---- */
#ifndef LOOK_TEST
#include "bare/svc.h"
enum { NR_ioctl = 54, NR_fstat64 = 197, NR_getuid32 = 199 };
static long now_ms(void) { int32_t t[2] = { 0, 0 }; svc4(NR_clock_gettime, 1, (long)t, 0, 0); return t[0] * 1000L + t[1] / 1000000; }
static void rest(int ms) { int32_t t[2] = { ms / 1000, ms % 1000 * 1000000 }; svc4(NR_nanosleep, (long)t, 0, 0, 0); }
static int part_open(int nr)                      /* the read-only twin, and nothing that only has its name: character device 90, 2 * nr + 1 */
{
    char p[20] = "/dev/mtd"; int n = 8; uint32_t st[26] = { 0 };
    if (nr > 9) p[n++] = (char)('0' + nr / 10);
    p[n++] = (char)('0' + nr % 10); p[n++] = 'r'; p[n++] = 'o'; p[n] = 0;
    const int fd = (int)svc4(NR_open, (long)p, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0, 0);
    if (fd < 0) return -1;
    if (svc4(NR_fstat64, fd, (long)st, 0, 0) || (st[4] & 0170000) != 0020000 || st[8] != (90u << 8 | (unsigned)(nr * 2 + 1))) { svc4(NR_close, fd, 0, 0, 0); return -1; }
    return fd;
}
static int part_bad(int fd, long at) { long long a = at; return (int)svc4(NR_ioctl, fd, 0x40084d0b, (long)&a, 0); }      /* MEMGETBADBLOCK: 0 good, 1 bad, below 0 = it cannot say */
static int part_ecc(int fd, uint32_t e[4]) { return (int)svc4(NR_ioctl, fd, 0x80104d12, (long)e, 0); }                      /* ECCGETSTATS: repaired, not repaired, bad blocks, blocks of the list */
static int part_read(int fd, long at, void *b) { return svc4(NR_lseek, fd, at, 0, 0) == at ? (int)svc4(NR_read, fd, (long)b, PAGE, 0) : -1; }
#endif

/* ---- what it says ---- */
static char g_out[6000]; static unsigned g_n;
static void say(const char *s) { while (*s && g_n < sizeof g_out - 1) g_out[g_n++] = *s++; }
static void num(long v) { char d[16]; int n = 0; if (v < 0) { say("-"); v = -v; } do d[n++] = (char)('0' + v % 10); while ((v /= 10)); while (n) { char c[2] = { d[--n], 0 }; say(c); } }
static void hex(uint32_t v, int digits) { while (digits--) { char c[2] = { "0123456789abcdef"[v >> (digits * 4) & 15], 0 }; say(c); } }

/* ---- when it may read ---- */
static long g_t0, g_reads, g_longest, g_reading, g_waited;
static uint32_t g_fixed;
static const char *g_over;                        /* why nothing more is read */
static int quiet(long now)
{
    char b[13] = ""; long v = 0;
    const int fd = open(QUIET, O_RDONLY | O_NOFOLLOW | O_CLOEXEC); if (fd < 0) return 0;
    const int n = (int)read(fd, b, 12); close(fd);
    if (n != 12) return 0;
    for (int i = 0; i < 11; i++) { if (b[i] < '0' || b[i] > '9') return 0; v = v * 10 + (b[i] - '0'); }
    return v && now - v <= FRESH_MS && v - now <= FRESH_MS;
}
static int may(void)                              /* waits until no deck plays. 0 = it is over */
{
    long now = now_ms(), from = now;
    while (!g_over && !quiet(now)) {
        if (now - g_t0 > MOST_MS) { g_over = "a deck was playing"; break; }
        rest(WAIT_MS); now = now_ms();
    }
    g_waited += now - from;
    if (!g_over && g_reading > READ_MS) g_over = "it took too long";
    return !g_over;
}
/* One page of a part. 0 = read, and the chip had no doubt about it */
static int page(int fd, long at, unsigned char *b)
{
    uint32_t a[4] = { 0 }, z[4] = { 0 };
    if (!may()) return -1;
    if (part_ecc(fd, a)) { g_over = "the kernel does not say if a page is sound"; return -1; }
    const long t = now_ms(); const int n = part_read(fd, at, b); const long took = now_ms() - t;
    g_reads++; g_reading += took + PAUSE_MS; if (took > g_longest) g_longest = took;
    const int e = part_ecc(fd, z);
    if (n != PAGE || e || z[1] != a[1]) { g_over = "a page that cannot be read"; say("LOOK a page cannot be read, at "); num(at); say("\n"); return -1; }
    g_fixed += z[0] - a[0];
    rest(PAUSE_MS);
    return 0;
}

/* ---- the looks ---- */
static const struct part { int nr; const char *name; long size; const char *line; } PART[] = {      /* as /proc/mtd of the player has them (MEASURED, logs of 25 and 26 December 2026) */
    { 2, "env", 0x100000, "mtd2: 00100000 00020000 \"env\"\n" }, { 3, "kernel_a", 0xa00000, "mtd3: 00a00000 00020000 \"kernel_a\"\n" }, { 4, "kernel_b", 0xa00000, "mtd4: 00a00000 00020000 \"kernel_b\"\n" },
    { 6, "settings", 0xa00000, "mtd6: 00a00000 00020000 \"settings\"\n" }, { 7, "pdj", 0x800000, "mtd7: 00800000 00020000 \"pdj\"\n" } };
enum { ENV, KERNEL_A, KERNEL_B, SETTINGS, PDJ, PARTS };
static unsigned char g_bad[PARTS][80];
#ifndef LOOK_PROC_MTD
#define LOOK_PROC_MTD "/proc/mtd"
#endif
static int layout(void)
{
    static char b[2048]; int n = 0, r; const int fd = open(LOOK_PROC_MTD, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    while (n < (int)sizeof b - 1 && (r = (int)read(fd, b + n, sizeof b - 1 - (size_t)n)) > 0) n += r;
    close(fd); b[n] = 0;
    for (int i = 0; i < PARTS; i++) { const char *at = strstr(b, PART[i].line); if (!at || (at != b && at[-1] != '\n')) return 0; }
    return 1;
}
static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t crc32_of(uint32_t c, const unsigned char *p, long n) { c = ~c; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & -(c & 1)); } return ~c; }
static int bad_blocks(int i, int fd)              /* no chip in this: the kernel's list. 0 = told */
{
    const int n = (int)(PART[i].size / BLOCK); int bad = 0;
    for (int b = 0; b < n; b++) { const int r = part_bad(fd, (long)b * BLOCK); if (r < 0) { say("LOOK "); say(PART[i].name); say(": the kernel does not tell its bad blocks\n"); return -1; } g_bad[i][b] = r > 0; bad += r > 0; }
    say("LOOK "); say(PART[i].name); say(": "); num(n); say(" blocks, bad "); num(bad);
    if (bad) { say(": "); for (int b = 0, m = 0; b < n; b++) if (g_bad[i][b]) { if (m++) say(","); num(b); } }
    say("\n");
    return 0;
}
static int good_after(int i, int b) { const int n = (int)(PART[i].size / BLOCK); while (b < n && g_bad[i][b]) b++; return b < n ? b : -1; }
static unsigned char g_page[PAGE];

static void start_image(int i, int fd)
{
    const int b = good_after(i, 0);
    if (b < 0 || page(fd, (long)b * BLOCK, g_page)) return;
    say("LOOK "); say(PART[i].name); say(": ");
    if (be32(g_page) != 0x27051956u) { say("no start image\n"); return; }
    const uint32_t is = be32(g_page + 4), made = be32(g_page + 8); memset(g_page + 4, 0, 4);
    if (crc32_of(0, g_page, 64) != is) say("a start image whose head is damaged");
    else if (is == KERNEL_HEAD && made == KERNEL_TIME) say("the start image of 1.08");
    else { say("another start image, made "); num((long)made); }
    say("\n");
}
/* One word of the start settings, and if their checksum is right. The player itself reads them with fw_printenv three times at each start. */
static void start_settings(int fd)
{
    static unsigned char e[BLOCK]; const int b = good_after(ENV, 0);
    static const char KEY[] = "boot_type="; const char *is = "not there";
    if (b < 0) return;
    for (long at = 0; at < BLOCK; at += PAGE) if (page(fd, (long)b * BLOCK + at, e + at)) goto wipe;
    const uint32_t crc = (uint32_t)e[0] | (uint32_t)e[1] << 8 | (uint32_t)e[2] << 16 | (uint32_t)e[3] << 24;
    const int right = crc32_of(0, e + 4, BLOCK - 4) == crc;
    e[BLOCK - 1] = 0;
    for (long i = 4; i < BLOCK - 1 && e[i]; i += (long)strlen((char *)e + i) + 1)
        if (!strncmp((char *)e + i, KEY, 10)) { const char *v = (char *)e + i + 10; is = !strcmp(v, "normal") ? "normal" : !strcmp(v, "update") ? "update" : "another word"; }      /* never the word itself */
    say("LOOK start settings: checksum "); say(right ? "right" : "WRONG"); say(", boot_type "); say(is); say("\n");
wipe:
    memset(e, 0, sizeof e);
    __asm__ volatile("" : : "r"(e) : "memory");   /* also when the compiler thinks nobody looks */
}
static void archive(int fd)
{
    uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u }, sum[24]; unsigned char end[128];
    int b = -1, used = 0, last = -1, rest_blank = 1; char is[41] = "";
    for (uint32_t at = 0; at < ARCHIVE; at += PAGE) {
        if (at % BLOCK == 0) { b = good_after(PDJ, b + 1); if (b < 0) return; last = b; sum[used++] = 0; }
        if (page(fd, (long)b * BLOCK + (long)(at % BLOCK), g_page)) return;
        const uint32_t n = ARCHIVE - at < PAGE ? ARCHIVE - at : PAGE;
        sum[used - 1] = crc32_of(sum[used - 1], g_page, n);
        uint32_t i = 0; for (; i + 64 <= n; i += 64) sha1_block(h, g_page + i);
        if (n < PAGE) {                           /* the last page: the end of the sum, and nothing may follow it */
            const uint32_t left = n - i, len = left < 56 ? 64 : 128;
            memcpy(end, g_page + i, left); memset(end + left, 0, sizeof end - left); end[left] = 0x80;
            for (int k = 0; k < 4; k++) end[len - 1 - (uint32_t)k] = (unsigned char)(ARCHIVE * 8u >> (8 * k));
            for (uint32_t k = 0; k < len; k += 64) sha1_block(h, end + k);
            for (uint32_t k = n; k < PAGE; k++) if (g_page[k] != 0xff && g_page[k]) rest_blank = 0;
        }
    }
    for (int k = 0; k < 40; k++) is[k] = "0123456789abcdef"[h[k / 8] >> (28 - 4 * (k % 8)) & 15];
    say("LOOK archive: "); say(!strcmp(is, ARCHIVE_SHA1) ? "Pioneer's of 1.08, every byte" : "NOT Pioneer's of 1.08"); say(", in "); num(used); say(" blocks, the last is "); num(last);
    say(rest_blank ? ", nothing behind it in its last page\n" : ", something behind it in its last page\n");
    if (strcmp(is, ARCHIVE_SHA1)) { say("LOOK sums"); for (int k = 0; k < used; k++) { say(" "); hex(sum[k], 8); } say("\n"); }
    /* what comes behind it: the first page of each block, and how many good ones there are */
    int good = 0, blank = 0, first = -1, in3 = 0;
    for (int k = good_after(PDJ, last + 1); k >= 0; k = good_after(PDJ, k + 1)) {
        int all = 1;
        if (page(fd, (long)k * BLOCK, g_page)) return;
        for (int i = 0; i < PAGE; i++) all &= g_page[i] == 0xff;
        good++; blank += all; if (all && first < 0) first = k;
        in3 += used + good <= 24;                 /* the start program takes the first 24 good ones (3 MB) */
    }
    say("LOOK behind it: "); num(good); say(" good blocks, "); num(in3); say(" of them are read at the start; empty "); num(blank); if (first >= 0) { say(", the first is "); num(first); } say("\n");
}

int main(void)
{
    int fd[PARTS], ok = 1;
    (void)sha1_is;                                /* sha1.h, for whole files */
    g_t0 = now_ms();
    unlink(OUT); unlink(OUT ".tmp");
    if (!layout()) { say("LOOK refused: the parts are not those of 1.08. Nothing was opened\n"); goto end; }
    for (int i = 0; i < PARTS; i++) fd[i] = -1;
    for (int i = 0; ok && i < PARTS; i++) if ((fd[i] = part_open(PART[i].nr)) < 0) { say("LOOK "); say(PART[i].name); say(" cannot be opened for reading\n"); ok = 0; }
    for (int i = 0; ok && i < PARTS; i++) if (bad_blocks(i, fd[i])) ok = 0;
    if (ok) { start_image(KERNEL_A, fd[KERNEL_A]); start_image(KERNEL_B, fd[KERNEL_B]); start_settings(fd[ENV]); archive(fd[PDJ]); }
    for (int i = 0; i < PARTS; i++) if (fd[i] >= 0) close(fd[i]);
    say("LOOK "); num(g_reads); say(" pages read, the longest took "); num(g_longest); say(" ms, repaired bits "); num((long)g_fixed); say(", waited "); num(g_waited); say(" ms for the decks\n");
    if (g_over) { say("LOOK stopped: "); say(g_over); say("\n"); }
end:
    say("LOOK end after "); num(now_ms() - g_t0); say(" ms\n");
    const int o = open(OUT ".tmp", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (o < 0) return 1;
    unsigned at = 0; while (at < g_n) { const long w = write(o, g_out + at, g_n - at); if (w <= 0) break; at += (unsigned)w; }
    close(o);
    return at == g_n && !rename(OUT ".tmp", OUT) ? 0 : 1;
}
