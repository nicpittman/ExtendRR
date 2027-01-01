/* stempage.c -- ExtendRR: the STEMS page: when it is there, what is on it, the knob and BACK (see stempage.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * BEAT LOOP opens it (stemctl.c), with stems_page = off only the pads change. It lies under both decks in little, as the FX page, the sampler
 * and the Groovebox (../../ui/dock.h). For a song without stems it opens as well and says so; those pads stay the player's.
 *   TURN              chooses one of the moves below the tiles; while a pad is held: the level of that part
 *   PUSH              does it: NO VOICE, VOICE ONLY, DRUMS ONLY for a deck, again = all back; SWAP DRUMS: with the next bar; SONGS: the song
 *                     list with only the songs that have stems. Chosen already when the page opens for a song without stems
 *   BACK              closes it, with SHIFT too, and the pads are the player's at once. What is off stays off: BACK never changes the music
 *   TRACK MARK        hides it and brings it back (platform/panels.c). The pads stay stems meanwhile, and a thin line says so
 *   a pad mode key    gives that deck its own pads back. The last one closes the page
 * A new song leaves the page where it is and gives its pads back (stemctl.c), as with the sampler.
 *
 * SWAP DRUMS: the deck with drums loses them and the other one gets its own, with the next bar of the MASTER. Both need stems whose timing is checked, both
 * play, and SYNC is on, else there is no common bar. Nothing is guessed: one deck's drums must be off already.
 *
 * Threads: key thread (the knob, BACK), stemctl.c's control thread (stp_tick), the menu's thread draws. Nothing here is near the sound.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/panel.h"
#include "../../platform/stockui.h"
#include "../../ui/dock.h"
#include "../../ask/view.h"
#include "../../ask/dc_sign.h"
#include "../../ask/menu.h"
#include "stempage.h"
#include "stmdeck.h"
#include "../decks/decks.h"
#include "../../ask/beatgrid.h"
#include "../../ask/busy.h"
#include "../browse/browse.h"

XRR_MAY_LACK(xd_get);
XRR_MAY_LACK(xrr_samples_pads);       /* ../samples/samples.h */
XRR_MAY_LACK(xrr_groove_pads);        /* ../groove/groove.h */
XRR_MAY_LACK(xrr_browse_track);      /* ../browse/browse.h */
XRR_MAY_LACK(xrr_panel_add);
XRR_MAY_LACK(xrr_panel_alone);
XRR_MAY_LACK(xrr_panel_hint);
XRR_MAY_LACK(xrr_brw_stem_songs);      /* ../browse/browse.h */
XRR_MAY_LACK(xrr_menu_stem_songs);     /* ask/menu.h */
XRR_MAY_LACK(smp_beat_ok);             /* ../samples/smp_beat.c */
XRR_MAY_LACK(smp_next_bar);

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_SEQ_CST)
#define LOOK_US   30000                                   /* while it is there */
#define SWAP_US   5000                                    /* while a bar is waited for */
#define SWAP_LEAD (44100 * 20 / 1000)                     /* so much before the bar: a look late is not after its first beat */
#define SAY_MS    3500
enum { AWAY, SHOWN, HIDDEN };
static int g_page, g_cur = -1, g_swap, g_songs = -1, g_first, g_map[2]; /* first: it opened for a song without stems */
static const char *g_say; static long g_said;
static uint16_t g_px[DOCK_W * DOCK_H];
static struct stp_face g_face; static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;      /* the menu's thread copies it before it draws */
static struct stp_face g_draws;
static void copy_face(void) { pthread_mutex_lock(&g_mx); g_draws = g_face; pthread_mutex_unlock(&g_mx); }
static void r_page(void) { copy_face(); stp_draw_page(g_px, &g_draws); }
static void r_line(void) { copy_face(); stp_draw_line(g_px, &g_draws); }
static const rrp_view BOX = { DOCK_W, DOCK_H, DOCK_X, DOCK_Y, 255, g_px, r_page, "stems page", 1 }, LINE = { DOCK_W, STP_LINE_H, DOCK_X, 480 - STP_LINE_H, 255, g_px, r_line, "stems line", 1 };

