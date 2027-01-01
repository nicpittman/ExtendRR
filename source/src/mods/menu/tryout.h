/* tryout.h -- ExtendRR: a choice of the MODS menu that is seen while the knob turns.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A layout, a zoom or a picture can not be chosen by its name. So while one of these rows is open and its view is on the screen, each
 * step of the knob counts at once: PUSH keeps it, BACK and every other way out put back what was there (g_before, menu.c). The small
 * menu has the view behind it. The one over the whole screen stays, and the choice waits for PUSH like every other: a menu that went away
 * was taken for a pop-up. With instant_settings = on it steps aside: only this strip stays, at the edge where the view has
 * nothing that is being chosen. Included by menu.c, menu thread only.
 */
#ifndef XRR_TRYOUT_H
#define XRR_TRYOUT_H

#define TO_W 796                                 /* narrower than the screen: only then the view goes on under it (alone(), display.c) */
#define TO_H 80
#define TO_X ((FM_W - TO_W) / 2)
#define TO_CHIP 30
#define TO_PAD 18
#define TO_CARD UI_RGB(28, 32, 42)               /* full_draw.c */
enum { TO_NONE, TO_BELOW, TO_ABOVE };            /* CDJ View has its waveforms on top, VJ View its tracks at the bottom */

int xrr_cdjview_info(int *mode) __attribute__((weak));
/* This row's choices can be seen on the screen as it is now: TO_. (The view itself says that it is not seen: this menu covers it) */
static int tryout(int i)
{
    if (full_on() && !xrr_cfg_on("instant_settings", 0)) return TO_NONE;
    int mode, view = xrr_cdjview_info && !xrr_cdjview_info(&mode) && !rrp_stock_elsewhere() && !(xrr_cdjview_lent && xrr_cdjview_lent()) ? set_looks(i) : 0;
    return view == 1 ? TO_BELOW : view == 2 ? TO_ABOVE : TO_NONE;
}

static int to_chip(const ui_surface *s, int x, int y, const char *t, int used, int offer)      /* -> its width; s NULL: only that. As in full_draw.c */
{
    int w = ui_text_w(&UI_B, t) + 24; uint16_t bg = used ? UI_SELECT : TO_CARD;
    if (!s) return w;
    if (offer) { ui_block(s, x - 1, y - 1, w + 2, TO_CHIP + 2, UI_AMBER, UI_BLACK); ui_block(s, x + 2, y + 2, w - 4, TO_CHIP - 4, bg, UI_AMBER); }
    else ui_block(s, x, y, w, TO_CHIP, bg, UI_BLACK);
    ui_text(s, x + 12, y + (TO_CHIP - UI_B.cap) / 2, &UI_B, t, used ? UI_BLACK : offer ? UI_WHITE : UI_GREY, bg);
    return w;
}

static rrp_view tryout_view(int where, uint16_t *px, void (*draw)(void)) { return (rrp_view){ TO_W, TO_H, TO_X, where == TO_ABOVE ? TO_X : FM_H - TO_H - TO_X, 255, px, draw, "menu", 0 }; }
/* The name of the row, its choices with the one that is tried in amber and the one that was there light, and what the knob and BACK do */
static void tryout_draw(uint16_t *px, int i, int cand, int was)
{
    const ui_surface s = { px, TO_W, TO_H }; char t[24];
    int n = set_choices(i), y = 12, x = TO_PAD, from = cand, to = cand, used, end = TO_W - TO_PAD;
    #define TO_CW(k) (set_text(i, k, t, sizeof t), to_chip(NULL, 0, 0, t, 0, 0) + 8)
    ui_fill(&s, 0, 0, TO_W, TO_H, UI_BLACK);
    ui_ring(&s, 0, 0, TO_W, TO_H, UI_AMBER, UI_BLACK);
    x = ui_text(&s, x, y + (TO_CHIP - UI_L.cap) / 2, &UI_L, set_name(i), UI_WHITE, UI_BLACK) + 24;
    used = TO_CW(cand);
    for (int grew = 1; grew; ) {                 /* as many as fit, on both sides of the one that is tried */
        grew = 0;
        if (to + 1 < n && used + TO_CW(to + 1) <= end - x - 24) { to++; used += TO_CW(to); grew = 1; }
        if (from > 0 && used + TO_CW(from - 1) <= end - x - 24) { from--; used += TO_CW(from); grew = 1; }
    }
    if (from > 0) ui_text(&s, x - 8, y + (TO_CHIP - UI_B.cap) / 2, &UI_B, "<", UI_GREY, UI_BLACK);
    x += from > 0 ? 12 : 0;
    for (int k = from; k <= to; k++) { set_text(i, k, t, sizeof t); x += to_chip(&s, x, y, t, k == was, k == cand) + 8; }
    if (to + 1 < n) ui_text(&s, x, y + (TO_CHIP - UI_B.cap) / 2, &UI_B, ">", UI_GREY, UI_BLACK);
    y += TO_CHIP + 11;
    ui_hint(&s, TO_PAD, y, UI_I_TURN, NULL, "see the next one", UI_AMBER);
    ui_hint(&s, (TO_W - ui_hint_w(UI_I_PUSH, NULL, "set")) / 2, y, UI_I_PUSH, NULL, "set", UI_AMBER);
    ui_hint(&s, TO_W - TO_PAD - ui_hint_w(UI_I_N, "BACK", "back"), y, UI_I_N, "BACK", "back", UI_AMBER);      /* the words of every page */
    #undef TO_CW
}
#endif
