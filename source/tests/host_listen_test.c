/* host_listen_test.c -- ExtendRR: host test of src/mods/listen (the song under the cursor in the headphones).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Songs whose sound says its own place: WAV and AIFF written here, a small FLAC, and MP3 frames that a stand-in decoder reads back. An audio
 * thread takes the blocks as the player's does; what it adds is compared with where the song should be. Then broken files by the thousand,
 * and the held key itself: every order of press, let go, turn, a deck that needs the stick, the stick gone, USB STOP.
 * That the master stays the same bit for bit is proved in the real program (harness_listen.c and the probe named in the state page).
 */
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
/* Words that threads share on purpose are volatile (tools/test_host.sh, tsan-distinguish-volatile) */
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
#include "../third_party/dr_libs/dr_flac.h"
#include "../src/ui/ui.h"
#include "host.h"
#include "../src/platform/input.h"
#include "../src/platform/media.h"
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/browser_in.h"
#include "../src/mods/decks/xd_int.h"

/* ---- the player's MP3 decoder: a frame says its number, and comes back as that ---- */
enum { TAG = 0x5a };
static uint8_t m_frame[1500]; static size_t m_have; static int m_fed, m_handles;
static int m_init(void) { return 0; } static void *m_new(const char *a, int *e) { (void)a; (void)e; m_handles++; return malloc(8); } static int m_param(void *h, int a, long b, double c) { (void)h; (void)a; (void)b; (void)c; return 0; }
static int m_open(void *h) { (void)h; m_fed = 0; return 0; } static int m_none(void *h) { (void)h; return 0; } static int m_format(void *h, long a, int b, int c) { (void)h; (void)a; (void)b; (void)c; return 0; } static void m_free(void *h) { m_handles--; free(h); }
static int m_feed(void *h, const uint8_t *p, size_t n) { (void)h; if (n > sizeof m_frame) return -1; memcpy(m_frame, p, n); m_have = n; m_fed = 1; return 0; }
static int m_decode(void *h, int64_t *num, uint8_t **au, size_t *by)
{
    static int16_t pcm[2304]; int v = 0; (void)h; (void)num;
    if (!m_fed) return -10;
    m_fed = 0;
    if (m_have > 60 && m_frame[50] == TAG) v = m_frame[51] << 8 | m_frame[52];
    for (int i = 0; i < 2304; i++) pcm[i] = (int16_t)v;
    *au = (uint8_t *)pcm; *by = sizeof pcm; return 0;
}
#undef PLT_MPG_INIT
#undef PLT_MPG_NEW
#undef PLT_MPG_PARAM
#undef PLT_MPG_FORMAT0
#undef PLT_MPG_FORMAT
#undef PLT_MPG_OPEN_FEED
#undef PLT_MPG_FEED
#undef PLT_MPG_DECODE
#undef PLT_MPG_DELETE
#define PLT_MPG_INIT m_init
#define PLT_MPG_NEW m_new
#define PLT_MPG_PARAM m_param
#define PLT_MPG_FORMAT0 m_none
#define PLT_MPG_FORMAT m_format
#define PLT_MPG_OPEN_FEED m_open
#define PLT_MPG_FEED m_feed
#define PLT_MPG_DECODE m_decode
#define PLT_MPG_DELETE m_free
int xd_mp3_known(void) { return 1; }

