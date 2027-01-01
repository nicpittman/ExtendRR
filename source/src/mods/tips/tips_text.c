/* tips_text.c -- ExtendRR: every text of the tips, in one place. To change a word, change it here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Voice: short, friendly, plain. Capitals only for what is printed on the player, and TURN and PUSH for its big knob.
 * The same thing has the same word on every screen. No jokes in a set.
 *
 * A row says: on these screens, this key does this. It is used twice: on the sheet that a held SHIFT shows, and, where it has
 * a place in the line, in the one line a screen opens with. So the two can never say different things. The last column says
 * when the row is right: a key that this version does not have, or that is switched off, is never named.
 * What SHIFT does everywhere stands in menu/buttons.c (btn_all); the sheet takes it from there. A row here with the same key goes first.
 * A key that begins with = is no key but what it does, in the words of that table ("=Search"): the button that does it now is shown
 * (ask/btnnamed.h), so a button that moves there moves here too. A key of one screen only stands here as it is printed.
 *
 * tests/host_tips_test.c checks widths, words and double keys; studio/tips.html shows it all as a list.
 */
#include <stddef.h>
#include "tips_int.h"

/* ------------------------------- the screens ------------------------------ */
const struct tips_screen tips_screens[TS_N] = {
    [TS_STOCK]        = { "PLAY SCREEN",       "" },
    [TS_STACKED]      = { "CDJ VIEW",          "STACKED" },
    [TS_SINGLE]       = { "CDJ VIEW",          "SINGLE" },
    [TS_DOUBLE]       = { "CDJ VIEW",          "DOUBLE" },
    [TS_VERTICAL]     = { "CDJ VIEW",          "VERTICAL" },
    [TS_VJ]           = { "VJ VIEW",           "" },                /* and the picture's name */
    [TS_PLAYERS_LIST] = { "STOCK SONG LIST",   "" },
    [TS_PLACES]       = { "SONG LIST",         "" },
    [TS_SONGS]        = { "SONG LIST",         "SONGS" },
    [TS_BEST]         = { "SONG LIST",         "BEST MATCHES" },
    [TS_HISTORY]      = { "SONG LIST",         "HISTORY" },
    [TS_UPNEXT]       = { "SONG LIST",         "UP NEXT" },
    [TS_SEARCH]       = { "SONG LIST",         "SEARCH" },
    [TS_FXPAGE]       = { "FX PAGE",           "" },
    [TS_PRACTICE]     = { "BEATMATCHING",      "" },
    [TS_QUICK]        = { "SETTINGS LINE",    "" },
};
const char tips_with_shift[] = "WITH SHIFT", tips_close[] = "Let go to close";
const char tips_both_off[] = "HOLD both SHIFT: all mods off";

