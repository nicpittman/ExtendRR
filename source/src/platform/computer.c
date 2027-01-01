/* computer.c -- ExtendRR platform: is the player a controller for a computer now (see computer.h)?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player keeps no auto standby in that mode: its PcController is one of those its power manager asks, and says no while
 * its byte +0x69 is set (CODE; the byte in both modes on a unit: *unconfirmed*). So it is found in the power manager's list
 * by its function's address, and only that byte is read. Nothing is called but the getter, which is checked first.
 */
#include "../core/xrr.h"
#include "computer.h"
#include "peek.h"

int rrp_computer_mode(void)
{
    uint32_t g[2], pm, w, list, n, at, vt, fn;
    if (rrp_peek(A_PM_GET, g, sizeof g) || g[0] != PMG_W0 || g[1] != PMG_W1) return -1;
    pm = (uint32_t)(uintptr_t)CALL(fn_getinst, A_PM_GET)();
    if (!pm || rrp_peek_word(pm, &w) || w != PM_VPTR || rrp_peek_word(pm + PM_PERM, &list) || rrp_peek_word(pm + PM_NPERM, &n) || n > 16) return -1;
    for (uint32_t i = 0; i < n; i++) {
        if (rrp_peek_word(list + 4 * i, &at) || !at || rrp_peek_word(at, &vt) || rrp_peek_word(vt + 8, &fn) || fn != AS_PCC_THK) continue;
        return rrp_peek_word(at - AS_PCC_ADJ + AS_PCC_ON, &w) ? -1 : (w >> 8 & 0xff) != 0;
    }
    return -1;
}
