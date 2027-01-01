/* host_keep_test.c -- ExtendRR: a deck's song in memory (src/mods/keep) against a stick that goes at the worst moments.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's stream is played here word for word (LocalInputStream::read 0x364a8, setPosition 0x363ec): a short read when the stick
 * is gone, the page thread that never comes back from it. Each stick has songs of its own under the same names and with the same
 * sizes, so a byte from the wrong stick is seen. A picture of who holds what open on a stick says whether USB STOP could let it go.
 */
#include "host.h"
#undef LIS_FILE
#define LIS_FILE 0x338u                                                          /* a pointer is 8 bytes here */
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
#undef USM_PLAYER
#define USM_PLAYER 0x400u
#undef UIP_EMRESULT
#define UIP_EMRESULT ((uintptr_t)s_answer)
#undef LIS_READ
#define LIS_READ ((uintptr_t)st_read)
#undef LIS_D0
#define LIS_D0 ((uintptr_t)st_d0)
#undef DJIF_CELL
#define DJIF_CELL ((uintptr_t)&t_dj)
#undef DJ_EMLOOP
#define DJ_EMLOOP ((uintptr_t)s_loop)
#undef EMLOOP_BEATS
#define EMLOOP_BEATS ((uintptr_t)t_beats)
#undef DJ_BEATLOOP
#define DJ_BEATLOOP ((uintptr_t)s_beatloop)
#undef DJ_LOOPCUT
#define DJ_LOOPCUT ((uintptr_t)s_loopcut)
#undef DJ_LOOPEXIT
#define DJ_LOOPEXIT ((uintptr_t)s_loopexit)
#undef DJ_SAVELOOP
#define DJ_SAVELOOP ((uintptr_t)s_saveloop)
#undef DJ_SAVECLEAR
#define DJ_SAVECLEAR ((uintptr_t)s_saveclear)
#define FAR_BEHIND 0x20000u
#define FIRST     4u
static int g_spare;                                                              /* 0 = no more than before for a long song */
#define KEEP_SPARE __atomic_load_n(&g_spare, __ATOMIC_SEQ_CST)
#define KP_STORE  72u                            /* 4.5 MB for all; a song of more than 2 MB is not kept whole here, but 1 MB of it */
#define KP_NEAR   3u
#define KP_BACK   3u
#define KP_ENOUGH 1u
#define ONE_SONG  32u
#define LONG_SONG 16u
#define SECOND    8u
#define LEAVE_MB  80
static int g_least = 999;                        /* the small part for which the reserve gives a little: not in this world, but where it is asked for (G1) */
#define LEAST     4u
#define LEAST_MB  __atomic_load_n(&g_least, __ATOMIC_SEQ_CST)
#define LOW_MB    80                             /* 1 MB too little: 1 MB goes back, no more */
static uintptr_t t_pe, t_dj = 77; static uint16_t t_beats[2] = { 4, 1 };
static int s_loopexit(uintptr_t dj, int deck, int x), s_saveloop(uintptr_t dj, int deck, const uint32_t *cue), s_saveclear(uintptr_t dj, int deck);
static int s_loop(uintptr_t dj, int deck), s_beatloop(uintptr_t dj, int deck, const uint16_t *n, int q, int zero), s_loopcut(uintptr_t dj, int deck, int half);
static int st_read(void *s, void *buf, int n);
static void *st_d0(void *s);
static void s_answer(uintptr_t player, int looping, int done);

/* ---- sticks: number, there or not, how many files are open on them ---- */
struct stick { int here, open; };
static struct stick g_stick[8]; static int g_port = 1;                            /* which one is in USB1 */
struct h { int stick, song; long at; };                                          /* an open file, the player's or ours */
static struct h g_h[64]; static int g_used[64];
static void (*g_mid)(void);                                                      /* done once, in the middle of the next read */
static int g_slow_us, g_cut = -1, g_reads;                                       /* g_cut: so many reads, then the stick goes in the middle of one */
#define A(x) __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define S(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
static uint8_t song_byte(int stick, int song, long at) { uint32_t x = (uint32_t)((at / 7 + 1) * 2654435761u) ^ (uint32_t)(stick * 40503 + song * 7919); x ^= x >> 13; return (uint8_t)(x + at); }
static long song_len(int song) { return 300001 + song * 77777; }
static int s_open(int st, int song)
{
    if (!A(g_stick[st].here)) return -1;
    for (int i = 3; i < 64; i++) { int z = 0; if (__atomic_compare_exchange_n(&g_used[i], &z, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) { g_h[i] = (struct h){ st, song, 0 }; __atomic_add_fetch(&g_stick[st].open, 1, __ATOMIC_SEQ_CST); return i; } }
    abort();
}
static int s_close(int fd);
static int s_reopen(int held) { int fd = s_open(g_h[held].stick, g_h[held].song); s_close(held); return fd; }
static long s_get(int fd, void *p, size_t n)
{
    struct h *h = &g_h[fd]; long left = song_len(h->song) - h->at; int cut = 0;
    __atomic_add_fetch(&g_reads, 1, __ATOMIC_SEQ_CST);
    if (A(g_cut) >= 0 && __atomic_sub_fetch(&g_cut, 1, __ATOMIC_SEQ_CST) == 0) cut = 1;
    if (!A(g_stick[h->stick].here)) return -1;
    if ((long)n > left) n = (size_t)left;
    if (cut) { S(g_stick[h->stick].here, 0); n /= 3; }
    if (A(g_slow_us)) usleep((useconds_t)A(g_slow_us));
    if (g_mid) { void (*f)(void) = g_mid; g_mid = NULL; f(); }
    for (size_t i = 0; i < n; i++) ((uint8_t *)p)[i] = song_byte(h->stick, h->song, h->at + (long)i);
    h->at += (long)n;
    return (long)n;
}
static int s_close(int fd) { __atomic_sub_fetch(&g_stick[g_h[fd].stick].open, 1, __ATOMIC_SEQ_CST); S(g_used[fd], 0); return 0; }
#define KP_DUP(f)         s_open(g_h[(int)(intptr_t)(f)].stick, g_h[(int)(intptr_t)(f)].song)
#define KP_REOPEN(fd)     s_reopen(fd)
#define KP_READ(fd, p, n) s_get(fd, p, n)
static int s_named(const char *p) { int song; return sscanf(p, "/usb/song%d", &song) == 1 ? song : -1; }      /* by its name: on whatever stick is in the socket now */
#define KP_OPEN(path)     s_open(A(g_port), s_named(path))
#define KP_THERE(path)    (A(g_stick[A(g_port)].here) != 0)
#define KP_CLOSE(fd)      s_close(fd)
#define KP_FCLOSE(f)      s_close((int)(intptr_t)(f))
#define KP_END(fd)        song_len(g_h[fd].song)
#define KP_SEEK(fd, to)   (g_h[fd].at = (long)(to))
#define KP_UNCACHE(fd, from, n) (void)0
#define KP_DROP(p)        memset(p, 0xee, KP_PIECE)                              /* on the unit it is zeros: nobody may look any more */
#define KEEP_LEAVING 1                           /* all steps, whatever keep.h says */
#include "keep_layout.h"
#include "../src/mods/keep/keep_core.c"
static void t_calm(int us) { usleep((useconds_t)(us > 500 ? 500 : us)); }
#define usleep(us) t_calm(us)
#undef GET
#undef SET
static void moves(int ms);                                                       /* the decks play on */
#define KR_NAP() (later(1), moves(1))
#include "../src/mods/keep/keep_rescue.c"
#undef GET
#undef SET
#include "../src/mods/keep/keep_find.c"
#undef GET
#undef SET
#include "../src/mods/keep/keep_limit.c"
#undef GET
#undef SET
#include "../src/mods/keep/keep.c"
#undef GET
#undef SET
#include "../src/ui/ui.h"
#include "../src/mods/keep/keep_sign.c"
static char t_mounts[200] = "/dev/null"; static int g_goes; void xd_stick_goes(int kind) { g_goes += kind; }
#define KU_MOUNTS t_mounts
#include "../src/mods/keep/keep_stop.c"
#undef usleep

/* ---- the player's stream ---- */
struct lis { uintptr_t vt; char path[0x316]; uint8_t pad[0x380 - 8 - 0x316]; };
#define L_POS(s)  (*(int64_t *)((char *)(s) + LIS_POS))
#define L_LEN(s)  (*(int64_t *)((char *)(s) + LIS_LEN))
#define L_FILE(s) (*(void **)((char *)(s) + LIS_FILE))
#define L_SEEK(s) (*((uint8_t *)(s) + LIS_SEEK))
/* From a small pool, so an address comes back soon as another song's; and never unmapped, as rrp_peek (which cannot fault on the unit)
 * looks at objects that may be gone */
static struct lis g_pool[4]; static int g_pool_used[4];
static struct lis *st_new(int song)
{
    struct lis *s = NULL;
    for (int i = 0; i < 4 && !s; i++) { int z = 0; if (__atomic_compare_exchange_n(&g_pool_used[i], &z, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) s = &g_pool[i]; }
    memset(s, 0, sizeof *s);
    int fd = s_open(A(g_port), song); if (fd < 0) { S(g_pool_used[s - g_pool], 0); return NULL; }
    s->vt = LIS_VPTR; L_FILE(s) = (void *)(intptr_t)fd; L_LEN(s) = song_len(song); snprintf((char *)s + LIS_PATH, 40, "/usb/song%d", song);
    return s;
}
static int st_read(void *s, void *buf, int n)
{
    int fd = (int)(intptr_t)__atomic_load_n(&L_FILE(s), __ATOMIC_SEQ_CST);
    if (!fd) return 0;
    if (L_SEEK(s)) { if (!A(g_stick[g_h[fd].stick].here)) return 0; g_h[fd].at = (long)L_POS(s); L_SEEK(s) = 0; }
    long r = s_get(fd, buf, (size_t)n); if (r < 0) r = 0;
    __atomic_store_n(&L_POS(s), L_POS(s) + r, __ATOMIC_RELAXED);
    return (int)r;
}
static void st_seek(void *s, int64_t to) { if (to > L_LEN(s)) to = L_LEN(s); if (to != L_POS(s)) L_SEEK(s) = 1; __atomic_store_n(&L_POS(s), to, __ATOMIC_RELAXED); }
static void *st_d0(void *s) { int fd = (int)(intptr_t)L_FILE(s); if (fd) s_close(fd); S(g_pool_used[(struct lis *)s - g_pool], 0); return s; }

/* ---- the rest of the player, as far as keep.c looks at it ---- */
struct tdeck { uintptr_t player[64], reader[8], owner[0x700 / 8], file[8]; uint8_t page[0x760]; uint8_t ui[0x40]; int state, kind; uint32_t id; };
static struct tdeck g_d[2]; static uintptr_t g_players[2], g_pe[4];
static uint8_t g_mgr[0x420]; static int g_answers[2], g_muted[2], g_stock_unload[2], g_mem = 245, g_xd, g_needs;
static uint32_t g_other_at, g_other;                                              /* another program: it has this word there */
__attribute__((no_sanitize("thread", "address"))) int rrp_peek(uint32_t a, void *o, size_t n)      /* on the unit the kernel copies */
{
    static const uint32_t W[][2] = { KEEP_CODE, KEEP_GONE_CODE, KEEP_BEAT_CODE, KEEP_LOOP_CODE, KEEP_SAVED_CODE, { DJ_BEATLOOP, DJ_BEATLOOP_W0 }, { DJ_BEATLOOP + 4, DJ_BEATLOOP_W1 }, { DJ_LOOPCUT, DJ_LOOPCUT_W0 }, { DJ_LOOPCUT + 4, DJ_LOOPCUT_W1 }, { LIS_SLOT_D0, LIS_D0 }, { LIS_SLOT_READ, LIS_READ }, { USM_UNLOAD, USM_UNLOAD_W0 }, { USM_UNLOAD + 4, USM_UNLOAD_W1 }, { DJ_EMLOOP, DJ_EMLOOP_W0 }, { DJ_EMLOOP + 4, DJ_EMLOOP_W1 }, { PLSK_MUTE, PLSK_MUTE_W0 }, { PLSK_MUTE + 4, PLSK_MUTE_W1 }, { UI_EMLOOP, UI_EMLOOP_W0 }, { UI_EMLOOP + 4, UI_EMLOOP_W1 }, { DB_DETACH, DB_DETACH_W0 }, { DB_DETACH + 4, DB_DETACH_W1 } };
    if (n == 4) n = sizeof(uintptr_t);                                            /* a word of the player's is a pointer's size here */
    if (g_other_at && a == g_other_at) { *(uintptr_t *)o = g_other; return 0; }
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i][0] == a) { *(uintptr_t *)o = W[i][1]; return 0; }
    if (a < 0x10000000u) return -1;
    for (size_t i = 0; i < n; i++) ((volatile uint8_t *)o)[i] = ((volatile uint8_t *)a)[i];
    return 0;
}
static int g_records; int rrp_stock_records(void) { return A(g_records); }           /* -1 = cannot tell */
static int g_film; int xrr_movie_reads(void) { return A(g_film); }                 /* a film fetches its next piece */
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = (uint32_t)A(g_d[d].state); *kind = A(g_d[d].kind); *id = A(g_d[d].id); return 0; }
static int g_path_kind;                                                           /* the stick the path names: 0 = none, as "/usb/song1" does */
int rrp_media_kind(const char *p) { (void)p; return A(g_path_kind); }
static int g_live;                                                                /* 1 = what is kept is missing there */
int xd_mem_left_mb(void) { return A(g_mem) - (A(g_live) ? (int)kp_held() / 16 : 0); }
int xd_count(void) { return A(g_xd); }
static int g_xd_state = XD_PLAYING, g_xd_loaded = 1000, g_xd_why;
int xd_get(int x, struct xd_info *o) { (void)x; memset(o, 0, sizeof *o); o->state = (uint8_t)A(g_xd_state); o->loaded = (uint32_t)A(g_xd_loaded); o->why = (uint8_t)A(g_xd_why); o->kind = 2; o->len = 44100 * 300; o->gen = 1; return 0; }
static int g_ahead[2] = { 770000, 770000 }, g_plays[2], g_bpm = 12800, g_loops[2], g_beat[2], g_on_loop[2], g_place[2], g_master = -1;      /* g_beat: the last loop's length */
void xd_real_deck(int d, struct xd_real *o) { memset(o, 0, sizeof *o); o->needs = A(g_needs); o->ahead = A(g_ahead[d]); o->playing = A(g_plays[d]); }
static uint32_t g_hot[8] = { RRP_NO_MS, RRP_NO_MS, RRP_NO_MS, RRP_NO_MS, RRP_NO_MS, RRP_NO_MS, RRP_NO_MS, RRP_NO_MS };
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->master = A(g_master) == d; for (int c = 0; c < 8; c++) o->hot[c].in_ms = A(g_hot[c]); return 0; }
/* g_sound: where a deck's decoded sound ends for good, frames, and then it moves; 0 = it stands at g_place, with g_ahead */
static int g_sound[2], g_in[2], g_silent[2], g_max = 770000, g_fill[2];           /* g_fill: so much is decoded again after a way back over more than the player keeps, 0 = all that fits */
/* g_sleepy: with the decoder as it is on the player. At the end of what is here it falls asleep (PcmReader::run 0x3bb98) and does not hear that the deck goes
 * back: the player's number for "decoded up to" stays the old one (g_stale). The engine plays the ten seconds it keeps for a saved loop, and then stands */
static int g_sleepy[2], g_stale[2];
/* g_sleepy 2: with its page thread, too, as read 0x3691c and run 0x37790 are: the decoder signals once and then looks every 10 ms whether the page is there
 * or the word is -1 (g_waits = it is in there); the page thread writes -1 and waits for the next signal. Between those two looks the keeper has its turn */
