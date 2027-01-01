/* host_sleep_keep_cases.h -- real keep eligibility driving the real sleep poll.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Included by host_sleep_test.c, after its screen fixtures. kp_song and kp_wants
 * are production code; next_song() and xrr_keep_copying() are production keep.c.
 * The player's file and the rescue-only helpers are stand-ins: this fixture does
 * not pretend to run a real disk read. It deliberately distinguishes eligibility
 * from actual reading.
 */
#undef GET
#undef SET
#undef LIS_FILE
#define LIS_FILE 0x338u
#undef LIS_PATH
#define LIS_PATH 8u
#undef PCMR_FILE
#define PCMR_FILE 8u
#undef WAV_STREAM_OFF
#define WAV_STREAM_OFF 8u
#undef READER_FILE
#define READER_FILE 0x698u
#undef PE_CELL
#define PE_CELL ((uintptr_t)&t_pe)
#undef PE_PLAYERS
#define PE_PLAYERS 16
#define FIRST 4u
#define KP_STORE 32u
#define KP_NEAR 3u
#define KP_BACK 3u
#define KP_ENOUGH 1u
#define ONE_SONG 32u
#define LONG_SONG 16u
#define SECOND 8u
#define LEAST 4u
#define LEAVE_MB 80
#define LOW_MB 80
#define KEEP_SPARE 1
#define FAR_BEHIND 0x20000u
#define KP_PIECE 65536u
#define KP_DUP(f) (t_piece_fd >= 0 ? t_piece_fd++ : -1)
#define KP_REOPEN(fd) (fd)
#define KP_READ(fd, p, n) t_piece_read((fd), (p), (n))
#define KP_CLOSE(fd) ((void)(fd))
#define KP_FCLOSE(f) ((void)(f))
#define KP_END(fd) t_file_size
#define KP_SEEK(fd, to) (0)
#define KP_UNCACHE(fd, from, n) ((void)0)
#define KP_OPEN(path) (-1)
#define KP_THERE(path) (1)
#define KP_DROP(p) ((void)(p))
static int t_piece_fd = -1, t_piece_reads;
static volatile int t_piece_hold;
static size_t t_piece_read(int fd, void *p, size_t n) { (void)fd; memset(p, 0x5a, n); __atomic_add_fetch(&t_piece_reads, 1, __ATOMIC_RELEASE); while (__atomic_load_n(&t_piece_hold, __ATOMIC_ACQUIRE)) usleep(1000); return n; }
static uintptr_t t_pe;
static uint64_t t_file_size = 16 * KP_PIECE;
#include "keep_layout.h"
#include "../src/mods/keep/keep_core.c"
#undef GET
#undef SET
static int t_real_usleep;
static void t_calm(unsigned us) { if (t_real_usleep) { usleep(us); return; } if (us > 500) us = 500; usleep(us); }
#define usleep(us) t_calm(us)
#include "../src/mods/keep/keep.c"
static void *read_thread(void *arg) { (void)arg; reader_turn(); return NULL; }
#undef GET
#undef SET
#undef usleep

