/* host_vjfar_test.c -- ExtendRR: VJ View's upper rows drawn into other memory, for the graphics chip: the part far_rows() of visual_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define main visual_test_main
#include "visual_test.c"
#undef main
int main(void)
{
    dm_both(g_t); far_rows();
    printf("RESULT %s (%d checks, %d failures)\n", g_fail ? "FAIL" : "ALL_PASS", g_pass + g_fail, g_fail);
    return g_fail != 0;
}
