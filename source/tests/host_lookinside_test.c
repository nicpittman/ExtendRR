/* host_lookinside_test.c -- ExtendRR: Look inside (src/mods/lookinside), against everything a file system can do to a reader:
 * a file without an end, one that never answers, pipes, devices, links in a circle, 10,000 names, broken names, a file that goes
 * away or turns into something else between two looks. Also as a race check: the menu thread against the reader.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
#include "../src/mods/lookinside/li_size.h"
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); } } while (0)

/* ---- the player as numbers, and a system that can be nasty ---- */
static char t_dir[200], t_log[8192], t_root[300], t_media[300] = "/nowhere";
static volatile int t_loads, t_opens, t_stuck, t_endless, t_reads, t_writes;      /* stuck: read() does not come back while it is 1 */
static void (*t_before_open)(void);
#define SET(v, to) __atomic_store_n(&(v), to, __ATOMIC_RELEASE)
#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)(t.tv_sec % 1000000) * 1000 + t.tv_nsec / 1000000; }
static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
void xrr_log(const char *f, ...) { pthread_mutex_lock(&t_mx); size_t n = strlen(t_log); va_list a; va_start(a, f); if (n < sizeof t_log - 2) { vsnprintf(t_log + n, sizeof t_log - n - 1, f, a); strcat(t_log, "\n"); } va_end(a); pthread_mutex_unlock(&t_mx); }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "look_root") || !t_root[0]) return 0; snprintf(o, n, "%s", t_root); return 1; }
const char *rrp_media_root(void) { return t_media; }
static int t_own = 9516; int li_own(struct li_own *o) { *o = (struct li_own){ 2300, 7216 }; return GET(t_own); }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = d == 1 && __atomic_load_n(&t_loads, __ATOMIC_ACQUIRE) ? 7 : 18; *kind = 0; *id = 0; return 0; }
static ssize_t t_read(int fd, void *b, size_t n)
{
    __atomic_fetch_add(&t_reads, 1, __ATOMIC_ACQ_REL);
    while (__atomic_load_n(&t_stuck, __ATOMIC_ACQUIRE)) usleep(2000);
    if (!__atomic_load_n(&t_endless, __ATOMIC_ACQUIRE)) return read(fd, b, n);
    memset(b, 'x', n); return (ssize_t)n;
}
static int t_openat(int d, const char *name, int flags)
{
    void (*f)(void) = __atomic_exchange_n(&t_before_open, NULL, __ATOMIC_ACQ_REL);
    if (f) f();
    if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC))) __atomic_fetch_add(&t_writes, 1, __ATOMIC_ACQ_REL);
    if (!(flags & O_NONBLOCK) || !(flags & O_NOFOLLOW)) __atomic_fetch_add(&t_writes, 1, __ATOMIC_ACQ_REL);
    __atomic_fetch_add(&t_opens, 1, __ATOMIC_ACQ_REL);
    return openat(d, name, flags);
}
#define read t_read
#define openat t_openat
#include "../src/mods/lookinside/li_read.c"
#undef read
#undef openat
#include "../src/mods/lookinside/li_live.c"
#include "../src/mods/lookinside/li_what.c"
#include "../src/mods/lookinside/li_page.c"
#include "../src/mods/lookinside/li_busy.c"
#undef TOP
#define here raw_here
#define go raw_go
#define page raw_page
#define R raw_R
#include "../src/mods/lookinside/li_raw.c"
#undef R
#undef page
#undef go
#undef here

static struct li_answer A;
static int get(int what, const char *path, uint32_t at, int ms) { if (li_ask(what, path, at)) return -2; for (; ms > 0; ms -= 2) { if (li_take(&A)) return A.word; usleep(2000); } return -1; }
static const char *in(const char *name) { static char p[4][700]; static int k; k = (k + 1) % 4; snprintf(p[k], sizeof p[k], "%s/%s", t_dir, name); return p[k]; }
static void put(const char *name, const void *t, size_t n) { FILE *f = fopen(in(name), "wb"); if (n) fwrite(t, 1, n, f); fclose(f); }
static int has(const char *name) { for (int i = 0; i < A.n; i++) if (!strcmp(li_name(&A, i), name)) return li_type(&A, i) + 1; return 0; }
static void to_pipe(void) { unlink(in("changes")); mkfifo(in("changes"), 0600); }
static void to_other(void) { put("changes2", "other", 5); rename(in("changes2"), in("changes")); }
static void to_nothing(void) { unlink(in("changes")); }
static void to_link(void) { unlink(in("changes")); if (symlink("text.txt", in("changes"))) fails++; }

static void files(void)
{
    char big[9000]; int before;
    for (int i = 0; i < (int)sizeof big; i++) big[i] = i % 40 == 39 ? '\n' : (char)('a' + i / 40 % 26);
    put("text.txt", "one\ntwo\n", 8); put("empty", "", 0); put("big.txt", big, sizeof big); put("bytes.bin", "\x7f\x45LF\0\1\2", 7); put("latin.txt", "caf\xc3\xa9 \xff\n and much more of an old text, long enough", 50);
    CHECK(get(LI_FILE, in("text.txt"), 0, 2000) == LI_OK && A.got == 8 && A.end && !A.binary && A.size == 8 && !memcmp(A.text, "one\ntwo\n", 8) && A.mtime > 1000000, "L1 a text");
    CHECK(get(LI_FILE, in("big.txt"), 0, 2000) == LI_OK && A.got == LI_CHUNK && !A.end, "L2 a piece of a long one");
    CHECK(get(LI_FILE, in("big.txt"), 8192, 2000) == LI_OK && A.at == 8192 && A.got == 808 && A.end && A.text[0] == big[8192], "L3 its last piece");
    CHECK(get(LI_FILE, in("big.txt"), 50000, 2000) == LI_OK && !A.got && A.end, "L4 behind its end: nothing");
    CHECK(get(LI_FILE, in("empty"), 0, 2000) == LI_OK && !A.got && A.end && !A.binary, "L5 an empty one");
    CHECK(get(LI_FILE, in("bytes.bin"), 0, 2000) == LI_OK && A.binary, "L6 no text");
    CHECK(get(LI_FILE, in("latin.txt"), 0, 2000) == LI_OK && !A.binary, "L7 one odd letter does not make it bytes");
    { int fd = open(in("sparse"), O_CREAT | O_WRONLY, 0600); if (ftruncate(fd, 5ll << 30)) fails++; close(fd); }
    CHECK(get(LI_FILE, in("sparse"), 0, 2000) == LI_OK && A.size == 5ll << 30 && A.got == LI_CHUNK && A.binary && !A.end, "L8 5 GB: 4 KB of it");
    CHECK(get(LI_FILE, in("not here"), 0, 2000) == LI_GONE && get(LI_FILE, in("no/where"), 0, 2000) == LI_GONE, "L9 not there");
    CHECK(get(LI_FILE, "", 0, 2000) == LI_CANNOT && get(LI_FILE, "/", 0, 2000) == LI_CANNOT && get(LI_FILE, "text.txt", 0, 2000) == LI_CANNOT, "L10 no name at all");

    /* what is never opened */
    mkfifo(in("pipe"), 0600);
    { struct sockaddr_un s = { .sun_family = AF_UNIX }; int fd = socket(AF_UNIX, SOCK_STREAM, 0); snprintf(s.sun_path, sizeof s.sun_path, "%.90s/socket", t_dir); CHECK(!bind(fd, (void *)&s, sizeof s), "a socket"); close(fd); }
    before = GET(t_opens);
    CHECK(get(LI_FILE, in("pipe"), 0, 2000) == LI_SPECIAL && get(LI_FILE, in("socket"), 0, 2000) == LI_SPECIAL, "L11 a pipe, a socket");
    CHECK(get(LI_FILE, "/dev/zero", 0, 2000) == LI_SPECIAL && get(LI_FILE, "/dev/tty", 0, 2000) == LI_SPECIAL && get(LI_FILE, in("."), 0, 2000) == LI_SPECIAL, "L12 a device, a folder");
    CHECK(get(LI_FILE, "/proc/kmsg", 0, 2000) != LI_OK && get(LI_FILE, "/proc/kcore", 0, 2000) != LI_OK && get(LI_FILE, "/proc/sysrq-trigger", 0, 2000) != LI_OK && get(LI_FILE, "/proc/self/mem", 0, 2000) != LI_OK && get(LI_FILE, "/proc/1/environ", 0, 2000) != LI_OK, "L13 the rest of /proc");
    CHECK(get(LI_FILE, "/sys/kernel/uevent_seqnum", 0, 2000) != LI_OK, "L14 /sys");
    CHECK(GET(t_opens) == before, "L15 and none of them was opened to find out");
    CHECK(get(LI_FILE, "/proc/meminfo", 0, 2000) == LI_OK && A.size == -1 && strstr(A.text, "MemTotal:") && !A.binary, "L16 the short list of /proc is read");
    if (symlink("ring2", in("ring1")) || symlink("ring1", in("ring2")) || symlink("text.txt", in("link")) || symlink(".", in("self"))) fails++;
    CHECK(get(LI_FILE, in("link"), 0, 2000) == LI_IS_LINK && !strcmp(A.text, "text.txt"), "L17 a link: where it leads, not followed");
    CHECK(get(LI_FILE, in("ring1"), 0, 2000) == LI_IS_LINK && get(LI_LIST, in("ring1"), 0, 2000) != LI_OK && get(LI_LIST, in("ring1"), 1, 2000) != LI_OK, "L18 links in a circle");
    CHECK(get(LI_LIST, in("self"), 0, 2000) != LI_OK, "L19 a link to a folder is no folder");

    /* it turns into something else after the first look */
    static const struct { void (*f)(void); int word; const char *what; } T[] = { { to_pipe, LI_CHANGED, "L20 into a pipe: found out, not read" }, { to_other, LI_CHANGED, "L21 into another file" }, { to_nothing, LI_GONE, "L22 it goes away" }, { to_link, LI_IS_LINK, "L23 into a link" } };
    for (int i = 0; i < 4; i++) { unlink(in("changes")); put("changes", "first", 5); SET(t_before_open, T[i].f); int r = GET(t_reads), w = get(LI_FILE, in("changes"), 0, 2000); CHECK(w == T[i].word && GET(t_reads) == r, T[i].what); SET(t_before_open, NULL); }
    SET(t_endless, 1); { long t = xrr_now_ms(); CHECK(get(LI_FILE, in("text.txt"), 0, 2000) == LI_OK && A.got == LI_CHUNK && xrr_now_ms() - t < 500, "L24 a file without an end: 4 KB"); } SET(t_endless, 0);
}

