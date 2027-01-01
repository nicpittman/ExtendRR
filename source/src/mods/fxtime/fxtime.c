/* fxtime.c -- ExtendRR: free Beat FX TIME on SHIFT + LEVEL/DEPTH (d28).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The RR engine takes any Beat FX time between each type's min and max
 * (DjEngineIF::setBeatEffectTime), but the RR panel only steps through the beat
 * buttons. The XDJ-RX2 has a TIME knob and a handler for it
 * (MasterInnards::onEv_BeatFxTime, RX2 0x2eda04); the RR lacks the handler, not
 * the engine. This module is that handler, driven
 * by the LEVEL/DEPTH knob while either deck's SHIFT is held:
 *
 *   SHIFT + turn LEVEL/DEPTH = Beat FX time. The knob is absolute (0..1023,
 *   op 5); its movement while SHIFT is held becomes the change. Time types:
 *   x2 per quarter of the knob's travel (the whole travel = x16), at least
 *   1 ms per event, so short times move finely and long ones quickly. Reverb
 *   and Pitch (UI code 3 / 6) step their percent instead (the whole travel =
 *   the type's whole range, at least 1 per event), as the RX2 does.
 *   Clamped to the engine's min / max for the current type.
 *
 * After each change, as the RX2: setBeatEffectTime(ms), the nearest beat button
 * from the RR's own checkBeatGrayOut(ms, step) (dormant on the RR) set with
 * setBeatEffectBeatButton(btn, false) -- false keeps our time and moves only
 * the button, so the stock screen shows the nearest beat (the fallback, always
 * on) -- FX quantize off, and MasterInnards+220 = 12 so the player's status
 * update does not put the old button's time back. The beat arrows, the type
 * switch and a BPM change act as stock afterwards (a BPM change or an arrow
 * press goes back to a beat button's time: *unconfirmed* on the unit).
 *
 * While SHIFT is held the LEVEL/DEPTH events are kept from the player, so the
 * effect level does not move. Afterwards the knob stands somewhere else, so it
 * waits: the level stays until the knob comes by its old place (core/pickup.h),
 * and the screen shows that level while one turns. No jump.
 *
 * Readout: the MODS
 * menu's plane shows the time ("312 ms", or "75 %") over the stock beat number
 * while the knob turns and 1.5 s after (src/mods/menu, xrr_say_fx_time);
 * not while the menu or the MODS browser is open.
 *
 * Log: FXTIME lines once the knob has rested 1 s (light logging); FXTIME_READY.
 * Engine calls run on the player's message thread, like every other module's.
 * RAM only, nothing saved. Setting: fxtime = on (default) | off.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/msgask.h"
#include "../../core/pickup.h"
#include "../../ui/say.h"
#include "../rrfx/rrfx.h"
#include "fxtime.h"

#define logmsg xrr_log

XRR_MAY_LACK(xrr_beatfx_level); XRR_MAY_LACK(xrr_say);

typedef int  (*get_fn)(void *dj);
typedef int  (*set_fn)(void *dj, int v);
typedef int  (*setbtn_fn)(void *dj, int btn, int apply_time);
typedef int  (*gray_fn)(void *mi, long ms, long step);
typedef void *(*msg_fn)(void *arg);

static int g_on;
static volatile int g_off;                    /* fxtime = off while running: LEVEL/DEPTH is the player's, with SHIFT too */
static volatile int g_shift[3];               /* SHIFT per key channel (key thread) */
static volatile int g_last_raw = -1;          /* last LEVEL/DEPTH value seen (any SHIFT state) */
static xrr_pickup g_level = { 0.5f, 1, 0, 0.5f, 0 };     /* key thread: the level the player has, and whether the knob has it */
static int g_level_known;                     /* it was turned without SHIFT before */
static volatile int32_t g_acc;                /* knob movement not applied yet (key thread adds, message thread takes) */
static volatile unsigned g_events, g_held;
/* for the log (message thread writes, poll thread reads) */
static volatile long g_last_ms;
static volatile int g_from = -1, g_to = -1, g_pct, g_btn = -1, g_btn_was = -1, g_q = -1, g_steps, g_type = -1;
static volatile int g_logged = 1;

