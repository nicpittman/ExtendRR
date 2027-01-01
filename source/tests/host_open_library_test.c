/* host_open_library_test.c -- ExtendRR: Open Library (src/mods/open_library) with a made-up player.
 *   from source/: HOST_ONLY=1 HOST_TESTS="open_library" sh tools/test_host.sh
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All sound is made here: tones whose band and level are known, a beat that changes its speed, noise. Names are made up. The waveform is compared with
 * what the sound has; the tags with what was written; the analysis file with every byte of it damaged once; then the whole thing: a deck that loads, a
 * deck that needs the stick, a song taken away in the middle, a stick that is full or gone, the setting switched while it works. What it proves is logic,
 * not sound: nothing here ran on a player.
 */
/* Words that threads share on purpose are volatile (tools/test_host.sh, tsan-distinguish-volatile) */
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
#include "../src/mods/stems/sha256.h"            /* before host.h: it counts in 32 bits */
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../third_party/dr_libs/dr_flac.h"
#include "host.h"
#include "../src/platform/decks.h"
#include "../src/platform/media.h"
#include "../src/platform/peek.h"
#include "../src/platform/stockui.h"
#include "../src/mods/decks/xd_int.h"
#include "../src/mods/keep/keep.h"

/* ---- the platform ---- */
static volatile int t_open_n, t_reads, t_slow, t_pull, t_needs, t_mods = 1, t_on = 1, t_state[2] = { 1, 1 }, t_kind = 2, t_rec, t_threads, t_alone, t_stick = 1;
static char t_dir[300], t_deck[2][512]; static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
static int t_openf(const char *p, int f) { int fd = (open)(p, f); if (fd >= 0) __atomic_add_fetch(&t_open_n, 1, __ATOMIC_SEQ_CST); return fd; }
static int t_closef(int fd) { __atomic_sub_fetch(&t_open_n, 1, __ATOMIC_SEQ_CST); return (close)(fd); }
static ssize_t t_preadf(int fd, void *b, size_t n, off_t at) { __atomic_add_fetch(&t_reads, 1, __ATOMIC_SEQ_CST); if (t_slow) usleep((unsigned)t_slow * 1000); if (t_pull) { errno = EIO; return -1; } return (pread)(fd, b, n, at); }
/* the kernel's stat64 as media.c calls it. t_mount: what is in USB1 and USB2: nothing; its folder, but it is not mounted yet; mounted, and it does not answer; mounted */
enum { M_OUT, M_FOLDER, M_SILENT, M_IN };
static volatile int t_mount[2] = { M_IN, M_OUT };
static long t_stat64(const char *p, void *to)
{
    struct { uint64_t dev; uint8_t a[4]; unsigned ino32, mode, nlink, uid, gid; uint64_t rdev; uint8_t b[4]; int64_t size; unsigned blksize; uint64_t blocks; unsigned t[6]; uint64_t ino; } k; memset(&k, 0, sizeof k);
    const size_t m = strlen(t_dir); struct stat s; int usb = !strncmp(p, t_dir, m) && !strncmp(p + m, "/usb", 4) && p[m + 5] == '/' ? p[m + 4] - '0' : 0; const char *in = usb ? p + m + 6 : "", *rest = strchr(in, '/');
    if (usb && !strncmp(in, "sd", 2)) {
        const int is = t_mount[usb - 1], root = !rest || !rest[1];
        if (is == M_OUT || (is == M_FOLDER && !root)) { errno = ENOENT; return -1; }
        if (is == M_SILENT && !root) { errno = EIO; return -1; }
        k.dev = is == M_FOLDER ? 1 : 100 + (uint64_t)usb;
    } else k.dev = 1;
    if (stat(p, &s)) return -1;
    k.mode = s.st_mode; k.size = s.st_size; k.t[2] = (unsigned)s.st_mtime; k.ino = s.st_ino; memcpy(to, &k, sizeof k);
    return 0;
}
int xrr_cfg_on(const char *k, int d) { return strcmp(k, "open_library") || t_on < 0 ? d : t_on; }      /* t_on -1: no such line, the default of the code */
static volatile int t_range; int xrr_cfg(const char *k, char *o, size_t n) { static const char *const V[] = { "100-200", "80-160", "70-140", "60-120", "nonsense" }; if (strcmp(k, "grid_bpm_range")) return 0; snprintf(o, n, "%s", V[t_range]); return 1; }
int xrr_mods_on(void) { return t_mods; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; __atomic_add_fetch(&t_threads, 1, __ATOMIC_SEQ_CST); }
int xrr_thread_io_low(void) { return 0; } void xrr_thread_background(const char *w) { (void)w; }
int xrr_browse_loads(void) { return 0; }
void xd_real_deck(int d, struct xd_real *o) { memset(o, 0, sizeof *o); o->needs = d == 0 && t_needs; }
int xrr_keep_state(int d) { (void)d; return t_alone ? KEEP_ALONE : 0; }
int xd_count(void) { return 0; } int xd_get(int x, struct xd_info *o) { (void)x; (void)o; return -1; } int xd_mp3_known(void) { return 0; }
int rrp_stock_records(void) { return t_rec; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = (uint32_t)t_state[d]; *kind = t_kind; *id = 1; return 0; }
int rrp_deck_path(int d, char *o, size_t n) { pthread_mutex_lock(&t_mx); snprintf(o, n, "%s", t_deck[d]); pthread_mutex_unlock(&t_mx); return o[0] == '/' ? 0 : -1; }
static char t_xrr[340];                          /* the stick with ExtendRR.txt */
int savelog_stick(char *where, size_t n) { if (!t_stick) return -1; pthread_mutex_lock(&t_mx); snprintf(where, n, "%s", t_xrr); pthread_mutex_unlock(&t_mx); return (open)(where, O_RDONLY | O_DIRECTORY); }
volatile unsigned ls_held;
#undef syscall
#undef uint32_t                                  /* the kernel's layout has real ones */
#define syscall(n, p, k) t_stat64(p, k)
#include "../src/platform/media.c"
#define uint32_t uintptr_t
#undef syscall
#define syscall(...) (-1L)

#define open(p, f) t_openf(p, f)
#define close(f) t_closef(f)
#define pread(f, b, n, a) t_preadf(f, b, n, a)
#include "../src/mods/listen/ls_file.c"
#undef be32
#undef open
#undef close
#undef pread
#include "host_aac.h"
#include "../src/mods/listen/ls_dec.c"
#undef be32
#undef MP3
#undef FLAC
#undef PCM
#undef AAC
#define le32 tags_le32
#define flac tags_flac
#include "../src/mods/open_library/ol_tags.c"
#undef be32
#undef le32
#undef flac
#include "../src/mods/open_library/ol_bands.c"
#undef PART
#undef HEAD
#define OL_FILES 12
#define GOES_MS 1500
#include "../src/mods/open_library/ol_side.c"
#define OL_KEEP_MS 700
#undef GET
#undef PUT
#include "../src/mods/open_library/open_library.c"

