/* host_hold_test.c -- ExtendRR: host test of src/mods/automix/hold.c and hold_core.h: a deck's fader, TRIM and EQ
 * stay at their values while the hand moves them, and always come back to the hand.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in for the player: its channel objects, the three setters, and the core's key hook as t_hand(). See tests/host.h.
 */
#include "host.h"
#include "../src/abi/rr108.h"
#include "../src/platform/input.h"
static uintptr_t t_word = 5;
static void t_trim(void *ch, float v), t_fader(void *ch, float v), t_eq(void *ch, int band, float v);
#undef HOLD_CODE
#undef A_IC_SETTRIM
#undef A_IC_SETFADER
#undef A_IC_SETEQ
#define HOLD_CODE { (uintptr_t)&t_word, 5 }
#define A_IC_SETTRIM ((uintptr_t)t_trim)
#define A_IC_SETFADER ((uintptr_t)t_fader)
#define A_IC_SETEQ ((uintptr_t)t_eq)
#include "../src/mods/automix/hold.c"

static int t_mods = 1, t_hook = -1; static xrr_onkey_fn t_fn; static int t_nfn;
int xrr_cfg_on(const char *key, int def) { return !strcmp(key, "mods") ? __atomic_load_n(&t_mods, __ATOMIC_RELAXED) : def; }
int xrr_onkey_install(void) { return t_hook; }
void xrr_onkey_subscribe(xrr_onkey_fn fn) { t_fn = fn; t_nfn++; }

static _Alignas(16) char t_ch[2][0x200], t_eqo[2][0x40]; static int t_sets;
static void stv(void *p, float v) { __atomic_store_n((unsigned *)p, hold_bits(v), __ATOMIC_RELAXED); }
static float ldv(void *p) { return hold_val(__atomic_load_n((unsigned *)p, __ATOMIC_RELAXED)); }
static void t_trim(void *ch, float v) { stv((char *)ch + IC_TRIM, v); __atomic_add_fetch(&t_sets, 1, __ATOMIC_RELAXED); }
static void t_fader(void *ch, float v) { stv((char *)ch + IC_FADER, v); __atomic_add_fetch(&t_sets, 1, __ATOMIC_RELAXED); }
static void t_eq(void *ch, int b, float v) { stv((char *)*(uintptr_t *)((char *)ch + IC_EQ_ACTIVE) + 0x10 + 4 * b, v); __atomic_add_fetch(&t_sets, 1, __ATOMIC_RELAXED); }
static float *t_at(int d, int c) { return (float *)(c == HOLD_TRIM ? t_ch[d] + IC_TRIM : c == HOLD_FADER ? t_ch[d] + IC_FADER : t_eqo[d] + 0x10 + 4 * (c - HOLD_HI)); }
static float has(int d, int c) { return ldv(t_at(d, c)); }
static const unsigned ID[HOLD_N] = { 0x5018, 0x5019, 0x501a, 0x501b, 0x501d };
static int t_hand(int d, int c, float v)         /* 1 = the player got it */
{
    uint8_t k[24] = { 0 }; memcpy(k + 16, &v, 4);
    if (t_fn(ID[c], (unsigned)d + 1, 5, k)) return 0;
    if (c == HOLD_TRIM) t_trim(t_ch[d], v); else if (c == HOLD_FADER) t_fader(t_ch[d], v); else t_eq(t_ch[d], c - HOLD_HI, v);
    return 1;
}
static void blocks(int n) { while (n-- > 0) for (unsigned d = 0; d < 2; d++) xrr_hold_tick(t_ch[d], d, 256); }
static int all(int d, int st) { for (int c = 0; c < HOLD_N; c++) if (xrr_hold_state(d, c) != st) return 0; return 1; }
static void home(void) { xrr_hold_drop(0); xrr_hold_drop(1); blocks(200); for (int d = 0; d < 2; d++) for (int c = 0; c < HOLD_N; c++) t_hand(d, c, .5f); }

/* three threads at once: the hand, the sound, ours */
static int t_stop; static unsigned r1 = 1, r2 = 2; static long t_pass;
static unsigned rn(unsigned *r) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; return *r; }
static void *keys(void *a) { (void)a; while (!H_GET(t_stop)) { t_pass += t_hand((int)(rn(&r1) % 2), (int)(rn(&r1) % HOLD_N), (float)(rn(&r1) % 1024) / 1023); if (rn(&r1) % 64 == 0) usleep(1); } return 0; }
static void *sound(void *a) { (void)a; while (H_GET(t_stop) < 2) { for (unsigned d = 0; d < 2; d++) xrr_hold_tick(t_ch[d], d, 4096); } return 0; }