/* ---- the platform ---- */
static volatile int g_open, g_reads, g_slow, g_pull, g_needs, g_loads, g_computer, g_mods = 1, g_list = 1, g_set = 1, g_patched;
static int t_open(const char *p, int f) { int fd = (open)(p, f); if (fd >= 0) __atomic_add_fetch(&g_open, 1, __ATOMIC_SEQ_CST); return fd; }
static int t_close(int fd) { __atomic_sub_fetch(&g_open, 1, __ATOMIC_SEQ_CST); return (close)(fd); }
static ssize_t t_pread(int fd, void *b, size_t n, off_t at) { __atomic_add_fetch(&g_reads, 1, __ATOMIC_SEQ_CST); if (g_slow) usleep((unsigned)g_slow * 1000); if (g_pull) { errno = EIO; return -1; } return (pread)(fd, b, n, at); }
int rrp_file_stat(const char *p, struct rrp_fst *o) { struct stat s; if (stat(p, &s)) return -1; memset(o, 0, sizeof *o); o->size = s.st_size; return 0; }
int xrr_cfg_on(const char *k, int d) { (void)d; return !strcmp(k, "preview") && g_set; }
int xrr_mods_on(void) { return g_mods; }
int rrp_computer_mode(void) { return g_computer; }
int xrr_patch_all(const xrr_patch *p, int n) { (void)n; g_patched += strstr(p->what, "listen") ? 1 : 100; return 0; }
static uint32_t g_rb;                            /* rekordbox on a computer: 0 none, 1 it comes, 3 there */
int rrp_peek(uint32_t a, void *o, size_t n) { static const unsigned C[][2] = { LISTEN_CODE }; (void)n; if (a == RB_LINK) { memcpy(o, &g_rb, 4); return 0; } for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (C[i][0] == a) { memcpy(o, &C[i][1], 4); return 0; } return -1; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; } void xrr_thread_background(const char *w) { (void)w; }
int xrr_browse_loads(void) { return g_loads; }
void xd_real_deck(int d, struct xd_real *o) { memset(o, 0, sizeof *o); o->needs = d == 0 && g_needs; }
static volatile int g_alone, g_xd, g_xd_why;      /* deck 1 plays from memory, its stick is gone; deck 3 has half of its song, and why it stopped */
int xrr_keep_state(int d) { return d == 0 && g_alone ? 3 : 0; }                  /* KEEP_ALONE */
int xd_count(void) { return g_xd; } int xd_get(int x, struct xd_info *o) { (void)x; memset(o, 0, sizeof *o); o->state = XD_PLAYING; o->loaded = 500; o->why = (uint8_t)g_xd_why; return 0; }
/* ---- the list ---- */
int xrr_brw_keys(void) { return g_list; }
struct brw_place brw_v; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER;
static struct lib g_l; static struct trk g_t[8]; static char g_said[100]; static int g_nsaid;
int brw_song(const struct lib **l) { *l = &g_l; return brw_v.cur < (int)g_l.n ? brw_v.cur : -1; }
void brw_say(int kind, const char *t) { (void)kind; snprintf(g_said, sizeof g_said, "%s", t); g_nsaid++; }
int xrr_browse_preview(const char *dir, const char *anlz, char *out, size_t cap) { return snprintf(out, cap, "%s%s", dir, anlz) >= (int)cap; }

#define open(p, f) t_open(p, f)
#define close(f) t_close(f)
#define pread(f, b, n, a) t_pread(f, b, n, a)
#include "../src/mods/listen/ls_file.c"
#undef be32
#include "../src/mods/listen/ls_place.c"
#undef be32
#undef open
#undef close
#undef pread
static int song_at(double sec);
#define AAC_SOUND(i) song_at((double)(i) / 44100.0)
#include "host_aac.h"
#include "../src/mods/listen/ls_dec.c"
#undef GET
#undef PUT
#include "../src/mods/listen/ls_out.c"
#undef GET
#undef PUT
#include "../src/mods/listen/ls_run.c"
#undef GET
#undef PUT
#include "../src/mods/listen/listen.c"
#include "host_listen_songs.h"

static volatile int t_may = 1; static int may_go(void) { return t_may; }

