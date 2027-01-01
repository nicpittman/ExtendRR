/* pf_load.c -- ExtendRR: "Find savings", more and more work for the sound, and nobody hears it (see pf_save.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The effects and the Groovebox are the same code as when the DJ uses them, in the same thread and with the same sound, but on a copy: the finished
 * mix goes on untouched. So no knob has to be turned, the room hears no difference, and the work is gone with the next block. What is
 * not in it: the few microseconds of the places where the real ones are called.
 *
 * It looks after itself, quicker than any other thread could: after one block that took longer than the guard, or came late, the sound thread does
 * nothing of it any more (prof.h, xrr_prof_guard).
 *
 * Deck 3 is the engine of the real one with a song from the stick, as in the deck test: worked out in full, then thrown away.
 */
#include "../../core/xrr.h"
#include "../decks/decks.h"
#include "../decktest/dt_songs.h"
#include "pf_save.h"
#include "pf_effects.h"
#include "../groove/groove.h"


/* ---- effects: the sound thread ---- */
XRR_MAY_LACK(xrr_groove_cost_begin);
XRR_MAY_LACK(xrr_groove_cost_block);
XRR_MAY_LACK(xrr_groove_cost_end);
#define GROOVE_ALL 5                             /* gro_cost.c: all four drums and two chords with the echo */

static struct load {
    int what, groove;
    union color color[2];
    void *raw[2]; struct fx_unit *unit[2]; float *mem; float *line[2];
    struct fx_beat beat;
    float out[2 * FRAMES];
} g_l;
static struct load *g_live; static uint32_t g_turn;       /* what the sound thread works on; how many blocks it was asked */
static void work(float *lr, int n)
{
    struct load *l = __atomic_load_n(&g_live, __ATOMIC_ACQUIRE);
    if (l && n == FRAMES && !xrr_prof_guarded()) {
        if (l->what & LD_SWEEP) color_run(K_sweep, &l->color[0], lr, l->out);
        if (l->what & LD_ECHO) color_run(K_fecho, &l->color[1], lr, l->out);
        for (int i = 0; i < 2; i++) {
            if (!(l->what & (i ? LD_RISER : LD_SPACE))) continue;
            const struct fx_def *f = &FX_LIST[i ? FXL_RISER : FXL_SPACE];
            const struct fx_want w = { f, 1, 1.f, 1.f, f->first, FX_SPEED_FIRST };
            memcpy(l->out, lr, sizeof l->out);
            fx_unit_run(l->unit[i], &w, &l->beat, RATE, l->out, FRAMES);
        }
        if (l->groove) xrr_groove_cost_block();
        l->beat.beats += 126. / 60. / RATE * FRAMES;
    }
    __atomic_fetch_add(&g_turn, 1, __ATOMIC_RELEASE);
}
/* Fresh memory is only there once somebody has written to it, and that takes the kernel its time: not the sound thread's. As colorfx.c and fx_play.c do */
static void *touched(void *m, size_t bytes) { for (size_t at = 0; m && at < bytes; at += 1024) ((volatile char *)m)[at] = 0; if (m) ((volatile char *)m)[bytes - 1] = 0; return m; }
static void let_go(void)
{
    if (g_l.groove && xrr_groove_cost_end) xrr_groove_cost_end();
    for (int i = 0; i < 2; i++) { free(g_l.raw[i]); free(g_l.line[i]); }
    free(g_l.mem);
    memset(&g_l, 0, sizeof g_l);
}
int pf_load(int what, uint32_t guard_us)
{
    /* Off: the sound thread has seen it once it has asked again after that. If it does not ask, the sound stands still, and the memory stays until it does */
    __atomic_store_n(&g_live, NULL, __ATOMIC_SEQ_CST);
    if (xrr_master_runs(XRR_MASTER_TEST)) {
        uint32_t t = __atomic_load_n(&g_turn, __ATOMIC_ACQUIRE); int ms = 0;
        while (__atomic_load_n(&g_turn, __ATOMIC_ACQUIRE) - t < 2 && ms++ < 500) usleep(1000);
        if (ms > 500) return what ? -1 : 0;
        xrr_master_run(XRR_MASTER_TEST, 0);
    }
    xrr_prof_guard(0);
    let_go();
    if (!what) return 0;
    if (xrr_master_install() || xrr_master_set_mix(XRR_MASTER_TEST, work)) return -2;
    int cap = cfx_fecho_floats(RATE), ok = (g_l.mem = touched(calloc((size_t)cap, sizeof *g_l.mem), (size_t)cap * sizeof *g_l.mem)) != NULL;
    if (ok) { color_begin(K_sweep, &g_l.color[0], g_l.mem, cap); color_begin(K_fecho, &g_l.color[1], g_l.mem, cap); }
    for (int i = 0; i < 2 && ok; i++) {
        if (!(what & (i ? LD_RISER : LD_SPACE))) continue;
        ok = (g_l.raw[i] = touched(malloc(sizeof *g_l.unit[i] + 64), sizeof *g_l.unit[i] + 64)) && (g_l.line[i] = touched(calloc(FX_MEM, sizeof *g_l.line[i]), FX_MEM * sizeof *g_l.line[i]));
        if (!ok) break;
        g_l.unit[i] = (struct fx_unit *)(void *)((char *)g_l.raw[i] + (64 - ((uintptr_t)g_l.raw[i] & 63)));
        fx_unit_init(g_l.unit[i], g_l.line[i]);
    }
    if (ok && what & LD_GROOVE) ok = g_l.groove = xrr_groove_cost_begin && xrr_groove_cost_begin(GROOVE_ALL);
    if (!ok) { let_go(); return -1; }
    g_l.what = what; g_l.beat = (struct fx_beat){ 0, 126.f, 1, 0 };
    xrr_prof_guard(guard_us);
    __atomic_store_n(&g_live, &g_l, __ATOMIC_RELEASE);
    xrr_master_run(XRR_MASTER_TEST, 1);
    return 0;
}

