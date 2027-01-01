/* need.c -- ExtendRR: what each test needs of decks 1 and 2, and the words for it (see need.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "need.h"
#include "tests.h"

/* ---- the tests, as the DJ meets them ---- */
#define SONGS_CARD "PUSH starts it. If no songs play, it starts two. The room hears them if the faders are up."
#define ASKS_CARD  "It asks before it starts."
static const struct nd_test TEST[TS_N + 1] = {
    [TS_ALL]        = { SONGS_CARD, 1, { { SO_TWO, "all of it" } } },
    [TS_FULL]       = { ASKS_CARD,  0, { { SO_TWO | SO_MASTER | SO_TEMPO, "the automatic part" }, { 0, "every button once" } } },
    [TS_HEADROOM]   = { SONGS_CARD, 1, { { SO_TWO | SO_EXTRA, "every screen" } } },
    [TS_DECKTEST]   = { ASKS_CARD,  0, { { SO_TWO | SO_MASTER | SO_TEMPO | SO_EXTRA, "3 and 4 decks" } } },
    [TS_DECKDEMO]   = { "BACK ends it.", 0, { { 0, "the screens" } } },
    [TS_PROFILE]    = { SONGS_CARD, 1, { { SO_TWO, "every screen" }, { 0, "effects, memory, sticks" } } },
    [TS_SAVINGS]    = { SONGS_CARD, 1, { { SO_TWO | SO_MASTER, "on and off" }, { SO_TWO | SO_MASTER | SO_EXTRA, "more and more work" } } },       /* with the graphics chip in it, that comes first: as TS_CHIP */
    [TS_STICK]      = { "Put the sticks in.", 0, { { 0, "the sticks" } } },
    [TS_SCREEN]     = { "Stay on the decks. Best while two songs play.", 0, { { 0, "the screen" } } },
    [TS_SOUND]      = { "You only wait. Best while two songs play.", 0, { { 0, "the sound" } } },
    [TS_LIGHTS]     = { "Look at the buttons. Then say if all four lit up.", 0, { { 0, "the lights" } } },
    [TS_CONTROLS]   = { "PUSH starts it and stops both decks. The screen says what to press.", 1, { { SO_STILL, "every button once" } } },
    [TS_SCREENWORK] = { SONGS_CARD, 1, { { SO_TWO, "the stock screen" } } },
    [TS_CHIP]       = { ASKS_CARD " PUSH there stops both decks. Two songs start later.", 0, { { SO_STILL | SO_LATER, "off the screen" }, { SO_TWO, "while two songs play" } } },
    [TS_STEMS]      = { "You only wait. Best while songs play, on Decks 3 and 4 too.", 0, { { 0, "idle time only" } } },
    [TS_CHIPSUM]    = { "Both decks must be paused. PUSH starts it, BACK ends it.", 0, { { 0, "beside the player" } } },
    [TS_INJECT]     = { "PUSH starts it and stops both decks. Later it loads and starts two songs.", 1, { { SO_STILL | SO_LATER | SO_ANEW, "nothing plays" }, { SO_TWO, "a song loads, two songs play" } } },
};
const struct nd_test *nd_test(int test) { return &TEST[test >= 0 && test <= TS_N ? test : TS_ALL]; }

