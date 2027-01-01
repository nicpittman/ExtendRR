/* awake.h -- ExtendRR platform: the player's own screen saver and its power off by itself.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Both count from the last key and know nothing of what ExtendRR plays: Deck 3, a film, the Groovebox. Who plays something says so here.
 * What they do and where their words are: rr108.h, "What the screen saver does". Nothing is called that is not the known code.
 */
#ifndef RRP_AWAKE_H
#define RRP_AWAKE_H
#include <stdint.h>

enum { RRP_SAVER = 1, RRP_STANDBY = 2 };
/* Their time begins anew, as with a key: the moment it started is set to now by the player's own clock, one word, and nothing else.
 * Only a timer that runs, of an object that is the known one. Should the player set or stop it at the same moment, that stands: it
 * writes the same time, or the period. which: RRP_SAVER | RRP_STANDBY; returned: those that ran. Any thread */
int rrp_awake_anew(int which);
/* The same for both, and for the next ms our own Auto screen off (src/mods/sleep) waits too */
int rrp_stay_awake(long ms);
int rrp_kept_awake(void);              /* 1 = somebody said so, and that time is not over */

struct rrp_saver { int runs, may; };   /* its timer runs; the player's last answer to "may the screen go dark now" */
int rrp_saver_look(struct rrp_saver *s);      /* 0 = read, -1 = not the known one */
/* The player's own dimming now, without its 5 minutes, whatever SCREEN SAVER says; and its own way back. Waits for the message thread.
 * The first button does the same as after its own screen saver: it brings the light back and does its job. 0 = done, -1 = not the known code */
int rrp_saver_dim(void);
int rrp_saver_wake(void);
/* The light on its own, for as long as the player runs: 1 .. 5 as its LCD BRIGHTNESS, but never brighter than that one, which stays as it
 * is and is what gets saved. 0 = back to it. Waits for the message thread. 0 = done, -1 = not the known code, or no number of the player's */
int rrp_light(int step);
/* After POWER MANAGEMENT was set to 20 MIN: the time begins, if the player permits it (rr108.h). 1 = it runs, 0 = not now, -1 = not the known code */
int rrp_standby_begin(void);
#endif
