/* deck3.c -- ExtendRR: a test needs the engine that Deck 3 plays with (see deck3.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../deckc/deckc.h"
#include "../../ask/deck3.h"
#include "tests.h"

#define GONE_MS   12000                          /* Deck 3 needs one or two looks to go; a song on its way to deck 1 or 2 longer */
#define NOBODY_MS 300000                         /* nobody answers */

static int g_need[T3_N], g_asks = -1;            /* what each of them needs; who has the question up */
static long g_since;

int xrr_tests_deck3(void) { int m = T3_NONE; for (int i = 0; i < T3_N; i++) { int n = __atomic_load_n(&g_need[i], __ATOMIC_ACQUIRE); if (n > m) m = n; } return m; }
int t3_asks(void) { return __atomic_load_n(&g_asks, __ATOMIC_ACQUIRE) >= 0; }
static int plays(void) { return xrr_deckc_plays && xrr_deckc_plays(); }
static int there(void) { return xrr_deckc_there && xrr_deckc_there(); }
static void asks(int who) { __atomic_store_n(&g_asks, who, __ATOMIC_RELEASE); }
static void no_question(void) { if (t3_asks()) { asks(-1); if (ts_box_free(TB_DECK3)) ts_box_end(); } }
void t3_keep(int who, int what)
{
    if (what != T3_ENGINE && g_asks == who) no_question();
    __atomic_store_n(&g_need[who], what, __ATOMIC_RELEASE);
}
static int not_now(int who, const char *why) { xrr_log("TEST_DECK3 %s", why); t3_keep(who, T3_NONE); no_question(); return T3_NOT; }
static int question(int going)                   /* 1 = it is up, or will be */
{
    struct ts_box b;
    memset(&b, 0, sizeof b);
    snprintf(b.title, sizeof b.title, "DECK 3");
    snprintf(b.head, sizeof b.head, going ? "Hands off. Deck 3 stops." : "PUSH stops Deck 3 and starts the test");
    snprintf(b.line[0].text, sizeof b.line[0].text, going ? "The test starts in a moment." : "Deck 3 is playing. This test needs it stopped.");
    if (!going) snprintf(b.line[1].text, sizeof b.line[1].text, "Afterwards its song is back, paused where it was.");
    if (!going) snprintf(b.push, sizeof b.push, "stop it and start");
    snprintf(b.back, sizeof b.back, "not now");
    if (ts_covered()) { ts_box(NULL); return 1; }
    return ts_box(&b);
}
int t3_gate(int who)
{
    long now = xrr_now_ms(); int said;
    if (xrr_tests_deck3() == T3_ENGINE) {        /* asked already, or the test around this one has it */
        if (g_need[who] != T3_ENGINE) { t3_keep(who, T3_ENGINE); g_since = now; }
        if (!there()) { no_question(); return T3_GO; }
        if (t3_asks()) { if (ts_box_answer() >= TA_BACK) return not_now(who, "not now"); question(1); }
        return now - g_since > GONE_MS ? not_now(who, "Deck 3 did not go off") : T3_WAIT;
    }
    if (!plays()) {                              /* nobody hears it: no question */
        no_question(); t3_keep(who, T3_ENGINE); g_since = now;
        return there() ? T3_WAIT : T3_GO;
    }
    if (!t3_asks()) {
        if (ts_box_init()) return not_now(who, "Deck 3 plays and nobody could be asked: the test does not start");
        ts_box_begin(TB_DECK3, NULL); asks(who); g_since = now;
        xrr_log("TEST_DECK3 it plays, so the test asks first");
    }
    said = ts_box_answer();
    if (said >= TA_BACK) return not_now(who, "not now");
    if (said == TA_PUSH) { xrr_log("TEST_DECK3 PUSH: Deck 3 stops for the test"); t3_keep(who, T3_ENGINE); g_since = now; question(1); return T3_WAIT; }
    if (!question(0)) return not_now(who, "Deck 3 plays and there is no place for the question: the test does not start");
    if (ts_covered()) g_since = now;
    return now - g_since > NOBODY_MS ? not_now(who, "nobody answered") : T3_WAIT;
}
const char *t3_says(void)
{
    static const char *const SAY[] = { [XRR_DC_KEPT_NONE] = "", [XRR_DC_KEPT_COMES] = "Deck 3: its song returns.", [XRR_DC_KEPT_BACK] = "Deck 3: its song is back, paused.", [XRR_DC_KEPT_GONE] = "Deck 3 is empty now. Load a song on it." };
    int k = xrr_deckc_kept ? xrr_deckc_kept() : 0;
    return k >= 0 && k < (int)(sizeof SAY / sizeof *SAY) ? SAY[k] : "";
}