static int lent(void) { return xrr_cdjview_lent && xrr_cdjview_lent(); }
static int wanted(void) { return xrr_cfg_on("stems", 0) && xrr_cfg_on("stems_page", 1); }
static int room(void) { return xrr_cdjview_shows_any() || (rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere()); }      /* over the decks, never over the player's own song list */
static int stems_on(int d) { int on = 0, by; unsigned muted; sct_state(d, &on, &muted, &by); return on; }
static int four(void) { return stm4_on(); }
static int side_map(int side) { return four() ? deck_side_logical(side) : side; }
static int shown_deck(int d) { return d >= 0 && d < 2 ? side_map(d) : d; }
static int any_on(void) { for (int d = 0; d < STM_DECKS; d++) if (stems_on(d)) return 1; return 0; }
int xrr_stems_pads(int d)
{
    if (d < 0 || d >= STM_DECKS || !stems_on(d)) return 0;
    if (d < STM_STOCK_DECKS && !four() && deck_lent(d)) return 0;
    if (xrr_samples_pads && xrr_samples_pads(d)) return 0;
    if (xrr_groove_pads && xrr_groove_pads(d)) return 0;
    return 1;
}
int xrr_stems_docks(void) { return GET(g_page) == SHOWN && room() && !xrr_page_open() && (!xrr_box_up() || xrr_box_is(&BOX)); }
static int mine(void) { return GET(g_page) == SHOWN && xrr_box_up() && xrr_box_is(&BOX) && !xrr_page_open() && !lent(); }
static void say(const char *t) { __atomic_store_n(&g_said, xrr_now_ms(), __ATOMIC_RELAXED); __atomic_store_n(&g_say, t, __ATOMIC_RELEASE); sct_wake(); }

/* ---- comes and goes ---- */
static int up(void) { int p = GET(g_page); return !wanted() ? -1 : p == SHOWN ? !xrr_page_open() : p == HIDDEN || any_on() ? 0 : -1; }
static void hide(void) { if (GET(g_page) == SHOWN) { SET(g_cur, -1); SET(g_page, HIDDEN); sct_wake(); } }
static void show(void)
{
    if (!wanted() || lent() || GET(g_page) == SHOWN) return;
    SET(g_cur, -1); __atomic_store_n(&g_say, NULL, __ATOMIC_RELEASE); SET(g_page, SHOWN); sct_wake();
}
static const struct xrr_panel PANEL = { "Stems", up, hide, show };
static void away(const char *why)
{
    int was = __atomic_exchange_n(&g_page, AWAY, __ATOMIC_SEQ_CST);
    SET(g_cur, -1);
    if (was != AWAY) xrr_log("STEMS_PAGE closed (%s)", why);
    sct_wake();
}
static void close_all(const char *why) { for (int d = 0; d < STM_DECKS; d++) sct_leave(d, why); away(why); }
int stp_opens(int d, int pads)
{
    if (!wanted() || lent() || rrp_computer_mode() == 1) return 0;
    if (!pads && mine()) { close_all("BEAT LOOP held again"); return 1; }
    if (mine()) return 1;                                 /* the other deck's pads come to it */
    if (xrr_panel_alone) xrr_panel_alone(&PANEL, d);      /* the others go off the screen: they share the place */
    SET(g_page, AWAY); show(); SET(g_first, !pads);
    xrr_log("STEMS_PAGE open, deck %d%s", d + 1, pads ? "" : ": no stems for this song");
    return 1;
}
void stp_pads_gone(void) { if (!any_on()) away("a pad mode key"); }

/* ---- the moves ---- */
const char *const STP_MOVE[STP_FIND + 1] = { "NO VOICE", "VOICE ONLY", "DRUMS ONLY", "SWAP DRUMS", "SONGS" };
static int drums(int d) { struct sct_part p; int on, by; unsigned muted; sct_state(d, &on, &muted, &by); sct_part(d, SCP_DRUMS, &p); return by || !p.off; }
static int swap_can(int bars)                             /* bars: also ask the player where the next one is */
{
    struct rrp_status st; struct rrp_transport t; uint32_t seen; int sync = 0;
    if (!sct_heard(0) || !sct_heard(1)) return STP_NEEDS_STEMS;
    for (int d = 0; d < 2; d++) { if (rrp_deck_transport(d, &t, &seen) || !t.playing || rrp_deck_status(d, &st)) return STP_NEEDS_SYNC; sync |= st.sync; }
    if (!sync) return STP_NEEDS_SYNC;
    if (drums(0) == drums(1)) return STP_NEEDS_ONE;
    return smp_next_bar && (!bars || smp_next_bar() >= 0) ? STP_CAN : STP_NO_BARS;
}
static const char *const WHY_NOT[] = { [STP_NEEDS_STEMS] = "SWAP DRUMS needs stems on both decks, with their timing checked", [STP_NEEDS_SYNC] = "SWAP DRUMS needs both decks playing, with SYNC on",
    [STP_NEEDS_ONE] = "SWAP DRUMS: first switch DRUMS off on one of the decks", [STP_NO_BARS] = "SWAP DRUMS: this song has no beat grid" };