static void folders(void)
{
    char name[300];
    CHECK(get(LI_LIST, t_dir, 0, 2000) == LI_OK && has("text.txt") == LT_FILE + 1 && has("pipe") == LT_OTHER + 1 && has("link") == LT_LINK + 1 && !has(".") && !has(".."), "D1 a folder, each with its kind");
    mkdir(in("sub"), 0700); mkdir(in("sub/zz"), 0700); mkdir(in("sub/Aa"), 0700); put("sub/b", "", 0); put("sub/C", "", 0); put("sub/a", "", 0);
    CHECK(get(LI_LIST, in("sub"), 0, 2000) == LI_OK && A.n == 5 && !strcmp(li_name(&A, 0), "Aa") && !strcmp(li_name(&A, 1), "zz") && !strcmp(li_name(&A, 2), "a") && !strcmp(li_name(&A, 3), "b") && !strcmp(li_name(&A, 4), "C"), "D2 folders first, then by letters");
    mkdir(in("none"), 0700); CHECK(get(LI_LIST, in("none"), 0, 2000) == LI_OK && !A.n && !A.all, "D3 an empty one");
    CHECK(get(LI_LIST, in("gone"), 0, 2000) == LI_GONE && get(LI_LIST, in("text.txt"), 0, 2000) == LI_CANNOT, "D4 no such folder; a file is none");
    mkdir(in("many"), 0700);
    for (int i = 0; i < 10000; i++) { snprintf(name, sizeof name, "many/track %05d.wav", i * 7919 % 10000); int fd = open(in(name), O_CREAT | O_WRONLY, 0600); if (fd >= 0) close(fd); }
    { long t = xrr_now_ms(); int w = get(LI_LIST, in("many"), 0, 5000), sorted = 1; for (int i = 1; i < A.n; i++) sorted &= strcmp(li_name(&A, i - 1), li_name(&A, i)) < 0;
      CHECK(w == LI_OK && A.all == 10000 && A.n == LI_NAMES && !A.more && sorted && xrr_now_ms() - t < 3000, "D5 10,000 names: 3000 of them, in order, and it says how many there are"); }
    mkdir(in("odd"), 0700);
    static const char *const ODD[] = { "odd/\xff\xfe\x80", "odd/new\nline", "odd/\x1b[31mred", "odd/caf\xc3\xa9", "odd/\xe3\x81\x82", "odd/%s%n%d", "odd/ " };
    for (unsigned i = 0; i < sizeof ODD / sizeof *ODD; i++) put(ODD[i], "x", 1);
    memset(name, 'w', sizeof name); memcpy(name, "odd/", 4); name[4 + 255] = 0; put(name, "x", 1);
    CHECK(get(LI_LIST, in("odd"), 0, 2000) == LI_OK && A.n == 8 && has("\xff\xfe\x80") && has(name + 4), "D6 broken names, and one of 255 letters");
    for (int i = 0; i < A.n; i++) { const unsigned char *c = (const unsigned char *)clean(li_name(&A, i)); int ok = 1; for (; *c; c++) ok &= *c >= 32 && *c != 127; CHECK(ok && strlen(clean(li_name(&A, i))) < 260, "D7 as they can be shown"); }
    CHECK(get(LI_FILE, in("odd/\xff\xfe\x80"), 0, 2000) == LI_OK && A.got == 1, "D8 and they open");
    CHECK(get(LI_LIST, "/proc", 0, 2000) == LI_OK && has("meminfo") && !has("kmsg") && !has("1") && !has("self") && A.n < 16, "D9 of /proc only the short list");
    CHECK(get(LI_LIST, "/proc/1", 0, 2000) == LI_SYSTEM && get(LI_LIST, "/proc/self/fd", 0, 2000) != LI_OK, "D10 nothing below it");
    CHECK(get(LI_LIST, in("sub/.."), 1, 2000) == LI_OK && !strstr(A.path, ".."), "D11 a start place gets its real name");
    if (symlink(t_dir, in("sub/start"))) fails++;
    CHECK(get(LI_LIST, in("sub/start"), 1, 2000) == LI_OK && has("text.txt"), "D12 and may be a link");
}

static void slow(void)
{
    int deck; long t;
    /* a deck loads: nothing is read until it has */
    SET(t_loads, 1); int before = GET(t_opens); CHECK(li_ask(LI_FILE, in("text.txt"), 0) == 0, "asked"); usleep(300000);
    CHECK(!li_take(&A) && GET(t_opens) == before && li_waits(&deck) > 200 && deck, "S1 a deck loads: not one file is opened, and it says why");
    SET(t_loads, 0); usleep(200000); CHECK(li_take(&A) && A.word == LI_OK && li_waits(&deck) == 0 && !deck, "S2 then it goes on");
    /* the newest question counts */
    for (int i = 0; i < 50; i++) li_ask(LI_LIST, in(i % 2 ? "many" : "odd"), 0);
    t = xrr_now_ms(); while (!li_take(&A) && xrr_now_ms() - t < 3000) usleep(1000);
    CHECK(!strcmp(A.path, in("many")) && A.n == LI_NAMES, "S3 50 questions at once: the answer to the last one"); usleep(50000); CHECK(!li_take(&A), "S4 and only once");
    /* a read that does not come back */
    SET(t_stuck, 1); li_ask(LI_FILE, in("text.txt"), 0); usleep(100000);
    t = xrr_now_ms(); CHECK(get(LI_LIST, in("sub"), 0, 300) == -1 && xrr_now_ms() - t < 1500, "S5 a dead stick: no answer, and nobody waits in the menu");
    usleep(3000000); CHECK(li_waits(&deck) > 3000 && !deck, "S6 it says how long");
    CHECK(get(LI_LIST, in("sub"), 0, 2000) == LI_OK && A.n == 6 && strstr(t_log, "left behind"), "S7 after 3 s another reader takes over");
    li_ask(LI_FILE, in("text.txt"), 0); usleep(3200000); CHECK(get(LI_LIST, in("sub"), 0, 2000) == LI_OK, "S8 once more");
    li_ask(LI_FILE, in("text.txt"), 0); usleep(3200000); CHECK(get(LI_LIST, in("sub"), 0, 300) == -2, "S9 three hang: no fourth");
    li_leave(); SET(t_stuck, 0); usleep(300000);
    { int n = 0; pthread_mutex_lock(&g_mx); for (int i = 0; i < READERS; i++) n += R[i].alive; pthread_mutex_unlock(&g_mx); CHECK(n == 0, "S10 closed, and they come back: none is left"); }
    CHECK(get(LI_FILE, in("text.txt"), 0, 2000) == LI_OK, "S11 and it works again"); li_leave();
    for (int i = 0; i < 300; i++) { li_ask(i % 3 == 2 ? LI_LIVE : i % 3, in(i % 3 ? "text.txt" : "sub"), 0); if (i % 4 == 0) li_take(&A); if (i % 7 == 0) li_leave(); if (i % 5 == 0) usleep(500); }
    CHECK(get(LI_LIVE, "", 0, 2000) == LI_OK && strstr(li_live(&A, LV_STAT), "cpu0") && strstr(li_live(&A, LV_MEMINFO), "MemTotal") && strstr(li_live(&A, LV_STATUS), "VmRSS"), "S12 opened and closed 300 times; then the live numbers"); li_leave();
}

