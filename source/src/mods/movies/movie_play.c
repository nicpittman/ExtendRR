/* movie_play.c -- ExtendRR: a film from the stick runs over the whole screen, with its sound in the master.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It is a picture lent to CDJ View's thread (cdjview.h), as RR Arcade is, and it only starts while no deck plays.
 *   push the browse knob   it stands, and goes on again
 *   turn it                10 seconds on or back, with SHIFT one minute
 *   PLAY, CUE, the wheel   as with a song (movie_hand.h), on a side that has no song. On a side that has one they are the song's, and the
 *                          film's with SHIFT. The bar along the bottom says which (movie_bar.h)
 *   BACK, SHIFT + BACK     it ends, and what was on the screen before is back
 * The music wins, always: PLAY or CUE on a side with a song stops the film's sound with the press itself, within 3 ms, and the key does what
 * it always does; a deck that starts in any other way (a hot cue, Radio, Automix, a computer) ends it 10 ms later. LOAD, a source button, USB
 * STOP and the keys along the top end it too, and do what they always do. No other key is touched, no deck and no setting changed.
 * Where it was, and its cue point, are kept until power off. The wheel is borrowed and given back as by RR Arcade (../arcade/arc_keys.h): the
 * player's own count of its steps goes on without a gap.
 * A clip from the folder CLIPS runs the same way (movie_file.h: one piece), but it is short, so a turn goes to the very second and its
 * place is not kept. It is read whole first, LOADING stands there meanwhile. The log knows a film by its number in the list, never by name.
 *
 * The sound thread is the clock (movie_voice.h). What is not read yet lets it stand; a stick that is pulled plays what is in memory.
 * Threads, only while a film runs: xrr-movie looks after it every 10 ms, xrr-movie-rd reads (movie_ring.h). CDJ View's thread draws.
 */
#include "../../core/xrr.h"
#include "../../core/xrr_guard.h"
#include "../../platform/awake.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../platform/stockui.h"
#include "../arcade/arc_keys.h"
#include "../cdjview/cdjview.h"
#include "../clip/clip_show.h"
#include "../decks/xd_need.h"
#include "../../ask/menu.h"
#include "../../ask/visual_draw.h"
#include "movie_bar.h"
#include "movie_hand.h"
#include "movie_int.h"
#include "movie_voice.h"
#include "../keep/keep.h"
#include "../../ask/busy.h"

#define UP_MS    5000                          /* the picture has to be there by then: the stick may be asleep */
#define GAP_MS   2500                          /* and after that never stay away for longer: clip_roll.c has it from the player */
#define DRY_MS   20000                         /* so long it waits for the stick */
#define HUNG_MS  1000                          /* our thread says nothing for so long: all keys are the player's */
#define READS_MS 500                           /* a reader that hangs on a dead stick holds nobody else up for longer */
#define WAIT_MOST 400                          /* ms a read waits for the decks, as in clip.c */
#define TELL_MS  3000                          /* the bar after a key */
#define SET_MS   2000                          /* and in it: the cue point was set */
#define AWAKE_MS 20000
#define LEAVE_MB 80                            /* for the player */
#define DECODES  12                            /* pictures made for one that shows, at most: it runs, so the next one is near */
#define DECODES_HAND 40                        /* a hand has it, or it stands: the very picture, from its key picture on (CLIP_KEYS) */
#define START_AGAIN (10 * CLIP_RATE)           /* it ended so close to its end: the next time from the start */
typedef long (*fn_pe_ch)(void *pe, int ch);
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_xd_in_use);
XRR_MAY_LACK(xrr_deck4_on);
XRR_MAY_LACK(xrr_keep_sounds);
XRR_MAY_LACK(xd_mem_left_mb);
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue cue[2][VIS_MAX_CUES]);

