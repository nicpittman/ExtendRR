/* host_hop_rig.h -- ExtendRR: an extra deck whose every sample can be read, for tests/host_hop_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song says its own place: left = the frame mod 32000 + 1, right = how many 32000 before it, + 1. It comes as an MP3 (each frame has its
 * number in it, and a decoder that needs g_dec_us for one) or as a real FLAC. Files, decoder threads, window, line, ring and xd_vary.c are
 * the real ones. Master Tempo is a model with a thread of its own: it reads up to 15000 frames ahead and 4000 back, as the
 * player's does, and puts out pieces of 64 frames of the song; what the player's makes of them is for the rig with the real program.
 * rounds() is the audio thread, one block each 1.451 ms, and keeps every block with the line's frame it began at.
 */
static volatile int g_in; static uint32_t g_word = 1;
int xrr_patch_all(const xrr_patch *p, int n) { (void)n; g_in += strstr(p->what, "back") ? -1 : 1; return 0; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
int rrp_peek(uint32_t a, void *o, size_t n) { if (a != (uintptr_t)&g_word || n != 4) return -1; *(uint32_t *)o = g_word; return 0; }
long xrr_thread_background_nth(int i) { (void)i; return 0; }
int rrp_deck_rec(int d, uint32_t *s, int *k, uint32_t *i) { (void)d; *s = 1; *k = 0; *i = 0; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *s) { (void)d; (void)o; (void)s; return 1; }
int xd_ways(int w) { (void)w; return XD_OK; }
int xd_ways_in(void) { return 0; }
int xd_seat(int d) { (void)d; return 0; }
int xd_join(void *m, xd_f2 *o) { (void)m; (void)o; return 0; }
void xd_join_back(void *m, const xd_f2 *o) { (void)m; (void)o; }
void xd_power_mine(int w, struct xd_self *m) { (void)w; (void)m; }
void xd_power_audio(uint32_t us) { (void)us; }
void xd_round_over(void) { }
static void t_update(void *self, int n) { (void)self; (void)n; }
#undef A_MASTERCH_UPDATE
#define A_MASTERCH_UPDATE ((uintptr_t)t_update)
#undef MASTERCH_UPDATE_W0
#define MASTERCH_UPDATE_W0 (*(uint32_t *)(uintptr_t)t_update)

/* ---- the MP3 decoder ---- */
static volatile int g_dec_us = 1300;               /* a frame of 26 ms with 5 % of a core */
static int p_one(int64_t f) { return (int)(f % 32000) + 1; }
static volatile int g_sine;                                 /* a tone instead of the numbers */
static void p_frame(int64_t f, int16_t *o) { if (g_sine) o[0] = o[1] = (int16_t)lrint(16000 * sin(2 * M_PI * 110 * (double)f / 44100)); else { o[0] = (int16_t)p_one(f); o[1] = (int16_t)(f / 32000 + 1); } }
static uint32_t g_fed[4]; static int g_nfed;
static int m_init(void) { return 0; } static void *m_new(const char *a, int *e) { (void)a; (void)e; return malloc(8); } static int m_param(void *h, int a, long b, double c) { (void)h; (void)a; (void)b; (void)c; return 0; }
static int m_ok(void *h) { (void)h; g_nfed = 0; return 0; } static int m_format(void *h, long a, int b, int c) { (void)h; (void)a; (void)b; (void)c; return 0; } static void m_free(void *h) { free(h); }
static int m_feed(void *h, const uint8_t *p, size_t n) { (void)h; (void)n; g_fed[g_nfed++ & 3] = (uint32_t)(p[40] | p[41] << 7 | p[42] << 14); return 0; }
static int m_decode(void *h, int64_t *num, uint8_t **au, size_t *by)
{
    static int16_t pcm[2304]; (void)h; (void)num;
    if (!g_nfed) return -10;
    int64_t f = (int64_t)g_fed[0] * 1152; g_nfed = 0;
    for (int i = 0; i < 1152; i++) p_frame(f + i, pcm + 2 * i);
    if (g_dec_us) usleep((unsigned)g_dec_us);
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
#undef XD_MP3_CODE
#define PLT_MPG_INIT m_init
#define PLT_MPG_NEW m_new
#define PLT_MPG_PARAM m_param
#define PLT_MPG_FORMAT0 m_ok
#define PLT_MPG_FORMAT m_format
#define PLT_MPG_OPEN_FEED m_ok
#define PLT_MPG_FEED m_feed
#define PLT_MPG_DECODE m_decode
#define PLT_MPG_DELETE m_free
#define XD_MP3_CODE { (uintptr_t)&g_word, 1 }

#include "../src/mods/decks/xd_file.c"
#include "host_aac.h"
#include "../src/mods/decks/xd_dec.c"
#include "../src/mods/decks/xd_rate.c"
#include "../src/mods/decks/xd_load.c"
#include "../src/mods/decks/xd_mix.c"
#define g_row vary_row                             /* xd_rate.c has some of these names too */
#define g_made vary_made
#define bessel0 vary_bessel0
#define one vary_one
#undef TAPS
#undef uint32_t                                   /* it counts on 32 bits, and has no address in one */
#include "../src/mods/decks/xd_vary.c"
#define uint32_t uintptr_t
#undef g_row
#undef g_made
#undef bessel0
#undef one
#include "../src/mods/decks/xd_hop_grid.c"
#include "../src/mods/decks/xd_stems.c"
#include "../src/mods/decks/xd_hop.c"
#include "../src/mods/decks/xd_hand.c"
#include "../src/mods/decks/xd_hold.c"
#include "../src/mods/decks/xd_hop_ask.c"
#define be cues_be
#define frames cues_frames
#include "../src/mods/decks/xd_cues.c"
#undef be
#undef frames
#define V_SLOTS engine_v_slots
int xrr_cfg_on(const char *key, int def) { (void)key; return def; }
#include "../src/mods/decks/xd_engine.c"

/* The race check: the window's reader takes no lock. It copies, then looks whether it was written over meanwhile, and gives silence if so (xd_load.c). The
 * checker does not know that way; every read is in xd_win_read, everything else is checked. That no such sound is heard: stretches(), the holes */
#if defined __SANITIZE_THREAD__
const char *__tsan_default_suppressions(void); const char *__tsan_default_suppressions(void) { return "race:xd_win_read\n"; }
#endif

/* ---- Master Tempo's model ---- */
enum { W_BLOCKS = 512 };
static struct { pthread_mutex_t m; struct xd_tempo *t; int on; unsigned gen; double at; float speed; unsigned in, out; struct { xd_f2 s[XD_BLOCK]; double at; } b[W_BLOCKS]; } g_w = { .m = PTHREAD_MUTEX_INITIALIZER };
static void *worker(void *a)
{
    static xd_f2 in[4000 + 4096 + 4000]; static xd_f2 made[16][XD_BLOCK]; (void)a;
    for (;;) {
        pthread_mutex_lock(&g_w.m);
        double at = g_w.at, sp = g_w.speed; unsigned gen = g_w.gen; struct xd_tempo *t = g_w.t;
        int go = g_w.on && (g_w.in - g_w.out) * XD_BLOCK * sp < 9500 && g_w.in - g_w.out < W_BLOCKS - 16;
        pthread_mutex_unlock(&g_w.m);
        if (!go) { usleep(700); continue; }
        int32_t from = (int32_t)floor(at) - 4000; int n = 8000 + (int)(16 * XD_BLOCK * sp) + 1;
        t->read(t->who, from, in, n);
        for (int j = 0; j < 16; j++) memcpy(made[j], in + ((int32_t)floor(at + j * XD_BLOCK * sp) - from), sizeof made[j]);
        usleep(1000);
        pthread_mutex_lock(&g_w.m);
        if (gen == g_w.gen) { for (int j = 0; j < 16; j++) { memcpy(g_w.b[g_w.in % W_BLOCKS].s, made[j], sizeof made[j]); g_w.b[g_w.in % W_BLOCKS].at = at + j * XD_BLOCK * sp; g_w.in++; } g_w.at = at + 16 * XD_BLOCK * sp; }
        pthread_mutex_unlock(&g_w.m);
    }
}
static void w_reset(void) { pthread_mutex_lock(&g_w.m); g_w.on = 0; g_w.gen++; g_w.in = g_w.out = 0; pthread_mutex_unlock(&g_w.m); }
int xd_tempo_known(void) { return 1; }
int xd_tempo_make(struct xd_tempo *t) { static pthread_t th; xd_vary_make(); t->mt = -1; pthread_mutex_lock(&g_w.m); g_w.t = t; if (!th) pthread_create(&th, NULL, worker, NULL); pthread_mutex_unlock(&g_w.m); t->mgr = 1; return 0; }
void xd_tempo_new_song(struct xd_tempo *t) { t->frac = 0; w_reset(); }
void xd_tempo_set(struct xd_tempo *t, float v, int mt)
{
    mt = mt && v != 1.f;
    if (mt != t->mt) { w_reset(); t->mt = mt; t->speed = 0; }
    if (v != t->speed) { pthread_mutex_lock(&g_w.m); g_w.speed = v; pthread_mutex_unlock(&g_w.m); t->speed = v; }
}
int xd_tempo_settling(const struct xd_tempo *t) { (void)t; return 0; }
int xd_tempo_waiting(uint32_t m) { (void)m; return -1; }
void xd_worker_prio(void) { }
int xd_tempo_run(struct xd_tempo *t, xd_f2 *o)
{
    if (t->mt != 1) { xd_vary_run(t, o); return 1; }
    t->frac = 0; int ok = 0;
    pthread_mutex_lock(&g_w.m);
    if (!g_w.on) { g_w.on = 1; g_w.at = t->pos; }
    else if (g_w.in - g_w.out > 1) { memcpy(o, g_w.b[g_w.out % W_BLOCKS].s, sizeof g_w.b[0].s); g_w.out++; t->pos = (int32_t)floor(g_w.b[g_w.out % W_BLOCKS].at); ok = 1; }
    pthread_mutex_unlock(&g_w.m);
    return ok;
}

/* ---- files ---- */
static char g_path[64];
static void put(const void *p, size_t n) { FILE *f = fopen(g_path, "wb"); fwrite(p, 1, n, f); fclose(f); }
static void make_mp3(uint32_t frames)
{
    uint32_t n = frames / 1152; uint8_t *p = calloc(n, 417);
    for (uint32_t i = 0; i < n; i++) { uint8_t *f = p + i * 417; memcpy(f, "\xff\xfb\x90\x00", 4); f[40] = i & 127; f[41] = i >> 7 & 127; f[42] = i >> 14 & 127; }
    put(p, n * 417); free(p);
}
static uint8_t *g_b; static uint32_t g_acc; static int g_nacc;
static void bits(uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) { g_acc = g_acc << 1 | (v >> i & 1); if (++g_nacc == 8) { *g_b++ = (uint8_t)g_acc; g_acc = 0; g_nacc = 0; } } }
static uint8_t crc8(const uint8_t *p, size_t n) { uint8_t c = 0; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 7 : c << 1); } return c; }
static uint16_t crc16(const uint8_t *p, size_t n) { uint16_t c = 0; while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x8005 : c << 1); } return c; }
static void make_flac(uint32_t frames)
{
    uint32_t n = frames / 4096; uint8_t *all = malloc(n * 16500 + 100); g_b = all; memcpy(g_b, "fLaC", 4); g_b += 4;
    bits(0x80, 8); bits(34, 24); bits(4096, 16); bits(4096, 16); bits(0, 24); bits(0, 24); bits(44100, 20); bits(1, 3); bits(15, 5); bits(0, 4); bits(n * 4096, 32); for (int i = 0; i < 16; i++) bits(0, 8);
    for (uint32_t b = 0; b < n; b++) {
        uint8_t *f = g_b; int16_t s[2];
        bits(0x3ffe, 14); bits(0, 2); bits(12, 4); bits(9, 4); bits(1, 4); bits(4, 3); bits(0, 1);
        if (b < 128) bits(b, 8); else { bits(0xc0 | b >> 6, 8); bits(0x80 | (b & 63), 8); }
        bits(crc8(f, (size_t)(g_b - f)), 8);
        for (int c = 0; c < 2; c++) { bits(2, 8); for (int i = 0; i < 4096; i++) { p_frame((int64_t)b * 4096 + i, s); bits((uint32_t)s[c] & 0xffff, 16); } }
        bits(crc16(f, (size_t)(g_b - f)), 16);
    }
    put(all, (size_t)(g_b - all)); free(all);
}