static const char *btn_name(int b)
{
    static const char *const N[12] = { "1/16", "1/8", "1/4", "1/2", "3/4", "1", "2", "4", "8", "16", "32", "64" };
    return b >= 0 && b < 12 ? N[b] : "?";
}

static void *find_mi(void)
{
    void *mgr = *(void **)(uintptr_t)(A_UIOBJMGR_HOLDER + 0x110);
    if (!mgr) return NULL;
    void *mixer = *(void **)((char *)mgr + 0xe4);
    if (!mixer) return NULL;
    void *mi = *(void **)((char *)mixer + 0xa0);
    if (!mi || *(uint32_t *)mi != MSI_VPTR) return NULL;
    return mi;
}

/* the new value for a knob movement d (raw units, +-1023) */
static int xrr_fxtime_step(int cur, int d, int lo, int hi, int pct)
{
    if (!d) return cur;
    if (d > 16383) d = 16383;                     /* 16 full turns piled up reach either end; the sums below stay in range */
    if (d < -16383) d = -16383;
    long n;
    if (pct) {
        n = cur + (long)d * (hi - lo) / 1023;
        if (n == cur) n = cur + (d > 0 ? 1 : -1);
    } else {
        double f = 1.0, x = d / 256.0;            /* 2^x without libm's exp2 (glibc 2.13 has it, keep it plain) */
        int neg = x < 0; if (neg) x = -x;
        while (x >= 1.0) { f *= 2.0; x -= 1.0; }
        f *= 1.0 + x * (0.6931472 + x * (0.2402265 + x * 0.0555041));
        if (neg) f = 1.0 / f;
        double t = cur * f + 0.5;
        n = t >= hi ? hi : t <= lo ? lo : (long)t;   /* compared before it becomes a (32-bit) long */
        if (n == cur) n = cur + (d > 0 ? 1 : -1);
    }
    if (n < lo) n = lo;
    if (n > hi) n = hi;
    return (int)n;
}

/* message thread: apply what the knob moved */
static void *msg_apply(void *arg)
{
    (void)arg;
    void *dj = xrr_dj(), *mi = find_mi();
    int32_t d = __atomic_exchange_n(&g_acc, 0, __ATOMIC_ACQ_REL);
    if (!dj || !mi || !d) return NULL;
    int code = (int)U32(mi, MI_CODE), pct = code == 3 || code == 6;
    int cur, lo, hi, now;
    if (pct) {
        cur = CALL(get_fn, A_DJ_GETPCT)(dj); hi = CALL(get_fn, A_DJ_GETBFXMAXP)(dj); lo = CALL(get_fn, A_DJ_GETBFXMINP)(dj);
        if (lo > hi) return NULL;
        int n = xrr_fxtime_step(cur, d, lo, hi, 1);
        if (n == cur) { g_last_ms = xrr_now_ms(); return NULL; }   /* at the end already: no change (RX2) */
        CALL(set_fn, A_DJ_SETPCT)(dj, n);
        now = CALL(get_fn, A_DJ_GETPCT)(dj);
    } else {
        cur = CALL(get_fn, A_DJ_GETBFXTIME)(dj); hi = CALL(get_fn, A_DJ_GETBFXMAXT)(dj); lo = CALL(get_fn, A_DJ_GETBFXMINT)(dj);
        if (lo < 0 || lo > hi) return NULL;
        int n = xrr_fxtime_step(cur, d, lo, hi, 0);
        if (n == cur) { g_last_ms = xrr_now_ms(); return NULL; }
        CALL(set_fn, A_DJ_SETBFXTIME)(dj, n);
        int btn = CALL(gray_fn, MI_GRAYOUT2)(mi, n, d);
        int was = CALL(get_fn, A_DJ_GETBFXBTN)(dj);
        if (btn >= 0 && btn < 12 && btn != was) CALL(setbtn_fn, A_DJ_SETBFXBTN)(dj, btn, 0);
        CALL(set_fn, A_DJ_SETQ)(dj, 0);
        U32(mi, MI_BTN_HOLD) = MI_BTN_FREE;
        now = CALL(get_fn, A_DJ_GETBFXTIME)(dj);
        if (g_logged) g_btn_was = was;
        g_btn = CALL(get_fn, A_DJ_GETBFXBTN)(dj);
        g_q = (CALL(get_fn, A_DJ_ISBFXQ)(dj) & 0xff) != 0;
    }
    if (g_logged) { g_from = cur; g_steps = 0; g_logged = 0; }
    g_to = now; g_pct = pct; g_type = code; g_steps++;
    g_last_ms = xrr_now_ms();
    xrr_say_fx_time(now, pct);
    return NULL;
}

