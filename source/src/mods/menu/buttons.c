/* buttons.c -- ExtendRR: every button of ours, in one table, and the page "Buttons" that lists them (see buttons.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The order here is the order under SHIFT; the page sorts by button. Words: TURN and PUSH for the big knob, HOLD for held,
 * a button's name in capitals as it is printed on the player.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../ui/ui.h"
#include "../../ask/look.h"
#include "../../ask/menu.h"
#include "../../ask/page.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"
#include "buttons.h"
#include "../../core/features.h"
#include "../browse/browse.h"
#include "../../ask/rows.h"
#include "keyrule.h"

#define SH(col, when, at, holds, key, what, set, row) { BT_SHIFT, col, when, at, holds, key, what, set, row }
#define ONE(how, at, holds, key, what, set, row)      { how, C_NONE, 0, at, holds, key, what, set, row }
const btn btn_all[] = {
    /* ---- with SHIFT ---- */
    SH(C_LIST, L_TURN,   AT_NONE,  IF_ALWAYS, "TURN",         "",                     NULL, ""),          /* the list says what they do in it now */
    SH(C_LIST, L_PUSH,   AT_NONE,  IF_ALWAYS, "PUSH",         "",                     NULL, ""),
    SH(C_LIST, L_TAG,    AT_LIST,  IF_STOCK,  "TAG TRACK",    "Add to Up Next",       NULL, ""),
    SH(C_LIST, L_DECKC,  AT_LIST,  IF_ALWAYS, "LOAD",         "Load on Deck 3",        "deckc", "Number of decks"),
    SH(C_GO,   SCREENS,  AT_DECKS, IF_ALWAYS, "TURN",         "Switch screen",        NULL, "view"),
    SH(C_GO,   QUICK,    AT_CDJ,   IF_ALWAYS, "PUSH",         "Settings line",        NULL, "CDJ View"),
    SH(C_GO,   MENU,     AT_ALL,   IF_STOCK,  "MENU",         "The menu",             NULL, ""),          /* these two groups: where the key rule holds the second (keyrule.h), else the first */
    SH(C_GO,   S_MENU,   AT_ALL,   IF_RULE,   "MENU",         "Stock menu",           NULL, ""),
    SH(C_GO,   BACK_TO,  AT_NONE,  IF_STOCK,  "BROWSE",       "Last screen",          NULL, ""),
    SH(C_GO,   S_LIST,   AT_ALL,   IF_RULE,   "BROWSE",       "Stock list",           NULL, "Stock song list"),
    SH(C_GO,   LEAVE,    AT_NONE,  IF_ALWAYS, "BACK",         "Stock decks",          NULL, ""),
    SH(C_GO,   SAMP_OFF, AT_NONE,  IF_ALWAYS, "BACK",         "Pads: hot cues",       NULL, ""),
    SH(C_GO,   GROOVE,   AT_NONE,  IF_ALWAYS, "BACK",         "Hide Groovebox",       NULL, ""),
    SH(C_GO,   UPNEXT,   AT_DECKS, IF_STOCK,  "TAG LIST",     "Up Next",              NULL, ""),
    SH(C_GO,   L_UPNEXT, AT_NONE,  IF_STOCK,  "TAG LIST",     "Up Next",              NULL, ""),
    SH(C_GO,   S_TAGS,   AT_ALL,   IF_RULE,   "TAG LIST",     "Stock tags",           NULL, ""),
    SH(C_GO,   L_CLOSE,  AT_NONE,  IF_ALWAYS, "BACK",         "Close the list",       NULL, ""),
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "PLAY",         "Start on the bar",     "launch_bar", NULL),
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "MEMORY",       "Slip",                 "slip", NULL),
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "DELETE",       "Reverse",              "slip", "rev_key"),
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "MASTER TEMPO", "Original BPM",           "tempo_glide", NULL),
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "SYNC",         "Automix, Radio",       "automix_key", "Next song"),
    SH(C_DECK, HAND,     AT_DECKS,  IF_ALWAYS, "VINYL",        "Vinyl mode",           "deckc", ""),       /* without SHIFT it changes the deck */
    SH(C_DECK, HAND3,    AT_DECKS, IF_ALWAYS, "TEMPO",        "Deck 3 headphones",   "deckc", ""),       /* MASTER TEMPO and TEMPO RANGE of the left side, while the hands are on it */
    SH(C_DECK, CH3,      AT_NONE,  IF_ALWAYS, "FADER 1, EQ 1", "Deck 3",           "deckc", ""),       /* also without SHIFT */
    SH(C_DECK, EQ3,      AT_NONE,  IF_ALWAYS, "MIC HI, LOW",  "Deck 3",            "deckc", ""),       /* the same with MIC KNOBS or the crossfader */
    SH(C_DECK, VJ,       AT_VJ,    IF_ALWAYS, "PADS",         "Picture, HOLD: save",   NULL, "vj_pads"),
    SH(C_DECK, SAMP,     AT_NONE,  IF_ALWAYS, "SAMPLE PADS",  "Stop a sound",         NULL, ""),
    SH(C_DECK, GROOVE,   AT_NONE,  IF_ALWAYS, "PADS",         "Single hit, high chord",  NULL, ""),
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "FX ON/OFF",    "Backspin, or end",     "fx_page", NULL),       /* here, for the third column is full */
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "CUE/LOOP CALL <", "FX page",             "call_keys", ""),       /* last: only where the column has room */
    SH(C_DECK, SETTING,  AT_DECKS, IF_ALWAYS, "CUE/LOOP CALL >", "Groovebox",           "call_keys", ""),
    SH(C_KNOB, SETTING,  AT_DECKS, IF_ALWAYS, "LEVEL/DEPTH",  "Beat FX time",         "fxtime", NULL),
    SH(C_KNOB, SETTING,  AT_DECKS, IF_ALWAYS, "AUX",          "Brake time",           "slip", "Brake deck 1"),
    SH(C_KNOB, LIZ,      AT_ALL,   IF_ALWAYS, "INFO",         "Instant sample",       NULL, "Instant Sample"),
    SH(C_KNOB, SETTING,  AT_ALL,   IF_ALWAYS, "REC",          "Screenshot",           "browse", "Screenshot"),
    SH(C_KNOB, S_INFO,   AT_ALL,   IF_RULE,   "INFO",         "Stock info",           NULL, ""),
    SH(C_KNOB, SETTING,  AT_DECKS, IF_ALWAYS, "COLOR FX",     "FX page",              "fx_page", NULL),
    SH(C_KNOB, SETTING,  AT_DECKS, IF_ALWAYS, "CH SELECT",    "FX on MIC/AUX",        "mixer", NULL),
    SH(C_KNOB, ROLL,     AT_DECKS, IF_ALWAYS, "MASTER",       "Rickroll",             "rickroll_key", NULL),
    /* ---- the four moves ---- */
    ONE(BT_TAP,        AT_ALL,   IF_ALWAYS,  "TURN",          "Move, or change a value",    NULL, ""),
    ONE(BT_TAP,        AT_ALL,   IF_ALWAYS,  "PUSH",          "Choose, open or start",             NULL, ""),
    ONE(BT_TAP,        AT_ALL,   IF_ALWAYS,  "BACK",          "One step back",                 NULL, ""),
    ONE(BT_SHIFT,      AT_MENU,  IF_ALWAYS,  "TURN",          "The next heading",           NULL, ""),
    ONE(BT_SHIFT,      AT_ALL,   IF_ALWAYS,  "BACK",          "Close, again: stock decks",  NULL, ""),
    ONE(BT_TAP,        AT_CDJ,   IF_ALWAYS,  "TURN",          "Zoom the waveforms", NULL, "cdjview_zoom"),
    ONE(BT_TAP,        AT_CDJ,   IF_ALWAYS,  "PUSH",          "Settings, on Layout",           NULL, "cdjview_layout"),
    ONE(BT_TAP,        AT_VJ,    IF_ALWAYS,  "PUSH",          "Settings, on Tracks",           NULL, "vj_tracks"),
    ONE(BT_SHIFT,      AT_VJ,    IF_ALWAYS,  "PUSH",          "Settings line",                 NULL, "VJ View"),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "TRACK SEARCH <", "Song in memory: to its start",  "rescue_jump", NULL),
    ONE(BT_HOLD,       AT_CDJ,   IF_ALWAYS,  "PUSH",          "Grid is off: onto the kicks",   "warn_grid", NULL),
    ONE(BT_SHIFT,      AT_LIST,  IF_GALAXY,  "TURN",          "Song map: the other way",       NULL, "galaxy_knob"),
    ONE(BT_HOLD,       AT_DECKS, IF_STOCK,   "INFO",          "The menu",                      NULL, ""),
    ONE(BT_TAP,        AT_VJ,    IF_ALWAYS,  "TURN",          "Another picture",               NULL, "vj_picture"),
    ONE(BT_HOLD,       AT_CDJ,   IF_ALWAYS,  "PUSH",          "Grid adjust",                   NULL, "Grid adjust"),
    ONE(BT_HOLD,       AT_LIST,  IF_ALWAYS,  "PUSH",          "Jump by letters",               NULL, ""),
    ONE(BT_HOLD,       AT_LIST,  IF_ALWAYS,  "BACK",          "Back to the top",                    NULL, ""),
    /* ---- the buttons of the screen ---- */
    ONE(BT_TAP,        AT_DECKS, IF_RULE,    "MENU",          "The menu",                      NULL, "menu_screen"),
    ONE(BT_TAP,        AT_LIST,  IF_RULE,    "MENU",          "List menu",                     NULL, ""),
    ONE(BT_HOLD,       AT_LIST,  IF_RULE,    "MENU",          "The main menu",                 NULL, ""),
    ONE(BT_HOLD,       AT_DECKS, IF_RULE,    "MENU",          "Player settings",                NULL, "Player settings"),
    ONE(BT_TAP,        AT_ALL,   IF_RULE,    "BROWSE",        "The song list",                 NULL, "Song list"),
    ONE(BT_HOLD,       AT_ALL,   IF_RULE,    "BROWSE",        "Search",                        NULL, ""),
    ONE(BT_HOLD,       AT_LIST,  IF_RULE,    "BROWSE",        "Search only the open list",     NULL, ""),
    ONE(BT_TAP,        AT_ALL,   IF_RULE,    "USB 1/2",       "The songs of that stick",       NULL, ""),
    ONE(BT_TAP,        AT_ALL,   IF_TAGS,    "TAG LIST",      "The tagged songs",              NULL, "tag_list"),
    ONE(BT_HOLD,       AT_ALL,   IF_TAGS,    "TAG LIST",      "Up Next",                       NULL, ""),
    ONE(BT_TAP,        AT_ALL,   IF_TAGS,    "TAG TRACK",     "Tag the song",                 NULL, "tag_list"),
    ONE(BT_HOLD,       AT_LIST,  IF_TAGS,    "TAG TRACK",     "Add to Up Next",                NULL, ""),
    ONE(BT_TAP,        AT_LIST,  IF_NO_TAGS, "TAG TRACK",     "Add to Up Next",                NULL, ""),
    ONE(BT_TAP,        AT_ALL,   IF_NO_TAGS, "TAG LIST",      "Up Next",                       NULL, ""),
    ONE(BT_TAP,        AT_CDJ,   IF_RULE,    "INFO",          "The loaded songs",              NULL, "info_screen"),
    ONE(BT_TAP,        AT_VJ,    IF_RULE,    "INFO",          "Settings of the picture",       NULL, "vj_sense"),
    ONE(BT_TAP,        AT_LIST,  IF_RULE,    "INFO",          "Song details",            NULL, ""),
    ONE(BT_TAP,        AT_MENU,  IF_ALWAYS,  "INFO",          "The guide to this row",         NULL, "Guide"),
    ONE(BT_TAP,        AT_CDJ,   IF_ALWAYS,  "TRACK MARK",    "Hide or show the panel, or the settings line", NULL, ""),
    ONE(BT_TAP,        AT_VJ,    IF_ALWAYS,  "TRACK MARK",    "The panel, or Tracks: full, mini, off",    NULL, "vj_tracks"),
    ONE(BT_TAP,        AT_LIST,  IF_NO_GALAXY, "TRACK MARK",  "Filters, again: the songs",     NULL, ""),
    ONE(BT_TAP,        AT_LIST,  IF_GALAXY,  "TRACK MARK",    "Song map, again: the list",     NULL, "galaxy"),
    ONE(BT_HOLD,       AT_LIST,  IF_GALAXY,  "TRACK MARK",    "Filters, on the map: arrange",  NULL, ""),
    ONE(BT_TAP,        AT_LIST,  IF_ALWAYS,  "BEAT < >",      "List menu, Sort by: next order",                 NULL, ""),
    ONE(BT_HOLD,       AT_LIST,  IF_ALWAYS,  "CUE/LOOP CALL >", "Preview in the headphones", "preview", NULL),
    /* ---- the buttons for playing ---- */
    ONE(BT_BOTH,       AT_DECKS, IF_ALWAYS,  "BEAT < >",      "FX page",                       "fx_page", ""),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "VINYL",         "Extra deck of that side, and back",   "deckc", "deckc_vinyl"),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "DECK 1/2",      "Choose deck 1, 2, 3 or 4",   "deckc", "deckc_hand"),
    ONE(BT_HOLD,       AT_DECKS, IF_ALWAYS,  "DECK 1/2",      "Mixer for all decks",          "deckc", "deckc_fader"),
    ONE(BT_HOLD,       AT_DECKS, IF_ALWAYS,  "SYNC",          "Move the Deck 3 song to deck 1 or 2",  "deckc", ""),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "FADER 1",       "Deck 3, after VINYL",   "deckc", ""),        /* the hands are on 3: these are its own, too (deckc/dc_left.c) */
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "EQ 1, TRIM 1",  "Deck 3, after VINYL",   "deckc", ""),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "PHONES CUE 1",  "Deck 3, when the left side controls it",   "deckc", ""),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "MIC EQ",        "Extra decks, on MIC KNOBS",     "deckc", ""),
    ONE(BT_SHIFT,      AT_DECKS, IF_ALWAYS,  "LOAD 2",        "Deck 4, with 4 DECKS",       "deckc", "deckc_decks"),
    ONE(BT_SHIFT_HOLD, AT_DECKS, IF_ALWAYS,  "SYNC",          "Automix, Radio off",            "automix_key", ""),
    ONE(BT_HOLD,       AT_DECKS, IF_ALWAYS,  "HOT CUE",       "Sample pads, again: CATCH",     NULL, "Sample pad"),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "PADS",          "Effects, while the FX page is open", "fx_pads", NULL),
    ONE(BT_SHIFT,      AT_DECKS, IF_ALWAYS,  "HOT CUE",       "Stop all CATCH loops",          NULL, "Sample pad"),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "BEAT LOOP",     "Stems page, its pads",          "stems", NULL),
    ONE(BT_HOLD,       AT_DECKS, IF_ALWAYS,  "SLIP LOOP",     "Groovebox",                     "groove", NULL),
    ONE(BT_SHIFT,      AT_DECKS, IF_ALWAYS,  "SLIP LOOP",     "End the Groovebox",             "groove", NULL),
    ONE(BT_HOLD,       AT_DECKS, IF_ALWAYS,  "COLOR FX",      "Another bank of effects",       "colorfx_bank2", NULL),
    ONE(BT_HOLD,       AT_ALL,   IF_ALWAYS,  "SHIFT",         "What SHIFT does here",          "shift_help", NULL),
    ONE(BT_TAP,        AT_ALL,   IF_ALWAYS,  "HOLD both SHIFT",         "All mods off, again: on",       NULL, "All mods"),
    ONE(BT_TAP,        AT_DECKS, IF_ALWAYS,  "BEAT JUMP",     "Again: jumps of 16 to 128 beats", "jump", NULL),
    ONE(BT_HOLD,       AT_DECKS, IF_ALWAYS,  "PAD",           "Play while held, deck stopped", "gate_cue", NULL),
    /* ---- only so that a row of the menu says its button: the button itself stands above, or is the player's own ---- */
    ONE(BT_SHIFT,      AT_NONE,  IF_ALWAYS,  "AUX",           "Brake time",                    "slip", "Brake deck 2"),
    ONE(BT_TAP,        AT_NONE,  IF_ALWAYS,  "FX PAGE: SHIFT + PAD", "Another Beat FX bank",   "fx_page", "Beat FX"),      /* elsewhere that deletes a hot cue */
    ONE(BT_SHIFT,      AT_NONE,  IF_ALWAYS,  "CH SELECT",     "FX on MIC/AUX",                 "mixer", "Beat FX channel"),
    ONE(BT_SHIFT,      AT_NONE,  IF_ALWAYS,  "SYNC",          "Automix, Radio",                "automix_key", "Auto"),
    ONE(BT_SHIFT,      AT_NONE,  IF_ALWAYS,  "MASTER",        "Rickroll",                      "rickroll_key", "Rickroll"),
    ONE(BT_HOLD,       AT_NONE,  IF_ALWAYS,  "COLOR FX",      "Another bank of effects",       "colorfx_bank2", "Color FX"),
    ONE(BT_SHIFT,      AT_NONE,  IF_ALWAYS,  "PAD",           "Press twice: delete a hot cue",       "hotcue_protect", NULL),
    ONE(BT_TAP,        AT_NONE,  IF_ALWAYS,  "FX ON/OFF",     "Backspin or Rev Roll",          NULL, "Replace Beat FX"),
    ONE(BT_SHIFT,      AT_NONE,  IF_ALWAYS,  "FX ON/OFF",     "Backspin, or end the effect", "fx_page", "fx_out"),
    ONE(BT_TAP,        AT_NONE,  IF_ALWAYS,  "TEMPO RANGE",   "The next range",                "tempo_ranges", NULL),
    ONE(BT_TAP,        AT_NONE,  IF_ALWAYS,  "QUANTIZE",      "Quantize on and off",           NULL, "Quantize"),
    ONE(BT_HOLD,       AT_NONE,  IF_ALWAYS,  "TIME MODE",     "Auto cue on and off",           NULL, "Auto cue deck 1"),
    ONE(BT_HOLD,       AT_NONE,  IF_ALWAYS,  "TIME MODE",     "Auto cue on and off",           NULL, "Auto cue deck 2"),
    /* ---- a screen that is on STOCK (keyrule.h): SHIFT brings ours ---- */
    SH(C_GO,   OTHER,    AT_DECKS, IF_OTHER,  "MENU",         "The menu",             NULL, "menu_screen"),
    SH(C_GO,   OTHER,    AT_DECKS, IF_OTHER,  "BROWSE",       "The song list",        NULL, "Song list"),
    SH(C_GO,   OTHER,    AT_DECKS, IF_OTHER,  "TAG LIST",     "Up Next",              NULL, "tag_list"),
    SH(C_KNOB, OTHER,    AT_CDJ,   IF_OTHER,  "INFO",         "The loaded songs",     NULL, "info_screen"),
    ONE(BT_SHIFT,      AT_DECKS, IF_OTHER,   "USB 1/2",       "The songs of that stick",       NULL, ""),
};
const int btn_n = (int)(sizeof btn_all / sizeof *btn_all);
_Static_assert(sizeof btn_all / sizeof *btn_all <= BTN_MOST, "shift.c and the page have room for so many");