/* -------------------------------- the keys -------------------------------- */
#define ON(s)   (1u << (s))
#define CDJ     (ON(TS_STACKED) | ON(TS_SINGLE) | ON(TS_DOUBLE) | ON(TS_VERTICAL))
#define VIEWS   (CDJ | ON(TS_VJ))
#define DECKS   (VIEWS | ON(TS_STOCK))                       /* where one plays */
#define SONGS   (ON(TS_SONGS) | ON(TS_BEST) | ON(TS_HISTORY) | ON(TS_SEARCH))
#define LIST    (SONGS | ON(TS_PLACES) | ON(TS_UPNEXT))
#define ALL     0xffffffffu
const struct tips_key tips_keys[] = {
    /* screens                      part      line  key               what                     when */
    { ON(TS_STOCK),                 TK_LINE,  1, "=Switch screen",   "Screens",               TW_VIEWS, NULL },
    /* the four best doors first: they have no button of their own that says so */
    { DECKS,                        TK_HERE,  0, "BEAT < + >",       "FX page",               TW_SET, "fx_page" },
    { DECKS,                        TK_HERE,  0, "=Groovebox",       "Groovebox",             TW_SET, "groove" },
    { DECKS & ~ON(TS_VJ),           TK_HERE,  0, "HOLD HOT CUE",     "Sample pad",            TW_HOT, NULL },
    { DECKS,                        TK_HERE,  0, "=Mixer for all decks", "Mixer, all decks", TW_EXTRA, NULL },
    { DECKS,                        TK_HERE,  0, "FADER 1, EQ 1",    "Deck 3",             TW_HAND3, NULL },
    { DECKS,                        TK_HERE,  0, "MIC HI, LOW",      "Deck 3",             TW_MIC3, NULL },
    { CDJ,                          TK_HERE,  0, "TURN",             "Zoom",                  TW_WAVES, NULL },
    { CDJ,                          TK_HERE,  1, "PUSH",             "Settings",              TW_ALWAYS, NULL },
    { CDJ,                          TK_HERE,  0, "=Grid adjust",     "Grid adjust",           TW_RULE, NULL },
    { CDJ,                          TK_HERE,  0, "=Hide or show the panel, or the settings line", "Settings line",        TW_STRIP, NULL },
    { ON(TS_VJ),                    TK_HERE,  1, "TURN",             "Next picture",          TW_VJ_PICS, NULL },
    { ON(TS_VJ),                    TK_HERE,  1, "TURN",             "Zoom",                  TW_VJ_DECKS, NULL },
    { ON(TS_VJ),                    TK_HERE,  0, "PUSH",             "Settings",              TW_ALWAYS, NULL },
    { ON(TS_VJ),                    TK_HERE,  0, "=The panel, or Tracks: full, mini, off", "Tracks",                TW_RULE, NULL },
    { ON(TS_VJ),                    TK_HERE,  0, "INFO",             "Loaded songs",          TW_VJ_DECKS, NULL },
    { ON(TS_VJ),                    TK_LINE,  2, "=Picture, HOLD: save", "Pick a picture",        TW_VJ_PADS, NULL },
    { ON(TS_SINGLE),                TK_HERE,  0, "DECK 1/2",         "Other deck",            TW_ALWAYS, NULL },
    { DECKS,                        TK_HERE,  0, "PADS",             "Play a sound",          TW_SAMPLING, NULL },
    { DECKS,                        TK_HERE,  0, "PADS",             "Stems on, off",         TW_STEMMING, NULL },
    { ON(TS_VJ),                    TK_HERE,  0, "PADS",             "Effect while held",       TW_VJ_PADS, NULL },
    { CDJ,                          TK_HERE,  0, "=The loaded songs", "Loaded songs",          TW_ALWAYS, NULL },
    { ON(TS_VJ),                    TK_HERE,  0, "INFO",             "Loaded songs",          TW_NO_ROW, "vj_sense" },
    { ON(TS_VJ),                    TK_HERE,  0, "=Settings of the picture", "Picture settings",      TW_VJ_PICS, "vj_sense" },
    { DECKS,                        TK_HERE,  0, "=The song list",   "Song list",             TW_OUR_LIST, NULL },
    { DECKS,                        TK_HERE,  0, "=Search",          "Search",                TW_NEW_LIST, NULL },
    { DECKS & ~ON(TS_VJ),           TK_HERE,  0, "HOLD SLIP LOOP",   "Sample pad",            TW_SLIPLOOP, NULL },
    { DECKS & ~ON(TS_VJ),           TK_HERE,  0, "HOLD BEAT JUMP",   "Sample pad",            TW_JUMP, NULL },
    { DECKS & ~ON(TS_VJ),           TK_HERE,  0, "=Stems page, its pads", "Stems",              TW_SET, "stems" },
    { DECKS,                        TK_HERE,  0, "=The menu",        "The menu",             TW_RULE, NULL },
    { DECKS,                        TK_HERE,  0, "=Up Next",         "Up Next",               TW_NO_TAGS, NULL },
    { DECKS,                        TK_HERE,  0, "=The tagged songs", "Tagged songs",          TW_TAGS, NULL },
    { VIEWS,                        TK_HERE,  0, "MENU",             "The menu",             TW_MENU_KEY, NULL },
    { DECKS,                        TK_HERE,  0, "HOLD INFO",        "The menu",             TW_NO_MENU_KEY, NULL },
    { ON(TS_STOCK),                 TK_HERE,  0, "HOLD INFO",        "The menu",             TW_MENU_KEY, NULL },

    { LIST,                         TK_HERE,  1, "TURN",             "Choose",                TW_FILLED, NULL },
    { ON(TS_PLACES),                TK_HERE,  2, "PUSH",             "Open",                  TW_FILLED, NULL },
    { SONGS | ON(TS_UPNEXT),        TK_HERE,  2, "PUSH",             "Load, list stays",      TW_FILLED, NULL },
    { ON(TS_UPNEXT),                TK_HERE,  0, "SHIFT + TURN",     "Move the song",         TW_FILLED, NULL },
    { SONGS | ON(TS_UPNEXT),        TK_HERE,  0, "LOAD 1/2",         "Load that deck",        TW_FILLED, NULL },
    { LIST,                         TK_HERE,  3, "=Song details", "Details",               TW_FILLED, NULL },
    { SONGS | ON(TS_UPNEXT),        TK_HERE,  0, "=Preview in the headphones", "Preview",              TW_SET, "preview" },
    { LIST,                         TK_HERE,  0, "=One step back",             "Back",         TW_ALWAYS, NULL },
    { LIST & ~ON(TS_UPNEXT),        TK_HERE,  0, "TAG TRACK",        "Add to Up Next",        TW_NO_TAGS, NULL },
    { LIST & ~ON(TS_UPNEXT),        TK_HERE,  0, "=Tag the song",   "Tag or untag",          TW_TAGS, NULL },
    { LIST & ~ON(TS_UPNEXT),        TK_HERE,  0, "HOLD TAG TRACK",   "To Up Next",            TW_TAGS, NULL },
    { LIST & ~ON(TS_UPNEXT),        TK_HERE,  0, "HOLD TAG LIST",    "Up Next",               TW_TAGS, NULL },
    { ON(TS_UPNEXT),                TK_HERE,  0, "TAG TRACK",        "Remove",           TW_NO_TAGS, NULL },
    { ON(TS_UPNEXT),                TK_HERE,  0, "TAG TRACK",        "Tag or untag",          TW_TAGS, NULL },
    { ON(TS_UPNEXT),                TK_HERE,  0, "HOLD TAG TRACK",   "Remove",           TW_TAGS, NULL },
    { LIST,                         TK_HERE,  0, "=List menu",       "List menu",             TW_NEW_LIST, NULL },
    { LIST,                         TK_HERE,  0, "=The main menu",   "Main menu",             TW_NEW_LIST, NULL },
    { ON(TS_SONGS),                 TK_HERE,  0, "TRACK MARK",       "Filters",               TW_FILTERS, NULL },
    { ON(TS_SONGS),                 TK_HERE,  0, "TRACK MARK",       "Song map",              TW_GALAXY, NULL },
    { ON(TS_SONGS),                 TK_HERE,  0, "HOLD TRACK MARK",  "Filters",               TW_FILTERS_HELD, NULL },
    { LIST,                         TK_HERE,  0, "=Jump by letters", "By letters",            TW_NEW_LIST, NULL },
    { LIST,                         TK_HERE,  0, "=Back to the top",      "To the top",            TW_NEW_LIST, NULL },
    { ON(TS_UPNEXT),                TK_SHIFT, 0, "TAG TRACK",        "Remove",           TW_OLD_LIST, NULL },
    { ON(TS_PLAYERS_LIST),          TK_LINE,  1, "=Add to Up Next",  "Add to Up Next",       TW_QUEUE, NULL },
    { ON(TS_PLAYERS_LIST),          TK_SHIFT, 0, "TAG TRACK",        "Add to Up Next",        TW_QUEUE, NULL },

    { ON(TS_FXPAGE),                TK_HERE,  0, "TURN",             "Choose",                TW_ALWAYS, NULL },
    { ON(TS_QUICK),                 TK_HERE,  0, "TURN",             "Change the value",      TW_ALWAYS, NULL },
    { ON(TS_FXPAGE),                TK_HERE,  0, "PUSH",             "Set it",               TW_NO_ROW, "fx_chains" },
    { ON(TS_FXPAGE),                TK_HERE,  0, "PUSH",             "On, off",               TW_ROW, "fx_chains" },
    { ON(TS_FXPAGE),                TK_HERE,  0, "BACK",             "Back",        TW_ALWAYS, NULL },
    { ON(TS_FXPAGE),                TK_SHIFT, 0, "TURN",             "More effects",              TW_ALWAYS, NULL },
    { ON(TS_PRACTICE),              TK_HERE,  0, "TURN",             "Level",                 TW_ALWAYS, NULL },
    { ON(TS_PRACTICE),              TK_SHIFT, 0, "BACK",             "End Beatmatching",      TW_ALWAYS, NULL },
    { ON(TS_QUICK),                 TK_HERE,  0, "PUSH",             "Next setting",          TW_ALWAYS, NULL },
    { ON(TS_QUICK),                 TK_HERE,  0, "BEAT < >",         "Change the value",             TW_RULE, NULL },
    { ON(TS_QUICK),                 TK_HERE,  0, "BACK",             "Back",        TW_ALWAYS, NULL },

    { DECKS,                        TK_SHIFT, 0, "SYNC",             "Window, HOLD: off",     TW_AUTOMIX, NULL },
    { DECKS,                        TK_SHIFT, 0, "SYNC",             "Automix, Radio",        TW_NO_AUTOMIX, NULL },
    { ALL,                          TK_LINE,  9, "=What SHIFT does here", "Buttons",              TW_SET, "shift_help" },      /* last in every line */
};
const int tips_nkeys = (int)(sizeof tips_keys / sizeof *tips_keys);