enum { OFF, RUN };
static int g_st, g_ask, g_film;                /* from several threads, so always by __atomic_ */
static int g_up, g_fell, g_steps;              /* its canvas is there; draw() fell; steps of the wheels, not yet followed */
static rrp_evq g_hands;                        /* from the key thread to ours: PUSH, SKIP, ... */
static int g_free[2];                          /* side 1, 2 has no song: its controls are the film's */
static long g_reads;                           /* when the reader last had something to fetch; 0 = all that it wants is here */
static int g_state, g_stands; static uint32_t g_cue; static long g_set;      /* for the bar: MB_, PAUSE, the cue point, when it was set */
static int g_open, g_users, g_gone, g_quit;    /* the ring is open; who is in it to draw; the stick is gone; the reader has to end */
static long g_drawn, g_lives, g_told;          /* last picture; our thread; last key */
static const char *g_end, *g_bad;              /* why it has to end; why the file cannot be used */
static struct movie_ring g_ring; static struct movie_voice g_voice;
enum { PUSH, SKIP, CUE, TOUCH };               /* PLAY or the knob; so many times 10 s; 1 down, 0 up; side 1, 2 down, -1, -2 up */
#define GETA(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SETA(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

/* ---- the player's side ---- */
static void *engine(void) { uint32_t e = 0; return rrp_peek_word(PE_CELL, &e) ? NULL : (void *)(uintptr_t)e; }
static int music(int well)                     /* something plays: 1, or it cannot be told. well: ask the player's screen too, which takes longer */
{
    void *pe = engine();
    if (!pe || (xrr_xd_in_use && xrr_xd_in_use())) return 1;
    for (int d = 0; d < 2; d++) if (CALL(fn_pe_ch, A_PE_ISPLAY)(pe, d) & 0xff || (well && rrp_deck_may_play(d))) return 1;
    return 0;
}
static void look_decks(void)                   /* no song; with `|| st == RRP_DECK_LOADED` a loaded deck that stands works the film without SHIFT. One that cannot be read has a song: it is never taken */
{
    for (int d = 0; d < 2; d++) { uint32_t st = 0, id; int kind; const int bare = !rrp_deck_rec(d, &st, &kind, &id) && rrp_deck_bare(st);
        SETA(g_free[d], bare && (!xrr_keep_sounds || xrr_keep_sounds(d, &kind, &id) == -1)); }          /* its stick is out and its song is in memory: it is not empty */
}
/* ---- the sound thread ---- */
static void mix(float *lr, int n)
{
    if (mv_run(&g_voice, lr, n)) return;
    xrr_master_run(XRR_MASTER_MOVIE, 0);                    /* silent: from the next block on this is not called */
    if (CV_GET(g_voice.want)) xrr_master_run(XRR_MASTER_MOVIE, 1);      /* it was to go on, just between the two */
}
static void go(int on) { mv_go(&g_voice, on); if (on) xrr_master_run(XRR_MASTER_MOVIE, 1); }

