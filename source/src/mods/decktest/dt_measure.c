/* dt_measure.c -- ExtendRR, deck test: the numbers of a part. See dt_measure.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The two kinds of waiting are kept apart. The stick: how long an extra deck left it to decks 1 and 2 (the engine counts that),
 * and for the player's own readers the time a read took (/proc/self/task/N/stat, field 42). The processor: how long a thread was
 * ready to run and was not let (/proc/self/task/N/schedstat, second number). The player's kernel has no such file: there the first comes from
 * .../stat, in hundredths of a second, and nobody says the second (-1).
 */
#include "../../core/xrr.h"
#include "../decks/xd_look.h"
#include "../../platform/decks.h"
#include "dt_measure.h"
#include <dirent.h>

#define LOOK_MS 10
#define SLOW_MS 250                              /* the decks and the memory, not every time */
#define TIGHT   50                               /* thousandths: under 5 % free is "nearly full" ... */
#define FULL    10                               /* ... and under 1 % for ten seconds in a row is a NO whatever the rest says */
#define FULL_S  10

static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_run; static int g_there;       /* under g_m */
static int g_scale = 1000, g_div = 1; static char g_stat[64] = "/proc/stat";
static struct dt_deck g_deck[2], g_xdeck[2];     /* they live through all parts */
struct ticks { uint64_t tot[2], idle[2]; uint32_t back; int ok; };
static struct {
    struct dt_measured r; struct dt_live live;
    int extras, plays, sent; uint32_t trip, waited[2]; long begun, played, slow_at, sec_at; 
    struct ticks from, sec; int32_t row[2];
    struct { int tid; char name[16]; uint64_t ran, queued; uint32_t stick; int core, have; } w[DT_WORKERS]; int nw;
} M;

void dt_measure_bench(int scale, int div, const char *stat)
{
    pthread_mutex_lock(&g_m);
    g_scale = scale > 0 ? scale : 1000; g_div = div > 0 ? div : 1; if (stat && stat[0]) snprintf(g_stat, sizeof g_stat, "%s", stat);
    pthread_mutex_unlock(&g_m);
}
static void worse(int r, int32_t v) { int32_t m[DT_RULES]; dt_none(m); m[r] = v; dt_worse(M.r.v, m); }

