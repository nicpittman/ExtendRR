/* hold.c -- ExtendRR: keep a deck's fader, TRIM and EQ knobs at their values while the hand moves them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For a deck of ours that borrows a side of the mixer: its fader and knobs then belong to it, and the song on that side
 * goes on as it was. No word of the player is changed for it: the core's key hook sees every knob first and can keep it
 * back. Everyone else who listens to the keys (telemetry, pickups) still gets the hand. The player's value is written in
 * one case only, on the way back to the hand (hold_core.h BACK), with its own setters, on its audio thread, before its block.
 * If our thread stops, the audio thread notices after two seconds and eases them: the deck sounds on as it was, and each
 * control goes to the hand once that moves it. Used by deck 3 (../deckc/dc_left.c). */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "hold.h"

static hold_ctl g_c[2][HOLD_N] = { [0 ... 1] = { [0 ... HOLD_N - 1] = { HOLD_PASS, HOLD_UNSEEN, 0, 0 } } };
static char *g_ch[2];                            /* the deck's MixerChannel, from the audio thread */
static int g_age[2];                             /* samples since the last sign of life */
static unsigned g_lost;
static int g_ready;

static unsigned *place(char *ch, int c)          /* where the player keeps it */
{
    if (c == HOLD_TRIM) return (unsigned *)(ch + IC_TRIM);
    if (c == HOLD_FADER) return (unsigned *)(ch + IC_FADER);
    return (unsigned *)((char *)(uintptr_t)U32(ch, IC_EQ_ACTIVE) + IC_EQ_KNOB + 4 * (c - HOLD_HI));
}
static float value(char *ch, int c) { return hold_val(__atomic_load_n(place(ch, c), __ATOMIC_RELAXED)); }
static void put(char *ch, int c, float v)
{
    if (c == HOLD_TRIM) CALL(void (*)(void *, float), A_IC_SETTRIM)(ch, v);
    else if (c == HOLD_FADER) CALL(void (*)(void *, float), A_IC_SETFADER)(ch, v);
    else CALL(void (*)(void *, int, float), A_IC_SETEQ)(ch, c - HOLD_HI, v);
}

/* --------------------------- the player's threads --------------------------- */
static int on_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    float v;
    if (op != RRP_OP_ANALOG || ch < 1 || ch > 2) return 0;
    int c = id == RRP_KEY_TRIM ? HOLD_TRIM : id == RRP_KEY_EQHI ? HOLD_HI : id == RRP_KEY_EQMID ? HOLD_MID :
            id == RRP_KEY_EQLOW ? HOLD_LOW : id == RRP_KEY_CHFADER ? HOLD_FADER : -1;
    if (c < 0) return 0;
    memcpy(&v, key + 0x10, 4);
    return !hold_event(&g_c[ch - 1][c], v);
}
void xrr_hold_tick(void *channel, unsigned d, int n)
{
    if (d > 1 || !__atomic_load_n(&g_ready, __ATOMIC_ACQUIRE)) return;
    int busy = 0;
    __atomic_store_n(&g_ch[d], (char *)channel, __ATOMIC_RELEASE);
    for (int c = 0; c < HOLD_N; c++) {
        float to;
        unsigned s = H_GET(g_c[d][c].state);
        if (s == HOLD_PASS || s == HOLD_TOUCH) continue;
        if (s != HOLD_BACK) busy = 1;
        else if (hold_tick(&g_c[d][c], value(channel, c), n, &to)) put(channel, c, to);
    }
    if (busy && __atomic_add_fetch(&g_age[d], n, __ATOMIC_SEQ_CST) > HOLD_LEASE) {
        __atomic_add_fetch(&g_lost, 1, __ATOMIC_RELAXED);
        xrr_hold_ease((int)d);
    }
}

/* -------------------------------- our thread -------------------------------- */
int xrr_hold_init(void)
{
    static const uint32_t W[][2] = { HOLD_CODE };
    if (g_ready) return 0;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++)
        if (*(const volatile uint32_t *)(uintptr_t)W[i][0] != W[i][1]) {
            xrr_log("HOLD_REFUSED word 0x%x is 0x%x, not 0x%x -- fader, TRIM and EQ stay the player's", W[i][0], *(const volatile uint32_t *)(uintptr_t)W[i][0], W[i][1]);
            return -1;
        }
    if (xrr_onkey_install() != 0) { xrr_log("HOLD_REFUSED KeyManager::onKey is not the player's own"); return -1; }
    xrr_onkey_subscribe(on_key);
    __atomic_store_n(&g_ready, 1, __ATOMIC_RELEASE);
    xrr_log("HOLD_READY fader, TRIM and EQ are the player's until a deck is held");
    return 0;
}
static char *chan(int d) { return d < 0 || d > 1 ? NULL : __atomic_load_n(&g_ch[d], __ATOMIC_ACQUIRE); }
int xrr_hold_these(int d, int controls)
{
    char *ch = chan(d);
    if (!ch || !xrr_cfg_on("mods", 1)) return -1;
    __atomic_store_n(&g_age[d], 0, __ATOMIC_SEQ_CST);
    for (int c = 0; c < HOLD_N; c++) if (controls >> c & 1) hold_start(&g_c[d][c], value(ch, c));
    return 0;
}
int xrr_hold_deck(int d) { return xrr_hold_these(d, (1 << HOLD_N) - 1); }
void xrr_hold_free(int d) { char *ch = chan(d); if (ch) for (int c = 0; c < HOLD_N; c++) hold_release(&g_c[d][c], value(ch, c)); }
void xrr_hold_drop(int d) { if (d >= 0 && d < 2) for (int c = 0; c < HOLD_N; c++) hold_drop(&g_c[d][c]); }
void xrr_hold_ease(int d) { char *ch = chan(d); if (ch) for (int c = 0; c < HOLD_N; c++) hold_ease(&g_c[d][c], value(ch, c)); }
void xrr_hold_alive(void)
{
    if (!xrr_cfg_on("mods", 1)) { xrr_hold_ease(0); xrr_hold_ease(1); }
    for (int d = 0; d < 2; d++) __atomic_store_n(&g_age[d], 0, __ATOMIC_SEQ_CST);
}
int xrr_hold_state(int d, int c) { return d < 0 || d > 1 || c < 0 || c >= HOLD_N ? HOLD_PASS : (int)H_GET(g_c[d][c].state); }
float xrr_hold_value(int d, int c) { char *ch = chan(d); return ch && c >= 0 && c < HOLD_N ? value(ch, c) : -1; }
float xrr_hold_hand(int d, int c)
{
    if (d < 0 || d > 1 || c < 0 || c >= HOLD_N) return -1;
    unsigned h = H_GET(g_c[d][c].hand);
    return h == HOLD_UNSEEN ? xrr_hold_value(d, c) : hold_val(h);
}
unsigned xrr_hold_lost(void) { return __atomic_load_n(&g_lost, __ATOMIC_RELAXED); }
