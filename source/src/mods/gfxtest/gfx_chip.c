/* gfx_chip.c -- ExtendRR: what the player's graphics chip can do (GX_CHIP and GX_SONGS, see gfxtest.h and gfx.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The library waits for the chip without an end (g2d_finish). So whoever asks may be lost, and these are the rules:
 *   - one thread of its own asks, at a low place; it is never the sound's, the screen's or the poll thread. A second one only for GX_COVERS
 *   - it writes down when each question began. The poll thread looks (gc_watch): 2 s without an answer, and the chip is never asked again
 *     until power off. Nobody waits for the lost thread, and what it had of the chip's memory stays where it is
 *   - everything happens in memory of our own, off the screen, with a mark before and behind it that nobody may change
 *   - under 4 MB of the chip's memory; it is given back at the end
 *   - only one handle for each thread: the library wants it so
 * A thread that is done does not end but waits for the next run: what the library does when a thread ends is not proven.
 */
#include "../../core/xrr.h"
#include "../../ask/prof.h"
#include "gfx.h"
#include <sys/resource.h>
#include <sys/syscall.h>

const char *const xrr_gx_step_name[GX_STEPS] = { "Copy, one by one", "Copy, 10 at once", "Copy, 100 at once", "Twice as large", "Fill", "100 small pieces", "There and back", "The player's windows" };
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define PIC       (GX_DOTS * 2)
#define PAD       4096                           /* before and behind each picture */
#define MARK      0xa5c35a3cu
#define MOST_US   1500000u                       /* so long one step may measure */
#define ONCE_US   500000u                        /* so much is given to the chip at once, at most: well below GC_SILENT_MS */
#define PHASE_MS  15000
#define LATE_US   2400                           /* as the profile and the deck test */
#define BENCH_LATE_US 3000000                    /* with quick: a busy computer */

/* ---- who asks, and who watches ---- */
struct asker { const char *tag, *name; int made, job; long at; const char *call; long tid; pthread_cond_t wake; };
static struct asker g_test = { .tag = "gfxtest", .name = "xrr-gfxtest", .wake = PTHREAD_COND_INITIALIZER }, g_cover = { .tag = "gfxcover", .name = "xrr-gfxcover", .wake = PTHREAD_COND_INITIALIZER };
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;         /* jobs, numbers, words */
static struct rrp_chip_lib L;
static int g_dead, g_clean, g_stop, g_may, g_state[GX_PARTS], g_part = -1, g_quick = 1000, g_covers, g_covering;
static char g_why[72], g_what[48];
static int g_at, g_of, g_waits, g_held; static long g_ends;      /* g_ends: when it is likely to be over; g_held: ms that were left when it began to wait */
static struct gx_chip g_chip; static struct gx_songs g_songs;

static int g_spans;                              /* the sound's blocks are timed */
static void time_sound(int on) { if (__atomic_exchange_n(&g_spans, on, __ATOMIC_ACQ_REL) != on) xrr_span_use(on); }
static void lost(void) { for (;;) pause(); }     /* the answer came after all: too late, nobody trusts the chip any more */
static void ask(struct asker *a, const char *call) { if (GET(g_dead)) lost(); a->call = call; const long now = xrr_now_ms(); SET(a->at, now ? now : 1); }
static void told(struct asker *a) { SET(a->at, 0); if (GET(g_dead)) lost(); }
#define ASK(a, name, f) ({ ask(a, name); const int rc_ = (f); told(a); rc_; })
static void where_it_is(const struct asker *a)   /* what the system says of the lost thread */
{
    char p[64], t[256] = "", w[64] = ""; int fd; ssize_t n;
    snprintf(p, sizeof p, "/proc/self/task/%ld/stat", a->tid);
    if ((fd = open(p, O_RDONLY)) >= 0) { n = read(fd, t, sizeof t - 1); t[n > 0 ? n : 0] = 0; close(fd); }
    snprintf(p, sizeof p, "/proc/self/task/%ld/wchan", a->tid);
    if ((fd = open(p, O_RDONLY)) >= 0) { n = read(fd, w, sizeof w - 1); w[n > 0 ? n : 0] = 0; close(fd); }
    const char *s = strrchr(t, ')');
    xrr_log("GFXTEST_DEAD no answer for %d ms call=\"%s\" what=\"%s\" thread=%ld state=%c waits_in=\"%s\"", GC_SILENT_MS, a->call ? a->call : "?", g_what, a->tid, s && s[1] ? s[2] : '?', w);
}
int gc_dead(void) { return GET(g_dead); }
int gc_watch(long now)
{
    static struct asker *const A[] = { &g_test, &g_cover };
    for (int i = 0; i < 2 && !GET(g_dead); i++) {
        const long at = GET(A[i]->at);
        if (!at || now - at <= GC_SILENT_MS || GET(A[i]->at) != at) continue;
        SET(g_dead, 1); SET(g_stop, 1); SET(g_clean, 0); time_sound(0);        /* the thread cannot do it any more */
        where_it_is(A[i]);
        pthread_mutex_lock(&g_mx);
        if (g_part >= 0) g_state[g_part] = GX_DEAD;
        snprintf(g_why, sizeof g_why, "The graphics chip does not answer"); pthread_mutex_unlock(&g_mx);
    }
    return GET(g_dead);
}

