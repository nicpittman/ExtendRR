/* look_none.c -- ExtendRR host tests: look_test.c draws the menu without the parts behind it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
const char *xrr_eq_word(int style) { static const char *const W[] = { "STOCK", "+12 DB", "WIDE", "PRECISE", "SUB", "OWN" }; return style >= 0 && style < 6 ? W[style] : "?"; }      /* mixer/eq_style.c */
void splash_card(unsigned short *px, long el, long of, int loaded, int refused) {}      /* splash/splash_card.c: the other look's */
int xrr_cfx_mine(int b) { return 0; }                    /* colorfx: what a button of MY BANK plays */
int xrr_cfx_choices(void) { return 1; }
const char *xrr_cfx_choice(int k, int whole) { return "STOCK"; }
int xrr_rrfx_bank(void) { return 0; }                    /* rrfx: which bank the BEAT FX buttons play; there is no own one here */
int xrr_rrfx_mine(void) { return 0; }
int xrr_rrfx_set_bank(int bank) { return 0; }
int xrr_rrfx_wants(int bank, int p) { static const int T[3] = { 5, 1, 4 }; return bank ? 1 + (bank * 3 + p) % 8 : T[p]; }      /* what its three positions play: at STOCK as printed */
int xrr_rrfx_place(int bank, int p) { return xrr_rrfx_wants(bank, p); }
const char *xrr_rrfx_where(int p) { static const char *const T[3] = { "ECHO", "REVERB", "FLANGER" }; return T[p]; }
