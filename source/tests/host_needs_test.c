/* host_needs_test.c -- ExtendRR: what the tests ask of the decks (src/mods/tests/need.c), all of it: every test, every moment of it, every state of both
 * decks, whatever a PUSH can do on that player, with and without Deck 3, Automix and the others.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * After test16: "it says press PLAY when it does not want you to press PLAY. They sometimes conflict as well." So here nobody reads the lines one by one.
 * Each is checked against what the test needs that moment, and then a DJ who does exactly what the big line says has to get there, without ever being told
 * the opposite of what he was told before.
 */
#include "host.h"
#undef uint32_t
#include "../src/mods/tests/need.h"
#include "../src/mods/tests/tests.h"
#include "../src/ui/ui.h"
#include "../src/mods/tests/left.h"
#include "../src/mods/tests/look.h"

static int t_bad; static char t_first[400];
static void bad(const char *why, const struct nd_in *in, const struct so_say *o)
{
    if (!t_bad++) snprintf(t_first, sizeof t_first, "%s: wants %d, deck 1 is %d wrong %d does %d can %d, deck 2 is %d wrong %d does %d can %d, who %d, why %d: \"%s\" / \"%s\" / \"%s\"", why, (int)in->wants, in->d[0].is, in->d[0].wrong, in->d[0].does, in->d[0].can,
                           in->d[1].is, in->d[1].wrong, in->d[1].does, in->d[1].can, in->who, in->why, o->head, o->line, o->push);
}
static void done(const char *what) { char t[600]; snprintf(t, sizeof t, "%s%s%s", what, t_bad ? ": " : "", t_bad ? t_first : ""); CHECK(!t_bad, t); t_bad = 0; t_first[0] = 0; }
static int begins(const char *s, const char *w) { return !strncmp(s, w, strlen(w)); }
/* What a line asks for, or what the PUSH does */
enum { A_NOTHING, A_START, A_LOAD, A_STOP, A_SET, A_OTHER };
static int asks(const char *s)
{
    static const struct { const char *w; int is; } V[] = { { "Press PLAY", A_START }, { "PUSH starts", A_START }, { "Load ", A_LOAD }, { "PUSH loads", A_LOAD }, { "Insert ", A_LOAD }, { "Stop ", A_STOP }, { "PUSH stops", A_STOP },
        { "Press MASTER TEMPO", A_SET }, { "PUSH switches", A_SET }, { "PUSH sets", A_SET }, { "Move ", A_SET }, { "Switch ", A_OTHER }, { "Leave the game", A_OTHER }, { "Hands off", A_NOTHING } };
    for (unsigned i = 0; i < sizeof V / sizeof *V; i++) if (begins(s, V[i].w)) return V[i].is;
    return -1;
}
static int is_fine(const struct nd_in *in)        /* nothing is missing, by the need itself and not by need.c */
{
    for (int d = 0; d < 2; d++) {
        const struct nd_deck *k = &in->d[d];
        if (in->wants & SO_TWO) { if (k->is != ND_UNKNOWN && (k->is != ND_PLAYS || k->wrong)) return 0; }
        else if (in->wants & SO_STILL && k->is == ND_PLAYS) return 0;
    }
    return 1;
}
static int working(const struct nd_in *in) { for (int d = 0; d < 2; d++) { const int k = in->d[d].does; if (k != ND_NOTHING && k != ND_FAILED && !(k == ND_SOON && in->d[d].is == ND_PLAYS)) return 1; } return 0; }
static int second(const char *s)                 /* the small line asks for something as well */
{
    static const char *const V[] = { "Press ", "PRESS", "Load ", "Stop ", "Play ", "Let ", "Leave ", "Switch ", "Move ", "Insert ", "Go ", "PUSH" };
    for (unsigned i = 0; i < sizeof V / sizeof *V; i++) if (strstr(s, V[i]) && !strstr(s, "The test cannot press PLAY")) return 1;
    return 0;
}
static void one(const struct nd_in *in)
{
    struct so_say o; const int says = nd_say(&o, in), fine = is_fine(in), what = asks(o.head); char t[200];
    if (!says) { if (!fine || (in->wants && working(in)) || o.head[0] || o.line[0] || o.push[0] || o.loud) bad("nothing is said, but something is missing", in, &o); return; }
    if (fine && !working(in)) bad("something is asked for, and nothing is missing", in, &o);
    if (!o.head[0] || !o.line[0]) bad("a line is empty", in, &o);
    if (what < 0) bad("the big line is no instruction, and not hands off", in, &o);
    if (second(o.line)) bad("two instructions at a time", in, &o);
    if (!(in->wants & SO_TWO) && (what == A_START || what == A_LOAD || what == A_SET || o.loud || strstr(o.head, "PLAY"))) bad("the decks have to stand still, and it wants music", in, &o);
    if (in->wants & SO_TWO && what == A_STOP) bad("two songs have to play, and it wants them stopped", in, &o);
    if (working(in) && what != A_NOTHING) bad("the test is at it, and the DJ is asked for something", in, &o);
    if ((o.push[0] != 0) != begins(o.head, "PUSH")) bad("what PUSH does, and what the line says", in, &o);
    if (o.loud != (o.push[0] && (what == A_START || what == A_LOAD))) bad("whether the room hears it", in, &o);
    snprintf(t, sizeof t, "%s|%s|%s", o.head, o.line, o.push);
    if (strstr(t, "PLAY screen") || strstr(t, "PLAY SCREEN") || strchr(t, '!') || strstr(t, "\xe2\x80")) bad("a word that is not ours", in, &o);
    for (int d = 0; d < 2; d++) {                /* a deck that is as it should be is never named */
        const struct nd_deck *k = &in->d[d]; char n[2][8]; snprintf(n[0], 8, "deck %d", d + 1); snprintf(n[1], 8, "Deck %d", d + 1);
        const int ok = k->does == ND_NOTHING && (in->wants & SO_TWO ? k->is == ND_UNKNOWN || (k->is == ND_PLAYS && !k->wrong) : k->is != ND_PLAYS);
        if (ok && (strstr(t, n[0]) || strstr(t, n[1]) || strstr(t, "both") || strstr(t, "Both"))) bad("it names a deck that needs nothing", in, &o);
        if (what == A_START && begins(o.head, "Press") && strstr(o.head, n[0]) && k->is != ND_STANDS) bad("PLAY on a deck that has nothing to play", in, &o);
        if (what == A_STOP && strstr(o.head, n[0]) && k->is != ND_PLAYS) bad("a deck that stands is to be stopped", in, &o);
    }
    if (ui_text_w(&UI_M, o.head) > TL_IN) bad("the big line is too long", in, &o);
    if (ui_text_w(&UI_R, o.line) > TL_IN - 18) bad("the small line is too long", in, &o);
    if (ui_hint_w(UI_I_PUSH, NULL, o.push) + ui_hint_w(0, "BACK", "stop the test") + 24 > TL_IN) bad("what PUSH does is too long", in, &o);
}
/* ---- a DJ who does what the big line says, and nothing else ---- */
static int walk(struct nd_in in)
{
    static const int8_t AFTER[2] = { ND_STANDS, ND_PLAYS }; int stopped = 0, started = 0;
    for (int n = 0; n < 24; n++) {
        struct so_say o; const struct nd_in was = in;
        if (!nd_say(&o, &in)) return is_fine(&in) ? n : -1;
        const int what = asks(o.head), one_ = strstr(o.head, "deck 1") != NULL, two = strstr(o.head, "deck 2") != NULL;
        stopped |= what == A_STOP; started |= what == A_START || what == A_LOAD;
        if (stopped && started) { bad("told to stop and to start", &in, &o); return -1; }
        for (int d = 0; d < 2; d++) {
            struct nd_deck *k = &in.d[d]; const int mine = one_ || two ? (d ? two : one_) : 1, push = o.push[0] != 0;
            if (what == A_NOTHING) {             /* time goes by: what was at work is done */
                if (k->does == ND_STOPPING) k->is = ND_STANDS;
                else if (k->does != ND_NOTHING && k->does != ND_FAILED) k->is = ND_PLAYS;
                else if (k->is == ND_LOADS) k->is = ND_STANDS;
                if (k->does != ND_FAILED) k->does = ND_NOTHING;
            } else if (what == A_OTHER) { if (!d) in.who = ND_NOBODY; }
            else if (what == A_STOP) { if (k->is == ND_PLAYS && mine) k->is = ND_STANDS; }
            else if (begins(o.head, "Insert")) { if (!d) in.why = ND_WHY_NO_SONGS; }
            else if (push && what != A_SET) { if (k->is != ND_PLAYS || k->wrong == ND_SHORT) { if (k->can & (k->is == ND_STANDS ? ND_CAN_START : ND_CAN_LOAD) && k->does != ND_FAILED) { k->is = ND_PLAYS; if (k->wrong == ND_SHORT) k->wrong = ND_FINE; } } }
            else if (what == A_SET) { if (mine && k->is == ND_PLAYS && k->wrong > ND_SHORT) k->wrong = k->wrong == ND_NO_MASTER && in.wants & SO_TEMPO && !(push && k->can & ND_CAN_TEMPO) ? ND_NO_TEMPO : ND_FINE; }
            else if (mine) { k->is = AFTER[what == A_START]; if (k->wrong == ND_SHORT && what == A_LOAD) k->wrong = ND_FINE; if (k->does == ND_FAILED && what == A_START) k->does = ND_NOTHING; }
        }
        if (!memcmp(&was, &in, sizeof in)) { bad("what it asks for changes nothing", &in, &o); return -1; }
    }
    struct so_say o; nd_say(&o, &in); bad("it never comes to an end", &in, &o);
    return -1;
}
static long all(int wants, int walks)
{
    static const int8_t CAN[] = { 0, ND_CAN_ALL, ND_CAN_START | ND_CAN_STOP, ND_CAN_ALL & ~ND_CAN_TEMPO, ND_CAN_ALL & ~ND_CAN_MASTER }; long n = 0; struct nd_in in;
    enum { CANS = sizeof CAN };
    memset(&in, 0, sizeof in); in.wants = wants;
    for (int i = 0; i < ND_STATES * ND_WRONGS * ND_WORKS * CANS; i++) for (int k = 0; k < ND_STATES * ND_WRONGS * ND_WORKS * CANS; k++) {
        const int v[2] = { i, k }; int skip = 0;
        for (int d = 0; d < 2; d++) {
            struct nd_deck *o = &in.d[d]; int x = v[d];
            o->is = (int8_t)(x % ND_STATES); x /= ND_STATES; o->wrong = (int8_t)(x % ND_WRONGS); x /= ND_WRONGS; o->does = (int8_t)(x % ND_WORKS); x /= ND_WORKS; o->can = CAN[x];
            skip |= (o->wrong && (o->is != ND_PLAYS || !(wants & SO_TWO)) && !(o->wrong == ND_SHORT && o->is == ND_STANDS && o->does == ND_FAILED && wants & SO_TWO)) || (o->wrong == ND_NO_MASTER && !(wants & SO_MASTER)) || (o->wrong == ND_NO_TEMPO && !(wants & SO_TEMPO)) || (o->does == ND_SOON && !(wants & SO_TWO)) || (o->does == ND_STOPPING && o->is != ND_PLAYS);
        }
        if (skip) continue;
        for (in.who = 0; in.who < ND_WHOS; in.who++) { if (in.who == ND_DECK3 && (wants & SO_EXTRA || !(wants & SO_TWO))) continue; for (in.why = 0; in.why < ND_WHYS; in.why++) { n++; if (walks) walk(in); else one(&in); } }
    }
    return n;
}
static int text_ok(const char *t) { return t[0] && !strstr(t, "PLAY screen") && !strchr(t, '!') && !strstr(t, "\xe2\x80") && !strstr(t, "Let ") && !strstr(t, "track"); }