/* ------------------------------- /proc ------------------------------- */
static int slurp(const char *path, char *b, int cap)
{
    int fd = open(path, O_RDONLY), n = fd >= 0 ? (int)read(fd, b, (size_t)cap - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    return n > 0;
}
static uint64_t number(const char **p) { uint64_t v = 0; while (**p == ' ') ++*p; while (**p >= '0' && **p <= '9') v = v * 10 + (unsigned)(*(*p)++ - '0'); return v; }
static const char *field(const char *b, int f)   /* /proc/self/task/N/stat: the name in brackets may have spaces */
{
    const char *p = strrchr(b, ')');
    for (int i = 2; p && *p && i < f; p++) if (*p == ' ') i++;
    return p && *p ? p : NULL;
}
static void look_cores(struct ticks *o)
{
    char b[1024], path[64]; long tid; const char *p;
    memset(o, 0, sizeof *o);
    if (!slurp(g_stat, b, sizeof b)) return;
    for (int c = 0; c < 2; c++) {
        if (!(p = strstr(b, c ? "\ncpu1 " : "\ncpu0 "))) return;
        p += 6;
        for (int i = 0; i < 8; i++) { uint64_t v = number(&p); o->tot[c] += v; if (i == 3 || i == 4) o->idle[c] += v; }          /* idle, iowait */
    }
    o->ok = 1;
    for (int i = 0; (tid = xrr_thread_background_nth(i)); i++) {
        snprintf(path, sizeof path, "/proc/self/task/%ld/stat", tid);
        if (slurp(path, b, sizeof b) && (p = field(b, 14))) { uint32_t u = (uint32_t)number(&p); o->back += u + (uint32_t)number(&p); }
    }
}
/* thousandths free between two looks, -1 = cannot tell. back: the threads that only take idle time (all on XD_CORE) count as free */
static int free_part(const struct ticks *a, const struct ticks *b, int c, int back)
{
    if (!a->ok || !b->ok || b->tot[c] <= a->tot[c]) return -1;
    uint64_t n = b->tot[c] - a->tot[c], i = b->idle[c] >= a->idle[c] ? b->idle[c] - a->idle[c] : 0;
    if (back && c == XD_CORE && b->back > a->back) i += b->back - a->back;
    return i >= n ? 1000 : (int)(i * 1000 / n);
}
static int ours(const char *n) { return !strncmp(n, "xrr_xd", 6); }
/* begin 1: who is there and what they have used so far; 0: what they used since, in thousandths of ms */
static void threads(int begin, uint32_t ms)
{
    DIR *dir = begin ? opendir("/proc/self/task") : NULL; struct dirent *e;
    char b[512], path[64];
    if (begin) M.nw = 0;
    while (dir && M.nw < DT_WORKERS && (e = readdir(dir))) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "/proc/self/task/%.12s/comm", e->d_name);
        if (!slurp(path, b, sizeof b)) continue;
        b[strcspn(b, "\n")] = 0;
        if (!ours(b) && strncmp(b, "PcmReader", 9) && strcmp(b, "gui_task")) continue;
        M.w[M.nw].tid = 0; for (const char *c = e->d_name; *c >= '0' && *c <= '9'; c++) M.w[M.nw].tid = M.w[M.nw].tid * 10 + (*c - '0');
        snprintf(M.w[M.nw].name, sizeof M.w[M.nw].name, "%.15s", b);
        M.nw++;
    }
    if (dir) closedir(dir);
    if (!begin) M.r.workers = M.nw;
    int32_t longest = -1;
    for (int i = 0; i < M.nw; i++) {
        const char *p; uint64_t ran = 0, queued = 0; uint32_t stick = 0; int core = -1, have = 0;
        snprintf(path, sizeof path, "/proc/self/task/%d/schedstat", M.w[i].tid);
        if (slurp(path, b, sizeof b)) { p = b; ran = number(&p); queued = number(&p); have |= 1; }
        snprintf(path, sizeof path, "/proc/self/task/%d/stat", M.w[i].tid);
        if (slurp(path, b, sizeof b)) { if ((p = field(b, 39))) core = (int)number(&p); if ((p = field(b, 42))) { stick = (uint32_t)number(&p); have |= 2; }
                                        if (!(have & 1) && (p = field(b, 14))) { ran = number(&p); ran = (ran + number(&p)) * 10000000; have |= 4; } }
        if (begin) { M.w[i].ran = ran; M.w[i].queued = queued; M.w[i].stick = stick; M.w[i].have = have; continue; }
        struct dt_worker *w = &M.r.w[i];
        have &= M.w[i].have;
        *w = (struct dt_worker){ .tid = M.w[i].tid, .core = core, .ran = -1, .queued = -1, .stick = -1 };
        memcpy(w->name, M.w[i].name, sizeof w->name);
        if (have & 1 && ran >= M.w[i].ran && queued >= M.w[i].queued) { w->ran = (int32_t)((ran - M.w[i].ran) / 1000 / ms); w->queued = (int32_t)((queued - M.w[i].queued) / 1000 / ms); }
        if (have & 4 && ran >= M.w[i].ran) w->ran = (int32_t)((ran - M.w[i].ran) / 1000 / ms);
        if (have & 2) w->stick = (int32_t)((uint64_t)(stick - M.w[i].stick) * 10000 / ms);          /* hundredths of a second */
        if (ours(w->name) && w->queued > longest) longest = w->queued;
    }
    if (!begin && longest >= 0 && M.extras) worse(DT_R_QUEUE, longest > 1000 ? 1000 : longest);
}