/* ---- made-up sound ---- */
#define PI 3.14159265358979
static void w32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void b32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i)); }
static const char *in(const char *dir, const char *name) { static char p[4][700]; static int k; k = (k + 1) & 3; snprintf(p[k], sizeof p[0], "%s/%s", dir, name); return p[k]; }
static void put_file(const char *path, const void *a, size_t n, const void *b, size_t m) { FILE *f = fopen(path, "wb"); fwrite(a, 1, n, f); if (m) fwrite(b, 1, m, f); fclose(f); }
static void wav(const char *path, const int16_t *x, uint32_t frames, uint32_t rate, const void *more, uint32_t extra)     /* more: chunks before the sound */
{
    uint8_t h[36], d[8]; memcpy(h, "RIFF", 4); w32(h + 4, 36 + extra + frames * 4); memcpy(h + 8, "WAVEfmt ", 8); w32(h + 16, 16); w32(h + 20, 1 | 2 << 16);
    w32(h + 24, rate); w32(h + 28, rate * 4); w32(h + 32, 4 | 16 << 16); memcpy(d, "data", 4); w32(d + 4, frames * 4);
    FILE *f = fopen(path, "wb"); fwrite(h, 1, 36, f); if (extra) fwrite(more, 1, extra, f); fwrite(d, 1, 8, f); fwrite(x, 4, frames, f); fclose(f);
}
static int16_t *tone(double hz, double level, uint32_t frames, double rate, int against)      /* against: the right side is the left one turned round */
{
    int16_t *x = malloc(frames * 4);
    for (uint32_t i = 0; i < frames; i++) { const int v = (int)lrint(32767 * level * sin(2 * PI * hz * (double)i / rate)); x[2 * i] = (int16_t)v; x[2 * i + 1] = (int16_t)(against ? -v : v); }
    return x;
}

/* ---- the three bands ---- */
static void mean(const struct ol_bands *b, uint32_t from, uint32_t to, double m[3]) { for (int k = 0; k < 3; k++) { m[k] = 0; for (uint32_t i = from; i < to; i++) m[k] += b->b[3 * i + (uint32_t)k]; m[k] /= (double)(to - from); } }
static void t_bands(void)
{
    static const struct { double hz; int band; } T[] = { { 50, 0 }, { 80, 0 }, { 630, 1 }, { 700, 1 }, { 6000, 2 }, { 12000, 2 } }; int bad = 0; char msg[200];
    for (int r = 0; r < 2; r++) for (unsigned i = 0; i < sizeof T / sizeof *T; i++) for (int against = 0; against < 2; against++) {
        const uint32_t rate = r ? 48000 : 44100; int16_t *x = tone(T[i].hz, 0.5, rate * 2, rate, against); struct ol_bands b; double m[3];
        CHECK(!ol_bands_open(&b, rate), "it opens");
        for (uint32_t at = 0; at < rate * 2; ) { const uint32_t n = rate * 2 - at < 777 ? rate * 2 - at : 777; if (ol_bands_add(&b, x + 2 * at, (int)n)) bad++; at += n; }
        ol_bands_end(&b); mean(&b, 100, 290, m);
        const double own = m[T[i].band], next = fmax(m[(T[i].band + 1) % 3], m[(T[i].band + 2) % 3]);
        if (b.n != 300 || own < 100 || own > 134 || next > own * 0.45) { bad++; printf("     %g Hz at %u: %g %g %g, %u columns\n", T[i].hz, (unsigned)rate, m[0], m[1], m[2], (unsigned)b.n); }
        ol_bands_free(&b); free(x);
    }
    CHECK(!bad, "a tone of half the level: 127 +- 25 in its own band, under half of that in the others, both rates, also with the two sides against each other");

    /* a beat that gets faster, from 90 to 150 BPM, over a level that changes: every kick is where it was put */
    const uint32_t all = 44100 * 40; int16_t *x = calloc(all, 4); double t = 0.5; uint32_t at[200]; int n = 0; unsigned rnd = 5; struct ol_bands b;
    while (t < 39 && n < 200) {
        at[n] = (uint32_t)(t * 44100); const double lev = 0.3 + 0.6 * (n % 4 == 0);
        for (uint32_t i = 0; i < 4000 && at[n] + i < all; i++) { const int v = (int)(32767 * lev * exp(-(double)i / 900) * sin(2 * PI * 60 * i / 44100.0)); x[2 * (at[n] + i)] = x[2 * (at[n] + i) + 1] = (int16_t)v; }
        n++; t += 60.0 / (90 + 60 * t / 40);
    }
    for (uint32_t i = 0; i < all; i++) { rnd = rnd * 1103515245u + 12345u; x[2 * i] = (int16_t)(x[2 * i] + (int)(rnd >> 16 & 255) - 128); }        /* a room is never quite silent */
    ol_bands_open(&b, 44100); ol_bands_add(&b, x, (int)all); ol_bands_end(&b);
    int worst = 0, missed = 0;
    for (int i = 0; i < n; i++) {                /* the first column after it that is well over what was before */
        const uint32_t c = at[i] / 294; uint32_t k = c; while (k < c + 12 && b.b[3 * k] < 25) k++;
        if (k == c + 12) missed++; else if ((int)(k - c) > worst) worst = (int)(k - c);
    }
    snprintf(msg, sizeof msg, "%d kicks from 90 to 150 BPM: each one in the low band within %d columns of its place (%d missed)", n, worst, missed);
    CHECK(n > 60 && !missed && worst <= 1, msg);
    ol_bands_free(&b);

    memset(x, 0, all * 4); ol_bands_open(&b, 44100); ol_bands_add(&b, x, (int)all); int sum = 0; for (uint32_t i = 0; i < b.n * 3; i++) sum += b.b[i];
    CHECK(b.n == 6000 && !sum, "silence is nothing"); ol_bands_free(&b);
    for (uint32_t i = 0; i < 2 * all; i++) { rnd = rnd * 1103515245u + 12345u; x[i] = rnd >> 20 & 1 ? 32767 : -32768; }
    ol_bands_open(&b, 44100); const long t0 = xrr_now_ms(); ol_bands_add(&b, x, (int)all); const long took = xrr_now_ms() - t0; uint32_t lo = 255; for (uint32_t i = 30; i < b.n; i++) if (b.b[3 * i + 2] < lo) lo = b.b[3 * i + 2];
    snprintf(msg, sizeof msg, "the loudest noise there is stays in its range (%u of 255 at least; 40 s of sound in %ld ms here)", (unsigned)lo, took);
    CHECK(lo > 150, msg); ol_bands_free(&b);
    CHECK(ol_bands_open(&b, 32000) && ol_bands_open(&b, 96000), "other rates are refused");
    ol_bands_open(&b, 44100); int rc = 0; memset(x, 0, all * 4); for (int i = 0; i < 95 && !rc; i++) rc = ol_bands_add(&b, x, (int)all);
    CHECK(rc == 1 && b.n >= OL_MOST_S * OL_PER_S && b.n < OL_MOST_S * OL_PER_S + 6001, "longer than an hour: it says so and stops"); ol_bands_free(&b);
    free(x);
}