/* ---- the key thread ---- */
static const struct cdjv_guest GUEST;
static int runs(void) { return GETA(g_st) == RUN; }
int xrr_movie_on(void) { return runs() || GETA(g_ask); }
int xrr_movie_reads(void) { long t = GETA(g_reads); return t && xrr_now_ms() - t < READS_MS; }
static void ends(const char *why) { if (runs() && !GETA(g_end)) SETA(g_end, why); }
/* As RR Arcade (arcade.c): the keys around the screen would change the player's own screen, which nobody sees now, so they are kept */
static int around(unsigned id) { return ((id >> 8) == 0x02 || (id >> 8) == 0x42) && id != RRP_KEY_TRACKFWD && id != RRP_KEY_TRACKREV; }
/* PLAY, CUE and the wheels. mine: the film shows and nothing lies over it. 1 = kept from the player */
static int deck_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b, int on, int mine, int sh)
{
    static struct arc_keys keys; struct arc_took t; int d = (int)ch - 1, button = id == RRP_KEY_PLAY || id == RRP_KEY_CUE;
    if (d < 0 || d > 1) return 0;
    int32_t by = 1; if (id == RRP_KEY_JOG) memcpy(&by, b + 12, 4);           /* a wheel at rest may still report itself */
    if (mine && op != RRP_OP_UP && by) SETA(g_told, xrr_now_ms());           /* also when it is the song's: the bar says so */
    if (mine && button && op == RRP_OP_DOWN) look_decks();                   /* a song may have come since the last look: it is never taken for none */
    /* whose they are. A loaded deck that only stands is the song's as well: look_decks() says so, in one line, and the bar asks the same */
    int film = mine && (GETA(g_free[d]) || sh);
    /* the count of the wheel's steps in the event is the one thing that is changed: arc_keys.h */
    if (!arc_keys_event(&keys, film, id, ch, op, (uint8_t *)(uintptr_t)b, &t)) {
        if (on && button && op == RRP_OP_DOWN) { ends("PLAY or CUE"); CV_SET(g_voice.want, 0); }
        return 0;
    }
    if (t.jog) __atomic_fetch_add(&g_steps, t.jog, __ATOMIC_SEQ_CST);
    else if (t.bit == ARC_TOUCH && op != RRP_OP_HOLD) rrp_ev_push(&g_hands, TOUCH, t.how ? d + 1 : -d - 1);
    else if (t.bit == ARC_CUE) rrp_ev_push(&g_hands, CUE, t.how);
    else if (t.bit == ARC_PLAY && t.how) rrp_ev_push(&g_hands, PUSH, 0);
    return 1;
}
static int movie_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[64], back;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    int on = runs() && !GETA(g_end) && xrr_now_ms() - GETA(g_lives) < HUNG_MS, sh = shift[1] || shift[2], down = op == RRP_OP_DOWN;
    int shows = on && xrr_cdjview_shows(&GUEST), mine = on && !xrr_page_open() && (xrr_cdjview_covers(&GUEST) || !GETA(g_drawn));
    int song = (id == RRP_KEY_PLAY || id == RRP_KEY_CUE) && ch - 1 < 2 && !GETA(g_free[ch - 1]);
    if (down && GETA(g_ask) && (song || id == RRP_KEY_BACK || rrp_close_key(id))) SETA(g_ask, 0);      /* before it was up */
    if (id == RRP_KEY_PLAY || id == RRP_KEY_CUE || id == RRP_KEY_JOG || id == RRP_KEY_JOGTOUCH) return deck_key(id, ch, op, b, on, mine, sh);
    if (id == RRP_KEY_BACK) {
        int take = down && mine;
        if (down && on && !sh && mine) ends("BACK");
        if (down && on && sh && !shows) ends("SHIFT + BACK");      /* that shows: CDJ View gets the same press and takes it away */
        return rrp_press(&back, op, take);
    }
    if (down && on && rrp_close_key(id) && !(shows && sh && id == RRP_KEY_BROWSE)) { ends("a key of the player's"); return 0; }
    if (!around(id) || rrp_close_key(id)) return 0;
    if (mine && op != RRP_OP_UP) SETA(g_told, xrr_now_ms());      /* also a key that does nothing here: the bar names those that do */
    if (op == RRP_OP_TURN) {
        int32_t by = *(const int32_t *)(b + 12);
        if (mine && id == RRP_KEY_KNOB && by) rrp_ev_push(&g_hands, SKIP, (by > 0 ? 1 : -1) * (sh ? 6 : 1));
        return mine;
    }
    if (!rrp_press(&own[(id & 31) | ((id >> 8) == 0x02 ? 32 : 0)], op, down && mine)) return 0;
    if (down && id == RRP_KEY_KNOB) rrp_ev_push(&g_hands, PUSH, 0);
    return 1;
}

