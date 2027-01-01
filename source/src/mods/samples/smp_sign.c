/* smp_sign.c -- ExtendRR: the sign on the screen as long as the pads are samples.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Whoever means a hot cue must not get a sample, so the sign is there without a gap, whatever else is on the screen, on the side of the
 * deck it is about: DECK 1 PADS: SAMPLES, and what each of the four pads plays. A pad that sounds is green, one that waits for the beat
 * has an amber frame; what it is stands on amber, and on green as long as something of that deck sounds.
 * CDJ View's last line has the effects at its left. There the sign of one deck is at the right, the view makes its words short enough for the
 * rest (cdjview_foot.c: foot_lent), and none is cut; with the recording, AUTO PLAY or the set's clock at the right end it is short and leaves
 * them alone. Two decks need the whole line: then the effect that runs is named in it.
 *   on the player's own screen, over the title of that deck, 40 high; in its lists and in CDJ View along the foot, in VJ View along the top;
 *   while the MODS menu, the song list, the SHIFT sheet or a mod's box has the plane: a line at the edge of that one. There is one plane
 *   and it is a rectangle, so the two become one picture (xrr_samples_show);
 *   the small readouts (Beat FX time and so on) would take the plane away for 1.5 s: the sign says what they say.
 * Large, with all eight, it is smp_panel.c. All on the menu's thread.
 */
#include "../../core/xrr.h"
#include "../../platform/stockui.h"
#include "../../ui/ui.h"
#include "../../ask/view.h"
#include "../../ui/say.h"
#include "smp_int.h"
#include "catch.h"

#define HALF   400                        /* one deck. All widths can be divided by 8, as the display wants it */
#define WHOLE  792                        /* both: a view of 800 would push CDJ View off the plane (display.c) */
#define FOOT_X 386                        /* in CDJ View's last line: what is free there begins here (cdjview.h: xrr_cdjview_foot_free), short it is SHORT wide */
#define SHORT  264
#define BIG_H  40
#define LINE_H 22
enum { OWN_SCREEN, FOOT, TOP };
static const struct { int h, y; } PLACE[] = { [OWN_SCREEN] = { BIG_H, 302 }, [FOOT] = { LINE_H, 458 }, [TOP] = { LINE_H, 0 } };
static uint16_t g_px[2 * HALF * BIG_H];
XRR_MAY_LACK(xrr_cdjview_foot_free);       /* asked, the view keeps the effects at the left */
XRR_MAY_LACK(xrr_cdjview_foot_end);        /* nothing at its right end */
XRR_MAY_LACK(xrr_cdjview_foot_fx);       /* the effect that runs, by name; 0 = none */
static int g_decks, g_place;              /* what the sign was made for: bit 0 deck 1, bit 1 deck 2 */
static rrp_view g_sign, g_in;             /* the sign alone; what it goes along with, .px NULL = nothing */
static uint16_t *g_both;                  /* the two as one picture */

static int decks(void) { return xrr_samples_pads(0) | xrr_samples_pads(1) << 1; }
/* CATCH: loops that sound and whose pads are not on the sign. Bit 2 and 3, as decks() */
static int loops(int on) { int l = 0; for (int d = 0; ctc_sounding && d < 2; d++) if (!(on >> d & 1) && ctc_sounding(d)) l |= 4 << d; return l; }
static int in_foot(void) { int mode = 0; return xrr_cdjview_foot_free && xrr_cdjview_shows_any() && xrr_cdjview_info(&mode) >= 0 && mode != 3; }      /* it stands in CDJ View's last line */
static int place(void)
{
    int mode = 0;
    if (xrr_cdjview_shows_any()) return xrr_cdjview_info(&mode) >= 0 && mode == 3 ? TOP : FOOT;
    return rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() ? OWN_SCREEN : FOOT;
}

