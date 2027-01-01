/* gfx_screen.c -- ExtendRR: how much of what the player copies for its own screen really changed (GX_SCREEN, see gfxtest.h). It only looks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 20 times a second the player puts its screen together from its windows, straight into the picture memory (rr108.h GW_). For every picture
 * the player's own task tells us the size of the copy and how long it took: a walk through its list and two looks at the clock. Two times a
 * second a thread that only gets idle time reads two whole pictures that follow each other out of the picture memory and compares them, dot
 * by dot and in blocks of 16 x 16. A picture that the player went on with while it was read does not count.
 *
 * Three answers for one picture: what is copied today; what would be if each window's own box were copied and not one box round all of them;
 * what would be if only the blocks that changed were. In all three every window over such a place is copied, as the player does it.
 */
#include "../../core/xrr.h"
#include "../../platform/screenrest.h"
#include "../../platform/stockui.h"
#include "gfx.h"

#define EVERY_MS 500                             /* two pictures out of ten */
#define PIC_BYTES (GX_DOTS * 2)
#define ADD(x, v) __atomic_fetch_add(&(x), (v), __ATOMIC_RELAXED)
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

/* ---- in the player's screen task ---- */
struct sums { uint32_t pics, copies, dots, keyed, box, own_us, wall_us, look_us; };        /* dots, keyed, box: in 64ths, so that they do not go round */
static struct sums g_sum;                        /* since the start */
static uint32_t g_begun, g_ended;                /* updates */
static int g_want;                               /* somebody would like the next list */
static struct gw_pic g_slot; static uint32_t g_slot_nr;          /* the list of update g_slot_nr */
static uint32_t g_t0, g_own0; static int g_did;
static void before(uint32_t layer)
{
    static struct gw_pic p;
    const uint32_t t = gfx_us();
    ADD(g_begun, 1);
    gw_walk((int)layer, &p);
    g_did = p.n > 0;
    if (g_did) { ADD(g_sum.pics, 1); ADD(g_sum.copies, (uint32_t)p.n); ADD(g_sum.dots, (uint32_t)(p.dots + 32) / 64); ADD(g_sum.keyed, (uint32_t)(p.keyed + 32) / 64); ADD(g_sum.box, (uint32_t)(p.box + 32) / 64); }
    if (GET(g_want)) { g_slot = p; g_slot_nr = g_begun; SET(g_want, 0); }
    g_t0 = gfx_us(); g_own0 = gfx_own_us();
    if (g_did) ADD(g_sum.look_us, g_t0 - t);
}
static void after(void)
{
    if (g_did) { ADD(g_sum.own_us, gfx_own_us() - g_own0); ADD(g_sum.wall_us, gfx_us() - g_t0); }
    __atomic_add_fetch(&g_ended, 1, __ATOMIC_RELEASE);
}
static int g_lookers;                            /* poll thread: the thread, and gs_ask_windows */
static int look(int on)
{
    if (on && !g_lookers && (!gw_known() || xrr_screen_look(before, after))) return -1;
    g_lookers += on ? 1 : -1;
    if (!g_lookers) xrr_screen_look(NULL, NULL);
    return 0;
}

/* ---- the picture memory ---- */
static int g_fd = -1;
static int read_picture(uint16_t *to)            /* as src/mods/splash/splash_shot.c: 14 ms on the player. 0 = it is one whole picture */
{
    const uint32_t nr = GET(g_ended);
    if (GET(g_begun) != nr) return -1;
    for (int y = 0; y < GX_H; y += 16) if (pread(g_fd, to + y * GX_W, GX_W * 2 * 16, (off_t)y * GX_W * 2) != GX_W * 2 * 16) return -2;
    return GET(g_begun) == nr ? 0 : -1;
}

/* ---- the thread ---- */
struct group { struct gx_page p; int64_t dots, known, blocks, changed; int32_t ms; struct sums s; };  /* dots .. changed: sums of p.pairs */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct group g_group[GX_PAGES]; static int g_groups;
static struct gw_pic g_usual, g_whole; static int g_has, g_has_whole;       /* the busiest list of the PLAY screen, and one with every window */
static int g_stop, g_alive, g_runs, g_quick = 1000, g_play_ms;

