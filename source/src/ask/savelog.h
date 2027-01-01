/* savelog.h -- ExtendRR: MODS menu > More > Logs and tests > Save log.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SAVELOG_H
#define XRR_SAVELOG_H

int         savelog_start(void);         /* one press, one file: 0 = begun, -1 = one is still being written, or no thread */
int         savelog_error(void);         /* why the last one FAILED: the errno */
int         savelog_stick(char *where, size_t n);      /* that stick's root folder, open; close() it soon, USB STOP waits for it. -1 = no such stick */
const char *savelog_text(void);          /* SAVE, SAVING, SAVED, NO STICK or FAILED. Any thread */
/* The other way: a file from the root of the stick with ExtendRR.txt, at most so many bytes of it. Returns how many; -1 = no such stick,
 * -2 = no such file, -3 = it cannot be read. where: the stick's name, for the log. Waits for the stick: not from a thread that may not */
long        savelog_read(const char *file, void *to, size_t most, char *where, size_t n);
/* A text as a new file ExtendRR_LOG/<name>-N.txt on that stick. 0 = begun, -1 = one is still being
 * written, or no thread. said: *state 0 = not yet, 1 = written (returns the file's name), -1 = no such stick, -2 = failed */
int         savelog_put(const char *name, const char *text);
const char *savelog_put_said(int *state);
void        savelog_rest(void);          /* the menu opens: SAVE again, unless one is being written */

#endif
