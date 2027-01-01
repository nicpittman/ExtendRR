/* sleep_pic.h -- ExtendRR: the screen saver, the picture before the screen goes black (sleep.c): one of VJ View's, lent to CDJ View's thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SLEEP_PIC_H
#define XRR_SLEEP_PIC_H
int  sleep_pic_start(const char *name);     /* name: a picture as vj_picture has it, any other word: AURORA. 0 = it was asked for; -1 = not now: a game or a film has the screen. The poll thread */
int  sleep_pic_shows(void);     /* 1 = it is on the screen now */
int  sleep_pic_end(void);       /* 1 = it was asked for or up, and goes. Any thread, never waits */
int  sleep_pic_asked(void);     /* 1 = nobody has ended it: not sleep_pic_end, not SHIFT + BACK, not a fault in it */
#endif