/* ---- memory of the chip ---- */
struct pic { struct g2d_buf *b; uint16_t *px; int chip, bytes; };
static struct pic A, B, C;                       /* C: cached */
static int marks(const struct pic *p, int set)   /* set 0: are they still there? */
{
    uint32_t *front = (uint32_t *)(void *)((char *)p->px - PAD), *back = (uint32_t *)(void *)((char *)p->px + p->bytes); int ok = 1;
    for (int i = 0; i < PAD / 4; i++) if (set) front[i] = back[i] = MARK; else ok &= front[i] == MARK && back[i] == MARK;
    return ok;
}
static int get(struct asker *a, struct pic *p, int bytes, int cached)
{
    ask(a, "g2d_alloc"); p->b = L.alloc(bytes + 2 * PAD, cached); told(a);
    if (p->b && (!p->b->at || !p->b->chip || (p->b->chip & 63) || p->b->size < bytes + 2 * PAD)) { ASK(a, "g2d_free", L.free(p->b)); p->b = NULL; }
    if (!p->b) return -1;
    p->px = (uint16_t *)(void *)((char *)p->b->at + PAD); p->chip = p->b->chip + PAD; p->bytes = bytes;
    marks(p, 1);
    return 0;
}
static void give_back(struct asker *a, struct pic *p) { if (p->b) ASK(a, "g2d_free", L.free(p->b)); memset(p, 0, sizeof *p); }
static struct g2d_surface at(const struct pic *p, int format, int stride, int x, int y, int w, int h)
{
    return (struct g2d_surface){ .format = format, .planes = { p->chip }, .left = x, .top = y, .right = x + w, .bottom = y + h, .stride = stride, .width = stride, .height = GX_H };
}

