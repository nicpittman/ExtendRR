/* warn_draw.c -- ExtendRR, warnings: the strip. One look for all of it, three grades.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A dark line with a thin frame, as the screens around it. Only the frame and the sign at its left have the colour of the grade: light and
 * "i" = good to know, amber and "!" = it needs you, red and "X" = something failed (until 25 December 2026 the whole bar had it). Then
 * the deck's number in the deck's own colour, the words in white, and what they mean in plain words in grey. 24 high in CDJ View's last line, 36 with bigger words at the top of every other screen, 18 in the line on the player's own PLAY screen.
 */
#include <stdio.h>
#include "../../ui/ui.h"
#include "warn_int.h"

#define TAB(sign) ((sign) + 10)                  /* the sign has the left end of the line to itself */
#define GROUND UI_RGB(14, 18, 28)
struct look { const ui_font *words, *plain; int sign, deck; };
static int needs(const struct look *l, const struct wq_item *it)
{
    return TAB(l->sign) + 10 + (it->deck ? l->deck + 8 : 0) + ui_text_w(l->words, it->words) + (it->plain[0] ? 14 + ui_text_w(l->plain, it->plain) : 0) + 8;
}
/* the biggest letters its texts have room with */
static struct look look(int w, int h, const struct wq_item *it)
{
    static const struct look HIGH[] = { { &UI_M, &UI_R, 22, 26 }, { &UI_M, &UI_S, 22, 26 }, { &UI_B, &UI_S, 22, 26 } };
    int k = 0;
    if (h < WARN_HIGH) return h >= WARN_LOW ? (struct look){ &UI_B, &UI_S, 16, 20 } : (struct look){ &UI_S, &UI_S, 12, 16 };
    while (k < 2 && needs(&HIGH[k], it) > w - 44) k++;
    return HIGH[k];
}
static const char *sign_of(const struct wq_item *it) { return it->grade == XRR_WARN_ERROR ? "X" : it->grade == XRR_WARN_ATTENTION ? "!" : "i"; }

int warn_draw_needs(int w, int h, const struct wq_item *it) { struct look l = look(w, h, it); return needs(&l, it); }
void warn_draw(uint16_t *px, int w, int h, const struct wq_item *it, int i, int n)
{
    static const uint16_t INK[] = { UI_SELECT, UI_AMBER, UI_RED };
    ui_surface s = { px, w, h };
    struct look l = look(w, h, it);
    uint16_t c = INK[it->grade <= XRR_WARN_ERROR ? it->grade : XRR_WARN_ERROR];
    const char *g = sign_of(it);
    int x = 0, end = w - 12, base = (h + l.words->cap) / 2;               /* one line of letters for both sizes */
    ui_fill(&s, 0, 0, w, h, UI_BLACK);
    ui_fill(&s, 0, 1, w, h - 2, c); ui_fill(&s, 1, 2, w - 2, h - 4, GROUND);
    int tab = TAB(l.sign); const ui_font *gf = l.sign >= 16 ? &UI_B : &UI_S;
    ui_fill(&s, 0, 1, tab, h - 2, c);
    ui_text(&s, x + (tab - ui_text_w(gf, g)) / 2, (h - gf->cap) / 2, gf, g, UI_BLACK, c);
    x += tab + 10;
    if (it->deck) {
        char d[2] = { (char)('0' + it->deck), 0 };
        uint16_t dc = xrr_deck_color(it->deck - 1); int dh = h >= WARN_LOW ? h - 8 : h - 6;
        ui_fill(&s, x + 2, (h - dh) / 2, l.deck - 4, dh, dc);
        ui_text(&s, x + (l.deck - ui_text_w(l.words, d)) / 2, (h - l.words->cap) / 2, l.words, d, UI_BLACK, dc);
        x += l.deck + 8;
    }
    if (n > 1) {                                                         /* there is more to say: which of how many */
        char t[12]; snprintf(t, sizeof t, "%d / %d", i % 100, n % 100);
        end = ui_text_right(&s, end, base - UI_S.cap, &UI_S, t, UI_DIM, GROUND) - 12;
    }
    x = ui_text_fit(&s, x, base - l.words->cap, end - x, l.words, it->words, UI_WHITE, GROUND);
    if (it->plain[0] && end - x > 14 + 40) ui_text_fit(&s, x + 14, base - l.plain->cap, end - x - 14, l.plain, it->plain, UI_GREY, GROUND);
}