/* ---- the audio thread, and what it got ---- */
enum { REC = 60000 };
static struct rec { int32_t v; uint32_t frac; float speed; int plain, some, set; xd_f2 s[XD_BLOCK]; } g_r[REC]; static int g_n, g_late, g_where_bad, g_where_ok;
static int64_t s_clock(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000; }
static int64_t g_t; static int g_pace = 1451;            /* us a round; less: time goes faster */
static void one_round(void)
{
    struct xd_deck *k = &xd_deck[0]; struct rec *r = &g_r[g_n % REC]; uint32_t in = __atomic_load_n(&k->in, __ATOMIC_ACQUIRE), o = k->out; struct xd_diag d;
    memset(r, 0, sizeof *r);
    while (o != in && k->ring[o % XD_AHEAD].turn != k->turn) o++;
    if (o != in) { const struct xd_block *b = &k->ring[o % XD_AHEAD]; r->v = b->v; r->frac = b->frac; r->plain = b->plain; r->set = 1; r->speed = 1 + (float)(k->tempo + k->bend) / 100000; }
    int32_t said; int runs = xd_where(0, &said); uint32_t turn = k->turn;
    xd_take_all(); r->some = k->sounds;
    if (runs && r->some && r->set && k->tempo + k->bend == 0 && turn == k->turn) { if (said == k->heard) g_where_ok++; else g_where_bad++; }           /* what is taken next, said before */ if (r->some) memcpy(r->s, k->now, sizeof r->s);
    g_n++; xd_look(&d); g_late += (int)d.late;
    if (!g_t) g_t = s_clock();
    g_t += g_pace; int64_t w = g_t - s_clock(); if (w > 0) usleep((unsigned)w); else if (w < -20000) g_t = s_clock();       /* this machine stood still */
}
static uint32_t jumps(void) { xd_hop_lock(&xd_deck[0]); uint32_t n = xd_deck[0].h.jumps; xd_hop_unlock(&xd_deck[0]); return n; }
static void rounds(int ms) { for (int i = ms * 1000 / 1451; i-- > 0; ) one_round(); }