/* ---- drawing ---- */
static void cell(const ui_surface *s, int x, int y, int w, int h, int p)
{
    char loop[16]; int is = ctc_cell ? ctc_cell(p, loop, sizeof loop) : 0;
    if (is) {                                                  /* CATCH: this pad has a loop, or would catch one */
        uint16_t on = is == 2 ? UI_GREEN : UI_BLACK, c = is == 2 ? UI_BLACK : UI_GREY; char pad[2] = { (char)('1' + p), 0 };
        ui_fill(s, x, y, w, h, on); if (is == 3) ui_outline(s, x, y, w, h, 2, UI_AMBER);
        int to = ui_text(s, x + 5, y + (h - UI_S.cap) / 2, &UI_S, pad, c, on) + 5;
        ui_text_fit(s, to, y + (h - UI_S.cap) / 2, x + w - 3 - to, &UI_S, loop, c, on);
        return;
    }
    unsigned now = smp_sounding(); int st = smp_st(p), on = now >> p & 1; char no[2] = { (char)('1' + p), 0 };
    uint16_t bg = on ? UI_GREEN : UI_BLACK, t = y + (h - UI_S.cap) / 2;
    ui_fill(s, x, y, w, h, bg);
    if (now & SMP_WAITS(p)) ui_outline(s, x, y, w, h, 2, UI_AMBER);
    int at = ui_text(s, x + 5, t, &UI_S, no, on ? UI_BLACK : st == SMP_GOOD ? UI_AMBER : UI_DIM, bg) + 5;
    ui_text_fit(s, at, t, x + w - 3 - at, &UI_S, st == SMP_GOOD ? smp_pad[p].name : "-", on ? UI_BLACK : st == SMP_GOOD ? UI_WHITE : UI_DIM, bg);
}
static void one(const ui_surface *s, int x, int y, int w, int h, int d)
{
    char t[32], say[12] = ""; const char *what = ctc_page && ctc_page() ? "CATCH" : "SAMPLES"; int left = x, right = x + w, other = ctc_page && (ctc_page() ? smp_sounding() >> 4 * d & 15 : (unsigned)ctc_hidden(d)) != 0; const char *back = smp_panel_says();
    int says = xrr_said(say, sizeof say) >= 0; uint16_t bg = smp_sounding() >> 4 * d & 15 || (ctc_sounding && ctc_sounding(d)) ? UI_GREEN : UI_AMBER;
    if (h >= BIG_H || w < 300) {                               /* a line of its own for what it is */
        int hh = h >= BIG_H ? 18 : h, ty = y + (hh - UI_S.cap) / 2;
        snprintf(t, sizeof t, "DECK %d PADS: %s", d + 1, what);
        ui_fill(s, x, y, w, hh, bg);
        int end = ui_text_fit(s, x + 6, ty, w - 12, &UI_S, t, UI_BLACK, bg);
        const char *why = says ? say : smp_no_beat(d) ? "NO BEAT GRID: STARTS AT ONCE" : "HOT CUE: close";
        if (h >= BIG_H && right - 6 - ui_text_w(&UI_S, why) > end + UI_GAP) ui_text_right(s, right - 6, ty, &UI_S, why, UI_BLACK, bg);
        if (g_place == OWN_SCREEN && g_decks >> 2 && h >= BIG_H) {      /* the other deck's loops go here: its title is not covered for them */
            char loop[24] = " LOOP"; int m = ctc_sounding(!d);
            for (int n = 0; n < 4; n++) if (m >> n & 1) snprintf(loop + strlen(loop), 4, " %d", 4 * !d + n + 1);
            ui_text_fit(s, end + 2, ty, right - 12 - ui_text_w(&UI_S, why) - end, &UI_S, loop, UI_BLACK, bg);
        }
        if (h < BIG_H) return;
        y += hh; h -= hh;
    } else {
        snprintf(t, sizeof t, "%d %s", d + 1, says ? say : smp_no_beat(d) ? "NO BEAT" : what);
        int cw = ui_text_w(&UI_S, "2 SAMPLES") + 12;
        ui_fill(s, x, y, cw, h, bg);
        ui_text_fit(s, x + 6, y + (h - UI_S.cap) / 2, cw - 8, &UI_S, t, UI_BLACK, bg);
        left += cw;
    }
    if (other && left + 24 < right) { ui_fill(s, left, y, 13, h, UI_BLACK); ui_fill(s, left + 3, y + (h - 7) / 2, 7, 7, UI_GREEN); left += 13; }      /* as in the panel: the other page sounds */
    if (back) { ui_fill(s, left, y, right - left, h, UI_BLACK); ui_text_fit(s, left + 6, y + (h - UI_S.cap) / 2, right - left - 12, &UI_S, back, UI_WHITE, UI_BLACK); return; }      /* for a moment, in place of the sounds */
    for (int n = 0; n < 4; n++) {
        int a = left + (right - left) * n / 4, b = left + (right - left) * (n + 1) / 4;
        cell(s, a, y, b - a, h, 4 * d + n);
        ui_fill(s, b - 1, y, 1, h, UI_LINE);
    }
}
static void line(const ui_surface *s, int y, int h)
{
    if (g_decks >> 2 && !((g_decks & 3) && h >= BIG_H) && ctc_sign) {                            /* one deck's pads and the other one's loops, or loops alone */
        int d = g_decks & 2, w = s->w / 2;
        if (!(g_decks & 3)) { ctc_sign(s, 0, y, s->w, h, g_decks >> 2); return; }
        one(s, d ? w : 0, y, w, h, d / 2); ctc_sign(s, d ? 0 : w, y, w, h, g_decks >> 2);
        return;
    }
    int both = g_decks == 3, w = both ? s->w / 2 : s->w, all = s->w; char fx[20] = "";
    if (both && h < BIG_H && s->w == WHOLE && in_foot() && xrr_cdjview_foot_fx && xrr_cdjview_foot_fx(fx, sizeof fx)) {       /* it hides the effects: the one that runs is said in it */
        int fw = ui_text_w(&UI_S, fx) + 16; ui_fill(s, all - fw, y, fw, h, UI_BLACK); ui_text(s, all - fw + 8, y + (h - UI_S.cap) / 2, &UI_S, fx, UI_GREEN, UI_BLACK); w = (all - fw) / 2;
    }
    for (int d = 0, x = 0; d < 2; d++) if (g_decks >> d & 1) { one(s, x, y, x + w > all ? all - x : w, h, d); x += w; }
    if (both) ui_fill(s, w - 2, y, 4, h, UI_BLACK);                      /* two decks, two signs */
}
static void draw_sign(void) { const ui_surface s = { g_px, g_sign.w, g_sign.h }; line(&s, 0, g_sign.h); }
static rrp_view g_out;
/* A picture as large as the screen has no edge to put a line at. A loop that sounds is said in its title bar, small */
static void draw_full(void)
{
    const ui_surface s = { g_both, g_out.w, g_out.h }; char t[32] = "LOOP"; int l = 0;
    if (g_in.render) g_in.render();
    memcpy(g_both, g_in.px, (size_t)g_in.w * (size_t)g_in.h * 2);
    if (ctc_sounding) l = ctc_sounding(0) | ctc_sounding(1) << 4;
    for (int p = 0; p < SMP_PADS; p++) if (l >> p & 1) snprintf(t + strlen(t), 4, " %d", p + 1);
    if (!l) return;
    int w = ui_text_w(&UI_S, t) + 14, x = 560 - w, y = !strcmp(g_in.name, "browser") ? 6 : 21;       /* its title bar is 30 high, the menu's 52 */
    ui_fill(&s, x, y, w, 18, UI_GREEN); ui_text(&s, x + 7, y + (18 - UI_S.cap) / 2, &UI_S, t, UI_BLACK, UI_GREEN);
}
static void draw_both(void)
{
    const ui_surface s = { g_both, g_out.w, g_out.h };
    int above = g_out.y < g_in.y;
    if (g_in.render) g_in.render();
    memcpy(g_both + (above ? LINE_H * g_in.w : 0), g_in.px, (size_t)g_in.w * (size_t)g_in.h * 2);
    line(&s, above ? 0 : g_in.h, LINE_H);
}