void btn_text(const btn *b, char *o, size_t n)
{
    static const char *const FORM[] = { "%s", "HOLD %s", "SHIFT + %s", "HOLD SHIFT + %s", "Both %s" };
    snprintf(o, n, FORM[b->how], b->key);
}
void btn_hint(const btn *b, char *o, size_t n)       /* beside a row's name there is less room: "SHIFT + MASTER TEMPO" stood on top of "Tempo glide" */
{
    btn_text(b, o, n);
    char *long_one = strstr(o, "MASTER TEMPO"); if (long_one) memmove(long_one, "M. TEMPO", sizeof "M. TEMPO");
}

XRR_MAY_LACK(xrr_left_out);      /* core/features.h */
const char *btn_what(const btn *b)
{
    static const char both[] = "Automix, Radio";
    if (strncmp(b->what, both, sizeof both - 1) || !xrr_left_out || !xrr_left_out("radio")) return b->what;
    return b->what[sizeof both - 1] ? "Automix off" : "Automix";
}

/* ------------------------------ row and button ---------------------------- */
XRR_MAY_LACK(xrr_brw_tags_on);       /* browse/taglist_page.c */
XRR_MAY_LACK(xrr_gal_there);         /* galaxy/galaxy.c */
XRR_MAY_LACK(xrr_key_alone);  /* keyrule.c */
static int names(const btn *b, const setting *s)
{
    const char *row = b->row ? b->row : b->set;
    return row && row[0] && (!strcmp(row, s->key) || !strcmp(row, s->label));
}
int btn_other(const btn *b)
{
    static const struct { const char *key; unsigned id; } K[] = { { "MENU", RRP_KEY_MENU }, { "BROWSE", RRP_KEY_BROWSE }, { "USB 1/2", RRP_KEY_USB1 }, { "TAG LIST", RRP_KEY_TAGLIST },
                                                                  { "TAG TRACK", RRP_KEY_TAGTRACK }, { "INFO", RRP_KEY_INFO } };
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(b->key, K[i].key)) return xrr_key_alone && xrr_screen_keys && xrr_screen_keys() && !xrr_key_alone(K[i].id);
    return 0;
}
static int holds(const btn *b)
{
    if (btn_other(b) && b->holds != IF_ALWAYS && b->at != AT_LIST) return b->holds == IF_OTHER;      /* over our list all keys are ours */
    if (b->holds == IF_OTHER) return 0;
    int rule = !xrr_screen_keys || xrr_screen_keys(), tags = xrr_brw_tags_on && xrr_brw_tags_on();
    if (b->holds >= IF_GALAXY) return rule && (b->holds == IF_GALAXY) == (xrr_gal_there && xrr_gal_there());
    return b->holds == IF_ALWAYS || (b->holds == IF_STOCK ? !rule : rule && (b->holds == IF_RULE || (b->holds == IF_TAGS) == tags));
}
static int find(const char *name);
static int sleeps(const btn *b)               /* its setting is another row, and off: here the button would do nothing */
{
    if (b->set && xrr_left_out && xrr_left_out(b->set)) return 1;      /* not in this build at all */
    int i = b->set && b->row && b->row[0] && strcmp(b->row, b->set) ? find(b->set) : -1, st = i < 0 ? SET_ON : set_state(i, -1);
    return st == SET_OFF || st == SET_NA;
}
const btn *btn_of_row(int i)
{
    const setting *s = set_at(i);
    for (int k = 0; k < btn_n; k++) if (names(&btn_all[k], s) && holds(&btn_all[k]) && !sleeps(&btn_all[k])) return &btn_all[k];
    return NULL;
}
static int seen(int i) { for (int p = 0; p < PG_ALL; p++) if (set_on_page(i, p)) return 1; return 0; }
static int find(const char *name) { if (name && !strcmp(name, "deckc")) name = "Number of decks"; for (int i = 0; name && name[0] && i < set_count(); i++) if ((!strcmp(set_at(i)->key, name) || !strcmp(set_at(i)->label, name)) && seen(i)) return i; return -1; }
int btn_row(const btn *b) { int i = b->row && b->row[0] ? find(b->row) : -1; return i >= 0 ? i : find(b->set); }
int btn_there(const btn *b) { return holds(b) && ((!b->set && !(b->row && b->row[0])) || btn_row(b) >= 0); }

