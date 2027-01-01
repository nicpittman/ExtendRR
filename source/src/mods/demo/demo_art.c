/* demo_art.c -- ExtendRR: demo mode, its first and its last picture, with the arcade's brushes (see demo_int.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../arcade/arc_gfx.h"
#include "demo_int.h"

size_t dm_art_bytes(void) { return arc_canvas_bytes(); }

static void heads(struct arc_canvas *c, const struct cdjv_state *s, uint32_t ms)      /* both songs as columns along the bottom, deck 1 from the left, deck 2 from the right */
{
    for (int i = 0; i < 40; i++) {
        const struct cdjv_deck *k = &s->deck[i >= 20]; float h = 3;
        int at = (int)(k->pos_smp / CDJV_SMP_PER_ENTRY), away = i >= 20 ? 39 - i : i;                      /* the further in, the longer ago */
        at -= (19 - away) * 6;
        if (k->have & CDJV_WAVE && at >= 0 && (uint32_t)at < k->band_count) { const uint8_t *b = k->bands + at * 3; h += (float)(b[0] + b[1] / 2 + b[2] / 4) * 0.19f; }
        float in = arc_clamp((float)ms / 900 - (float)(19 - away) / 24, 0, 1); h *= arc_ease(in);
        arc_card(c, 6 + (float)i * 9.75f, 229 - h, 7.5f, h, 1.5f, i >= 20 ? ARC_DECK2 : ARC_DECK1, 0x101626, 230);
    }
}
static void first(struct arc_canvas *c, const struct cdjv_state *s, uint32_t ms)
{
    float in = arc_ease((float)ms / 700), up = 6 * (1 - in);
    arc_ground(c, ARC_NIGHT, ARC_DUSK);
    heads(c, s, ms);
    arc_glow(c, 200, 76, 190, 60, 0x1c4a78, 110);
    float x = 200 - (arc_word_w(44, XRR_NAME_1) + 4 + arc_word_w(44, XRR_NAME_2)) / 2;
    arc_word(c, x, 76 + up, 44, ARC_LEFT, XRR_NAME_1, ARC_INK, (int)(255 * in), 0.08f);
    arc_word(c, x + arc_word_w(44, XRR_NAME_1) + 4, 76 + up, 44, ARC_LEFT, XRR_NAME_2, 0x76b5e5, (int)(255 * in), 0.08f);
    arc_word(c, 200, 122, 12, ARC_MID, "DEMO", ARC_DECK1, (int)(255 * arc_ease(((float)ms - 500) / 500)), 0);
    arc_text(c, 200, 146, ARC_T16, ARC_MID, "All features, one after the other", ARC_INK, (int)(255 * arc_ease(((float)ms - 900) / 500)));
    arc_text(c, 200, 160, ARC_T16, ARC_MID, "No setting changes, and the demo makes no sound", ARC_SOFT, (int)(255 * arc_ease(((float)ms - 1300) / 500)));
}
static void last(struct arc_canvas *c, uint32_t ms)
{
    static const struct { const char *key, *what, *module; } WAY[] = {      /* module: without it the line is not there */
        { "MENU", "the menu with all features", NULL }, { "Hold SHIFT", "what SHIFT does with each button now", NULL },
        { "SHIFT + turn", "stock screen, CDJ View, VJ View", "visualiser" }, { "SHIFT + COLOR FX", "the FX page", "fx_page" },
        { "TAG LIST", "your tagged songs. HOLD: Up Next", "browse" }, { "SHIFT + BACK", "back to the stock screen", NULL } };
    arc_ground(c, ARC_NIGHT, ARC_DUSK); arc_glow(c, 200, 30, 170, 34, 0x1c4a78, 90);
    arc_word(c, 200, 30, 17, ARC_MID, "HOW TO GET THERE", ARC_INK, 255, 0);
    for (int k = 0, i = 0, on; k < (int)(sizeof WAY / sizeof *WAY); k++) {
        if (WAY[k].module && xrr_module_switch(WAY[k].module, &on) == -2) continue;
        float y = 66 + (float)i * 26, in = arc_ease(((float)ms - 300 - 260 * (float)i) / 400); int a = (int)(255 * in);
        arc_round(c, 22, y - 10, 126, 20, 3, 0x1a2236, a);
        arc_text(c, 85, y, ARC_T16, ARC_MID, WAY[k].key, ARC_DECK1, a); arc_text(c, 158 + 5 * (1 - in), y, ARC_T16, ARC_LEFT, WAY[k].what, ARC_INK, a);
        i++;
    }
}
uint16_t *dm_art(void *room, int end, uint32_t ms, const struct cdjv_state *s)
{
    struct arc_canvas *c = room;
    arc_canvas_begin(c, 1);
    if (end) last(c, ms); else first(c, s, ms);
    arc_canvas_end(c);
    return arc_canvas_px(c);
}