/* ------------------------------ at the right moment ------------------------ */
const struct tips_moment tips_moments[TM_N] = {
    [TM_NO_STEMS]   = { "", "No stems for this song: OverCue can add them", 0 },              /* BEAT LOOP was held */
    [TM_SLIDER]     = { "", "TEMPO is locked: move the slider clearly to unlock it", 0 },           /* Slider guard */
    [TM_NO_PHRASES] = { "", "No phrases in this song: rekordbox can add them", 0 },           /* Sections is on */
    [TM_STOCK_LIST] = { "", "This is the stock list. BROWSE: ExtendRR list", 0 },            /* Song list is ExtendRR, and this one opened */
    [TM_BACK_CDJ]   = { "SHIFT + TURN", "CDJ VIEW", 1 },              /* SHIFT + BACK left a view for the stock screen: the way back, each time */
    [TM_BACK_VJ]    = { "SHIFT + TURN", "CDJ, VJ VIEW", 1 },
    [TM_WAY_OUT]    = { "=Close, again: stock decks", NULL, 1 },         /* BACK alone, in a view. NULL: in the words the sheet has for it */
};

/* ------------------------------ where nothing is --------------------------- */
const char *const tips_empty[TE_N] = {
    [TE_LIST]       = "THIS LIST IS EMPTY",
    [TE_LIST_HOW]   = "BACK: back",
    [TE_DECK]       = "NO SONG: BROWSE, THEN LOAD",
    [TE_FOLDER_HOW] = "BACK: back",
};
