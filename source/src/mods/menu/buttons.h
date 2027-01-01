/* buttons.h -- ExtendRR: every button of ours, in one table (buttons.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Who reads it: the rows of the menu (each shows its button), the list under a held SHIFT (shift.c), and the page "Buttons".
 * So they cannot say different things. A new button gets its line there and nowhere else.
 * All on the menu thread.
 */
#ifndef XRR_BUTTONS_H
#define XRR_BUTTONS_H
#include <stddef.h>
#include <stdint.h>

enum { BT_TAP, BT_HOLD, BT_SHIFT, BT_SHIFT_HOLD, BT_BOTH };        /* alone, held, with SHIFT, held with SHIFT, two at once */
enum { AT_NONE, AT_ALL, AT_DECKS, AT_CDJ, AT_VJ, AT_LIST, AT_MENU, AT_N };         /* the screens where it holds. NONE: not on the page, only under SHIFT */
enum { IF_ALWAYS, IF_RULE, IF_STOCK, IF_TAGS, IF_NO_TAGS, IF_OTHER, IF_GALAXY, IF_NO_GALAXY };        /* RULE: screen_keys = extendrr, STOCK: = stock; TAGS: RULE, and the tag list is ours; OTHER: RULE, and that screen is on STOCK; GALAXY: RULE, and the song list has a map */
enum { C_LIST, C_GO, C_DECK, C_KNOB, N_COL, C_NONE = N_COL };      /* its column under SHIFT */
/* when it stands under SHIFT (shift.c stands); L_: only over the song list */
enum { SCREENS = 1, QUICK, BACK_TO, LEAVE, UPNEXT, MENU, S_MENU, S_LIST, S_TAGS, S_INFO, LIZ, ROLL, VJ, SAMP, SAMP_OFF, GROOVE, HAND, HAND3, EQ3, CH3, SETTING, L_TURN, L_PUSH, L_TAG, L_DECKC, L_UPNEXT, L_CLOSE, OTHER };

typedef struct {
    uint8_t how, col, when;                  /* BT_, C_, and when; C_NONE: it does not stand under SHIFT */
    uint8_t at, holds;                       /* AT_, IF_ */
    const char *key, *what;                  /* as printed on the player; what it does, short */
    const char *set;                         /* the setting that has to be ON for it, by its name in ExtendRR.txt; NULL = none */
    const char *row;                         /* the row that shows it: a setting's name or a label; NULL = that of set; "" = none */
} btn;
#define BTN_MOST 128
extern const btn btn_all[];
extern const int btn_n;

void btn_hint(const btn *b, char *o, size_t n);       /* the same, short enough for a row of the menu */
void btn_text(const btn *b, char *o, size_t n);       /* "SHIFT + SYNC", "HOLD SLIP LOOP": the one form, everywhere */
#define BTN_X 88                                 /* the row's button ends so far left of the row's end, in both sizes; a long value or a long name moves it */
static inline int btn_end(int fixed, int value, int name, int w)       /* name: where the row's name ends, value: where its value begins, w: the button. 0 = no room for it */
{
    int e = value - 12 < fixed ? value - 12 : fixed, left = value - name - w;
    return e - w >= name + 8 ? e : left >= 8 ? value - left / 2 : 0;      /* tight: in the middle between the two */
}
const btn *btn_of_row(int i) __attribute__((weak));       /* the button of row i of settings.h, NULL = it has none. Weak: a test of the pictures can do without */
const char *btn_what(const btn *b);              /* what it does, without a feature that this build does not have */
int  btn_row(const btn *b);                  /* and back: its row, -1 = none on any page */
int  btn_other(const btn *b);                /* the rule holds and its screen is on STOCK: with SHIFT it is ours (keyrule.h) */
int  btn_there(const btn *b);                /* this build has it, and it holds with the key rule as it is now */
int  btn_goes(void) __attribute__((weak));                         /* the page "Buttons": the row PUSH goes to, -1 = none */
#endif