static void move(int at)
{
    static const unsigned PARTS[STP_SWAP] = { 1u << SCP_MELODY | 1u << SCP_DRUMS, 1u << SCP_VOICE, 1u << SCP_DRUMS };
    int d = shown_deck(STP_SIDE(at)), can;
    if (at == STP_FIND) {
        const int n = GET(g_songs);
        if (!n) say("No songs with stems on the sticks. OverCue makes them on a computer");
        else if (n < 0 || !xrr_menu_stem_songs || !xrr_menu_stem_songs()) say("Set Song list to EXTENDRR first: MENU > Browse and songs > Song list");
        return;
    }
    if (at == STP_SWAP) {
        if (GET(g_swap)) { SET(g_swap, 0); say("SWAP DRUMS: not now"); return; }
        if ((can = swap_can(1)) != STP_CAN) { say(WHY_NOT[can]); return; }
        SET(g_swap, 1); sct_wake(); return;
    }
    if (sct_why_now(d) != SCW_THERE) { char no[64]; snprintf(no, sizeof no, "No stems for the song on deck %d", d + 1); say(no); return; }
    sct_only(d, PARTS[STP_KIND(at)], STP_MOVE[STP_KIND(at)]);
}
/* control thread, every 5 ms: the bar is here, or as good as here */
static void swap_look(void)
{
    static int32_t was = -1; int can; int32_t n;
    if (!GET(g_swap)) { was = -1; return; }
    if ((can = swap_can(1)) != STP_CAN) { SET(g_swap, 0); was = -1; say(WHY_NOT[can]); return; }
    if ((n = smp_next_bar()) < 0) return;                  /* gone since the question: the next look says why */
    int now = n <= SWAP_LEAD || (was >= 0 && n > was + 11025);      /* or it has gone by: the bar after it is a long way off */
    was = n;
    if (!now || !__atomic_exchange_n(&g_swap, 0, __ATOMIC_SEQ_CST)) return;
    was = -1;
    int first = drums(0);
    sct_drums(0, !first, "SWAP DRUMS"); sct_drums(1, first, "SWAP DRUMS");
}

/* ---- key thread ---- */
static void turn(int by)
{
    int at = GET(g_cur);
    for (int d = 0; d < STM_DECKS; d++) if (xrr_stems_pads(d) && sct_turn(d, by)) return;
    if (at < 0) at = xrr_stems_pads(shown_deck(1)) && !xrr_stems_pads(shown_deck(0)) ? STP_FIND + 1 : 0; else at += by;       /* the first step only shows what there is */
    SET(g_cur, at < 0 ? 0 : at >= STP_MOVES ? STP_MOVES - 1 : at); sct_wake();
}
static long g_backed = -1000;                             /* when BACK was ours: the views may be asked before or after us */
int xrr_stems_back(void) { return xrr_now_ms() - GET(g_backed) < 50 || mine(); }
static int page_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], back, knob;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (id != RRP_KEY_BACK && id != RRP_KEY_KNOB) return 0;
    int ours = mine(), shifted = shift[1] || shift[2];
    if (id == RRP_KEY_BACK) {
        int take = op == RRP_OP_DOWN && ours;
        if (take) { SET(g_backed, xrr_now_ms()); close_all(shifted ? "SHIFT + BACK" : "BACK"); }
        return rrp_press(&back, op, take);
    }
    if (op == RRP_OP_TURN) { if (!ours || shifted) return 0; turn(*(const int32_t *)(b + 12)); return 1; }
    int take = op == RRP_OP_DOWN && ours && !shifted, at = GET(g_cur);
    if (take && at >= 0) move(at); else if (take) turn(0);
    return rrp_press(&knob, op, take);
}