/* ---- one step ---- */
static void *g_handle;
static struct gw_pic g_win;
static int copy(int x, int y, int w, int h, int sx, int sy) { struct g2d_surface f = at(&A, G2D_565, GX_W, sx, sy, w, h), t = at(&B, G2D_565, GX_W, x, y, w, h); return ASK(&g_test, "g2d_blit", L.blit(g_handle, &f, &t)); }
static int o_copy(void) { return copy(0, 0, GX_W, GX_H, 0, 0); }
static int o_larger(void) { struct g2d_surface f = at(&A, G2D_565, GX_W, 0, 0, GX_W / 2, GX_H / 2), t = at(&B, G2D_565, GX_W, 0, 0, GX_W, GX_H); return ASK(&g_test, "g2d_blit", L.blit(g_handle, &f, &t)); }
static int o_fill(void) { struct g2d_surface t = at(&B, G2D_565, GX_W, 0, 0, GX_W, GX_H); t.colour = (int32_t)0xff4a9ce7u; return ASK(&g_test, "g2d_clear", L.clear(g_handle, &t)); }
static int o_pieces(void) { int rc = 0; for (int i = 0; i < 100 && !rc; i++) rc = copy(i % 10 * 80 + 13, i / 10 * 48 + 7, 40, 20, i % 10 * 72, i / 10 * 40); return rc; }
static int o_windows(void) { int rc = 0; for (int i = 0; i < g_win.n && !rc; i++) { const struct gw_rect *r = &g_win.copy[i]; rc = copy(r->x, r->y, r->w, r->h, GX_W - r->x - r->w, GX_H - r->y - r->h); } return rc; }
static int finish(void) { return ASK(&g_test, "g2d_finish", L.finish(g_handle)); }
static int stopped(void) { return GET(g_stop) || GET(g_dead); }
static int wait_go(void)                         /* 0 = it may, 1 = it is over */
{
    while (!stopped() && !GET(g_may)) usleep(20000);
    return stopped();
}
static void keep(int k, const struct gx_step *s) { pthread_mutex_lock(&g_mx); g_chip.step[k] = *s; pthread_mutex_unlock(&g_mx); }
/* `once` orders, one wait, again and again. 0 = done, 1 = it has to be done again or is over, -1 = refused */
static int timed(struct gx_step *s, int once, int rounds, int (*order)(void))
{
    uint32_t sum = 0, own = 0, best = UINT32_MAX; int n = 0;
    for (int r = 0; r < rounds && (!r || sum < MOST_US); r++) {
        const uint32_t t = gfx_us(), o = gfx_own_us(); int rc = 0;
        for (int i = 0; i < once && !rc; i++) rc = order();
        if (finish() || rc) return -1;
        const uint32_t e = gfx_us() - t;
        sum += e; own += gfx_own_us() - o; n += once;
        if (e / (uint32_t)once < best) best = e / (uint32_t)once;
        if (stopped() || !GET(g_may)) return 1;
    }
    s->n = n; s->chip_us = (int)(sum / (uint32_t)n); s->chip_best_us = (int)best; s->chip_own_us = (int)(own / (uint32_t)n);
    s->free_pc = sum ? 100 - (int)((uint64_t)(own < sum ? own : sum) * 100 / sum) : 0;
    return 0;
}
static int alone(uint16_t *to, const uint16_t *from, int k)      /* the processor makes the same picture, in ordinary memory: us */
{
    const uint32_t t = gfx_us(); int n = 0;
    for (; n < 5 || (n < 20 && gfx_us() - t < 100000); n++) switch (k) {
        case GX_LARGER: gd_larger(to, from, GX_W / 2, GX_H / 2); break;
        case GX_FILL: { uint32_t *o = (uint32_t *)(void *)to; for (int i = 0; i < GX_DOTS / 2; i++) o[i] = 0x4cfc4cfcu; __asm__ volatile("" : : "r"(o) : "memory"); break; }
        case GX_PIECES: for (int i = 0; i < 100; i++) for (int y = 0; y < 20; y++) memcpy(to + (i / 10 * 48 + 7 + y) * GX_W + i % 10 * 80 + 13, from + (i / 10 * 40 + y) * GX_W + i % 10 * 72, 80); break;
        case GX_WINDOWS: for (int i = 0; i < g_win.n; i++) { const struct gw_rect *r = &g_win.copy[i]; for (int y = 0; y < r->h; y++) memcpy(to + (r->y + y) * GX_W + r->x, from + (GX_H - r->y - r->h + y) * GX_W + GX_W - r->x - r->w, (size_t)r->w * 2); } break;
        default: memcpy(to, from, PIC); __asm__ volatile("" : : "r"(to) : "memory");
        }
    return (int)((gfx_us() - t) / (uint32_t)n);
}
static int one_colour(const uint16_t *px) { for (int i = 1; i < GX_DOTS; i++) if (px[i] != px[0]) return 0; return 1; }
static uint16_t *g_from, *g_want, *g_got;        /* ordinary memory */
static int measured(int k, int once, int rounds, int (*order)(void))        /* 0 = it is measured (good or not), 1 = over */
{
    struct gx_step s;
    do {
        if (wait_go()) return 1;
        memset(&s, 0, sizeof s);
        if (k == GX_LARGER) { gd_flat(g_want, GX_W / 2, GX_W / 2, GX_H / 2, 40, 7); for (int y = 0; y < GX_H / 2; y++) memcpy(A.px + y * GX_W, g_want + y * GX_W / 2, GX_W); memcpy(g_from, g_want, PIC / 4); }
        else { gd_dots(g_from, GX_DOTS, 1000u + (uint32_t)k); memcpy(A.px, g_from, PIC); }
        memset(B.px, 0x5a, PIC); memset(g_want, 0x5a, PIC); __sync_synchronize();
        const int rc = timed(&s, once, rounds, order);
        if (stopped()) return 1;
        if (rc > 0) continue;                    /* a deck was started: this one again */
        s.is = rc ? 3 : 1;
        break;
    } while (1);
    s.cpu_us = alone(g_want, g_from, k);
    __sync_synchronize(); memcpy(g_got, B.px, PIC);
    if (k == GX_FILL) { const int a = gd_differ(g_got[0], 0x4cfc), b = gd_differ(g_got[0], 0xe4e9); s.differ = !one_colour(g_got) ? 31 : a < b ? a : b; }        /* 4a 9c e7, whichever end is red */
    else s.differ = k == GX_LARGER ? gd_compare(g_want, GX_W, g_got, GX_W, GX_W, GX_H, 80, 12) : gd_compare(g_want, GX_W, g_got, GX_W, GX_W, GX_H, 0, 0);
    if (s.is == 1 && s.differ > (k == GX_LARGER || k == GX_FILL ? 1 : 0)) s.is = 2;
    if (!marks(&A, 0) || !marks(&B, 0) || (C.b && !marks(&C, 0))) { s.is = 2; snprintf(g_why, sizeof g_why, "The graphics chip wrote outside its picture"); xrr_log("GFXTEST_MARKS the memory beside our pictures was written to"); SET(g_stop, 1); }
    xrr_log("GFXTEST_STEP nr=%d name=\"%s\" is=\"%s\" pictures=%d chip_us=%d best_us=%d own_us=%d free=%d processor_us=%d differ=%d", k + 1, xrr_gx_step_name[k], s.is == 1 ? "good" : s.is == 2 ? "other dots" : "refused",
            (int)s.n, (int)s.chip_us, (int)s.chip_best_us, (int)s.chip_own_us, (int)s.free_pc, (int)s.cpu_us, (int)s.differ);
    keep(k, &s);
    return stopped();
}
/* The processor writes a picture for the chip, the chip copies it, the processor reads it. Once in the memory the player uses for this (not
 * cached), once the first and the last with a cache, which has to be written out and forgotten. The step says the better of the two */
