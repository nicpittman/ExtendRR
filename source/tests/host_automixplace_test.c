/* host_automixplace_test.c -- ExtendRR: AUTOMIX's window lies over nothing that has to be read, on every screen. Each place of
 * automix_place.h against the very rectangles CDJ View lays out (cdjview_draw.c, cdjview_classic.c), with every extra on and off,
 * and against where the player's own screen has its parts.
 *
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "../src/mods/cdjview/cdjview_draw.c"
#include "../src/mods/automix/automix_place.h"
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
void xrr_log(const char *f, ...) { (void)f; }
int classic_rects(int layout, int i, int extra, struct cdjv_rect o[10]);        /* automixplace_classic.c */
static int fails, checks, looked;
#define CHECK(c, ...) do { int ok_ = (c); checks++; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); puts(""); if (!ok_) fails++; } while (0)
static int over(const rrp_rect *w, const struct cdjv_rect *r, const char *what, int extra)
{
    looked += r->w > 0;
    if (r->w <= 0 || r->h <= 0 || r->x >= w->x + w->w || r->x + r->w <= w->x || r->y >= w->y + w->h || r->y + r->h <= w->y) return 0;
    printf("INFO over %s: %d %d %d %d (extras 0x%x)\n", what, r->x, r->y, r->w, r->h, extra); return 1;
}
/* what is read of a deck, but for the waveforms */
static int over_pane(const rrp_rect *w, const struct pane *p, int e)
{
    return over(w, &p->num, "a deck's number", e) + over(w, &p->head, "a title", e) + over(w, &p->time, "a time", e) + over(w, &p->tempo, "a tempo", e) + over(w, &p->bpm, "a BPM", e)
         + over(w, &p->key, "a key", e) + over(w, &p->over, "a whole song", e) + over(w, &p->ahead, "the next 64 bars", e) + over(w, &p->left, "the bars left", e);
}
/* a zoomed waveform: its playhead is free, with 8 columns beside it, and in every column enough of one half to read what comes */
static int over_lane(const rrp_rect *w, const struct cdjv_rect *r, int up, int e)
{
    int bad = 0; if (r->w <= 0) return 0;
    int head = up ? r->y + r->h - 1 - (r->h - 1) * 84 / 256 : r->x + (r->w - 1) * 84 / 256;
    struct cdjv_rect line = up ? (struct cdjv_rect){ r->x, (int16_t)(head - 2), r->w, 5 } : (struct cdjv_rect){ (int16_t)(head - 8), r->y, 17, r->h };
    bad += over(w, &line, "a playhead", e);
    if (up) { struct cdjv_rect next = { r->x, r->y, r->w, (int16_t)(head - r->y) }; return bad + over(w, &next, "what comes", e); }
    int top = r->y > w->y ? r->y : w->y, end = r->y + r->h < w->y + w->h ? r->y + r->h : w->y + w->h, above = end > top ? top - r->y : r->h, below = end > top ? r->y + r->h - end : 0, free_ = above > below ? above : below;
    looked++; if (free_ < (r->h > 80 ? 40 : r->h / 2)) { printf("INFO only %d of a waveform's %d rows are free (extras 0x%x)\n", free_, r->h, e); bad++; }
    return bad;
}
int main(void)
{
    static const struct { int mode, layout; const char *name; } V[] = { { 1, CDJV_DOUBLE, "DOUBLE" }, { 2, CDJV_SINGLE, "SINGLE" }, { 4, CDJV_STACKED, "STACKED" }, { 5, CDJV_VERTICAL, "VERTICAL" } };
    static struct cdjv_state s; s.playhead_q8 = 84;
    for (int v = 0; v < 4; v++) for (int classic = 0; classic < 2; classic++) {
        int bad = 0, ring = 0, none = 0;
        for (int e = 0; e < 256; e++) {
            if (!(e & CDJV_X_CLASSIC) != !classic) continue;
            struct layout l; s.layout = V[v].layout; s.extra = (uint8_t)e; if ((int)s.extra != e) continue;
            for (int show = 0; show < 2; show++) {
                int id = am_place(V[v].mode, 0, 1, classic, e & CDJV_X_METER); const rrp_rect *w = &AM_PLACE[id]; s.show = (uint8_t)show; make_layout(&s, &l);
                if (id == AMP_CLASSIC_OVER) { none++; continue; }
                bad += over(w, &l.other, "the other deck's box", e) + over(w, &l.foot, "the last line", e);
                for (int i = 0; i < l.panes; i++) {
                    if (!classic) { bad += over_pane(w, &l.p[i], e) + over_lane(w, &l.p[i].lane[0], l.up, e); if (l.p[i].lane[1].w) bad += over_lane(w, &l.p[i].lane[1], l.up, e); continue; }
                    static const char *const WHAT[] = { "a deck's number", "a title", "a time", "a tempo", "a BPM", "a whole song", "a key", "the other deck's box" };
                    struct cdjv_rect p[10]; int up = classic_rects(s.layout, i, e, p); const struct cdjv_rect *r = &p[8];
                    for (int k = 0; k < 8; k++) bad += over(w, &p[k], WHAT[k], e);
                    if (V[v].layout != CDJV_SINGLE) bad += over(w, r, "a ring", e); else ring += w->x >= r->x && w->y >= r->y && w->x + w->w <= r->x + r->w && w->y + w->h <= r->y + r->h;
                    if (up && p[9].w) { struct cdjv_rect now = { p[9].x, (int16_t)(p[9].y + p[9].h * 2 / 3 - 2), p[9].w, 6 }; bad += over(w, &now, "the white line", e); }
                }
            }
        }
        CHECK(!bad && (!classic || V[v].layout != CDJV_SINGLE || ring), "P1 %s%s: over nothing that is read%s", V[v].name, classic ? ", large digits" : "", none ? none > 300 ? "; no room at all, so it never comes by itself" : "; without the phase meter there is no room, so there it never comes by itself" : "");
    }
    struct layout l; int bad = 0;
    for (int e = 0; e < 256; e++) { if (e & CDJV_X_CLASSIC) continue; s.layout = CDJV_DJ; s.extra = (uint8_t)e; make_layout(&s, &l); const rrp_rect *w = &AM_PLACE[am_place(3, 1, 1, 0, 1)]; for (int i = 0; i < 2; i++) bad += over_pane(w, &l.p[i], e) + over_lane(w, &l.p[i].lane[0], 0, e) + (l.p[i].meter.w && over(w, &l.p[i].meter, "the phase meter", e)); bad += w->y + w->h > CDJV_DJ_Y; }
    CHECK(!bad, "P2 VJ View with its decks: over the picture only");
    { const rrp_rect *w = &AM_PLACE[am_place(3, 0, 1, 0, 1)]; CHECK(w->y + w->h < 412, "P3 VJ View without them: above its two lines"); }
    /* the player's own screen: both waveforms 132 .. 667 x 18 .. 285, Beat FX from 688, the decks' own parts from 312, the whole songs below that */
    static const struct cdjv_rect OWN[] = { { 688, 0, 112, 312 }, { 0, 0, 132, 480 }, { 0, 312, 800, 168 }, { 0, 0, 800, 18 } };
    for (int left = 0; left < 2; left++) {
        const rrp_rect *w = &AM_PLACE[am_place(0, 0, left, 0, 0)]; struct cdjv_rect head = { (int16_t)(left ? 268 : 392), 18, 17, 268 }; bad = 0;
        for (int i = 0; i < 4; i++) bad += over(w, &OWN[i], "the player's own part", 0); bad += over(w, &head, "the player's playhead", 0);
        CHECK(!bad && w->y >= 18 + 40 && w->y + w->h <= 286 - 40, "P4 the player's own screen, playhead %s: right of it, and both waveforms' outer halves are free", left ? "left" : "in the middle");
    }
    int eights = 1; for (int i = 0; i < AMP_N; i++) eights &= AM_PLACE[i].w % 8 == 0 && AM_PLACE[i].w <= AMP_W && AM_PLACE[i].x >= 0 && AM_PLACE[i].x + AM_PLACE[i].w <= 800 && AM_PLACE[i].y >= 0;
    CHECK(eights, "P5 whole eights wide, and on the screen");
    CHECK(looked > 2000, "P6 bench: %d rectangles were looked at", looked);
    printf("\nRESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
