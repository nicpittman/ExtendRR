/* pagelights.c -- ExtendRR: BROWSE, TAG LIST, INFO, MENU and the source buttons light for the page on top.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player knows only its own pages. Under one of ours it still thinks that the decks are up, so all of these stay dark.
 * Its screen task (Ui_CycleTask, every 16 ms) calls ModeIndicator, which writes one word for each button; PlayInfoDataUpdate
 * then copies them for the light thread, which makes the lamps (ui::BrowseUiIfDpl::onLedStatAsked 0x2af6f4). We correct
 * those words between the two, on the same task. The light code stays the player's own, and there is one writer, so
 * nothing can flicker. A source that blinks (a stick being read or just put in) keeps blinking. The lamp in the USB STOP
 * button is not one of these: ui::UsbStorageManager lights it from the stick alone, whatever page is up.
 * With no page of ours, a box of the player on top, sleep or All mods OFF, the words stay as stock wrote them, from the
 * next round on. Evidence: CODE and tests; *unconfirmed* on a unit.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../../ask/menu.h"
#include "../sleep/sleep_deep.h"
#include "pagelights.h"
#include "../../ask/listen.h"

XRR_MAY_LACK(xrr_listen_lamp);  /* ask/listen.h */
static void (*g_orig)(void);
static int g_page;                               /* PL_ bits; the menu thread writes, the player's screen task reads */

#ifndef PL_WORDS
#define PL_WORDS ((volatile uint32_t *)(uintptr_t)MODE_LED)
#endif

void xrr_page_lights(void)
{
    int page = xrr_menu_page();
    const int l = page & (PL_BROWSE | PL_TAGLIST) && xrr_listen_lamp ? xrr_listen_lamp() : 0;
    if (l) page |= l == 2 ? PL_PLAYS : PL_PREVIEW;       /* rekordbox: lit = it plays the song under the cursor, blinks = it does */
    if (page == g_page) return;                  /* the only one that writes it */
    __atomic_store_n(&g_page, page, __ATOMIC_RELEASE);
    xrr_log("PAGE_LIGHT%s%s%s%s%s%s%s", page & PL_BROWSE ? " BROWSE" : "", page & PL_TAGLIST ? " TAG LIST" : "", page & PL_INFO ? " INFO" : "",
            page & PL_MENU ? " MENU" : "", page & PL_USB1 ? " USB1" : "", page & PL_USB2 ? " USB2" : "", page ? "" : " stock");
}

static void h_mode(void)
{
    static const struct { uint8_t word, lamp; } PAGE[] = { { MODE_LED_BROWSE, PL_BROWSE }, { MODE_LED_TAGLIST, PL_TAGLIST }, { MODE_LED_INFO, PL_INFO }, { MODE_LED_MENU, PL_MENU } },
        SOURCE[] = { { MODE_LED_REKORDBOX, PL_PREVIEW }, { MODE_LED_MIDI, 0 }, { MODE_LED_USB1, PL_USB1 }, { MODE_LED_USB2, PL_USB2 } };
    CALL(void (*)(void), g_orig)();
    const int page = __atomic_load_n(&g_page, __ATOMIC_ACQUIRE);
    if (!page || !xrr_mods_on() || xrr_sleep_dark()) return;       /* none of ours is up: one word was read, that is all. Nothing here waits, asks for memory or writes a file */
    volatile uint32_t *w = PL_WORDS;
    for (int i = 0; i < 4; i++) {
        w[PAGE[i].word] = (page & PAGE[i].lamp) != 0;
        if (w[SOURCE[i].word] <= 1) w[SOURCE[i].word] = (page & SOURCE[i].lamp) != 0;      /* 3, 4: it blinks */
    }
    if (page & PL_PLAYS && w[MODE_LED_REKORDBOX] <= 1) w[MODE_LED_REKORDBOX] = xrr_now_ms() / 250 & 1;
}

static int page_init(void)
{
    static const uint32_t CODE[][2] = MODE_IND_CODE;         /* where it keeps the words: the two after the hook, and the address */
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t v;
        if (rrp_peek_word(CODE[i][0], &v) || v != CODE[i][1]) { xrr_log("PAGE_LIGHTS REFUSED 0x%x is not stock -- the lamps stay the player's", CODE[i][0]); return -1; }
    }
    if (xrr_inline_hook(A_MODE_IND, MODE_IND_W0, MODE_IND_W1, (void *)h_mode, (void **)&g_orig)) {
        xrr_log("PAGE_LIGHTS REFUSED ModeIndicator is not stock -- the lamps stay the player's");
        return -1;
    }
    return 0;
}

const xrr_module xrr_mod_pagelights = { .name = "pagelights", .def_on = 1, .init = page_init };
