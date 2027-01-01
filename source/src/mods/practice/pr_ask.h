/* pr_ask.h -- ExtendRR: beatmatching practice, the question before it starts while another mode has the decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "Switch the other modes off?" PUSH: off they go, and the session starts as soon as none of them has a deck any more. BACK, or no
 * answer for half a minute: nothing changes, and practice is off again. No lock, no clock, no setting in here: tests/host_prask_test.c.
 */
#ifndef PR_ASK_H
#define PR_ASK_H
enum { PRM_RADIO = 1, PRM_AUTOMIX = 2, PRM_ARCADE = 4 };       /* the modes that have the decks */
enum { PRA_NONE, PRA_ASKS, PRA_ENDS };                          /* nothing asked; the question is up; answered with yes, they end */
enum { PRD_WAIT, PRD_START, PRD_SWITCH, PRD_NO };               /* what to do now: nothing, the session, switch them off, practice off */
enum { PRK_NONE, PRK_YES, PRK_BACK };
#define PR_ASK_MS 30000
#define PR_END_MS 20000                                         /* a mix that runs is given back slowly; then it is said that it did not work */
struct pr_ask { int st; long since; };
/* wanted: practice has a level and the menu is closed. modes: PRM_, those that are on. free: the screen has room for the box */
static inline int pr_ask_step(struct pr_ask *a, int wanted, int modes, int key, int free, long now)
{
    if (!wanted) { a->st = PRA_NONE; return PRD_WAIT; }
    if (!modes) { a->st = PRA_NONE; return PRD_START; }
    switch (a->st) {
    case PRA_NONE: if (free) { a->st = PRA_ASKS; a->since = now; } return PRD_WAIT;
    case PRA_ASKS:
        if (key == PRK_YES) { a->st = PRA_ENDS; a->since = now; return PRD_SWITCH; }
        if (key == PRK_BACK || now - a->since > PR_ASK_MS) { a->st = PRA_NONE; return PRD_NO; }
        return PRD_WAIT;
    default:
        if (now - a->since > PR_END_MS) { a->st = PRA_NONE; return PRD_NO; }
        return PRD_WAIT;
    }
}
#endif
