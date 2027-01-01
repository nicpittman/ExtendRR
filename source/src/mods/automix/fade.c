/* fade.c -- ExtendRR: turn a deck's channel down and up in software (automix).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The faders and knobs of the XDJ-RR can only be read. This changes the channel's samples instead, at the
 * end of mixerengine::MixerChannel::update (one vtable word, only the two deck channels have it): after
 * TRIM, EQ, Color FX, fader, crossfader and Beat FX, before the master adds the channels up. So
 *   - no value of the player changes: what the hand does on a control keeps working and is multiplied;
 *   - the headphones (another buffer, taken before the fader) and the channel's level meter stay as they are;
 *   - master, booth and a recording get what is heard.
 * DjEngineIF::setDigitalTrim was looked at first and is not used: see rr108.h "automix".
 * The sound itself is in fade_dsp.h. The audio thread takes no lock, allocates nothing and logs nothing. */
#include "../../core/xrr.h"
#include "fade.h"
#include "fade_dsp.h"
#include "hold.h"
#include "../gain/gain.h"

XRR_MAY_LACK(xrr_gain_in);      /* ../gain/gain.c: a song's own correction, before TRIM */
XRR_MAY_LACK(xrr_gain_out);

#define logmsg xrr_log
static fade_ch g_ch[2];
static int g_ready;

typedef void (*fn_chupdate)(void *ch, int n);
static void ch_update(void *ch, int n)
{
    uint32_t nr = U32(ch, IC_NUMBER);
    xrr_hold_tick(ch, nr, n);
    uint32_t own = xrr_gain_in ? xrr_gain_in(nr, n) : 0;
    CALL(fn_chupdate, A_MIXCH_UPDATE)(ch, n);
    if (own) xrr_gain_out(nr, own);
    float *out = (float *)(uintptr_t)U32(ch, IC_OUT);
    if (nr < 2 && out) fade_block(&g_ch[nr], out, n);
}

uintptr_t xrr_fade_hook(void) { return (uintptr_t)ch_update; }                         /* ../decks/xd_out.c goes on top of it */
int xrr_fade_init(void)
{
    static const uint32_t W[][2] = { FADE_CODE };
    if (g_ready) return 0;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++)
        if (*(const volatile uint32_t *)(uintptr_t)W[i][0] != W[i][1]) {
            logmsg("FADE_REFUSED word 0x%x is 0x%x, not 0x%x -- the channels stay as they are", W[i][0], *(const volatile uint32_t *)(uintptr_t)W[i][0], W[i][1]);
            return -1;
        }
    const xrr_patch p = { MIXCH_SLOT_UPDATE, A_MIXCH_UPDATE, (void *)ch_update, "MixerChannel::update" };
    if (xrr_patch_all(&p, 1) != 0) { logmsg("FADE_REFUSED MixerChannel::update is not the player's own -- the channels stay as they are"); return -1; }
    g_ready = 1;
    logmsg("FADE_READY channel samples pass untouched until a mix");
    return 0;
}

void xrr_fade_set(int deck, float volume, float bass, int ms)
{
    if (!g_ready || deck < 0 || deck > 1) return;
    if (!xrr_cfg_on("mods", 1)) { volume = bass = 1.0f; ms = ms > 300 ? 300 : ms; }                   /* All mods off */
    fade_order(&g_ch[deck], volume, bass, ms);
}
void xrr_fade_tone(int deck, float mid, float high, int ms)
{
    if (!g_ready || deck < 0 || deck > 1) return;
    if (!xrr_cfg_on("mods", 1)) mid = high = 1.0f;
    fade_tone(&g_ch[deck], mid, high, ms);
}
void xrr_fade_tones(int deck, float *mid, float *high)
{
    uint32_t t = deck < 0 || deck > 1 || !__atomic_load_n(&g_ch[deck].tone, __ATOMIC_RELAXED) ? 0xffffffffu : __atomic_load_n(&g_ch[deck].tones, __ATOMIC_RELAXED);
    *mid = (float)(t & 0xffff) / 65535.0f; *high = (float)(t >> 16) / 65535.0f;
}
int xrr_fade_echoes(void)                        /* half a megabyte, written to once here: the audio thread meets no page that is not there yet */
{
    static int asked;
    if (!asked) {
        const size_t n = FADE_ECHO_RING * 2 * sizeof(float); float *a = malloc(n), *b = malloc(n);
        asked = 1;
        if (a && b) { memset(a, 0, n); memset(b, 0, n); __atomic_store_n(&g_ch[0].echo.ring, a, __ATOMIC_RELEASE); __atomic_store_n(&g_ch[1].echo.ring, b, __ATOMIC_RELEASE); }
        else { free(a); free(b); logmsg("FADE no memory for an echo: the old song goes down over some bars instead"); }
    }
    return g_ch[0].echo.ring != NULL;
}
void xrr_fade_echo(int deck, int what, int us, float level)
{
    if (!g_ready || deck < 0 || deck > 1) return;
    if (!xrr_cfg_on("mods", 1)) what = ECHO_OFF;
    if (!__atomic_load_n(&g_ch[deck].order, __ATOMIC_RELAXED)) fade_order(&g_ch[deck], 1, 1, FADE_MIN_MS);         /* a channel that never had an order is passed over */
    fade_echo(&g_ch[deck].echo, what, (int)((int64_t)us * (FADE_RATE / 100) / 10000), level);
}
void xrr_fade_free(int deck, int ms) { xrr_fade_tone(deck, 1.0f, 1.0f, ms); xrr_fade_set(deck, 1.0f, 1.0f, ms); }

int xrr_fade_heard(int deck, float *volume, float *bass)
{
    uint32_t h = deck < 0 || deck > 1 || !__atomic_load_n(&g_ch[deck].order, __ATOMIC_RELAXED) ? 0xffffffffu : __atomic_load_n(&g_ch[deck].heard, __ATOMIC_RELAXED);
    if (volume) *volume = (float)(h & 0xffff) / 65535.0f;
    if (bass) *bass = (float)(h >> 16) / 65535.0f;
    return h == 0xffffffffu;
}
unsigned xrr_fade_lost(void) { return __atomic_load_n(&g_ch[0].lost, __ATOMIC_RELAXED) + __atomic_load_n(&g_ch[1].lost, __ATOMIC_RELAXED); }
