/* gro_chan.c -- ExtendRR: the groovebox: on a deck's channel, with its TRIM, EQ, Color FX, fader, crossfader and CUE. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MixerChannel::update asks one table where its deck's sound lies (rr108.h, as deck 3 does it: decks/xd_out.c). For the length of
 * that call the table says: here. What lies here is the deck's own sound and ours added to it, so nothing of the player's is
 * ever taken away and there is no step in either direction: ours comes and goes over a twentieth of a second. It is only there while
 * the deck itself is silent. As soon as its song makes a sound, by PLAY or by hand on the wheel, ours fades and the channel is the song's.
 * The hook goes in the first time a fader is chosen, not before, and comes out with the groovebox.
 */
#include "gro_mod.h"
#include "../automix/fade.h"

XRR_MAY_LACK(xrr_fade_hook);       /* automix/fade.c: it only goes in on top of the player's own, so it is first */
XRR_MAY_LACK(xrr_fade_init);
#define BY (GRO_BLOCK / (0.05f * GRO_RATE))
#define REST 200                                 /* blocks after the deck's last sound: 0.3 s */
static volatile uint32_t g_under = A_MIXCH_UPDATE; static int g_in;
static float g_far[2]; static int g_rest[2];     /* how far ours is in, 0..1. Audio thread */
static int g_heard, g_open;                      /* the channel's CUE is on; its fader is open */
static float g_both[2][2 * GRO_BLOCK] __attribute__((aligned(16)));

static int sounds(const float *x) { for (int i = 0; i < 2 * GRO_BLOCK; i++) if (x[i] != 0) return 1; return 0; }
static void h_channel(void *self, int frames)
{
    uint32_t d = U32(self, IC_NUMBER), entry = d < 2 && frames == GRO_BLOCK ? U32(MIXCH_ROUTE + 4 * d, 0) : 0, own = entry ? U32(entry, ROUTE_SOUND) : 0;
    int run = gro_out_sounds(), ask = own && run && GRO_GET(gro_dj.room) == GRO_FADER + (int)d;
    if (!own || (!ask && g_far[d] == 0)) { CALL(void (*)(void *, int), g_under)(self, frames); return; }
    const float *song = (const float *)(uintptr_t)own, *ours = gro_out_block(); float *to = g_both[d], g = g_far[d], want, by;
    if (sounds(song)) g_rest[d] = REST; else if (g_rest[d]) g_rest[d]--;
    want = ask && !g_rest[d]; by = !run ? 1 : BY;                      /* it ends: nothing comes after this block */
    want = want > g + by ? g + by : want < g - by ? g - by : want; by = (want - g) / GRO_BLOCK;
    for (int i = 0; i < GRO_BLOCK; i++) { g += by; to[2 * i] = song[2 * i] + ours[2 * i] * g; to[2 * i + 1] = song[2 * i + 1] + ours[2 * i + 1] * g; }
    g_far[d] = want;
    U32(entry, ROUTE_SOUND) = (uint32_t)(uintptr_t)to;
    CALL(void (*)(void *, int), g_under)(self, frames);
    U32(entry, ROUTE_SOUND) = own;
    int cue = *((volatile uint8_t *)self + IC_CUE_ON) != 0, open = ((U32(self, IC_FADE_TO) | U32(self, IC_FADE_TO + 4)) & INT32_MAX) != 0;
    if (cue != g_heard) GRO_SET(g_heard, cue);
    if (open != g_open) GRO_SET(g_open, open);
}
int gro_chan_open(void) { return GRO_GET(g_open); }
int gro_chan_cue(void) { return GRO_GET(g_heard); }

int gro_chan_in(void)
{
    static const uint32_t C[][2] = { MIXCH_CODE };
    if (g_in) return 0;
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (*(const volatile uint32_t *)(uintptr_t)C[i][0] != C[i][1]) { xrr_log("GROOVE_REFUSED 0x%x is not the known code: no deck's fader", (unsigned)C[i][0]); return -1; }
    if (xrr_fade_hook && xrr_fade_init) xrr_fade_init();
    uint32_t now = U32(MIXCH_SLOT_UPDATE, 0), fade = xrr_fade_hook ? (uint32_t)xrr_fade_hook() : 0;
    g_under = fade && now == fade ? fade : (uint32_t)A_MIXCH_UPDATE;
    g_far[0] = g_far[1] = 0; g_rest[0] = g_rest[1] = REST;                /* before it is called for the first time */
    xrr_patch p = { MIXCH_SLOT_UPDATE, g_under, h_channel, "groovebox: MixerChannel::update" };
    if (xrr_patch_all(&p, 1)) return -1;
    GRO_SET(g_open, 0); GRO_SET(g_heard, 0); g_in = 1; xrr_log("GROOVE can be on a deck's fader now");
    return 0;
}
int gro_chan_away(void)
{
    xrr_patch p = { MIXCH_SLOT_UPDATE, (uint32_t)(uintptr_t)h_channel, (void *)(uintptr_t)g_under, "groovebox: MixerChannel::update, back" };
    if (!g_in) return 0;
    if (xrr_patch_all(&p, 1)) return -1;
    g_in = 0;
    return 0;
}