/* LEVEL/DEPTH without SHIFT. 1 = held back: it was turned with SHIFT and has not come by the old level yet */
static int level_waits(float at)
{
    if (g_off) { g_level.live = 1; g_level.away = 0; }                  /* the player's again, at once */
    xrr_pickup_turn(&g_level, at, 1); g_level_known = 1;
    if (g_level.live) return 0;
    char t[12]; snprintf(t, sizeof t, "LEVEL %d%%", (int)(g_level.val * 100.0f + 0.5f));
    if (xrr_say) xrr_say(t);
    return 1;
}
/* key thread (KeyManager::onKey, before stock): 1 = held back from the player */
static int fxt_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(g_shift, ch, op); return 0; }
    if (id != RRP_KEY_LVDEPTH || !b) return 0;
    int raw = (int)(*(const int32_t *)(b + 12) & 0x3ff);
    int last = g_last_raw;
    g_last_raw = raw;
    if (g_off || !(g_shift[1] || g_shift[2])) return level_waits((float)raw / 1023.0f);
    g_held++;
    if (last < 0 || raw == last) return 1;
    if (!g_level_known && !g_level.away) {       /* never turned since the start: the player knows its level */
        const float f = xrr_beatfx_level ? xrr_beatfx_level() : -1.0f;
        if (f >= 0.0f && f <= 1.0f) { g_level.val = f; g_level_known = 1; }
    }
    if (g_level_known) xrr_pickup_lost(&g_level);
    __atomic_add_fetch(&g_acc, raw - last, __ATOMIC_ACQ_REL);
    g_events++;
    rrp_ask("the knob for the Beat FX time", msg_apply, NULL, 500);          /* not done by then: g_acc keeps it for the next turn */
    return 1;                                    /* the level does not move with SHIFT */
}

/* ------------ the value for CDJ View, which hides the player's own ------------ */
#define WANTED_MS 1000
static volatile long g_wanted;                /* somebody asked then */
static volatile int g_says = -1;              /* value * 4 + kind (0 ms, 1 %, 2 beat button); -1 nothing */
static void *msg_read(void *arg)
{
    (void)arg;
    void *dj = xrr_dj(), *mi = dj ? find_mi() : NULL;
    if (!mi) { g_says = -1; return NULL; }
    int code = (int)U32(mi, MI_CODE);
    if (code == 3 || code == 6) { g_says = CALL(get_fn, A_DJ_GETPCT)(dj) * 4 + 1; return NULL; }
    int ms = CALL(get_fn, A_DJ_GETBFXTIME)(dj), b = CALL(get_fn, A_DJ_GETBFXBTN)(dj);
    g_says = ms > 0 && !g_pct && ms == g_to ? ms * 4 : b >= 0 && b < 12 ? b * 4 + 2 : -1;      /* the time set here counts until the player sets another */
    return NULL;
}
int xrr_fxtime_says(char *o, size_t cap)
{
    int v = g_says;
    if (!g_on) return 0;
    if (xrr_now_ms() - g_wanted >= WANTED_MS) v = -1;                 /* nobody has asked for a while: old */
    g_wanted = xrr_now_ms();
    if (v < 0) return 0;
    if (v % 4 == 2) snprintf(o, cap, "%s BEAT", btn_name(v / 4)); else snprintf(o, cap, "%d %s", v / 4, v % 4 ? "%" : "ms");
    return 1;
}