/* ---- the decoder ---- */
static int16_t t_pcm[2 * (LS_MOST + 64)];
static void at_places(const char *name, const char *file, uint32_t secs, int off, const char *says)          /* off: ms the place may be wrong */
{
    struct ls_dec d; char msg[200]; int worst = 0, got = 0; int why = ls_dec_open(&d, song_path(file), secs, may_go);
    if (!why) for (int s = 0; s < 40; s++) {
        const uint32_t ms = (uint32_t)(s * 997 % 58) * 1000 + 13;
        if (ls_dec_seek(&d, ms)) { got = -1000; break; }
        const int k = ls_dec_read(&d, t_pcm); if (k <= 0 || (k < 64 && ls_dec_read(&d, t_pcm + 2 * k) <= 0)) { got = -1000; break; }          /* the rest of a frame can be short: the place is measured over 64 */
        const int is = place_of(name, t_pcm, (int)d.rate), e = abs(is - (int)ms); if (e > worst) worst = e;
        got++;
        for (int more = 0; more < 5; more++) if (ls_dec_read(&d, t_pcm) <= 0) got = -1000;
        if (place_of(name, t_pcm, (int)d.rate) < is) got = -1000;
    }
    const uint32_t ms = d.ms;
    if (!why) ls_dec_close(&d);
    snprintf(msg, sizeof msg, "%s: %s (reason %d, %u ms long, the worst place is %d ms off)", file, says, why, (unsigned)ms, worst);
    CHECK(!why && got == 40 && worst <= off && ms > 59000 && ms < 61500 && !g_open, msg);
}
static void t_dec(void)
{
    at_places("wav", "s16.wav", 60, 1, "every place of a WAV is right"); at_places("wav", "s24.wav", 60, 1, "24 bit too");
    at_places("wav", "f32.wav", 60, 1, "and floating point, 48000"); at_places("wav", "s16.aif", 60, 1, "AIFF too");
    at_places("wav", "s.flac", 60, 1, "FLAC, to the sample");
    at_places("wav", "first.m4a", 60, 1, "AAC, to the sample"); at_places("wav", "last.m4a", 60, 1, "AAC with its table at the end of the file");
    at_places("mp3", "cbr.mp3", 60, 27, "MP3 with one bit rate is right to its frame, behind a long tag");
    at_places("mp3", "vbr.mp3", 60, 1500, "MP3 with many bit rates, by its table");
    at_places("mp3", "bare.mp3", 60, 6000, "many bit rates and no table: the library's length keeps it in the song");
    struct ls_dec d; int bad = 0;
    bad += ls_dec_open(&d, song_path("m4a"), 60, may_go) != LS_NO_FORMAT; bad += ls_dec_open(&d, song_path("text"), 60, may_go) != LS_NO_FORMAT; bad += ls_dec_open(&d, song_path("none"), 60, may_go) != LS_NO_FILE;
    CHECK(!bad && !g_open && !m_handles, "an empty .m4a, a text and no file at all: said, and nothing stays open");
}
enum { BROKEN = 2000, most = 400000 };
const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }     /* it looks through a table at every bit that dr_flac reads: 2 s for a place instead of 2 ms */
static void t_broken(void)                       /* somebody else's data */
{
    static const char *const F[] = { "s16.wav", "s24.wav", "s16.aif", "s.flac", "cbr.mp3", "vbr.mp3", "first.m4a", "last.m4a" }; unsigned r = 7; int opened = 0;
    uint8_t *whole[8]; size_t len[8]; for (int i = 0; i < 8; i++) { whole[i] = song_read(F[i], &len[i]); if (len[i] > most) len[i] = most; }
    uint8_t *b = malloc(400000);
    for (int i = 0; i < BROKEN; i++) {
        size_t n = len[i % 8]; memcpy(b, whole[i % 8], n);
#define RND (r = r * 1103515245u + 12345u, r >> 8)
        for (int k = 1 + (int)(RND % 12); k > 0; k--) b[RND % (k & 1 ? 400 : n)] = (uint8_t)RND;
        if (i % 3 == 0) n = 1024 + RND % (n - 1024);
        song_write("broken", b, n);
        struct ls_dec d; if (ls_dec_open(&d, song_path("broken"), RND % 4000, may_go)) continue;
        opened++;
        for (int s = 0; s < 3; s++) if (!ls_dec_seek(&d, d.ms ? RND % d.ms : 0)) for (int k = 0; k < 4; k++) { int g = ls_dec_read(&d, t_pcm); if (g > LS_MOST) CHECK(0, "too many frames"); if (g <= 0) break; }
        ls_dec_close(&d);
    }
    free(b); for (int i = 0; i < 8; i++) free(whole[i]);
    char msg[100]; snprintf(msg, sizeof msg, "%d damaged files, %d of them still play: no read outside, nothing stays open", BROKEN, opened);
    CHECK(!g_open && !m_handles && opened > BROKEN / 5, msg);
}