/* ---- one moment ---- */
#define HEAD(...) snprintf(o->head, sizeof o->head, __VA_ARGS__)
#define LINE(...) snprintf(o->line, sizeof o->line, __VA_ARGS__)
#define PUSH(...) snprintf(o->push, sizeof o->push, __VA_ARGS__)
static const char *extras(int w) { return w & SO_TEMPO ? " MASTER TEMPO comes on, tempo +6 %." : w & SO_MASTER ? " MASTER TEMPO comes on." : ""; }
static int at_work(struct so_say *o, const struct nd_in *in)     /* the test does something to a deck: the hands stay off it */
{
    for (int d = 0; d < 2; d++) {
        const int does = in->d[d].does;
        if (does == ND_NOTHING || does == ND_FAILED || (does == ND_SOON && in->d[d].is == ND_PLAYS)) continue;
        HEAD(does == ND_LOADING ? "Hands off. A song loads on deck %d." : does == ND_STARTING ? "Hands off. Deck %d starts." : does == ND_STOPPING ? "Hands off. Deck %d stops." : "Hands off. The next song follows on deck %d.", d + 1);
        LINE("The test does it.");
        return 1;
    }
    return 0;
}
static int other_one(struct so_say *o, int who)
{
    static const char *const W[ND_WHOS] = { "", "Switch Automix or Radio off", "Leave the game", "Switch Beatmatching off", "Switch the Groovebox off", "" };
    if (!W[who][0]) return 0;
    HEAD("%s", W[who]); LINE("It works the decks. The test waits for you.");
    return 1;
}
static int still(struct so_say *o, const struct nd_in *in)
{
    const int a = in->d[0].is == ND_PLAYS, b = in->d[1].is == ND_PLAYS, d = a ? 0 : 1;
    if (at_work(o, in)) return 1;
    if (!a && !b) return 0;                      /* one that loads, and one that cannot be read, are left alone */
    if (other_one(o, in->who)) return 1;
    const int can = (!a || (in->d[0].can & ND_CAN_STOP && in->d[0].does != ND_FAILED)) && (!b || (in->d[1].can & ND_CAN_STOP && in->d[1].does != ND_FAILED));
    if (a && b) HEAD(can ? "PUSH stops both decks" : "Stop both decks"); else HEAD(can ? "PUSH stops deck %d" : "Stop deck %d", d + 1);
    if (!can) LINE("The test waits for you."); else LINE(in->wants & SO_LATER ? "Two songs start later, automatically." : "This test needs them stopped.");
    if (can) PUSH(a && b ? "stop both decks" : "stop deck %d", d + 1);
    return 1;
}
static const char *state(int is) { return is == ND_EMPTY ? "Deck %d is empty." : is == ND_OVER ? "The song on deck %d has ended." : is == ND_LOADS ? "A song loads on deck %d." : "Deck %d is stopped."; }
/* It stands, and its song only has to be started. Not so if the test tried, and found that every song it gets is too short */
static int ready(const struct nd_deck *k) { return k->is == ND_STANDS && !(k->does == ND_FAILED && k->wrong == ND_SHORT); }
/* A deck does not play. both: neither does, and the same can be done about both */
static void silent(struct so_say *o, const struct nd_in *in, int d, int both)
{
    static const char *const WHY[ND_WHYS] = { "The song list is not read yet.", "The test cannot press PLAY on this player.", "No stick inserted.", "No rekordbox songs on the stick." };
    const struct nd_deck *k = &in->d[d]; const int stands = ready(k), failed = k->does == ND_FAILED, able = !failed && in->who != ND_DECK3 && (k->can & (stands ? ND_CAN_START : ND_CAN_LOAD));
    char now[40];
    if (both) snprintf(now, sizeof now, stands ? "Both decks are stopped." : "No song plays."); else snprintf(now, sizeof now, state(k->is), d + 1);
    if (k->is == ND_LOADS) { HEAD("Hands off. A song loads on deck %d.", d + 1); LINE("The test waits until it is there."); return; }
    if (able) {
        if (both) HEAD(stands ? "PUSH starts both songs" : "PUSH starts two songs"); else HEAD(stands ? "PUSH starts deck %d" : "PUSH starts a song on deck %d", d + 1);
        LINE("%s%s", now, extras(in->wants)); PUSH(both ? stands ? "start both" : "start two songs" : stands ? "start deck %d" : "start a song", d + 1); o->loud = 1;
        return;
    }
    if (k->is == ND_STANDS && !stands) { HEAD("Load a longer song on deck %d", d + 1); LINE("The one on it is too short for this test."); return; }
    if (stands) { if (both) HEAD("Press PLAY on both decks"); else HEAD("Press PLAY on deck %d", d + 1); }
    else if (in->why == ND_WHY_NO_STICK && in->who != ND_DECK3) HEAD("Insert a stick with songs");
    else HEAD("Load a song on deck %d", d + 1);
    LINE("%s %s", now, in->who == ND_DECK3 ? "Deck 3 plays, so the test loads nothing." : failed ? "The test tried, and could not." : stands ? "The test cannot press PLAY here." : WHY[in->why]);
}
int nd_say(struct so_say *o, const struct nd_in *in)
{
    int bad[2];                                  /* 0 = fine, 1 = silent, else 1 + ND_SHORT .. */
    memset(o, 0, sizeof *o);
    if (!(in->wants & SO_TWO)) return in->wants & SO_STILL ? still(o, in) : 0;
    if (at_work(o, in)) return 1;
    for (int d = 0; d < 2; d++) bad[d] = in->d[d].is == ND_UNKNOWN ? 0 : in->d[d].is != ND_PLAYS ? 1 : in->d[d].wrong ? 1 + in->d[d].wrong : 0;
    if (!bad[0] && !bad[1]) return 0;
    if (in->who != ND_DECK3 && other_one(o, in->who)) return 1;
    int d = !bad[0] || (bad[1] == 1 && bad[0] != 1), both = bad[0] == bad[1];              /* a silent one first */
    const struct nd_deck *a = &in->d[0], *b = &in->d[1], *k = &in->d[d]; const char *on = both ? "both decks" : d ? "deck 2" : "deck 1";
    const int hand = in->who == ND_DECK3;
    if (bad[d] == 1) {
        if (both && (a->is == ND_LOADS) != (b->is == ND_LOADS)) { d = a->is == ND_LOADS; both = 0; }        /* what can be done now comes before what has to be waited for */
        else if (both) {
            const int sa = ready(a), sb = ready(b), ca = a->does != ND_FAILED && a->can & (sa ? ND_CAN_START : ND_CAN_LOAD), cb = b->does != ND_FAILED && b->can & (sb ? ND_CAN_START : ND_CAN_LOAD);
            if (hand || !ca || !cb) { both = sa && sb && (hand || !ca == !cb); d = !hand && !ca && cb; }       /* by hand: PLAY on both is one thing, two songs to load are two */
            else if (!sa && sb) d = 0; else if (sa && !sb) d = 1;
        }
        silent(o, in, d, both);
        return 1;
    }
    if (bad[d] == 1 + ND_SHORT) {
        if (both) { both = 0; on = "deck 1"; }
        if (!hand && k->can & ND_CAN_LOAD && k->does != ND_FAILED) { HEAD("PUSH loads a longer song on %s", on); LINE("Its song ends too soon. It is stopped for that."); PUSH("next song"); o->loud = 1; }
        else { HEAD("Load a longer song on %s", on); LINE("Its song ends too soon."); }
        return 1;
    }
    if (bad[d] == 1 + ND_NO_MASTER) {
        if (!hand && k->can & ND_CAN_MASTER) { HEAD("PUSH switches MASTER TEMPO on"); LINE("It is off on %s.%s", on, in->wants & SO_TEMPO && k->can & ND_CAN_TEMPO ? " The tempo goes to +6 %." : ""); PUSH("switch it on"); }
        else { HEAD("Press MASTER TEMPO on %s", on); LINE("It is off."); }
        return 1;
    }
    if (!hand && k->can & ND_CAN_TEMPO) { HEAD("PUSH sets the tempo to +6 %%"); LINE("This test needs it on %s.", on); PUSH("set the tempo"); }
    else { if (both) HEAD("Move both TEMPO sliders to +6 %%"); else HEAD("Move the TEMPO slider of %s to +6 %%", on); LINE("This test needs it."); }
    return 1;
}