/* What was heard, as stretches in which the song's frame is the line's frame + d */
struct stretch { double d, from, to; int odd, block; double first, last; };        /* the line's frames it was heard in; frames before it that are no frame of the song (the fade); the block; the song's first and last frame */
static struct stretch g_s[4000]; static int g_ns, g_odd_most, g_holes;
static int place(const struct rec *r, int i, double *line, double *song)
{
    double l = r->s[i].l * 32768., n = r->s[i].r * 32768., t = lrint(n);
    *line = r->plain ? r->v + 1 + r->frac / 4294967296. + i * (double)r->speed : r->v + i;
    if (fabs(n - t) > 2e-3 || t < 1 || l < 0.9 || l > 32000.1) return 0;
    *song = (t - 1) * 32000 + l - 1;
    return 1;
}
static void stretches(int from)
{
    if (from < 0) { printf("INFO no completed scenario starts the stretch recorder\n"); return; }
    double L, P, d = 0; int have = 0, odd = 0, same = 0; double cand = 0, cl = 0, cp = 0; int cb = 0;
    g_ns = g_odd_most = g_holes = 0;
    for (int b = from; b < g_n; b++) {
        const struct rec *r = &g_r[b % REC];
        if (!r->some || !r->set) { if (have) g_holes++; continue; }
        for (int i = 0; i < XD_BLOCK; i++) {
            int ok = place(r, i, &L, &P);
            if (have && ok && fabs(P - L - d) < 0.2) { struct stretch *s = &g_s[g_ns - 1]; s->to = L; s->last = P; odd = same = 0; continue; }
            if (have) { double w = fmod(L + d, 32000); if (r->plain && (r->frac || r->speed != 1) && (w < 40 || w > 31960)) continue; }        /* the numbers begin again here, and a filter lies over it */
            odd++;
            if (ok && same && fabs(P - L - cand) < 0.2) same++; else if (ok) { same = 1; cand = P - L; cl = L; cp = P; cb = b; } else same = 0;
            if (same == 24) {
                d = cand; have = 1;
                if (g_ns < 4000) g_s[g_ns++] = (struct stretch){ d, cl, L, odd - 24, cb, cp, P };
                if (g_ns > 1 && odd - 24 > g_odd_most) g_odd_most = odd - 24;
                odd = same = 0;
            }
        }
    }
    if (odd > g_odd_most) g_odd_most = odd;
}