static struct group *group_of(int screen)        /* locked */
{
    for (int i = 0; i < g_groups; i++) if (g_group[i].p.screen == screen) return &g_group[i];
    if (g_groups >= GX_PAGES) return NULL;
    memset(&g_group[g_groups], 0, sizeof *g_group); g_group[g_groups].p.screen = screen;
    return &g_group[g_groups++];
}
static int ended_after(uint32_t nr, int ms)      /* 1 = an update with a higher number is over */
{
    for (long from = xrr_now_ms(); !GET(g_stop); usleep(2000)) {
        if ((int32_t)(GET(g_ended) - nr) > 0) return 1;
        if (xrr_now_ms() - from > ms) return 0;
    }
    return 0;
}
static int pair(uint16_t *a, uint16_t *b, int screen)          /* 1 = two pictures that follow each other were compared */
{
    static struct gw_pic p; static uint8_t map[GD_BW * GD_BH];
    const uint32_t nr = GET(g_ended);
    if (!ended_after(nr, 200) || read_picture(a)) return 0;
    const uint32_t first = GET(g_ended);
    SET(g_want, 1);
    if (!ended_after(first, 200) || read_picture(b) || GET(g_ended) != first + 1 || GET(g_want) || g_slot_nr != first + 1) return 0;
    p = g_slot;
    if (!p.n || rrp_stock_screen() != screen) return 0;
    const int changed = gd_blocks(a, b, map), blocks = gd_in_blocks(p.copy, p.n, map), known = gw_inside(p.copy, p.n, p.own, p.owns);
    pthread_mutex_lock(&g_mx);
    struct group *g = group_of(screen);
    if (g) { g->p.pairs++; g->dots += p.dots; g->known += known; g->blocks += blocks; g->changed += changed; }
    if (screen == 1 && (!g_has || p.dots > g_usual.dots)) { g_usual = p; g_has = 1; }
    if (p.all > g_whole.all || !g_has_whole) { g_whole = p; g_has_whole = 1; }
    pthread_mutex_unlock(&g_mx);
    return 1;
}
static void take(struct sums *o) { for (unsigned i = 0; i < sizeof *o / 4; i++) ((uint32_t *)o)[i] = GET(((uint32_t *)&g_sum)[i]); }
static void add_since(int screen, const struct sums *was, int ms)
{
    struct sums is; take(&is);
    pthread_mutex_lock(&g_mx);
    struct group *g = group_of(screen);
    if (g && g->ms < 1200000) { g->ms += ms; for (unsigned i = 0; i < sizeof is / 4; i++) ((uint32_t *)&g->s)[i] += ((uint32_t *)&is)[i] - ((const uint32_t *)was)[i]; }
    pthread_mutex_unlock(&g_mx);
}
static void look_on(uint16_t *a, uint16_t *b)
{
    while (!GET(g_stop)) {
        const int screen = rrp_stock_screen(), runs = GET(g_runs);
        if (!runs || screen < 1) { usleep(20000); continue; }
        struct sums was; take(&was);
        const long from = xrr_now_ms();
        pair(a, b, screen);
        while (!GET(g_stop) && GET(g_runs) && xrr_now_ms() - from < EVERY_MS) usleep(10000);
        if (rrp_stock_screen() != screen || !GET(g_runs)) continue;           /* half a second of two things: neither */
        const int ms = (int)(xrr_now_ms() - from);
        add_since(screen, &was, ms);
        if (screen == 1) ADD(g_play_ms, ms);
    }
}
static void *screen_thread(void *arg)
{
    char file[128] = "";
    uint16_t *a = malloc(PIC_BYTES), *b = malloc(PIC_BYTES);
    (void)arg;
    xrr_thread_tag("gfxscreen", "xrr-gfxscreen"); xrr_thread_background("GFXTEST");
    g_fd = open(xrr_cfg("browse_fb0", file, sizeof file) && file[0] == '/' ? file : "/dev/fb0", O_RDONLY);        /* the bench: a file */
    if (g_fd < 0 || !a || !b) xrr_log("GFXTEST_SCREEN no pictures to compare: %s", g_fd < 0 ? "the picture memory cannot be read" : "no memory");
    else look_on(a, b);
    if (g_fd >= 0) close(g_fd);
    g_fd = -1; free(a); free(b);
    SET(g_alive, 0);
    return NULL;
}