static int there_and_back(void)
{
    struct gx_step s; uint32_t w[2] = { 0, 0 }, c[2] = { 0, 0 }, r[2] = { 0, 0 }; enum { N = 8 };
    memset(&s, 0, sizeof s);
    for (int way = 0; way < (C.b ? 2 : 1) && !s.is; way++) for (int i = 0; i < N; i++) {
        if (wait_go()) return 1;
        gd_dots(g_from, GX_DOTS, 77u + (uint32_t)i);
        struct pic *in = way ? &C : &A; struct g2d_surface f = at(in, G2D_565, GX_W, 0, 0, GX_W, GX_H), t = at(&B, G2D_565, GX_W, 0, 0, GX_W, GX_H);
        uint32_t t0 = gfx_us(); int rc = 0;
        memcpy(in->px, g_from, PIC); __sync_synchronize();
        if (way) rc = ASK(&g_test, "g2d_cache_op", L.cache_op(C.b, 1));
        w[way] += gfx_us() - t0; t0 = gfx_us();
        if (!rc) rc = ASK(&g_test, "g2d_blit", L.blit(g_handle, &f, &t));
        if (finish() || rc) { s.is = 3; break; }
        c[way] += gfx_us() - t0;
        if (way) {                               /* and back into the cached one, over what was in it */
            struct g2d_surface b = at(&B, G2D_565, GX_W, 0, 0, GX_W, GX_H), o = at(&C, G2D_565, GX_W, 0, 0, GX_W, GX_H);
            memset(C.px, 0, PIC); rc = ASK(&g_test, "g2d_cache_op", L.cache_op(C.b, 1));
            if (!rc) rc = ASK(&g_test, "g2d_blit", L.blit(g_handle, &b, &o));
            if (finish() || rc) { s.is = 3; break; }
        }
        t0 = gfx_us();
        if (way) rc = ASK(&g_test, "g2d_cache_op", L.cache_op(C.b, 1));
        memcpy(g_got, way ? C.px : B.px, PIC);
        r[way] += gfx_us() - t0;
        if (rc) { s.is = 3; break; }
        const int d = gd_compare(g_from, GX_W, g_got, GX_W, GX_W, GX_H, 0, 0); if (d > s.differ) s.differ = d;
        s.n++;
    }
    const uint32_t a = (w[0] + c[0] + r[0]) / N, b = C.b ? (w[1] + c[1] + r[1]) / N : UINT32_MAX; const int way = b < a;
    if (!s.is) s.is = s.differ ? 2 : 1;
    s.chip_us = s.chip_best_us = (int)(way ? b : a); s.chip_own_us = (int)((w[way] + r[way]) / N); s.free_pc = s.chip_us ? (int)(c[way] / N * 100 / (uint32_t)s.chip_us) : 0;
    s.cpu_us = alone(g_want, g_from, GX_THERE_BACK);
    xrr_log("GFXTEST_BACK is=\"%s\" write_us=%u copy_us=%u read_us=%u cached_write_us=%u cached_copy_us=%u cached_read_us=%u processor_us=%d differ=%d", s.is == 1 ? "good" : s.is == 2 ? "other dots" : "refused",
            (unsigned)(w[0] / N), (unsigned)(c[0] / N), (unsigned)(r[0] / N), (unsigned)(w[1] / N), (unsigned)(c[1] / N), (unsigned)(r[1] / N), (int)s.cpu_us, (int)s.differ);
    pthread_mutex_lock(&g_mx); g_chip.write_us = (int)(w[way] / N); g_chip.read_us = (int)(r[way] / N); pthread_mutex_unlock(&g_mx);
    keep(GX_THERE_BACK, &s);
    return stopped();
}