/* ---- where it begins ---- */
static void t_place(void)
{
    struct ls_place p = { 0 }; p.ms = 60000;
    ls_place_read(&p, song_path("a/ANLZ0000.DAT"), may_go);
    uint32_t at = ls_place_start(&p);
    CHECK(p.n == 120 && p.chorus && at == 100 + 64 * 500, "it begins on the first beat of the first chorus");
    CHECK(ls_place_step(&p, at, 1) == 100 + 96 * 500 && ls_place_step(&p, at + 7000, 1) == 100 + 96 * 500, "one step on: the next 8 bars, from anywhere in these");
    CHECK(ls_place_step(&p, at + 7000, -1) == at && ls_place_step(&p, at + 200, -1) == 100 + 32 * 500 && ls_place_step(&p, at, -2) == 100, "one step back: the beginning of these 8 bars, and from there the ones before");
    CHECK(ls_place_step(&p, at, 9) == 52000 && ls_place_step(&p, at, -9) == 100, "never out of the song");
    ls_place_free(&p);
    for (int k = 0; k < 2; k++) {
        const int by = k ? -152 : 37; memset(&p, 0, sizeof p); p.ms = 60000; ls_place_read(&p, song_path(k ? "e/ANLZ0000.DAT" : "d/ANLZ0000.DAT"), may_go); at = ls_place_start(&p);
        CHECK(p.n == 120 && p.chorus && at == (uint32_t)(100 + 64 * 500 + by) && ls_place_step(&p, at, 1) == at + 32 * 500 && ls_place_step(&p, at, -9) == (k ? 0 : 137), "a grid moved with GRID ADJUST: it begins on the beat as decks 1 and 2 have it");
        ls_place_free(&p);
    }
    memset(&p, 0, sizeof p); p.ms = 60000; ls_place_read(&p, song_path("b/ANLZ0000.DAT"), may_go); at = ls_place_start(&p);
    CHECK(p.n == 120 && !p.chorus && at == 100 + 32 * 500 && (p.beat[p.from] & 7) == 1, "without phrases: near two fifths, on a one"); ls_place_free(&p);
    memset(&p, 0, sizeof p); p.ms = 60000; ls_place_read(&p, "", may_go);
    CHECK(ls_place_start(&p) == 24000 && ls_place_step(&p, 24000, 2) == 30000 && ls_place_step(&p, 1000, -2) == 0, "without beats: two fifths, and steps of 5 percent");
    size_t n; unsigned r = 3; uint8_t *b = song_read("a/ANLZ0000.DAT", &n), *c = malloc(n); song_dir("c");
    for (int i = 0; i < 3000; i++) {
        memcpy(c, b, n); for (int k = 0; k < 5; k++) c[RND % (k < 3 ? 80 : n)] = (uint8_t)RND;
        song_write("c/ANLZ0000.DAT", c, n); if (i % 2) song_write("c/ANLZ0000.EXT", c, n);
        memset(&p, 0, sizeof p); p.ms = 60000; ls_place_read(&p, song_path("c/ANLZ0000.DAT"), may_go);
        const uint32_t s = ls_place_start(&p); for (int k = -3; k < 4; k++) if (ls_place_step(&p, s, k) > 52000) CHECK(0, "a place outside the song");
        ls_place_free(&p);
    }
    free(b); free(c);
    CHECK(!g_open, "3000 damaged analysis files: always a place in the song");
}

