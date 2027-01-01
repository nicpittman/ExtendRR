/* host_fxdeck_test.c -- ExtendRR: the FX page WITH DECKS, its banks and the pads, on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real fx_bank.c and fx_pads.c. The player and the other mods that can have the pads are played by hand here. At the end the key
 * thread and the page's thread run at the same time: each press comes with its release, however long the page's thread is held up.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/beatx/fx_bank.c"
#include "../src/mods/beatx/fx_pads.c"

static int done, bad;
static void check(int ok, const char *what) { done++; bad += !ok; printf("%s %s\n", ok ? "PASS" : "FAIL", what); }

/* the player and the others */
static long t_now; static int t_menu, t_deck3, t_stems[2], t_samples[2], t_groove[2], t_mode[2] = { 1, 1 };
long xrr_now_ms(void) { return t_now; }
int  xrr_page_open(void) { return t_menu; }
int  xrr_deckc_sign(void) { return t_deck3; }
int  xrr_samples_pads(int d) { return t_samples[d]; }
int  xrr_groove_pads(int d) { return t_groove[d]; }
void sct_state(int d, int *on, unsigned *muted, int *bypass) { *on = t_stems[d]; *muted = 0; *bypass = 0; }
int  rrp_deck_innards(int d, uint32_t *pl, uint32_t *inn) { *pl = 1; *inn = (uint32_t)d << 16; return 0; }
int  rrp_peek(uint32_t a, void *v, size_t n) { (void)n; *(uint32_t *)v = (uint32_t)t_mode[a >> 16 & 1]; return 0; }
static padl_lend_fn t_lent;
int  padl_lend(padl_lend_fn fn) { t_lent = fn; return 0; }

static int key(unsigned id, int d, unsigned op) { return fx_pads_key(id, (unsigned)d + 1, op, NULL); }
static int down(int pad) { return key(RRP_KEY_PAD1 + (pad & 3), pad >> 2, RRP_OP_DOWN); }
static int up(int pad) { return key(RRP_KEY_PAD1 + (pad & 3), pad >> 2, RRP_OP_UP); }
static int is(int pad, int d, int ms) { struct fx_pad p; return fx_pads_next(&p) && p.pad == pad && p.down == d && (ms < 0 || p.ms == ms); }
static int none(void) { struct fx_pad p; return !fx_pads_next(&p); }