/* ---- control thread ---- */
static void song(int d, char *out)
{
    static struct { uint32_t id, st; int kind, found; long at; char name[STP_SONG]; } was[STM_DECKS];
    uint32_t st = 0, id = 0; int kind = 0; long now = xrr_now_ms(); char t[160] = "", a[160], *end; const char *from;
    if (d >= STM_STOCK_DECKS) {
        struct xd_info xi;
        if (!xd_get || xd_get(d - STM_STOCK_DECKS, &xi)) { out[0] = 0; return; }
        id = xi.id; kind = xi.kind; st = xi.state >= XD_LOADING && xi.state <= XD_ENDED ? 18 : 0;
        if (st != was[d].st || id != was[d].id || kind != was[d].kind) { was[d].st = st; was[d].id = id; was[d].kind = kind; was[d].found = 0; was[d].name[0] = 0; }
        snprintf(was[d].name, sizeof was[d].name, "%.*s", STP_SONG - 1, xi.title);
        memcpy(out, was[d].name, STP_SONG); return;
    }
    if (rrp_deck_rec(d, &st, &kind, &id)) st = 0;
    if (st != was[d].st || id != was[d].id || kind != was[d].kind) { was[d].st = st; was[d].id = id; was[d].kind = kind; was[d].found = 0; was[d].at = now - 1000; was[d].name[0] = 0; }
    if (st == RRP_DECK_LOADED && !was[d].found && now - was[d].at >= 500) {
        was[d].at = now; was[d].found = xrr_browse_track && !xrr_browse_track(kind, id, t, a, sizeof t);
        if (!was[d].found && !rrp_deck_path(d, t, sizeof t)) {          /* no list of songs: the name of its file */
            from = strrchr(t, '/'); from = from ? from + 1 : t; end = strrchr(from, '.'); if (end) *end = 0;
            memmove(t, from, strlen(from) + 1);
        }
        snprintf(was[d].name, sizeof was[d].name, "%.*s", STP_SONG - 1, t);
    }
    memcpy(out, was[d].name, STP_SONG);
}
static void look(struct stp_face *f, long now)
{
    const char *t = __atomic_load_n(&g_say, __ATOMIC_ACQUIRE); struct rrp_transport tr; uint32_t seen; struct sct_part p; int on, by; unsigned muted;
    memset(f, 0, sizeof *f);
    for (int s = 0; s < 2; s++) {
        const int d = shown_deck(s); g_map[s] = d;
        struct stp_deck *k = &f->d[s]; k->number = (uint8_t)(d + 1);
        k->why = (uint8_t)sct_why_now(d); k->heard = sct_heard(d) != 0;
        if (d < STM_STOCK_DECKS) k->plays = !rrp_deck_transport(d, &tr, &seen) && tr.playing;
        else { struct xd_info xi; k->plays = xd_get && !xd_get(d - STM_STOCK_DECKS, &xi) && xi.state == XD_PLAYING; }
        k->pads = xrr_stems_pads(d) != 0; k->other = d < STM_STOCK_DECKS && deck_lent(d) ? 3 + d : 0;
        sct_state(d, &on, &muted, &by); k->bypass = by != 0; k->all = sct_all_on(d) != 0; k->held = k->pads ? (uint8_t)sct_held(d) : 0; k->only = (uint8_t)sct_plays_only(d);
        for (int i = 0; i < SCP_PARTS; i++) { sct_part(d, i, &p); k->part[i].off = p.off != 0; k->part[i].level = (uint8_t)p.level; }
        k->colour = xrr_deck_color(d); song(d, k->song);
    }
    static long asked = -5000; if (now - asked >= 1000 || GET(g_first) == 1) { asked = now; SET(g_songs, xrr_brw_stem_songs ? xrr_brw_stem_songs() : -1); }
    if (__atomic_exchange_n(&g_first, 0, __ATOMIC_SEQ_CST) && GET(g_songs) > 0 && GET(g_cur) < 0) SET(g_cur, STP_FIND);
    f->songs = GET(g_songs); f->cur = (int8_t)GET(g_cur); f->swap = (uint8_t)swap_can(0); f->waits = GET(g_swap) != 0;
    if (t && now - __atomic_load_n(&g_said, __ATOMIC_RELAXED) < SAY_MS) snprintf(f->say, sizeof f->say, "%s", t);
    snprintf(f->hide, sizeof f->hide, "%s", !xrr_panel_hint ? "" : xrr_panel_hint(GET(g_page) == SHOWN));
}
int stp_tick(long now)
{
    static const rrp_view *was; static unsigned n; struct stp_face f; int p = GET(g_page), changed = 0;
    if (p == AWAY && !was && !GET(g_swap)) return 0;
    swap_look();
    if (p != AWAY && (!xrr_mods_on() || !wanted())) { close_all("switched off"); p = AWAY; }
    if (p != AWAY && (lent() || (n++ % 32 == 0 && rrp_computer_mode() == 1))) { close_all("the screen or the decks are somebody else's"); p = AWAY; }
    if (p == HIDDEN && !any_on()) { away("hidden, and the pads are the player's again"); p = AWAY; }
    const rrp_view *to = p == AWAY || !room() ? NULL : p == SHOWN ? &BOX : &LINE;
    if (was && to != was) {
        if (was == &BOX && xrr_box_is(&BOX)) xrr_box(NULL, 0);
        if (was == &LINE && xrr_note_mine(&LINE)) xrr_note(NULL, 0);
    }
    if (to) {
        look(&f, now);
        pthread_mutex_lock(&g_mx); changed = to != was || memcmp(&f, &g_face, sizeof f) != 0; g_face = f; pthread_mutex_unlock(&g_mx);
        if (to == &BOX) xrr_box(&BOX, changed); else xrr_note(&LINE, changed);
    }
    was = to;
    return GET(g_swap) ? SWAP_US : p == AWAY ? 0 : LOOK_US;
}
void stp_start(void)
{
    if (xrr_onkey_claim(page_key)) { xrr_log("STEMS_PAGE no place before the other mods' keys: the pads work, the knob and BACK do not"); return; }
    if (smp_beat_ok) smp_beat_ok();
    if (xrr_panel_add && xrr_panel_add(&PANEL)) xrr_log("STEMS_PAGE no place among the panels: BACK closes it");
}
