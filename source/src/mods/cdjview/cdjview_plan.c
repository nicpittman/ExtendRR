/* cdjview_plan.c -- ExtendRR: CDJ View, a mark where Automix is going to do something: on the song that plays, where the mix begins
 * (MIX, CUT, START), on the next one, where it comes in (IN).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It looks like a cue and can not be taken for one of the player's: a dashed white line with a hollow flag, where a hot cue has a
 * whole line and a full box in its colour. It is only drawn: nothing is written to the song or the stick. It comes from
 * xrr_automix_mark() with every picture, so it moves and goes with the plan. The rest of the view has one line for each call here:
 * the feed (cdjview.c), a place in both waveforms (lane_resolve, over_resolve), and four drawings.
 */
#include <string.h>
#include "cdjview_int.h"
#include "../../core/xrr.h"
#include "../automix/automix.h"

XRR_MAY_LACK(xrr_automix_mark);       /* ../automix/automix.h */

void cdjv_plan_feed(struct cdjv_state *s)
{
    for (int d = 0; d < 2; d++) {
        struct cdjv_deck *k = &s->deck[d]; uint32_t ms = 0; const char *w = "";
        k->plan[0] = 0;
        if (!xrr_automix_mark || !k->loaded || k->hide || !xrr_automix_mark(d, &ms, &w)) continue;
        k->plan_smp = (uint32_t)((uint64_t)ms * 441 / 10); copy_text(k->plan, sizeof k->plan, w, 8);
    }
}
void plan_place(const struct cdjv_deck *k, int64_t x, int w, struct plan_mark *o)      /* x: its column, w: how many there are */
{
    if (!k->plan[0] || x < -40 || x >= w) return;
    o->x = (int16_t)x; memcpy(o->t, k->plan, sizeof o->t);
}
static void flag(struct cv *v, int x, int y, int w, int h, const char *t, int font) { cv_rect(v, x - 1, y - 1, w + 2, h + 2, T_BG); cv_frame(v, x, y, w, h, T_TEXT); cv_text_mid(v, x, y, w, h, t, font, T_TEXT); }
static void line(struct cv *v, int x, int y0, int y1)                 /* dark on both sides, so that it stands clear of the waveform */
{
    cv_rect(v, x - 1, y0, 4, y1 - y0, T_BG);
    for (int y = y0; y < y1; y += 9) cv_rect(v, x, y, 2, y1 - y < 6 ? y1 - y : 6, T_TEXT);
}
void plan_lane(struct cv *v, const struct lane_geom *g, const struct plan_mark *m)
{
    int top = lane_top(g), foot = top + g->h - LANE_RAIL, x = g->x + m->x, h = cv_text_h(T_S) + 8, w = cv_text_w(m->t, T_S) + 12;
    if (!m->t[0]) return;
    if (lane_goes(g)) line(v, x, top, foot);
    if (!g->thin && lane_stands(g)) flag(v, x, g->meet > 0 ? foot - g->gut - h - 2 : top + g->gut + 2, w, h, m->t, T_S);             /* the sections' names are at the other edge */
}
void plan_over(struct cv *v, const struct cdjv_rect *r, int top, int h, const struct plan_mark *m)              /* the whole song; its peaks: rows top .. top + h - 1 */
{
    int w = cv_text_w(m->t, T_CHIP) + 8, fh = cv_text_h(T_CHIP) + 6, x = r->x + m->x;
    if (!m->t[0]) return;
    line(v, x, top, top + h);
    flag(v, m->x + w > r->w ? x + 2 - w : x, top + 1, w, fh, m->t, T_CHIP);
}
void plan_upright(struct cv *v, int x, int w, int y, int side, int top, const struct plan_mark *m, int how)       /* the waveform goes up: columns x .. x + w - 1, its line in row y; side: the outer one */
{
    const int small = how & PLAN_SMALL; int font = small ? T_CHIP : T_S, fw = cv_text_w(m->t, font) + (small ? 8 : 12), h = cv_text_h(font) + (small ? 6 : 8);
    if (!m->t[0]) return;
    if (!(how & PLAN_FLAG)) cv_rect(v, x, y - 1, w, 4, T_BG);
    for (int i = 0; i < w && !(how & PLAN_FLAG); i += 9) cv_rect(v, x + i, y, w - i < 6 ? w - i : 6, 2, T_TEXT);
    if (!(how & PLAN_LINE)) flag(v, side < 0 ? x + w - fw : x, y - h + 2 < top ? y : y - h + 2, fw, h, m->t, font);          /* on the inner side: the sections' names are on the outer one */
}