/* ---- the picture, CDJ View's thread ---- */
static struct canvas { struct vis_canvas c; struct clip_dec d; int piece, any, broken; unsigned drawn, made, made_ms, most_ms; } *g_c;
static uint16_t *film_open(void) { g_c = calloc(1, sizeof *g_c); if (g_c) { g_c->piece = -1; SETA(g_up, 1); } return g_c ? g_c->c.px : NULL; }
static void film_close(void)
{
    if (g_c->made) xrr_log("MOVIE %u pictures shown, %u made, %u us each, most %u ms for one that shows, %d broken", g_c->drawn, g_c->made, g_c->made_ms * 1000 / g_c->made, g_c->most_ms, g_c->broken);
    free(g_c); g_c = NULL; ends("the picture was put away"); SETA(g_up, 0);
}
static const char *film_fell(void) { g_c = NULL; SETA(g_fell, 1); ends("its picture fell"); return "THE MOVIE"; }      /* what it holds stays where it is */
/* Piece k is not all here, but its first picture is: that one, if it is nearer to the picture that is wanted than the one that shows */
static void show_first(uint32_t k, uint32_t pic)
{
    struct canvas *c = g_c; int64_t per = g_ring.f.per, want = k * per + pic, has = c->piece * per + c->d.shown; struct ring_place *p;
    if (c->any && (has > want ? has - want : want - has) <= pic) return;
    if (!(p = ring_take_first(&g_ring, k))) return;
    c->piece = (int)k; c->d.shown = -1;
    if (clip_decode(&c->d, &p->one, 0)) c->broken++; else c->any = 1;
    c->made++; ring_give(p);
}
static void show(uint32_t at, int hand)                       /* the picture for that frame, as far as it is there. hand: it does not run by itself */
{
    struct movie_file *f = &g_ring.f; struct canvas *c = g_c; long t0 = xrr_now_ms(); int n = 0;
    uint32_t k = movie_piece_at(f, at), pic = (uint32_t)((uint64_t)at * f->rate_x100 / (100u * CLIP_RATE)), first = k * f->per, many = movie_piece_pictures(f, k);
    struct ring_place *p = ring_take(&g_ring, k);
    pic = pic < first ? 0 : pic - first < many ? pic - first : many - 1;
    if (!p) { if (hand) show_first(k, pic); return; }
    if ((int)k != c->piece) { c->piece = (int)k; c->d.shown = -1; }                  /* it begins with a key: nothing of the last piece is needed */
    for (int i; !p->bad && n < (hand ? DECODES_HAND : DECODES) && (i = clip_next(&c->d, &p->f, pic)) >= 0; n++) if (clip_decode(&c->d, &p->f, (uint32_t)i)) c->broken++; else c->any = 1;
    ring_give(p);
    unsigned ms = (unsigned)(xrr_now_ms() - t0);
    c->made += (unsigned)n; c->made_ms += ms; if (ms > c->most_ms) c->most_ms = ms;
}
static void film_draw(const struct cdjv_state *s, long now)
{
    static struct vis_state v; static struct vis_cue cue[2][VIS_MAX_CUES];
    struct movie_bar bar = { .state = MB_LOADS, .cue = GETA(g_cue), .stands = (uint8_t)GETA(g_stands), .song = { !GETA(g_free[0]), !GETA(g_free[1]) } };
    long t = now - GETA(g_told); int state = GETA(g_state);
    __atomic_fetch_add(&g_users, 1, __ATOMIC_SEQ_CST);
    if (GETA(g_open)) {
        bar.whole = g_ring.f.frames; bar.at = mv_place(&g_voice); bar.state = state;
        bar.set = state == MB_STANDS && bar.at == bar.cue && now - GETA(g_set) < SET_MS;
        uint32_t seen = bar.at + (state == MB_PLAYS ? SHOW_LEAD : 0);
        show(seen < bar.whole ? seen : bar.whole - 1, state != MB_PLAYS);
    }
    __atomic_fetch_sub(&g_users, 1, __ATOMIC_SEQ_CST);
    xrr_visual_take(s, &v, cue);
    v.now_ms = v.seed = (uint32_t)now; v.scene = VIS_CLIP;
    v.clip = g_c->any ? g_c->d.pic[g_c->d.cur] : NULL; v.clip_says = NULL;      /* LOADING stands in the bar */
    for (int d = 0; d < 2; d++) v.deck[d].have &= ~(uint32_t)(VIS_TITLE | VIS_ARTIST);
    vis_draw(&v, &g_c->c);
    bar.light = bar.state != MB_PLAYS || t < TELL_MS ? 256 : t < TELL_MS + 500 ? (int)(TELL_MS + 500 - t) / 2 : 0;
    movie_bar_draw(g_c->c.px, &bar); g_c->drawn++;
    SETA(g_drawn, xrr_now_ms());
}
static const struct cdjv_guest GUEST = { "movie", film_open, film_draw, film_close, film_fell, NULL };