int main(void)
{
    static const int WANTS[] = { SO_TWO, SO_TWO | SO_MASTER, SO_TWO | SO_MASTER | SO_TEMPO, SO_TWO | SO_EXTRA, SO_TWO | SO_MASTER | SO_EXTRA, SO_TWO | SO_MASTER | SO_TEMPO | SO_EXTRA, SO_STILL, SO_STILL | SO_LATER, SO_STILL | SO_LATER | SO_ANEW, 0 };
    char t[200]; long n = 0;
    /* every test asks only for what is walked through below, and its card does not ask for the opposite of its first moment */
    for (int i = 0; i <= TS_N; i++) {
        const struct nd_test *q = nd_test(i); int parts = 0;
        struct nd_in in; struct so_say o; memset(&in, 0, sizeof in); memset(&o, 0, sizeof o); snprintf(o.head, sizeof o.head, "test %d", i); snprintf(o.line, sizeof o.line, "%.71s", q->card ? q->card : "");
        if (!q->card || !text_ok(q->card)) bad("a card without words, or with a wrong one", &in, &o);
        for (; parts < 4 && q->part[parts].what; parts++) { int known = 0; in.wants = q->part[parts].wants; for (unsigned k = 0; k < sizeof WANTS / sizeof *WANTS; k++) known |= WANTS[k] == in.wants; if (!known) bad("a need that this test does not walk through", &in, &o); }
        if (!parts || !q->card) { bad("a test without a need", &in, &o); continue; }
        const int first = q->part[0].wants, stops = strstr(q->card, "stops") || strstr(q->card, "Stop"), asks_first = strstr(q->card, "It asks") != NULL;
        if (stops != !(first & SO_TWO || !(first & SO_STILL))) bad("the card stops the decks, and the test does not need that, or the other way round", &in, &o);
        if (first & SO_TWO && !asks_first && !strstr(q->card, "it starts two")) bad("two songs start with that PUSH, and the card does not say so", &in, &o);
        if (first & SO_LATER && !strstr(q->card, "ater")) bad("two songs start later, and the card does not say so", &in, &o);
        if (asks_first == (q->page != 0) && (first & (SO_TWO | SO_STILL))) bad("the PUSH on the card counts for the decks, or it asks again: one of the two", &in, &o);
        if (!first && (strstr(q->card, "start two") || strstr(q->card, "Play"))) bad("the decks do not matter, and the card wants something of them", &in, &o);
    }
    done("ND1 every test has its needs, and its card says what its PUSH does to the decks");
    for (unsigned k = 0; k < sizeof WANTS / sizeof *WANTS; k++) n += all(WANTS[k], 0);
    snprintf(t, sizeof t, "ND2 %ld moments: one instruction at a time, the one that fits, for the deck that needs it, and none when there is nothing to do", n); done(t);
    n = 0; for (unsigned k = 0; k < sizeof WANTS / sizeof *WANTS; k++) n += all(WANTS[k], 1);
    snprintf(t, sizeof t, "ND3 %ld times somebody did only what the big line said: always there in the end, and never told to stop and then to start", n); done(t);

    /* the ones a player showed */
    struct nd_in in; struct so_say o; memset(&in, 0, sizeof in); in.wants = SO_STILL | SO_LATER; in.d[0] = in.d[1] = (struct nd_deck){ ND_PLAYS, 0, 0, ND_CAN_ALL };
    CHECK(nd_say(&o, &in) && !strcmp(o.head, "PUSH stops both decks") && !strcmp(o.push, "stop both decks") && strstr(o.line, "Two songs start later"), "ND4 the graphics chip while two songs play: PUSH stops them, and says that songs come later");
    in.d[0].is = in.d[1].is = ND_STANDS; CHECK(!nd_say(&o, &in), "ND5 both stand: nothing is asked for, least of all PLAY");
    in.wants = SO_TWO | SO_MASTER | SO_TEMPO | SO_EXTRA; in.d[0].is = in.d[1].is = ND_PLAYS; in.d[0].wrong = in.d[1].wrong = ND_NO_TEMPO; CHECK(nd_say(&o, &in) && !strcmp(o.head, "PUSH sets the tempo to +6 %"), "ND6 the deck test and the tempo: PUSH does it, nobody has to move a slider");
    in.d[0].can = in.d[1].can = 0; CHECK(nd_say(&o, &in) && !strcmp(o.head, "Move both TEMPO sliders to +6 %") && !o.push[0], "ND7 only where that does not work it asks for the slider");
    in.d[0] = in.d[1] = (struct nd_deck){ ND_EMPTY, 0, 0, 0 }; in.why = ND_WHY_NO_STICK; CHECK(nd_say(&o, &in) && !strcmp(o.head, "Insert a stick with songs"), "ND8 no stick: that first, and nothing of loading or PLAY yet");
    in.why = ND_WHY_NO_SONGS; CHECK(nd_say(&o, &in) && !strcmp(o.head, "Load a song on deck 1"), "ND9 then one song"); in.d[0].is = ND_STANDS; CHECK(nd_say(&o, &in) && !strcmp(o.head, "Press PLAY on deck 1"), "ND10 then PLAY on it");
    in.d[0].is = ND_PLAYS; CHECK(nd_say(&o, &in) && !strcmp(o.head, "Load a song on deck 2"), "ND11 then the other deck");
    RESULT();
}