/* ----------------------------- the page "Buttons" ------------------------- */
static struct { uint8_t at[BTN_MOST]; int n, cur, top, big; } P;
static int before(const btn *a, const btn *b) { int c = strcmp(a->key, b->key); return c ? c < 0 : a->how != b->how ? a->how < b->how : a->at < b->at; }
static void page_open(void)
{
    const btn *was = P.n ? &btn_all[P.at[P.cur]] : NULL;
    P.n = 0;
    for (int k = 0; k < btn_n; k++) {
        if (!btn_all[k].at || !btn_there(&btn_all[k])) continue;
        int i = P.n++;
        for (; i && before(&btn_all[k], &btn_all[P.at[i - 1]]); i--) P.at[i] = P.at[i - 1];
        P.at[i] = (uint8_t)k;
    }
    P.cur = P.top = 0;
    for (int i = 0; was && i < P.n; i++) if (&btn_all[P.at[i]] == was) P.cur = i;      /* back from a row: on the button one came from */
}
static int page_turn(int d, int fast)
{
    int to = P.cur + d; (void)fast;
    if (to < 0 || to >= P.n) return 0;
    P.cur = to; return 1;
}
int btn_goes(void)
{
    int i = P.n ? btn_row(&btn_all[P.at[P.cur]]) : -1;
    return i >= 0 && !set_on_page(i, PG_MAIN) ? i : -1;      /* on the first page BACK would close the menu, not come back here */
}
static int page_push(void)
{
    int i = btn_goes();
    int home = tree_home(i);
    if (i >= 0 && set_on_page(i, home)) return PAGE_GO(home);
    for (int p = PG_MAIN + 1; i >= 0 && p < PG_ALL; p++) if (set_on_page(i, p)) return PAGE_GO(p);
    return 0;
}
static void page_keys(const char *w[3]) { w[0] = "choose"; w[1] = btn_goes() >= 0 ? "its setting" : NULL; w[2] = "back"; }
static const char *page_row(void) { static char t[40]; if (P.n) btn_text(&btn_all[P.at[P.cur]], t, sizeof t); else t[0] = 0; return t; }