static int g_waits_[2], g_held[2];                       /* g_held: a hand on the platter. It plays and does not move, and its decoder goes on */
#define KEPT_10S 441000
int kp_sure(int d) { return A(g_stale[d]) ? A(g_stale[d]) : kp_place(d) + kp_ahead(d); }
int kp_ahead(int d) { if (A(g_stale[d])) return A(g_stale[d]) - A(g_place[d]); int end = A(g_sound[d]), n = end - A(g_place[d]); return !end ? A(g_ahead[d]) : n > (A(g_fill[d]) ? A(g_fill[d]) : g_max) ? (A(g_fill[d]) ? A(g_fill[d]) : g_max) : n > 0 ? n : 0; }
static int g_error[2], g_again[2]; int kp_sleeps(int d) { return A(g_error[d]) == PCMR_NOREAD; } int kp_decode(int d) { int no = PCMR_NOREAD, was = __atomic_compare_exchange_n(&g_error[d], &no, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED); g_again[d] += was; return was; }      /* the decoder's thread sleeps as long as it is not 0 */
int kp_plays(int d) { return A(g_plays[d]); }
int kp_place(int d) { return A(g_place[d]); }
int kp_frames(int d) { (void)d; return 44100 * 300; }
int kp_beat_frames(int d) { (void)d; return A(g_bpm) ? 44100 * 6000 / A(g_bpm) : 0; }
static int g_sav_in[2], g_sav_out[2];
int kp_loop(int d, int32_t *in, int32_t *out) { if (A(g_on_loop[d]) == 2) { *in = A(g_sav_in[d]); *out = A(g_sav_out[d]); return 1; } *in = A(g_sound[d]) ? A(g_in[d]) : A(g_place[d]); *out = *in + kp_beat_frames(d) * A(g_beat[d]); return A(g_on_loop[d]); }
static int t_latest(int32_t from, int32_t to, int every) { int n = to / every * every; return n >= from ? n : -1; }
int kp_start(int d, int32_t from, int32_t to, int *kind) { int one = kp_beat_frames(d), at = -1; for (*kind = 3; *kind && at < 0 && one; --*kind) if ((at = t_latest(from, to, one * (*kind == 3 ? 32 : *kind == 2 ? 4 : 1))) >= 0) return at; return -1; }
int kp_frame_of(int d, uint32_t page, uint32_t byte, uint32_t size) { int64_t n = size ? 44100ll * 300 * byte / size : 0; (void)page; if (n < kp_place(d) + kp_ahead(d)) n = kp_place(d) + kp_ahead(d); return n > 44100 * 300 ? 44100 * 300 : (int)n; }
static int g_sav[2], g_sav_in[2], g_sav_out[2], g_far_beats[2], g_begun[2], g_exits, g_clears;      /* the engine's saved loop: there is one, from, to; it has begun so often */
int kp_saved(int d, int32_t *in, int32_t *out) { *in = A(g_sav_in[d]); *out = A(g_sav_out[d]); return A(g_sav[d]); }
uint32_t kp_byte_of(int d, uint32_t page, int32_t frame, uint32_t size) { (void)page; int64_t n = (int64_t)size * frame / kp_frames(d); return n < 0 ? 0 : n > size ? size : (uint32_t)n; }
int kp_long(int d, int32_t from, int32_t to, int beats, uint32_t ms[2])
{
    int one = kp_beat_frames(d), end = one ? t_latest(from, to, one * 32) : -1; if (end < 0 || end - one * beats - 353 < from) return 0;
    ms[0] = (uint32_t)((int64_t)(end - one * beats) * 10 / 441) - 8; ms[1] = (uint32_t)((int64_t)end * 10 / 441) - 8; g_far_beats[d] = beats; return 1;
}
static void asks(struct kp_song *k, uint32_t at) { uint32_t p = GET(k->page); __atomic_store_n((uint32_t *)(uintptr_t)(p + PBS_AT), at, __ATOMIC_RELAXED); __atomic_store_n((int32_t *)(uintptr_t)(p + PBS_STATE), -1, __ATOMIC_SEQ_CST); }
static int t_hears(int d, uint32_t page) { (void)page; return kp_sleeps(d); }
static void moves(int ms)
{
    for (int d = 0; d < 2; d++) {
        if (!A(g_sound[d]) || !A(g_plays[d]) ) continue;
        int32_t in, out, was = kp_place(d); __atomic_add_fetch(&g_place[d], A(g_held[d]) ? 0 : ms * 441 / 10, __ATOMIC_SEQ_CST);
        if (A(g_sav[d]) && !A(g_on_loop[d]) && was < A(g_sav_in[d]) && kp_place(d) >= A(g_sav_in[d])) { S(g_in[d], A(g_sav_in[d])); S(g_beat[d], g_far_beats[d]); S(g_on_loop[d], 2); g_begun[d]++; }
        struct kp_song *sl = A(g_sleepy[d]) ? kp_of(d, 0) : NULL;
        if (sl && GET(sl->page) && A(g_waits_[d])) { if (GET(*(int32_t *)(uintptr_t)(GET(sl->page) + PBS_STATE)) == -1) { S(g_waits_[d], 0); S(g_error[d], PCMR_NOREAD); } }      /* 0 = it waits on, nobody signals again */
        else if (sl && GET(sl->page) && !A(g_stale[d]) && !A(g_fill[d]) && !A(g_error[d]) && kp_place(d) + g_max >= A(g_sound[d])) {
            if (A(g_sleepy[d]) == 2) { asks(sl, kp_end(sl) * KP_PIECE - 12288); S(g_waits_[d], 1); }      /* its last page is here, the next one is not */
            else { asks(sl, kp_end(sl) * KP_PIECE); S(g_error[d], PCMR_NOREAD); }
        }
        else if (sl && GET(sl->page) && A(g_sleepy[d]) == 2 && !A(g_error[d]) && GET(*(int32_t *)(uintptr_t)(GET(sl->page) + PBS_STATE)) == -1) S(g_error[d], PCMR_NOREAD);      /* awake: its next read hears the word */
        if (sl && A(g_stale[d])) {
            if (!A(g_error[d]) && !A(g_waits_[d])) { S(g_stale[d], 0); S(g_fill[d], 20000); }                 /* woken: it hears of the new place */
            else if (kp_loop(d, &in, &out) && kp_place(d) >= in + KEPT_10S) { S(g_place[d], in + KEPT_10S); g_silent[d]++; }
            continue;
        }
        if (sl && kp_loop(d, &in, &out) && kp_place(d) >= out && out - in > g_max && (A(g_error[d]) == PCMR_NOREAD || A(g_waits_[d]))) { S(g_stale[d], A(g_sound[d])); S(g_place[d], kp_place(d) - out + in); continue; }
        if (kp_loop(d, &in, &out) && kp_place(d) >= out && out <= A(g_sound[d])) {
            S(g_place[d], kp_place(d) - out + in);
            struct kp_song *k = kp_of(d, 0); if (out - in > g_max) { S(g_fill[d], 20000); if (k && GET(k->page)) asks(k, kp_end(k) * KP_PIECE); }      /* as the player: decoded anew from there, and for a moment its page thread still stands where it found nothing */
        } else if (A(g_fill[d])) {
            struct kp_song *k = kp_of(d, 0); S(g_fill[d], A(g_fill[d]) + ms * 44 * 3); if (A(g_fill[d]) > 160000 && k && GET(k->page)) asks(k, 0);
            if (A(g_fill[d]) > g_max) S(g_fill[d], 0);
        }
        if (kp_place(d) + READY_AHEAD > A(g_sound[d]) && A(g_sound[d]) < kp_frames(d)) g_silent[d]++;      /* the engine stands still 200 ms before the end of what is decoded */
    }
}
static int g_cuts;
static int a_loop(int deck, int beats) { S(g_beat[deck], beats); S(g_in[deck], A(g_place[deck])); S(g_on_loop[deck], 1); __atomic_add_fetch(&g_loops[deck], 1, __ATOMIC_SEQ_CST); return 0; }
static int s_loop(uintptr_t dj, int deck) { return dj == 77 ? a_loop(deck, t_beats[0]) : 0; }
static int g_refuse, g_asked;                                                       /* the engine takes no loop now and says so to nobody, as setAutoBeatLoop 0x82538 while a deck is scanned */
static int s_beatloop(uintptr_t dj, int deck, const uint16_t *n, int q, int zero) { __atomic_add_fetch(&g_asked, 1, __ATOMIC_SEQ_CST); if (A(g_refuse)) return 0; return dj == 77 && n[1] == 1 && q == 1 && !zero ? a_loop(deck, n[0]) : 0; }
static int s_loopcut(uintptr_t dj, int deck, int half) { if (dj == 77 && half == 1) { S(g_beat[deck], A(g_beat[deck]) / 2); __atomic_add_fetch(&g_cuts, 1, __ATOMIC_SEQ_CST); } return 0; }
static int s_loopexit(uintptr_t dj, int deck, int x) { if (dj == 77 && !x) { S(g_on_loop[deck], 0); g_exits++; } return 0; }
static int s_saveclear(uintptr_t dj, int deck) { if (dj == 77) { S(g_sav[deck], 0); g_clears++; } return 0; }
static int s_saveloop(uintptr_t dj, int deck, const uint32_t *cue) { const uint32_t *w = cue; if (dj == 77) { S(g_sav_in[deck], (int)((int64_t)w[CUE_FROM / 4] * 441 / 10)); S(g_sav_out[deck], (int)((int64_t)w[CUE_TO / 4] * 441 / 10)); S(g_sav[deck], 1); } return 0; }
static char g_said[64]; static int g_nsaid;
int xrr_warn_say(const struct xrr_warn *w) { static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_mutex_lock(&m); snprintf(g_said, sizeof g_said, "%d %s", w->deck, w->words); g_nsaid++; pthread_mutex_unlock(&m); return 1; }
void xrr_warn_done(const char *id) { (void)id; }
static int g_set = 1, g_patched, g_inline, t_mods = 1, t_jump, t_stock, g_share, t_screen; static char t_words[16] = "clear";
int xrr_mods_on(void) { return A(t_mods); }
int xrr_cfg_on(const char *k, int def) { (void)def; return !strcmp(k, "keep_songs") ? A(g_set) : !strcmp(k, "rescue_jump") ? A(t_jump) : !strcmp(k, "rescue_stock") ? A(t_stock) : !strcmp(k, "rescue_share") ? A(g_share) : !strcmp(k, "rescue_screen") ? A(t_screen) : 0; }
int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "rescue_says") || !t_words[0]) return 0; snprintf(o, n, "%s", t_words); return 1; }
int xrr_browse_track(int kind, uint32_t id, char *t, char *a, size_t n) { (void)a; snprintf(t, n, "Song %d of USB%d", (int)id, kind - 1); return 0; }
static int t_media[4] = { 0, 0, 1, 1 }; int rrp_media_state(int kind) { return A(t_media[kind & 3]); }
int rrp_stock_play_screen(void) { return 1; } const char *rrp_stock_elsewhere(void) { return NULL; } int rrp_stock_deck_message(int d) { (void)d; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; (void)seen; o->elapsed_ms = 1000; o->total_ms = 300000; o->playing = 1; return 0; }
int xrr_page_open(void) { return 0; } int xrr_cdjview_shows_any(void) { return 0; }
void ui_fill(const ui_surface *s, int x, int y, int w, int h, uint16_t c) { (void)s; (void)x; (void)y; (void)w; (void)h; (void)c; }
int ui_text(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t fg, uint16_t bg) { (void)s; (void)y; (void)f; (void)fg; (void)bg; return x + 8 * (int)strlen(t); }
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; g_patched += n; return 0; }
static int s_stock_unload(uint32_t m, int d) { (void)m; g_stock_unload[d]++; return 0; }
static void s_stock_mute(uint32_t p, int on, int kind) { (void)kind; g_muted[U8(p, UIP_CHANNEL) - 1] = on; }
static int s_stock_emloop(int d) { (void)d; return 0; }
static int s_pulled = -1; static int s_stock_detach(int usb, int pulled) { (void)usb; s_pulled = pulled; return 0; }
static int detached(int pulled) { h_detach(1, pulled); return s_pulled; }
int xrr_inline_hook(uint32_t t, uint32_t a, uint32_t b, void *fn, void **o) { (void)a; (void)b; (void)fn; g_inline++; *o = t == USM_UNLOAD ? (void *)s_stock_unload : t == PLSK_MUTE ? (void *)s_stock_mute : t == DB_DETACH ? (void *)s_stock_detach : (void *)s_stock_emloop; return 0; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; } int xrr_thread_io_low(void) { return 0; } void xrr_thread_background(const char *w) { (void)w; }
static void s_answer(uintptr_t p, int looping, int done) { if (looping == 1 && done == 1) g_answers[U8(p, UIP_CHANNEL) - 1]++; }

static struct lis *g_s[2];
uint32_t kp_which(int d) { return A(g_s[d]) ? 1000u + (uint32_t)A(g_d[d].id) : 0; }      /* another number for each load */
int rrp_deck_path(int d, char *o, size_t n) { struct lis *s = A(g_s[d]); if (!s) return -1; snprintf(o, n, "%s", (const char *)s + LIS_PATH); return 0; }
/* The two places the player writes the stick of a deck's song to. The first one as keep_layout.h has it, which is measured at the player's own load
 * (keepreal.sh TREE layout), not as the header under test has it */
static void stick_of(int d, int kind) { g_d[d].page[KL_PAGE_TRACK + KL_TRACK_KIND] = (uint8_t)kind; S(g_d[d].kind, kind); }
static void deck_load(int d, struct lis *s)
{
    struct tdeck *t = &g_d[d];
    *(uintptr_t *)(t->page + PBS_SOURCE) = (uintptr_t)s; *(uintptr_t *)t->page = PAGE_STREAM_VPTR; stick_of(d, 2);
    t->file[WAV_STREAM_OFF / 8] = (uintptr_t)t->page; *(uintptr_t *)((char *)t->owner + READER_FILE) = (uintptr_t)t->file;
    *(uint32_t *)(t->page + PBS_STATE) = 0; *(uint32_t *)(t->page + PBS_PAGE) = 12288; *(int64_t *)(t->page + PBS_AT) = 0;
    t->reader[0] = PCMR_VPTR; t->reader[PCMR_FILE / 8] = (uintptr_t)t->owner; t->player[PLAYER_PCMREADER / 8] = (uintptr_t)t->reader;
    g_players[d] = (uintptr_t)t->player; __atomic_add_fetch(&t->id, 1, __ATOMIC_SEQ_CST);
    t->ui[UIP_CHANNEL] = (uint8_t)(d + 1); *(uintptr_t *)(g_mgr + USM_PLAYER + 8 * d) = 0; S(g_s[d], s); S(t->state, s ? 18 : 6);
}
static int g_stop_key;                                                            /* 1 = USB STOP, 0 = pulled */
static int unload(int d)                                                          /* the manager's call; a manager for each deck here, as pointers are 8 bytes */
{
    static uint8_t m[2][0x420]; uint8_t *g = m[d];
    memset(g, 0, sizeof m[d]); g[USM_STEP + d] = 1; *(uintptr_t *)(g + USM_STATE) = g_stop_key ? 4 : USM_PULLED; *(uintptr_t *)(g + USM_KIND) = 2; *(uintptr_t *)(g + USM_PLAYER + 8 * d) = (uintptr_t)g_d[d].ui;
    int a = g_answers[d]; h_unload((uint32_t)(uintptr_t)g, d);
    return g[USM_STEP + d] == 2 && g_answers[d] == a + 1;
}
static void turns(int n) { static long looked; for (int i = 0; i < n; i++) { later(LOOK_MS); moves(LOOK_MS); keeper_turn(&looked); reader_turn(); if (i & 1) keep_poll(); } }
static int right(const uint8_t *b, int stick, int song, long at, int n) { for (int i = 0; i < n; i++) if (b[i] != song_byte(stick, song, at + i)) return 0; return 1; }
static int page(struct lis *s, long at, uint8_t *b) { st_seek(s, at); return h_read(s, b, 12288); }
static int all_right(struct lis *s, int stick, int song)
{
    static uint8_t b[12288]; long len = song_len(song);
    for (long at = 0; at < len; at += 12288) { int want = (int)(len - at < 12288 ? len - at : 12288); if (page(s, at, b) != want || !right(b, stick, song, at, want) || L_POS(s) != at + want) return 0; }
    for (long at = len / 12288 * 12288; at >= 0; at -= 5 * 12288) { int want = (int)(len - at < 12288 ? len - at : 12288); if (page(s, at, b) != want || !right(b, stick, song, at, want)) return 0; }
    return page(s, len, b) == 0;
}
static void fresh(void)                                                           /* everything out, stick 1 in */
{
    for (int d = 0; d < 2; d++) if (g_s[d]) { S(g_d[d].state, 6); h_d0(g_s[d]); g_s[d] = NULL; }
    S(t_jump, 0); S(t_stock, 0); S(t_mods, 1); snprintf(t_words, sizeof t_words, "clear"); S(g_cut, -1); S(g_mem, 245); S(g_xd, 0); S(g_needs, 0); S(g_film, 0); S(g_path_kind, 0); S(g_set, 1); keep_poll(); turns(3); kl_new(0);
    for (int i = 0; i < 8; i++) g_stick[i].here = 1;
    S(g_port, 1); g_answers[0] = g_answers[1] = g_stock_unload[0] = g_stock_unload[1] = g_muted[0] = g_muted[1] = 0; g_nsaid = 0;
    for (int d = 0; d < 2; d++) { g_ahead[d] = 770000; g_plays[d] = 1; g_loops[d] = g_beat[d] = g_on_loop[d] = g_place[d] = g_sound[d] = g_silent[d] = g_sav[d] = g_begun[d] = g_fill[d] = g_sleepy[d] = g_stale[d] = g_error[d] = g_waits_[d] = g_held[d] = 0; } for (int c = 0; c < 8; c++) g_hot[c] = RRP_NO_MS; g_exits = g_clears = 0; S(g_spare, 0); g_bpm = 12800; g_master = -1; g_stop_key = g_slow_us = g_live = 0; t_beats[0] = 4; g_said[0] = 0;
}
static int songs(void) { int n = 0; for (int i = 0; i < KP_SONGS; i++) n += GET(kp_songs[i].used); return n; }