/* ---- for the others ---- */
int gs_busy(void) { return GET(g_alive); }
void gs_stop(void) { SET(g_stop, 1); }
void gs_run(int on) { SET(g_runs, on); }
int gs_done_ms(void) { return (int)((int64_t)GET(g_play_ms) * 1000 / g_quick); }
int gs_start(int quick)
{
    pthread_t th; pthread_attr_t at;
    if (gs_busy() || look(1)) return -1;
    pthread_mutex_lock(&g_mx); g_groups = 0; g_has = 0; pthread_mutex_unlock(&g_mx);
    g_quick = quick; SET(g_play_ms, 0); SET(g_stop, 0); SET(g_runs, 0); SET(g_alive, 1);
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 128 * 1024);
    const int rc = pthread_create(&th, &at, screen_thread, NULL);
    pthread_attr_destroy(&at);
    if (rc) { SET(g_alive, 0); look(0); return -1; }
    return 0;
}
void gs_ended(void) { look(0); }                 /* poll thread, once for each gs_start: its thread is gone, or is about to go */
void gs_ask_windows(int on)
{
    static int asked;
    if (on == asked || (on && look(1))) return;
    if (!on) look(0);
    asked = on;
    if (on) SET(g_want, 1);
}
int gs_windows(struct gw_pic *o, int whole)
{
    int got = 0;
    pthread_mutex_lock(&g_mx);
    if (whole && !g_has_whole && !gs_busy() && !GET(g_want) && g_slot.all > 0) { g_whole = g_slot; g_has_whole = 1; }       /* gs_ask_windows got one */
    if (whole ? g_has_whole : g_has) { *o = whole ? g_whole : g_usual; got = 1; }
    pthread_mutex_unlock(&g_mx);
    return got;
}
static int by_time(const void *a, const void *b) { return ((const struct gx_page *)b)->seconds - ((const struct gx_page *)a)->seconds; }
void gs_numbers(struct gx_screen *o)
{
    memset(o, 0, sizeof *o);
    pthread_mutex_lock(&g_mx);
    for (int i = 0; i < g_groups; i++) {
        const struct group *g = &g_group[i]; const struct sums *s = &g->s; struct gx_page p = g->p;
        if (g->ms < g_quick || !s->pics) continue;         /* less than a second */
        const int64_t n = s->pics;
        p.seconds = (g->ms + 500) / 1000; p.pictures10 = (int)(n * 10000 / g->ms);
        p.copies10 = (int)((int64_t)s->copies * 10 / n); p.dots = (int)((int64_t)s->dots * 64 / n); p.keyed = (int)((int64_t)s->keyed * 64 / n); p.box = (int)((int64_t)s->box * 64 / n);
        p.copy_us = (int)(s->own_us / n); p.wall_us = (int)(s->wall_us / n);
        p.points10 = (int)(s->own_us / (uint32_t)g->ms);                      /* us in a ms are thousandths, tenths of a percent */
        if (p.pairs && g->dots > 0) {            /* the compared ones are a few of all: their share, of all */
            p.known = (int)(g->known * p.dots / g->dots); p.blocks = (int)(g->blocks * p.dots / g->dots); p.changed = (int)(g->changed / p.pairs);
            p.save_known10 = (int)(p.points10 - p.points10 * g->known / g->dots); p.save_blocks10 = (int)(p.points10 - p.points10 * g->blocks / g->dots);
        }
        o->page[o->pages++] = p;
    }
    pthread_mutex_unlock(&g_mx);
    qsort(o->page, (size_t)o->pages, sizeof *o->page, by_time);
}