static int g_not = -1;
static int can(int c) { return c != g_not; }
static void banks(void)
{
    struct fx_bank b[FXB_MAX]; int all = 1, once = 1, names = 1, fits = 1, at;
    for (int k = 0; k < 192; k++) {
        int more = k & 1, pairs = k >> 1 & 1, guest = k >> 2 & 1, picks = k >> 3 & 1 ? 5 : 0, snaps = k >> 4 & 1, c5 = k >> 5 & 3, colors = c5 == 2 ? 16 : c5 == 3 ? 0 : 4 * c5, btn = k >= 96, n = fx_banks(b, more, colors, pairs, picks, snaps, btn, guest), seen[FXT_BTN + FXB_N] = { 0 };
        fits &= n <= FXB_MAX;
        for (int i = 0; i < n; i++) { names &= b[i].name && (b[i].name[0] || (guest && i == n - 1)); for (int j = 0; j < FXB_N; j++) if (b[i].cell[j] != FXT_NONE) seen[b[i].cell[j]]++; }
        for (int c = 0; c < FXT_BTN + FXB_N; c++) {
            int ours_more = c == FXT_RISER || (c >= 12 && c <= 17), here = c < FXT_N ? more || !ours_more : c <= FXT_N + FX_OWN ? pairs : c >= FXT_WAY && c < FXT_SET ? 1 : c >= FXT_SET && c < FXT_SET + picks ? 1 : c == FXT_OFF ? 1 : c >= FXT_BTN ? btn : c >= FXT_SNAP ? snaps : c >= FXT_GUEST && guest;
            if (c >= FXT_COLOR && c < FXT_OFF) continue;               /* the full page's: here each COLOR FX has a tile of its own */
            if (c >= FXT_CFX && c < FXT_END) here = c - FXT_CFX < colors;
            if (here && !seen[c]) { all = 0; printf("INFO mix %d: tile %d is not there\n", k, c); }
            if (seen[c] > 1 || (!here && seen[c])) { once = 0; printf("INFO mix %d: tile %d is there %d times\n", k, c, seen[c]); }
        }
    }
    check(all, "every effect, way out, pair, pattern and tile of somebody else is in a bank, with every mix of the settings");
    check(once, "each once, and none that is switched off"); check(fits && names, "never more banks than there is room for, and each has a name");
    /* ALL EFFECTS: the same tiles, COLOR FX on the pads of deck 1 and BEAT FX on those of deck 2 */
    { int same = 1, side = 1, room = 1, first = 1, more_sides = 1;
      for (int k = 0; k < 128; k++) {
        static struct fx_bank a[FXB_MAX]; int more = k & 1, pairs = k >> 1 & 1, picks = k >> 2 & 1 ? 5 : 0, c5 = k >> 3 & 3, colors = c5 == 2 ? 16 : c5 == 3 ? 0 : 4 * c5, snaps = k >> 5 & 1, btn = k >> 6 & 1, was = 0, is = 0, grid = 1, seen[FXT_BTN + FXB_N] = { 0 };
        int n1 = fx_banks(a, more, colors, pairs, picks, snaps, btn, 1), n2 = fx_banks_sides(b, more, colors, pairs, picks, snaps, btn, 1); room &= n2 <= FXB_MAX;
        for (int i = 0; i < n1 * 8; i++) if (a[i / 8].cell[i % 8] != FXT_NONE) seen[a[i / 8].cell[i % 8]]++, was++;
        for (int i = 0; i < n2 * 8; i++) { int c = b[i / 8].cell[i % 8]; if (c != FXT_NONE) same &= seen[c]-- == 1, is++; }
        same &= was == is;
        for (int r = 0; r < n2; r++) {
            if (!b[r].grid) grid = 0; else first &= grid;      /* the rows of effects come first, one after the other */
            for (int i = 0; i < 8 && b[r].grid; i++) { int c = b[r].cell[i], color = c >= FXT_CFX && c < FXT_END, end = c == FXT_WAY + FXW_CUT || c == FXT_WAY + FXW_ECHO || c == FXT_OFF; if (c != FXT_NONE) side &= (i < 4) == (color || end); }
        }
        int g = 0; while (g < n2 && b[g].grid) g++; more_sides &= g <= 5;
      }
      check(same, "ALL EFFECTS: every tile WITH DECKS has, once, with every mix of the settings"); check(side, "COLOR FX and the ways to end one at the left, BEAT FX at the right");
      check(room && first && more_sides, "five rows of effects at most, before the others, and never more than there is room for"); }
    int n = fx_banks(b, 1, 16, 1, 5, 1, 1, 1), c = 0, steps = 0, last;
    do { last = c; c = fx_bank_go(b, n, c, 1, 0, can); steps++; } while (c != last && steps < 99);
    check(c == FXT_GUEST + 7 && steps == 8 + 16 + 8 + 7 + 6 + 5 + 8 + 8 + 8, "TURN: through all tiles, past the empty places, and it stays on the last one");
    for (steps = 0; steps < 99 && (last = c, (c = fx_bank_go(b, n, c, -1, 0, can)) != last); steps++) {}
    check(c == 0, "and back to the first");
    g_not = 1; check(fx_bank_go(b, n, 0, 1, 0, can) == 2, "a tile that cannot be chosen is passed"); g_not = -1;
    c = 4; for (int i = 0; i < 11; i++) c = fx_bank_go(b, n, c, 1, 1, can);
    check(fx_bank_of(b, n, c, &at) == n - 1, "SHIFT + TURN: bank after bank to the last one");
    c = fx_bank_go(b, n, 3, 1, 1, can); check(fx_bank_of(b, n, c, &at) == 1 && at == 3 && c == 14, "at the same place: from REVERB to TREMOLO under it"); c = 11; for (int i = 0; i < 4; i++) c = fx_bank_go(b, n, c, 1, 1, can);
    check(fx_bank_of(b, n, c, &at) == 4 && (at == 5 || at == 7), "or the nearest one that has a tile"); check(fx_bank_go(b, n, FXT_COLOR, 1, 0, can) == 0, "from a tile that has no bank to the first");
}
static void whose(void)
{
    check(!down(0) && !up(0) && none(), "page closed: the pads are the player's"); check(!t_lent, "and its lights are not touched");
    fx_pads_page(1, 1); t_now = 1000;
    check(xrr_fxpage_pads(0) && xrr_fxpage_pads(1) && t_lent, "page open: both sides are effects, and the lights are lent");
    int a = down(5); t_now += 120; check(a && up(5) && is(5, 1, 0) && is(5, 0, 120) && none(), "a pad: its press, then its release with how long it was held");
    down(0); t_now += 50; down(7); t_now += 50; up(0); t_now += 400; up(7);
    check(is(0, 1, 0) && is(7, 1, 0) && is(0, 0, 100) && is(7, 0, 450) && none(), "two pads at once: each has its own time");
    down(2); fx_pads_page(0, 0); t_now += 900; check(up(2) && is(2, 1, 0) && is(2, 0, 900) && none(), "pressed, the page closes, let go: the release is ours too");
    check(!down(2) && !up(2), "and the next press is the player's");
    down(3); fx_pads_page(1, 1); check(!up(3) && none(), "pressed as the player's, the page opens, let go: that release is the player's");
    key(RRP_KEY_SHIFT, 0, RRP_OP_DOWN); { struct fx_pad p; check(down(1) && fx_pads_next(&p) && p.shift && p.down && p.pad == 1 && up(1) && is(1, 0, -1) && none() && xrr_fxpage_takes(0, RRP_KEY_PAD1 + 1), "SHIFT + pad is the page's too: a bank, and no other mod takes it"); } key(RRP_KEY_SHIFT, 0, RRP_OP_UP);
    down(1); key(RRP_KEY_SHIFT, 0, RRP_OP_DOWN); check(up(1) && is(1, 1, 0) && is(1, 0, -1), "SHIFT after the press changes nothing"); key(RRP_KEY_SHIFT, 0, RRP_OP_UP);
    down(6); check(key(RRP_KEY_PAD1 + 2, 1, RRP_OP_CANCEL) && is(6, 1, 0) && is(6, 0, -1) && none(), "a press that is called off is let go");
}
static void modes(void)
{
    t_mode[0] = 2; t_mode[1] = 1;
    down(4); check(!key(RRP_KEY_HOTCUE, 0, RRP_OP_DOWN) && !key(RRP_KEY_HOTCUE, 0, RRP_OP_UP), "HOT CUE on deck 1, which is in BEAT LOOP: the player gets it");
    check(!xrr_fxpage_pads(0) && xrr_fxpage_pads(1), "that side is the player's again, the other one is not"); check(!strcmp(fx_pads_mode(0), "BEAT LOOP"), "and the page can say in which mode");
    check(!down(0) && !up(0), "its pads go to the player");
    check(key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN) && key(RRP_KEY_HOTCUE, 1, RRP_OP_UP), "a mode the deck is in already: the press only gives the pads back, the player does not turn over");
    check(up(4) && is(4, 1, 0) && is(4, 0, -1) && none(), "a pad that was down meanwhile is let go as an effect");
    check(!key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN) && !key(RRP_KEY_HOTCUE, 1, RRP_OP_UP), "the next press of it is the player's");
    fx_pads_page(1, 1); int before = xrr_fxpage_takes(1, RRP_KEY_HOTCUE), other = xrr_fxpage_takes(1, RRP_KEY_BEATJUMP); key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN); int after = xrr_fxpage_takes(1, RRP_KEY_HOTCUE), pad = xrr_fxpage_takes(1, RRP_KEY_PAD1); key(RRP_KEY_HOTCUE, 1, RRP_OP_UP);
    check(before && after && !other && !pad && !xrr_fxpage_takes(1, RRP_KEY_HOTCUE), "another mod that asks about that key hears the same before and after this claim"); key(RRP_KEY_HOTCUE, 0, RRP_OP_DOWN); key(RRP_KEY_HOTCUE, 0, RRP_OP_UP);
    fx_pads_page(1, 0); check(!xrr_fxpage_pads(0), "it stays so while the page is open"); fx_pads_page(0, 0); fx_pads_page(1, 1); check(xrr_fxpage_pads(0) && xrr_fxpage_pads(1), "opened anew they are effects again");
    t_samples[0] = 1; check(fx_pads_who(0) == FXP_SAMPLES && !down(0) && !up(0) && xrr_fxpage_pads(1), "the sample pad has deck 1's: it keeps them"); t_samples[0] = 0;
    t_groove[1] = 1; check(fx_pads_who(1) == FXP_GROOVE && !down(4) && !up(4) && xrr_fxpage_pads(0), "the Groovebox has deck 2's: it keeps them"); t_groove[1] = 0;
    t_stems[1] = 1; check(fx_pads_who(1) == FXP_STEMS && !down(4) && !up(4), "the stems keep deck 2's"); t_stems[1] = 0;
    t_deck3 = 3; check(fx_pads_who(0) == FXP_DECK3 && fx_pads_who(1) == FXP_FX && !down(0) && !up(0), "Deck 3 keeps the left side"); t_deck3 = 1; check(fx_pads_who(0) == FXP_FX, "while the hands are on deck 1 they are effects"); t_deck3 = 0;
    t_menu = 1; check(!down(0) && !up(0) && none(), "the menu over it: the player's"); t_menu = 0;
    down(0); t_samples[0] = 1; check(up(0) && is(0, 1, 0) && is(0, 0, -1), "samples come while a pad is down: it is let go as an effect"); t_samples[0] = 0;
    uint32_t c[4]; fx_pads_light((const uint8_t[8]){ FXPL_THERE, FXPL_ON, FXPL_DARK, FXPL_WAITS, FXPL_WHITE, FXPL_DARK, FXPL_ON, FXPL_DARK }); t_now = 2000;
    { int one = 1, order = 1; fx_pads_page(0, 0); fx_pads_page(1, 1); t_now += 700;      /* the player asks for the lights only now */
      for (int i = 0; i < 9; i++, t_now += 100) { int l = (t_lent(0, c) & 15) | (t_lent(1, c) & 15) << 4; order &= l == ((i < 8 ? 1 << i : 0) | (i ? 1 << (i - 1) : 0)); one &= l != 0; }
      check(one && order, "opened: a light runs once over the eight pads, from the first look at them on"); }
    { int on = 0, off = 0; down(6); for (int i = 0; i < 20; i++, t_now += 50) { t_lent(1, c); if (c[2] == 0x28ff50) on++; else if (c[2] == 0x222427) off++; } up(6); struct fx_pad gone; while (fx_pads_next(&gone)) {}
      t_lent(1, c); check(on == 10 && off == 10 && c[2] == 0x28ff50, "a held pad whose effect plays flashes, twice a second without a song; let go: it stays on"); }
    { int right = 1; down(6); for (int i = 0; i < 40; i++, t_now += 50) { fx_pads_beat(i * 100 % 1000); t_lent(1, c); if (i > 2) right &= (c[2] == 0x28ff50) == (i % 10 < 5); } up(6); struct fx_pad gone; while (fx_pads_next(&gone)) {} check(right, "and with the beat of the song where one runs"); }
    t_now = 8000;
    check(t_lent(0, c) == (PADL_NO_MODE | 1 | 2 | 8) && c[0] == 0x222427 && c[1] == 0x28ff50 && c[3] == 0xff9000 && t_lent(1, c) == (PADL_NO_MODE | 1 | 4) && c[0] == 0xffffff && c[2] == 0x28ff50, "each pad as its tile: there dim, what goes with it white, what sounds green, what waits amber, nothing there dark; the mode buttons dark");
    t_now += 200; check(t_lent(0, c) == (PADL_NO_MODE | 1 | 2), "   what waits flashes"); t_now += 200; fx_pads_page(0, 0); check(t_lent(0, c) < 0, "page closed: the lights are the player's");
}
/* more presses than the ring has room for: nothing stays down */
static void flood(void)
{
    struct fx_pad p; int held = 0; fx_pads_page(1, 1);
    for (int i = 0; i < 300; i++) { down(i & 7); up(i & 7); }
    down(3); while (fx_pads_next(&p)) held = p.down ? held | 1 << p.pad : held & ~(1 << p.pad);
    up(3); while (fx_pads_next(&p)) held = p.down ? held | 1 << p.pad : held & ~(1 << p.pad);
    check(!held, "300 presses while the page's thread stands still: no pad stays down");
}
static volatile int t_end;
static void *keys(void *a) { (void)a; unsigned r = 5; for (int i = 0; i < 200000; i++) { r = r * 1664525u + 1013904223u; int pad = (int)(r >> 20 & 7); down(pad); if (r >> 28 == 1) fx_pads_page((int)(r >> 16 & 1), 1); up(pad); } __atomic_store_n(&t_end, 1, __ATOMIC_RELEASE); return NULL; }
static void both(void)
{
    pthread_t t; struct fx_pad p; int held = 0, n = 0, last;
    pthread_create(&t, NULL, keys, NULL);
    do { last = __atomic_load_n(&t_end, __ATOMIC_ACQUIRE); while (fx_pads_next(&p)) { held = p.down ? held | 1 << p.pad : held & ~(1 << p.pad); n++; } } while (!last);
    pthread_join(t, NULL); while (fx_pads_next(&p)) held = p.down ? held | 1 << p.pad : held & ~(1 << p.pad);
    check(!held && n > 1000, "keys and page on threads of their own, the page opening and closing: at the end no pad is down");
}
int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    banks(); whose(); modes(); flood(); both();
    printf("%s (%d checks, %d failures)\n", bad ? "RESULT FAIL" : "RESULT ALL_PASS", done, bad);
    return bad != 0;
}
