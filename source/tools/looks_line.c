/* looks_line.c -- the line of Radio and Automix in CDJ View's foot, drawn by its own code, for tools/looks_radio.c. Not part of the mod.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/radio/radio_card.c"
void looks_line(const radio_card *c, uint16_t *px) { g_card = *c; draw_cdj(); for (int i = 0; i < CDJ_H; i++) memcpy(px + (459 + i) * 800 + 386, g_px + i * CDJ_W, CDJ_W * 2); }
