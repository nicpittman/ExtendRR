/* warn_text.c -- ExtendRR, warnings: every message the player has, what it means, and who shows it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * From the player's own tables (firmware 1.08, CODE): 70 caution objects and the texts of its drawing code; the numbers are those its
 * screen code works with. None was provoked on a unit. `ours` is the one place that says who shows a message:
 *   1  it only tells something. Our strip has the player's words and one plain line, on every screen of ours.
 *   0  it asks, it waits for a key or for the power switch, or it belongs to a page of its own. Our screen goes away and the player's
 *      picture is seen, with its own keys. So does every number that is not in this table.
 * What the strip says is what the player says: its words are read from it at start (platform/stocktext.h), they are not in here. The
 * words here are ours. They are said when the player's could not be read, and in Studio. Those in (brackets) are never shown: they
 * only tell a reader which message it is. Which words stand over a deck is known to CDJ View (cdjfeed.c); here is only what they mean.
 */
#include <stdio.h>
#include "warn_int.h"

#define INFO XRR_WARN_INFO
#define ATT  XRR_WARN_ATTENTION
#define ERR  XRR_WARN_ERROR
static const struct warn_text T[] = {
    /* what   number ours grade stays words (ours, for when the player's cannot be read), plain words */
    /* ---- the bar along the top: USB, the computer, recording ---- */
    { WT_LINE, 200, 1, ERR,  1, "E-7020: USB PORT FAULT",          "The USB port for the computer has a fault. Unplug its cable." },
    { WT_LINE, 201, 1, ERR,  1, "E-8307: STICK NOT READ",          "The stick cannot be read. Insert it again, or use another stick." },
    { WT_LINE, 202, 1, ERR,  1, "E-8309: NO COMPUTER",             "The computer does not answer. Check its cable." },
    { WT_LINE, 203, 1, ERR,  1, "E-8709: PLAYER FAULT",            "The player reports a fault. Restart the player." },
    { WT_LINE, 204, 1, ERR,  1, "STICK NOT READ",                  "Use another stick. The player reads FAT32." },
    { WT_LINE, 205, 1, ERR,  1, "STICK FULL",                      "The stick is full. The recording has stopped." },
    { WT_LINE, 206, 1, ERR,  1, "STICK LOCKED",                    "This stick is write-protected. Nothing can be saved on it." },
    { WT_LINE, 207, 1, ERR,  1, "TOO MANY RECORDINGS",             "This stick has the most recordings it can hold. Delete some." },
    { WT_LINE, 208, 1, ERR,  1, "RECORDING FAILED",                "The recording failed. Check the stick." },
    { WT_LINE, 209, 1, ERR,  1, "E-8307: NO ANSWER",               "The USB device does not answer. Remove it and insert it again." },
    { WT_LINE, 210, 1, ERR,  1, "E-8307: WRONG KIND OF DEVICE",    "The player cannot use this USB device." },
    { WT_LINE, 211, 1, ERR,  1, "E-8307: NO HUBS",                 "Insert the stick in the player, not in a hub." },
    /* ---- the box in the middle: those that go away by themselves ---- */
    { WT_BOX,  200, 1, ERR,  1, "No answer from the library.",     "The computer's library does not answer." },
    { WT_BOX,  302, 1, INFO, 1, "The tag list is full.",        "Remove a song from it first." },
    { WT_BOX,  304, 1, INFO, 1, "The new playlist is saved.",      NULL },
    { WT_BOX,  305, 1, ERR,  1, "The new playlist was not saved.", "Check that the stick is not full or locked." },
    { WT_BOX,  306, 1, ATT,  1, "SYNC needs a beat grid.",         "This song has no beat grid." },
    { WT_BOX,  307, 1, ATT,  1, "No library on this stick.",       "This stick has no library. You can still play from its folders." },
    { WT_BOX,  308, 1, INFO, 1, "All settings are back to their defaults.",  NULL },
    { WT_BOX,  309, 1, INFO, 1, "The tag list was not deleted.", NULL },
    { WT_BOX,  310, 1, INFO, 1, "The playlist was not deleted.", NULL },
    { WT_BOX,  311, 1, ATT,  1, "QUANTIZE needs a beat grid.",     "This song has no beat grid." },
    { WT_BOX,  312, 1, ATT,  1, "This song cannot start now.",     "A deck is in an emergency loop. Load on the other deck." },
    { WT_BOX,  313, 1, INFO, 1, "Move TEMPO to match the BPM you hear.", "The slider works again from there." },
    { WT_BOX,  314, 1, INFO, 1, "TEMPO range changed. Move TEMPO to match the BPM you hear.", NULL },
    { WT_BOX,  316, 1, INFO, 1, "Choose a deck: DECK 1/2.",        NULL },
    { WT_BOX,  317, 1, INFO, 1, "Your settings are saved on the stick.", NULL },
    { WT_BOX,  318, 1, INFO, 1, "The player has your settings now.", NULL },
    { WT_BOX,  320, 1, ERR,  1, "Your settings were not read.",    NULL },
    { WT_BOX,  321, 1, ERR,  1, "Your settings were not saved.",   "Check that the stick is not full or locked." },
    { WT_BOX,  325, 1, ATT,  1, "LOAD LOCK is on. Stop this deck first.", "LOAD LOCK is on: stop the deck, then press LOAD again." },
    { WT_BOX,  329, 1, INFO, 1, "No track filter on this screen.", NULL },
    { WT_BOX,  330, 1, INFO, 1, "The track filter is off.",            NULL },
    /* ---- the box in the middle: those that ask or wait ---- */
    { WT_BOX,  300, 0, ATT,  1, "(settings are back to their defaults: restart)", NULL },
    { WT_BOX,  301, 0, ERR,  1, "(USB fault: unplug the device)",    NULL },
    { WT_BOX,  303, 0, ERR,  1, "(player fault: restart)",         NULL },
    { WT_BOX,  315, 0, INFO, 1, "(LINK needs a computer)",         NULL },
    { WT_BOX,  319, 0, INFO, 1, "(settings on the stick: load them?)", NULL },
    { WT_BOX,  322, 0, ATT,  1, "(this deck is playing: load anyway?)", NULL },
    { WT_BOX,  323, 0, ATT,  1, "(restart)",                       NULL },
    { WT_BOX,  324, 0, ATT,  1, "(a computer is connected: load again?)", NULL },
    { WT_BOX,  326, 0, INFO, 1, "(touch screen setup)",            NULL },
    { WT_BOX,  327, 0, INFO, 1, "(save this setting?)",            NULL },
    { WT_BOX,  328, 0, ATT,  1, "(restart needed)",                NULL },
    { WT_BOX,  400, 0, INFO, 1, "(power management off: uses more power)", NULL },
    { WT_BOX,  401, 0, INFO, 1, "(power management)",              NULL },
    /* ---- over a deck. Those without an end stay at the deck itself, on every view of ours; the strip says them once ---- */
    { WT_DECK, 101, 1, ERR,  0, NULL, "The protection chip does not answer. Restart the player." },
    { WT_DECK, 102, 1, ERR,  0, NULL, "This song cannot be played. Load another song on deck %d." },
    { WT_DECK, 103, 1, ERR,  0, NULL, "The player cannot play this file type. Load another song." },
    { WT_DECK, 104, 1, ERR,  0, NULL, "The player cannot play this file type. Load another song." },
    { WT_DECK, 105, 1, ERR,  0, NULL, "The song is no longer on the stick. Load another song." },
    { WT_DECK, 106, 1, INFO, 0, NULL, "The song on deck %d has ended." },
    { WT_DECK, 107, 1, INFO, 0, NULL, "No stick for deck %d." },
    { WT_DECK, 108, 1, INFO, 0, NULL, "The cue or loop is saved on the stick." },
    { WT_DECK, 109, 1, INFO, 0, NULL, "The cue or loop is saved in rekordbox." },
    { WT_DECK, 110, 1, INFO, 0, NULL, "The cue or loop is deleted from the stick." },
    { WT_DECK, 111, 1, INFO, 0, NULL, "The cue or loop is deleted from rekordbox." },
    { WT_DECK, 112, 1, ERR,  0, NULL, "The stick is full. The cue or loop was not saved." },
    { WT_DECK, 113, 1, ERR,  0, NULL, "The computer's drive is full. The cue or loop was not saved." },
    { WT_DECK, 114, 1, ERR,  0, NULL, "This song cannot hold any more cues or loops." },
    { WT_DECK, 115, 1, ERR,  0, NULL, "This song cannot hold any more cues or loops." },
    { WT_DECK, 116, 1, INFO, 0, NULL, "This song has no saved cues or loops." },
    { WT_DECK, 117, 1, INFO, 0, NULL, "No hot cue on this pad." },
    { WT_DECK, 118, 1, INFO, 0, NULL, "Deck %d is preparing the song. Wait a moment." },
    { WT_DECK, 119, 1, INFO, 0, NULL, "Deck %d follows the master deck." },
    { WT_DECK, 120, 1, INFO, 0, NULL, "Deck %d has its own tempo." },
    { WT_DECK, 121, 1, INFO, 0, NULL, "Deck %d cannot reach the master deck's tempo." },
    { WT_DECK, 122, 1, ATT,  1, NULL, "Deck %d is in an emergency loop. Load a song on deck %o." },
    { WT_DECK, 123, 1, INFO, 0, NULL, "Deck %d is loading a song." },
    { WT_DECK, 124, 1, INFO, 0, NULL, "Deck %d has the master deck's tempo." },
    { WT_DECK, 125, 1, INFO, 0, NULL, "No song on deck %d." },
    { WT_DECK, 126, 1, INFO, 0, NULL, "Deck %d cannot do that now." },
    { WT_DECK, 127, 1, INFO, 0, NULL, "The loop is at its longest." },
    { WT_DECK, 128, 1, INFO, 0, NULL, "That cue point is outside the loop." },
    { WT_DECK, 129, 1, INFO, 0, NULL, "Deck %d plays in reverse." },
    { WT_DECK, 130, 1, INFO, 0, NULL, "Deck %d plays in reverse." },
    { WT_DECK, 131, 1, INFO, 0, NULL, "Channel %d now plays its LINE input." },
    { WT_DECK, 132, 1, INFO, 0, NULL, "Channel %d now plays its PHONO input." },
    { WT_DECK, 133, 1, INFO, 0, NULL, "Channel %d plays the deck again." },
    { WT_DECK, 134, 1, INFO, 0, NULL, "Touch search is off while deck %d plays." },
    { WT_DECK, 135, 1, INFO, 0, NULL, "No stick is plugged in." },
};
#define N_T ((int)(sizeof T / sizeof *T))
const struct warn_text *warn_text_at(int i) { return i >= 0 && i < N_T ? &T[i] : NULL; }
const struct warn_text *warn_text(int what, int number)
{
    for (int i = 0; i < N_T; i++) if (T[i].what == what && T[i].number == number) return &T[i];
    return NULL;
}
/* Over our song list: only what the DJ needs at once. A song or a stick in trouble, and why the SYNC or QUANTIZE just pressed does nothing. The rest is
 * said there already, by the list itself (LOAD LOCK, 325) or at the deck in its foot (END, NOT LOADED, SYNC ON) */
int warn_text_now(int what, int number)
{
    const struct warn_text *t = warn_text(what, number);
    return t && (t->grade == ERR || (what == WT_DECK && number == 122) || (what == WT_BOX && (number == 306 || number == 311 || number == 312)));
}
void warn_text_fill(char *o, unsigned n, const char *plain, int deck)
{
    unsigned k = 0;
    for (; plain && *plain && k + 1 < n; plain++) {
        if (*plain == '%' && (plain[1] == 'd' || plain[1] == 'o') && deck) { o[k++] = (char)('0' + (plain[1] == 'd' ? deck : 3 - deck)); plain++; }
        else o[k++] = *plain;
    }
    if (n) o[k] = 0;
}
