/* host_prask_test.c -- ExtendRR: the question before beatmatching practice (src/mods/practice/pr_ask.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/mods/practice/pr_ask.h"

int main(void)
{
    struct pr_ask a = { 0 }; int d;
    CHECK(pr_ask_step(&a, 1, 0, 0, 1, 1000) == PRD_START, "Q1 no other mode is on: it starts, nothing is asked");
    d = pr_ask_step(&a, 1, PRM_RADIO, 0, 0, 1000); CHECK(d == PRD_WAIT && a.st == PRA_NONE, "Q2 no room on the screen: it waits, and does not start by itself");
    d = pr_ask_step(&a, 1, PRM_RADIO, 0, 1, 1100); CHECK(d == PRD_WAIT && a.st == PRA_ASKS, "Q3 Radio is on: asked");
    d = pr_ask_step(&a, 1, PRM_RADIO, PRK_YES, 1, 2000); int e = pr_ask_step(&a, 1, PRM_RADIO, PRK_YES, 1, 2100); CHECK(d == PRD_SWITCH && e == PRD_WAIT && a.st == PRA_ENDS, "Q4 PUSH: switched off once, however often it is pressed");
    d = pr_ask_step(&a, 1, PRM_RADIO, 0, 1, 9000); e = pr_ask_step(&a, 1, 0, 0, 1, 9100); CHECK(d == PRD_WAIT && e == PRD_START && a.st == PRA_NONE, "Q5 it starts when the mix was given back, not before");
    pr_ask_step(&a, 1, PRM_AUTOMIX, 0, 1, 0); d = pr_ask_step(&a, 1, PRM_AUTOMIX, PRK_BACK, 1, 500); CHECK(d == PRD_NO && a.st == PRA_NONE, "Q6 BACK: practice is off, Automix stays");
    pr_ask_step(&a, 1, PRM_ARCADE, 0, 1, 0); d = pr_ask_step(&a, 1, PRM_ARCADE, 0, 1, PR_ASK_MS); e = pr_ask_step(&a, 1, PRM_ARCADE, 0, 1, PR_ASK_MS + 1); CHECK(d == PRD_WAIT && e == PRD_NO, "Q7 no answer for 30 s is no");
    pr_ask_step(&a, 1, PRM_RADIO, 0, 1, 0); d = pr_ask_step(&a, 1, 0, 0, 1, 300); CHECK(d == PRD_START, "Q8 the mode went off meanwhile: it starts");
    pr_ask_step(&a, 1, PRM_RADIO, 0, 1, 0); d = pr_ask_step(&a, 0, PRM_RADIO, PRK_YES, 1, 300); CHECK(d == PRD_WAIT && a.st == PRA_NONE, "Q9 practice off in the menu while it asks: the question goes, Radio stays");
    pr_ask_step(&a, 1, PRM_RADIO, 0, 1, 0); pr_ask_step(&a, 1, PRM_RADIO, PRK_YES, 1, 1); d = pr_ask_step(&a, 1, PRM_RADIO, 0, 1, PR_END_MS + 2); CHECK(d == PRD_NO, "Q10 a mode that does not end: no session over it");
    RESULT();
}
