/* eqtwin_stub.h -- ExtendRR: deck 2's own EQ tables for the host tests of eqset.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * eqtwin.c has a test of its own (host_eqtwin_test.c). Here are only its two words and whether deck 2 is on them.
 */
static uint32_t t_twin[2];                       /* MID + LOW, HIGH */
static int t_can = 1, t_on, t_swaps;             /* t_can = 0: refused; t_on: deck 2 is on its own words */

int eqtwin_init(const float *const from[EQT_TABLES]) { (void)from; t_twin[0] = EQ_TAB_MID; t_twin[1] = EQ_TAB_HI; t_on = 0; return t_can ? 0 : -1; }
int eqtwin_ok(void) { return t_can; }
volatile uint32_t *eqtwin_words(void) { return t_twin; }
int eqtwin_use(int on) { if (!t_can || t_on == on) return -1; t_on = on; t_swaps++; return 0; }
uint32_t eqtwin_vptr(void) { return 4712; }
void eqtwin_poll(void) {}
int eqtwin_channel(int d, uint32_t *c) { (void)d; (void)c; return -1; }
