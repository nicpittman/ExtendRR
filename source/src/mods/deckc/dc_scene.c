/* dc_scene.c -- ExtendRR, deck C: CDJ View with deck 3 in it, in each of its layouts.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * CDJ View asks with every picture (xrr_deck3_draw, one line in cdjview.c). With deck 3 off the answer is no, and CDJ View draws what it
 * always does. With it on there are three decks, also while the third is empty. The picture is dc_three.c; here is what it is told.
 *
 * CDJ View's thread, which only gets time that is left over. So it never holds deck C's lock, for which the keys would wait: deck C's
 * thread puts down what is to be seen (dc_show.c), and the place in the song is read without a lock. The song's beats and waveform stay
 * where they are while they are drawn (dc_song_pin), without a lock.
 */
#include <string.h>
#include "deckc_int.h"
#include "dc_board.h"
#include "dc_box.h"
#include "dc_three.h"
#include "dc_vj.h"
#include "../../platform/decks.h"
#include "../cdjview/cdjview_zoom.h"
#include "../cdjview/cdjview.h"
#include "../cdjview/cdjfeed.h"

XRR_MAY_LACK(xrr_cdjview_smooth); XRR_MAY_LACK(cdjv_us);      /* ../cdjview/cdjview.h: Smooth waveform */
XRR_MAY_LACK(cdjv_zoom_third);        /* ../cdjview/cdjview_zoom.h: its bar in the scale of the other two */

#define SHOWN_MS 400                     /* CDJ View draws at least twice in it */

static volatile long g_drawn;            /* when; 0 = it is not on the screen */
int xrr_deck3_shown(void) { long at = g_drawn; return at && xrr_now_ms() - at < SHOWN_MS; }

static void now_of(const struct cdjv_state *s, struct dc_seen *e)          /* the three as they are this moment */
{
    int32_t pos;
    for (int d = 0; d < 2; d++) {
        struct rrp_mix m; board_real(&e->desk.d[d], d, &s->deck[d], rrp_deck_mix(d, &m) ? -1 : m.fader, dc_room_cue(d));
        board_clock(&e->desk.d[d], &s->deck[d], s->show_elapsed >> d & 1);
    }
    for (int x = 0; x < DC_OURS; x++) {
        struct cdjv_deck *const k = x ? &e->k4 : &e->k; if (x && e->desk.decks < 4) break;
        if (k->playing && xd_where(x, &pos) && pos >= 0) { k->pos_smp = (uint32_t)pos; k->elapsed_ms = (uint32_t)((uint64_t)(uint32_t)pos * 10 / 441); }       /* the place is this moment's */
        board_clock(&e->desk.d[2 + x], k, s->show_elapsed >> x & 1);          /* the deck of the left side as deck 1, the right one's as deck 2 */
    }
    board_keys(&e->desk);
    board_back(&e->desk); board_rest(&e->desk);
}
int xrr_deck3_draw(const struct cdjv_state *s, struct cdjv_canvas *c)
{
    static struct dc_seen e; static struct cdjv_deck songs[DESK_MOST - 2] = { [1] = { .third = 2 } }; static int mine; int n, big;          /* the second is deck 4's: empty until there is one */
    if (xrr_deckc_shows() < 3) {
        if (mine) { mine = 0; g_drawn = 0; memset(c->priv, 0, sizeof c->priv); }
        return -1;
    }
    if (!dc_seen_get(&e)) {
        if (mine) { mine = 0; g_drawn = 0; memset(c->priv, 0, sizeof c->priv); }          /* the other painter begins anew */
        return -1;
    }
    /* "Show me how" lies over all of it: nothing to draw. The mixer is a small panel, the picture goes on above it. But a new picture is drawn once even then. It is black, and in test15 it stayed
     * so for 50 seconds, because the page that was meant to lie over it was itself hidden by a test's box */
    if (mine && DS.page == DC_PAGE_TEACH) {
        uint32_t drawn;
        memcpy(&drawn, c->priv, sizeof drawn);
        if (drawn) { g_drawn = 0; return 0; }
    }
    now_of(s, &e);
    if (xrr_cdjview_smooth && cdjv_us) for (int x = 0; x < DC_OURS; x++) xrr_cdjview_smooth(2 + x, x ? &e.k4 : &e.k, cdjv_us());
    big = e.desk.decks > 3 && e.desk.side && desk_in_hand(&e.desk) ? desk_in_hand(&e.desk) - 1 : e.desk.d[2].hand ? 2 : s->show & 1;               /* SINGLE: the deck in hand is the large one */
    if (!mine) memset(c->priv, 0, sizeof c->priv);
    mine = 1;
    dc_song_pin(0, &e.k); dc_song_pin(1, &e.k4);
    e.k4.third = 2; if (cdjv_zoom_third) { cdjv_zoom_third(s, &e.k); cdjv_zoom_third(s, &e.k4); }
    songs[0] = e.k; songs[1] = e.k4;
    n = three_draw(s, songs, &e.desk, big, c);
    dc_song_unpin();
    g_drawn = xrr_now_ms();
    return n;
}

/* ---- VJ View (../visual/visual.c), on the same thread: the song for its picture and its strip, then what is said on that ---- */
static struct dc_seen g_vj; static struct vj_seen g_said; static int g_vj_mine;
/* The decks after deck 2, each as CDJ View knows a deck and with what the room gets of it. -> how many: 0 = deck 3 is off, now one, `room` at most. Their
 * waveforms and beats stay where they are until _done. line: rows the help wants under the strip */
int xrr_deck3_vj(const struct cdjv_state *s, const struct cdjv_deck **extra, int room, int *line)
{
    struct cdjv_deck *k = &g_vj.k; const struct desk_deck *d = &g_vj.desk.d[2]; uint8_t *const to[3] = { &k->high, &k->mid, &k->low };
    *line = 0;
    if (room < 1 || xrr_deckc_shows() < 3 || !dc_seen_get(&g_vj)) { g_said.begun = 0; g_vj_mine = 0; return 0; }
    if (!g_vj_mine) memset(&g_said, 0, sizeof g_said);
    g_vj_mine = 1;
    now_of(s, &g_vj); dc_song_pin(0, k);
    k->have |= CDJV_MIX; k->level = d->level <= 0 ? 0 : (uint32_t)d->level * 256 / 1000;
    for (int e = 0; e < 3; e++) { int at = d->eq[e].there ? d->eq[e].now : 500; *to[e] = (uint8_t)(at <= 0 ? 0 : at >= 1000 ? 255 : at * 255 / 1000 + (at == 500)); }          /* 128 = the middle */
    k->title = d->title; k->artist = d->artist; k->loading = d->state == DS_LOADS;
    if (!g_vj.is) k->have &= ~(uint32_t)(CDJV_TITLE | CDJV_ARTIST);
    const int n = xrr_deckc_shows() < 4 ? 1 : 2;
    if (n > 1) { dc_song_pin(1, &g_vj.k4); extra[1] = &g_vj.k4; }
    *line = vj_look(&g_said, &g_vj.desk, xrr_deckc_shows(), xrr_now_ms());
    extra[0] = k;
    return n;
}
void xrr_deck3_vj_done(uint16_t *px, int line)          /* px: the picture, with the strip on it; NULL: there is none */
{
    dc_song_unpin();
    if (px) { vj_strip_draw(px, &g_vj.desk, xrr_deckc_shows(), &g_said, line, xrr_now_ms()); g_drawn = xrr_now_ms(); }
}
