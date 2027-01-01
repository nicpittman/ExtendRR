/* host_testdeck3_test.c -- ExtendRR: a test wants the engine that Deck 3 plays with (src/mods/tests/deck3.c). Who is asked, when, and in
 * which words; what "not now" and no answer do; one test inside another; no box on the screen.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What Deck 3 does then, and that its song is back afterwards: host_dcrun_keep.h.
 */
#include "../src/core/xrr.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../src/ui/ui.h"
#include "../src/mods/deckc/deckc.h"
#include "../src/ask/deck3.h"
#include "../src/mods/tests/look.h"
#include "../src/mods/tests/tests.h"

static int checks, fails;
#define CHECK(c, ...) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static long t_now; long xrr_now_ms(void) { return t_now; }
static char t_log[4000]; void xrr_log(const char *f, ...) { va_list a; size_t n = strlen(t_log); va_start(a, f); if (n < sizeof t_log - 300) { vsnprintf(t_log + n, 250, f, a); strcat(t_log, "\n"); } va_end(a); }
/* Deck 3: it is there, it plays; it goes "ms" after a test needs the engine, and never without that */
static struct { int there, plays, kept; long ms, since; int unasked; } W;
int xrr_deckc_plays(void) { return W.there && W.plays; }
int xrr_deckc_there(void) { return W.there; }
int xrr_deckc_kept(void) { return W.kept; }
/* the box */
static struct ts_box B; static int up, answer, covered, dead, whose = -1;
int ts_box_init(void) { return dead ? -1 : 0; }
void ts_box_begin(int who, void (*stop)(void)) { whose = who; CHECK(!stop, "it stops nothing by itself"); answer = 0; }
int ts_box(const struct ts_box *b) { up = b && !covered; if (b) B = *b; return b ? 1 : 0; }
int ts_box_free(int who) { return whose < 0 || whose == who; }
void ts_box_end(void) { up = 0; whose = -1; }
int ts_box_answer(void) { int a = answer; answer = 0; return a; }
int ts_covered(void) { return covered; }