/* ---- two decks, a worker and a hand on the sticks, all at once ---- */
static int g_stop, g_wrong, g_pages, g_loads, g_gone_plays;
#define LONG 40                                                                   /* songs from here on are too long to keep whole */
struct pager { pthread_t t; struct lis *s; int stick, song, stop, gone; };
static void *ask_room(void *mb) { xrr_keep_room((int)(intptr_t)mb); return NULL; }
static void *run_keeper(void *x) { long looked = 0; (void)x; while (!A(g_stop)) { keeper_turn(&looked); usleep(300); } return NULL; }
static void *run_reader(void *x) { (void)x; while (!A(g_stop)) reader_turn(); return NULL; }
static void *run_pager(void *x)
{
    struct pager *p = x; uint8_t b[12288]; unsigned r = (unsigned)(uintptr_t)p->s; long len = song_len(p->song), at = 0;
    while (!A(p->stop)) {
        r = r * 1664525u + 1013904223u; if (!(r >> 28)) at = (long)(r >> 8) % len / 12288 * 12288;
        int gone = A(p->gone), want = (int)(len - at < 12288 ? len - at : 12288), n = page(p->s, at, b);
        if ((n == want && !right(b, p->stick, p->song, at, n)) || (n != want && n && gone)) {
            if (__atomic_add_fetch(&g_wrong, 1, __ATOMIC_SEQ_CST) <= 3)
                printf("K30: stick %d song %d at %ld expected %d got %d gone %d\n", p->stick, p->song, at, want, n, gone);
        }
        if (gone && n == want) __atomic_add_fetch(&g_gone_plays, 1, __ATOMIC_SEQ_CST);
        __atomic_add_fetch(&g_pages, 1, __ATOMIC_SEQ_CST);
        at += 12288; if (at >= len) at = 0;
        if ((r >> 24 & 7) == 0) usleep((r >> 12 & 31) * 1000); else if (r >> 27 & 1) usleep(200);      /* a deck reads a page now and then */
    }
    return NULL;
}
static void *run_deck(void *x)                                                    /* loads one after another, the stick goes in between */
{
    int d = (int)(intptr_t)x; unsigned r = 77u + (unsigned)d;
    static struct pager pg[2];
    while (!A(g_stop)) {
        struct pager *p = &pg[d]; r = r * 1664525u + 1013904223u;
        memset(p, 0, sizeof *p); p->song = (int)(r >> 20) % 5; if (p->song > 2) p->song = p->song == 3 ? LONG : 20; S(g_plays[d], (r >> 17 & 3) != 0); S(g_master, (int)(r >> 19 & 1)); p->s = st_new(p->song); p->stick = A(g_port);
        if (!p->s) { usleep(1000); continue; }
        p->stick = g_h[(int)(intptr_t)L_FILE(p->s)].stick;
        deck_load(d, p->s); pthread_create(&p->t, NULL, run_pager, p); __atomic_add_fetch(&g_loads, 1, __ATOMIC_SEQ_CST);
        usleep((r >> 8) % 250000);
        if (r >> 29 & 3) { h_mute((uint32_t)(uintptr_t)g_d[d].ui, 1, 2); if (unload(d)) { S(p->gone, 1); S(g_stick[p->stick].here, 0); S(g_port, 1 + (p->stick % 6)); S(g_stick[A(g_port)].here, 1); usleep((r >> 12) % 40000); } }
        S(p->stop, 1); pthread_join(p->t, NULL);
        S(g_d[d].state, 6); h_d0(p->s);
    }
    S(g_s[d], NULL);
    return NULL;
}

/* The player hangs in a read of a slow stick; meanwhile keep_songs is switched off and on, so its song has another place, and the stick goes */
static int t_open;
static void hangs(void) { S(g_set, 0); keep_poll(); turns(2); S(g_set, 1); keep_poll(); turns(6); t_open = kp_gone(0, 2, 1) ? g_stick[1].open : -1; }
int main(void)
{
    g_pe[PE_PLAYERS / 8] = (uintptr_t)g_players; t_pe = (uintptr_t)g_pe;
    static uint8_t b[65536];
    CHECK(keep_init() == 0, "K1 the program is the known one");
    /* the stick is where the player's own instructions have it: a program that has it anywhere else is refused. 0x39398 loads the stick's number, 0x2ec68 the
     * source, 0x36dc4 says where the page stream's copy of the track info begins, 0x275738 on is the load that fills it */
    { static const uint32_t OTHER[][2] = { { 0x39398, 0xe5d52315 }, { 0x393a8, 0xe5d53314 }, { 0x2ec68, 0xe595331c }, { 0x36dc4, 0xe286006c }, { 0x27574c, 0xe281afc4 }, { 0x2757dc, 0xe28d3fc5 }, { 0x2757e0, 0xe8830001 } }; int no_ = 0;
      for (unsigned i = 0; i < 7; i++) { g_other_at = OTHER[i][0]; g_other = OTHER[i][1]; h_nlog = 0; no_ += keep_init() != 0 && g_refused && log_has("KEEP_REFUSED 0x"); }
      g_other_at = 0; CHECK(no_ == 7 && !keep_init() && !g_refused, "K1b the stick's number, or the way to it, is somewhere else in this program: refused, with the address, each of the seven words"); }
    CHECK(PBS_KIND == KL_PAGE_TRACK + KL_TRACK_KIND && PBS_FROM == KL_PAGE_TRACK + KL_TRACK_FROM, "K1c and where the instructions have it is where the player's own load writes it (keep_layout.h, measured)");
    S(g_set, 0); keep_poll();
    CHECK(!g_patched && !g_inline && !g_thread, "K2 off: nothing is hooked, no thread");
    S(g_set, 1); g_thread = 1; kp_hold = hold; keep_poll();                                       /* the worker's turns are given by hand */
    CHECK(g_patched == 2 && g_inline == 3, "K3 on: two places between the deck and its file, three on the stick's way out");
    fresh();

    struct lis *s = st_new(2); deck_load(0, s); turns(4); struct kp_song *k = kp_find((uintptr_t)s);
    CHECK(xrr_keep_state(0) == KEEP_COMING && xrr_keep_percent(0) > 0 && xrr_keep_percent(0) < 100, "K4 the copy comes a piece at a time");
    page(s, 0, b); page(s, 24576, b); turns(20);
    CHECK(xrr_keep_state(0) == KEEP_ALL && k->same == 24576 && log_has("KEEP deck 1: in memory"), "K5 whole, compared with what the player read itself, one line in the log");
    CHECK(g_stick[1].open == 1, "K6 only the player's own file is open");
    int before = g_reads; CHECK(all_right(s, 1, 2) && g_reads == before, "K7 every byte from memory, the stick is not read any more");
    h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2); CHECK(!g_muted[0], "K8 USB STOP pressed: a deck that can play on is not muted");
    CHECK(unload(0) && !g_stock_unload[0] && h_emloop(0) == 1 && g_stick[1].open == 0, "K9 the stick goes: answered, the library keeps the title, no file is open on it");
    CHECK(!o_detach && !log_has("KEEP the stock screen"), "K9b rescue_screen is off: nothing of the player's is changed for it");
    S(t_screen, 1); keep_poll(); CHECK(o_detach && log_has("after USB STOP: on") && detached(0) == 1 && detached(1) == 1 && h_emloop(1) == 0, "K9c on: USB STOP asks as a pulled stick does; the other deck still says no");
    S(t_screen, 0); keep_poll(); CHECK(detached(0) == 0 && detached(1) == 1, "K9d off again: as the player has it"); S(t_screen, 1); keep_poll();
    turns(2); CHECK(!strcmp(g_said, "1 USB 1 IS OUT") && xrr_keep_state(0) == KEEP_ALONE && kr_left(0) == -1, "K10 and the deck says so");
    g_stick[1].here = 0; CHECK(all_right(s, 1, 2), "K11 to the end, and back to every place, without the stick");
    g_port = 3; CHECK(all_right(s, 1, 2), "K12 another stick in its place, same names, same sizes: still the song that was loaded");
    CHECK(unload(0) && all_right(s, 1, 2), "K13 that one goes too: the deck does not care");
    S(g_set, 0); keep_poll(); turns(5); CHECK(all_right(s, 1, 2), "K14 switched off now: this song has nothing else, it stays");
    fresh(); CHECK(songs() == 0 && kp_held() == 0 && h_emloop(0) == 0 && log_has("its deck let go of it"), "K15 the next song: its memory goes back"); CHECK(detached(0) == 0, "K15a and USB STOP is the player's own again");
    s = st_new(2); deck_load(0, s); turns(4); g_mid = hangs; int got = page(s, 24576, b);
    CHECK(got == 12288 && right(b, 1, 2, 24576, 12288) && t_open == 1 && !g_stick[1].open && !L_FILE(s), "K15b the stick goes while the player is still in a read that is older than our place for the song: its file stays open for that read, and is closed after it");
    fresh();

    /* the stick goes at every step of the copy, in the middle of a read of ours or of the player's */
    int bad = 0, lost = 0, n_step[4] = { 0 };
    for (int song = 0; song < 2; song++) for (int cut = 1; cut < 60; cut++) {
        int nr = song ? LONG : 1; fresh(); s = st_new(nr); deck_load(0, s); S(g_cut, cut); long len = song_len(nr); int after = 0;
        for (int i = 0; i < 90 && after < 4; i++) {
            long at = (long)i * 12288 % len; int want = (int)(len - at < 12288 ? len - at : 12288); k = kp_find((uintptr_t)s); int here = k && copy_out(k, at, b, want, 0) > 0, n = page(s, at, b);
            if (n == want && !right(b, 1, nr, at, n)) bad++;
            if (n != want && here) lost++;
            if (i & 1) turns(1);
            after += !g_stick[1].here;
        }
        k = kp_find((uintptr_t)s); int how = k ? stays(0, 2, 1) : 0; n_step[how]++;
        if (unload(0) != (how != 0) || g_stock_unload[0] != !how || g_stick[1].open != (how ? 0 : 1)) bad++;
        g_stick[1].here = 0; g_port = 2; turns(3);
        for (long at = 0; how && at < len; at += 12288) { int want = (int)(len - at < 12288 ? len - at : 12288), n = page(s, at, b); if (n == want ? !right(b, 1, nr, at, n) : n != 0) bad++; if (how == 1 && nr == 1 && n != want && k->held == k->pieces) bad++; }
    }
    printf("INFO gone at 118 steps: %d whole, %d a part, %d only what was decoded, %d the stock way\n", n_step[1], n_step[2], n_step[3], n_step[0]);
    CHECK(!bad && !lost, "K16 gone at each of 59 steps, short and long song: never a wrong byte, never half a page, nothing lost that was here, no file left open");
    CHECK(n_step[1] > 5 && n_step[2] > 5 && n_step[3] > 0, "K17 all three steps were there");
    fresh(); s = st_new(20); deck_load(0, s); g_plays[0] = 0; page(s, 1000000, b); turns(1); int part = stays(0, 2, 1); int kept = unload(0);
    CHECK(!part && !kept && g_stock_unload[0] == 1 && g_stick[1].open == 1, "K17b pulled in the middle of the copy, a deck that stands: the player's way, and the copy holds nothing open on the stick, at once");
    turns(1); CHECK(xrr_keep_state(0) == KEEP_NOT && !kp_held() && log_has("the stick went first"), "K17c and gives its memory back");
    fresh(); s = st_new(1); deck_load(0, s); turns(4); k = kp_find((uintptr_t)s); uint32_t had = k->held; g_stick[1].here = 0; g_port = 2; for (int i = 0; i < 40; i++) { later(600); turns(1); }
    CHECK(had > 1 && k->held == had && log_has("the stick does not answer") && page(s, 0, b) == 12288 && right(b, 1, 1, 0, 12288), "K18 replaced by another stick while it copied: what was here stays, not one byte from that one"); g_stick[1].here = 1;
    CHECK(page(s, 0, b) == 12288 && right(b, 1, 1, 0, 12288), "K19 the player reads on as if we were not here");
    later(11000); turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL, "K19c it answers again: the copy goes on");
    fresh(); s = st_new(1); deck_load(0, s); S(g_needs, 1); S(g_port, 2); turns(3); S(g_needs, 0); turns(20);
    CHECK(kp_ready(0, 2) == 1 && all_right(s, 1, 1), "K19b another stick in the socket before the copy began, both can be read: it is still the player's own file that is copied");
    fresh(); s = st_new(3); deck_load(0, s); turns(5); g_stick[1].here = 0; k = kp_find((uintptr_t)s);
    CHECK(page(s, 0, b) == 12288 && right(b, 1, 3, 0, 12288) && k->rescued == 12288, "K20 a read that fails is answered from the copy before the player hears of it");

    /* the player records: always to USB2 */
    fresh(); s = st_new(1); struct lis *u2 = st_new(3); deck_load(0, s); deck_load(1, u2); stick_of(1, 3); S(g_records, 1); turns(60);
    CHECK(xrr_keep_state(0) == KEEP_ALL && kp_find((uintptr_t)u2) && !kp_find((uintptr_t)u2)->held && log_has("records to USB2"), "K20b it records: the song of USB1 is copied, not one piece of the one of USB2");
    S(g_records, 0); turns(3); int part_ = (int)kp_find((uintptr_t)u2)->held; S(g_records, 1); turns(20);
    CHECK(part_ > 0 && (int)kp_find((uintptr_t)u2)->held == part_ && page(u2, 0, b) == 12288 && right(b, 1, 3, 0, 12288), "K20c a recording that begins in the middle of a copy: it stops at once, and keeps what it has");
    S(g_records, -1); turns(200); CHECK(xrr_keep_state(1) == KEEP_ALL && log_has("does not record any more"), "K20d and after it, or when it cannot be told, the copy goes on to its end"); S(g_records, 0);
    fresh(); later(60000); turns(1); s = st_new(3); deck_load(0, s); stick_of(0, 3); S(g_records, 1); turns(2); for (int i = 0; i < 5; i++) page(s, i * 12288L, b);
    later(60000); turns(1); CHECK(log_has("KEEP_STICK USB2, while it records: 5 reads for the decks in a minute, "), "K20e what the player reads itself is timed, by stick, and apart while it records"); S(g_records, 0);

    /* memory */
    fresh(); S(g_mem, 80); s = st_new(1); deck_load(0, s); turns(8);
    CHECK(!kp_held() && !kp_ready(0, 2) && xrr_keep_state(0) == KEEP_COMING, "K21 no memory left: nothing is kept");
    g_plays[0] = 0; CHECK(!unload(0) && g_stock_unload[0] == 1, "K22 and a deck that stands goes the stock way");
    fresh(); S(g_mem, 80); s = st_new(1); deck_load(0, s); int lines = h_nlog, said = g_nsaid; turns(400); CHECK(h_nlog == lines + 2 && g_nsaid == said + 1 && log_has("KEEP deck 1: NOT PROTECTED, no memory free") && !strcmp(g_said, "1 SONG NOT PROTECTED") && xrr_keep_bare(0), "K23 that is said, once: a line where the copy begins, a line and a message that it does not come");
    S(g_mem, 245); turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL && !xrr_keep_bare(0), "K24 there is room now: kept, and the sign is gone");
    S(g_mem, 30); turns(2); CHECK(!kp_held() && page(s, 0, b) == 12288, "K25 memory gets short later: the copy goes, the deck reads its stick");
    fresh(); s = st_new(1); deck_load(0, s); turns(20); unload(0); g_stick[1].here = 0; S(g_mem, 30); turns(12);
    CHECK(all_right(s, 1, 1), "K26 but never the copy of a deck whose stick is gone");
    fresh(); s = st_new(20); deck_load(0, s); turns(40); page(s, 900000, b); g_live = 1; k = kp_find((uintptr_t)s); int all = k->held == 29; S(g_mem, 80); turns(6);
    CHECK(all && k->held > 8 && k->held < 16 && kp_ready(0, 2) == 2 && page(s, 900000, b) == 12288, "K26b a little too short: a part goes back, where it plays stays"); S(g_mem, 245); turns(40); CHECK(k->held == 29 && xrr_keep_state(0) == KEEP_ALL && all_right(s, 1, 20), "K26c room again: whole again, every byte");
    fresh(); S(g_needs, 1); s = st_new(1); deck_load(0, s); turns(30); before = g_reads; turns(30);
    CHECK(xrr_keep_percent(0) == 0 && g_reads == before, "K27 a deck needs the stick: not one read of ours");
    fresh(); S(g_film, 1); s = st_new(1); deck_load(0, s); turns(30); before = g_reads; turns(30); CHECK(xrr_keep_percent(0) == 0 && g_reads == before, "K27f a film fetches its next piece: not one read of ours");
    S(g_film, 0); turns(3); int some = (int)kp_held(); S(g_film, 1); turns(20); CHECK(some > 0 && some < 16 && (int)kp_held() == some, "K27g it has all it wants: the copy goes on; it fetches again: the copy waits"); S(g_film, 0); turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL && all_right(s, 1, 1), "K27h and in the end the song is here, every byte right");
    fresh(); s = st_new(1); deck_load(0, s); turns(20); S(g_set, 0); keep_poll(); turns(1);
    CHECK(!kp_held() && xrr_keep_state(0) == KEEP_NOT && all_right(s, 1, 1), "K28 switched off: the memory goes back at once"); S(g_set, 1); keep_poll(); turns(20);
    CHECK(xrr_keep_state(0) == KEEP_ALL, "K29 on again: kept again");

    /* who gets how much */
    fresh(); g_plays[0] = g_plays[1] = 0; s = st_new(20); deck_load(0, s); page(s, 0, b); page(s, 65536, b); turns(40); k = kp_find((uintptr_t)s);
    CHECK(k->held == 5 && kp_end(k) == 5 && kp_ready(0, 2) == 2 && xrr_keep_state(0) == KEEP_COMING && log_has("stands, "), "P1 a deck that stands: what it has read and a little more, nothing else");
    later(5000); page(s, 1200000, b); page(s, 1212288, b); turns(20); CHECK(kp_ready(0, 2) == 2 && k->at[18] && k->held <= k->cap, "P2 it moves along when the DJ moves");
    g_plays[0] = 1; turns(3); int behind = 0; for (int n = 0; n < 14; n++) behind += k->at[n] != 0; turns(3); int ahead = 0; for (int n = 22; n < 29; n++) ahead += k->at[n] != 0;
    CHECK(ahead > 0 && behind <= 5, "P3 it plays: on to the end first, then what is before"); turns(40); CHECK(k->state == KP_WHOLE && all_right(s, 1, 20), "P4 and then all of it");
    g_plays[0] = 0; turns(5); CHECK(k->state == KP_WHOLE, "P5 stopped after playing: it keeps what it has");
    g_plays[1] = 1; struct lis *two = st_new(21), *three; deck_load(1, two); turns(60); struct kp_song *k2 = kp_find((uintptr_t)two);
    CHECK(k2->state == KP_WHOLE && k->state == KP_WHOLE, "P6 there is room for both"); S(g_mem, 30); S(g_mem, 80); g_live = 1; turns(8);
    CHECK(k->held < 29 && k->held >= 3 && kp_ready(1, 2), "P7 memory gets short: the one that stopped gives first"); fresh();
    s = st_new(20); two = st_new(21); deck_load(0, s); deck_load(1, two); g_master = 1; turns(3); k = kp_find((uintptr_t)s); k2 = kp_find((uintptr_t)two);
    uint32_t both[2] = { 0 }; for (int i = 0; i < 100 && k2->state != KP_WHOLE; i++) { turns(1); if (!both[0] && k2->held > KP_NEAR + 1 + FIRST) { both[0] = k2->held; both[1] = k->held; } }
    printf("INFO two play: %u of the MASTER and %u of the other, then %u and %u\n", both[0], both[1], k2->held, k->held);
    CHECK(k2->state == KP_WHOLE && both[1] >= KP_NEAR + FIRST && k->held < 20 && kp_ready(0, 2) == 2, "P8 two play: first each what it needs and enough for a long loop, then all of the MASTER"); turns(40); CHECK(k->state == KP_WHOLE, "P9 then the other");
    fresh(); s = st_new(22); two = st_new(22); deck_load(0, s); deck_load(1, two); g_master = 0; g_live = 1; S(g_mem, 82); turns(120); k = kp_find((uintptr_t)s); k2 = kp_find((uintptr_t)two);
    CHECK(k->held + k2->held <= 48 && k->held > k2->held && k2->held >= 8 && kp_ready(1, 2) && kp_ready(0, 2), "P10 no room for two: the MASTER has more, the other a part that goes along");
    int wrong = 0; for (long at = 0; at < song_len(22) - 12288; at += 12288) { if (page(two, at, b) != 12288 || !right(b, 1, 22, at, 12288)) wrong++; turns(1); if (at > 65536 && !k2->at[at / 65536]) { if (!wrong) printf("INFO at %ld: held %u cap %u, first missing %u, wants %d\n", at / 65536, k2->held, k2->cap, kp_end(k2), kp_wants(k2)); wrong++; } } CHECK(!wrong, "P11 and it is always there where that deck plays");
    fresh(); S(g_spare, 1); g_plays[0] = g_plays[1] = 0; s = st_new(1); two = st_new(2); deck_load(0, s); deck_load(1, two); turns(40); g_stop_key = 1; g_nsaid = 0; for (int d = 0; d < 2; d++) h_mute((uint32_t)(uintptr_t)g_d[d].ui, 1, 2);
    CHECK(!g_nsaid && !g_muted[0] && !g_muted[1] && unload(0) && unload(1) && !g_stock_unload[0] && !g_stock_unload[1], "P12 USB STOP and nothing plays: both songs are here as a whole and stay on their decks"); turns(3); CHECK(kp_held() && !g_stick[1].open, "P13 in memory, and no file is open on the stick");
    { int its_; uint32_t nr_; S(g_d[0].state, 6); S(g_d[1].state, 6); turns(1);          /* the player empties both load records, session of 31 December 2026 */
      CHECK(xrr_keep_sounds(0, &its_, &nr_) != -1 && its_ == 2 && nr_ == (uint32_t)A(g_d[0].id) && xrr_keep_sounds(1, &its_, &nr_) != -1 && nr_ == (uint32_t)A(g_d[1].id), "P13a and neither is shown as empty, though both stand"); }
    g_stick[1].here = 0; g_plays[0] = 1; CHECK(all_right(s, 1, 1) && all_right(two, 1, 2), "P13b the stick is out: PLAY, and every byte of both is there");
    fresh(); g_plays[0] = g_plays[1] = 0; s = st_new(LONG); deck_load(0, s); turns(3); k = kp_find((uintptr_t)s); g_stop_key = 1; g_nsaid = 0; h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2);
    CHECK(k && k->state != KP_WHOLE && g_nsaid == 1 && strstr(g_said, "% IS IN MEMORY") && g_muted[0] == 1, "P13c not whole and nothing plays: it says so while the button is down"); h_mute((uint32_t)(uintptr_t)g_d[0].ui, 0, 2); turns(1);
    CHECK(kp_of(0, 2) && !g_stock_unload[0], "P13d let go of the button: nothing has happened"); h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2); CHECK(!unload(0) && g_stock_unload[0] == 1, "P13e held: the player's own way"); turns(1); CHECK(!kp_held() && g_stick[1].open == 1, "P13f and out of memory");
    fresh(); g_plays[0] = 0; s = st_new(1); two = st_new(2); deck_load(0, s); deck_load(1, two); turns(40); g_stop_key = 1; CHECK(kp_ready(0, 2) && unload(0) && unload(1) && !g_stick[1].open, "P14 one plays, the next song stands ready: both stay"); g_stick[1].here = 0;
    CHECK(all_right(two, 1, 2) && page(s, 0, b) == 12288, "P15 and both can play");

    int kd, one_; uint32_t no; struct lis *three_;
    /* which song a deck has open, and what is said when that is not certain. test14 on the player: the one way to the stick was wrong, no song was kept, not a word */