/* ---- the parts ---- */
static void now_at(int at_, int of, const char *what, int left_ms)
{
    pthread_mutex_lock(&g_mx); g_at = at_; g_of = of; snprintf(g_what, sizeof g_what, "%s", what); g_ends = xrr_now_ms() + left_ms; g_held = 0; pthread_mutex_unlock(&g_mx);
}
static void why(const char *t) { pthread_mutex_lock(&g_mx); if (!g_why[0]) snprintf(g_why, sizeof g_why, "%s", t); pthread_mutex_unlock(&g_mx); xrr_log("GFXTEST_WHY %s", t); }
static int begin(int cached)                     /* 0 = handle and memory are there */
{
    char t[72];
    if (rrp_chip_lib(&L, t, sizeof t)) { why(t); return GX_CANNOT; }
    const uint32_t from = gfx_us();
    g_handle = NULL;
    if (ASK(&g_test, "g2d_open", L.open(&g_handle)) || !g_handle) { g_handle = NULL; why("The graphics chip cannot be opened"); return GX_NOT_CLEAN; }
    pthread_mutex_lock(&g_mx); g_chip.open_us = (int)(gfx_us() - from); pthread_mutex_unlock(&g_mx);
    if (ASK(&g_test, "g2d_make_current", L.make_current(g_handle, 0))) { why("The graphics chip cannot be opened"); return GX_NOT_CLEAN; }
    if (get(&g_test, &A, PIC, 0) || get(&g_test, &B, PIC, 0)) { why("The graphics chip has no memory left"); return GX_NOT_CLEAN; }
    if (cached && get(&g_test, &C, PIC, 1)) xrr_log("GFXTEST_MEMORY none with a cache: that half of \"%s\" is left out", xrr_gx_step_name[GX_THERE_BACK]);
    g_from = malloc(PIC); g_want = malloc(PIC); g_got = malloc(PIC);
    if (!g_from || !g_want || !g_got) { why("Not enough memory"); return GX_CANNOT; }
    return 0;
}
static void done(void)
{
    free(g_from); free(g_want); free(g_got); g_from = g_want = g_got = NULL;
    give_back(&g_test, &C); give_back(&g_test, &B); give_back(&g_test, &A);
    if (g_handle) ASK(&g_test, "g2d_close", L.close(g_handle));
    g_handle = NULL;
}
#define STEP_S 2
static int chip_part(void)
{
    static const struct { int k, once, rounds; int (*order)(void); } S[] = { { GX_COPY1, 1, 20, o_copy }, { GX_COPY10, 10, 5, o_copy }, { GX_COPY100, 100, 1, o_copy }, { GX_LARGER, 1, 30, o_larger },
                                                                             { GX_FILL, 1, 30, o_fill }, { GX_PIECES, 1, 20, o_pieces }, { GX_THERE_BACK, 1, 1, NULL }, { GX_WINDOWS, 1, 20, o_windows } };
    enum { N = sizeof S / sizeof *S };
    now_at(1, N + 1, "What the player says", (N * STEP_S + 1) * 1000);
    gfx_read();
    int rc = wait_go() ? GX_STOPPED : begin(1);
    for (int i = 0; i < N && !rc; i++) {
        int once = S[i].once;
        now_at(i + 2, N + 1, xrr_gx_step_name[S[i].k], (N - i) * STEP_S * 1000);
        if (S[i].k == GX_THERE_BACK) { if (there_and_back()) rc = GX_STOPPED; continue; }
        if (S[i].k == GX_WINDOWS) {
            if (!gs_windows(&g_win, 0)) { if (!gs_windows(&g_win, 1)) { xrr_log("GFXTEST_WINDOWS none are known"); continue; } memcpy(g_win.copy, g_win.win, sizeof g_win.copy); g_win.n = g_win.all; g_win.dots = 0; }
            int keyed = 0, dots = 0;
            for (int w = 0; w < g_win.n; w++) { keyed += g_win.copy[w].keyed; dots += g_win.copy[w].w * g_win.copy[w].h; }
            pthread_mutex_lock(&g_mx); g_chip.windows = g_win.n; g_chip.windows_keyed = keyed; pthread_mutex_unlock(&g_mx);
            xrr_log("GFXTEST_WINDOWS windows=%d see_through=%d dots=%d from=\"%s\"", (int)g_win.n, keyed, dots, g_win.dots ? "a picture while playing" : "all windows whole");
            if ((uint64_t)dots * (uint32_t)g_chip.step[GX_COPY1].chip_us / GX_DOTS > ONCE_US) { xrr_log("GFXTEST_WINDOWS left out: this chip is too slow for all of them at once"); continue; }
        }
        while (once > 1 && (uint32_t)once * (uint32_t)g_chip.step[GX_COPY1].chip_us > ONCE_US) once /= 2;      /* a slow one gets fewer at a time */
        if (measured(S[i].k, once, S[i].rounds, S[i].order)) rc = GX_STOPPED;
    }
    done();
    gfx_interrupts("after");
    int good = 0, bad = 0, first = -1;
    pthread_mutex_lock(&g_mx);
    for (int i = 0; i < GX_STEPS; i++) { good += g_chip.step[i].is == 1; if (g_chip.step[i].is > 1) { bad++; if (first < 0) first = i; } }
    const struct gx_step *c = &g_chip.step[GX_COPY10];
    g_chip.sleeps = c->is ? c->free_pc >= 50 : -1;
    pthread_mutex_unlock(&g_mx);
    if (rc != GX_CANNOT && bad) { char t[72]; snprintf(t, sizeof t, "%s: %s", xrr_gx_step_name[first], g_chip.step[first].is == 2 ? "the picture was wrong" : "the chip refused it"); why(t); rc = GX_NOT_CLEAN; }
    if (!rc) rc = GX_DONE;
    pthread_mutex_lock(&g_mx); g_chip.clean = rc == GX_DONE; pthread_mutex_unlock(&g_mx);
    SET(g_clean, rc == GX_DONE);
    xrr_log("GFXTEST_END part=chip how=%d good=%d of=%d wait=\"%s\" open_us=%d", rc, good, GX_STEPS, g_chip.sleeps == 1 ? "sleeps" : g_chip.sleeps ? "not known" : "keeps the core busy", (int)g_chip.open_us);
    return rc;
}