/* ------------------------------- looking ------------------------------ */
static void decks(long now)
{
    struct xd_info i; struct dt_song s; struct xd_real r;
    for (int d = 0; d < 2; d++) {
        struct rrp_transport t; uint32_t seen, state = 0, id = 0; int kind = 0;
        xd_real_deck(d, &r);
        rrp_deck_rec(d, &state, &kind, &id);
        s = (struct dt_song){ (uint8_t)r.loaded, (uint8_t)r.playing, (uint8_t)r.at_end, r.ahead < 0 ? -1 : (int32_t)((int64_t)r.ahead * 10 / (XD_RATE / 100)),
            !rrp_deck_transport(d, &t, &seen) && t.total_ms > 0 ? t.total_ms - t.elapsed_ms : -1, id * 4 + (uint32_t)(kind & 3) };
        int c = dt_counts(&g_deck[d], &s, DT_FULL_MS, now);
        if (c & DT_C_AHEAD) { worse(DT_R_REAL1 + d, s.ahead_ms); M.live.v[DT_R_REAL1 + d] = s.ahead_ms; }
        if (!(c & DT_C_TEMPO) || r.tempo < 0) M.live.v[DT_R_TEMPO1 + d] = DT_NA;
        else { worse(DT_R_TEMPO1 + d, r.tempo); M.live.v[DT_R_TEMPO1 + d] = r.tempo; }
    }
    for (int x = 0; x < M.extras; x++) {
        if (xd_get(x, &i)) continue;
        s = (struct dt_song){ i.state == XD_PLAYING || i.state == XD_READY || i.state == XD_ENDED, i.state == XD_PLAYING, i.state == XD_ENDED, (int32_t)((uint64_t)i.ahead * 10 / (XD_RATE / 100)),
            i.len ? (int32_t)(((int64_t)i.len - i.pos) * 10 / (XD_RATE / 100)) : -1, i.gen };
        if (dt_counts(&g_xdeck[x], &s, DT_FULL_X, now) & DT_C_AHEAD && !M.sent) { worse(DT_R_EXTRA3 + x, s.ahead_ms); M.live.v[DT_R_EXTRA3 + x] = s.ahead_ms; }
    }
    int mb = xd_mem_left_mb();
    if (mb >= 0) { worse(DT_R_MEMORY, mb); M.live.v[DT_R_MEMORY] = mb; }
}
static void a_second(long now)
{
    struct ticks t; struct xd_power p; int f[2];
    look_cores(&t);
    for (int c = 0; c < 2; c++) {
        f[c] = free_part(&M.sec, &t, c, 1);
        M.live.idle[c] = f[c] < 0 ? -1 : f[c] / 10;
        if (f[c] < 0) continue;
        if (!M.plays) { if (M.r.loading[c] < 0 || f[c] / 10 < M.r.loading[c]) M.r.loading[c] = f[c] / 10; continue; }
        if (M.r.least[c] < 0 || f[c] / 10 < M.r.least[c]) M.r.least[c] = f[c] / 10;
        M.r.full[c] += f[c] < TIGHT;
        M.row[c] = f[c] < FULL ? M.row[c] + 1 : 0;
        if (M.row[c] > M.r.row[c]) M.r.row[c] = M.row[c];
    }
    if (M.plays) M.r.seconds++;
    M.sec = t; M.sec_at = now;
    xd_power_tick(now); xd_power(&p);
    if (M.plays && p.costs > M.r.costs) { M.r.costs = p.costs; for (int i = 0; i < 5; i++) M.r.cost[i] = p.cost[i]; }
}
void dt_measure_look(long now)
{
    struct xd_diag d; int send = 0;
    pthread_mutex_lock(&g_m);
    xd_look(&d);
    struct dt_measured *r = &M.r;
    uint32_t gap = d.gap_us / (uint32_t)g_div, close = g_div > 1 ? gap > 2400 : d.gaps[1] + d.gaps[2] + d.gaps[3];
    r->calls += d.calls; r->work_us += d.work_us; r->mine_us += d.cost_us; r->made += d.blocks; r->sum = d.sum;
    for (int i = 0; i < 4; i++) r->gaps[i] += d.gaps[i];
    if (d.work_most_us > r->work_most) r->work_most = d.work_most_us;
    if (d.most_us > r->mine_most) r->mine_most = d.most_us;
    if (d.calls) {
        worse(DT_R_GAP, (int32_t)gap); M.live.v[DT_R_GAP] = r->v[DT_R_GAP];
        r->v[DT_R_CLOSE] = (r->v[DT_R_CLOSE] == DT_NA ? 0 : r->v[DT_R_CLOSE]) + (int32_t)close;
    }
    if (M.extras && M.plays) {
        if (d.late) { uint32_t at = (uint32_t)(now - M.played) + 1; if (!r->late_at[0]) r->late_at[0] = at; r->late_at[1] = at; }
        for (int x = 0; x < 2; x++) { r->late_of[x] += d.late_of[x]; r->anew[x] += d.anew[x]; }
        if (d.stood.us > r->stood) { r->stood = d.stood.us; r->own = d.stood.own; r->line = d.stood.line; r->woke = d.stood.woke; r->by = d.stood.by; }
    }
    if (M.extras && M.plays && !M.sent) {
        r->v[DT_R_LATE] = (r->v[DT_R_LATE] == DT_NA ? 0 : r->v[DT_R_LATE]) + (int32_t)d.late;
        if (d.blocks && !d.late) worse(DT_R_RING, (int32_t)d.least);           /* a block too late has a rule of its own */
    }
    if (M.extras && M.trip && gap > M.trip && !M.sent) { M.sent = send = 1; r->trips++; }
    if (now - M.slow_at >= SLOW_MS * (long)g_scale / 1000) { M.slow_at = now; decks(now); }
    for (int k = 0; k < 2; k++) if (d.tempo_least[k] != UINT32_MAX && M.live.v[DT_R_TEMPO1 + k] != DT_NA) worse(DT_R_TEMPO1 + k, (int32_t)d.tempo_least[k]);
    if (now - M.sec_at >= 1000L * g_scale / 1000) a_second(now);
    M.live.trips = r->trips; M.live.v[DT_R_LATE] = r->v[DT_R_LATE]; M.live.v[DT_R_CLOSE] = r->v[DT_R_CLOSE];
    pthread_mutex_unlock(&g_m);
    if (send) for (int x = 0; x < 2; x++) xd_play(x, 0);
}
int dt_measure_tripped(uint32_t *us)
{
    pthread_mutex_lock(&g_m);
    int n = M.r.trips; if (us) *us = M.r.v[DT_R_GAP] == DT_NA ? 0 : (uint32_t)M.r.v[DT_R_GAP];
    pthread_mutex_unlock(&g_m);
    return n;
}
void dt_measure_live(struct dt_live *o) { pthread_mutex_lock(&g_m); *o = M.live; pthread_mutex_unlock(&g_m); }

