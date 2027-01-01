/* dc_move.c -- ExtendRR, deck C: its song goes on on a real deck: the thread that does what dc_give.c says, with the player's own
 * functions, all of which other parts of this mod use already: load by id and the PLAY key (automix), the place on a deck that
 * stands still (gate cue), a tempo beside the slider (tempo glide), where a deck is (launch).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A thread of its own, only while it is needed. It never holds deck C's lock: the player's keys wait for that one, and setting a
 * tempo waits for the player's thread that brings the keys. What it needs of deck C it reads as single words.
 */
#include "deckc_int.h"
#include "../decks/xd_look.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../glide/glide.h"
#include "../hotcue/cue.h"
#include "../launch/launch_deck.h"
#include "../radio/radio.h"
#pragma weak xrr_glide_use
#pragma weak xrr_glide_to
#pragma weak xrr_glide_free
#pragma weak hotcue_player
#pragma weak xrr_launch_pos
#pragma weak xrr_radio_press
#pragma weak xrr_glide_reach

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define STEP_US 5000
typedef void (*fn_setpos)(void *pl, long pos, int flag);
typedef void (*fn_set_mt)(unsigned deck, int on);

static struct { int x, deck, kind, st, why, share, off, busy, unheard; uint32_t id; } M = { .share = 1000 };       /* off: called off; x: which of ours gives its song: one at a time; the thread writes st, why, share and at last busy = 0 */