/* A second thread with a handle of its own makes covers small, as the player does when a song loads: 512 x 512 in 32 bit, four times a second */
static void covers(void)
{
    struct pic big = { 0 }, small = { 0 }; void *h = NULL; int rc, n = 0;
    rc = ASK(&g_cover, "g2d_open", L.open(&h)) || !h;
    if (!rc) rc = ASK(&g_cover, "g2d_make_current", L.make_current(h, 0)) || get(&g_cover, &big, 512 * 512 * 4, 0) || get(&g_cover, &small, 240 * 240 * 2, 0);
    if (!rc) memset(big.px, 0x77, 512 * 512 * 4);
    while (!rc && GET(g_covers) && !stopped()) {
        struct g2d_surface f = at(&big, G2D_RGBA, 512, 0, 0, 512, 512), t = at(&small, G2D_565, 240, 0, 0, 240, 240);
        f.height = 512; t.height = 240;
        rc = ASK(&g_cover, "g2d_blit", L.blit(h, &f, &t)); if (ASK(&g_cover, "g2d_finish", L.finish(h))) rc = -1;
        n += !rc;
        for (int i = 0; i < 10 && GET(g_covers); i++) usleep(25000);
    }
    if (big.b && small.b && (!marks(&big, 0) || !marks(&small, 0))) rc = -1;
    give_back(&g_cover, &small); give_back(&g_cover, &big);
    if (h) ASK(&g_cover, "g2d_close", L.close(h));
    xrr_log("GFXTEST_COVERS made=%d is=\"%s\"", n, rc ? "refused" : "good");
    SET(g_covering, rc ? -1 : 0);
}
static int hand(struct asker *a, void *(*thread)(void *));
static void *cover_thread(void *arg);
static int late(void)
{
    const uint32_t gap = xrr_prof_gap();
    if (gap <= (uint32_t)(g_quick < 1000 ? BENCH_LATE_US : LATE_US)) return 0;
    xrr_log("GFXTEST_LATE %u us between two blocks of the sound", (unsigned)gap);
    return 1;
}
static int phase(int k)                          /* 0 = done, else GX_ */
{
    static const int RATE[GX_LOADS] = { 0, 20, 30, 30 };
    const int ms = PHASE_MS * g_quick / 1000;
    for (;;) {
        struct xrr_prof_fine f; struct gx_load l; uint32_t gap = 0, wall = 0; int again = 0;
        if (wait_go()) return GX_STOPPED;
        memset(&l, 0, sizeof l);
        if (k == GX_COVERS) { SET(g_covers, 1); SET(g_covering, 1); if (hand(&g_cover, cover_thread)) { SET(g_covers, 0); SET(g_covering, 0); return GX_CANNOT; } }
        for (int i = 0; i < 50 && !stopped(); i++) usleep(20 * (useconds_t)g_quick);       /* a second to settle */
        xrr_prof_fine(&f); (void)xrr_prof_gap();
        const uint32_t drops = xrr_prof_drops(); const long from = xrr_now_ms(); uint32_t next = gfx_us();
        while (!again && xrr_now_ms() - from < ms) {
            if (stopped()) break;
            again = !GET(g_may);
            const uint32_t g = xrr_prof_gap(); if (g > gap) gap = g;
            if (g > (uint32_t)(g_quick < 1000 ? BENCH_LATE_US : LATE_US)) { xrr_log("GFXTEST_LATE %u us between two blocks of the sound", (unsigned)g); SET(g_covers, 0); return GX_LATE; }
            if (!RATE[k]) { usleep(20000); continue; }
            const uint32_t t = gfx_us();
            if (o_larger() || finish() || o_copy() || finish()) { SET(g_covers, 0); return GX_NOT_CLEAN; }
            wall += gfx_us() - t; l.pictures++;
            next += 1000000u / (uint32_t)RATE[k];
            const int32_t to = (int32_t)(next - gfx_us());
            if (to > 0) usleep((useconds_t)to); else { l.late_pictures++; next = gfx_us(); }
        }
        if (k == GX_COVERS) { SET(g_covers, 0); for (int i = 0; i < 300 && GET(g_covering) > 0 && !stopped(); i++) usleep(10000); if (GET(g_covering) < 0) return GX_NOT_CLEAN; }
        if (stopped()) return GX_STOPPED;
        if (again) continue;
        xrr_prof_fine(&f);
        l.is = 1; l.longest_us = (int)f.longest_us; l.late_blocks = (int)f.step[XRR_PROF_STEPS - 1]; l.gap_us = (int)(f.gap_us > gap ? f.gap_us : gap); l.drops = (int)(xrr_prof_drops() - drops); l.chip_us = l.pictures ? (int)(wall / (uint32_t)l.pictures) : 0;
        xrr_log("GFXTEST_LOAD nr=%d pictures_a_second=%d covers=%s pictures=%d late_pictures=%d chip_us=%d longest_block_us=%d late_blocks=%d gap_us=%d drops=%d blocks=%u block_us=%u", k, RATE[k], k == GX_COVERS ? "yes" : "no", (int)l.pictures,
                (int)l.late_pictures, (int)l.chip_us, (int)l.longest_us, (int)l.late_blocks, (int)l.gap_us, (int)l.drops, (unsigned)f.blocks, f.blocks ? (unsigned)(f.us / f.blocks) : 0);
        pthread_mutex_lock(&g_mx); g_songs.load[k] = l; pthread_mutex_unlock(&g_mx);
        return 0;
    }
}
static int songs_part(void)
{
    static const char *const WHAT[GX_LOADS] = { "Without the chip", "20 frames per second", "30 frames per second", "30, and covers beside them" };
    now_at(1, GX_LOADS, WHAT[0], gc_takes(GX_SONGS) * g_quick);
    int rc = wait_go() ? GX_STOPPED : begin(0);
    time_sound(1); (void)late();
    for (int i = 0; i < GX_LOADS && !rc; i++) {
        now_at(i + 1, GX_LOADS, WHAT[i], (GX_LOADS - i) * (PHASE_MS + 1000) * g_quick / 1000);
        rc = phase(i);
    }
    time_sound(0);
    if (!rc && (!marks(&A, 0) || !marks(&B, 0))) { why("The graphics chip wrote outside its picture"); rc = GX_NOT_CLEAN; }
    done();
    if (rc == GX_LATE) why("The sound came close to a gap"); else if (rc == GX_NOT_CLEAN) why("The chip refused a picture");
    if (rc == GX_NOT_CLEAN) SET(g_clean, 0);
    if (!rc) rc = GX_DONE;
    xrr_log("GFXTEST_END part=songs how=%d", rc);
    return rc;
}

