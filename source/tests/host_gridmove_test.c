/* host_gridmove_test.c -- ExtendRR: host test of a beat grid that was moved with GRID ADJUST, as deck 3 reads it (src/mods/deckc/dc_song.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player keeps the ms in byte 18 of PQTZ and adds them on decks 1 and 2 (bm_grid's offset_ms). Deck 3 has to lie on the same beat of the same
 * bar at every place of the song. With 0 there nothing may change. The reader, its thread and the files are real, the library is not needed.
 */
#include "../src/mods/browse/browse_int.h"
#include "ui/layered_wave_source.h"
#define HOST_U32
#include "host.h"
#include "../src/mods/deckc/dc_song.h"

#undef CHECK
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER;
const struct lib *brw_lib_of(int k) { (void)k; return NULL; }
int  brw_lib_find(const struct lib *l, uint32_t id) { (void)l; (void)id; return -1; }
int  xrr_thread_io_low(void) { return 0; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int  xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
int  rrp_file_stat(const char *p, struct rrp_fst *o) { struct stat s; memset(o, 0, sizeof *o); if (stat(p, &s)) return -1; o->size = s.st_size; return 0; }
int  dc_mem_read(const uint8_t *f, uint32_t n, int32_t *at, int most) { (void)f; (void)n; (void)at; (void)most; return 0; }
int  xd_cues_read(const uint8_t *f, uint32_t n, struct xd_cue c[XD_CUES]) { (void)f; (void)n; (void)c; return 0; }
void dc_waveform(int x, struct cdjv_deck *k, unsigned gen) { (void)x; (void)k; (void)gen; }
#define pthread_attr_setstacksize(a, n) ((void)(a), (void)(n), 0)          /* the host's threads need more */
#include "../src/mods/deckc/dc_song.c"
#include "../src/mods/practice/bm_grid.c"

static int t_waits, t_held; static char t_name[80];       /* a real deck needs the stick: so often; how often our file was open at the later looks */
static int busy(void)
{
    struct stat a, b; if (t_waits <= 0) return 0;
    if (t_waits-- < 4 && !stat(t_name, &a)) for (int fd = 3; fd < 64; fd++) t_held += !fstat(fd, &b) && a.st_ino == b.st_ino && a.st_dev == b.st_dev;
    return 1;
}
enum { BEATS = 700 };
static struct bm_beat t_raw[BEATS]; static char t_dir[64];
static int raw(void *c, uint32_t i, struct bm_beat *o) { (void)c; if (i >= BEATS) return -1; *o = t_raw[i]; return 0; }
static void b4(FILE *f, uint32_t v, int n) { while (n--) fputc((int)(v >> 8 * n & 255), f); }
static uint32_t song(int by, uint32_t first, struct bm_grid *g)           /* 126.5 BPM, the bar begins on the second beat -> how many beats deck 3 has */
{
    static const char NAME[] = "/Contents/a.mp3"; const uint32_t n = sizeof NAME, pp = 16 + 2 * n, body = 24 + 8 * BEATS; struct dc_song s; memset(&s, 0, sizeof s);
    snprintf(s.anlz, sizeof s.anlz, "%s/ANLZ0000.DAT", t_dir); snprintf(s.path, sizeof s.path, "/usb%s", NAME); FILE *f = fopen(s.anlz, "wb");
    fwrite("PMAI", 1, 4, f); b4(f, 28, 4); b4(f, 28 + pp + body, 4); for (int k = 0; k < 4; k++) b4(f, 0, 4);
    fwrite("PPTH", 1, 4, f); b4(f, 16, 4); b4(f, pp, 4); b4(f, 2 * n, 4); for (uint32_t k = 0; k < n; k++) b4(f, (uint8_t)NAME[k], 2);
    fwrite("PQTZ", 1, 4, f); b4(f, 24, 4); b4(f, body, 4); b4(f, 0, 4); b4(f, 8, 2); b4(f, (uint16_t)by, 2); b4(f, BEATS, 4);
    for (uint32_t i = 0; i < BEATS; i++) { t_raw[i] = (struct bm_beat){ (uint16_t)((i + 3) % 4 + 1), 12650, first + (uint32_t)((uint64_t)i * 6000000 / 12650) }; b4(f, t_raw[i].bar, 2); b4(f, t_raw[i].bpm_x100, 2); b4(f, t_raw[i].ms, 4); }
    fclose(f);
    snprintf(t_name, sizeof t_name, "%s", s.anlz); dc_song_read(0, &s, busy); for (int k = 0; k < 2000 && dc_song_reading(0); k++) usleep(1000);
    return (uint32_t)dc_song_grid(0, g);
}
/* the player's way beside ours, at 20,000 places of the song: how far apart at most, in 1/65536 of a beat, and how often another beat of the bar */
static int apart(struct bm_grid *g, int by, int *bars)
{
    struct bm_grid r = { .read = raw, .n = BEATS, .offset_ms = by }; int most = 0; *bars = 0;
    for (int i = 0; i < 20000; i++) {
        int32_t pos = (int32_t)((int64_t)i * 331 * 441 / 10 / 20 + 7); int64_t a = 0, b = 0; uint32_t u = 0, v = 0;
        int x = bm_grid_at(&r, pos, &a, &u), y = bm_grid_at(g, pos, &b, &v); if (!x != !y) return -1;
        if (x) continue;                 /* long before the first beat there is no place: on no deck */
        int d = (int)((a - b) & 65535); if (d > 32768) d = 65536 - d; if (d > most) most = d; *bars += u != v;
    }
    return most;
}
int main(void)
{
    static const int BY[] = { 37, -52, 1, -1, 1900, -1900, 0 };          /* a beat that fell out before the start is made up from the next ones: whole ms, so up to 0.7 ms there */ struct bm_grid g; int bars; char t[80];
    snprintf(t_dir, sizeof t_dir, "/tmp/gridmoveXXXXXX"); if (!mkdtemp(t_dir)) return 9;
    for (unsigned k = 0; k < sizeof BY / sizeof *BY; k++) for (uint32_t first = 20; first <= 220; first += 200) {
        uint32_t n = song(BY[k], first, &g); int d = apart(&g, BY[k], &bars); pthread_mutex_lock(&dc_about_m);
        int marks = 1, early = 0; for (uint32_t i = 0; i < dc_about[0].nbeats; i++) marks &= dc_about[0].marks[i].ms == dc_about[0].beats[i].ms && dc_about[0].marks[i].in_bar == dc_about[0].beats[i].bar;
        for (int i = 0; i < BEATS; i++) early += (int)t_raw[i].ms + BY[k] < 0;
        int same = dc_about[0].nbeats == BEATS && !memcmp(dc_about[0].beats, t_raw, sizeof t_raw); pthread_mutex_unlock(&dc_about_m);
        CHECK(n == (uint32_t)(BEATS - early) && d >= 0 && d <= (early ? 99 : 0) && !bars && marks, "moved by %d ms, first beat at %u: %u beats, %d / 65536 of a beat beside decks 1 and 2, in the same bar, and drawn there", BY[k], (unsigned)first, (unsigned)n, d);
        if (!BY[k]) CHECK(same, "not moved: the beats are the file's, byte for byte");
    }
    CHECK(song(-32768, 20, &g) > 600 && apart(&g, -32768, &bars) >= 0, "moved by more than the player allows: nothing breaks");
    t_waits = 4; t_held = 0; { uint32_t n = song(0, 20, &g); CHECK(!t_waits && !t_held && n == BEATS, "a deck needs the stick: the file is closed meanwhile, so that USB STOP can go on (%d times open), and read to its end after it: %u beats", t_held, n); }
    dc_song_drop(0); snprintf(t, sizeof t, "%s/ANLZ0000.DAT", t_dir); unlink(t); rmdir(t_dir);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