/* Only keep.c's static policy and reader paths need these other keep modules. */
static int t_playing[2] = { 1, 1 }, t_busy = 1, t_loading;
#define g_own g_rescue_own
#define STOCK RESCUE_STOCK
#include "../src/mods/keep/keep_rescue.c"
#undef g_own
#undef STOCK
#undef GET
#undef SET
#include "../src/mods/keep/keep_find.c"
#undef GET
#undef SET
#include "../src/mods/keep/keep_limit.c"
#undef GET
#undef SET
#include "../src/mods/keep/keep_stop.c"
#include "../src/ui/ui.h"
#define STOCK RESCUE_STOCK_VIEW
#include "../src/mods/keep/keep_sign.c"
#undef STOCK
#undef usleep
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = 18; *kind = 2; *id = (uint32_t)(d + 1); return 0; }
int rrp_media_kind(const char *p) { (void)p; return 2; }
int rrp_deck_path(int d, char *o, size_t n) { (void)d; snprintf(o, n, "/usb/made-up"); return 0; }
int xd_mem_left_mb(void) { return 128; }
int xd_count(void) { return 2; }
int xd_get(int x, struct xd_info *o) { (void)x; memset(o, 0, sizeof *o); o->state = t_loading ? XD_LOADING : XD_PLAYING; o->loaded = t_loading ? 0 : 1000; return 0; }
void xd_real_deck(int d, struct xd_real *o) { (void)d; memset(o, 0, sizeof *o); o->needs = t_busy; o->ahead = PLENTY_AT; o->playing = t_playing[d & 1]; }
int rrp_deck_status(int d, struct rrp_status *o) { (void)d; memset(o, 0, sizeof *o); return 0; }
int kp_plays(int d) { return t_playing[d & 1]; }
int kp_place(int d) { (void)d; return 0; }
int kp_ahead(int d) { (void)d; return PLENTY_AT; }
int kp_sure(int d) { (void)d; return PLENTY_AT; }
int kp_sleeps(int d) { (void)d; return 0; }
int kp_decode(int d) { (void)d; return 0; }
int kp_beat_frames(int d) { (void)d; return 20000; }
uint32_t kp_which(int d) { return (uint32_t)(d + 1); }
int kp_frames(int d) { (void)d; return 44100 * 300; }
int kp_frame_of(int d, uint32_t page, uint32_t byte, uint32_t size) { (void)d; (void)page; (void)size; return (int)byte; }
uint32_t kp_byte_of(int d, uint32_t page, int32_t frame, uint32_t size) { (void)d; (void)page; (void)size; return (uint32_t)frame; }
int kp_start(int d, int32_t from, int32_t to, int *kind) { (void)d; (void)from; (void)to; (void)kind; return -1; }
int kp_loop(int d, int32_t *in, int32_t *out) { (void)d; *in = *out = 0; return 0; }
int kp_saved(int d, int32_t *in, int32_t *out) { (void)d; *in = *out = 0; return 0; }
int kp_long(int d, int32_t from, int32_t to, int beats, uint32_t ms[2]) { (void)d; (void)from; (void)to; (void)beats; ms[0] = ms[1] = 0; return 0; }
int xrr_warn_say(const struct xrr_warn *w) { (void)w; return 1; }
void xrr_warn_done(const char *id) { (void)id; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; memset(o, 0, n); return -1; }
int xrr_cfg_on(const char *key, int def) { return !strcmp(key, "keep_songs") || !strcmp(key, "rescue_jump") ? 1 : def; }
int xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t n) { (void)kind; (void)id; snprintf(title, n, "Made Up"); snprintf(artist, n, "Studio"); return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; (void)seen; memset(o, 0, sizeof *o); return 0; }
int rrp_stock_play_screen(void) { return 1; }
const char *rrp_stock_elsewhere(void) { return NULL; }
int xrr_page_open(void) { return 0; }
int xrr_cdjview_shows_any(void) { return 0; }
void ui_fill(const ui_surface *s, int x, int y, int w, int h, uint16_t c) { (void)s; (void)x; (void)y; (void)w; (void)h; (void)c; }
int ui_text(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t fg, uint16_t bg) { (void)s; (void)y; (void)f; (void)fg; (void)bg; return x + 8 * (int)strlen(t); }
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; (void)n; return 0; }
int xrr_inline_hook(uint32_t target, uint32_t a, uint32_t b, void *fn, void **orig) { (void)target; (void)a; (void)b; (void)fn; (void)orig; return 0; }
int xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *what) { (void)what; }
int xrr_deckc_short(void) { return 0; }
int xrr_movie_reads(void) { return 0; }
void xd_stick_goes(int kind) { (void)kind; }

/* The production screen saver sees two loaded but stopped stock decks and two
 * loaded but stopped extra decks. It sees no mocked copy-activity boolean. */
