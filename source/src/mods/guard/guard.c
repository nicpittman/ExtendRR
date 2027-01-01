/* guard.c -- ExtendRR: tempo slider guard. A bump against the TEMPO slider of a deck that plays does not change its tempo.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * tempo_guard = 10 | 30 | 60: after so many seconds of rest the slider is locked. A small move is ignored, a clear one takes it
 * along again, without a jump (guard_core.h). The slider's event carries its place as a number, and that number is all the
 * player and the other mods read: we change it before anyone sees the event and let the event go its way.
 * Not on a deck that stands, nor while SYNC has the tempo: the player's own pick-up after SYNC needs the slider as it is.
 */
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"
#include "guard_core.h"
#include "../../ask/tips.h"
XRR_MAY_LACK(xrr_tips_moment);

#define SAY_MS 500
typedef long (*fn_pe_ch)(void *pe, int ch);
typedef int  (*fn_dj_ch)(void *dj, int ch);
static struct guard g_gu[2];                     /* the key thread's */
static int g_ready, g_refused;

static long rest_ms(void)                        /* the setting: 0 = off */
{
    char v[8]; long n = 0;
    if (!xrr_mods_on() || !xrr_cfg("tempo_guard", v, sizeof v)) return 0;
    for (const char *p = v; *p >= '0' && *p <= '9' && n < 100; p++) n = n * 10 + *p - '0';
    return n >= 5 && n <= 100 ? n * 1000 : 0;
}
static int guarded(int d)                        /* it plays, and its tempo is the slider's */
{
    uint32_t pe = 0; void *dj = xrr_dj();
    return dj && !rrp_peek_word(PE_CELL, &pe) && pe && (CALL(fn_pe_ch, A_PE_ISPLAY)((void *)(uintptr_t)pe, d) & 0xff) && (CALL(fn_dj_ch, A_DJ_TEMPOFREE)(dj, d) & 0xff);
}
static int guard_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static long said[2]; static unsigned bumps;
    if (id != RRP_KEY_TEMPO || (op & 15) != 5 || ch < 1 || ch > 2) return 0;
    struct guard *g = &g_gu[ch - 1]; float v; int held; long rest = rest_ms(), now = xrr_now_ms();
    memcpy(&v, key + RRP_KEY_TEMPO_AT, 4);
    if (!(v >= -1.0f && v <= 1.0f) || (!rest && !g->on)) return 0;
    float out = gu_slider(g, v, now, guarded((int)ch - 1), rest, &held);
    if (out != v) memcpy((uint8_t *)(uintptr_t)key + RRP_KEY_TEMPO_AT, &out, 4);      /* the panel code's own object, made for this event */
    if (held && now - said[ch - 1] >= SAY_MS) {
        if (now - said[ch - 1] > 4 * SAY_MS && (++bumps <= 20 || bumps % 50 == 0)) xrr_log("TGUARD deck %u: the slider was moved by %d of 1000, the tempo stays (%u)", ch, (int)((v - g->at) * 500), bumps);
        said[ch - 1] = now; xrr_say_deck((int)ch - 1, "LOCKED"); if (xrr_tips_moment) xrr_tips_moment(TM_SLIDER);
    }
    return 0;
}

/* ---------------------------------- the module ------------------------------ */
static int guard_init(void)
{
    static const uint32_t W[][2] = { GUARD_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("TGUARD_REFUSED 0x%x holds %08x, expected %08x", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); return -1; }
    }
    return 0;
}
static void guard_poll(void)                     /* the keys come with the first setting */
{
    if (g_ready || g_refused || !rest_ms()) return;
    if (xrr_onkey_install() || xrr_onkey_claim(guard_key)) { g_refused = 1; xrr_log("TGUARD_REFUSED no place before the other mods' keys"); return; }
    g_ready = 1; xrr_log("TGUARD ready: a slider that rested %ld s is locked", rest_ms() / 1000);
}
static void guard_live(int on) { if (on) guard_poll(); }
const xrr_module xrr_mod_tempo_guard = { .name = "tempo_guard", .init = guard_init, .poll = guard_poll, .dynamic = 1, .live = guard_live };