/* ---- the reading thread ---- */
static void *read_thread(void *arg)
{
    char path[560]; long since = 0; int behind = 1;
    (void)arg;
    xrr_thread_tag("MOVIE_RD", "xrr-movie-rd");
    xrr_thread_background("MOVIE_RD");
    xrr_thread_io_low();
    movie_path(GETA(g_film), path, sizeof path);
    const char *bad = ring_open(&g_ring, path, xd_mem_left_mb ? xd_mem_left_mb() : -1, LEAVE_MB);
    if (bad) { SETA(g_bad, bad); return NULL; }
    SETA(g_open, 1);
    while (!GETA(g_quit)) {
        int hand = GETA(g_state) != MB_PLAYS; uint32_t piece = movie_piece_at(&g_ring.f, mv_place(&g_voice));
        if (behind || !ring_has(&g_ring, piece)) SETA(g_reads, xrr_now_ms());                /* also while it waits for a deck: it comes before the copies of Song rescue */
        if (xd_decks_need() && xrr_now_ms() - since < WAIT_MOST) { usleep(8000); continue; }      /* a deck that plays from memory, its stick gone, needs none */
        int rc = ring_step(&g_ring, piece, hand);
        since = xrr_now_ms();
        if (!(behind = rc == RING_READS)) SETA(g_reads, 0);
        if (g_ring.f.clip && g_ring.broken) { SETA(g_reads, 0); SETA(g_bad, "its only part is damaged"); return NULL; }      /* a film goes on over one of many */
        if (rc == RING_GONE && !GETA(g_gone)) { SETA(g_gone, 1); xrr_log("MOVIE the stick does not answer"); }
        usleep(rc == RING_READS ? 2000 : rc == RING_GONE ? 200000 : hand ? 8000 : 40000);
    }
    SETA(g_reads, 0);
    return NULL;
}