int main(void)
{
    char m[300]; int ok;
    for (int d = 0; d < 2; d++) { *(uintptr_t *)(t_ch[d] + IC_EQ_ACTIVE) = (uintptr_t)t_eqo[d]; for (int c = 0; c < HOLD_N; c++) stv(t_at(d, c), c == HOLD_FADER ? 1 : .5f); }
    t_word = 6; int a = xrr_hold_init(); t_word = 5; int b = xrr_hold_init(); blocks(3);
    CHECK(a == -1 && b == -1 && !t_nfn && log_has("HOLD_REFUSED") == 2 && xrr_hold_deck(0) == -1 && all(0, HOLD_PASS), "A1 a changed word, or somebody else at the keys: refused, no key is looked at, a deck cannot be held");
    t_hook = 0; CHECK(xrr_hold_init() == 0 && xrr_hold_init() == 0 && t_nfn == 1, "A2 ready, once");
    CHECK(xrr_hold_deck(0) == -1, "A3 before the first block of sound nothing can be held");
    blocks(1);
    ok = 1; for (int k = 0; k < 2000; k++) ok &= t_hand(k & 1, k % HOLD_N, (float)(k % 1024) / 1023); blocks(400);
    CHECK(ok && t_sets == 2000, "B1 nothing held: every movement goes to the player, none of ours is added");
    uint8_t k0[24] = { 0 };
    CHECK(!t_fn(RRP_KEY_TEMPO, 1, 5, k0) && !t_fn(RRP_KEY_CROSSFADER, 0, 5, k0) && !t_fn(RRP_KEY_CHFADER, 3, 5, k0) && !t_fn(RRP_KEY_CHFADER, 1, 0, k0), "B2 other keys are not ours");

    home(); int s0 = t_sets; ok = xrr_hold_deck(0) == 0 && all(0, HOLD_HELD) && all(1, HOLD_PASS);
    for (int k = 0; k < 4000; k++) { ok &= !t_hand(0, k % HOLD_N, (float)(k * 7 % 1024) / 1023); if (k % 100 == 0) { xrr_hold_alive(); blocks(100); } }
    for (int c = 0; c < HOLD_N; c++) { t_hand(0, c, .1f * (float)c); ok &= has(0, c) == .5f && xrr_hold_value(0, c) == .5f && xrr_hold_hand(0, c) == .1f * (float)c; }
    CHECK(ok && t_sets == s0, "C1 held: 4000 movements, the player's five values never change and nothing is written; we know where the hand is");
    ok = t_hand(1, HOLD_FADER, .25f) && has(1, HOLD_FADER) == .25f; CHECK(ok, "C2 the other deck is the hand's all the time");
    xrr_hold_free(0); ok = all(0, HOLD_WAIT);
    ok &= !t_hand(0, HOLD_LOW, .4f) && has(0, HOLD_LOW) == .5f && t_hand(0, HOLD_LOW, .4985f) && t_hand(0, HOLD_LOW, .1f) && has(0, HOLD_LOW) == .1f;
    CHECK(ok, "C3 released: the knob waits until the hand is at the player's value, then it is the player's again");
    ok = !t_hand(0, HOLD_TRIM, .2f) && t_hand(0, HOLD_TRIM, .8f) && has(0, HOLD_TRIM) == .8f; CHECK(ok, "C4 a flick across the value counts as meeting it");

    home(); xrr_hold_deck(0); t_hand(0, HOLD_FADER, 0); t_hand(0, HOLD_HI, 1); xrr_hold_drop(0); double big = 0; int n = 0; float was = has(0, HOLD_FADER);
    while (!all(0, HOLD_PASS) && n < 1000) { blocks(1); n++; float v = has(0, HOLD_FADER); big = fmax(big, fabs(v - was)); was = v; }
    snprintf(m, sizeof m, "D1 given up: the player's values go to the hand's in steps of at most %.4f, %.2f s for half the way", big, n * 256 / 44100.);
    CHECK(has(0, HOLD_FADER) == 0 && has(0, HOLD_HI) == 1 && big < .006 && n > 50 && n < 120, m);
    home(); xrr_hold_deck(1); t_hand(1, HOLD_FADER, .1f); unsigned l0 = xrr_hold_lost(); n = 0; while (xrr_hold_state(1, HOLD_FADER) == HOLD_HELD && n < 1000) { blocks(1); n++; } s0 = t_sets; blocks(2000);
    snprintf(m, sizeof m, "D2 no sign of life: after %.2f s it is given up, once, and the deck sounds on as it was: no value moves by itself", n * 256 / 44100.);
    CHECK(n * 256 / 44100. > 1.9 && n * 256 / 44100. < 2.1 && has(1, HOLD_FADER) == .5f && xrr_hold_state(1, HOLD_FADER) == HOLD_TOUCH && xrr_hold_state(1, HOLD_LOW) == HOLD_PASS && xrr_hold_lost() == l0 + 1, m);
    ok = !t_hand(1, HOLD_FADER, .105f) && has(1, HOLD_FADER) == .5f && xrr_hold_state(1, HOLD_FADER) == HOLD_TOUCH; CHECK(ok, "D2b a fader that only wavers is no hand");
    t_hand(1, HOLD_FADER, .14f); big = 0; was = .5f; for (n = 0; n < 1000 && !all(1, HOLD_PASS); n++) { blocks(1); float v = has(1, HOLD_FADER); big = fmax(big, fabs(v - was)); was = v; }
    snprintf(m, sizeof m, "D2c the first movement: it goes to the hand, in steps of at most %.4f, and is the player's again", big); CHECK(has(1, HOLD_FADER) == .14f && big < .006 && all(1, HOLD_PASS) && t_hand(1, HOLD_FADER, .3f) && has(1, HOLD_FADER) == .3f, m);
    home(); xrr_hold_deck(0); t_hand(0, HOLD_MID, .9f); xrr_hold_free(0); n = 0; while (n++ < 1000) blocks(1);
    CHECK(has(0, HOLD_MID) == .5f && xrr_hold_state(0, HOLD_MID) == HOLD_TOUCH && xrr_hold_state(0, HOLD_HI) == HOLD_PASS, "D3 the same while a knob waits for the hand; the others are where the hand is, so they are the player's at once");
    home(); xrr_hold_deck(0); t_hand(0, HOLD_FADER, 1); t_mods = 0; xrr_hold_alive(); blocks(200);
    ok = has(0, HOLD_FADER) == .5f && xrr_hold_state(0, HOLD_FADER) == HOLD_TOUCH && xrr_hold_deck(0) == -1; t_hand(0, HOLD_FADER, .9f); blocks(400);
    CHECK(ok && all(0, HOLD_PASS) && has(0, HOLD_FADER) == .9f, "D4 All mods off: nothing changes until the hand moves it, then it is the hand's; nothing can be held"); t_mods = 1;
    home(); xrr_hold_deck(0); t_hand(0, HOLD_FADER, 0); xrr_hold_ease(0); ok = xrr_hold_state(0, HOLD_FADER) == HOLD_TOUCH; xrr_hold_deck(0); ok &= all(0, HOLD_HELD) && has(0, HOLD_FADER) == .5f; xrr_hold_free(0); blocks(10);
    CHECK(ok && xrr_hold_state(0, HOLD_FADER) == HOLD_WAIT && has(0, HOLD_FADER) == .5f, "D4b given up, and held again before a hand came: it stands where it stood all the time");
    home(); ok = !xrr_hold_these(0, 1 << HOLD_LOW | 1 << HOLD_TRIM); for (int c = 0; c < HOLD_N; c++) ok &= xrr_hold_state(0, c) == (c == HOLD_LOW || c == HOLD_TRIM ? HOLD_HELD : HOLD_PASS); ok &= t_hand(0, HOLD_FADER, .7f) && !t_hand(0, HOLD_LOW, .7f);
    CHECK(ok, "D4c only these: LOW and TRIM are held, the fader stays the player's");
    home(); xrr_hold_deck(0); t_hand(0, HOLD_FADER, 0); xrr_hold_drop(0); blocks(10); float mid = has(0, HOLD_FADER); xrr_hold_deck(0); blocks(50); ok = has(0, HOLD_FADER) == mid && mid > 0 && mid < .5f && all(0, HOLD_HELD);
    CHECK(ok && xrr_hold_state(0, HOLD_FADER) == HOLD_HELD, "D5 held again on the way back: stays where it is then");
    CHECK(xrr_hold_state(5, 0) == HOLD_PASS && xrr_hold_state(0, 9) == HOLD_PASS && xrr_hold_value(-1, 0) == -1 && xrr_hold_hand(0, -1) == -1 && xrr_hold_deck(7) == -1, "D6 wrong numbers"); xrr_hold_free(9); xrr_hold_drop(-2);

    home(); int bad = 0, rounds = 300; long held = 0;
    for (int r = 0; r < rounds; r++) {
        pthread_t x, y; H_PUT(t_stop, 0); pthread_create(&x, 0, keys, 0); pthread_create(&y, 0, sound, 0);
        for (int i = 0; i < 300; i++) { int d = (int)(rn(&r2) % 2); switch (rn(&r2) % 6) { case 0: xrr_hold_deck(d); held++; break; case 1: xrr_hold_free(d); break; case 2: xrr_hold_drop(d); break; case 3: xrr_hold_alive(); break; case 4: xrr_hold_ease(d); break; default: usleep(1); } }
        H_PUT(t_stop, 1); pthread_join(x, 0); xrr_hold_drop(0); xrr_hold_drop(1);
        for (int w = 0; w < 20000 && !(all(0, HOLD_PASS) && all(1, HOLD_PASS)); w++) usleep(10);
        H_PUT(t_stop, 2); pthread_join(y, 0);
        for (int d = 0; d < 2; d++) for (int c = 0; c < HOLD_N; c++) if (xrr_hold_state(d, c) != HOLD_PASS || has(d, c) != xrr_hold_hand(d, c)) bad++;
    }
    snprintf(m, sizeof m, "E1 the hand, the sound and our thread at once, %d rounds, %ld holds, %ld movements passed on: afterwards %d values are not where the hand is", rounds, held, t_pass, bad);
    CHECK(!bad && held > 100 && t_pass > 1000, m);
    RESULT();
}
