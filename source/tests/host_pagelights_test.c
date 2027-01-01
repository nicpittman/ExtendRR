/* host_pagelights_test.c -- ExtendRR: the lamps of the top row and of the sources, on every screen (src/mods/pagelights).
 *   from source/: HOST_ONLY=1 HOST_TESTS="pagelights" sh tools/test_host.sh
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * stock_mode() has the rules of the player's ModeIndicator 0xf7430, read from its code: which words it writes for which
 * screen, source and access. The words go through our correction, then through paint(), the player's way from words to
 * lamps. That our song list and menu name the right lamps is host_tagpage_test.c's and the emulator mode `pagelights`'.
 * The glow itself needs a real XDJ-RR.
 */
#include "host.h"
#include "../src/abi/rr108.h"
#include "../src/mods/pagelights/pagelights.h"

static volatile uint32_t t_words[16];
#define PL_WORDS t_words
static int t_mods = 1, t_page, t_dark, t_wrong = -1, t_refuse, t_installs, t_calls;
static int t_asked, t_logged;
int xrr_mods_on(void) { t_asked++; return t_mods; }
int xrr_menu_page(void) { return t_page; }
static int t_lamp; int xrr_listen_lamp(void) { return t_lamp; }
int xrr_sleep_dark(void) { return t_dark; }
int rrp_peek(uint32_t at, void *to, size_t n)
{
    static const uint32_t CODE[][2] = MODE_IND_CODE;
    for (int i = 0; i < (int)(sizeof CODE / sizeof *CODE); i++) if (CODE[i][0] == at) { uint32_t v = CODE[i][1] ^ (i == t_wrong); memcpy(to, &v, n); return 0; }
    return -1;
}
/* the player's side: its screen (1 decks, 2 list, 3 TAG LIST, 4 details, 6 UTILITY), its source (2 USB2, 3 USB1, 4 MIDI,
 * 5 rekordbox), its menu window and song info, and the sources that blink: bit 0 rekordbox .. bit 3 USB2 */
static struct { int screen, source, menu, info, blink; } S = { 1, 3, 0, 0, 0 };
static void stock_mode(void)
{
    volatile uint32_t *w = t_words;
    t_calls++;
    for (int i = MODE_LED_REKORDBOX; i <= MODE_LED_MENU; i++) w[i] = 0;
    if (S.screen == 2) w[MODE_LED_BROWSE] = 1;
    if (S.screen == 3) w[MODE_LED_TAGLIST] = 1;
    if (S.screen == 4 || S.screen == 5) w[MODE_LED_INFO] = 1;
    if (S.screen == 6) w[MODE_LED_MENU] = 1;
    if (S.screen <= 3) { if (S.menu) w[MODE_LED_MENU] = 1; else if (S.info) w[MODE_LED_INFO] = 1; }
    if (S.screen == 2) w[S.source == 2 ? MODE_LED_USB2 : S.source == 3 ? MODE_LED_USB1 : S.source == 4 ? MODE_LED_MIDI : MODE_LED_REKORDBOX] = 1;
    for (int i = 0; i < 4; i++) if (S.blink >> i & 1) w[MODE_LED_REKORDBOX + i] = i < 2 ? 3 : 4;
}
int xrr_inline_hook(uint32_t at, uint32_t w0, uint32_t w1, void *fn, void **orig)
{
    (void)w0; (void)w1; (void)fn; t_installs++;
    if (t_refuse || at != A_MODE_IND) return -1;
    *orig = (void *)stock_mode; return 0;
}
#define xrr_log(...) (t_logged++, xrr_log(__VA_ARGS__))
#include "../src/mods/pagelights/pagelights.c"