#define SHARED(d) (g_d[d].page)
#define NEW_SONG(d, n) (fresh(), h_nlog = 0, s = st_new(n), deck_load(d, s), s)
    NEW_SONG(0, 1); SHARED(0)[PBS_KIND] = 0; turns(20);
    CHECK(xrr_keep_state(0) == KEEP_ALL && log_has("KEEP deck 1: 368 KB from USB1 (stream 0, load record 2, path 0): the copy begins"), "N1 test14's fault, the stream names no stick: the deck's load record does, the song is kept");
    NEW_SONG(0, 1); stick_of(0, 0); S(g_path_kind, 2); turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL && log_has("USB1 (stream 0, load record 0, path 2)"), "N2 only the path does: kept"); S(g_path_kind, 0);
    NEW_SONG(0, 1); stick_of(0, 0); turns(10); CHECK(!log_has("NOT PROTECTED") && !xrr_keep_bare(0), "N3 nobody knows the stick: the player gets 1.5 s first");
    turns(40); CHECK(!songs() && log_has("KEEP deck 1: NOT PROTECTED, its file is not known: its stick is not known (stream 0, load record 0, path 0)") && xrr_keep_bare(0) && g_nsaid == 1 && !strcmp(g_said, "1 SONG NOT PROTECTED"), "N4 then the log says what each of the three had, the deck shows it, and one message");
    int quiet = h_nlog; turns(100); CHECK(h_nlog == quiet && g_nsaid == 1, "N5 and not again and again");
    char say[100]; CHECK(xrr_keep_says(say, sizeof say) && !strcmp(say, "NOT PROTECTED: deck 1, its file is not known. Leave the stick in"), "N6 the words for the menu");
    S(g_path_kind, 2); g_plays[0] = 0; CHECK(!unload(0) && g_stock_unload[0] == 1 && log_has("KEEP deck 1: USB1 goes (pulled), the deck does as on a stock player") && log_has(": its file is not known;"), "N7 its stick goes, and it does not play: the stock way, and a line why");
    /* it plays: the way of every song on test14. The player has 17 s decoded and 3 MB of the file in its own memory, and that is played */
    #define UNSURE(d) (S(g_path_kind, 2), stick_of(d, 2), SHARED(d)[PBS_KIND] = 3)      /* the stream says another stick than the record and the path: not kept, and it is on this one all the same */
    NEW_SONG(0, 1); UNSURE(0); *(uint32_t *)(g_d[0].page + PBS_LAST) = 6; turns(30); g_sound[0] = 3000000; g_place[0] = 1000000; CHECK(xrr_keep_sounds(0, &kd, &no) == -1 && unload(0) && !g_stock_unload[0] && h_emloop(0) == 1 && log_has("KEEP deck 1 plays on, step 3 with what the player itself has: its stick (USB1) goes"), "N7b its stick goes while it plays: it plays on, and its load record stays, so no screen shows an empty deck");
    turns(5); CHECK(xrr_keep_state(0) == KEEP_ALONE && !xrr_keep_bare(0) && !g_loops[0] && kr_left(0) >= 0, "N7c the sign: its stick is out, no longer NOT PROTECTED, no loop yet");
    turns(600); one_ = kp_beat_frames(0); printf("INFO nothing of it is known: %d loops of %d beats from %d on, %d silent, says %s\n", g_loops[0], g_beat[0], g_in[0], g_silent[0], g_said);
    int phrase_ = t_latest(0, 3000000 - 32 * one_ - LOOP_SPARE, 32 * one_), late_ = g_in[0] - (phrase_ - LOOP_LEAD);      /* the last phrase whose 8 bars fit in front of that end (kp_start: a phrase before a bar), not the last bar: this said so until 26 December, and never held */
    CHECK(g_loops[0] == 1 && g_beat[0] == 32 && !g_silent[0] && g_in[0] + 32 * one_ + LOOP_SURE <= 3000000 && late_ >= 0 && late_ < 441 && !strcmp(g_said, "1 RESCUE: LOOPS 8 BARS"), "N7d before the end of what the player has it loops, from the last phrase that fits, 8 bars, without a gap");
    three_ = st_new(2); h_d0(g_s[0]); deck_load(0, three_); turns(30); CHECK(xrr_keep_state(0) == KEEP_ALL && !h_emloop(0) && kr_left(0) == -1, "N7e the next song on that deck: as always");
    NEW_SONG(0, 1); S(g_path_kind, 2); g_d[0].reader[0] = 0x1234; turns(30); g_place[0] = 1000000; unload(0); turns(3); CHECK(kr_left(0) == -2 && !strcmp(g_said, "1 PLAYS ON, THEN LOOPS"), "N7f not even how long is known: it says so"); g_sound[0] = 1900000; turns(400);
    CHECK(g_loops[0] == 1 && !g_silent[0], "N7g and it loops all the same");
    /* the manager of a stick asks both decks: one that plays from somewhere else is left alone, also when we do not know its song */
    static const struct { int path, record; const char *what; } ELSE_[] = { { 3, 3, "N7n the other stick" }, { 0, 2, "N7o LINK, whose record has another player's USB1" }, { 3, 2, "N7p nobody is certain" } };
    for (int i = 0; i < 3; i++) {
        NEW_SONG(0, 1); g_d[0].reader[0] = 0x1234; S(g_path_kind, ELSE_[i].path); S(g_d[0].kind, ELSE_[i].record); turns(30); int said_ = g_nsaid; g_place[0] = 1000000; g_sound[0] = 1770000; int own_ = unload(0); turns(100);
        CHECK(!own_ && g_stock_unload[0] == 1 && !kr_is_own(0) && !g_loops[0] && g_nsaid == said_ && log_has(": its song is not from this stick;") && xrr_keep_state(0) == KEEP_NOT, ELSE_[i].what);
    }
    /* the engine refuses, for 6 s: with a song nobody knows, then with a part in memory */
    for (int part = 0; part < 2; part++) {
        fresh(); h_nlog = 0; s = st_new(part ? LONG : 1); deck_load(0, s); if (!part) UNSURE(0); turns(part ? 40 : 30); g_place[0] = 1000000; g_sound[0] = 1770000; g_asked = 0; if (part) S(g_mem, 80);
        if (part) { k = kp_find((uintptr_t)s); GET(k->page); } unload(0); if (part) SET(kp_of(0, 0)->page, 0); S(g_refuse, 1); int first_ = 0; for (int i = 0; i < 400 && !first_; i++) { turns(1); first_ = GET(g_asked); }
        int from_ = kp_place(0); for (int i = 0; i < 200 && kp_place(0) < from_ + 6 * 44100; i++) turns(1); int asked_n = GET(g_asked), none_ = g_loops[0]; S(g_refuse, 0); turns(100);
        printf("INFO refused, %s: asked %d times in 6 s, then %d loops of %d beats, %d silent\n", part ? "a part is here" : "nothing is known", asked_n, g_loops[0], g_beat[0], g_silent[0]);
        CHECK(first_ && !none_ && asked_n >= 2 && g_loops[0] == 1 && g_beat[0] >= (part ? 2 : 8) && !g_silent[0] && log_has("the engine did not begin that loop") == 1 && log_has("a loop runs now, ") == 1, part ? "N7m the same with a part in memory, asked for 10 s before its end" : "N7l the engine refuses the loop without a word: we look, ask again until one runs, and nobody hears silence");
    }
    NEW_SONG(0, 1); stick_of(0, 0); turns(30); g_stop_key = 1; CHECK(!unload(0) && g_stock_unload[0] == 1, "N7h USB STOP: the file would stay open on the stick, so the stock way"); g_stop_key = 0;
    /* what test14 did on the player: the record is emptied, and the deck plays on */
    fresh(); s = st_new(20); deck_load(0, s); turns(10); long idn = A(g_d[0].id); S(g_set, 0); keep_poll(); turns(2); g_sound[0] = 0; *(uint32_t *)(g_d[0].page + PBS_LAST) = 99; *(int64_t *)(g_d[0].page + PBS_AT) = 400000; S(g_d[0].state, 6); turns(3); int left_ = xrr_keep_sounds(0, &kd, &no);
    CHECK(left_ == (int)((44100ll * 300 * 1228800 / song_len(20)) / 44100) && kd == 2 && no == (uint32_t)idn, "N7i Song rescue is off and its record is empty while it sounds: the song it had, and how long the player itself has it");
    g_ahead[0] = 2000; CHECK(xrr_keep_sounds(0, &kd, &no) == -1, "N7j the end of that: it does not sound any more"); g_ahead[0] = 770000; g_plays[0] = 0; CHECK(xrr_keep_sounds(0, &kd, &no) == -1, "N7k nor when it stands");
    /* only a part is here, its stick is out, and the DJ leaves the loop and goes on past that part: no sound is ahead there, and the song is on the deck all the same */
    { fresh(); s = st_new(LONG); deck_load(0, s); turns(6); k = kp_find((uintptr_t)s); int part_ = k && k->state != KP_WHOLE; long idp = A(g_d[0].id); int kept_ = unload(0); g_stick[1].here = 0; S(g_d[0].state, 6); turns(3);
    int first2_ = xrr_keep_sounds(0, &kd, &no); g_ahead[0] = 0; int past_ = xrr_keep_sounds(0, &kd, &no); g_ahead[0] = 770000;
    CHECK(part_ && kept_ && first2_ != -1 && past_ != -1 && kd == 2 && no == (uint32_t)idp, "N7n a part in memory, played past its end: the deck still has its song, not NO SONG");
    g_place[0] = 44100 * 70; int at_ = 0, len_ = 0; CHECK(xrr_keep_clock(0, &at_, &len_) && at_ == 70000 && len_ > at_, "N7o and where it is in the song, and how long that is, is known without the player's clock"); }
    NEW_SONG(0, 1); S(g_d[0].kind, 3); turns(30); CHECK(!songs() && log_has("its stick is not certain (stream 2, load record 3, path 0)") && xrr_keep_bare(0), "N8 two of them name different sticks: said, and not kept");
    NEW_SONG(0, 1); S(g_path_kind, 3); turns(30); CHECK(!songs() && log_has("its stick is not certain (stream 2, load record 2, path 3)"), "N9 two against one: not kept either"); S(g_path_kind, 0);
    NEW_SONG(0, 1); stick_of(0, 9); turns(30); CHECK(!songs() && log_has("its stick is not known (stream 9, load record 9, path 0)"), "N10 neither USB1 nor USB2: not kept, the number is in the log");
    NEW_SONG(0, 1); g_d[0].reader[0] = 0x1234; turns(20); CHECK(!songs() && log_has("NOT PROTECTED, its file is not known: the deck's reader is another one: 0x") && log_has(" holds 00001234, not ") && log_has("; 0 of 0 files that are read have its path"), "N11 the way through the deck ends early: the log has the step, the address and the value");
    page(s, 0, b); turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL && !xrr_keep_bare(0) && log_has("; found by its reads: USB1 (stream 0, load record 2, path 0)") && all_right(s, 1, 1), "N12 the player reads: the song is found by that, and every byte is right");
    CHECK(unload(0) && (g_stick[1].here = 0, all_right(s, 1, 1)), "N13 and it plays on without its stick");
    NEW_SONG(0, 1); g_d[0].reader[0] = 0x1234; g_d[1].kind = 2; two = st_new(1); deck_load(1, two); page(s, 0, b); page(two, 0, b); turns(20); k = kp_of(0, 0);
    CHECK(k && k->stream == (uintptr_t)s && kp_of(1, 0) && kp_of(1, 0)->stream == (uintptr_t)two, "N14 the same file on both decks: each has its own stream");
    NEW_SONG(0, 1); two = st_new(1); deck_load(1, two); g_d[0].reader[0] = g_d[1].reader[0] = 0x1234; page(s, 0, b); page(two, 0, b); turns(30);
    CHECK(!songs() && log_has("; 2 of 2 files that are read have its path") && xrr_keep_bare(0) && xrr_keep_bare(1), "N15 and when no deck says which: neither is taken for certain");
    NEW_SONG(0, 1); page(s, 0, b); s->vt = 0x77; turns(30); CHECK(!songs() && log_has("the file is another one, over LINK perhaps: 0x"), "N16 a song over LINK has another kind of stream: not kept, said"); s->vt = LIS_VPTR;
    NEW_SONG(0, 1); S(g_d[0].state, 7); turns(40); CHECK(!log_has("KEEP deck") && !xrr_keep_bare(0), "N17 it still loads: no word"); S(g_d[0].state, 19); g_plays[0] = 0; turns(40); CHECK(!log_has("KEEP deck") && !xrr_keep_bare(0), "N18 no file found: no word either");
    S(g_d[0].state, 18); g_plays[0] = 1; turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL, "N19 loaded: kept"); S(g_d[0].state, 6); turns(2); CHECK(!xrr_keep_bare(0), "N20 no song, no sign");
    NEW_SONG(0, 1); S(g_needs, 1); turns(70); CHECK(log_has("KEEP deck 1: NOT PROTECTED, a deck needs the stick: 0 of 0 MB here, nothing new for ") && xrr_keep_bare(0), "N21 the stick never has time for a copy: said"); S(g_needs, 0); turns(20); CHECK(xrr_keep_state(0) == KEEP_ALL && !xrr_keep_bare(0), "N22 it has: kept, no sign any more");
    for (int part = 0; part < 2; part++) {                                          /* nothing of it is here, then a part */
        if (part) { fresh(); h_nlog = 0; s = st_new(LONG); deck_load(0, s); turns(8); } else NEW_SONG(0, 1);
        S(g_xd_state, XD_LOADING); S(g_xd_loaded, 0); for (int i = 0; i < 300; i++) { S(g_needs, i & 1); S(g_xd, !(i & 1)); turns(1); } int n_ = log_has("a deck needs the stick:") + log_has("Deck 3 loads:"); if (!n_ || n_ > 2) printf("INFO %d lines\n", n_);
        CHECK(n_ >= 1 && n_ <= 2, part ? "N22c the same while a part is here" : "N22b a deck and a loading Deck 3 take the stick in turns, for 30 s: a line or two, not ten a second"); S(g_needs, 0); S(g_xd, 0); S(g_xd_state, XD_PLAYING); S(g_xd_loaded, 1000); turns(3);
    }
    NEW_SONG(0, 1); stick_of(0, 3); S(g_records, 1); turns(70); CHECK(log_has("NOT PROTECTED, USB2 records") && g_nsaid == 1 && xrr_keep_bare(0), "N23 USB2 records: the log, the sign, and one message"); S(g_records, 0);
    fresh(); h_nlog = 0; s = st_new(1); two = st_new(2); deck_load(0, s); deck_load(1, two); stick_of(1, 3); turns(30); S(g_set, 0); keep_poll(); unload(0); CHECK(log_has("KEEP deck 1: USB1 goes (pulled), the deck does as on a stock player, its loop 4 beats: Song rescue is off;"), "N24 switched off: the line says so"); S(g_set, 1); keep_poll();
    turns(30); unload(1); CHECK(log_has("KEEP deck 2: USB1 goes (pulled)") && log_has(": its song is not from this stick;"), "N25 the other stick goes: a line for that deck, too");
    fresh(); S(g_spare, 1); g_plays[0] = 0; s = st_new(LONG); deck_load(0, s); turns(120); k = kp_find((uintptr_t)s); CHECK(k->state == KP_WHOLE, "N26 a deck only stands and nobody wants the memory: all of its song comes, before PLAY"); S(g_spare, 0); fresh();
    /* 18c wrote it ten times a second: the copy was whole, what the deck had played went back for a loading Deck 3, and then the stick was busy */
    fresh(); s = st_new(20); deck_load(0, s); turns(60); k = kp_find((uintptr_t)s); int whole_ = k->state == KP_WHOLE; for (int i = 0; i < 3; i++) { page(s, 1700000, b); later(2500); }
    S(g_mem, 79); turns(1); S(g_needs, 1); S(g_mem, 245); turns(45); const int has_ = (int)k->held, ends_ = kp_ready(0, 2), wants_ = kp_wants(k); int lines_ = 0; for (int i = 0; i < 100; i++) { h_nlog = 0; turns(1); lines_ += log_has("the copy waits") != 0; }
    CHECK(whole_ && has_ < 29 && ends_ == 1 && wants_ && (int)k->held == has_ && !lines_ && !xrr_keep_bare(0), "N27 a deck has all that comes and only what it has played is missing: nothing is said about the copy, not ten times a second");
    S(g_needs, 0); kl_new(0); turns(60);
    CHECK(k->state == KP_WHOLE && all_right(s, 1, 20), "N28 and when there is time the rest comes back"); fresh();

    /* the copying looks like trouble: it ends by itself */
    #define LIMIT(n) (fresh(), h_nlog = 0, kl_new(0), s = st_new(n), deck_load(0, s), turns(4), k = kp_find((uintptr_t)s), (int)k->held)
    int hold = LIMIT(20); long at_ = h_now(); kl_ours(2, 900, at_); kl_ours(2, 900, at_); turns(3); CHECK((int)k->held > hold && !log_has("stops copying"), "Q1 two slow reads of ours: the copy goes on");
    kl_ours(2, 812, h_now()); turns(1); hold = (int)k->held; turns(60);
    CHECK((int)k->held == hold && hold && log_has("KEEP stops copying from USB1 by itself, for 2 minutes: its reads took over 300 ms three times in a minute, the last one 812 ms. What is here stays") == 1, "Q2 the third one: no more from that stick, one line, what is here stays");
    CHECK(page(s, 0, b) == 12288 && right(b, 1, 20, 0, 12288) && xrr_keep_part(0) >= 0 && xrr_keep_state(0) == KEEP_COMING, "Q3 the deck reads as ever, and the sign says how far it would go"); two = st_new(1); deck_load(1, two); stick_of(1, 3); turns(30); CHECK(xrr_keep_state(1) == KEEP_ALL, "Q4 the other stick has nothing to do with it");
    later(121000); turns(60); CHECK(k->state == KP_WHOLE && log_has("KEEP copies from USB1 again") && xrr_keep_part(0) == -1, "Q5 after 2 minutes it tries again");
    LIMIT(20); for (int i = 0; i < 3; i++) kl_players(2, 700, h_now()); turns(2); CHECK(log_has("the stock reads took over 300 ms three times"), "Q6 the player waits for the stick beside a read of ours: the same");
    LIMIT(20); later(70000); for (int i = 0; i < 3; i++) kl_players(2, 400, h_now() + 5000); turns(1); CHECK(!log_has("stops copying"), "Q7 long after our last read it is not our doing");
    LIMIT(20); for (int i = 0; i < 3; i++) { kl_ours(2, 400, h_now()); later(31000); turns(1); } CHECK(!log_has("stops copying"), "Q8 now and then one slow read is nothing");
    LIMIT(20); hold = 0; for (int i = 0; i < 20 && !log_has("stops copying"); i++) { g_place[0] += 4410; g_ahead[0] = 470000 - i * 15000; turns(1); hold = i; } CHECK(log_has("for 2 minutes: deck 1 went down to ") && hold > 12, "Q9 a deck's own reserve goes from 10 s to under 6 s while we read");
    LIMIT(20); g_ahead[0] = 470000; turns(2); g_place[0] += 4000000; g_ahead[0] = 20000; turns(2); for (int i = 0; i < 20; i++) { g_ahead[0] += 20000; turns(1); } CHECK(!log_has("stops copying"), "Q10 after a jump it always begins at nothing: that is not it"); g_ahead[0] = 770000; g_place[0] = 0;
    LIMIT(20); S(g_mem, 49); turns(1); S(g_mem, 245); hold = (int)k->held; turns(30); CHECK((LOW_MB > 49) && log_has("by itself, for 2 minutes: only 49 MB of memory are free") && (int)k->held <= hold, "Q11 memory under the least: it stops, whatever comes back later");
    for (int i = 0; i < 2; i++) { later(i ? 601000 : 121000); turns(2); S(g_mem, 49); turns(1); S(g_mem, 245); turns(2); } later(3000000); turns(5); CHECK(log_has("for 10 minutes") && log_has("until another stick is in or Song rescue is switched off and on") && kl_stopped(2, h_now()), "Q12 the second time for 10 minutes, the third for good");
    S(g_set, 0); keep_poll(); turns(2); S(g_set, 1); keep_poll(); turns(60); CHECK(k = kp_of(0, 2), "Q13"); CHECK(k && k->state == KP_WHOLE, "Q14 switched off and on: from the start");

    /* a replaced song goes at once */
    fresh(); s = st_new(20); deck_load(0, s); turns(40); three = st_new(1); uint32_t was = kp_held(); deck_load(0, three); turns(4); k = kp_find((uintptr_t)three);
    CHECK(was == 29 && kp_held() == k->held && log_has("the next song is there"), "R1 the player still holds the old stream: its memory is back all the same"); h_d0(s); turns(1); CHECK(songs() == 1, "R2 then its place, too");
    bad = 0; for (int i = 0; i < 300; i++) {
        int d = i & 1; struct lis *n = st_new(i % 7 == 6 ? 20 : i % 3); uint32_t p = 0;
        if (!n) { bad++; continue; }
        struct lis *old = g_s[d]; deck_load(d, n); if (old) h_d0(old); turns(1 + i % 5);
        for (int e = 0; e < 2; e++) { struct kp_song *q = g_s[e] ? kp_find((uintptr_t)g_s[e]) : NULL; if (q) p += q->held; }
        if (kp_held() != p) bad++;
    }
    CHECK(!bad, "R3 300 loads in a row on both decks: never more in memory than what is loaded now");

    /* too long to keep whole: a part of it goes along */
    fresh(); s = st_new(LONG); deck_load(0, s); long len = song_len(LONG); turns(40); k = kp_find((uintptr_t)s);
    CHECK(xrr_keep_state(0) == KEEP_COMING && kp_ready(0, 2) == 2 && k->held == 16 && g_stick[1].open == 2 && log_has("no room to keep it whole"), "K32 a long song: 1 MB of it, that is enough to let the stick go");
    int moved = 0; wrong = 0;
    for (int round = 0; round < 3; round++) for (long at = 0; at < len; at += 12288) {
        int want = (int)(len - at < 12288 ? len - at : 12288);
        if (page(s, at, b) != want || !right(b, 1, LONG, at, want)) wrong++;
        if (at / 12288 % (round + 1) == 0) turns(1);
        moved |= !k->at[0] && k->at[20];
    }
    CHECK(!wrong && moved && k->held <= 16, "K33 it goes along with the song, whatever the stick's speed: every byte right");
    unsigned x = 5; for (int i = 0; i < 600; i++) { x = x * 1664525u + 1013904223u; long at = (long)(x >> 8) % len / 12288 * 12288; int want = (int)(len - at < 12288 ? len - at : 12288); if (page(s, at, b) != want || !right(b, 1, LONG, at, want)) wrong++; turns((int)(x >> 28)); }
    CHECK(!wrong, "K34 and with every jump");
    for (int far = 0; far < 2; far++) {          /* as the player reads after a jump: ahead of the place and behind it in turns */
        long x0 = far ? 2457600 : 614400; later(5000); int away = 0;
        for (int i = 0; i < 13; i++) { if (page(s, x0 + i * 12288, b) != 12288 || !right(b, 1, LONG, x0 + i * 12288, 12288)) wrong++; if (page(s, x0 - i * 12288, b) != 12288 || !right(b, 1, LONG, x0 - i * 12288, 12288)) wrong++; turns(1); }
        turns(14); for (int i = -12; i < 13; i++) away += copy_out(k, x0 + i * 12288, b, 12288, 0) <= 0;
        CHECK(!wrong && !away && kp_ready(0, 2) == 2, far ? "K34c the other way too" : "K34b after a jump all that the player reads in is here, ahead and behind");
    }
    for (int i = 0; i < 3; i++) { page(s, 1228800, b); later(2100); } turns(40); long to = (long)kp_end(k) * KP_PIECE; h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2); g_stop_key = 1;
    CHECK(k->at[1228800 / 65536 - 3] && to - 1228800 > 11 * 65536 && !g_muted[0] && unload(0) && !g_stock_unload[0] && g_stick[1].open == 0, "K35 USB STOP: it stays, no file is open on the stick");
    g_stick[1].here = 0; turns(5); g_place[0] = (int)(44100 * 300ll * 1228800 / len); for (long at = 1228800; at + 12288 <= to; at += 12288) if (page(s, at, b) != 12288 || !right(b, 1, LONG, at, 12288)) wrong++;
    turns(20); printf("INFO it says: %s\n", g_said); int left = kr_left(0); CHECK(!wrong && !g_loops[0] && !k->dry && left > 40 && left < 80 && g_said[2] >= '0' && g_said[2] <= '9' && strstr(g_said, " LEFT, THEN LOOPS") && xrr_keep_state(0) == KEEP_ALONE, "K36 it plays to the end of what is here, no loop yet, and says how long that is");

    /* the end of what is here, step by step */
    int n = page(s, (to + 12287) / 12288 * 12288, b); turns(20); CHECK(!n && k->dry && !g_loops[0], "K37 there it is over, but the deck has decoded sound left: no loop yet");
    int one = kp_beat_frames(0), sound = one * 400 + 9000; g_place[0] = sound - 770000; g_sound[0] = sound; g_plays[0] = 0; turns(20); CHECK(!g_loops[0], "K38 no loop for a deck that stands"); g_plays[0] = 1;
    turns(400); CHECK(g_loops[0] == 1 && !g_loops[1] && g_beat[0] == 32 && t_beats[0] == 4 && !g_silent[0] && !strcmp(g_said, "1 RESCUE: LOOPS 8 BARS") && kr_beats(0) == 32 && kr_left(0) == -1, "K39 then it loops 8 bars, once, and says so");
    CHECK(abs(g_in[0] - one * 364 + LOOP_LEAD) < 100, "K39b from a bar on, a few ms before it, to the end of what is there");
    g_beat[0] = 16; turns(4); CHECK(g_loops[0] == 1 && !strcmp(g_said, "1 RESCUE: LOOPS 4 BARS"), "L1 the DJ halves it: it stays, and the sign says the new length");
    g_on_loop[0] = 0; turns(400); CHECK(g_loops[0] == 2 && !g_silent[0] && g_beat[0] == 16 && kr_beats(0) == 16, "L2 the DJ leaves the loop: what is there plays on, then it loops as long as fits, 4 bars");
    static const struct { int left, beats; const char *says; } L[] = { { 8, 8, "1 RESCUE: LOOPS 2 BARS" }, { 4, 4, "1 RESCUE: LOOPS 1 BAR" }, { 2, 2, "1 RESCUE: LOOPS 2 BEATS" }, { 1, 1, "1 RESCUE: LOOPS 1 BEAT" } };
    for (unsigned i = 0; i < 4; i++) { int l = g_loops[0]; g_on_loop[0] = 0; g_place[0] = sound - one * L[i].left - 27000; turns(24); CHECK(g_loops[0] == l + 1 && !g_silent[0] && g_beat[0] == L[i].beats && !strcmp(g_said, L[i].says), i == 0 ? "L3 2 bars fit" : i == 1 ? "L3b 1 bar" : i == 2 ? "L4 2 beats" : "L5 1 beat"); }
    g_on_loop[0] = 0; g_place[0] = sound - 20000; lines = g_loops[0]; turns(3); CHECK(g_loops[0] == lines && !strcmp(g_said, "1 THIS PART IS NOT IN MEMORY"), "L6 not even that: no loop, and it says why");
    #define ENDS(d, st, x) (page(st, len / 12288 * 12288, b), g_sound[d] = (x), g_place[d] = (x) - 770000)
    int worst = 0, off = 0; for (int bpm = 7000; bpm < 18000; bpm += 370) {      /* wherever the sound ends, and whatever the tempo: never into silence, always as long as fits, on a bar or a beat */
        fresh(); s = st_new(LONG); deck_load(0, s); turns(40); unload(0); g_bpm = bpm; one = kp_beat_frames(0); ENDS(0, s, 5000000 + bpm * 13); int fits = 32; while (one * fits > LOOP_MOST) fits /= 2;
        turns(200); if (g_loops[0] != 1 || g_silent[0] || g_beat[0] != fits) { worst++; printf("INFO %d: %d loops, silent %d, %d beats of %d, in %d, said %s\n", bpm, g_loops[0], g_silent[0], g_beat[0], fits, g_in[0], g_said); } if (abs((g_in[0] + LOOP_LEAD + 60) % one - 60) > 60) off++;
    }
    CHECK(!worst && !off, "K40 every tempo from 70 to 180: the longest that fits, on a beat, no gap");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(40); unload(0); ENDS(0, s, 5000000); g_beat[0] = 4; g_in[0] = g_place[0]; g_on_loop[0] = 1; turns(400); CHECK(!g_loops[0] && !strcmp(g_said, "1 LOOPS 1 BAR"), "L7 the DJ's own loop goes on, nobody touches it");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(40); unload(0); ENDS(0, s, 5000000); g_place[0] = 5000000 - 200000; g_beat[0] = 32; g_in[0] = g_place[0] - 100000; g_on_loop[0] = 1; g_cuts = 0; turns(400);
    CHECK(!g_loops[0] && !g_silent[0] && g_cuts > 0 && g_beat[0] >= 8, "L7b the DJ's own loop is longer than what is decoded: half of it, until it fits");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(40); unload(0); ENDS(0, s, kp_frames(0)); turns(100);
    CHECK(!g_loops[0] && !strcmp(g_said, "1 USB 1 IS OUT") && kr_left(0) == -1, "L8 its last seconds are decoded: it plays to its end and does not loop");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(90); g_sav[0] = 1; g_sav_in[0] = 13000000; g_sav_out[0] = 13100000; unload(0); k = kp_of(0, 0); g_sound[0] = 1; g_sound[0] = kp_frame_of(0, 0, kp_end(k) * KP_PIECE, k->size); int old = 0, down = 1, l0 = 0;      /* a part is here: the loop begins old it is dry, on the last phrase in it, and the sign counts down to it */
    for (int i = 0; i < 900 && !g_loops[0]; i++) { turns(1); int l = kr_left(0); if (l >= 0) { if (old && (l > old || l < old - 1)) down = 0; if (!l0) l0 = l; old = l; } } one = kp_beat_frames(0);
    printf("INFO a part: %d loops, in %d, sound to %d, counted %d to %d, %d\n", g_loops[0], g_in[0], g_sound[0], l0, old, down);
    CHECK(g_loops[0] == 1 && !GET(kp_of(0, 0)->dry) && down && l0 > 5 && old <= 1 && abs((g_in[0] + LOOP_LEAD) % (one * 32)) < 100, "L10 a part is here: it counts down to a phrase, and there it loops");
    CHECK(g_sav[0] == 1 && !g_clears && g_sav_in[0] == 13000000, "L11 a song that has a saved loop of its own keeps it: no long one in its place");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(4); kp_of(0, 0)->cap = 0; n = page(s, len - 12288, b); CHECK(n == 12288 && kp_end(kp_of(0, 0)) == GET(kp_of(0, 0)->pieces), "L9 the player has read the end itself: that counts as well");
    for (int late = 0; late < 2; late++) {
        fresh(); two = st_new(LONG + 1); s = st_new(LONG); deck_load(0, s); deck_load(1, two); turns(90); int went = unload(0) + unload(1); page(s, len / 12288 * 12288, b); page(two, len / 12288 * 12288, b);
        g_sound[0] = 5000000; g_sound[1] = 5000000 + late * 20; g_place[0] = g_place[1] = 5000000 - 770000; turns(200); printf("INFO two: %d %d loops, %d %d beats, in %d %d, silent %d %d\n", g_loops[0], g_loops[1], g_beat[0], g_beat[1], g_in[0], g_in[1], g_silent[0], g_silent[1]);
        CHECK(went == 2 && g_loops[0] == 1 && g_loops[1] == 1 && g_beat[0] == 32 && g_beat[1] == 32 && abs(g_in[0] - g_in[1]) < 200 && !g_silent[0] && !g_silent[1], late ? "K41c almost" : "K41b two songs run out at the same moment: both loop, in time with each other");
    }

    /* the player's page thread gives up for ever after one short read (PBS_STATE), and nobody asks us any more */
    #define STATE(d) (*(int32_t *)(g_d[d].page + PBS_STATE))
    #define WANTS(d) (*(int64_t *)(g_d[d].page + PBS_AT))
    fresh(); s = st_new(20); deck_load(0, s); turns(60); STATE(0) = -1; g_error[0] = -6; WANTS(0) = 12288; turns(4); CHECK(kp_ready(0, 0) == 1 && STATE(0) == -1 && g_error[0] == -6, "F1 one bad read, then the whole song is here: the stick is there, so that is the player's affair");
    unload(0); g_sound[0] = g_place[0] + 770000; turns(2); CHECK(STATE(0) == 0 && !g_error[0] && !GET(kp_of(0, 0)->dry) && !g_loops[0], "F2 the stick goes: the page thread and the decoder may go on, and no loop");
    g_error[0] = -6; turns(2); int late_mark = !g_error[0]; g_error[0] = -3; turns(2); CHECK(late_mark && g_error[0] == -3, "F2b the decoder's mark comes after ours: again. Another error is not ours"); g_error[0] = 0;
    STATE(0) = -3; turns(2); int woke = STATE(0) == 0; STATE(0) = -2; turns(2); CHECK(woke && STATE(0) == -2, "F3 whenever it gives up; not when it tries again by itself");
    WANTS(0) = song_len(20); STATE(0) = -1; turns(2); CHECK(STATE(0) == -1 && !GET(kp_of(0, 0)->dry), "F4 at the end of the song there is nothing to read");
    g_stop_key = 1; fresh(); s = st_new(LONG); deck_load(0, s); turns(40); unload(0); len = song_len(LONG); WANTS(0) = len / 12288 * 12288; g_plays[0] = 0; g_place[0] = 5000000 - 770000; turns(25); g_plays[0] = 1; STATE(0) = -1; g_error[0] = -6; g_sound[0] = 5000000; turns(2);      /* not in the 2 s after the jump, then it is woken in any case */
    CHECK(STATE(0) == -1 && g_error[0] == -6 && GET(kp_of(0, 0)->dry), "F5 what the deck wants is not here, and nobody ever asked for it: we know"); turns(200); CHECK(g_loops[0] == 1 && g_beat[0] == 32 && !g_silent[0], "F6 so it loops, 8 bars, no gap");
    WANTS(0) = 0; g_on_loop[0] = 0; turns(1); CHECK(STATE(0) == 0 && !g_error[0] && !GET(kp_of(0, 0)->dry), "F7 the DJ jumps to a part that is here: that plays");
    for (int how = 0; how < 3; how++) {          /* whatever stands in the way that we know nothing of: what is decoded runs low, so the deck loops. how 1: a page comes now and then, too few; 2: the song is all here */
        fresh(); s = st_new(how == 2 ? 20 : LONG); deck_load(0, s); turns(how == 2 ? 60 : 90); unload(0); GET(kp_of(0, 0)->page); SET(kp_of(0, 0)->page, 0); g_place[0] = 1000000; g_sound[0] = 1770000;
        for (int i = 0; i < 300 && !g_loops[0]; i++) { turns(1); if (how == 1 && i % 5 == 0 && !g_loops[0]) g_sound[0] += 7000; }
        printf("INFO stuck %d: %d loops of %d beats, silent %d, %d ms were left\n", how, g_loops[0], g_beat[0], g_silent[0], (g_sound[0] - g_in[0]) * 10 / 441);
        CHECK(g_loops[0] == 1 && g_beat[0] >= 8 && !g_silent[0], how == 0 ? "F8 the decoder just stops: a loop, no gap" : how == 1 ? "F9 or it is too slow" : "F10 although the whole song is here");
    }
    fresh(); s = st_new(20); deck_load(0, s); turns(60); unload(0); g_place[0] = 1000000; g_sound[0] = 1770000; turns(20); g_place[0] = 4000000; g_sound[0] = 4030000; int most = 0;
    for (int i = 0; i < 60; i++) { turns(1); if (i < 40) g_sound[0] += 30000; most += g_loops[0]; } CHECK(!most && !g_silent[0], "F11 a jump, and the decoder comes along: no loop");
    fresh(); s = st_new(20); deck_load(0, s); turns(60); g_place[0] = 1000000; g_sound[0] = 1100000; STATE(0) = -1; turns(30); CHECK(!g_loops[0] && STATE(0) == -1, "F12 the stick is there: nothing of all this");

    /* an extra deck comes first */
    fresh(); s = st_new(20); two = st_new(21); deck_load(0, s); deck_load(1, two); g_live = 0; turns(80); g_plays[1] = 0; turns(2); uint32_t h0 = GET(kp_of(0, 0)->held), h1 = GET(kp_of(1, 0)->held), h; g_thread = 1;
    pthread_t rm; S(g_xd, 1); S(g_xd_state, XD_LOADING); S(g_xd_loaded, 0); S(g_mem, 100); pthread_create(&rm, NULL, ask_room, (void *)(intptr_t)21); while (!GET(g_ask)) usleep(100); turns(1); pthread_join(rm, NULL); h = GET(kp_of(1, 0)->held);
    printf("INFO room: %u and %u pieces, then %u and %u\n", (unsigned)h0, (unsigned)h1, (unsigned)GET(kp_of(0, 0)->held), (unsigned)h); CHECK(h0 && h1 > 20 && h == h1 - 16 && GET(kp_of(0, 0)->held) == h0, "X1 an extra deck asks for room: the deck that stands gives, at once");
    S(g_mem, 99); turns(2); CHECK(GET(kp_of(0, 0)->held) < h0, "X2 more is needed: then the one that plays"); S(g_xd_loaded, 1000); S(g_mem, 245); later(3000); turns(60); CHECK(GET(kp_of(0, 0)->held) == h0 && !GET(g_ask_mb), "X3 its song is loaded: the others grow again");
    fresh(); S(g_xd, 1); S(g_xd_state, XD_PLAYING); S(g_xd_loaded, 500); s = st_new(20); deck_load(0, s); turns(20); int waits = !kp_of(0, 0) || !GET(kp_of(0, 0)->held); S(g_xd_why, XD_W_STICK); S(g_ask_mb, 40); later(3000); turns(60);
    CHECK(waits && xrr_keep_state(0) == KEEP_ALL && !GET(g_ask_mb), "X4 an extra deck reads its song: we wait. Its stick was pulled at half of it: it reads no more, so the decks' songs are copied, and it wants no more room");
    unload(0); g_stick[1].here = 0; turns(2); CHECK(xrr_keep_state(0) == KEEP_ALONE, "X5 so the next stick that is pulled does not stop a deck"); S(g_xd_why, 0); S(g_xd_loaded, 1000); S(g_xd, 0);

    /* two extra decks, and one that has its song already */
    fresh(); S(g_xd, 1); S(g_xd_state, XD_EMPTY); S(g_mem, 100); s = st_new(20); deck_load(0, s); turns(40); CHECK(xrr_keep_state(0) == KEEP_ALL, "Q15 100 MB free, an extra deck without a song: nothing waits for it, the song is here as a whole"); S(g_mem, 100); g_thread = 1; int kept_ = (int)kp_held(), ask_ = GET(g_ask); xrr_keep_room(96 + 2 + (int)kp_held() / 16); g_thread = 0; CHECK(GET(g_ask) == ask_ && (int)kp_held() == kept_, "Q16 its song would not fit even without ours: nothing is given back for a load that is refused"); S(g_xd_state, XD_PLAYING);
    S(g_mem, 300); g_thread = 1; int asked_ = GET(g_ask); at_ = h_now(); xrr_keep_room(40); CHECK(GET(g_ask) == asked_ + 1 && h_now() - at_ < 50 && !log_has("an extra deck wants 40 MB"), "Q17 there is room for its next one: it does not wait for us"); S(g_xd, 0); S(g_xd_state, XD_PLAYING); S(g_ask_mb, 0); S(g_mem, 245);

    /* decks 3 and 4 have taken all but 80 MB, the reserve. The decks that play get a small part each, one that stands gives way */
    fresh(); S(g_xd, 1); S(g_xd_state, XD_PLAYING); S(g_mem, 80); g_live = 1; s = st_new(20); two = st_new(20); deck_load(0, s); deck_load(1, two); turns(40); int none_ = (int)kp_held(); S(g_least, 78); turns(40); k = kp_of(0, 0); k2 = kp_of(1, 0);
    printf("INFO small part: %d, then %d and %d, ready %d %d, %d MB free\n", none_, k ? (int)k->held : -1, k2 ? (int)k2->held : -1, kp_ready(0, 2), kp_ready(1, 2), xd_mem_left_mb());
    CHECK(!none_ && k && k2 && k->held == 4 && k2->held == 4 && kp_ready(0, 2) && kp_ready(1, 2) && xd_mem_left_mb() >= 78, "G1 no room: 80 MB free gave nothing, now each deck that plays has a small part");
    int had_ = (int)kp_held(); S(g_xd_state, XD_LOADING); S(g_xd_loaded, 0); S(g_ask_mb, 10); __atomic_add_fetch(&g_ask, 1, __ATOMIC_SEQ_CST); turns(4); CHECK(had_ == 8 && !kp_held(), "G2 an extra deck asks whether its song fits: all of it goes back at once");
    S(g_xd_state, XD_PLAYING); S(g_xd_loaded, 1000); turns(60); had_ = (int)kp_held(); S(g_mem, 77); turns(10); CHECK(had_ == 8 && !kp_held(), "G3 it has its song: the small parts come back, but not with less free than that"); S(g_xd, 0); S(g_ask_mb, 0); S(g_least, 999);

    /* nothing here */
    fresh(); S(g_mem, 80); s = st_new(LONG); deck_load(0, s); turns(4); CHECK(stays(0, 2, 1) == 3 && unload(0) && !g_stock_unload[0] && !g_stick[1].open, "S1 nothing is here, but 17 s are decoded: it plays on");
    n = page(s, 0, b); g_place[0] = 5000000 - 770000; g_sound[0] = 5000000; turns(1); CHECK(!n && !g_loops[0] && !strncmp(g_said, "1 0:0", 5), "S2 it says for how long"); turns(100); CHECK(g_loops[0] == 1 && g_beat[0] == 32 && !g_silent[0], "S3 then 8 bars, where the stock player would have looped 4 beats at once");
    fresh(); S(g_mem, 80); s = st_new(LONG); deck_load(0, s); turns(4); g_place[0] = 5000000 - 150000; g_sound[0] = 5000000; CHECK(unload(0), "S4 3 s are decoded, there the stock player stops"); page(s, 0, b); turns(20); CHECK(g_loops[0] == 1 && g_beat[0] == 4, "S5 one bar goes on");
    fresh(); S(g_mem, 80); s = st_new(LONG); deck_load(0, s); turns(4); g_ahead[0] = 29000; CHECK(!unload(0) && g_stock_unload[0] == 1, "S6 not even a beat: the player's own way");
    fresh(); s = st_new(1); deck_load(0, s); turns(30); kp_hears = kf_hears; int32_t *told_ = (int32_t *)((char *)g_d[0].file + READER_TOLD); *told_ = PCMR_NOREAD; S(g_error[0], PCMR_NOREAD); turns(3); int alone_ = *told_; S(g_error[0], 0); unload(0); turns(3); int awake_ = *told_; S(g_error[0], PCMR_NOREAD); turns(3);
    CHECK(alone_ == PCMR_NOREAD && awake_ == PCMR_NOREAD && !*told_ && !A(g_error[0]), "K41e its stick is gone and its decoder sleeps: it is woken, and hears of the next failed read, too, not of the first one only; its stick is there, or it is awake: left alone"); kp_hears = NULL;
    fresh(); s = st_new(LONG); deck_load(0, s); S(g_path_kind, 2); { int open_ = L_FILE(s) != NULL; CHECK(unload(0) && !g_stock_unload[0] && kr_is_own(0) && open_ && !L_FILE(s), "K41d a song nobody has seen yet, pulled: it plays what the player itself has of it, and its file on the stick is closed"); }
    fresh(); s = st_new(LONG); deck_load(0, s); g_stop_key = 1; CHECK(!unload(0) && g_stock_unload[0] == 1 && t_beats[0] == 32 && g_stick[1].open == 1, "K42 USB STOP: the stock emergency loop, 8 bars long");
    g_ahead[0] = 90000; unload(0); CHECK(t_beats[0] == 4, "K43 nor so much decoded: as short as ever");
    g_ahead[0] = 770000; g_ahead[1] = 400000; unload(0); CHECK(t_beats[0] == 16, "K44 two decks have one length: the one that both can do"); unload(0); g_plays[1] = 0; unload(0); CHECK(t_beats[0] == 32, "K45 a deck that stands does not count"); g_stop_key = 0;
    S(g_set, 0); keep_poll(); unload(0); CHECK(t_beats[0] == 4, "K46 switched off: the stock length again");

    /* a long loop: set as soon as the stick is gone, begun by the engine itself */
    #define PART() (g_sound[0] = 1, g_sound[0] = kp_frame_of(0, 0, kp_end(kp_of(0, 0)) * KP_PIECE, kp_of(0, 0)->size))
    fresh(); s = st_new(LONG); deck_load(0, s); turns(90); unload(0); g_stick[1].here = 0; PART(); turns(3); one = kp_beat_frames(0); int32_t li = g_sav_in[0], lo = g_sav_out[0]; g_cuts = 0;
    printf("INFO long: from %d to %d, %d beats, here to %d; says %s\n", li, lo, (lo - li + one / 2) / one, g_sound[0], g_said);
    CHECK(g_sav[0] && (lo - li + one / 2) / one == 128 && (lo + LOOP_LEAD + 60) % (one * 32) < 120 && lo + LOOP_SPARE <= g_sound[0] && li > 44100, "E1 a part is here: a loop of 32 bars that ends with a phrase, all of it here");
    old = 0; down = 1; for (int i = 0; i < 900 && !g_begun[0]; i++) { turns(1); int l = kr_left(0); if (old && l > old) down = 0; if (l >= 0) old = l; } turns(3);
    CHECK(g_begun[0] == 1 && !g_loops[0] && !g_silent[0] && !g_cuts && down && !strcmp(g_said, "1 RESCUE: LOOPS 32 BARS") && kr_beats(0) == 128, "E2 it begins by itself and says so; no short one"); printf("INFO begun %d, loops %d, silent %d, cuts %d, down %d, says %s, %d beats\n", g_begun[0], g_loops[0], g_silent[0], g_cuts, down, g_said, kr_beats(0));
    int round0 = kp_place(0), rounds = 0; for (int i = 0; i < 1500; i++) { int at = kp_place(0); turns(1); rounds += kp_place(0) < at; } printf("INFO long: %d times round, from %d\n", rounds, round0);
    CHECK(rounds >= 2 && !g_silent[0] && !g_loops[0] && !g_cuts && g_on_loop[0] == 2, "E3 again and again, no gap, nobody cuts it");
    g_stick[1].here = 1; for (int i = 0; i < 900 && g_on_loop[0]; i++) { turns(1); if (kp_of(0, 0)->back > 0) g_sound[0] = kp_frames(0); if (i % 4 == 0 && kp_of(0, 0)->back > 0) page(s, (long)((int64_t)(kp_place(0) + 770000) * len / kp_frames(0)) / 12288 * 12288 % len, b); }
    CHECK(g_exits == 1 && !g_on_loop[0] && !g_sav[0] && kp_place(0) > lo - 770000 && !g_silent[0] && !kr_beats(0), "E4 the stick is in again: when the song is decoded past the loop it is left, and does not come again"); turns(4); CHECK(!strcmp(g_said, "1 USB 1 IS BACK") && kr_left(0) == -1, "E5 and it says why");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(90); unload(0); g_stick[1].here = 0; PART(); turns(3); int was_set = g_sav[0]; S(g_d[0].state, 6); h_d0(s); g_s[0] = NULL; turns(2); CHECK(was_set && !g_sav[0], "E6 the next song does not inherit it");
    fresh(); g_bpm = 0; s = st_new(LONG); deck_load(0, s); turns(90); unload(0); PART(); turns(20); CHECK(!g_sav[0], "E7 a song without a grid gets none");
    fresh(); s = st_new(20); deck_load(0, s); turns(60); unload(0); g_sound[0] = kp_frames(0); turns(20); CHECK(!g_sav[0] && !g_loops[0], "E8 nor one that is all here");

    /* the stick was in again and is out once more: the copy has gone along with the deck, and where the long loop began is no longer here */
    fresh(); s = st_new(LONG); deck_load(0, s); turns(90); unload(0); g_stick[1].here = 0; PART(); turns(3); h_nlog = 0;
    { struct kp_song *k_ = kp_of(0, 0); int from_ = g_sav_in[0], exits_ = g_exits; for (int i = 0; i < 900 && !g_begun[0]; i++) turns(1);
      page(s, (long)(kp_byte_of(0, 0, from_, k_->size) / KP_PIECE + 3) * KP_PIECE, b); PART(); __atomic_add_fetch(&k_->went, 1, __ATOMIC_SEQ_CST); turns(3); CHECK(g_begun[0] && g_on_loop[0] == 2 && g_exits == exits_, "E9 gone a second time, all of the loop still here: it stays");
      for (uint32_t i = 0; i <= kp_byte_of(0, 0, from_, k_->size) / KP_PIECE; i++) if (k_->at[i]) take_out(k_, i);
      __atomic_add_fetch(&k_->went, 1, __ATOMIC_SEQ_CST); turns(3); CHECK(g_exits == exits_ + 1 && log_has("KEEP deck 1: its loop is left, its beginning is no longer here"), "E9b its beginning is no longer here: it is left before it jumps back"); }
    /* the same long loop with a decoder that sleeps at the end of what is here when the deck goes back */
    fresh(); s = st_new(LONG); deck_load(0, s); turns(90); unload(0); g_stick[1].here = 0; PART(); g_sleepy[0] = 1; turns(3); int slept = 0; rounds = 0;
    for (int i = 0; i < 4000; i++) { int at = kp_place(0); turns(1); rounds += kp_place(0) < at; slept += A(g_stale[0]) != 0; }
    printf("INFO asleep at the way back: %d rounds, silent %d, %d turns until it heard, %d short loops, place %d\n", rounds, g_silent[0], slept, g_loops[0], kp_place(0));
    CHECK(rounds >= 3 && slept >= 3 && !g_silent[0] && g_on_loop[0] == 2 && !g_loops[0], "E20 its decoder sleeps when the long loop goes back: it is woken for the new place, round after round, no gap, and the loop stays");
    /* and if it falls asleep with nobody the wiser, long after the way back */
    for (int i = 0; i < 4000 && !(kp_place(0) > g_sav_in[0] + 300000 && kp_place(0) < g_sav_in[0] + 330000); i++) turns(1);
    h_nlog = 0; g_silent[0] = 0; S(g_fill[0], 0); asks(kp_of(0, 0), kp_end(kp_of(0, 0)) * KP_PIECE); S(g_error[0], PCMR_NOREAD); S(g_stale[0], A(g_sound[0])); int stood = 0, was_at = 0;
    for (int i = 0; i < 200; i++) { was_at = kp_place(0); turns(1); stood += kp_place(0) == was_at; }
    printf("INFO stands still: %d turns, silent %d\n", stood, g_silent[0]);
    CHECK(stood > 0 && stood < 60 && !A(g_stale[0]) && kp_place(0) != was_at && log_has("KEEP deck 1: it plays and stands still at"), "E21 a deck that plays from memory and stands still: its decoder is woken, and the log says so");

    /* the keeper looks just between the page thread's -1 and the decoder's next look: the silence of 26 December */
    for (int how = 0; how < 2; how++) {
        fresh(); kp_hears = t_hears; s = st_new(LONG); deck_load(0, s); turns(90); unload(0); g_stick[1].here = 0; PART(); g_sleepy[0] = 2; turns(3); rounds = 0; int waits = 0, most_ = 0;
        for (int i = 0; i < 4000; i++) {
            int at = kp_place(0); turns(1); rounds += kp_place(0) < at; waits = A(g_waits_[0]) ? waits + 1 : 0; if (waits > most_) most_ = waits;
            if (how && i % 700 == 699 && !A(g_waits_[0])) { STATE(0) = 0; S(g_error[0], 0); S(g_waits_[0], 1); }      /* and if it hangs all the same */
        }
        printf("INFO page thread and decoder%s: %d rounds, silent %d, waited %d turns at most, %d short loops\n", how ? ", made to hang" : "", rounds, g_silent[0], most_, g_loops[0]);
        CHECK(rounds >= 3 && !g_silent[0] && g_on_loop[0] == 2 && !g_loops[0] && most_ < (how ? 15 : 3), how ? "E23 a decoder that waits for a page nobody fetches: it is freed after a second, long before the sound ends" : "E22 the word is not taken back under a decoder that still looks at it: the long loop goes round and round, no gap");
    }
    /* a hand on the platter for 5 s, again and again: that is no fault, and what the net does then must not hurt */
    { fresh(); kp_hears = t_hears; s = st_new(LONG); deck_load(0, s); turns(90); unload(0); g_stick[1].here = 0; PART(); g_sleepy[0] = 2; turns(3); rounds = 0; int slept_ = 0, most_ = 0, held_ = 0; h_nlog = 0;
      for (int i = 0; i < 4000; i++) { S(g_held[0], i % 400 >= 350); held_ += i % 400 == 350; int at = kp_place(0); turns(1); rounds += kp_place(0) < at; slept_ = !A(g_held[0]) && (A(g_error[0]) || A(g_waits_[0])) ? slept_ + 1 : 0; if (slept_ > most_) most_ = slept_; }
      printf("INFO held: %d times, %d rounds, silent %d, asleep %d turns at most, %d short loops\n", held_, rounds, g_silent[0], most_, g_loops[0]);
      CHECK(held_ == 10 && rounds >= 3 && !g_silent[0] && g_on_loop[0] == 2 && !g_loops[0] && most_ < 15, "E24 a hand on the platter while it plays from memory: the long loop stays, no gap when it is let go"); }
    kp_hears = NULL;

    /* the stick comes back */
    #define ON(n) do { for (int i_ = 0; i_ < (n); i_++) { later(100); turns(1); } } while (0)
    fresh(); s = st_new(LONG); deck_load(0, s); turns(40); k = kp_find((uintptr_t)s); g_stop_key = 1; unload(0); ON(20); CHECK(g_stick[1].open == 0 && !k->back, "B1 asked, not unmounted yet: its files are still there, and none is opened");
    g_stick[1].here = 0; ON(5); int none = k->back; g_stick[1].here = 1; ON(20); CHECK(!none && k->back == 1 && g_stick[1].open == 1 && !L_FILE(s) && log_has("in again, with the same file") && !strcmp(g_said, "1 USB 1 IS BACK"), "B2 it is in again: the same song, read by us alone, and it says so");
    wrong = 0; for (long at = 0; at < len; at += 12288) { int want = (int)(len - at < 12288 ? len - at : 12288); if (page(s, at, b) != want || !right(b, 1, LONG, at, want)) wrong++; turns(2); } CHECK(!wrong && !g_loops[0] && !L_FILE(s) && k->held <= 16, "B3 from there it plays to its end, every byte, in no more memory than before");
    CHECK(unload(0) && !g_stick[1].open && !g_stock_unload[0], "B4 it goes again: no file is open on it, at once, and the deck plays on"); g_stick[1].here = 0; ON(5); g_stick[1].here = 1; ON(20); CHECK(k->back == 1, "B5 and comes again");
    g_stick[1].here = 0; had = k->held; later(5000); page(s, 0, b); ON(20); CHECK(!k->back && k->held >= had - 1 && !g_stick[1].open, "B6 it is pulled in the middle of our reading: nothing is lost, no file is left open"); g_stick[1].here = 1; ON(30); CHECK(k->back == 1, "B7 found once more");
    fresh(); s = st_new(LONG); deck_load(0, s); turns(40); k = kp_find((uintptr_t)s); unload(0); g_stick[1].here = 0; ON(5); had = k->held; g_port = 2; ON(40); wrong = 0; for (long at = 0; at < 12 * 65536; at += 12288) if (page(s, at, b) != 12288 || !right(b, 1, LONG, at, 12288)) wrong++;
    CHECK(k->back == -1 && k->held == had && !wrong && !g_stick[2].open && log_has("another file of that name"), "B8 another stick with a song of that name and size: seen for what it is, not a byte of it is taken");
    unload(0); g_stick[2].here = 0; ON(3); g_port = 1; g_stick[1].here = 1; ON(20); CHECK(k->back == 1, "B9 that one goes and the right one comes: found");
    unload(0); g_stick[1].here = 0; ON(5); S(g_film, 1); g_stick[1].here = 1; before = g_reads; ON(20); wrong = 0; for (long at = 0; at < len; at += 12288) { int want = (int)(len - at < 12288 ? len - at : 12288); if (page(s, at, b) != want || !right(b, 1, LONG, at, want)) wrong++; turns(2); }
    CHECK(k->back == 1 && g_reads > before && !wrong, "B9f a film fetches all the time: a deck that plays from memory and whose stick is in again comes before it, every byte"); S(g_film, 0);
    fresh(); s = st_new(LONG); deck_load(0, s); turns(40); k = kp_find((uintptr_t)s); unload(0); g_stick[1].here = 0; ON(5); S(g_set, 0); keep_poll(); g_stick[1].here = 1; ON(20); CHECK(!k->back && !g_stick[1].open, "B10 switched off: not looked for");
    S(g_set, 1); keep_poll(); ON(20); CHECK(k->back == 1, "B11 on again: found");

    /* hot cues of a song that is not here as a whole */
    fresh(); g_hot[0] = 200000; g_hot[1] = 250000; s = st_new(LONG); deck_load(0, s); page(s, 0, b); turns(80); k = kp_find((uintptr_t)s); int pin = 0; for (int n = 33; n <= 37; n++) pin += k->at[n] != 0;
    CHECK(pin == 5 && k->held <= 16 && k->at[0] && k->at[7] && !k->at[44] && kp_ready(0, 2) == 2, "H1 where cue A leads is here, half a second before it and 10 s from there; B has no room; what comes next is here, too");
    unload(0); g_stick[1].here = 0; wrong = 0; for (long at = 34 * 65536; at < 37 * 65536; at += 12288) if (page(s, at, b) != 12288 || !right(b, 1, LONG, at, 12288)) wrong++; CHECK(!wrong, "H2 the stick is gone: the cue plays");
    fresh(); g_hot[0] = 200000; s = st_new(LONG); deck_load(0, s); page(s, 0, b); turns(80); before = g_reads; turns(60); int calm = g_reads == before; g_hot[0] = 280000; turns(80); k = kp_find((uintptr_t)s); int there = 0, gone = 0; for (int n = 47; n <= 51; n++) there += k->at[n] != 0; for (int n = 33; n <= 37; n++) gone += !k->at[n];
    CHECK(calm && there == 5 && gone == 5 && k->held <= 16, "H3 nothing is read twice while nothing changes; the DJ sets the cue anew: the new place comes, the old one goes");
    page(s, 20 * 65536, b); turns(4); CHECK(copy_out(k, 20 * 65536, b, 12288, 0) > 0 && k->held <= 16, "H4 and where it plays always comes first");

    /* the same song loaded again on its deck (TRACK SEARCH back, LOAD): its copy waits for it, and is compared before a byte of it is given out */