/* ---- the thread that looks after it ---- */
static uint32_t skip(uint32_t at, int s)                      /* to the start of a piece: it is there after one read. A clip is all there */
{
    const struct movie_file *f = &g_ring.f; uint32_t last = f->frames > 5 * CLIP_RATE ? f->frames - 5 * CLIP_RATE : 0;
    int64_t to = (int64_t)at + (int64_t)s * CLIP_RATE;
    if (s > 0 && at >= last) return at;
    uint32_t there = to < 0 ? 0 : to > last ? last : (uint32_t)to;
    return f->clip ? there : movie_piece_frame(f, movie_piece_at(f, there));
}
static void drop_hands(void) { int what, v; while (rrp_ev_pop(&g_hands, &what, &v)) { } SETA(g_steps, 0); }      /* what was pressed before there was a film to work */
/* What the hands did since the last look, and what comes of it. *runs: whether the sound goes; it goes before a jump, and comes after it */
static void hands(struct movie_hand *h, int *runs, long now)
{
    uint32_t at = mv_place(&g_voice), was = at; int what, v, jump = 0;
    while (rrp_ev_pop(&g_hands, &what, &v)) {
        if (what == PUSH) mh_play(h);
        else if (what == TOUCH) mh_touch(h, (unsigned)(v < 0 ? -v : v) - 1, v > 0);
        else if (what == SKIP) { at = skip(at, 10 * v); jump |= at != was; if (h->scrubs) h->at = at; }
        else { int did = mh_cue(h, v, at); if (did == 1) { at = h->cue; jump = 1; } else if (did == 2) SETA(g_set, now); }
    }
    if (mh_wheel(h, __atomic_exchange_n(&g_steps, 0, __ATOMIC_SEQ_CST), at, now)) { at = h->at; jump = 1; }
    mh_rests(h, now);
    int want = mh_runs(h);
    SETA(g_state, h->scrubs ? h->back ? MB_BACK : MB_FORWARD : want ? MB_PLAYS : MB_STANDS); SETA(g_stands, h->stands); SETA(g_cue, h->cue);
    if (*runs && !want) go(0);
    if (jump) mv_jump(&g_voice, at);
    if (!*runs && want) { go(1); if (GETA(g_end)) CV_SET(g_voice.want, 0); }      /* PLAY of a song in this very moment: the key thread says so first, then stops the sound */
    *runs = want;
}
static const char *watch(struct movie_entry *e)               /* until it ends; -> why */
{
    long t0 = xrr_now_ms(), awake = 0, moved = t0; uint32_t was = 0, had = 0; int begun = 0, plays = 1; struct movie_hand h;
    for (int n = 0;; n++) {
        usleep(10000);
        const char *end = GETA(g_end); long now = xrr_now_ms(), seen = GETA(g_drawn);
        SETA(g_lives, now); mv_alive(&g_voice);
        if (end) return end;
        if (music(n % 10 == 9)) return "a deck plays";
        if (GETA(g_bad)) return GETA(g_bad);
        if (seen ? now - seen > GAP_MS : now - t0 > UP_MS) return "no picture";
        if (!xrr_mods_on()) return "All mods off";
        if (n % 50 == 49 && rrp_computer_mode() == 1) return "a computer has the keys";
        if (n % 10 == 0) look_decks();
        if (!GETA(g_open)) { if (now - t0 > DRY_MS) return "the stick is too slow"; continue; }
        if (!begun) { begun = 1; mh_begin(&h, &g_ring.f, GETA(e->cue)); drop_hands(); CV_SET(g_voice.ring, &g_ring); go(1); moved = now; }
        hands(&h, &plays, now); if (!e->whole) SETA(e->cue, h.cue);
        uint32_t at = mv_place(&g_voice), got = GETA(g_ring.sum);
        if (at >= g_ring.f.frames) return "it was over";
        if (g_ring.f.clip && got != had) { had = got; moved = now; }      /* it still comes in: 24 MB may take longer than DRY_MS */
        if (at != was || !plays) { was = at; moved = now; }
        else if (now - moved > (GETA(g_gone) ? 500 : DRY_MS)) return GETA(g_gone) ? "the stick is gone" : "the stick is too slow";
        if (plays && now - awake > AWAKE_MS) { rrp_stay_awake(AWAKE_MS + 5000); awake = now; }
    }
}
#define KIND(e) ((e)->whole ? "clip" : "film")               /* for the log: that and its number, no name */
static void *film_thread(void *arg)
{
    pthread_t rd; int film = GETA(g_film); struct movie_entry *e = &movie_list_of[film]; long t0 = xrr_now_ms(); const char *why;
    (void)arg;
    xrr_thread_tag("MOVIE", "xrr-movie");
    mv_jump(&g_voice, GETA(e->place));
    int reads = !pthread_create(&rd, NULL, read_thread, NULL);
    why = !reads ? "no thread to read it" : xrr_cdjview_lend(&GUEST) ? "the picture is refused" : watch(e);
    CV_SET(g_voice.want, 0);                                  /* the sound first */
    SETA(g_end, why);                                         /* from now on no key is ours */
    if (GETA(g_up) || !GETA(g_drawn)) xrr_cdjview_lend(NULL);
    uint32_t at = mv_place(&g_voice), dry = CV_GET(g_voice.dry); int open = GETA(g_open); const char *bad = GETA(g_bad);
    if (open && !e->whole) SETA(e->place, at + START_AGAIN > g_ring.f.frames ? 0 : movie_piece_frame(&g_ring.f, movie_piece_at(&g_ring.f, at)));
    usleep(20000);                                            /* its 3 ms to fall silent */
    SETA(g_open, 0); SETA(g_quit, 1);
    if (reads) pthread_join(rd, NULL);
    while (GETA(g_users) && !GETA(g_fell)) usleep(1000);
    mv_let_go(&g_voice);
    while (!mv_free(&g_voice)) usleep(1000);
    xrr_log("MOVIE %s %d ends after %ld s at %u s: %s; %u pieces read in %u ms, the slowest took %u ms, %u broken, the sound waited %u times",
            KIND(e), film + 1, (xrr_now_ms() - t0) / 1000, (unsigned)(at / CLIP_RATE), why, (unsigned)g_ring.pieces, (unsigned)g_ring.read_ms, (unsigned)g_ring.worst_ms, (unsigned)g_ring.broken, (unsigned)dry);
    if (g_ring.firsts) xrr_log("MOVIE under a hand: %u first pictures, %u ms each, most %u", (unsigned)g_ring.firsts, (unsigned)(g_ring.first_ms / g_ring.firsts), (unsigned)g_ring.first_most);
    if (bad && !strstr(bad, "memory") && !strstr(bad, "not there")) SETA(e->bad, MOVIE_DAMAGED);      /* from now on the list says so */
    if (GETA(g_fell)) memset(&g_ring, 0, sizeof g_ring); else ring_close(&g_ring);
    if (bad || !strcmp(why, "the stick is gone") || !strcmp(why, "the stick is too slow") || !strcmp(why, "the picture is refused")) xrr_say(!bad || strstr(bad, "not there") ? e->whole ? "NO CLIP" : "NO MOVIE" : strstr(bad, "memory") ? "NO MEMORY" : e->whole ? "CLIP DAMAGED" : "MOVIE DAMAGED");
    SETA(g_st, OFF);
    return NULL;
}