/* a lamp: '.' dark, '*' lit, '~' blinks; in the order of the player's front: rekordbox MIDI USB1 USB2, BROWSE TAG LIST INFO MENU */
static const char *paint(void)
{
    static char t[10]; int n = 0;
    for (int i = MODE_LED_REKORDBOX; i <= MODE_LED_MENU; i++) { if (i == MODE_LED_BROWSE) t[n++] = ' '; t[n++] = t_words[i] == 1 ? '*' : t_words[i] ? '~' : '.'; }
    t[n] = 0; return t;
}
static int is(int page, const char *want)        /* our page, one round of the menu thread and one of the player's screen task */
{
    t_page = page; xrr_page_lights(); h_mode();
    const int ok = !strcmp(paint(), want);
    if (!ok) printf("     page %d: %s, wanted %s\n", page, paint(), want);
    return ok;
}
static void at(int screen, int source, int menu, int info, int blink) { S.screen = screen; S.source = source; S.menu = menu; S.info = info; S.blink = blink; }

int main(void)
{
    CHECK(xrr_mod_pagelights.def_on && !xrr_mod_pagelights.init() && t_installs == 1 && !t_calls, "PL1 on unless it is switched off; one checked hook, and nothing is written before the player's own round");

    /* the player's own screens: not one word of it is changed */
    at(1, 3, 0, 0, 0); CHECK(is(0, ".... ...."), "PL2 stock, the decks: dark");
    at(2, 3, 0, 0, 0); CHECK(is(0, "..*. *..."), "PL3 stock, its list of USB 1: BROWSE and USB 1");
    at(2, 2, 0, 0, 0); CHECK(is(0, "...* *..."), "PL4 stock, its list of USB 2: BROWSE and USB 2");
    at(2, 5, 0, 1, 0); CHECK(is(0, "*... *.*."), "PL5 stock, song info in a list of rekordbox: three lamps");
    at(3, 3, 0, 0, 0); CHECK(is(0, ".... .*.."), "PL6 stock, TAG LIST: no source");
    at(4, 3, 0, 0, 0); CHECK(is(0, ".... ..*."), "PL7 stock, track details: INFO alone");
    at(6, 3, 0, 0, 0); CHECK(is(0, ".... ...*"), "PL8 stock, UTILITY: MENU alone");

    CHECK(!t_asked && !t_logged, "PL8b none of our pages was opened: no word changed, no setting asked, no line logged");
    /* ours, over the decks: as the player's own page of that name */
    static const struct { int page, screen, source, info; const char *lamps, *what; } OURS[] = {
        { PL_BROWSE | PL_USB1, 2, 3, 0, "..*. *...", "PL9 our song list of USB 1" }, { PL_BROWSE | PL_USB2, 2, 2, 0, "...* *...", "PL10 our song list of USB 2" },
        { PL_BROWSE | PL_USB1 | PL_INFO, 2, 3, 1, "..*. *.*.", "PL11 our details over it" }, { PL_TAGLIST, 3, 3, 0, ".... .*..", "PL12 our TAG LIST or UP NEXT" },
        { PL_TAGLIST | PL_INFO, 3, 3, 1, ".... .**.", "PL13 our details over that" }, { PL_INFO, 4, 3, 0, ".... ..*.", "PL14 song info over the decks" }, { PL_MENU, 6, 3, 0, ".... ...*", "PL15 our menu" } };
    for (unsigned i = 0; i < sizeof OURS / sizeof *OURS; i++) {
        at(OURS[i].screen, OURS[i].source, 0, OURS[i].info, 0); const int same = is(0, OURS[i].lamps);
        at(1, 3, 0, 0, 0); char say[120]; snprintf(say, sizeof say, "%s: the lamps of the stock page", OURS[i].what);
        CHECK(same && is(OURS[i].page, OURS[i].lamps), say);
    }
    CHECK(is(PL_BROWSE, ".... *..."), "PL16 the first page, or a list of both sticks: BROWSE, no stick");

    /* ours over a page of the player's: only ours is seen, so only ours is lit */
    at(2, 3, 0, 1, 0); CHECK(is(PL_MENU, ".... ...*"), "PL17 our menu over the player's list: its BROWSE, USB 1 and INFO go out");
    at(6, 3, 0, 0, 0); CHECK(is(PL_BROWSE | PL_USB2, "...* *..."), "PL18 our list over UTILITY: MENU goes out");

    /* a stick that is read or was just put in blinks, whichever page is up */
    at(1, 3, 0, 0, 1 << 2); CHECK(is(PL_BROWSE | PL_USB1, "..~. *...") && is(PL_MENU, "..~. ...*") && is(0, "..~. ...."), "PL19 USB 1 blinks: also in our list and menu");
    at(1, 3, 0, 0, 3 << 2 | 1); CHECK(is(PL_BROWSE | PL_USB1, "~.~~ *..."), "PL20 all that blink go on");

    /* rekordbox: a press there plays the song under the cursor */
    at(1, 3, 0, 0, 0); t_lamp = 1; CHECK(is(PL_BROWSE | PL_USB1, "*.*. *...") && is(PL_MENU, ".... ...*") && is(0, ".... ...."), "PL20b lit in our list, not in the menu, not on the decks");
    t_lamp = 2; int lit = 0, dark = 0; t_page = PL_BROWSE | PL_USB1; xrr_page_lights(); for (int i = 0; i < 60; i++) { h_mode(); if (t_words[MODE_LED_REKORDBOX]) lit++; else dark++; usleep(10000); } CHECK(lit > 10 && dark > 10, "PL20c it blinks while the song plays");
    at(1, 3, 0, 0, 1); int own = 1; for (int i = 0; i < 60; i++) { h_mode(); own &= t_words[MODE_LED_REKORDBOX] == 3; usleep(10000); } CHECK(own, "PL20d a computer comes: the player's own blink"); t_lamp = 0;

    /* back to stock */
    at(2, 2, 0, 0, 0); t_page = PL_MENU; xrr_page_lights(); h_mode(); t_mods = 0; h_mode();
    CHECK(!strcmp(paint(), "...* *..."), "PL21 All mods OFF: the next round is the player's, with no word from the menu thread");
    CHECK(is(PL_MENU, "...* *...") && (t_mods = 1, is(PL_MENU, ".... ...*")), "PL22 it stays so, and ON again it is our page");
    at(1, 3, 0, 0, 0); CHECK(is(PL_BROWSE | PL_USB1, "..*. *...") && is(0, ".... ...."), "PL23 our list closes, or a box of the player comes on top: no lamp stays on");
    is(PL_BROWSE | PL_USB1, "..*. *..."); t_dark = 1; h_mode(); CHECK(!strcmp(paint(), ".... ....") && (t_dark = 0, h_mode(), !strcmp(paint(), "..*. *...")), "PL24 asleep: dark at once, with no word from the menu thread; awake: as before");
    for (int i = 0; i < 16; i++) t_words[i] = 77;
    is(PL_MENU, ".... ...*"); int rest = 1; for (int i = 0; i < 16; i++) rest &= (i >= MODE_LED_REKORDBOX && i <= MODE_LED_MENU) || t_words[i] == 77;
    CHECK(rest, "PL25 the words beside them, LOAD's too, are not touched");
    is(PL_MENU, ".... ...*"); t_calls = t_logged = 0; for (int i = 0; i < 100; i++) h_mode();
    CHECK(t_calls == 100 && !t_logged, "PL26 the player's own function runs once a round, and its screen task never logs");

    /* another player, or another mod in that place */
    static const uint32_t CODE[][2] = MODE_IND_CODE; int no = 1; t_installs = 0;
    for (t_wrong = 0; t_wrong < (int)(sizeof CODE / sizeof *CODE); t_wrong++) no &= xrr_mod_pagelights.init() != 0;
    CHECK(no && !t_installs, "PL27 a word that is not stock: refused, and nothing is hooked");
    t_wrong = -1; t_refuse = 1; CHECK(xrr_mod_pagelights.init() != 0, "PL28 the hook is refused: so is the module");
    RESULT();
}