/* ---- the audio thread ---- */
static volatile int a_on, a_other, a_rec; static volatile float a_got[44100 * 4]; static volatile int a_n; static volatile float a_step, a_most;
static void *audio(void *u)
{
    float last = 0; double t = 0; (void)u;
    for (long t0 = 0; a_on; ) {
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); const double now = (double)ts.tv_sec + ts.tv_nsec / 1e9;
        if (!t0) { t = now; t0 = 1; }
        for (; t < now; t += 64 / 44100.0) {
            float b[128], was[128];
            for (int i = 0; i < 128; i++) was[i] = b[i] = a_other ? (float)a_other / 1000.f * (i & 2 ? 1.f : -1.f) : 0.f;
            ls_out_block(b, 64);
            for (int i = 0; i < 64; i++) {
                const float v = b[2 * i] - was[2 * i], d = fabsf(v - last); last = v;
                if (d > a_step) a_step = d;
                if (fabsf(b[2 * i]) > a_most) a_most = fabsf(b[2 * i]);
                if (a_rec && a_n < (int)(sizeof a_got / sizeof *a_got)) a_got[a_n++] = v;
            }
        }
        usleep(700);
    }
    return NULL;
}
static int key(unsigned op) { return xrr_listen_key(RRP_KEY_CALLNEXT, 1, op, g_list); }
static int tick(int ms) { int n = 0; for (int i = 0; i < ms; i += 10) { n += xrr_listen_tick(1); usleep(10000); } return n; }
static int wait_for(int (*is)(void), int ms) { for (int i = 0; i < ms; i += 5) { xrr_listen_tick(1); if (is()) return i + 1; usleep(5000); } return 0; }
static int sounds(void) { return __atomic_load_n(&g_v.state, __ATOMIC_ACQUIRE) == ST_SOUNDS && ls_out_played() > 4000; }
static int closed(void) { return !__atomic_load_n(&g_open, __ATOMIC_SEQ_CST) && __atomic_load_n(&g_v.state, __ATOMIC_ACQUIRE) <= ST_NONE; }
static int said(void) { return g_nsaid; }
static int heard_place(void)                     /* ms: from the last sounds that came, at full level */
{
    a_n = 0; a_rec = 1; while (a_n < 6000) usleep(2000); a_rec = 0;
    int16_t x[2 * 700]; for (int i = 0; i < 700; i++) x[2 * i] = x[2 * i + 1] = (int16_t)lrintf(a_got[i] / STRIP_GAIN / g_level * 32768.f);
    return place_of("wav", x, 44100);
}
/* a short press is not LISTEN's: it is told so at the release, and not one sample of the song was in the headphones */
static void t_brief(void)
{
    char msg[200]; int bad = 0, heard = 0, brief = 0, w1 = 0, w2 = 0; g_nsaid = 0; brw_v.cur = 0; tick(100);
    for (int i = 0; i < 12; i++) {
        a_most = 0; bad += key(0) != 1; int row = 0; const long t = xrr_now_ms(); while (xrr_now_ms() - t < 30 + i * 30) { xrr_listen_tick(1); row |= xrr_listen_mark() != 0; usleep(4000); }
        bad += key(2) != 2; row |= xrr_listen_mark() != 0; tick(i % 3 ? 30 : 600); heard += a_most > 0; bad += row;
    }
    brw_v.cur = 2; key(0); tick(300); bad += key(2) != 2; brw_v.cur = 7; key(0); tick(300); bad += key(2) != 2; brw_v.cur = 0; tick(300);
    snprintf(msg, sizeof msg, "14 presses of 30 to 360 ms, also on a song it can not play: each is given back whole, %d of them heard, no word (%d)", heard, bad); CHECK(!bad && !heard && !g_nsaid && closed(), msg);
    bad = heard = 0;
    for (int i = 0; i < 80; i++) {
        a_most = 0; key(0); const long t = xrr_now_ms(); while (xrr_now_ms() - t < LS_HOLD_MS - 12 + i % 24) { if (i & 1) xrr_listen_tick(1); usleep(500); }
        const int is = key(2); usleep(60000); brief += is == 2; if (is == 2) heard += a_most > 0; else bad += is != 1;
        wait_for(closed, 500);
    }
    snprintf(msg, sizeof msg, "80 presses let go within 12 ms of the border: %d short ones, %d of these heard", brief, heard); CHECK(!bad && !heard && brief > 5 && brief < 75, msg);
    bad = xrr_listen_waits(&w1, RRP_KEY_CALLNEXT, 1, 0, 1) != 0; bad += xrr_listen_waits(&w1, RRP_KEY_CALLNEXT, 1, 0, 0) != 1; bad += xrr_listen_waits(&w2, RRP_KEY_CALLNEXT, 1, 0, 0) != 1; key(0); tick(100);
    bad += xrr_listen_waits(&w1, RRP_KEY_CALLNEXT, 1, 2, 0) != 2; bad += xrr_listen_waits(&w2, RRP_KEY_CALLNEXT, 1, 2, 0) != 2; bad += key(2) != 2; bad += xrr_listen_waits(&w1, RRP_KEY_CALLNEXT, 1, 2, 0) != 0;
    CHECK(!bad, "all who had the key before get the same answer, once; with SHIFT they have it at once");
    key(0); tick(50); xrr_listen_key(RRP_KEY_CALLNEXT, 2, 0, 1); tick(50); bad = key(2) != 2; bad += !wait_for(sounds, 3000); bad += xrr_listen_key(RRP_KEY_CALLNEXT, 2, 2, 1) != 1; bad += !wait_for(closed, 500);
    CHECK(!bad, "one side pressed short while the other is held: each its own");
}
static void t_hold(void)
{
    char msg[200]; pthread_t th;
    a_on = 1; pthread_create(&th, NULL, audio, NULL);
    brw_v.lvl = L_TRK; brw_v.cur = 0;
    CHECK(!xrr_listen_mark() && !xrr_listen_turn(1), "nothing is held: no word in the row, TURN is the cursor's");
    const long down = xrr_now_ms(); key(0); int ms = wait_for(sounds, 3000) ? (int)(xrr_now_ms() - down) : 0; tick(100);
    const int at = heard_place(), want = (int)ls_place_start(&(struct ls_place){ .ms = 60000 }); unsigned mark = xrr_listen_mark();
    snprintf(msg, sizeof msg, "held: heard after about %d ms, from second %d", ms, at / 1000);
    CHECK(ms >= LS_HOLD_MS && ms < 1500 && at >= want && at < want + 1500 && mark >> 24 == W_LISTENING, msg);
    xrr_listen_turn(2); usleep(60000); wait_for(sounds, 2000); usleep(60000); const int on = heard_place();
    snprintf(msg, sizeof msg, "two steps on while it is held: from second %d to %d", at / 1000, on / 1000);
    CHECK(on > at + 4500 && on < at + 8000, msg);
    key(2); usleep(60000); a_n = 0; a_rec = 1; usleep(40000); a_rec = 0; float left = 0; for (int i = 0; i < a_n; i++) if (fabsf(a_got[i]) > left) left = fabsf(a_got[i]);
    CHECK(left == 0 && wait_for(closed, 300) && !xrr_listen_mark(), "let go: silent, the file is closed, the row is as before");
    snprintf(msg, sizeof msg, "no click: the largest step between two samples was %.5f of full scale", a_step); CHECK(a_step < 0.004f, msg);
    /* as loud as a deck, or as what is in the headphones when that is quieter */
    a_other = 20; usleep(300000); key(0); wait_for(sounds, 3000); const float low = g_level; key(2); wait_for(closed, 500);
    a_other = 990; usleep(100000); a_most = 0; key(0); wait_for(sounds, 3000); usleep(100000); const float high = g_level; key(2); wait_for(closed, 500); a_other = 0;
    snprintf(msg, sizeof msg, "beside a quiet song %.2f as loud, beside a loud one %.2f, and the sum never past full scale (%.3f)", low, high, a_most);
    CHECK(low < 0.6f && low >= 0.35f && high == 1.f && a_most <= 1.f, msg);
    /* the decks first */
    g_needs = 1; key(0); tick(100); int r0 = g_reads; tick(1300); const unsigned w = xrr_listen_mark() >> 24; int r1 = g_reads; g_needs = 0; const int came = wait_for(sounds, 3000);
    CHECK(r1 == r0 && w == W_WAIT && came, "a deck needs the stick: not one read meanwhile, the row says why, then it plays"); key(2); wait_for(closed, 500);
    g_xd = 1; r0 = g_reads; key(0); tick(1300); int r2 = g_reads, w2 = xrr_listen_mark() >> 24; g_xd_why = XD_W_STICK; const int broke = wait_for(sounds, 3000); key(2); wait_for(closed, 500); g_xd = g_xd_why = 0;
    CHECK(r2 == r0 && w2 == W_WAIT && broke, "deck 3 reads its song: it waits; that song broke off when its stick was pulled: it plays");
    g_needs = g_alone = 1; key(0); const int mem = wait_for(sounds, 3000); key(2); wait_for(closed, 500); g_needs = g_alone = 0; CHECK(mem, "a deck that plays from memory needs no stick: it plays");
    /* gone in the middle, each its own way */
    int bad = 0; const int f0 = g_reads;
    xrr_listen_key(RRP_KEY_USBSTOP, 0, 0, 0); bad += !wait_for(closed, 300); key(2);
    key(0); wait_for(sounds, 3000); g_list = 0; bad += !wait_for(closed, 300) * 2; g_list = 1; key(2);
    key(0); wait_for(sounds, 3000); g_mods = 0; bad += !wait_for(closed, 300) * 4; g_mods = 1; key(2);
    key(0); wait_for(sounds, 3000); brw_v.cur = 1; bad += !wait_for(closed, 300) * 8; key(2);
    brw_v.cur = 0; key(0); wait_for(sounds, 3000); g_nsaid = 0; g_pull = 1; bad += !wait_for(said, 3000) * 16; bad += !wait_for(closed, 300) * 32; g_pull = 0; key(2); bad += strcmp(g_said, "THE STICK IS OUT") ? 64 : 0;
    snprintf(msg, sizeof msg, "USB STOP, the list closed, mods off, another row, the stick pulled: closed within 0.3 s (%d)", bad); CHECK(!bad && g_reads > f0, msg);
    g_nsaid = 0; brw_v.cur = 2; key(0); wait_for(said, 2000); CHECK(!strcmp(g_said, "NO PREVIEW OF THIS FILE"), "a file it cannot read: said in one line"); key(2);
    g_nsaid = 0; brw_v.cur = 7; key(0); wait_for(said, 2000); CHECK(!strcmp(g_said, "NO PREVIEW NOW") && !ls_held, "no song there: said"); key(2);
    int kept = xrr_listen_key(RRP_KEY_CALLNEXT, 2, 0, 0) + xrr_listen_key(RRP_KEY_CALLNEXT, 2, 2, 0); g_set = 0; listen_poll(); kept += xrr_listen_key(RRP_KEY_CALLNEXT, 2, 0, 1) + xrr_listen_here(0); g_set = 1; listen_poll();
    CHECK(!kept, "outside our list, with SHIFT, or switched off, the key is the player's");
    /* without a hand on the key: the row Listen in the list's menu */
    brw_v.cur = 0; bad = !xrr_listen_start(); bad += !wait_for(sounds, 3000) * 2; tick(100); bad += (xrr_listen_mark() >> 24 != W_LISTENING) * 4; tick(900); bad += !sounds() * 8;
    bad += (xrr_listen_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, 1) != 1 || xrr_listen_key(RRP_KEY_KNOB, 0, RRP_OP_UP, 1) != 1) * 16; bad += !wait_for(closed, 300) * 32; bad += (xrr_listen_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, 1) != 0) * 64;
    snprintf(msg, sizeof msg, "Listen from the menu: it plays on by itself, PUSH ends it and does nothing else, the next PUSH is the list's (%d)", bad); CHECK(!bad, msg);
    xrr_listen_start(); wait_for(sounds, 3000); bad = xrr_listen_key(RRP_KEY_LOAD, 1, RRP_OP_DOWN, 1); bad += !wait_for(closed, 300) * 2; xrr_listen_start(); wait_for(sounds, 3000); g_list = 0; bad += !wait_for(closed, 300) * 4; g_list = 1; CHECK(!bad, "LOAD ends it and loads; no list, no sound");
    /* the rekordbox button: a press plays, the next one stops; the player's with SHIFT, elsewhere, switched off and with rekordbox on a computer */
