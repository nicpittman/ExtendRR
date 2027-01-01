/* btnnamed.h -- ExtendRR: a button by what it does, from the one table of all buttons (buttons.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For texts that name a key: the tips, the guide ask for the function in the table's own words ("Search"), and say the key
 * that has it now ("HOLD BROWSE"). A button that moves is then right everywhere. Menu thread, as the table.
 */
#ifndef XRR_BTNNAMED_H
#define XRR_BTNNAMED_H
#include <stddef.h>
/* The first button that does `does` and works now. 1 = its name is in o; 0 = the table has it, but it is off or not here now (o: its name
 * all the same); -1 = no line of the table says so (o is empty): a test fails on that */
int btn_named(const char *does, char *o, size_t n);
#endif
