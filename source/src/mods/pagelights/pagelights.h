/* pagelights.h -- the lamps of the top row and of the sources that a page of ours stands for.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As ModeIndicator 0xf7430 has it (CODE): the song list lights BROWSE and the button of its stick, TAG LIST
 * lights only TAG LIST, UTILITY only MENU; INFO comes on beside the list or tag list that it lies over.
 */
#ifndef XRR_PAGELIGHTS_H
#define XRR_PAGELIGHTS_H
#include "../../ask/menu.h"          /* PL_ */
void xrr_page_lights(void);               /* menu thread, every time round: hands its page to the player's screen task */
#endif