/* ---- for the menu ---- */
int xrr_samples_turn(void)
{
    static unsigned was; static int up, at;
    int on = decks(), to = on ? smp_panel_wanted() ? 8 : place() : 0; char say[20] = "";
    if (to < 8) on |= loops(on);
    if (on > 3) to = place();
    if (on && to == FOOT && in_foot()) { xrr_cdjview_foot_free(); if (xrr_cdjview_foot_end) to += 16 * !xrr_cdjview_foot_end(); }      /* asked again and again, as long as it is there */
    if (on != up || to != at) { up = on; at = to; was = 0; return 2; }
    if (!on) return 0;
    unsigned h = smp_sounding() * 31u + (unsigned)(smp_no_beat(0) + 2 * smp_no_beat(1) + 4 * (smp_panel_says() != NULL));
    for (int p = 0; p < SMP_PADS; p++) h = h * 31u + (unsigned)(smp_st(p) + 8 * smp_mode(p));
    if (ctc_look) h = h * 31u + ctc_look() + (unsigned)(8 * smp_marks());
    xrr_said(say, sizeof say);
    for (const char *c = say; *c; c++) h = h * 31u + (unsigned char)*c;
    if (on == 3 && xrr_cdjview_foot_fx && xrr_cdjview_foot_fx(say, sizeof say)) for (const char *c = say; *c; c++) h = h * 31u + (unsigned char)*c;
    if (h == was) return 0;
    was = h;
    return 1;
}
const rrp_view *xrr_samples_sign(void)
{
    int on = decks();
    if (on && smp_panel_wanted()) return smp_panel_view();
    on |= loops(on);
    if (!on) return NULL;
    g_decks = on; g_place = place();
    int foot = g_place == FOOT && in_foot();
    if (!(on & 3)) {                                           /* loops alone: small, where nothing else is */
        g_sign = g_place == OWN_SCREEN ? (rrp_view){ SHORT, 14, (800 - SHORT) / 2, 0, 255, g_px, draw_sign, "loops", 1 } : (rrp_view){ SHORT, LINE_H, foot && (!xrr_cdjview_foot_end || !xrr_cdjview_foot_end()) ? FOOT_X : 796 - SHORT, PLACE[g_place].y, 255, g_px, draw_sign, "loops", 1 };
        return &g_sign;
    }
    if (on > 3) on = g_place == OWN_SCREEN ? on & 3 : 3;
    int w = on == 3 ? WHOLE : HALF, x = on == 3 ? 4 : on == 2 ? HALF : 0;
    if (foot && on != 3) { x = FOOT_X; if (xrr_cdjview_foot_end && !xrr_cdjview_foot_end()) w = SHORT; }
    g_sign = (rrp_view){ w, PLACE[g_place].h, x, PLACE[g_place].y, 255, g_px, draw_sign, "sample pad", 1 };
    return &g_sign;
}
int xrr_samples_show(const rrp_view *v)
{
    int on = decks() | loops(decks()), below = v->y + v->h + LINE_H <= 480;
    if (v->w == 800 && v->h == 480 && v->alpha == 255 && loops(0) && (g_both || (g_both = malloc(800 * 480 * 2)))) {
        g_decks = on; g_in = g_out = *v; g_out.px = g_both; g_out.render = draw_full;
        return rrp_fb1_show(&g_out);
    }
    if (!on || v == &g_sign || smp_panel_is(v) || v->w < 240 || v->w > 800 || v->h + LINE_H > 480 || (!below && v->y < LINE_H)) return rrp_fb1_show(v);
    if (!g_both && !(g_both = malloc(800 * 480 * 2))) return rrp_fb1_show(v);
    g_decks = on; g_in = *v; g_out = *v;
    g_out.h += LINE_H; if (!below) g_out.y -= LINE_H;
    g_out.px = g_both; g_out.render = draw_both;
    return rrp_fb1_show(&g_out);
}