/* ------------------------------- a part ------------------------------- */
void dt_measure_begin(int extras, uint32_t trip, long now)
{
    struct xd_diag drop;
    pthread_mutex_lock(&g_m);
    xd_look(&drop);
    int32_t idle[2] = { M.live.idle[0], M.live.idle[1] };
    memset(&M, 0, sizeof M);
    dt_none(M.r.v); dt_none(M.live.v); M.live.idle[0] = idle[0]; M.live.idle[1] = idle[1];
    for (int c = 0; c < 2; c++) M.r.idle[c] = M.r.least[c] = M.r.bare[c] = M.r.loading[c] = -1;
    M.extras = extras; M.trip = trip; M.begun = M.sec_at = now;
    look_cores(&M.sec);
    for (int x = 0; x < extras; x++) { struct xd_load_info l; xd_load_info(x, &l); M.waited[x] = l.wait_ms; }
    pthread_mutex_unlock(&g_m);
}
void dt_measure_plays(long now)
{
    pthread_mutex_lock(&g_m);
    if (!M.plays) { M.plays = 1; M.played = M.sec_at = now; look_cores(&M.from); M.sec = M.from; threads(1, 1); }
    M.sent = 0;                                  /* also: they are back after they were sent away */
    pthread_mutex_unlock(&g_m);
}
static void keep(int x)                          /* the numbers of the song it has now */
{
    struct xd_load_info l; struct dt_extra *e = &M.r.x[x];
    xd_load_info(x, &l);
    if (!l.bytes && !l.wait_ms) return;
    uint32_t wait = l.wait_ms > M.waited[x] ? l.wait_ms - M.waited[x] : 0;                  /* of this part: a long run is measured minute by minute */
    M.waited[x] = l.wait_ms;
    snprintf(e->format, sizeof e->format, "%.15s", l.format);
    e->bytes += l.bytes; e->read_ms += l.read_ms; e->wait_ms += wait;
    if (l.worst_ms > e->worst_ms) e->worst_ms = l.worst_ms;
    if (l.ready_ms > e->ready_ms) e->ready_ms = l.ready_ms;
    if (l.bytes) worse(DT_R_STICK, (int32_t)l.worst_ms);
    if (l.ready_ms) worse(DT_R_READY, l.ready_ms > l.wait_ms ? (int32_t)(l.ready_ms - l.wait_ms) : 0);
}
void dt_measure_loaded(int x) { pthread_mutex_lock(&g_m); keep(x); pthread_mutex_unlock(&g_m); }
void dt_measure_loads(int x) { pthread_mutex_lock(&g_m); M.waited[x] = 0; pthread_mutex_unlock(&g_m); }
void dt_measure_end(struct dt_measured *o, long now)
{
    dt_measure_look(now);
    pthread_mutex_lock(&g_m);
    struct ticks t; uint32_t ms = now > M.begun ? (uint32_t)(now - M.begun) : 1;
    M.r.ms = ms;
    for (int x = 0; x < M.extras; x++) { keep(x); worse(DT_R_TURN, M.r.x[x].wait_ms >= ms ? 1000 : (int32_t)((uint64_t)M.r.x[x].wait_ms * 1000 / ms)); }
    if (M.plays) {
        look_cores(&t); threads(0, now > M.played ? (uint32_t)(now - M.played) : 1);
        for (int c = 0; c < 2; c++) {
            int f = free_part(&M.from, &t, c, 1), b = free_part(&M.from, &t, c, 0);
            M.r.idle[c] = f < 0 ? -1 : f / 10; M.r.bare[c] = b < 0 ? -1 : b / 10;
            if (M.r.seconds && M.r.least[c] >= 0) worse(DT_R_CPU0 + c, M.r.row[c] >= FULL_S ? 100 : M.r.full[c] * 100 / M.r.seconds);
        }
    }
    *o = M.r;
    M.extras = 0;
    pthread_mutex_unlock(&g_m);
}