static void sleep_keep_cases(void)
{
    t_four = 1; t_no = NULL; t_no_mgr = 0; t_rec = 0; t_play = 0;
    t_aurora = "off"; t_deep_set = NULL; t_busy = 1; t_loading = 0;
    t_playing[0] = t_playing[1] = 0;
    memset(kp_songs, 0, sizeof kp_songs);
    struct kp_song *k = &kp_songs[0];
    k->used = 1; k->deck = 0; k->kind = 2; k->stream = 0x40000; k->state = KP_COPY;
    k->size = 16 * KP_PIECE; k->pieces = 16; k->cap = 16; k->all = 1;
    k->at[0] = 1; k->held = 1;
    SET(g_on, 1);
    CHECK(kp_wants(k) == 1 && next_song() == k && !xrr_keep_copying(), "SK1 real keep state: eligibility for a partial copy is not actual copy activity");
    tick(65);
    CHECK(dark(), "SK2 four decks, songs loaded but stopped: a partial copy waiting for the stick does not block the saver");
    t_busy = 0; tick(65);
    CHECK(dark(), "SK3 a copy waiting with no actual progress does not keep the screen awake either");
    t_piece_fd = 1; t_piece_reads = 0; kp_open_store(); reader_turn();
    CHECK(t_piece_reads == 1 && GET(k->held) == 2 && k->at[1] != 0 && xrr_keep_copying(), "SK4 an unobstructed reader_turn really reads a piece and publishes copy activity");
    tick(1); CHECK(!dark(), "SK5 the next 1 s sleep poll sees that activity and wakes");
    k->cap = 0; tick(65);
    CHECK(dark(), "SK6 with copying finished, its pending next piece is not a permanent blocker");
    k->cap = 16; t_piece_reads = 0; reader_turn(); tick(1);
    CHECK(t_piece_reads == 1 && !dark() && xrr_keep_copying(), "SK7 a later actual piece read also wakes the next poll");
    k->cap = 0; tick(65); CHECK(dark(), "SK8 and the idle timer runs after that actual read too");
    k->cap = 16; t_piece_reads = 0; reader_turn(); tick(1);
    CHECK(t_piece_reads == 1 && xrr_keep_copying(), "SK9 the real reader's short post-read idle turn still publishes activity");
    k->cap = 0; tick(65); CHECK(dark(), "SK10 but a stopped reader cannot hold the saver off indefinitely");
    k->cap = 16; t_piece_reads = 0; t_piece_hold = 1; t_real_usleep = 1; pthread_t th; pthread_create(&th, NULL, read_thread, NULL);
    while (!__atomic_load_n(&t_piece_reads, __ATOMIC_ACQUIRE)) usleep(1000);
    tick(1); CHECK(!dark(), "SK11 a genuinely blocked file read wakes the first poll");
    tick(3); CHECK(!dark() && xrr_keep_copying() && GET(k->busy), "SK12 and still blocks sleep beyond two seconds of the actual file operation");
    __atomic_store_n(&t_piece_hold, 0, __ATOMIC_RELEASE); pthread_join(th, NULL); t_real_usleep = 0;
    tick(58); CHECK(!dark(), "SK13 releasing that read does not immediately black the screen again");
    tick(7); CHECK(dark(), "SK14 it comes after the normal idle interval");
    k->cap = 0; tick(65);
    CHECK(dark() && !next_song() && !xrr_keep_copying(), "SK15 no memory allocation left: kp_wants is zero and sleep still runs");
    k->cap = 16; k->again = xrr_now_ms() + 10000; tick(3);
    CHECK(dark() && next_song() == NULL, "SK16 a failed read's retry delay is not copying activity");
    k->again = 0; k->state = KP_FAILED; tick(65);
    CHECK(dark() && next_song() == NULL, "SK17 a failed copy is not a blocker");
    k->state = KP_WHOLE; k->held = k->pieces; for (uint32_t i = 0; i < k->pieces; i++) k->at[i] = (uint16_t)(i + 1); tick(65);
    CHECK(dark() && next_song() == NULL, "SK18 a complete copy is not a blocker");
    t_playing[0] = 1; t_no = "a deck plays, loads or is held"; tick(65);
    CHECK(!dark() && log_has("a deck plays, loads or is held"), "SK19 stock playback remains a real blocker");
    t_playing[0] = 0; t_no = NULL; tick(59);
    CHECK(!dark(), "SK20 ending playback starts a fresh idle interval, not an immediate black screen");
    tick(7); CHECK(dark(), "SK21 the saver comes after the normal delay");
    hand(); CHECK(back(1000), "SK22 touch wake remains unchanged after the real keep states");
    t_loading = 1; t_no = "a deck plays, loads or is held"; tick(65);
    CHECK(!dark(), "SK23 a loading deck remains blocked");
    t_loading = 0; t_no = NULL; t_rec = 1; tick(65);
    CHECK(!dark() && log_has("recording"), "SK24 recording remains blocked");
    t_rec = 0; t_playing[0] = t_playing[1] = 0; tick(65);
    CHECK(dark(), "SK25 after real blockers end, stopped decks can sleep again");
    t_deep_set = "1 min"; tick(70); CHECK(GET(g_deep), "SK26 deep sleep still follows the black screen");
    hand(); CHECK(back(1000) && !GET(g_deep), "SK27 touch wake still ends deep sleep");
}
