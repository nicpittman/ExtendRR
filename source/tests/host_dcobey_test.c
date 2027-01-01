/* host_dcobey_test.c -- ExtendRR: decks 3 and 4 are silent when they are off, also when nobody follows their setting (src/mods/deckc/dc_obey.c).
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include "host.h"
#include "../src/mods/deckc/deckc_int.h"
struct dc_shared DS = { .ours = 2 };
struct deckc dc_decks[DC_OURS], *dc_in_work = dc_decks;
static int t_lost, t_mods = 1, t_play[2], t_where[2]; static const char *t_deckc = "mix", *t_decks = "4 decks";
int xrr_poll_lost(const char *m) { return t_lost && !strcmp(m, "deckc"); }
int xrr_mods_on(void) { return t_mods; }
int xrr_cfg(const char *k, char *o, size_t n) { snprintf(o, n, "%s", !strcmp(k, "deckc") ? t_deckc : t_decks); return 1; }
int xd_play(int x, int on) { t_play[x] = on; return 0; }
int xd_out(int x, int to) { t_where[x] = to; return 0; }
#include "../src/mods/deckc/dc_obey.c"
static int heard(void)                           /* both play into the mix, and half a second goes by: bit 0 deck 3, bit 1 deck 4 */
{
    for (int x = 0; x < 2; x++) { t_play[x] = 1; t_where[x] = XD_MIX; }
    for (unsigned n = 0; n < 50; n++) dc_obey(n);
    return (t_play[0] && t_where[0] != XD_NOWHERE) | (t_play[1] && t_where[1] != XD_NOWHERE) << 1;
}
int main(void)
{
    t_mods = 0; CHECK(heard() == 3, "O1 while its poll goes round this keeps out of it, whatever is set");
    t_lost = t_mods = 1; CHECK(heard() == 3, "O2 its poll stands and it is on: nothing is cut off");
    t_decks = "3 decks"; CHECK(heard() == 1, "O3 back to 3 decks: deck 4 is silent, deck 3 plays on"); t_decks = "4 decks";
    t_deckc = "off"; CHECK(heard() == 0 && log_has("DECKC is off and silent") == 1, "O4 off: both are silent, and the log says it"); t_deckc = "headphones";
    t_mods = 0; CHECK(heard() == 0, "O5 so with all mods off"); t_mods = 1;
    D3.hear.how = 1; t_deckc = "off"; CHECK(heard() == 3, "O6 a test that has asked for it goes on");
    RESULT();
}