/* where it holds, or that it does nothing now */
static const char *where(const btn *b, int *off)
{
    static const char *const AT[AT_N] = { "", "everywhere", "on the decks", "in CDJ View", "in VJ View", "in the song list", "in the menu" };
    int i = b->set ? find(b->set) : b->row && b->row[0] ? find(b->row) : -1, st = i < 0 ? SET_PLAIN : set_state(i, -1);
    *off = st == SET_NA || st == SET_OFF || (st == SET_STOCK && b->set);
    return st == SET_NA ? "N/A" : st == SET_OFF ? "OFF" : *off ? "STOCK" : AT[b->at];
}
static void draw(const page_pen *p)
{
    const ui_surface s = { p->px, p->stride, p->y + p->h };
    int big = p->w > 400, rh = big ? 28 : 22, foot = big ? 0 : 26, rows = (p->h - foot) / rh, bar = P.n > rows, w = p->w - (bar ? UI_SCROLL + 5 : 0), col = big ? 236 : 194;
    const ui_font *f = big ? &UI_R : &UI_S, *g = big ? &UI_M : &UI_R;
    P.top = ui_window(P.top, P.cur, rows, P.n);
    for (int k = P.top; k < P.n && k < P.top + rows; k++) {
        const btn *b = &btn_all[P.at[k]]; char t[40]; int off, y = p->y + (k - P.top) * rh, x = p->x + w - 6; const char *at = where(b, &off);
        ui_ink in = ui_row(&s, p->x - 6, y, w + 6, rh, k == P.cur ? UI_SELECTED : UI_IDLE, !off);
        btn_text(b, t, sizeof t);
        if (big || off) x = ui_text_right(&s, x, y + (rh - 1 - f->cap) / 2, f, at, in.sub, in.bg);
        ui_text(&s, p->x, y + (rh - 1 - f->cap) / 2, f, t, in.text, in.bg);
        ui_text_fit(&s, p->x + col, y + (rh - 1 - g->cap) / 2, x - UI_GAP - p->x - col, g, btn_what(b), in.text, in.bg);
    }
    if (bar) ui_scroll(&s, p->x + p->w - UI_SCROLL, p->y, rows * rh - 2, P.top, rows, P.n);
    if (big || !P.n) return;
    int off; const char *at = where(&btn_all[P.at[P.cur]], &off); char t[80];      /* the small menu has no column for it */
    snprintf(t, sizeof t, "%s%s", btn_what(&btn_all[P.at[P.cur]]), off ? "" : ", "); if (!off) snprintf(t + strlen(t), sizeof t - strlen(t), "%s", at);
    ui_fill(&s, p->x, p->y + p->h - foot + 4, p->w, 1, UI_LINE);
    ui_text_fit(&s, p->x, p->y + p->h - foot + 11, p->w, &UI_S, t, UI_GREY, UI_BLACK);
}
const menu_page xrr_buttons_page = { "Buttons", page_open, NULL, page_turn, page_push, NULL, NULL, page_keys, draw, NULL, NULL, NULL, NULL, page_row };
