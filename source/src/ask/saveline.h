/* saveline.h -- ExtendRR: one setting kept in the DJ's own ExtendRR.txt (see saveline.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SAVELINE_H
#define XRR_SAVELINE_H
#include <stddef.h>

/* All weak: Studio and most tests have no stick, and do without it */
enum { SL_NOTHING, SL_AT_WORK, SL_WAITS, SL_SAVED, SL_NOT };      /* WAITS: until the recording on that stick ends */
/* key = val on the stick with ExtendRR.txt, in a moment, on a thread of its own. was: what the row showed before: it gets that back if it cannot
 * be saved. Asked again meanwhile: only the last value is written. 0 = taken. Any thread */
int  savelog_line(const char *key, const char *val, const char *was) __attribute__((weak));
int  savelog_line_said(char *out, size_t n) __attribute__((weak));      /* one of SL_, and one line about it for the DJ */
int  savelog_line_busy(void) __attribute__((weak));      /* 1 = a line is on its way to the stick, whoever asked for it */
void savelog_line_usbstop(void) __attribute__((weak));                 /* the button was pressed: nothing touches a stick for a while */

/* The work on the text alone. The file is b, n bytes long. 0 = it says so already; 1 = put[len] belongs at `at` (at == n: behind the end);
 * -1 = the player would not read it: the file is as long as it may be */
#define SL_PUT 96
#define SL_MOST 131072                           /* the loader refuses a longer file */
struct sl_edit { size_t at; int len; char put[SL_PUT]; };
int  sl_edit(const char *b, size_t n, const char *key, const char *val, struct sl_edit *e);
#endif