/* 1 = everything it uses is there and is the known code. Once */
static int known(void)
{
    static int is; static const uint32_t W[][2] = LAUNCH_WORDS, P[][2] = { { A_PL_SETPOS, PL_SETPOS_W0 }, { A_PL_SETPOS + 4, PL_SETPOS_W1 }, MT_CODE }; uint32_t v;
    if (is) return is > 0;
    is = -1;
    if (!xrr_glide_use || !xrr_glide_to || !xrr_glide_free || !hotcue_player || !xrr_launch_pos || !xrr_radio_press) return 0;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (rrp_peek_word(W[i][0], &v) || v != W[i][1]) return 0;
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) if (rrp_peek_word(P[i][0], &v) || v != P[i][1]) return 0;
    is = 1; return 1;
}
static int ours(int d) { uint32_t st = 0, id = 0; int kind = 0; return rrp_deck_rec(d, &st, &kind, &id) ? 0 : st == RRP_DECK_LOADED ? (kind == M.kind && id == M.id ? 1 : -1) : 0; }
static void *move_thread(void *arg)
{
    static struct gv g; struct gv_see s; struct gv_do o; int d = M.deck, tuned = 0, was = GV_OFF, old = 1; unsigned n = 0;
    (void)arg;
    xrr_thread_tag("deckc", "xrr-deck3move"); xrr_thread_set_affinity(1ul << XD_CORE); xd_worker_prio();
    int fine = xrr_glide_use();
    gv_begin(&g, xd_clock()); memset(&s, 0, sizeof s);
    while (g.st < GV_DONE) {
        int32_t c = 0; const struct dc_room *r = &DS.room[d]; const struct deckc *const g3 = &dc_decks[M.x]; int mt = GET(g3->x.master_tempo);
        s.c_plays = xd_where(M.x, &c) || GET(g3->x.state) == XD_PLAYING; s.tempo = GET(g3->x.tempo);
        s.us = xd_clock(); s.pos = xrr_launch_pos(d);
        s.c = c - (mt ? (int32_t)((int64_t)TSM_MT_LATE * s.tempo / 100000) : 0);
        struct rrp_tempo rt; s.mt_c = mt != 0; s.mt = rrp_deck_tempo(d, &rt) ? s.mt_c : rt.master_tempo != 0;          /* not to be read: it is left as it is */
        s.vol = GET(g3->vol);
        if (GET(r->mt)) s.pos -= (int32_t)((int64_t)TSM_MT_LATE * GET(r->tempo) / 100000);
        s.plays = GET(r->plays); s.level = GET(r->level);
        if (n++ % 4 == 0) {                      /* the song that was on it before is not "another one" until ours was there */
            int is = ours(d); if (is != -1) old = 0;
            s.song = is == -1 && (old || g.st == GV_LOADS) ? 0 : is;
        }
        s.off = GET(M.off) || dc_mode_now() == DC_OFF || !fine;
        gv_step(&g, &s, &o);
        if (o.load && rrp_load_id(d, M.kind, M.id, "of deck 3") != 1) SET(M.off, 2);
        if (o.tempo_set) { tuned = 1; if (xrr_glide_to(d, o.tempo * 10)) { xrr_log("DECKC deck %d: its tempo cannot be set", d + 1); SET(M.off, 3); } }
        if (o.mt_set) { xrr_log("DECKC deck %d: Master Tempo %s, as on deck 3", d + 1, o.mt ? "on" : "off"); CALL(fn_set_mt, A_UI_SET_MT)((unsigned)d, o.mt); }
        if (o.place_set) { void *pl = hotcue_player(d); if (pl) CALL(fn_setpos, A_PL_SETPOS)(pl, o.place, 0); else SET(M.off, 2); }
        if (o.press && xrr_radio_press(d, o.on)) SET(M.off, 2);
        if (g.st != was) {
            static const char *const T[] = { "-", "loads", "goes to its place", "waits for deck 3", "is brought in time", "is in time: fader up", "comes up", "has the song", "did not take it" };
            xrr_log("DECKC deck %d %s: %+d us beside deck 3, %d tries, %d us to start, reason %d", d + 1, T[g.st], (int)((int64_t)g.off_by * 10000 / 441), g.tries, (int)g.lead, g.why); was = g.st;
        }
        SET(M.unheard, g.unheard); SET(M.share, g.share); SET(M.why, GET(M.off) == 3 ? GV_W_TEMPO : GET(M.off) == 2 ? GV_W_LOAD : g.why); SET(M.st, g.st);
        usleep(STEP_US);
    }
    if (g.st == GV_FAILED && tuned && s.level <= 1) xrr_glide_free(d);           /* nobody hears it: its slider counts again */
    SET(M.busy, 0);
    return NULL;
}
int dc_move_begin(int d, int kind, uint32_t id, int32_t tempo)
{
    pthread_t t; pthread_attr_t a; int rc, reach;
    if (GET(M.busy)) return DC_G_BUSY;
    if (!known()) return DC_G_NOT_HERE;
    if (xrr_glide_reach && (reach = xrr_glide_reach(d)) > 0 && (tempo > reach * 10 || tempo < -reach * 10)) return DC_G_RANGE;
    M.x = D.n; M.deck = d; M.kind = kind; M.id = id; M.off = 0; M.why = 0; SET(M.share, 1000); SET(M.st, GV_LOADS); SET(M.busy, 1);
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    rc = pthread_create(&t, &a, move_thread, NULL); pthread_attr_destroy(&a);
    if (rc) { SET(M.st, GV_OFF); SET(M.busy, 0); return DC_G_NOT_HERE; }
    return DC_G_OK;
}
void dc_move_off(void) { SET(M.off, 1); }
int  dc_move_any(void) { return GET(M.busy); }
int  dc_move_busy(void) { return GET(M.busy) && M.x == D.n; }
int  dc_move_share(void) { return M.x == D.n ? GET(M.share) : 1000; }
int  dc_move_unheard(void) { return GET(M.unheard); }
int  dc_move_now(int *deck, int *why) { int st = M.x == D.n ? GET(M.st) : GV_OFF; *deck = M.deck; *why = GET(M.why); return st; }
void dc_move_seen(void) { if (!GET(M.busy) && M.x == D.n) { SET(M.st, GV_OFF); SET(M.share, 1000); } }
