/* looks_window.c -- Automix's own window and its line, drawn by their own code, for the stills of tools/looks_radio.c. Not part of the mod.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/automix/automix_win.c"
void looks_window(const struct am_win *w, int wide, uint16_t *px, int x, int y)
{
    g_w = *w; g_wide_next = wide; draw();
    for (int i = 0; i < H; i++) memcpy(px + (y + i) * 800 + x, g_px + i * wide, (size_t)wide * 2);
}