/* ---- title and artist ---- */
static uint8_t t_buf[70000]; static size_t t_n;
static void add(const void *p, size_t n) { memcpy(t_buf + t_n, p, n); t_n += n; }
static void adds(const char *s) { add(s, strlen(s)); }
static void frame(int ver, const char *id, int enc, const void *p, size_t n, int flags)
{
    uint8_t h[10] = { 0 }; const uint32_t len = (uint32_t)n + 1;
    if (ver == 2) { memcpy(h, id, 3); h[3] = (uint8_t)(len >> 16); h[4] = (uint8_t)(len >> 8); h[5] = (uint8_t)len; add(h, 6); }
    else { memcpy(h, id, 4); if (ver == 4) { h[4] = len >> 21 & 127; h[5] = len >> 14 & 127; h[6] = len >> 7 & 127; h[7] = len & 127; } else b32(h + 4, len); h[9] = (uint8_t)flags; add(h, 10); }
    h[0] = (uint8_t)enc; add(h, 1); add(p, n);
}
static void head(int ver, int flags) { uint8_t h[10] = { 'I', 'D', '3', (uint8_t)ver, 0, (uint8_t)flags, 0, 0, 0, 0 }; t_n = 0; add(h, 10); }
static void done(void) { static const uint8_t pad[64] = { 0 }; add(pad, 64); const uint32_t n = (uint32_t)t_n - 10; t_buf[6] = n >> 21 & 127; t_buf[7] = n >> 14 & 127; t_buf[8] = n >> 7 & 127; t_buf[9] = n & 127; }
static int go(void) { return 1; }
static struct ol_tags t_tag; static int t_len = 4096;
static int tags_are(const char *title, const char *artist)
{
    static const uint8_t rest[4096] = { 0 }; struct ls_file f; const char *p = in(t_dir, "tag.bin");
    put_file(p, t_buf, t_n, rest, (size_t)t_len);
    if (ls_file_open(&f, p, go)) return 0;
    ol_tags_read(&f, &t_tag); ls_file_close(&f);
    const int ok = !strcmp(t_tag.title, title) && !strcmp(t_tag.artist, artist);
    if (!ok) printf("     got \"%s\" / \"%s\"\n", t_tag.title, t_tag.artist);
    return ok;
}
static void t_tags(void)
{
    static const uint8_t U16[] = { 0xff, 0xfe, 'M', 0, 0xfc, 0, 0x3d, 0xd8, 0x00, 0xde }, U16B[] = { 0, 'B', 0x20, 0x26 }; static uint8_t cover[40000];
    memset(cover, 0xff, sizeof cover);
    head(3, 0); frame(3, "APIC", 0, cover, sizeof cover, 0); frame(3, "TIT2", 1, U16, sizeof U16, 0); frame(3, "TPE1", 0, "Made \xdcp", 7, 0); done();
    CHECK(tags_are("M\xc3\xbc\xf0\x9f\x98\x80", "Made \xc3\x9cp"), "ID3v2.3: UTF-16 with a letter outside the first plane, and Latin-1, behind a cover");
    head(4, 0); frame(4, "TPE1", 3, "  Dash\nTwo\0Three", 16, 0); frame(4, "TIT2", 2, U16B, sizeof U16B, 0); done();
    CHECK(tags_are("B\xe2\x80\xa6", "Dash Two"), "ID3v2.4: UTF-8 and UTF-16BE, spaces at the ends and a new line are taken out, the first of two names counts");
    head(2, 0); frame(2, "TT2", 0, "Old", 3, 0); frame(2, "TP1", 0, "Older", 5, 0); done(); CHECK(tags_are("Old", "Older"), "ID3v2.2");
    { static const uint8_t U[] = { 0xff, 0x00, 0xfe, 'S', 0, 0x00, 0 }; uint8_t h[10] = { 'T', 'I', 'T', '2', 0, 0, 0, 7, 0, 0 }; (void)U;       /* the length is the one before the zero was put in */
      head(3, 128); add(h, 10); uint8_t e = 1; add(&e, 1); add(U, 7); frame(3, "TPE1", 0, "Un", 2, 0); done(); CHECK(tags_are("S", "Un"), "ID3v2.3 with zeros put in after 0xff"); }
    head(3, 0); frame(3, "TIT2", 0, "locked", 6, 0x40); frame(3, "TPE1", 0, "Open", 4, 0); done(); CHECK(tags_are("", "Open"), "a locked frame is passed over");
    { t_n = 0; uint8_t v[128] = { 'T', 'A', 'G' }; memcpy(v + 3, "First", 5); memcpy(v + 33, "Second   ", 9); static const uint8_t z[4000]; add(z, 4000); add(v, 128); t_len = 0; CHECK(tags_are("First", "Second"), "ID3v1 at the end"); t_len = 4096; }
    { t_n = 0; adds("fLaC"); uint8_t b[4] = { 0, 0, 0, 34 }, z[34] = { 0 }, l[4]; add(b, 4); add(z, 34); const char *C[] = { "ENCODER=x", "Title=Wide \xc3\xa9", "ARTIST=One", "ARTIST=Two" };
      uint32_t n = 8 + 3; for (int i = 0; i < 4; i++) n += 4 + (uint32_t)strlen(C[i]);
      b[0] = 0x84; b[1] = 0; b[2] = (uint8_t)(n >> 8); b[3] = (uint8_t)n; add(b, 4); w32(l, 3); add(l, 4); adds("me!"); w32(l, 4); add(l, 4); for (int i = 0; i < 4; i++) { w32(l, (uint32_t)strlen(C[i])); add(l, 4); adds(C[i]); }
      CHECK(tags_are("Wide \xc3\xa9", "One"), "FLAC's comments, in any case of letters"); }
    { /* .m4a: ftyp, the sound with a length of 64 bits, moov / udta / meta / ilst */
      uint8_t h[16]; t_n = 0; b32(h, 16); memcpy(h + 4, "ftypM4A ", 8); b32(h + 12, 0); add(h, 16); b32(h, 1); memcpy(h + 4, "mdat", 4); b32(h + 8, 0); b32(h + 12, 116); add(h, 16); add(cover, 100);
      const char *T = "Name", *A = "Who"; const uint32_t d1 = 16 + 4, d2 = 16 + 3, il = 8 + 8 + d1 + 8 + d2, me = 12 + il, ud = 8 + me, mo = 8 + ud;
      const struct { uint32_t n; const char *id; } B[] = { { mo, "moov" }, { ud, "udta" }, { me, "meta" }, { il, "ilst" } };
      for (int i = 0; i < 4; i++) { b32(h, B[i].n); memcpy(h + 4, B[i].id, 4); add(h, 8); if (i == 2) { b32(h, 0); add(h, 4); } }
      for (int i = 0; i < 2; i++) { const uint32_t d = i ? d2 : d1; b32(h, 8 + d); memcpy(h + 4, i ? "\251ART" : "\251nam", 4); add(h, 8); b32(h, d); memcpy(h + 4, "data", 4); b32(h + 8, 1); b32(h + 12, 0); add(h, 16); adds(i ? A : T); }
      CHECK(tags_are("Name", "Who"), ".m4a, behind a sound whose length has 64 bits"); }
    { t_n = 0; uint8_t h[8]; adds("RIFF\0\0\0"); t_n = 4; w32(h, 5000); add(h, 4); adds("WAVE"); adds("LIST"); w32(h, 4 + 8 + 4 + 8 + 6); add(h, 4); adds("INFO"); adds("INAM"); w32(h, 3); add(h, 4); adds("Lis"); t_buf[t_n++] = 0; adds("IART"); w32(h, 6); add(h, 4); adds("Listed");
      CHECK(tags_are("Lis", "Listed"), "a WAV's own list"); }
    { t_n = 0; uint8_t h[4]; adds("FORM"); b32(h, 5000); add(h, 4); adds("AIFF"); adds("NAME"); b32(h, 5); add(h, 4); adds("Aiffy"); t_buf[t_n++] = 0; adds("AUTH"); b32(h, 2); add(h, 4); adds("Me"); CHECK(tags_are("Aiffy", "Me"), "an AIFF's own names"); }
    /* and damaged: every kind, cut and with wrong bytes */
    unsigned r = 11; int whole = 0;
#define RND (r = r * 1103515245u + 12345u, r >> 8)
    for (int i = 0; i < 6000; i++) {
        t_len = (int)(RND % 3000) + 1024; const size_t was = t_n;
        switch (i % 5) {
        case 0: head(3 + (int)(RND % 2), (int)(RND % 4) * 64); frame(3, "TIT2", (int)(RND % 5), "Abcdefgh", 8, 0); frame(3, "TPE1", 1, U16, sizeof U16, 0); done(); break;
        case 1: t_n = 0; adds("fLaC"); { uint8_t b[12] = { 0x84, 0, 0, 40 }; add(b, 4); w32(b, 2); add(b, 4); adds("me"); w32(b, 2); add(b, 4); w32(b, 9); add(b, 4); adds("TITLE=abc"); } break;
        case 2: t_n = 0; adds("RIFFaaaaWAVELIST"); { uint8_t b[4]; w32(b, 30); add(b, 4); } adds("INFOINAM"); { uint8_t b[4]; w32(b, 4); add(b, 4); } adds("abcd"); break;
        case 3: { uint8_t h[8]; t_n = 0; b32(h, 12); add(h, 4); adds("ftypM4A "); const char *I[] = { "moov", "udta", "meta" }; for (int k = 0; k < 3; k++) { b32(h, (uint32_t)(300 - 8 * k)); add(h, 4); adds(I[k]); } } break;
        default: t_n = was; }
        for (int k = (int)(RND % 6); k > 0; k--) t_buf[RND % t_n] = (uint8_t)RND;
        static const uint8_t rest[8192]; struct ls_file f; const char *p = in(t_dir, "tag.bin"); put_file(p, t_buf, t_n, rest, (size_t)t_len);
        if (ls_file_open(&f, p, go)) continue;
        ol_tags_read(&f, &t_tag); ls_file_close(&f);
        whole += t_tag.title[0] != 0; if (strlen(t_tag.title) >= OL_TEXT || strlen(t_tag.artist) >= OL_TEXT) CHECK(0, "a text that is too long");
    }
    char msg[120]; snprintf(msg, sizeof msg, "6000 damaged ones (%d still say a title): no read outside, no end missed, nothing stays open", whole); CHECK(!t_open_n, msg);
}