#define AGAIN(no) do { S(g_d[0].state, 7); h_d0(g_s[0]); g_s[0] = NULL; turns(3); g_held_ = (int)kp_held(); s = st_new(no); deck_load(0, s); S(g_d[0].id, id_); } while (0)
    { int g_held_, id_; fresh(); S(t_jump, 1); keep_poll(); s = st_new(2); deck_load(0, s); turns(30); id_ = A(g_d[0].id); k = kp_find((uintptr_t)s); int whole_ = k && k->state == KP_WHOLE; before = g_reads;
      AGAIN(2); int out_ = kp_find((uintptr_t)s) == NULL; turns(6); k = kp_find((uintptr_t)s); printf("INFO again: %d pieces waited, %d reads\n", g_held_, g_reads - before);
      CHECK(whole_ && out_ && g_held_ > 0 && k && k->state == KP_WHOLE && log_has("the same song again") && g_reads - before <= 6 && xrr_keep_sign(0) == KEEP_SIGN_ALL && g_stick[1].open == 1, "T1 the same song again: its copy is used, not read again, and only the player's file is open");
      CHECK(all_right(s, 1, 2), "T2 every byte of it");
      S(g_d[0].state, 7); __atomic_add_fetch(&g_d[0].id, 1, __ATOMIC_SEQ_CST); h_d0(s); g_s[0] = NULL; turns(8); CHECK(!kp_held() && !songs(), "T3 another song is on its way: the old one's memory goes back at once");
      fresh(); S(t_jump, 1); keep_poll(); s = st_new(2); deck_load(0, s); turns(30); id_ = A(g_d[0].id); S(g_d[0].state, 7); h_d0(s); g_s[0] = NULL; turns(100); CHECK(!kp_held(), "T4 a load that never comes: it does not wait for ever");
      fresh(); S(t_jump, 1); keep_poll(); s = st_new(2); deck_load(0, s); turns(30); id_ = A(g_d[0].id); g_stick[2].here = 1; S(g_port, 2); AGAIN(2); int w_ = 0; for (int i = 0; i < 40; i++) { turns(1); if (page(s, 12288 * i % 400000 / 12288 * 12288, b) > 0 && !right(b, 2, 2, 12288 * i % 400000 / 12288 * 12288, 12288)) w_++; }
      CHECK(!w_ && g_held_ > 0 && all_right(s, 2, 2), "T5 another stick with a song of that name and size: seen for what it is, not a byte of the old copy");
      fresh(); s = st_new(2); deck_load(0, s); turns(30); id_ = A(g_d[0].id); AGAIN(2); CHECK(!g_held_, "T6 rescue_jump = off: as before"); }

    /* the whole song is here, its stick goes and comes: the deck stays on its memory, and says so */
    { fresh(); s = st_new(2); deck_load(0, s); turns(2); int part_ = xrr_keep_sign(0); turns(30); int all_ = xrr_keep_sign(0); unload(0); g_stick[1].here = 0; ON(4); int went_ = xrr_keep_sign(0), told_ = !strcmp(g_said, "1 USB 1 IS OUT"); struct xrr_kept o_; int is_ = xrr_kept(0, &o_);
      CHECK(part_ > 0 && part_ < 100 && all_ == KEEP_SIGN_ALL && went_ == KEEP_SIGN_OUT && told_, "V1 the sign: a part, all of it, and out");
      CHECK(is_ && o_.percent == 100 && o_.secs == -1 && !o_.why[0] && !strncmp(o_.title, "Song ", 5) && o_.mb == o_.of && o_.kind == 2, "V2 what the page and the list get");
      g_stick[1].here = 1; ON(20); int back_ = xrr_keep_sign(0); before = g_reads; CHECK(back_ == KEEP_SIGN_BACK && !strcmp(g_said, "1 USB 1 IS BACK") && !g_stick[1].open && !L_FILE(s) && log_has("the deck stays on its memory"), "V3 the stick is in again: it says so, and nothing holds a file open on it");
      CHECK(all_right(s, 1, 2) && g_reads == before, "V4 every byte still comes from memory"); int n_ = g_nsaid; ON(20); CHECK(g_nsaid == n_, "V5 said once");
      kp_gone(0, 2, 1); g_stick[1].here = 0; ON(6); CHECK(xrr_keep_sign(0) == KEEP_SIGN_OUT && all_right(s, 1, 2) && !strcmp(g_said, "1 USB 1 IS OUT"), "V6 it goes once more: the same words, the song plays on"); }

    /* how much it says */
    { snprintf(t_words, sizeof t_words, "sign only"); fresh(); snprintf(t_words, sizeof t_words, "sign only"); keep_poll(); s = st_new(2); deck_load(0, s); turns(30); unload(0); g_stick[1].here = 0; ON(4); CHECK(!g_nsaid && xrr_keep_sign(0) == KEEP_SIGN_OUT, "W1 sign only: the sign and no words");
      snprintf(t_words, sizeof t_words, "silent"); keep_poll(); CHECK(!xrr_keep_sign(0) && !g_nsaid, "W2 silent: not even the sign");
      fresh(); snprintf(t_words, sizeof t_words, "silent"); keep_poll(); s = st_new(LONG); deck_load(0, s); page(s, 0, b); turns(40); unload(0); g_stick[1].here = 0; ENDS(0, s, 5000000); turns(6); CHECK(g_nsaid && strstr(g_said, " LEFT, THEN LOOPS") && xrr_keep_sign(0) == KEEP_SIGN_LEFT, "W3 but a song that will not reach its end says so always"); }

    /* all mods off */
    { fresh(); s = st_new(2); deck_load(0, s); turns(30); S(t_mods, 0); keep_poll(); turns(6); CHECK(!kp_held() && !xrr_keep_sign(0) && !xrr_keep_runs(), "Y1 all mods off: nothing is left of it");
      S(t_stock, 1); keep_poll(); turns(30); CHECK(xrr_keep_sign(0) == KEEP_SIGN_ALL && xrr_keep_runs(), "Y2 but with rescue_stock it goes on"); int c_ = 0; later(1000); const rrp_view *v_ = xrr_keep_stock_sign(&c_); CHECK(v_ && c_ && v_->w <= 80, "Y3 with one small sign on the player's own screen");
      unload(0); g_stick[1].here = 0; ON(4); CHECK(all_right(s, 1, 2) && xrr_keep_state(0) == KEEP_ALONE, "Y4 and its stick may go"); S(g_set, 0); keep_poll(); CHECK(!xrr_keep_runs(), "Y5 keep_songs = off is off, there too"); }

    /* Deck 3 and 4: their songs are in memory anyway */
    { fresh(); S(g_xd, 1); g_xd_state = XD_PLAYING; g_xd_loaded = 1000; keep_poll(); int in_ = xrr_keep_sign(2); t_media[2] = 0; keep_poll(); CHECK(in_ == KEEP_SIGN_ALL && xrr_keep_sign(2) == KEEP_SIGN_OUT && !strcmp(g_said, "3 USB 1 IS OUT") && !xrr_keep_sign(3), "Z1 Deck 3: the same sign, the same words");
      t_media[2] = 1; keep_poll(); CHECK(xrr_keep_sign(2) == KEEP_SIGN_ALL, "Z2 in again"); g_xd_loaded = 400; keep_poll(); int p_ = xrr_keep_sign(2); t_media[2] = 0; keep_poll(); printf("INFO Deck 3: %s\n", g_said); CHECK(p_ == 40 && xrr_keep_sign(2) == KEEP_SIGN_LEFT && strstr(g_said, "STOPS"), "Z3 only a part of it: it says that it will stop"); t_media[2] = 1; g_xd_loaded = 1000; S(g_xd, 0); keep_poll();
      g_xd_loaded = 400; S(g_xd, 1); g_nsaid = g_goes = 0; h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2); CHECK(g_nsaid == 1 && !strcmp(g_said, "3 ONLY 40% IS IN MEMORY") && !g_goes, "Z4 USB STOP pressed while Deck 3 still loads: it says so, and nothing has happened yet"); h_mute((uint32_t)(uintptr_t)g_d[0].ui, 0, 2);
      snprintf(t_words, sizeof t_words, "sign only"); keep_poll(); g_nsaid = 0; h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2); CHECK(!g_nsaid, "Z5 sign only: no words"); snprintf(t_words, sizeof t_words, "clear"); keep_poll();
      g_xd_loaded = 1000; g_nsaid = 0; h_mute((uint32_t)(uintptr_t)g_d[0].ui, 1, 2); CHECK(!g_nsaid, "Z6 it is here as a whole: nothing to say"); S(g_xd, 0); keep_poll(); }
    /* USB STOP is there to let go of the stick: the decks close what they still read, and the log says when it was unmounted and what held it */
    { fresh(); S(g_spare, 1); s = st_new(1); deck_load(0, s); turns(40); snprintf(t_mounts, sizeof t_mounts, "%s/xrr_mounts_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid()); FILE *f_ = fopen(t_mounts, "w"); fputs("/dev/sda1 /media/usb1/sda1 vfat rw 0 0\n", f_); fclose(f_);
      g_stop_key = 1; g_goes = 0; h_nlog = 0; long now_ = xrr_now_ms(); CHECK(unload(0) && g_goes == 2 && log_has("KEEP deck 1 plays on, step 1: its stick (USB1) goes, USB STOP"), "S1 USB STOP: decks 3 and 4 are told which stick goes, once");
      ku_look(now_ + 1000); int early_ = log_has("USB1 is"); ku_look(now_ + 1600); int late_ = log_has("USB1 is still there"); h_nlog = 0; ku_look(now_ + 3000); int once_ = !log_has("USB1 is"); f_ = fopen(t_mounts, "w"); fputs("/dev/sdb1 /media/usb2/sdb1 vfat rw 0 0\n", f_); fclose(f_);
      ku_look(now_ + 3100); CHECK(!early_ && late_ && once_ && log_has("KEEP USB1 is let go of, "), "S2 the log: still there after 1.5 s, once, then let go of"); h_nlog = 0; ku_look(now_ + 3200); CHECK(!log_has("USB1 is"), "S3 and that is all");
      unlink(t_mounts); snprintf(t_mounts, sizeof t_mounts, "/nowhere"); g_stop_key = 0; unload(0); ku_look(now_ + 9000); CHECK(!log_has("USB1 is"), "S4 cannot be told: it says nothing"); snprintf(t_mounts, sizeof t_mounts, "/dev/null"); g_stick[1].here = 1; }

    /* more room than all that needs */
    /* One song, two decks: two streams, not two copies. The first to go takes no memory with it. */
    fresh(); S(g_share, 1); keep_poll(); s = st_new(1); deck_load(0, s); turns(30); before = g_reads; two = st_new(1); deck_load(1, two); turns(30); k = kp_find((uintptr_t)s); k2 = kp_find((uintptr_t)two);
    CHECK(k && !kp_share(kp_mark() - 1, 1, 1, k->kind, k->size) && k->borrowers == 1,
          "DEDUP0 a stale stream is rejected before reading its path or pinning its owner");
    CHECK(k && k2 && k != k2 && k->state == KP_WHOLE && k2->state == KP_WHOLE && k2->shared && k->held == k->pieces && k2->held == k2->pieces && kp_held() == k->pieces, "DEDUP1 the same song on both decks: one set of pieces, two streams");
    CHECK(g_reads - before <= 6, "DEDUP1b the second load compares a few pieces, not another whole file");
    CHECK(all_right(s, 1, 1) && all_right(two, 1, 1), "DEDUP2 both read every byte of their own stream from that copy");
    h_d0(s); g_s[0] = NULL; S(g_d[0].state, 6); turns(5); k2 = kp_find((uintptr_t)two); CHECK(k2 && k2->state == KP_WHOLE && kp_held() == k2->pieces && all_right(two, 1, 1), "DEDUP3 the first deck lets go: the second keeps the whole song, and no byte is lost");
    h_d0(two); g_s[1] = NULL; S(g_d[1].state, 6); turns(5); CHECK(!kp_held() && !songs(), "DEDUP4 the last deck lets go: the shared copy goes back");
    fresh(); S(g_share, 0); keep_poll(); s = st_new(1); two = st_new(1); deck_load(0, s); deck_load(1, two); turns(30); CHECK(kp_held() > 6, "DEDUP5 sharing off: two copies as before");
    fresh(); S(g_share, 1); keep_poll(); s = st_new(1); deck_load(0, s); turns(30); g_port = 2; two = st_new(1); deck_load(1, two); turns(30); k = kp_find((uintptr_t)s); k2 = kp_find((uintptr_t)two);
    CHECK(k && k2 && !k2->shared && all_right(s, 1, 1) && all_right(two, 2, 1), "DEDUP6 same name and size, different bytes: never shared");
    fresh(); S(g_share, 1); S(t_jump, 1); keep_poll(); s = st_new(1); deck_load(0, s); turns(30); two = st_new(1); deck_load(1, two); turns(30); k = kp_find((uintptr_t)s); k2 = kp_find((uintptr_t)two);
    h_d0(two); g_s[1] = NULL; S(g_d[1].state, 6); turns(5); k = kp_find((uintptr_t)s); CHECK(k && k->state == KP_WHOLE && !k->borrowers && kp_held() == k->pieces && all_right(s, 1, 1), "DEDUP7 the borrower goes first: the owner and its whole song stay");
    h_d0(s); g_s[0] = NULL; S(g_d[0].state, 6); turns(5); CHECK(!kp_held() && !songs(), "DEDUP8 and then the owner: nothing is held, even with Quick restart on");

    /* more room than all that needs */
    fresh(); S(g_spare, 1); s = st_new(LONG); deck_load(0, s); turns(120); k = kp_find((uintptr_t)s); CHECK(k->state == KP_WHOLE && xrr_keep_state(0) == KEEP_ALL && all_right(s, 1, LONG), "M1 a long song, and nobody else wants the room: whole");
    two = st_new(LONG + 1); deck_load(1, two); g_master = 0; turns(120); k2 = kp_find((uintptr_t)two); printf("INFO spare: %u and %u pieces of %u\n", (unsigned)k->held, (unsigned)k2->held, KP_STORE);
    CHECK(kp_ready(1, 2) == 2 && k2->held >= 16 && k->held + k2->held <= KP_STORE && kp_ready(0, 2), "M2 the other deck gets its share at once, the first gives it");
    before = g_reads; g_master = 1; turns(40); CHECK(g_reads == before, "M3 the MASTER changes: not one piece is read twice"); g_plays[0] = 0; h0 = k->held; turns(10); CHECK(k->held == h0, "M4 one stops: it keeps what it has");
    g_live = 1; S(g_mem, 81); turns(20); CHECK(kp_held() <= 32 && kp_ready(1, 2), "M5 memory gets short: it goes back"); 

    /* all at once */
    fresh(); S(g_slow_us, 50); S(g_spare, 1); S(g_hot[0], 200000);
    pthread_t w, v, d0, d1; pthread_create(&w, NULL, run_keeper, NULL); pthread_create(&v, NULL, run_reader, NULL); pthread_create(&d0, NULL, run_deck, (void *)0); pthread_create(&d1, NULL, run_deck, (void *)1);
    for (int i = 0; i < 1200; i++) { usleep(10000); later(20); if (i % 100 == 50) S(g_mem, 60); if (i % 100 == 60) S(g_mem, 245); S(g_ahead[i & 1], 100000 + i * 997 % 670000); xrr_keep_state(i & 1); h_emloop(i & 1); if (i % 25 == 0) keep_poll(); }
    S(g_stop, 1); pthread_join(d0, NULL); pthread_join(d1, NULL); pthread_join(w, NULL); pthread_join(v, NULL); g_s[0] = g_s[1] = NULL; turns(4);
    int open = 0; for (int i = 0; i < 8; i++) open += g_stick[i].open;
    printf("INFO %d loads, %d pages, %d of them without the stick, %d wrong\n", g_loads, g_pages, g_gone_plays, g_wrong);
    CHECK(!g_wrong && g_loads > 50 && g_gone_plays > 100, "K30 loads, reads, sticks and memory all at once: never a wrong byte");
    CHECK(!open && !songs() && !kp_held(), "K31 afterwards no file is open and no memory held");

    /* the reader hangs on a dead stick with one song: the other's memory does not wait for it */
    fresh(); s = st_new(20); deck_load(0, s); turns(40); two = st_new(21); deck_load(1, two); turns(1); S(g_stop, 0); S(g_slow_us, 400000);
    pthread_create(&v, NULL, run_reader, NULL); usleep(100000); pthread_create(&w, NULL, run_keeper, NULL); struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); S(g_d[0].state, 6); h_d0(s); S(g_s[0], NULL); k2 = kp_find((uintptr_t)two);
    while (kp_held() > A(k2->held)) usleep(200);
    clock_gettime(CLOCK_MONOTONIC, &t1); long took = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000; int busy = A(k2->busy); printf("INFO given back in %ld ms, the reader %s at the stick\n", took, busy ? "still" : "not");
    CHECK(took < 100 && busy, "R4 a song goes at once although the reader waits for the stick"); S(g_stop, 1); pthread_join(v, NULL); pthread_join(w, NULL); fresh();
    RESULT();
}
