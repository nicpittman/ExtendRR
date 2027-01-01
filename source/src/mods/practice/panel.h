/* panel.h -- ExtendRR: beatmatching practice, what it shows on the screen (panel.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Practice thread only, but for pr_menu_open(). Without the menu's two looks and CDJ View in the
 * source there is nothing of it: practice then has the small readout alone.
 */
#ifndef PR_PANEL_H
#define PR_PANEL_H
#include "bm_core.h"

int  pr_panel_session(int on);                      /* at the start and the end of a session. 1 = the end was said on the screen */
int  pr_panel(const struct bm_game *g, int next, long now);      /* every step: 1 = the screen says it, 0 = use the readout. next: the level chosen for the next round, -1 = none */
int  pr_panel_result(int away);                     /* 1 = a round's result is up. away: and it goes now (PUSH, BACK); else it stays until the next round. Any thread */
void pr_panel_joke(void);                           /* SYNC was pressed: the line has a word for it. Any thread */
int  pr_panel_ask(const char *on, int ends);        /* the question, on = the modes that are on; NULL takes it away. 1 = it is up */
int  pr_panel_free(void);                           /* 1 = the PLAY screen or a view of ours is there: a question can be asked */
int  pr_menu_open(void);                            /* 1 = the MODS menu or browser is open: the keys are its */
#endif
