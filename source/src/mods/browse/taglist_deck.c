/* taglist_deck.c -- ExtendRR: TAG LIST (taglist.h): TAG TRACK on the decks, with no list open. The song on the deck goes on the list, or off it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Which deck: the one the player's own screen works on. LOAD changes it, and so does DECK 1/2. The message has the song's title and its
 * deck, and the same key takes it off again, so a wrong one is seen and put right. With SHIFT the key is the player's.
 */
#include "taglist.h"
#include "../../platform/stockui.h"
#include "../../ask/warn.h"
#include "../deckc/deckc.h"

XRR_MAY_LACK(xrr_warn_say);
/* deck 3, if it says so: 1 = the hands are on it, and this is its song (id 0: it has none) */
XRR_MAY_LACK(xrr_deckc_hands_song);

static int g_on, g_ask;                          /* tag_list as the worker found it; presses that nobody has looked at */

int xrr_tag_deck_key(void)                       /* key thread. 1 = the press is ours */
{
    if (!__atomic_load_n(&g_on, __ATOMIC_ACQUIRE) || rrp_stock_play_screen() != 1) return 0;
    __atomic_add_fetch(&g_ask, 1, __ATOMIC_ACQ_REL);
    return 1;
}

static void say(int deck, const char *words, const char *plain)
{
    const struct xrr_warn w = { "tagged", XRR_WARN_INFO, deck, words, plain, 2500 };
    if (xrr_warn_say) xrr_warn_say(&w);
}
static void title_of(int kind, uint32_t id, char *o, size_t cap)
{
    int ti; size_t n = 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    const char *t = l && (ti = brw_lib_find(l, id)) >= 0 ? l->pool + l->t[ti].title : "";
    while (n < cap - 1 && t[n]) { o[n] = t[n]; n++; }
    if (t[n]) while (n && ((unsigned char)t[n] & 0xc0) == 0x80) n--;             /* not in the middle of a letter */
    pthread_mutex_unlock(&g_lib_mx);
    o[n] = 0;
}
void brw_tag_deck(void)
{
    __atomic_store_n(&g_on, brw_tag_on(), __ATOMIC_RELEASE);
    if (!(__atomic_exchange_n(&g_ask, 0, __ATOMIC_ACQ_REL) & 1)) return;         /* two quick ones: on and off */
    uint32_t st = 0, id = 0; int kind = 0, d = 2; char title[63];          /* d: 2 = deck 3 */
    if (!xrr_deckc_hands_song || !xrr_deckc_hands_song(&kind, &id)) {
        kind = 0; id = 0; d = rrp_stock_active_deck();
        if (d < 0) d = 0;
        if (rrp_deck_rec(d, &st, &kind, &id) || rrp_deck_bare(st)) id = 0;
    }
    if (!id) { say(d + 1, "NO SONG TO TAG", "Load a song, or press DECK 1/2 for the other deck"); return; }
    brw_tag_start();
    const int r = brw_tag_song(kind, id, 0);
    title_of(kind, id, title, sizeof title);
    say(d + 1, r == TAG_ADDED ? "+ TAGGED" : r == TAG_REMOVED ? "REMOVED FROM TAG LIST" : r == TAG_FULL ? "TAG LIST IS FULL" : "CANNOT TAG THIS SONG",
        r == TAG_NONE ? "The song is not in the library of a stick" : title);
}