#define RB(op, list) xrr_listen_key(RRP_KEY_REKORDBOX, 0, op, list)
    brw_v.cur = 0; tick(400); bad = xrr_listen_lamp() != 1; bad += (RB(0, 1) != 1 || RB(1, 1) != 1 || RB(2, 1) != 1) * 2; bad += !wait_for(sounds, 3000) * 4; tick(900); bad += (!sounds() || xrr_listen_lamp() != 2) * 8;
    bad += (RB(0, 1) != 1 || RB(2, 1) != 1) * 16; bad += !wait_for(closed, 300) * 32; bad += (xrr_listen_lamp() != 1 || xrr_listen_end()) * 64; RB(0, 1); RB(2, 1); wait_for(sounds, 3000); bad += !xrr_listen_end() * 128; bad += !wait_for(closed, 300) * 256;
    snprintf(msg, sizeof msg, "rekordbox in the list: on, off, its lamp; PUSH and BACK end it once (%d)", bad); CHECK(!bad, msg);
    bad = RB(0, 0) + RB(2, 0); g_set = 0; listen_poll(); bad += RB(0, 1) + RB(2, 1); g_set = 1; listen_poll(); g_list = 0; bad += RB(0, 1) + RB(2, 1); g_list = 1; g_computer = 1; bad += RB(0, 1) + RB(2, 1); g_computer = 0;
    for (g_rb = 1; g_rb < 4; g_rb += 2) { usleep(260000); bad += RB(0, 1) + RB(2, 1) + xrr_listen_lamp(); } g_rb = 0; bad += !closed() + (ls_held != 0); tick(300); bad += xrr_listen_lamp() != 1; xrr_listen_tick(0); bad += xrr_listen_lamp() != 0;
    CHECK(!bad, "with SHIFT, no list, preview off, as a controller, or rekordbox on a computer there or coming: the press and the lamp are the player's");
    g_used = g_hints = 0; brw_v.cur = 1; tick(200); bad = xrr_listen_hint(); tick(1700); bad += !xrr_listen_hint() * 2; brw_v.cur = 0; tick(100); bad += xrr_listen_hint() * 4; tick(1700); key(0); wait_for(sounds, 3000); tick(100); bad += xrr_listen_hint() * 8; key(2); wait_for(closed, 500); tick(1800); bad += xrr_listen_hint() * 16; CHECK(!bad, "how to do it is said when the cursor rests, and not any more once it was used");
    t_brief();
    /* hands that do not wait */
    unsigned r = 11; g_slow = 3; g_nsaid = 0;
    for (int i = 0; i < 400; i++) { brw_v.cur = (int)(RND % 2); key(0); for (int k = (int)(RND % 6); k > 0; k--) { xrr_listen_tick(1); if (RND % 3 == 0) xrr_listen_turn((int)(RND % 5) - 2); usleep(RND % 9000); } key(2); if (RND % 4 == 0) usleep(RND % 30000); }
    g_slow = 0; CHECK(wait_for(closed, 2000) && !g_nsaid && !m_handles, "400 presses without rest: nothing stays open, and no word about it");
    brw_v.cur = 1; key(0); CHECK(wait_for(sounds, 3000), "and then it plays as ever"); key(2); wait_for(closed, 500);
    a_on = 0; pthread_join(th, NULL);
}
int main(void)
{
    songs_make();
    g_l.n = 3; g_l.t = g_t; g_l.kind = 2; snprintf(g_l.dir, sizeof g_l.dir, "%s", song_path("")); g_l.pool = (char *)"\0s16.wav\0cbr.mp3\0m4a";
    g_t[0].path = 1; g_t[1].path = 9; g_t[2].path = 17; for (int i = 0; i < 3; i++) g_t[i].secs = 60;
    CHECK(!listen_init() && ls_out_known(), "it starts with the known code");
    t_dec(); t_broken(); t_place(); t_hold();
    RESULT();
}
