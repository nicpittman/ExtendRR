/* eqtwin_host.c -- ExtendRR Studio: a style per deck. On the unit eqtwin.c gives deck 2's EQ tables of its own; Studio plays
 * no sound and has no EQ to give them to, so here it is only said to work, and the page works as on the unit.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include <stdint.h>
#include "player.h"
#include "../../source/src/abi/rr108.h"
#include "../../source/src/mods/mixer/eqtwin.h"

static uint32_t g_words[2];
int eqtwin_init(const float *const from[EQT_TABLES]) { (void)from; g_words[0] = EQ_TAB_MID; g_words[1] = EQ_TAB_HI; return 0; }
int eqtwin_ok(void) { return 1; }
volatile uint32_t *eqtwin_words(void) { return g_words; }
void eqtwin_poll(void) {}
int eqtwin_use(int on) { (void)on; return 0; }
uint32_t eqtwin_vptr(void) { return EQ_VPTR; }
int eqtwin_channel(int deck, uint32_t *ch)
{
    uint32_t mixer = *(const uint32_t *)(uintptr_t)A_ME_SINGLETON;
    if (!mixer || deck < 0 || deck > 1) return -1;
    *ch = ((const uint32_t *)(uintptr_t)*(const uint32_t *)(uintptr_t)mixer)[deck];
    return *ch ? 0 : -1;
}