/* poll thread: one line once the knob has rested 1 s */
static void fxt_poll(void)
{
    if (g_on && g_wanted && xrr_now_ms() - g_wanted < WANTED_MS) rrp_ask("the Beat FX time for CDJ View", msg_read, NULL, 0);        /* g_says has it the next time somebody looks */
    long t = g_last_ms;
    if (g_logged || !t || xrr_now_ms() - t < 1000) return;
    g_logged = 1;
    static const char *const T[8] = { "Delay", "Echo", "Spiral", "Reverb", "Trans", "Flanger", "Pitch", "Roll" };
    int ty = g_type; const char *tn = ty >= 0 && ty < 8 ? T[ty] : "?";
    if (g_pct)
        logmsg("FXTIME %s %d %% (was %d %%), %d changes; %u knob events kept from the player so far",
               tn, g_to, g_from, g_steps, g_held);
    else
        logmsg("FXTIME %s %d ms (was %d ms), %d changes; beat button %s (was %s), FX quantize %s; %u knob events kept from the player so far",
               tn, g_to, g_from, g_steps, btn_name(g_btn), btn_name(g_btn_was), g_q < 0 ? "?" : g_q ? "ON" : "OFF", g_held);
}

static int words_ok(uint32_t a, uint32_t w2, uint32_t w3)
{
    return *(const volatile uint32_t *)(uintptr_t)(a + 8) == w2 && *(const volatile uint32_t *)(uintptr_t)(a + 12) == w3;
}

static int fxt_init(void)
{
    if (!xrr_dj()) { logmsg("FXTIME_REFUSED no DjEngineIF"); return -1; }
    int ok = words_ok(A_DJ_SETBFXTIME, BFX_SET_W2, BFX_SET_W3) && words_ok(A_DJ_SETPCT, BFX_SET_W2, BFX_SET_W3) &&
             words_ok(A_DJ_SETQ, BFX_SET_W2, BFX_SET_W3) && words_ok(A_DJ_SETBFXBTN, BFX_SETBTN_W2, BFX_SETBTN_W3) &&
             words_ok(A_DJ_GETBFXTIME, BFX_GET_W2, BFX_GET_W3) && words_ok(A_DJ_GETBFXMAXT, BFX_GET_W2, BFX_GET_W3) &&
             words_ok(A_DJ_GETBFXMINT, BFX_GET_W2, BFX_GET_W3) && words_ok(A_DJ_GETBFXBTN, BFX_GET_W2, BFX_GET_W3) &&
             words_ok(A_DJ_GETPCT, BFX_GET_W2, BFX_GET_W3) && words_ok(A_DJ_GETBFXMAXP, BFX_GET_W2, BFX_GET_W3) &&
             words_ok(A_DJ_GETBFXMINP, BFX_GET_W2, BFX_GET_W3) && words_ok(A_DJ_ISBFXQ, BFX_GET_W2, BFX_GET_W3) &&
             words_ok(MI_GRAYOUT2, MI_GRAYOUT2_W2, MI_GRAYOUT2_W3);
    if (!ok) { logmsg("FXTIME_REFUSED engine calls not stock -- no free Beat FX time"); return -1; }
    if (!find_mi()) { logmsg("FXTIME_REFUSED MasterInnards not found -- no free Beat FX time"); return -1; }
    if (xrr_onkey_install() != 0) { logmsg("FXTIME_REFUSED KeyManager::onKey not stock -- no free Beat FX time"); return -1; }
    xrr_onkey_subscribe(fxt_key);
    g_on = 1;
    logmsg("FXTIME_READY SHIFT + LEVEL/DEPTH = Beat FX time (x16 over the knob's travel; Reverb / Pitch: %%); nearest beat button on the stock screen; ms readout %s",
           xrr_say_ok() ? "on the MODS menu plane" : "off (menu not running)");
    return 0;
}

/* Nothing to let go: the time set stays until the player's next beat arrow or type change, as always */
static void fxt_live(int on) { g_off = !on; }

const xrr_module xrr_mod_fxtime = { "fxtime", 1, fxt_init, fxt_poll, 0, fxt_live };