/* ---- our analysis file ---- */
static int files(const char *dir) { int n = 0; DIR *d = opendir(dir); if (!d) return -1; for (struct dirent *e; (e = readdir(d)); ) n += e->d_name[0] != '.'; closedir(d); return n; }
static void t_side(void)
{
    uint8_t print[OL_PRINT], other[OL_PRINT], x[900]; struct ol_song sg, sx = { x, 300, 2000, 0, { 0 } }; for (int i = 0; i < OL_PRINT; i++) { print[i] = (uint8_t)(i * 7); other[i] = (uint8_t)(i * 7); } other[31] ^= 1; for (int i = 0; i < 900; i++) x[i] = (uint8_t)(i * 13);
    int root = (open)(t_xrr, O_RDONLY | O_DIRECTORY); char name[40], path[800]; name_of(name, print, ".xol"); snprintf(path, sizeof path, "%s/" OL_FOLDER "/%s", t_xrr, name);
    CHECK(ol_side_read(root, print, &sg) && !sg.bands, "no folder yet: there is none");
    CHECK(ol_side_save(root, print, &sx) == OL_SAVED && !ol_side_read(root, print, &sg) && sg.count == 300 && !memcmp(sg.bands, x, 900), "what was kept is read again"); free(sg.bands);
    CHECK(files(in(t_xrr, OL_FOLDER)) == 1, "one file, and nothing half written beside it");
    CHECK(ol_side_read(root, other, &sg), "a song that differs in one place has none: stale analysis cannot appear");
    FILE *f = fopen(path, "rb"); static uint8_t b[4096]; const size_t len = fread(b, 1, sizeof b, f); fclose(f); int taken = 0;
    CHECK(len == 64 + 12 + 8 + 900 + 32 && !memcmp(b, "ExtRROL1", 8) && !memcmp(b + 64, "BAND", 4), "it looks as its description says");
    for (size_t i = 0; i < len; i++) { b[i] ^= 0x10; put_file(path, b, len, NULL, 0); b[i] ^= 0x10; if (!ol_side_read(root, print, &sg)) { taken++; free(sg.bands); } }
    CHECK(!taken, "each byte of it damaged once: never taken");
    for (size_t i = 0; i < len; i += 7) { put_file(path, b, i, NULL, 0); if (!ol_side_read(root, print, &sg)) { taken++; free(sg.bands); } }
    CHECK(!taken, "cut off anywhere: never taken");
    { uint8_t c[4096]; const uint32_t extra = 12 + 5, m = (uint32_t)len + extra; memcpy(c, b, 64); memcpy(c + 64, "GRID\2\4\0\0\5\0\0\0hello", 17); memcpy(c + 81, b + 64, len - 64); w32(c + 8, m); w32(c + 12, 2); stm_sha(c, m - 32, c + m - 32);
      put_file(path, c, m, NULL, 0); CHECK(!ol_side_read(root, print, &sg) && sg.count == 300 && !memcmp(sg.bands, x, 900), "a part from a later version is passed over"); free(sg.bands);
      w32(c + 64 + 8, 0xfffffff0u); stm_sha(c, m - 32, c + m - 32); put_file(path, c, m, NULL, 0); CHECK(ol_side_read(root, print, &sg), "a part that is longer than the file, with a right sum: not taken"); }
    CHECK(ol_side_save(root, print, &sx) == OL_SAVED && !ol_side_read(root, print, &sg), "a damaged one is replaced"); free(sg.bands);
    sx.has_grid = 1; sx.grid = (struct grid_new){ GN_SURE, 1234.567, 344.827586, 420.5, 6, 8, 1 };
    CHECK(ol_side_save(root, print, &sx) == OL_SAVED && !ol_side_read(root, print, &sg) && sg.has_grid && sg.grid.sure == GN_SURE && fabs(sg.grid.first - 1234.567) < .0006 && fabs(sg.grid.beat - 344.827586) < 1e-6 && fabs(sg.grid.next - 420.5) < 1e-5 && sg.grid.one == 6 && sg.grid.of == 8 && sg.grid.strong == 1 && sg.ms == 2000 && !memcmp(sg.bands, x, 900), "and with a beat grid: the same one, 0.002 ms an hour"); free(sg.bands);
    f = fopen(path, "rb"); const size_t glen = fread(b, 1, sizeof b, f); fclose(f); taken = 0; CHECK(glen == len + 28 && !memcmp(b + 984, "GRID\2\1\144", 7), "its part looks as described");
    for (size_t i = 0; i < glen; i++) { b[i] ^= 0x10; put_file(path, b, glen, NULL, 0); b[i] ^= 0x10; if (!ol_side_read(root, print, &sg)) { taken++; free(sg.bands); } } CHECK(!taken, "each byte of that damaged once: never taken");
    static const struct { int at, v; const char *say; } BAD[] = { { 984 + 4, 1, "made by another method: not taken, and the waveform still is" }, { 984 + 6, 70, "a sureness that there is not" }, { 996 + 12, 8, "beat 8 of 8 is the 1" }, { 996 + 13, 5, "a bar of 5" }, { 996 + 7, 1, "a beat of 17 s" }, { 996 + 3, 255, "it begins after an hour" } };
    for (unsigned i = 0; i < sizeof BAD / sizeof *BAD; i++) { uint8_t c[4096]; memcpy(c, b, glen); c[BAD[i].at] = (uint8_t)BAD[i].v; stm_sha(c, (uint32_t)glen - 32, c + glen - 32); put_file(path, c, glen, NULL, 0); const int rd = ol_side_read(root, print, &sg); CHECK(!rd && !sg.has_grid && !sg.grid.sure && sg.count == 300, BAD[i].say); free(sg.bands); }
    memset(&sx.grid, 0, sizeof sx.grid); sx.grid.strong = -1; CHECK(ol_side_save(root, print, &sx) == OL_SAVED && !ol_side_read(root, print, &sg) && sg.has_grid && sg.grid.sure == GN_NONE, "looked for and not found: that is kept too"); free(sg.bands); sx.has_grid = 0;
    int rc = 0; for (int i = 0; i < 20 && !rc; i++) { print[0] = (uint8_t)(200 + i); rc = ol_side_save(root, print, &sx); }
    CHECK(rc == OL_SAVE_MANY && files(in(t_xrr, OL_FOLDER)) == OL_FILES, "it stops at its number of files"); print[0] = 200; CHECK(ol_side_save(root, print, &sx) == OL_SAVED, "and one that is there already can still be replaced");
    if (geteuid()) { print[0] = 99; char dir[700]; snprintf(dir, sizeof dir, "%s/" OL_FOLDER, t_xrr); char rm[800]; snprintf(rm, sizeof rm, "rm -rf '%s'", dir); if (system(rm)) CHECK(0, "rm"); mkdir(dir, 0555); CHECK(ol_side_save(root, print, &sx) == OL_SAVE_LOCKED && !files(dir), "a stick that is write-protected: said, and nothing is left"); chmod(dir, 0755); }
    (close)(root);
}

