/* savenow.h -- ExtendRR: the one call with which every test puts its result on the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SAVENOW_H
#define XRR_SAVENOW_H

/* Log and telemetry together, now, as new files on the stick with ExtendRR.txt. For a test that ended, also halfway or because it was refused.
 * who: its name, for the log. Any thread, returns at once. One that is asked for while another is being written comes after it, so the
 * file always has everything that was in the log when this was called. 0 = it will be done, -1 = there is no thread for it. */
int         xrr_save_now(const char *who);
/* How it went, for the test's box, 44 letters at most: "" nothing asked yet, SAVING TO USB, SAVED TO USB, or NOT SAVED: and why */
const char *xrr_save_said(void);
int         xrr_save_state(void);        /* 0 nothing asked yet, 1 at work, 2 saved, -1 not saved */

#endif
