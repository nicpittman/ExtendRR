/* host_fast_load_test.c -- ExtendRR: Fast load (src/mods/fast_load/fast_load.c) with a made-up player.
 *   from source/: HOST_ONLY=1 HOST_TESTS="fast_load" sh tools/test_host.sh
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/core/xrr.h"
static int t_hooks, t_badhook; static uint32_t t_site[8];
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn) { (void)callee; (void)fn; if (t_badhook) return -1; if (t_hooks < 8) t_site[t_hooks] = site; t_hooks++; return 0; }
#undef uint32_t                                  /* from here on 32 bits, as on the player: the module reads its words as pairs */
static uint8_t t_byte[2][0x1000]; static uint32_t t_ahead[2]; static int t_slept, t_on, t_mods = 1, t_bad;
#define PL(d) (0x100000u + 0x10000u * (uint32_t)(d))
#define RD(d) (0x200000u + 0x10000u * (uint32_t)(d))
#define FL_BYTE(a) t_byte[(a) >= PL(1)][(a) & 0xffff]
#define FL_WORD(a) t_ahead[(a) >= RD(1)]
#define FL_STOCK(ts, rem) ((void)(ts), (void)(rem), t_slept++, 0)
int xrr_mods_on(void) { return t_mods; }
int xrr_cfg_on(const char *key, int def) { return strcmp(key, "fast_load") ? def : t_on; }
#include "../src/mods/fast_load/fast_load.c"
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static const uint32_t C[][2] = { FL_CODE }; uint32_t w[2] = { 0, 0 };
    if (n > 8) return -1;
    if (a == 0x300000u + PE_PLAYERS) { w[0] = 0x400000u; w[1] = 0x400008u; }
    else if (a == PE_CELL) w[0] = 0x300000u;
    else if (a == 0x400000u || a == 0x400004u) w[0] = PL(a & 4 ? 1 : 0);
    else if (a == PL(0) || a == PL(1)) w[0] = PLE_VTBL;
    else if (a == PL(0) + PLAYER_PCMREADER) w[0] = RD(0);
    else if (a == PL(1) + PLAYER_PCMREADER) w[0] = RD(1);
    else if (a == RD(0) || a == RD(1)) w[0] = PCMR_VPTR;
    else { unsigned i = 0; while (i < sizeof C / sizeof *C && C[i][0] != a) i++; if (i == sizeof C / sizeof *C) return -1; w[0] = C[i][1] + (t_bad == (int)i + 1); }
    memcpy(o, w, n); return 0;
}

static int run(uint32_t reader, int n) { t_slept = 0; for (int i = 0; i < n; i++) fl_pause("", NULL, reader); return t_slept; }      /* pauses in n pieces */
static void deck(int d, int loading, int loaded, int plays, uint32_t ahead)
{
    t_byte[d][SS_PL_LOADING] = (uint8_t)loading; t_byte[d][SS_PL_LOADED] = (uint8_t)loaded; t_byte[d][SS_PL_PLAY] = (uint8_t)plays; t_ahead[d] = ahead;
}

int main(void)
{
    static const uint32_t C[][2] = { FL_CODE }; const int words_n = (int)(sizeof C / sizeof *C); int bad = 0;
    const xrr_module *m = &xrr_mod_fast_load;
    CHECK(!m->def_on, "FL0 off by default");
    for (t_bad = 1; t_bad <= words_n; t_bad++) bad += m->init() == 0;
    t_bad = 0; CHECK(!bad && !t_hooks, "FL1 any one word of the player that differs: refused, nothing is changed");
    CHECK(m->init() == 0, "FL1 the known player: it starts"); m->poll(); CHECK(!t_hooks, "FL2 off: not one call is changed");
    t_on = 1; m->poll(); CHECK(t_hooks == 4 && t_site[0] == 0x3a960 && t_site[1] == 0x3ab2c && t_site[2] == 0x3ad5c && t_site[3] == 0x3af38, "FL3 on: the four pauses of the reader");
    m->poll(); CHECK(t_hooks == 4, "FL3 once");

    deck(0, 1, 0, 0, 0); deck(1, 0, 0, 0, 0);
    CHECK(run(RD(0), 440) == 110, "FL4 a deck that loads: one pause in four, none more is left out");
    deck(0, 0, 1, 0, 768000); CHECK(run(RD(0), 440) == 440, "FL5 it has loaded: every pause as the player has it");
    deck(0, 0, 1, 1, 768000); CHECK(run(RD(0), 440) == 440, "FL5 and while it plays");
    m->poll(); CHECK(log_has("FASTLOAD deck 1: 440 pieces while it loaded, 330 pauses left out, 0 kept for the other deck") == 1, "FL6 one line says what was done"); m->poll(); CHECK(log_has("FASTLOAD deck 1: ") == 1, "FL6 once");

    deck(1, 1, 0, 0, 0); CHECK(run(RD(1), 400) == 100 && run(RD(0), 400) == 400, "FL7 deck 2 loads beside deck 1 that plays with 17 s ahead: only deck 2 is quicker");
    t_ahead[0] = 220499; CHECK(run(RD(1), 400) == 400, "FL8 the deck that plays has less than 5 s ahead: it goes first, the load has every pause");
    t_ahead[0] = 220500; CHECK(run(RD(1), 400) == 100, "FL8 and from 5 s on quick again");
    deck(0, 0, 1, 0, 1000); CHECK(run(RD(1), 400) == 100, "FL9 a deck that stands needs nothing");
    deck(0, 1, 0, 0, 0); CHECK(run(RD(1), 400) == 100 && run(RD(0), 400) == 100, "FL10 both load at once");
    CHECK(run(0x123456, 400) == 400 && run(0, 400) == 400, "FL11 a reader we do not know: as the player has it");
    t_on = 0; m->live(0); CHECK(run(RD(0), 400) == 400, "FL12 switched off during a load: stock at once");
    t_on = 1; m->live(1); CHECK(run(RD(0), 400) == 100, "FL12 and on again"); t_mods = 0; m->live(0); CHECK(run(RD(0), 400) == 400 && t_hooks == 4, "FL13 all mods off");
    t_mods = 1; g_ready = g_on = 0; t_badhook = 1; m->poll(); t_badhook = 0; m->poll(); CHECK(!g_on && t_hooks == 4 && run(RD(0), 400) == 400, "FL14 a hook that is refused: it stays out and does not try again");
    RESULT();
}