/* ---- Deck 3: the poll thread ---- */
XRR_MAY_LACK(xd_start);               /* decks/xd_int.h. All weak: a build without the extra decks has none of it */
XRR_MAY_LACK(xd_load_path);
extern __typeof__(xd_get) xd_get __attribute__((weak));
extern __typeof__(xd_play) xd_play __attribute__((weak));
extern __typeof__(xd_eject) xd_eject __attribute__((weak));
extern __typeof__(xd_eq) xd_eq __attribute__((weak));
extern __typeof__(xd_volume) xd_volume __attribute__((weak));
extern __typeof__(xd_tempo) xd_tempo __attribute__((weak));
extern __typeof__(xd_master_tempo) xd_master_tempo __attribute__((weak));
extern __typeof__(xd_busy) xd_busy __attribute__((weak));
extern __typeof__(dt_songs) dt_songs __attribute__((weak));
extern __typeof__(dt_song_turn) dt_song_turn __attribute__((weak));

#define TRIES 4
static int g_want, g_is;                         /* the steps want it; D3_ of pf.h */
static struct { int st, turn, picks; long at; } D;
static struct dt_pick g_pick[TRIES];
int  pf_deck3(int on) { __atomic_store_n(&g_want, on, __ATOMIC_RELEASE); return __atomic_load_n(&g_is, __ATOMIC_ACQUIRE); }
static void is(int v) { __atomic_store_n(&g_is, v, __ATOMIC_RELEASE); }
static void next_song(void)
{
    const struct dt_pick *k = dt_song_turn(g_pick, D.picks, D.turn++);
    xd_tempo(0, 6000); xd_master_tempo(0, 1); xd_volume(0, 0.8f);
    if (xd_load_path(0, k->path)) is(D3_REFUSED);
}
void pf_deck3_poll(int over)
{
    struct xd_info i; static unsigned turn;
    int want = !over && __atomic_load_n(&g_want, __ATOMIC_ACQUIRE);
    if (over) __atomic_store_n(&g_want, 0, __ATOMIC_RELEASE);
    if (!want) {
        if (!D.st) { is(D3_OFF); return; }
        xd_play(0, 0); xd_eject(0);
        if (xd_start(0) && D.st++ < 40) return;   /* it fades out first: again with the next look */
        xd_busy(XD_BY_TEST, 0); D.st = 0; is(D3_OFF);
        return;
    }
    if (D.st) {
        if (xd_get(0, &i)) { is(D3_REFUSED); return; }
        if (i.state == XD_READY) { xd_play(0, 1); return; }
        if (i.state == XD_FAILED || i.state == XD_ENDED) { if (D.turn < 2 * TRIES) next_song(); else is(D3_REFUSED); return; }
        if (i.state == XD_PLAYING) { is(D3_PLAYS); xd_eq(0, 0.6f + 0.05f * (float)(turn++ % 8), 1.1f, 0.9f); }      /* the knobs are moved */
        return;
    }
    if (__atomic_load_n(&g_is, __ATOMIC_ACQUIRE) == D3_REFUSED) return;
    if (!xd_start || !xd_get || !dt_songs || !xd_load_path) { is(D3_REFUSED); return; }
    int rc = xd_start(1);
    if (rc == XD_W_BUSY) return;                 /* somebody's run is still going away */
    if (rc) { is(rc == XD_W_MEMORY ? D3_NO_ROOM : D3_REFUSED); return; }
    D.st = 1; D.turn = 0; xd_busy(XD_BY_TEST, 1);
    D.picks = dt_songs(g_pick, TRIES, 0);
    if (D.picks < 1) { is(D3_NO_SONG); return; }
    is(D3_LOADS); next_song();
}