/* ---- the page, with the menu's hand ---- */
static uint16_t px[400 * 316];
static const char *w3[3];
static void show(void)
{
    page_pen p = { .px = px, .stride = 400, .x = 12, .y = 34, .w = 376, .h = 252 };
    for (int i = 0; i < 400 * 316; i++) px[i] = 0x1234;
    for (int y = 34; y < 286; y++) for (int x = 2; x < 398; x++) px[y * 400 + x] = 0;
    xrr_look_page.draw(&p); w3[0] = w3[1] = w3[2] = NULL; xrr_look_page.keys(w3);
    int out = 0; for (int y = 0; y < 316; y++) for (int x = 0; x < 400; x++) if ((y < 32 || y > 288 || x < 2 || x > 397) && px[y * 400 + x] != 0x1234) out++;
    CHECK(!out, "P0 nothing is drawn over the menu's own frame, title and keys");
}
static void settle(void) { for (int i = 0; i < 400; i++) { xrr_look_page.tick(xrr_now_ms()); int deck; if (P.view == START || (P.have && !li_waits(&deck))) break; usleep(5000); } show(); }
static void calm(void) { settle(); for (int i = 0; i < 400 && li_text_asked(&P.text); i++) { usleep(2000); xrr_look_page.tick(xrr_now_ms()); } }      /* and the piece of a text that comes next is there */
static int has_l(const char *n) { for (int i = 0; i < L.n; i++) if (!strcmp(li_name(&L, i), n)) return 1; return 0; }
static int at_name(const char *n) { for (int i = 0; i < L.n; i++) if (!strcmp(li_name(&L, i), n)) return i; return -1; }
static void go(const char *n) { int to = at_name(n); CHECK(to >= 0, n); while (P.cur != to) if (!xrr_look_page.turn(to > P.cur ? 1 : -1, to > P.cur + 10 || to < P.cur - 10)) break; xrr_look_page.push(); settle(); }
static void shot(const char *name)
{
    const char *dir = getenv("LI_SHOTS"); char f[400]; FILE *o;
    if (!dir) return;
    snprintf(f, sizeof f, "%s/%s.ppm", dir, name); if (!(o = fopen(f, "wb"))) return;
    fprintf(o, "P6 400 316 255\n"); for (int i = 0; i < 400 * 316; i++) { unsigned c = px[i]; fputc((int)(c >> 11) * 255 / 31, o); fputc((int)(c >> 5 & 63) * 255 / 63, o); fputc((int)(c & 31) * 255 / 31, o); } fclose(o);
}
static void n4(unsigned char *p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static void go_on(void) { xrr_look_page.back(); show(); }
static void rested(void) { for (int i = 0; i < 60; i++) { xrr_look_page.tick(xrr_now_ms()); usleep(5000); } }      /* the knob rests for 0.3 s */
static void every_byte(void)                     /* the raw view: any file, to its end, and nothing is read while the knob turns */
{
    static unsigned char b[700000]; for (unsigned i = 0; i < sizeof b; i++) b[i] = (unsigned char)(i * 2654435761u >> 24); b[0] = 0;
    put("raw.bin", b, sizeof b); xrr_look_page.close(); xrr_look_page.open(); settle(); go("raw.bin");
    CHECK(P.view == BYTES && raw_R.at == 0 && raw_here(&F) && w3[2] && !strcmp(w3[2], "folder"),
          "B1 its first page, with BACK to the folder");
    int pages = 0, same = 1; while (xrr_look_page.turn(1, 0)) { pages++; if (pages % 40 == 1) { rested(); same &= raw_here(&F) && !memcmp(F.text + (raw_R.at - F.at), b + raw_R.at, raw_page() < sizeof b - raw_R.at ? raw_page() : sizeof b - raw_R.at); show(); } }
    rested(); CHECK(same && pages == (int)((sizeof b - 1) / raw_page()) && raw_R.at + raw_page() >= sizeof b && raw_here(&F) && F.end && !memcmp(F.text + (raw_R.at - F.at), b + raw_R.at, sizeof b - raw_R.at), "B2 page by page to its last byte, all of them right"); show(); shot("li-raw-end");
    int opens = GET(t_opens), n = 0; for (int i = 0; i < 100; i++) { n += xrr_look_page.turn(-1, i % 3 == 0); xrr_look_page.tick(xrr_now_ms()); show(); } CHECK(n > 20 && GET(t_opens) == opens, "B3 a hundred steps without a rest: not one file is opened");
    rested(); CHECK(GET(t_opens) == opens + 1 && raw_here(&F), "B4 the knob rests: opened once, 4 KB, and closed");
    xrr_look_page.shift_turn(1); CHECK(raw_R.at >= sizeof b / 10 - 16, "B5 SHIFT + TURN: a tenth of a file without parts"); xrr_look_page.back(); show(); CHECK(P.view == LIST && !strcmp(li_name(&L, P.cur), "raw.bin"), "B6 BACK: the folder");
    go("big.txt"); for (int i = 0; i < 3; i++) xrr_look_page.turn(1, 0); settle(); CHECK(P.text.row == 120 && P.text.line == 4 && P.text.all == 225, "B7 a text, three lines down");
    xrr_look_page.push(); rested(); show(); CHECK(P.view == BYTES && raw_R.at == 120 && raw_here(&F) && F.text[120 - F.at] == 'd' && !strcmp(w3[1], "the text"), "B7b its bytes, from the same place on"); CHECK(xrr_look_page.push() == 1 && P.text.row == 120, "B7c and the text again, where it was"); xrr_look_page.push(); rested();
    while (xrr_look_page.turn(1, 1)) { } rested(); CHECK(xrr_look_page.push() == 1, "push"); settle(); show(); CHECK(P.view == FILE_ && !P.raw && P.text.bottom == 9000 && li_text_here(&P.text, &F) && P.text.line > 200, "B8 gone to the end of its bytes: the text is at its end, too"); xrr_look_page.back(); show();
    go("raw.bin"); unlink(in("raw.bin")); xrr_look_page.turn(1, 1); rested(); show(); CHECK(F.word == LI_GONE && !w3[1], "B9 the stick is pulled meanwhile: it says so"); xrr_look_page.back(); show();
}
static int lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += px[y * 400 + x] == UI_WHITE; return n; }
static void hovered(void)                        /* what the cursor is on */
{
    xrr_look_page.close(); xrr_look_page.open(); settle(); int to = at_name("sub"), opens, n = 0;
    while (P.cur > 0) xrr_look_page.turn(-1, 1); opens = GET(t_opens);
    while (P.cur < to) { xrr_look_page.turn(1, 0); xrr_look_page.tick(xrr_now_ms()); n++; } CHECK(GET(t_opens) == opens && !li_peek_asked(), "H1 the knob turns over folders: nothing is read"); show(); int before = lit(12, 250, 388, 286);
    rested(); show(); CHECK(li_peek_folder() && F.what == LI_LIST && F.n == 6 && lit(12, 250, 388, 286) > before + 40, "H2 it rests on one: what is in it"); shot("li-peek");
    opens = GET(t_opens); xrr_look_page.push(); show(); CHECK(P.view == LIST && P.have && L.n == 6 && !strcmp(P.path + strlen(P.path) - 4, "/sub") && GET(t_opens) == opens, "H3 PUSH: it is there at once, nothing is read twice"); xrr_look_page.back(); settle();
    for (int i = 0; i < 200; i++) { xrr_look_page.turn(i % 2 ? 1 : -1, 0); if (i % 9 == 0) usleep(200000); xrr_look_page.tick(xrr_now_ms()); if (i % 31 == 0) { xrr_look_page.push(); settle(); xrr_look_page.back(); settle(); } } settle(); CHECK(P.view == LIST && !L.word && L.n > 10, "H4 turned, rested, pushed at any moment: the folder stays right");
    int ok = 1; for (P.cur = 0; P.cur < L.n; P.cur++) { li_peek_off(0); rested(); show(); ok &= !li_peek_asked(); } CHECK(ok, "H5 a pipe, a link, an empty file, no text: it says something, or nothing"); P.cur = 0;
}
static int from_mem(void *who, uint32_t at, void *to, int n) { const unsigned char *const *m = who; size_t size = (size_t)(m[1] - m[0]); if (at >= size) return 0; if ((size_t)n > size - at) n = (int)(size - at); memcpy(to, m[0] + at, (size_t)n); return n; }
static void parts(void)
{
    static unsigned char b[4000]; struct li_part p[LI_PARTS]; const unsigned char *m[2] = { b, b + sizeof b }; unsigned s = 5; int n;
#define PUT4(at, id, len) do { memcpy(b + (at), id, 4); b[(at) + 4] = 0; b[(at) + 5] = 0; b[(at) + 6] = (unsigned char)((len) >> 8); b[(at) + 7] = (unsigned char)(len); } while (0)
    memcpy(b, "fLaC", 4); b[4] = 0; b[7] = 34; b[42] = 0x86; b[44] = 1; b[45] = 0; n = li_parts(from_mem, m, sizeof b, p, LI_PARTS); CHECK(n == 4 && p[1].at == 4 && p[1].len == 38 && !strcmp(p[2].name, "block 6: the cover") && p[3].at == 42 + 260 && p[3].len == sizeof b - 302, "A1 FLAC"); memset(b, 0, sizeof b);
    PUT4(0, "FORM", 3992); memcpy(b + 8, "AIFF", 4); PUT4(12, "COMM", 18); PUT4(38, "SSND", 3001); PUT4(38 + 8 + 3002, "ID3 ", 100); n = li_parts(from_mem, m, 38 + 8 + 3002 + 108, p, LI_PARTS); CHECK(n == 4 && p[2].at == 38 && !strcmp(p[3].name, "ID3: title, cover") && p[3].at == 3048, "A2 AIFF, an odd length"); memset(b, 0, sizeof b);
    memcpy(b, "ID3\3", 4); b[8] = 7; b[9] = 0x68; PUT4(10, "TIT2", 20); PUT4(40, "APIC", 500); memcpy(b + sizeof b - 128, "TAG", 3); n = li_parts(from_mem, m, sizeof b, p, LI_PARTS); CHECK(n == 6 && !strcmp(p[1].name, "TIT2: title") && !strcmp(p[2].name, "APIC: the cover") && p[3].at == 550 && p[4].at == 1010 && p[4].len == sizeof b - 1138 && p[5].at == sizeof b - 128, "A3 MP3 with a cover and an old tag"); memset(b, 0, sizeof b);
    PUT4(0, "PMAI", 28); PUT4(28, "PQTZ", 24); b[28 + 10] = 1; PUT4(28 + 256, "PSSI", 32); b[28 + 256 + 11] = 100; n = li_parts(from_mem, m, sizeof b, p, LI_PARTS); CHECK(n == 3 && !strcmp(p[1].name, "PQTZ: beat grid") && p[1].len == 256 && p[2].at == 284 && p[2].len == 100, "A4 rekordbox");
    static const char *const HEAD[] = { "RIFF1234WAVE", "FORM1234AIFF", "fLaC", "PMAI\0\0\0\34", "ID3\3\0\0\0\0\7\7", "ID3\4\0\0\177\177\177\177", "\xff\xfb\x90" }; static const int LEN[] = { 12, 12, 4, 8, 10, 10, 3 }; int ok = 1;
    for (int i = 0; i < 100000; i++) { for (int k = 0; k < 400; k++) { s = s * 1103515245u + 12345u; b[k] = (s >> 16 & 7) ? 0 : (unsigned char)(s >> 20); } memcpy(b, HEAD[i % 7], (size_t)LEN[i % 7]); m[1] = b + 400; int size = i % 3 ? 400 : (int)(s >> 8 & 0x7fffffff), max = 4 + i % 45; n = li_parts(from_mem, m, size, p, max); ok &= n <= max; for (int k = 0; k < n; k++) ok &= p[k].len > 0 && (uint64_t)p[k].at + p[k].len <= (uint32_t)size && (!k || p[k].at > p[k - 1].at || k == n - 1); }
    CHECK(ok, "A5 100000 that are cut or wrong: every part lies in the file");
}
static void kinds(void)
{
    static unsigned char b[60000]; char c[400], o[200]; const char *w[3];
    snprintf(c, sizeof c, "%s/kinds", t_dir); mkdir(c, 0700);
#define FILE_IS(name, n) do { put("kinds/" name, (const char *)b, n); memset(b, 0, sizeof b); } while (0)
#define SAYS(name, n, want) do { li_what(name, (const char *)b, n, 0, n, o, sizeof o); if (strcmp(o, want)) printf("  %s: %s\n", name, o); CHECK(!strcmp(o, want), "K1 " name); } while (0)
    memcpy(b, "RIFF", 4); memcpy(b + 8, "WAVEfmt ", 8); n4(b + 16, 16); b[20] = 1; b[22] = 2; n4(b + 24, 44100); b[32] = 4; b[34] = 16; memcpy(b + 36, "data", 4); n4(b + 40, 5000000); FILE_IS("a.wav", 44144);
    memcpy(b, "ID3\4\0\0", 6); b[7] = 1; for (int i = 16394; i + 4 < 60000; i += 1044) { b[i] = 0xff; b[i + 1] = 0xfb; b[i + 2] = 0xe0; } FILE_IS("b.mp3", 60000);
    memcpy(b, "\x89PNG\r\n\x1a\n", 8); b[18] = 3; b[19] = 0x20; b[22] = 1; b[23] = 0xe0; SAYS("cover.png", 100, "a picture, PNG\n800 x 480 pixels"); FILE_IS("c.png", 100);
    memset(b, 0, sizeof b); li_what("shot-3.raw", (const char *)b, 4096, 0, 768000, o, sizeof o); CHECK(!strcmp(o, "a screenshot, pixels only\n800 x 480 pixels"), "K1 shot-3.raw");
    li_what("fb1.raw", (const char *)b, 4096, 0, 768000, o, sizeof o); CHECK(!*o, "K1 another file of that size"); li_what("shot-3.raw", (const char *)b, 100, 0, 100, o, sizeof o); CHECK(!*o, "K1 half a screenshot");
    memcpy(b, "\xff\xd8\xff\xe0\0\x10", 6); memcpy(b + 20, "\xff\xc0\0\x11\10\0\xf0\1\x40", 9); SAYS("a.jpg", 100, "a picture, JPEG\n320 x 240 pixels"); memset(b, 0, 100);
    memcpy(b, "PMAI", 4); b[7] = 28; SAYS("X/ANLZ0000.EXT", 100, "rekordbox: about one song\nits waveforms in colour, cues, phrases"); SAYS("ANLZ0000.DAT", 100, "rekordbox: about one song\nits beat grid, cues, small waveform"); memset(b, 0, 100);
    n4(b + 4, 4096); n4(b + 8, 20); SAYS("export.pdb", 4096, "rekordbox: the library of this stick\nsongs, playlists, history, 20 lists"); SAYS("other.bin", 4096, ""); n4(b + 4, 4095); SAYS("export.pdb", 4096, ""); n4(b + 4, 4096); FILE_IS("export.pdb", 8192);
    memcpy(b, "RRCLIP1\n", 8); b[16] = 400 - 256; b[17] = 1; b[18] = 240; n4(b + 20, 1500); b[24] = 2500 & 255; b[25] = 2500 >> 8; b[26] = 2; SAYS("x.rrclip", 100, "a clip for ExtendRR, 400 x 240\n1500 pictures, 25.0 a second\n1:00 long, with sound"); b[24] = b[25] = 0; SAYS("x.rrclip", 100, "a clip for ExtendRR, 400 x 240\n1500 pictures"); memset(b, 0, 100);
    memcpy(b, "RRMOVIE1", 8); n4(b + 16, 25 * 3725); b[20] = 2500 & 255; b[21] = 2500 >> 8; SAYS("x.rrmovie", 100, "a movie for ExtendRR, no sound\n1:02:05 long"); memset(b, 0, 100);
    memcpy(b, "\x7f" "ELF", 4); SAYS("/dev/shm/extendrr/rrmods_0123.so", 100, "ExtendRR: this part runs\ninside the player program"); SAYS("/dev/shm/extendrr/extendrr_0123.so", 100, "ExtendRR: this part runs\ninside the player program"); SAYS("libc.so.6", 100, "a library, shared by programs"); SAYS("rbp", 100, "a program"); FILE_IS("rrmods_1.so", 5000);
    b[0] = 0x9c; b[1] = 1; SAYS("/media/usb1/A/autoexec.bin", 100, "it starts ExtendRR: the player runs\nthis file from the stick (locked)"); SAYS("notautoexec.bin", 100, ""); FILE_IS("z.bin", 3000);
    { unsigned s = 9; static const char *const HEAD[] = { "\xff\xd8\xff\xe0", "\x89PNG", "PMAI", "RRCLIP1\n", "RRMOVIE1", "\x7f" "ELF", "GIF8", "BM", "" }, *const NAME[] = { "export.pdb", "a", "", "autoexec.bin", "x.so" };
      for (int i = 0; i < 200000; i++) { s = s * 1103515245u + 12345u; int n = (int)(s >> 16 & 63); unsigned char *q = malloc((size_t)n + 1); for (int k = 0; k < n; k++) { s = s * 1103515245u + 12345u; q[k] = (unsigned char)(s >> 16); } const char *h = HEAD[i % 9]; if (n >= (int)strlen(h)) memcpy(q, h, strlen(h)); size_t max = i % 3 ? sizeof o : 20; li_what(i % 11 ? NAME[i % 5] : NULL, (const char *)q, n, 0, n, o, max); if (strlen(o) >= max) { CHECK(0, "K2"); break; } free(q); }
      CHECK(1, "K2 200000 that are cut or wrong"); }
    P.view = START; P.base = 0; while (P.place < 3) xrr_look_page.turn(1, 0); while (P.place > 3) xrr_look_page.turn(-1, 0);
    xrr_look_page.push(); settle(); go("kinds"); CHECK(L.n == 6 && L.nst == 6 && L.st[0].size == 44144, "K3 a folder with its sizes"); shot("li-list");
    go("a.wav"); CHECK(P.raw && P.view == FILE_ && P.parts == 3 && !strcmp(P.facts, "WAV\n44.1 kHz, 16 bit, stereo\n0:00 long"), "K4 what it is, first"); xrr_look_page.keys(w); CHECK(w[1] && !strcmp(w[1], "its bytes") && !w[0], "K5 the key says what comes"); shot("li-wav");
    CHECK(xrr_look_page.push() == 1 && P.view == BYTES, "K6 its bytes, one push away"); rested(); show(); shot("li-bytes"); xrr_look_page.keys(w); CHECK(!strcmp(w[1], "as text") && xrr_look_page.push() == 1 && P.view == FILE_ && P.raw && P.any, "K7 what can be read in it"); show(); shot("li-wav-text"); xrr_look_page.keys(w); CHECK(!strcmp(w[1], "what it is") && xrr_look_page.push() == 1 && P.view == FILE_ && P.raw && !P.any, "K7b and what it is again"); show(); xrr_look_page.back(); show();
    go("b.mp3"); CHECK(P.have && !P.tag && !strncmp(P.facts, "MP3, 320 kbit/s", 15) && F.size == 60000 && P.parts == 3 && !strcmp(P.part[2].name, "the sound") && P.part[2].at == 16394, "K8 an MP3 with a tag: looked behind it; its parts"); shot("li-mp3"); xrr_look_page.back(); show();
    go("export.pdb"); shot("li-pdb"); CHECK(strstr(P.facts, "library of this stick") != NULL && P.view == BYTES && strstr(raw_R.is, "library of this stick, songs"), "K9 the library: its bytes at once, and what it is over them"); go_on(); go("rrmods_1.so"); CHECK(P.view == BYTES && strstr(raw_R.is, "ExtendRR: this part runs"), "K9b a program"); xrr_look_page.back(); show();
    go("z.bin"); CHECK(P.raw && P.view == BYTES && !P.facts[0] && raw_here(&F), "K10 nobody knows it: the bytes at once"); xrr_look_page.push(); show(); CHECK(P.view == FILE_ && P.any && !strcmp(w3[1], "its bytes") && xrr_look_page.push() && P.view == BYTES, "K11 PUSH: what can be read in it, and the bytes again"); shot("li-odd");
    put("kinds/z.bin", "now a text\n", 11); xrr_look_page.close(); xrr_look_page.open(); settle(); CHECK(!P.raw && !F.binary && F.got == 11, "K12 it became a text meanwhile"); xrr_look_page.push(); show(); CHECK(P.view == BYTES && raw_here(&F) && raw_R.size == 11, "K13 a text has its bytes, all of them"); xrr_look_page.push(); show(); CHECK(P.view == FILE_ && !P.raw && F.size == 11 && F.got == 11, "K14 and is the text again"); xrr_look_page.back(); show();
    while (P.view != START) { xrr_look_page.back(); settle(); }
}
/* A text is one whatever its name is; and what is none stays none. Files like those of a small Linux system, made up here */
static void is_text(void)
{
#define YES(t, what) CHECK(li_is_text(t, sizeof t - 1), "X1 " what)
#define NO(t, what)  CHECK(!li_is_text(t, sizeof t - 1), "X2 " what)
    YES("#!/bin/sh\n# made up\nif [ $# -lt 1 ] ; then\n\texit 1\nfi\n", "a script"); YES("#!/bin/sh\nexit 0\n\0\1\2\3\4\5\6\7", "a script with something else behind it"); YES("", "an empty file"); YES("x", "one letter");
    YES("alias eth0 one\r\noptions two\r\n", "lines as Windows ends them"); YES("caf\xc3\xa9, \xe3\x81\x82\xe3\x81\x84, \xf0\x9f\x8e\xa7\n", "UTF-8"); YES("cut at the end of the piece \xe3\x81", "a letter that is cut"); YES("\xef\xbb\xbfwith a mark at its start\n", "a mark at its start");
    YES("\x1b[31mred\x1b[0m\n12 tid=3 a line\n", "colours for a terminal");
    { char b[200]; int n = 0; while (n < 180) n += snprintf(b + n, sizeof b - (size_t)n, "\x83\x54\x83\x93 = 1\n"); CHECK(li_is_text(b, n), "X1 Japanese in an old code"); b[50] = b[51] = b[52] = b[53] = b[54] = 0; CHECK(!li_is_text(b, n), "X2 the same with zeros in it"); }
    { char b[4096]; memset(b, 'a', sizeof b); for (int i = 60; i < 4096; i += 60) b[i] = '\n'; memset(b + 700, 0, 40); CHECK(li_is_text(b, sizeof b), "X1 a log with a few zeros, as after the power went"); memset(b, 0xff, sizeof b); CHECK(!li_is_text(b, sizeof b), "X2 an empty flash"); }
    NO("\x7f" "ELF\1\1\1\0\0\0\0\0\0\0\0\0\2\0\50\0", "a program"); NO("RIFF\1\2\3\4WAVEfmt \20\0\0\0", "a sound"); NO("\xff\xd8\xff\xe0\0\20JFIF\0\1\1", "a picture"); NO("\0", "a zero");
    unsigned s = 7; int wrong = 0; char b[4096];
    for (int i = 0; i < 3000; i++) { int n = 64 + i % 4000; for (int k = 0; k < n; k++) { s = s * 1103515245u + 12345u; b[k] = (char)(s >> 16); } b[0] = 'x'; wrong += li_is_text(b, n); } CHECK(wrong < 3, "X3 3000 files of noise: none of them is a text");
    CHECK(li_is_wide("\xff\xfeT\0r\0", 6) && li_is_wide("\xfe\xff\0T\0r", 6) && !li_is_wide("\xff\xfe", 2) && !li_is_wide("text", 4), "X4 two bytes a letter");
}
/* A long text as less shows it. Every line says its number, so what is on the screen can be read back */
static int first_no(void) { int v = 0; const char *t = F.text + (P.text.row - F.at); while (*t >= '0' && *t <= '9') v = v * 10 + *t++ - '0'; return v; }
static void less(void)
{
    static char b[400000]; int n = 0, lines_ = 0, ok, at, k;
    char c[400]; snprintf(c, sizeof c, "%s/less", t_dir); mkdir(c, 0700);
    while (n < 390000) { lines_++; n += snprintf(b + n, sizeof b - (size_t)n, "%d %.*s\n", lines_, lines_ * 37 % 120, "the quick brown fox jumps over the lazy dog, again and again and again, and once more, until nobody wants to read any of it"); }
    put("less/default.hotplug", "#!/bin/sh\n#\n# made up\n#\n[ $# -lt 1 ] && exit 1\n\nfor I in /etc/made.up/$1/*; do\n\t$I $1\ndone\n", 88); put("less/long.log", b, (size_t)n); put("less/one line", b, 9000); { FILE *f = fopen(in("less/one line"), "wb"); for (int i = 0; i < 200000; i++) fputc('a' + i % 26, f); fclose(f); }
    put("less/wide.txt", "\xff\xfeT\0r\0a\0c\0k\0\n\0", 14); if (symlink("../sub/b", in("less/there"))) fails++;
    P.view = START; P.base = 0; while (P.place < 3) xrr_look_page.turn(1, 0); while (P.place > 3) xrr_look_page.turn(-1, 0);
    xrr_look_page.push(); settle(); go("less"); CHECK(L.n == 5 && P.cur == 0 && P.top == -1, "Y1 a folder: the cursor on its first name, \"..\" over it");
    CHECK(!strcmp(li_leads(&L, at_name("there")), "../sub/b") && !li_leads(&L, 0)[0], "Y2 a link says where it goes, in the list");
    CHECK(xrr_look_page.turn(-1, 0) && P.cur == -1 && !xrr_look_page.turn(-1, 0) && (show(), !strcmp(w3[1], "one up")), "Y3 \"..\" is the first row"); shot("less-up");
    xrr_look_page.push(); settle(); CHECK(P.cur >= 0 && !strcmp(li_name(&L, P.cur), "less"), "Y4 PUSH on it: one up, on the folder we came from"); xrr_look_page.push(); settle();
    go("default.hotplug"); CHECK(P.view == FILE_ && text() && !P.raw && P.text.all == 9 && P.text.line == 1 && !strcmp(w3[1], "its bytes") && !w3[0] && !xrr_look_page.turn(1, 0), "Y5 default.hotplug: as text at once, all of it on one page"); shot("less-hotplug"); xrr_look_page.back(); show();
    go("long.log"); for (int i = 0; i < 100 && F.got <= LI_CHUNK; i++) { xrr_look_page.tick(xrr_now_ms()); usleep(5000); } CHECK(first_no() == 1 && F.what == LI_LONG && F.got == LI_LONG_CHUNK, "Y6 a long one: its first piece, and the next is there before it is needed");
    int reads = GET(t_opens);
    for (ok = 1, at = 1, k = 0; k < 6000; k++) { uint32_t row = P.text.row; if (!xrr_look_page.turn(1, 0)) { ok = 0; break; } xrr_look_page.tick(xrr_now_ms()); if (li_text_asked(&P.text)) usleep(1500); if (P.text.row <= row) ok = 0; if (P.text.row == 0 || F.text[P.text.row - F.at - 1] == '\n') { ok &= first_no() == ++at && P.text.line == at; } }
    printf("  6000 rows down: line %d, %d pieces\n", at, GET(t_opens) - reads);
    CHECK(ok && at > 2500, "Y7 6000 rows down: no line is left out, none comes twice, and each has its number"); show();
    for (ok = 1, k = 0; k < 6000 && P.text.row; k++) { if (!xrr_look_page.turn(-1, 0)) { ok = 0; break; } xrr_look_page.tick(xrr_now_ms()); if (li_text_asked(&P.text)) usleep(1500); if (!P.text.row || F.text[P.text.row - F.at - 1] == '\n') { if (P.text.line == at) continue; ok &= first_no() == --at && P.text.line == at; } }
    CHECK(ok && P.text.row == 0 && at == 1 && k == 6000, "Y8 and the same way back to the first");
    CHECK(xrr_look_page.shift_turn(1), "tenth"); settle(); for (int i = 0; i < 100 && !li_text_here(&P.text, &F); i++) { xrr_look_page.tick(xrr_now_ms()); usleep(5000); } show(); CHECK(P.text.row > (uint32_t)n / 10 - 4096 && P.text.row <= (uint32_t)n / 10 && F.text[P.text.row - F.at - 1] == '\n' && P.text.line == first_no(), "Y9 SHIFT + TURN: a tenth on, at the beginning of a line");
    reads = GET(t_opens); for (int i = 0; i < 12; i++) xrr_look_page.shift_turn(1); show(); CHECK(GET(t_opens) == reads, "Y10 to the end in one go: nothing is read on the way"); for (int i = 0; i < 200 && !li_text_here(&P.text, &F); i++) { xrr_look_page.tick(xrr_now_ms()); usleep(5000); } show();
    CHECK(P.text.bottom == (uint32_t)n && F.end && !xrr_look_page.turn(1, 0) && !xrr_look_page.shift_turn(1) && P.text.line == 0, "Y11 the end: the last line is the last row; its number is not known, and none is shown"); shot("less-end");
    CHECK(xrr_look_page.turn(-1, 1), "up"); for (int i = 0; i < 12; i++) xrr_look_page.shift_turn(-1); for (int i = 0; i < 200 && !li_text_here(&P.text, &F); i++) { xrr_look_page.tick(xrr_now_ms()); usleep(5000); } show(); CHECK(P.text.row == 0 && P.text.line == 1 && first_no() == 1, "Y12 and the start again");
    xrr_look_page.back(); show(); go("one line"); for (ok = 1, k = 0; k < 400; k++) { ok &= xrr_look_page.turn(k % 5 == 4 ? -1 : 1, k % 7 == 0); xrr_look_page.tick(xrr_now_ms()); if (li_text_asked(&P.text)) usleep(1500); } show(); CHECK(ok && P.text.row > 0 && li_text_here(&P.text, &F), "Y13 200 KB without the end of a line: it goes on in the next row"); xrr_look_page.back(); show();
    go("wide.txt"); CHECK(P.any && text() && li_row(NULL, 0, 0, 300, F.text, F.got, 1) == 13, "Y14 two bytes a letter: it can be read"); xrr_look_page.back(); show();
    go("there"); CHECK(F.word == LI_IS_LINK && !strcmp(F.text, "../sub/b"), "Y15 a link is not followed"); xrr_look_page.back(); show();
    /* anything at all, turned in any way, and it gets shorter meanwhile */
    unsigned s = 3; for (int f = 0; f < 60; f++) { int len = (int)(s >> 8) % 90000; for (int i = 0; i < len; i++) { s = s * 1103515245u + 12345u; b[i] = f % 3 ? (char)(s >> 16) : (char)((s >> 16) % 90 ? 32 + (s >> 16) % 95 : 10); } put("less/one line", b, (size_t)len);
        xrr_look_page.close(); xrr_look_page.open(); settle(); go("one line"); if (P.view == BYTES) { xrr_look_page.push(); settle(); }
        for (int i = 0; i < 60; i++) { s = s * 1103515245u + 12345u; int d = s >> 20 & 1 ? 1 : -1; if (s >> 21 & 3) xrr_look_page.turn(d, s >> 23 & 1); else if (s >> 25 & 3) xrr_look_page.shift_turn(d); else xrr_look_page.push(); if (s >> 27 & 1) xrr_look_page.tick(xrr_now_ms()); if (i == 40 && f % 4 == 0) put("less/one line", b, (size_t)len / 3); if (i % 9 == 0) show(); }
        settle(); show(); if (P.view == FILE_ || P.view == BYTES) xrr_look_page.back(); settle(); }
    CHECK(P.view == LIST, "Y16 60 files of anything, turned in any way");
    while (P.view != START) { xrr_look_page.back(); settle(); }
}
static void page(void)
{
    snprintf(t_root, sizeof t_root, "%s", t_dir);
    xrr_look_page.open(); show(); CHECK(P.view == START && w3[1] && !strcmp(w3[2], "back"), "P1 it begins with the places");
    CHECK(!xrr_look_page.turn(-1, 0) && xrr_look_page.turn(1, 0) && xrr_look_page.turn(1, 0) && xrr_look_page.turn(1, 0) && P.place == 3, "P2 down to the player's files");
    xrr_look_page.push(); show(); settle(); CHECK(P.view == LIST && P.have && L.n > 10 && !strcmp(w3[2], "up"), "P3 its folder");
    go("sub"); CHECK(!strcmp(P.path + strlen(P.path) - 4, "/sub") && L.n == 6, "P4 a folder in it");
    CHECK(xrr_look_page.back() == 1, "back"); settle(); CHECK(!strcmp(P.path, L.path) && !strcmp(li_name(&L, P.cur), "sub"), "P5 up: the cursor is where it was");
    go("big.txt"); CHECK(P.view == FILE_ && !F.binary && text() && P.text.row == 0 && P.text.line == 1 && w3[0] && !strcmp(w3[0], "scroll"), "P6 a text");
    { uint32_t was = 0; int n = 0, ok = 1; calm(); while (xrr_look_page.turn(1, 0)) { calm(); n++; ok &= P.text.row > was && P.text.row <= was + 40 && P.text.line == (int)P.text.row / 40 + 1; was = P.text.row; } CHECK(ok && n > 180 && P.text.bottom == 9000 && !xrr_look_page.turn(1, 0), "P7 row by row to its end: a line of 39 m takes two rows, no line is left out"); /* bottom: the last line is the last row */
      for (n = 0; xrr_look_page.turn(-1, 1); n++) calm(); CHECK(n > 10 && P.text.row == 0 && P.text.line == 1 && F.text[0] == 'a', "P8 and in pages back to the start"); }
    CHECK(xrr_look_page.back() == 1, "back"); show(); CHECK(P.view == LIST && P.have && !strcmp(li_name(&L, P.cur), "big.txt"), "P9 the folder is still there");
    go("bytes.bin"); CHECK(F.binary && !xrr_look_page.turn(1, 0), "P10 bytes: one page"); xrr_look_page.back(); every_byte(); hovered();
    go("link"); CHECK(F.word == LI_IS_LINK, "P11 a link says where it leads"); xrr_look_page.back(); go("pipe"); xrr_look_page.back(); go("empty"); xrr_look_page.back();
    go("odd"); for (int i = 0; i < 8; i++) { xrr_look_page.push(); settle(); xrr_look_page.back(); xrr_look_page.turn(1, 0); } show(); xrr_look_page.back(); settle();
    go("many"); CHECK(xrr_look_page.turn(1, 1) && P.cur == 10, "P12 a quick turn: ten at once"); for (int i = 0; i < 400; i++) xrr_look_page.turn(1, 1); show(); CHECK(P.cur == LI_NAMES - 1 && !xrr_look_page.turn(1, 0), "P13 it stops at the end");
    /* closed and opened again; then the folder is gone */
    xrr_look_page.close(); xrr_look_page.open(); settle(); CHECK(P.view == LIST && P.cur == LI_NAMES - 1, "P14 opened again: where it was left");
    xrr_look_page.close(); rename(in("many"), in("other")); xrr_look_page.open(); settle(); CHECK(L.word == LI_GONE && !w3[1], "P15 the folder is gone: said so"); CHECK(xrr_look_page.back() == 1, "back"); settle(); CHECK(P.view == LIST && !L.word && L.n, "P16 and up works");
    CHECK(xrr_look_page.back() == 1 && P.view == START, "P17 up from the start place: the places"); CHECK(xrr_look_page.back() == 0, "P18 and from there back to the menu");
    /* the live pages */
    while (xrr_look_page.turn(-1, 0)) { } xrr_look_page.push(); show();
    for (int i = 0; i < 260; i++) { xrr_look_page.tick(xrr_now_ms()); if (i % 40 == 0) show(); usleep(10000); } CHECK(P.view == CPU && B.cores >= 1 && B.n >= 2 && B.all[0][B.n - 1] >= 0 && B.all[0][B.n - 1] <= 100 && B.all[MEMORY][0] > 0, "P19 the processor and the memory, once a second"); show();
    { int n = B.n; xrr_look_page.close(); xrr_look_page.open(); settle(); CHECK(P.view == CPU && B.n >= n, "P19b the page was left and opened again: the last minute is still there (test15: it was empty)"); }
    xrr_look_page.back(); xrr_look_page.turn(1, 0); xrr_look_page.push(); settle(); CHECK(P.view == MEM && P.have && (shot("li-mem"), 1) && li_kb(li_live(&F, LV_OWN), "Sum:") == 9516 && li_kb(li_live(&F, LV_OWN), "Fixed:") == 7216, "P20 the memory, and the mods alone"); SET(t_own, 0); P.live = 0; for (int i = 0; i < 40; i++) { xrr_look_page.tick(xrr_now_ms()); usleep(5000); } show(); CHECK(P.have && !li_live(&F, LV_OWN)[0], "P20b not measured: no row for it"); SET(t_own, 9516); xrr_look_page.back();
    /* a stick that is not there */
    xrr_look_page.turn(1, 0); xrr_look_page.push(); settle(); CHECK(P.view == LIST && L.word == LI_GONE, "P21 no sticks: said so"); xrr_look_page.back(); CHECK(P.view == START, "back to the places");
    /* the sockets: the firmware has four folders, the player two sockets */
    snprintf(t_media, sizeof t_media, "%s/media", t_dir); mkdir(t_media, 0700);
    { char c[400]; for (int i = 1; i <= 4; i++) { snprintf(c, sizeof c, "%s/usb%d", t_media, i); mkdir(c, 0700); } snprintf(c, sizeof c, "%s/usb1/A", t_media); mkdir(c, 0700); strcat(c, "/x"); mkdir(c, 0700); snprintf(c, sizeof c, "%s/usb2/left", t_media); mkdir(c, 0700); }
    xrr_look_page.push(); settle(); CHECK(P.view == LIST && L.n == 2 && !strcmp(li_name(&L, 0), "usb1") && !strcmp(li_name(&L, 1), "usb2") && L.nst == 2 && L.st[0].size == 1 && L.st[1].size == 0, "U1 USB 1 with a stick, USB 2 without: a folder left behind is none, 3 and 4 are not there");
    go("usb1"); CHECK(has_l("A"), "U2 into it"); xrr_look_page.back(); settle(); CHECK(L.n == 2 && !strcmp(li_name(&L, P.cur), "usb1"), "U3 and up again: still two");
    { char c[400]; snprintf(c, sizeof c, "%s/usb4/B", t_media); mkdir(c, 0700); strcat(c, "/x"); mkdir(c, 0700); xrr_look_page.turn(1, 0); for (int i = 0; i < 250; i++) { xrr_look_page.tick(xrr_now_ms()); usleep(10000); } show();
      CHECK(L.n == 3 && !strcmp(li_name(&L, 2), "usb4") && P.cur == 1, "U4 one in a further place comes by itself, the cursor stays"); }
    xrr_look_page.back(); CHECK(P.view == START, "back to the places"); snprintf(t_media, sizeof t_media, "/nowhere");
    /* what a file is */
    parts(); kinds(); is_text(); less();
    /* a path that gets too long */
    P.view = LIST; P.have = 1; L.word = 0; memset(P.path, 'q', sizeof P.path - 5); P.path[0] = '/'; P.path[sizeof P.path - 5] = 0; P.base = 1; L.n = 1; L.name[0] = 1; L.text[0] = LT_DIR; strcpy(L.text + 1, "longer"); P.cur = 0;
    CHECK(xrr_look_page.push() && L.word == LI_TOO_DEEP && strlen(P.path) == sizeof P.path - 5, "P22 too deep: said so"); show(); P.view = START; P.base = 0; xrr_look_page.close();
}
/* 25 December: "instead of terminal, I just want like file browser ... now there's nothing". The same page, that begins with the sticks */
static int fb_push(void) { int r = xrr_files_page.push(); settle(); return r; }
static const char *fb_at(void) { return P.view == START ? xrr_files_page.row() : P.view == LIST && P.have && !L.word && P.cur < L.n ? P.cur < 0 ? ".." : li_name(&L, P.cur) : ""; }
static void browser(void)
{
    char c[500]; snprintf(t_media, sizeof t_media, "%s/sticks", t_dir); mkdir(t_media, 0700);
    snprintf(c, sizeof c, "%s/usb1", t_media); mkdir(c, 0700); strcat(c, "/sda1"); mkdir(c, 0700); strcat(c, "/Music"); mkdir(c, 0700); snprintf(c, sizeof c, "%s/usb2", t_media); mkdir(c, 0700);
    put("sticks/usb1/sda1/notes.txt", "a line of it\nand one more\n", 26); put("sticks/usb1/sda1/Music/one.bin", "\0\1\2", 3);
    xrr_files_page.open(); show(); CHECK(g_files && P.view == START && !strcmp(fb_at(), "USB 1") && w3[1] && !strcmp(w3[1], "open"), "FB1 the first picture: the places, on USB 1"); shot("fb-start");
    CHECK(!xrr_files_page.turn(-1, 0) && xrr_files_page.turn(1, 0) && !strcmp(fb_at(), "USB 2") && xrr_files_page.turn(1, 0) && !strcmp(fb_at(), "The player") && xrr_files_page.turn(1, 0) && !strcmp(fb_at(), "ExtendRR files") && !xrr_files_page.turn(1, 0), "FB2 USB 1, USB 2, the player, ExtendRR files, and no more");
    xrr_files_page.close(); xrr_files_page.open(); show(); CHECK(P.view == START && !strcmp(fb_at(), "ExtendRR files"), "FB3 closed and opened again: on the same line");
    while (xrr_files_page.turn(-1, 0)) { } fb_push(); if (!P.have || !P.base) settle(); settle();
    CHECK(P.view == LIST && P.have && L.n == 2 && !strcmp(li_name(&L, 0), "Music") && !strcmp(li_name(&L, 1), "notes.txt") && L.st[1].size == 26, "FB6 PUSH: the stick's own folders and files, with their sizes, not the folder that the player has it in"); shot("fb-list");
    CHECK(xrr_files_page.turn(1, 0) && fb_push() == 1 && P.view == FILE_ && !F.binary && F.got == 26 && F.mtime, "FB7 a text file: it can be read, with its size and its date"); shot("fb-text");
    /* the other page has been open in between */
    xrr_files_page.close(); xrr_look_page.open(); settle(); CHECK(!g_files && P.view == START, "FB8 Look inside begins where it was left, not here"); xrr_look_page.push(); settle(); xrr_look_page.back(); xrr_look_page.close();
    xrr_files_page.open(); settle(); CHECK(P.view == FILE_ && F.got == 26, "FB9 and this page where it was"); xrr_files_page.back(); settle(); CHECK(P.view == LIST && L.n == 2 && !strcmp(fb_at(), "notes.txt"), "FB10 BACK: its folder, on the file");
    xrr_files_page.turn(-1, 0); fb_push(); CHECK(L.n == 1 && !strcmp(fb_at(), "one.bin"), "FB11 a folder in it"); xrr_files_page.back(); settle(); CHECK(!strcmp(fb_at(), "Music"), "FB12 BACK goes up, on the folder it was in");
    CHECK(xrr_files_page.back() == 1 && P.view == START && !strcmp(fb_at(), "USB 1") && xrr_files_page.back() == 0, "FB13 BACK: the places; BACK: the menu");
    /* no stick; then one comes */
    xrr_files_page.turn(1, 0); fb_push(); CHECK(P.view == LIST && no_stick() == 2 && !w3[1], "FB14 USB 2 is empty: it says so"); shot("fb-none");
    snprintf(c, sizeof c, "%s/usb2/sdb1", t_media); mkdir(c, 0700); put("sticks/usb2/sdb1/here.txt", "x\n", 2);
    for (int i = 0; i < 300 && (no_stick() || !P.have); i++) { xrr_files_page.tick(xrr_now_ms()); usleep(10000); } settle(); CHECK(P.view == LIST && L.n == 1 && !strcmp(fb_at(), "here.txt"), "FB15 one is put in: it opens by itself");
    /* and out, while a folder of it is open */
    fb_push(); xrr_files_page.back(); settle(); snprintf(c, sizeof c, "%s/usb2/sdb1/here.txt", t_media); unlink(c); *strrchr(c, '/') = 0; rmdir(c); xrr_files_page.close(); xrr_files_page.open(); settle(); CHECK(no_stick() == 2, "FB16 it is taken out: it says so"); CHECK(xrr_files_page.back() == 1 && P.view == START, "FB17 BACK: the places, at once");
    xrr_files_page.close(); xrr_look_page.open(); P.view = START; xrr_look_page.close(); snprintf(t_media, sizeof t_media, "/nowhere");
}
static void numbers(void)
{
    struct li_cpu a, b;
    CHECK(li_cpu("cpu  1 2 3\ncpu0 100 0 100 700 100 0 0 0\ncpu1 5 5\n", 0, &a) && a.all == 1000 && a.busy == 200, "N1 a core");
    CHECK(li_cpu("cpu  1 2 3\ncpu0 200 0 100 800 100 0 0 0", 0, &b) && li_percent(&a, &b) == 50, "N2 half busy");
    CHECK(li_percent(&b, &a) == -1 && li_percent(&a, &a) == -1 && !li_cpu("cpu  1 2 3\n", 0, &a) && !li_cpu("", 1, &a) && !li_cpu("\ncpu0 ", 0, &a) && !li_cpu("x", 12, &a), "N3 nothing to say");
    CHECK(li_kb("SwapCached: 9 kB\nCached:   1234 kB\n", "Cached:") == 1234 && !li_kb("a", "b:") && !li_kb("b: x", "b:"), "N4 a line by its name");
    for (uint32_t t = 0; t < 4294000000u; t += 7919 * 86399u / 4) { char me[40], c[40]; struct tm tm; time_t w = (time_t)t; gmtime_r(&w, &tm); strftime(c, sizeof c, "%Y-%m-%d %H:%M", &tm); li_date(t, me, sizeof me); CHECK(!strcmp(me, c), "N5 a date"); }
    { char me[40]; li_date(1709208000u, me, sizeof me); CHECK(!strcmp(me, "2024-02-29 12:00"), "N6 the odd day"); }
}

int main(void)
{
    snprintf(t_dir, sizeof t_dir, "/tmp/li_test_%d", (int)getpid()); mkdir(t_dir, 0700);
    { char real[PATH_MAX]; if (realpath(t_dir, real)) snprintf(t_dir, sizeof t_dir, "%s", real); }
    numbers(); files(); folders(); slow(); page(); browser();
    CHECK(!GET(t_writes), "Z1 every file was opened to read, without waiting, and no link was followed");
    CHECK(!strstr(t_log, "track ") && !strstr(t_log, "text.txt"), "Z2 no name in the log");
    { char c[300]; snprintf(c, sizeof c, "rm -rf '%s'", t_dir); if (system(c)) fails++; }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return !!fails;
}