/* ---- the whole of it ---- */
static void deck(int d, const char *path, int state) { pthread_mutex_lock(&t_mx); snprintf(t_deck[d], sizeof t_deck[d], "%s", path); pthread_mutex_unlock(&t_mx); t_state[d] = state; }
static int ask(int d, uint32_t reader, struct xrr_ol_wave *w, int ms)      /* as ../wave does, four times a second (faster here) */
{
    int rc = OL_NONE;
    for (int i = 0; i < ms / 5; i++) { if ((rc = xrr_openlib_wave(d, reader, t_deck[d], w)) != OL_ON_ITS_WAY) return rc; usleep(5000); }
    return rc;
}
static int logged(const char *s) { int n = 0; pthread_mutex_lock(&h_mx); for (int i = 0; i < 256; i++) if (strstr(h_log[i], s)) n++; pthread_mutex_unlock(&h_mx); return n; }
/* the folder is gone and stays so: a song that was finished may still be on its way there, under its other name first */
static int wipe(const char *rm) { for (int i = 0; i < 40; i++) { const int bad = system(rm); usleep(150000); if (!bad && files(in(t_xrr, OL_FOLDER)) <= 0) return 1; } return 0; }
static int quiet(void) { for (int i = 0; i < 400; i++) { if (!t_open_n && !xrr_openlib_makes(0) && !xrr_openlib_makes(1)) return 1; usleep(5000); } return 0; }
static int runs(void) { pthread_mutex_lock(&g_mx); const int is = g_runs; pthread_mutex_unlock(&g_mx); return is; }
/* the browser's thread: it looks once a second (here all 10 ms), and says so */
static volatile int t_look = 1, t_end; static void m_found(const struct rrp_export *e, int n) { (void)e; (void)n; } static int m_yes(const char *f, const struct rrp_fst *st) { (void)f; (void)st; return 1; } static int m_load(const char *d, const char *f, const struct rrp_fst *st, int *c) { (void)d; (void)f; (void)st; *c = 0; return 1; }
static void *looks(void *a) { static const rrp_media_client C = { m_found, m_yes, m_load }; (void)a; while (!t_end) { if (t_look) rrp_media_scan(&C); xrr_openlib_sticks(t_look); usleep(10000); } return NULL; }
static int soon(int (*is)(void), int want) { for (int i = 0; i < 600; i++) { if (is() == want) return 1; usleep(5000); } return 0; }
static int plain1(void) { return bare_stick(2); } static int plain2(void) { return bare_stick(3); }
static void library(int usb, int there) { char p[700]; snprintf(p, sizeof p, "%s/usb%d/sda1/PIONEER", t_dir, usb); mkdir(p, 0755); strcat(p, "/rekordbox"); mkdir(p, 0755); strcat(p, "/export.pdb"); if (there) put_file(p, (const uint8_t *)"pdb", 3, NULL, 0); else unlink(p); }
static void t_sticks(void)
{
    char a[700], b[700], title[OL_TEXT], artist[OL_TEXT], rm[800]; struct xrr_ol_wave w; int16_t *x = tone(60, 0.5, 44100 * 60, 44100, 0); uint8_t list[40]; memcpy(list, "LIST", 4); w32(list + 4, 18); memcpy(list + 8, "INFOINAM", 8); w32(list + 16, 6); memcpy(list + 20, "Tone B", 6);
    snprintf(a, sizeof a, "%s/usb1/sda1/a.wav", t_dir); snprintf(b, sizeof b, "%s/usb2/sda1/b.wav", t_dir); wav(a, x, 44100 * 60, 44100, list, 26); wav(b, x, 44100 * 60, 44100, list, 26); free(x);
    pthread_mutex_lock(&t_mx); snprintf(t_xrr, sizeof t_xrr, "%s/stick", t_dir); pthread_mutex_unlock(&t_mx); snprintf(rm, sizeof rm, "rm -rf '%s/" OL_FOLDER "'", t_xrr); CHECK(wipe(rm), "rm");
    deck(0, "", 1); deck(1, "", 1); t_mount[0] = t_mount[1] = M_OUT; CHECK(soon(runs, 0) && !bare_stick(2), "no stick at all: asleep");

    library(1, 1); library(2, 1); t_mount[0] = t_mount[1] = M_IN; usleep(400000); int lines = logged("OPENLIB"), r0 = t_reads, th = t_threads; deck(0, a, 18); deck(1, b, 18); int rc = 0; for (int i = 0; i < 60; i++) { rc |= xrr_openlib_wave(0, 50, a, &w) | xrr_openlib_wave(1, 51, b, &w) | xrr_openlib_song(0, title, artist, sizeof title) | xrr_openlib_makes(0); usleep(5000); }
    CHECK(!rc && t_threads == th && t_reads == r0 && !t_open_n && logged("OPENLIB") == lines && !runs(), "two rekordbox sticks, songs without a waveform on both decks: no thread, no file, no line in the log");

    deck(0, "", 1); deck(1, "", 1); t_mount[1] = M_OUT; library(2, 0); usleep(100000); t_mount[1] = M_FOLDER; usleep(500000); CHECK(!bare_stick(3), "its folder is there and it is not mounted yet: not decided");
    t_mount[1] = M_SILENT; usleep(500000); CHECK(!bare_stick(3) && rrp_media_state(3) == RRP_STICK_BARE, "mounted, but it does not answer: not decided");
    t_mount[1] = M_IN; usleep(60000); CHECK(!bare_stick(3), "mounted, and no library is seen: not at the first look"); library(2, 1); usleep(500000); CHECK(!bare_stick(3), "the library came late: never taken for a stick without one");
    library(2, 0); CHECK(soon(plain2, 1) && !bare_stick(2), "a stick without one, for the whole time: that is one");

    deck(0, a, 18); deck(1, b, 18); rc = xrr_openlib_wave(0, 52, a, &w); th = t_threads; CHECK(rc == OL_NONE && !runs(), "one of each, a song on the rekordbox stick: left alone, no thread"); rc = ask(1, 53, &w, 20000);
    CHECK(rc == OL_THERE && w.count == 9000 && runs() && xrr_openlib_wave(0, 52, a, &w) == OL_NONE && !xrr_openlib_song(0, title, artist, sizeof title), "a song on the other: its waveform, and the first one is still left alone"); if (rc == OL_THERE) free(w.bands);
    for (int i = 0; i < 400 && files(in(t_xrr, OL_FOLDER)) != 1; i++) usleep(5000);
    for (int i = 0; i < 100 && !xrr_openlib_song(1, title, artist, sizeof title); i++) usleep(5000);
    t_alone = 1; t_mount[1] = M_OUT; CHECK(soon(runs, 0) && !t_open_n && xrr_openlib_song(1, title, artist, sizeof title) && !strcmp(title, "Tone B"), "that stick is out: the thread ends; the deck plays on from memory and keeps its title"); t_alone = 0;
    CHECK(!xrr_openlib_song(1, title, artist, sizeof title) && xrr_openlib_wave(1, 53, b, &w) == OL_NONE, "and else nothing is said of it");
    t_mount[1] = M_IN; CHECK(soon(plain2, 1) && ask(1, 54, &w, 5000) == OL_THERE && runs(), "in again: awake again"); free(w.bands); quiet();

    static const char *const HOW[] = { "pulled in the middle of a read", "USB STOP in the middle, before the player has unloaded the deck", "all mods off", "the setting off", "the song list off: nobody looks at the sticks" };
    for (int i = 0; i < 5; i++) {
        CHECK(wipe(rm), "rm");
        CHECK(soon(plain2, 1), "the stick is in"); t_slow = 30; xrr_openlib_wave(1, 60 + (uint32_t)i, b, &w); for (int k = 0; k < 800 && xrr_openlib_makes(1) < 5; k++) usleep(5000);
        const int half = xrr_openlib_makes(1); const long t0 = xrr_now_ms();
        if (i == 0) { t_pull = 1; t_mount[1] = M_OUT; } else if (i == 1) xrr_openlib_goes(3); else if (i == 2) t_mods = 0; else if (i == 3) t_on = 0; else t_look = 0;
        while (t_open_n && xrr_now_ms() - t0 < 5000) usleep(1000);
        const long took = xrr_now_ms() - t0; const int ends = soon(runs, 0); char msg[240]; snprintf(msg, sizeof msg, "%s, at %d %%: its file is closed after %ld ms, the thread ends, nothing is kept", HOW[i], half, took);
        CHECK(half >= 5 && half < 100 && took < 300 && ends && files(in(t_xrr, OL_FOLDER)) <= 0 && xrr_openlib_wave(1, 60 + (uint32_t)i, b, &w) == OL_NONE && !t_open_n, msg);
        if (i == 1) { usleep(300000); CHECK(!bare_stick(3) && rrp_media_plain(3), "USB STOP: the stick is still mounted, and it is left alone"); t_mount[1] = M_OUT; usleep(100000); }
        t_slow = t_pull = 0; t_mods = t_on = t_look = 1; t_mount[1] = M_IN;
    }
    CHECK(soon(plain2, 1), "in again after USB STOP: that is a new stick"); xrr_openlib_goes(3); CHECK(!bare_stick(3) && soon(plain2, 1), "USB STOP, and it went out and in between two looks: not left alone for ever");

    pthread_mutex_lock(&t_mx); snprintf(t_xrr, sizeof t_xrr, "%s/usb2/sda1", t_dir); pthread_mutex_unlock(&t_mx); snprintf(rm, sizeof rm, "rm -rf '%s/" OL_FOLDER "'", t_xrr); CHECK(wipe(rm), "rm");
    rc = ask(1, 70, &w, 20000); CHECK(rc == OL_THERE, "ExtendRR is on the music stick itself: the waveform is made"); if (rc == OL_THERE) free(w.bands); usleep(500000); CHECK(files(in(t_xrr, OL_FOLDER)) == -1 && !t_open_n, "and nothing is written there");
    t_mount[0] = t_mount[1] = M_OUT; CHECK(soon(runs, 0) && !t_open_n && !g_job[0].wave.bands && !g_job[1].wave.bands, "all out: no thread, no file, no memory"); (void)plain1;
}
/* a beat grid: a kick on each beat at 87 BPM, a clap on 2 and 4, hats between. It is kept as 174 */
static struct xrr_ol_grid t_g; static int has(void) { return xrr_openlib_grid(0, &t_g); }
static int at(int range, double bpm) { t_range = range; memset(&t_g, 0, sizeof t_g); if (!has() || !t_g.sure || t_g.end != 100000 || fabs(60000 / t_g.beat - bpm) > .005) return 0; const double song = 60000 / 87. / (bpm > 100 ? 2 : 1), off = remainder(t_g.first - 250, song); return fabs(off) < 12; }
static void t_grid(void)
{
    enum { R = 44100, N = R * 100 }; int16_t *x = calloc(N, 4); char p[700], q[700], rm[800]; struct xrr_ol_wave w; const double one = R * 60 / 87.; uint32_t r = 1;
    for (int b = 0; b * one + R / 4 < N - R; b++) {
        const int s = R / 4 + (int)(b * one); double ph = 0; for (int i = 0; i < R / 4; i++) { ph += (50 + 130 * exp(-i / 1300.)) / R; const int v = (int)(20000 * sin(2 * PI * ph) * exp(-i / 4000.)); x[2 * (s + i)] = x[2 * (s + i) + 1] = (int16_t)v; }
        for (int k = 0; k < 4; k++) for (int i = 0; i < 2000; i++) { r = r * 1664525u + 1013904223u; const int o = 2 * (s + (int)(k * one / 4) + i), v = x[o] + (int)((double)(int)(r >> 16 & 0x7fff) - 16384) * (k || !(b & 1) ? 1 : 3) / 8 * (2000 - i) / 2000; x[o] = x[o + 1] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
    }
    snprintf(p, sizeof p, "%s/usb1/beat.wav", t_dir); wav(p, x, N, R, NULL, 0); snprintf(q, sizeof q, "%s/usb1/a.wav", t_dir); free(x); snprintf(rm, sizeof rm, "rm -rf '%s/" OL_FOLDER "'", t_xrr); CHECK(wipe(rm), "rm");
    deck(0, p, 18); int rc = ask(0, 80, &w, 20000); if (rc == OL_THERE) free(w.bands); CHECK(rc == OL_THERE && soon(has, 1) && at(0, 174), "a song at 87: a beat grid, sure, shown as 174 in 100 to 200"); for (int i = 0; i < 400 && files(in(t_xrr, OL_FOLDER)) != 1; i++) usleep(5000); quiet();
    int before = t_reads; CHECK(at(1, 87) && at(2, 87) && at(3, 87) && at(4, 174) && at(0, 174) && t_reads == before && logged("a beat grid") >= 1, "the setting changed while it is on the deck: 87, 87, 87, a word it does not know is 100 to 200, and nothing is read or measured again");
    CHECK(!xrr_openlib_grid(1, &t_g) && !xrr_openlib_grid(-1, &t_g) && !xrr_openlib_grid(2, &t_g), "for that deck only");
    const int made = logged(": a beat grid"); deck(0, q, 18); CHECK(!has(), "another song on the deck: not one look at the old grid"); rc = ask(0, 81, &w, 20000); if (rc == OL_THERE) free(w.bands); quiet(); usleep(200000); CHECK(!has(), "a tone: no grid");
    before = t_reads; deck(0, p, 18); rc = ask(0, 82, &w, 20000); if (rc == OL_THERE) free(w.bands); CHECK(rc == OL_THERE && soon(has, 1) && at(0, 174) && at(3, 87) && t_reads - before < 25 && logged(": a beat grid") == made, "loaded again with another setting: the kept grid, folded, not measured again"); quiet();
    /* a file from before there were grids */
    { DIR *d = opendir(in(t_xrr, OL_FOLDER)); int done = 0; for (struct dirent *e; d && (e = readdir(d)); ) if (e->d_name[0] != '.') { const char *f = in(in(t_xrr, OL_FOLDER), e->d_name); FILE *h = fopen(f, "rb"); static uint8_t c[80000]; size_t m = fread(c, 1, sizeof c, h); fclose(h); if (m == 64 + 12 + 8 + 45000 + 28 + 32) { m -= 28; w32(c + 8, (uint32_t)m); w32(c + 12, 1); stm_sha(c, (uint32_t)m - 32, c + m - 32); put_file(f, c, m, NULL, 0); done = 1; } } if (d) closedir(d); CHECK(done, "a file without a grid in it"); }
    const int kept = logged("OPENLIB kept"); t_range = 0; deck(0, "", 1); usleep(50000); deck(0, p, 18); before = t_reads; rc = ask(0, 83, &w, 20000); if (rc == OL_THERE) free(w.bands); CHECK(rc == OL_THERE && soon(has, 1) && at(0, 174) && t_reads - before < 25, "the grid is made from the kept waveform, without the song's sound");
    for (int i = 0; i < 400 && logged("OPENLIB kept") == kept; i++) usleep(5000); CHECK(logged("OPENLIB kept") == kept + 1, "and is kept beside it");
    t_on = 0; CHECK(!has(), "switched off: no grid"); t_on = 1; t_range = 0; deck(0, "", 1); quiet();
}
/* off, by the setting or because nobody wrote one: a plain stick is in and both decks have a song from it, and nothing begins */
static void t_off(void)
{
    char a[700], b[700], title[OL_TEXT] = "", artist[OL_TEXT] = ""; struct xrr_ol_wave w; int16_t *x = tone(60, 0.5, 44100 * 5, 44100, 0);
    snprintf(a, sizeof a, "%s/usb1/off1.wav", t_dir); snprintf(b, sizeof b, "%s/usb1/off2.wav", t_dir);
    wav(a, x, 44100 * 5, 44100, NULL, 0); wav(b, x, 44100 * 5, 44100, NULL, 0); free(x);
    for (int how = 0; how < 2; how++) {
        t_on = how ? -1 : 0; deck(0, a, 18); deck(1, b, 18);
        const int lines = logged("OPENLIB"), kept = files(in(t_xrr, OL_FOLDER)), th = t_threads, r0 = t_reads; int said = 0;
        for (int i = 0; i < 200; i++) {                          /* a second of what the screens and the looks at the sticks ask */
            for (int d = 0; d < 2; d++) {
                said |= xrr_openlib_wave(d, 90 + (uint32_t)d, d ? b : a, &w) | xrr_openlib_song(d, title, artist, sizeof title);
                said |= xrr_openlib_grid(d, &t_g) | xrr_openlib_makes(d);
            }
            if (i == 100) xrr_openlib_goes(3);
            usleep(5000);
        }
        CHECK(bare_stick(2) && !said && !runs() && t_threads == th && t_reads == r0 && !t_open_n && logged("OPENLIB") == lines && !g_job[0].turn && !g_job[1].turn
              && files(in(t_xrr, OL_FOLDER)) == kept, how ? "no such setting: as off, nothing starts" : "off, and a plain stick is in: no thread, no file, no memory, no line in the log, nothing said");
    }
    deck(0, "", 1); deck(1, "", 1); t_on = 1;
}
static void t_whole(void)
{
    char title[OL_TEXT] = "", artist[OL_TEXT] = "", a[700], b[700], c[700], rm[800]; struct xrr_ol_wave w; int16_t *x = tone(60, 0.5, 44100 * 60, 44100, 0);
    uint8_t list[64]; memcpy(list, "LIST", 4); w32(list + 4, 32); memcpy(list + 8, "INFOINAM", 8); w32(list + 16, 6); memcpy(list + 20, "Tone A", 6); memcpy(list + 26, "IART", 4); w32(list + 30, 6); memcpy(list + 34, "Nobody", 6);
    snprintf(a, sizeof a, "%s/usb1/a.wav", t_dir); snprintf(b, sizeof b, "%s/usb1/b.wav", t_dir); snprintf(c, sizeof c, "%s/usb1/c.wav", t_dir);
    wav(a, x, 44100 * 60, 44100, list, 40); free(x); x = tone(6000, 0.5, 48000 * 30, 48000, 0); wav(b, x, 48000 * 30, 48000, NULL, 0); free(x);
    static char words[5000]; memset(words, 'x', sizeof words); put_file(c, words, sizeof words, NULL, 0);
    snprintf(rm, sizeof rm, "rm -rf '%s/" OL_FOLDER "'", t_xrr); CHECK(wipe(rm), "rm");

    t_on = t_reads = 0; deck(0, a, 18); CHECK(xrr_openlib_wave(0, 1, a, &w) == OL_NONE && !t_threads && !t_reads, "switched off: no thread, no file is opened"); t_on = 1; t_reads = 0;
    deck(0, a, 1); CHECK(xrr_openlib_wave(0, 1, a, &w) == OL_NONE, "a deck without a song asks for nothing");
    deck(0, a, 18); int rc = ask(0, 1, &w, 20000);
    double low = 0, high = 0; if (rc == OL_THERE) for (uint32_t i = 100; i < 8900; i++) { low += w.bands[3 * i]; high += w.bands[3 * i + 2]; }
    CHECK(rc == OL_THERE && w.count == 9000 && low / 8800 > 110 && high / 8800 < 5, "a song without rekordbox: all of its waveform"); if (rc == OL_THERE) free(w.bands);
    for (int i = 0; i < 400 && !xrr_openlib_song(0, title, artist, sizeof title); i++) usleep(5000);       /* it never waits: a screen asks again */
    CHECK(!strcmp(title, "Tone A") && !strcmp(artist, "Nobody") && !xrr_openlib_song(1, title, artist, sizeof title), "its title and artist, for that deck only");
    for (int i = 0; i < 400 && !logged("OPENLIB kept"); i++) usleep(5000);
    CHECK(logged("OPENLIB kept") == 1 && files(in(t_xrr, OL_FOLDER)) == 1 && quiet(), "kept on the ExtendRR stick, and every file is closed");
    const int before = t_reads; rc = ask(0, 2, &w, 5000); CHECK(rc == OL_THERE && w.count == 9000 && t_reads - before < 25, "loaded again: it is there without its sound being read"); if (rc == OL_THERE) free(w.bands);

    deck(1, c, 18); CHECK(ask(1, 3, &w, 5000) == OL_NONE && xrr_openlib_wave(1, 3, c, &w) == OL_NONE && quiet(), "a file that is no song: none, and it does not try for ever");
    t_needs = 1; deck(1, b, 18); xrr_openlib_wave(1, 4, b, &w); usleep(100000); const int r0 = t_reads; usleep(200000); CHECK(t_reads == r0, "a deck needs its stick: not one read"); t_needs = 0;
    rc = ask(1, 4, &w, 20000); CHECK(rc == OL_THERE && w.count == 4500, "and then it goes on"); if (rc == OL_THERE) free(w.bands);
    CHECK(!xrr_openlib_song(1, title, artist, sizeof title), "no tags: no title, the file's name stays"); quiet(); for (int i = 0; i < 400 && files(in(t_xrr, OL_FOLDER)) != 2; i++) usleep(5000);      /* both songs are kept: that comes a moment after they are shown */

    /* taken away in the middle */
    CHECK(wipe(rm), "rm");
    static const char *const HOW[] = { "another song", "the deck is empty: USB STOP", "the setting is switched off", "all mods off", "its stick is gone and the deck plays from memory", "the stick is pulled" };
    for (int i = 0; i < 6; i++) {
        t_slow = 30; deck(0, a, 18); xrr_openlib_wave(0, 10 + (uint32_t)i, a, &w);
        for (int k = 0; k < 600 && xrr_openlib_makes(0) < 5; k++) usleep(5000);
        const int half = xrr_openlib_makes(0); const long t0 = xrr_now_ms();
        if (i == 0) deck(0, b, 18); else if (i == 1) t_state[0] = 6; else if (i == 2) t_on = 0; else if (i == 3) t_mods = 0; else if (i == 4) t_alone = 1; else t_pull = 1;
        while (t_open_n && xrr_now_ms() - t0 < 5000) usleep(2000);
        const long took = xrr_now_ms() - t0; char msg[200]; snprintf(msg, sizeof msg, "%s at %d %%: its file is closed after %ld ms, and nothing is kept", HOW[i], half, took);
        int rest = 0; usleep(900000); rest = files(in(t_xrr, OL_FOLDER));       /* longer than a waveform waits to be kept */
        CHECK(half >= 5 && half < 100 && took < 1000 && rest <= 0, msg);
        t_slow = 0; t_on = t_mods = 1; t_alone = t_pull = 0; quiet();
    }
    deck(0, a, 18); rc = ask(0, 20, &w, 20000); CHECK(rc == OL_THERE, "loaded again after all that: made"); if (rc == OL_THERE) free(w.bands); quiet(); for (int i = 0; i < 400 && files(in(t_xrr, OL_FOLDER)) != 1; i++) usleep(5000);

    /* both at once: the second one's name does not wait for the first one's waveform */
    CHECK(wipe(rm), "rm");
    t_slow = 15; deck(0, b, 18); deck(1, a, 18); xrr_openlib_wave(0, 30, b, &w); for (int k = 0; k < 600 && xrr_openlib_makes(0) < 3; k++) usleep(5000);
    xrr_openlib_wave(1, 31, a, &w); int k = 0; while (k < 400 && !xrr_openlib_song(1, title, artist, sizeof title)) { usleep(5000); k++; }
    CHECK(xrr_openlib_makes(0) && k < 400, "two decks: the second title is there while the first waveform is still made"); t_slow = 0;
    rc = ask(0, 30, &w, 20000); int r2 = rc == OL_THERE ? (int)w.count : 0; if (r2) free(w.bands); rc = ask(1, 31, &w, 20000); CHECK(r2 == 4500 && rc == OL_THERE && w.count == 9000, "each deck gets its own"); if (rc == OL_THERE) free(w.bands);
    quiet(); for (int i = 0; i < 400 && files(in(t_xrr, OL_FOLDER)) != 2; i++) usleep(5000);

    /* the ExtendRR stick is in USB2 and the player records there */
    CHECK(wipe(rm), "rm");
    pthread_mutex_lock(&t_mx); snprintf(t_xrr, sizeof t_xrr, "%s/usb2/sda1", t_dir); pthread_mutex_unlock(&t_mx); t_rec = 1; deck(0, a, 18); rc = ask(0, 40, &w, 20000); if (rc == OL_THERE) free(w.bands); usleep(1000000);
    CHECK(rc == OL_THERE && files(in(t_xrr, OL_FOLDER)) == -1, "it records on that stick: shown, and nothing is written there"); t_rec = 0;
    t_stick = 0; rc = ask(0, 41, &w, 20000); CHECK(rc == OL_THERE, "no ExtendRR stick: shown all the same"); if (rc == OL_THERE) free(w.bands); t_stick = 1; quiet();
    CHECK(!t_open_n, "no file open"); 
    int names = 0; pthread_mutex_lock(&h_mx); for (int i = 0; i < 256; i++) names += strstr(h_log[i], ".wav") || strstr(h_log[i], "Tone") || strstr(h_log[i], "Nobody"); pthread_mutex_unlock(&h_mx); CHECK(!names, "no name and no path in the log");
}
int main(void)
{
    char p[700];
    snprintf(t_dir, sizeof t_dir, "%s/xrr_ol_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid()); mkdir(t_dir, 0755);
    static const char *const D[] = { "usb1", "usb2", "usb2/sda1", "stick", "usb1/sda1" }; for (int i = 0; i < 5; i++) { snprintf(p, sizeof p, "%s/%s", t_dir, D[i]); mkdir(p, 0755); }
    snprintf(t_xrr, sizeof t_xrr, "%s/stick", t_dir);
    const xrr_module *m = &xrr_mod_open_library; CHECK(!m->init() && m->dynamic && m->live && !m->def_on, "off as delivered, and the menu can switch it while the player runs");
    t_bands(); t_tags(); t_side();
    rrp_media_set_root(t_dir); rrp_media_set_settle(200); pthread_t eye; pthread_create(&eye, NULL, looks, NULL); CHECK(soon(plain1, 1), "a plain stick is seen");
    t_off(); t_whole(); t_grid(); t_sticks(); t_end = 1; pthread_join(eye, NULL);
    snprintf(p, sizeof p, "rm -rf '%s'", t_dir); CHECK(wipe(p), "rm");
    if (getenv("OL_LOG")) for (int i = 0; i < 256 && h_log[i][0]; i++) printf("%s\n", h_log[i]);
    RESULT();
}