static int asked;                                /* the DJ has pushed "stop it and start" */
static void second(void) { t_now += 250; if (xrr_tests_deck3() == T3_ENGINE && W.there) { if (W.plays && !asked) W.unasked++; if (!W.since) W.since = t_now; if (t_now - W.since >= W.ms) { W.there = W.plays = 0; W.kept = XRR_DC_KEPT_COMES; } } else W.since = 0; }
static int gate(int who, int ms) { int r = T3_WAIT; for (; ms > 0 && r == T3_WAIT; ms -= 250) { second(); r = t3_gate(who); } return r; }
static void fresh(int there, int plays) { for (int i = 0; i < T3_N; i++) t3_keep(i, T3_NONE); memset(&W, 0, sizeof W); W.there = there; W.plays = plays; W.ms = 500; up = answer = covered = dead = asked = 0; whose = -1; t_log[0] = 0; memset(&B, 0, sizeof B); }
static int fits(void)
{
    int ok = ui_text_w(&UI_L, B.head) <= TL_IN, w = 0;
    for (int i = 0; i < TB_LINES; i++) if ((w = ui_text_w(&UI_R, B.line[i].text)) > TL_IN) ok = 0;
    return ok && ui_hint_w(UI_I_PUSH, NULL, B.push) + 30 + ui_hint_w(0, "BACK", B.back) <= TL_IN;
}
int main(void)
{
    static const char *const NAME[T3_N] = { "full check", "run all", "headroom", "deck test", "demo", "savings", "graphics chip" };
    for (int who = 0; who < T3_N; who++) {
        fresh(0, 0); CHECK(gate(who, 1000) == T3_GO && !up && xrr_tests_deck3() == T3_ENGINE, "%s: Deck 3 is off: it begins at once, nothing is asked", NAME[who]);
        fresh(1, 0); CHECK(gate(who, 3000) == T3_GO && !up && !strstr(t_log, "asks"), "%s: Deck 3 stands still, nobody hears it: no question", NAME[who]);
        fresh(1, 1); CHECK(gate(who, 60000) == T3_WAIT && up && whose == TB_DECK3 && W.plays && t3_asks(), "%s: Deck 3 plays: a question, and it plays on", NAME[who]);
        CHECK(!strcmp(B.title, "DECK 3") && !strcmp(B.head, "PUSH stops Deck 3 and starts the test") && !strcmp(B.line[0].text, "Deck 3 is playing. This test needs it stopped.") && !strcmp(B.push, "stop it and start") && !strcmp(B.back, "not now"), "in clear words: %s. %s PUSH: %s, BACK: %s", B.head, B.line[0].text, B.push, B.back);
        CHECK(!strcmp(B.line[1].text, "Afterwards its song is back, paused where it was.") && fits(), "and what happens to its song");
        answer = TA_BACK; CHECK(gate(who, 1000) == T3_NOT && !up && W.plays && xrr_tests_deck3() == T3_NONE && !t3_asks(), "%s: BACK: not now, Deck 3 plays on", NAME[who]);
        CHECK(!W.unasked, "nothing was taken before the answer");
        fresh(1, 1); gate(who, 1000); asked = 1; answer = TA_PUSH; CHECK(gate(who, 250) == T3_WAIT && up && !strcmp(B.head, "Hands off. Deck 3 stops.") && !B.push[0], "%s: PUSH: it says that it stops, and PUSH does nothing more", NAME[who]);
        CHECK(gate(who, 3000) == T3_GO && !up && !W.there && whose < 0, "%s: gone, and the test begins without another question", NAME[who]);
        t3_keep(who, T3_NONE); CHECK(xrr_tests_deck3() == T3_NONE && !strcmp(t3_says(), "Deck 3: its song returns."), "%s: the end says what becomes of its song", NAME[who]);
    }
    fresh(1, 1); gate(T3_DECKS, 1000); answer = TA_USB; CHECK(gate(T3_DECKS, 500) == T3_NOT && W.plays, "USB STOP: the test does not begin");
    fresh(1, 1); CHECK(gate(T3_DECKS, 290000) == T3_WAIT && gate(T3_DECKS, 20000) == T3_NOT && W.plays && !up && strstr(t_log, "nobody answered"), "nobody answers for 5 minutes: nothing was done");
    fresh(1, 1); dead = 1; CHECK(gate(T3_DECKS, 1000) == T3_NOT && W.plays, "no box can be shown: no test, for nobody could say yes");
    fresh(1, 1); gate(T3_DECKS, 1000); covered = 1; gate(T3_DECKS, 400000); CHECK(!up && W.plays && t3_asks(), "a list or a message lies over it: it waits, however long"); covered = 0; CHECK(gate(T3_DECKS, 500) == T3_WAIT && up, "and is back afterwards");
    fresh(1, 1); W.ms = 60000; gate(T3_DECKS, 500); asked = 1; answer = TA_PUSH; CHECK(gate(T3_DECKS, 20000) == T3_NOT && strstr(t_log, "did not go off") && xrr_tests_deck3() == T3_NONE, "Deck 3 does not go: the test does not begin over it");
    fresh(1, 1); W.ms = 60000; gate(T3_DECKS, 500); asked = 1; answer = TA_PUSH; gate(T3_DECKS, 1000); answer = TA_BACK; CHECK(gate(T3_DECKS, 500) == T3_NOT && !up, "BACK while it goes: not now");
    fresh(1, 1); gate(T3_DECKS, 1000); W.plays = 0; CHECK(gate(T3_DECKS, 3000) == T3_GO && !up, "the DJ stops it by hand while it is asked: that is the answer");
    /* one inside another */
    fresh(1, 1); gate(T3_ALL, 500); asked = 1; answer = TA_PUSH; gate(T3_ALL, 3000); CHECK(gate(T3_ROOM, 250) == T3_GO && gate(T3_DECKS, 250) == T3_GO && !up, "run all has asked: the tests inside do not ask again");
    t3_keep(T3_ROOM, T3_NONE); CHECK(xrr_tests_deck3() == T3_ENGINE, "one of them ends: the song does not come back in between"); t3_keep(T3_DECKS, T3_NONE); t3_keep(T3_ALL, T3_QUIET); CHECK(xrr_tests_deck3() == T3_QUIET, "the profile after it: no song comes back while it measures");
    t3_keep(T3_ALL, T3_NONE); CHECK(xrr_tests_deck3() == T3_NONE, "all over");
    fresh(1, 1); gate(T3_FULL, 500); t3_keep(T3_FULL, T3_NONE); CHECK(!up && !t3_asks() && W.plays, "the test is called off while it asks: the question goes with it");
    /* every line for the end */
    static const char *const SAY[] = { "", "Deck 3: its song returns.", "Deck 3: its song is back, paused.", "Deck 3 is empty now. Load a song on it." };
    for (int k = 0; k < 4; k++) { W.kept = k; CHECK(!strcmp(t3_says(), SAY[k]) && ui_text_w(&UI_R, SAY[k]) <= TL_IN && strlen(SAY[k]) < 48, "the end: %s", t3_says()); }
    W.kept = 9; CHECK(!t3_says()[0], "no other word");
    CHECK(!W.unasked, "a Deck 3 that plays was never taken without a yes");
    printf("RESULT %s (%d checks, %d failed)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
