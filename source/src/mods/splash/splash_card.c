/* splash_card.c -- ExtendRR: the small card: the name, the version and how many mods run.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Splash = SIMPLE, and what comes when the animation can not. Every part has its place on one axis; nothing in it moves.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "splash.h"
#include "splash_draw.h"

static void mid(const ui_surface *s, int y, const ui_font *f, const char *t, uint16_t c) { ui_text(s, (s->w - ui_text_w(f, t)) / 2, y, f, t, c, UI_BLACK); }
void splash_card(uint16_t *px, long el, long of, int loaded, int refused)
{
    (void)el; (void)of;
    const ui_surface s = { px, CARD_W, CARD_H };
    ui_font low = UI_S; low.gap = 3;
    char t[40];
    ui_fill(&s, 0, 0, CARD_W, CARD_H, UI_BLACK);
    ui_outline(&s, 0, 0, CARD_W, CARD_H, 1, UI_LINE);
    spd_name(px, CARD_W, CARD_H, (CARD_W - MARK_W / 2) / 2, 68, 2, UI_BLACK);
    if (refused) snprintf(t, sizeof t, "%d MODS ON, %d REFUSED", loaded, refused); else snprintf(t, sizeof t, "V" XRR_VERSION "   %d MODS ON", loaded);
    mid(&s, 156, &low, t, refused ? UI_RED : UI_DIM);
}