/* ---- the threads ---- */
static void low(struct asker *a)
{
    a->tid = syscall(SYS_gettid);
    xrr_thread_tag(a->tag, a->name);
#ifdef __linux__
    setpriority(PRIO_PROCESS, (id_t)a->tid, 10); /* below all of the player's. Not "idle time only": while it holds the library's lock a cover waits for it */
#endif
    if (xrr_thread_set_affinity(2)) xrr_log("GFXTEST the thread stays on both cores");
}
static void next_job(struct asker *a) { pthread_mutex_lock(&g_mx); while (!a->job) pthread_cond_wait(&a->wake, &g_mx); a->job = 0; pthread_mutex_unlock(&g_mx); }
static void *test_thread(void *arg)
{
    (void)arg; low(&g_test);
    for (;;) {
        next_job(&g_test);
        const int part = GET(g_part), rc = part == GX_CHIP ? chip_part() : songs_part();
        if (GET(g_dead)) lost();
        pthread_mutex_lock(&g_mx); SET(g_state[part], rc); pthread_mutex_unlock(&g_mx);
    }
    return NULL;
}
static void *cover_thread(void *arg) { (void)arg; low(&g_cover); for (;;) { next_job(&g_cover); covers(); } return NULL; }
static int hand(struct asker *a, void *(*thread)(void *))        /* one more job for this thread, which is made once */
{
    pthread_t th; pthread_attr_t at_; int rc = 0;
    if (!a->made) {
        pthread_attr_init(&at_); pthread_attr_setdetachstate(&at_, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at_, 256 * 1024);
        rc = pthread_create(&th, &at_, thread, NULL); pthread_attr_destroy(&at_);
        a->made = !rc;
    }
    if (rc) return -1;
    pthread_mutex_lock(&g_mx); a->job = 1; pthread_cond_signal(&a->wake); pthread_mutex_unlock(&g_mx);
    return 0;
}