/* ------------------------------- the thread ---------------------------- */
static void *looks(void *run)
{
    xrr_thread_tag("decktest", "xrr-decktest"); xrr_thread_set_affinity(1ul << XD_CORE);
    for (;;) {
        pthread_mutex_lock(&g_m);
        int on = g_run == (unsigned)(uintptr_t)run;
        if (!on) g_there--;
        pthread_mutex_unlock(&g_m);
        if (!on) return NULL;
        dt_measure_look(xrr_now_ms());
        usleep(LOOK_MS * 1000);
    }
}
int dt_measure_start(void)
{
    static unsigned runs; pthread_t t; pthread_attr_t a;
    pthread_mutex_lock(&g_m);
    unsigned run = g_run = ++runs; g_there++;
    memset(&M, 0, sizeof M); memset(g_deck, 0, sizeof g_deck); memset(g_xdeck, 0, sizeof g_xdeck);
    dt_none(M.r.v); dt_none(M.live.v); M.live.idle[0] = M.live.idle[1] = -1;
    pthread_mutex_unlock(&g_m);
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    int bad = pthread_create(&t, &a, looks, (void *)(uintptr_t)run);
    pthread_attr_destroy(&a);
    if (bad) { pthread_mutex_lock(&g_m); g_run = 0; g_there--; pthread_mutex_unlock(&g_m); }
    return bad ? -1 : 0;
}
void dt_measure_stop(void) { pthread_mutex_lock(&g_m); g_run = 0; pthread_mutex_unlock(&g_m); }
