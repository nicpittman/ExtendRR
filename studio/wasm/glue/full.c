/* Temporary footer redraw diagnostics, in full.c's unit. */
EXPORT(studio_full_footer) void studio_full_footer(void)
{
    xrr_log("STUDIO FOOTER page=%d now.decks=%d", g_now.page, g_now.decks);
    for (int d = 0; d < FM_DECKS; d++) {
        const fm_deck *a = &g_now.deck[d], *b = &g_deck[d];
        xrr_log("STUDIO FOOTER d=%d now=%d/%s cache=%d/%s same-cache=%d", d, a->loaded, a->title, b->loaded, b->title, !memcmp(a, b, sizeof *a));
    }
}
