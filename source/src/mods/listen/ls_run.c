/* ls_run.c -- ExtendRR, LISTEN: its thread, from a press to the end of it. See ls_int.h. (Studio has listen_host.c for this one.)
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Idle time only, on the core the decks do not need. It opens the file, finds the place, and keeps 6 s ready in the ring. The file is open
 * only while the key is held: let go, USB STOP, the list gone, another song under the cursor all close it at once.
 */
#include <pthread.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../decks/decks.h"
#include "../decks/xd_need.h"
#include "ls_int.h"

#pragma weak xrr_brw_keys
int xrr_brw_keys(void);                          /* our list is on the screen and has the keys (../menu/menu.c) */
int xrr_browse_loads(void);

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define PUT(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

int ls_turns;
static struct { int state, why; uint32_t from, ms; } g_v;     /* what it does, for the row: words of their own, no lock */
static struct { char path[768], dat[1024]; uint32_t secs; unsigned press; } g_ask;           /* under g_m */
static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_c = PTHREAD_COND_INITIALIZER;

static unsigned g_now;                           /* the press it works for */
void ls_let_go(unsigned press) { __atomic_compare_exchange_n(&ls_held, &press, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); }        /* that one, not one that came since */
static int still(void) { return GET(ls_held) == g_now && xrr_mods_on() && (!xrr_brw_keys || xrr_brw_keys()); }
static int stick_busy(void)                      /* a deck comes first: one that loads, one with little ready, deck 3 while it reads its song */
{
    if (xrr_browse_loads() || xd_decks_need()) return 1;
    static struct xd_info x;
    for (int i = 0; i < xd_count(); i++) if (!xd_get(i, &x) && xd_loads(&x)) return 1;
    return 0;
}
static int g_waited;                             /* ms it stood back for the decks */
static int may(void)
{
    while (still()) {
        if (!stick_busy()) return 1;
        if (ls_out_ready() < LS_START) PUT(g_v.state, ST_WAITS);
        usleep(10000); g_waited += 10;
    }
    return 0;
}
static int go_to(struct ls_dec *d, uint32_t ms)  /* silent, and the ring begins again at that place */
{
    if (ls_out_stop() || ls_out_fresh()) return LS_NO_MEMORY;
    PUT(g_v.from, ms);
    return ls_dec_seek(d, ms) ? d->f.stop == 2 ? LS_NO_STICK : d->f.stop ? LS_NOT_NOW : LS_NO_FORMAT : 0;
}
static int hear(struct ls_dec *d, struct ls_place *p, long t0)   /* until the key is let go; 0, or why it ends before */
{
    static int16_t pcm[2 * LS_MOST]; int runs = 0, end = 0, first = 1;
    int why = go_to(d, ls_place_start(p));
    while (!why && still()) {
        const int n = __atomic_exchange_n(&ls_turns, 0, __ATOMIC_ACQ_REL);
        if (n) {
            const uint32_t now = GET(g_v.from) + (uint32_t)((uint64_t)ls_out_played() * 1000 / LS_RATE);
            runs = end = 0; PUT(g_v.state, ST_OPENS);
            why = go_to(d, ls_place_step(p, now, n));
            continue;
        }
        if (runs && end && ls_out_ready() < LS_START / 4) PUT(g_v.state, ST_END);
        else if (runs) PUT(g_v.state, end || ls_out_ready() >= LS_START / 4 ? ST_SOUNDS : ST_WAITS);
        if (!runs && (end || ls_out_ready() >= LS_START) && !ls_is_hold(g_now)) { usleep(5000); continue; }       /* ready, but it may be a short press */
        if ((runs && end) || ls_out_room() < 2 * LS_MOST) { usleep(20000); continue; }
        const int k = end ? 0 : ls_dec_read(d, pcm);
        if (k < 0) { if (still()) why = d->f.stop == 2 ? LS_NO_STICK : LS_NO_FORMAT; break; }
        if (!k) end = 1; else ls_out_put(pcm, k, d->rate);
        if (!runs && (end || ls_out_ready() >= LS_START) && ls_is_hold(g_now)) {
            runs = 1; ls_out_run(g_now); PUT(g_v.state, ST_SOUNDS);
            if (first) xrr_log("LISTEN sounds after %ld ms at %u s of %u (%s), %u reads, the longest %u ms, waited %d ms for the decks", xrr_now_ms() - t0,
                               (unsigned)(GET(g_v.from) / 1000), (unsigned)(p->ms / 1000), p->chorus ? "its chorus" : p->n ? "a beat near 2/5" : "2/5", (unsigned)d->f.reads, (unsigned)d->f.worst_ms, g_waited);
            first = 0;
        }
        if (runs && ls_out_ready() > LS_RATE) usleep(3000);      /* a second is there: no hurry */
    }
    return why;
}
static void *worker(void *arg)
{
    static struct ls_dec d; char path[sizeof g_ask.path], dat[sizeof g_ask.dat]; uint32_t secs;
    (void)arg;
    xrr_thread_tag("lsn", "xrr-listen");
    xrr_thread_io_low();
    xrr_thread_background("LISTEN");
    for (;;) {
        pthread_mutex_lock(&g_m);
        while (g_ask.press == g_now) pthread_cond_wait(&g_c, &g_m);
        g_now = g_ask.press; secs = g_ask.secs; memcpy(path, g_ask.path, sizeof path); memcpy(dat, g_ask.dat, sizeof dat);
        pthread_mutex_unlock(&g_m);
        const long t0 = xrr_now_ms(); struct ls_place p = { 0 }; int why;
        g_waited = 0; PUT(g_v.from, 0); PUT(g_v.ms, secs * 1000); PUT(g_v.why, 0); PUT(g_v.state, ST_OPENS);
        const int mine = ls_out_take();
        if (!mine || ls_out_in()) why = LS_NO_MEMORY;
        else if (!(why = ls_dec_open(&d, path, secs, may))) {
            p.ms = d.ms; PUT(g_v.ms, p.ms);
            ls_place_read(&p, dat, may);
            why = hear(&d, &p, t0);
            ls_dec_close(&d);                    /* first the file: USB STOP waits for it */
            ls_out_stop();
            ls_place_free(&p);
        }
        if (mine) ls_out_give();
        while (why && still() && !ls_is_hold(g_now)) usleep(10000);
        if (why && !still()) why = 0;            /* let go before there was anything: nothing to say */
        if (why) xrr_log("LISTEN not: reason %d", why);
        ls_let_go(g_now);                        /* the list closed under it: one that plays by itself is not to stand there when it opens again */
        PUT(g_v.why, why); PUT(g_v.state, why ? ST_NOT : ST_NONE);
    }
    return NULL;
}

/* ------------------------------ for the menu's thread -------------------- */
int ls_run_ask(unsigned press, const char *dir, const char *path, const char *dat, uint32_t secs)
{
    static int started; const size_t a = strlen(dir), b = strlen(path);
    if (!b || a + b >= sizeof g_ask.path || strlen(dat) >= sizeof g_ask.dat) return 1;
    if (pthread_mutex_trylock(&g_m)) return -1;
    memcpy(g_ask.path, dir, a); memcpy(g_ask.path + a, path, b + 1); strcpy(g_ask.dat, dat); g_ask.secs = secs;
    if (!started) { pthread_t t; started = !pthread_create(&t, NULL, worker, NULL); if (started) pthread_detach(t); }
    if (started) { g_ask.press = press; pthread_cond_signal(&g_c); }
    pthread_mutex_unlock(&g_m);
    return !started;
}
void ls_run_view(struct ls_view *v)
{
    v->state = GET(g_v.state); v->why = GET(g_v.why); v->ms = GET(g_v.ms);
    const uint32_t at = GET(g_v.from) + (uint32_t)((uint64_t)ls_out_played() * 1000 / LS_RATE);
    v->at = at < v->ms ? at : v->ms;
}
void ls_run_told(void) { PUT(g_v.state, ST_NONE); }
