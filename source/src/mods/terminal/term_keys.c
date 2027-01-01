/* term_keys.c -- ExtendRR: the terminal's keys: what they do now, in words, and the picture of them (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The same rules everywhere: TURN moves, PUSH goes in or runs, BACK is one step back, SHIFT + TURN is faster or looks back, BACK held is
 * out. The first screen is there when the terminal is opened for the first time since the power came on, and with `help keys`; the next
 * key takes it away.
 */
#include "../../core/xrr.h"
#include "term.h"

int tt_words(const char *w[12])
{
    int n = 0;
#define KEY_(k, does) (w[n++] = (k), w[n++] = (does))
    if (tt->keys) KEY_("ANY BUTTON", "start");
    else if (tt->run && tt->run->go == go_files) {
        const struct tt_files *f = &tt->fx;
        KEY_("TURN", f->open && !f->acts ? "scroll" : f->open ? "choose" : "move");
        KEY_("PUSH", f->acts ? "do it" : f->open ? "grep, tail .." : "open");
        KEY_("BACK", f->acts ? "the text" : f->open ? "the folder" : strcmp(f->dir, "/") ? "up" : "prompt");
        KEY_("HOLD BACK", "prompt");
    } else if (tt->run) {
        if (tt->run->go == go_top) KEY_("TURN", "move"); else if (tt->log || tt->run->push || tt->run->go == go_cpu) KEY_("TURN", "look back");
        if (tt->run->push) KEY_("PUSH", tt->pause && tt->run->go != go_top ? "continue" : tt->run->push);
        KEY_("BACK", tt->came ? "the file" : "stop");
    } else {
        KEY_("TURN", "choose"); KEY_("PUSH", tt->n ? "take" : "run"); KEY_("BACK", tt->n ? "undo" : tt->came ? "the file" : "back");
        if (tt->n || tt->came) KEY_("HOLD BACK", tt->n ? "empty line" : "back");
        KEY_("SHIFT", "more");
    }
    return n;
}

/* The first screen: what this is, what the buttons do, where to begin. On an empty ground: the text behind it does not show through */
#define X0 8
#define X1 26
static const struct { const char *key, *does; } LINE[] = {
    { "Turn the knob",    "Choose a command" },
    { "Push the knob",    "Run it" },
    { "BACK",             "Go back one step" },
    { "Hold BACK",        "Clear the line. On an empty line: close" },
    { "SHIFT + turn",     "Scroll through the text" },
    { "SHIFT + push",     "Save the text to the USB stick" },
    { "SHIFT + pads",     "Shortcuts" },
};
static const struct { const char *name, *does; } FIRST[] = {
    { "top",   "What is using the processor" },
    { "free",  "What is using the memory" },
    { "files", "What is on the USB sticks and in the player" },
};
void tt_keys_draw(tt_cell (*to)[TT_COLS])
{
    int r = 1;
    for (int y = 0; y < TT_ROWS; y++) for (int x = 0; x < TT_COLS; x++) to[y][x] = (tt_cell){ ' ', TC_TEXT };
    tt_put(to[r], X0, TT_COLS, TC_WHITE, "Terminal");
    tt_put(to[r += 2], X0, TT_COLS, TC_TEXT, "See what is running inside the player.");
    tt_put(to[++r], X0, TT_COLS, TC_TEXT, "The terminal is read-only. It changes nothing in the player.");
    r += 2;
    for (unsigned i = 0; i < sizeof LINE / sizeof *LINE; i++, r++) { tt_put(to[r], X0, TT_COLS, TC_WHITE, LINE[i].key); tt_put(to[r], X1, TT_COLS, TC_TEXT, LINE[i].does); }
    tt_put(to[++r], X0, TT_COLS, TC_TEXT, "Good places to start:");
    r += 2;
    for (unsigned i = 0; i < sizeof FIRST / sizeof *FIRST; i++, r++) { tt_put(to[r], X0, TT_COLS, TC_GREEN, FIRST[i].name); tt_put(to[r], X1, TT_COLS, TC_TEXT, FIRST[i].does); }
    tt_put(to[++r], X0, TT_COLS, TC_WHITE, "Press any button to start.");
}
