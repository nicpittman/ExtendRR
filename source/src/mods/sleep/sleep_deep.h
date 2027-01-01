/* sleep_deep.h -- ExtendRR sleep's narrow, reversible low-work surface. */
#ifndef XRR_SLEEP_DEEP_H
#define XRR_SLEEP_DEEP_H
#include "../../core/xrr.h"

int  xrr_sleep_lamps(int on);        /* the lamps alone, beside the screen saver's picture: 0 = done, -1 = refused. On: poll thread. Off: any */
int  xrr_sleep_lights(int on);       /* the lamps and the display work, with the black screen: the same */
void xrr_sleep_lamps_keep(int on);   /* 1: once a second by the poll thread, or they come back by themselves after 3 s. 0: a touch, any thread: back now */
int  xrr_sleep_dark(void);           /* any thread: the lamps are out by us */
int  xrr_sleep_woken_by(long since);  /* 1 = that press woke the player up, and is nothing else. Key thread */
#endif