/* ---- the start ---- */
static int g_way;                                             /* 1 = keys, sound and screen can be had; -1 = not */
const char *xrr_movie_why(void)
{
    if (!xrr_mods_on() || !xrr_cfg_on("movies", 0)) return "Movies is off";
    if (g_way < 0 || xrr_fell(GUEST.name)) return "Movies cannot start: the log says why";
    if (rrp_computer_mode() == 1) return "A computer controls the player now";
    if (xrr_practice_on && xrr_practice_on()) return "Beatmatching is on: end it first";
    if (xrr_deck4_on && xrr_deck4_on()) return "Not with 4 decks: switch Deck 4 off first";
    if (xrr_xd_in_use && xrr_xd_in_use()) return "Deck 3 or 4 is in use: switch it off first";
    return music(1) ? "Stop all decks first" : NULL;
}
const char *xrr_movie_why_it(int i)
{
    const char *why = xrr_movie_bad(i); uint32_t whole = i >= 0 && i < xrr_movie_count() ? movie_list_of[i].whole : 0; int left;
    if (why || (why = xrr_movie_why()) || !whole) return why;
    left = xd_mem_left_mb ? xd_mem_left_mb() : -1;           /* as ring_open asks once more: this one is said while the list is still there */
    return left >= 0 && left < LEAVE_MB + (int)(whole >> 20) + 2 ? "Not enough free memory for this film" : NULL;
}
int xrr_movie_start(int i)
{
    if (i < 0 || i >= xrr_movie_count() || xrr_movie_why_it(i) || runs()) return -1;
    look_decks(); SETA(g_ask, i + 1);
    return 0;
}
static void refused(const char *why) { xrr_log("MOVIE_REFUSED %s", why); xrr_say("NO MOVIE"); }
void movie_play_poll(void)
{
    pthread_t th; pthread_attr_t at; int film = GETA(g_ask) - 1; const char *why;
    if (runs() && !xrr_cfg_on("movies", 0)) ends("Movies is off");
    if (film < 0 || runs() || GETA(g_up)) return;            /* the last one is still being put away: the next look */
    SETA(g_ask, 0);
    if (!g_way) {
        g_way = xrr_onkey_install() || xrr_onkey_claim(movie_key) ? -1 : xrr_master_install() || xrr_master_set_mix(XRR_MASTER_MOVIE, mix) ? -2 : xrr_cdjview_ready() ? -3 : 1;
        if (g_way < 0) { why = g_way == -1 ? "the keys cannot be borrowed" : g_way == -2 ? "there is no way into the sound" : "there is no way to the whole screen"; refused(why); return; }
    }
    if (g_way < 0) { refused("as before"); return; }
    if ((why = xrr_movie_why())) { refused(why); return; }
    SETA(g_end, NULL); SETA(g_bad, NULL); SETA(g_film, film); SETA(g_state, MB_PLAYS); SETA(g_stands, 0); SETA(g_cue, 0); SETA(g_set, -SET_MS); look_decks(); SETA(g_gone, 0); SETA(g_quit, 0); SETA(g_open, 0); SETA(g_drawn, 0);
    long now = xrr_now_ms(); SETA(g_lives, now); SETA(g_told, now); CV_SET(g_voice.dry, 0);
    SETA(g_st, RUN);
    xrr_log("MOVIE %s %d from %u s", KIND(&movie_list_of[film]), film + 1, (unsigned)(GETA(movie_list_of[film].place) / CLIP_RATE));
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, film_thread, NULL)) { SETA(g_st, OFF); refused("no thread for it"); }
    pthread_attr_destroy(&at);
}