/* ---- for the others, poll thread ---- */
int gc_takes(int part) { return part == GX_CHIP ? 8 * STEP_S + 1 : GX_LOADS * (PHASE_MS + 1000) / 1000; }
int gc_clean(void) { return GET(g_clean); }
void gc_stop(void) { SET(g_stop, 1); }
void gc_go(int may) { SET(g_may, may); SET(g_waits, may ? 0 : 1); }
const char *gc_why(void) { return g_why; }
int gc_start(int part, int quick)
{
    if (GET(g_dead) || (part == GX_SONGS && (!GET(g_clean) || xrr_prof_start()))) return -2;
    if ((g_part >= 0 && GET(g_state[g_part]) == GX_RUNS) || GET(g_covering) > 0) return -1;
    pthread_mutex_lock(&g_mx);
    g_why[0] = 0;
    memset(&g_songs, 0, sizeof g_songs);         /* those of an older run say nothing about this one */
    if (part == GX_CHIP) { memset(&g_chip, 0, sizeof g_chip); g_chip.sleeps = -1; SET(g_clean, 0); }
    pthread_mutex_unlock(&g_mx);
    g_quick = quick; SET(g_stop, 0); SET(g_may, 0); SET(g_part, part); SET(g_state[part], GX_RUNS);
    now_at(1, part == GX_CHIP ? 9 : GX_LOADS, "Starting", gc_takes(part) * 1000);
    if (!hand(&g_test, test_thread)) return 0;
    SET(g_state[part], GX_CANNOT);
    return -2;
}
int gc_state(int part, struct gx_show *o)
{
    const int st = GET(g_state[part]);
    if (o) {
        const long now = xrr_now_ms();
        memset(o, 0, sizeof *o); o->part = part;
        pthread_mutex_lock(&g_mx);
        if (GET(g_waits)) { if (!g_held) g_held = g_ends > now ? (int)(g_ends - now) : 1; g_ends = now + g_held; } else g_held = 0;        /* the clock stands */
        o->at = g_at; o->of = g_of; o->left_s = g_ends > now ? (int)((g_ends - now + 999) / 1000) : 1; o->waits = GET(g_waits) ? part == GX_CHIP ? 1 : 2 : 0; snprintf(o->what, sizeof o->what, "%s", g_what);
        pthread_mutex_unlock(&g_mx);
    }
    return st;
}
void gc_chip(struct gx_chip *o) { pthread_mutex_lock(&g_mx); *o = g_chip; pthread_mutex_unlock(&g_mx); }
void gc_songs(struct gx_songs *o) { pthread_mutex_lock(&g_mx); *o = g_songs; pthread_mutex_unlock(&g_mx); }
