/* keep_stop.h -- ExtendRR: USB STOP and the songs in memory: what is said before, and whether the stick is let go of (keep_stop.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef KEEP_STOP_H
#define KEEP_STOP_H
/* The player's threads, for each deck, as soon as the button goes down. how: what that deck will do (stays() in keep.c). Nothing has happened yet: the
 * player waits for the button to be held, and one that is let go of before that changes nothing */
void ku_pressed(int deck, int kind, int how);
void ku_released(void);
void ku_goes(int kind, int pulled);              /* the player's thread: the stick goes now */
void ku_look(long now);                          /* the keeper, ten times a second: is it unmounted? One or two lines in the log */
#endif
