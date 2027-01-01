/* param.c -- PARAMETER module of ExtendRR: the AUX knob as the Color FX PARAMETER knob.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Setting:  parameter = on      (default off)
 *
 * Pioneer mixers and players with a PARAMETER knob (DJM-900NXS2, XDJ-XZ, DDJ-RZX)
 * use it to change each Color FX: Dub Echo feedback, Filter resonance, Noise volume,
 * Crush amount, Sweep gate / band. The RR has none; its AUX block (LINE / OFF /
 * PORTABLE switch and the AUX knob) sits where the XDJ-XZ has PARAMETER. While the
 * switch is OFF the aux input is muted (AuxChannel gain 0.0), so the knob is free:
 * then it is PARAMETER, one knob for all channels. LINE / PORTABLE: aux as stock,
 * PARAMETER neutral.
 *
 * Hooks: ui::MasterInnards vtable slots onEv_AuxGainSW and onEv_AuxLevel, stock
 * first and unchanged; we only keep the values. Both slots stock-checked,
 * all-or-nothing. OFF = AUX ATT 0 (the muted gain), read from the engine after
 * the stock handler.
 *
 * Where the value goes:
 *   - our Crush and Sweep read xrr_param_amount() (src/mods/colorfx);
 *   - the stock Color FX get it through their own, unused PARAMETER input:
 *     DjEngineIF::setSoundColorFxParameter(deck, 0.5 + 0.5 * amount) on the
 *     thread that runs the hooks (as the COLOR knob calls setSoundColorFxColor).
 *     Filter (resonance) and Dub Echo (feedback) use it with Pioneer's own
 *     curves; 0.5 is what every stock effect starts with, so neutral is stock.
 *     Sent only when the value changes.
 *
 * Pickup (src/core/pickup.h): the knob does nothing until it has been in its centre once, as it often rests
 * fully left with nothing plugged in, and the stock Dub Echo has hardly an echo then (issue #2). SHIFT + AUX
 * is the brake time (src/mods/slip) and never gets here: what the knob did stays, and it does nothing more until
 * it comes by the place it had before.
 *
 * The hooks go in when parameter is on at power-on; then it can be switched while the player runs
 * (MODS menu > EQ and knobs > AUX knob, param_live.c).
 */
#include "../../core/xrr.h"
#include "../../core/pickup.h"
#include "../../platform/msgask.h"
#include "../../ui/say.h"
#include "../beatx/beatx.h"
#include "../colorfx/colorfx.h"
#include "param.h"

XRR_MAY_LACK(xrr_say);
XRR_MAY_LACK(xrr_cfx_hears);
XRR_MAY_LACK(xrr_fxpage_up);
#define logmsg xrr_log
typedef int (*fn_auxsw)(void *mi, int sw);
typedef int (*fn_auxlvl)(void *mi, float v);
typedef int (*fn_getatt)(void *dj);
typedef float (*fn_getdtrim)(void *dj, int ch);
typedef void (*fn_setparam)(void *dj, int ch, float v);

/* One writer each. The player's handler thread (its message thread) writes the first block and has the pickup to itself,
 * the poll thread says whose the knob is, the key thread that it was turned with SHIFT; the audio thread only reads
 * g_amount. So every value here is one atomic word and nothing needs a lock. */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define TAKE(x)   __atomic_exchange_n(&(x), 0, __ATOMIC_ACQ_REL)
static float getf(const float *p) { float f; __atomic_load(p, &f, __ATOMIC_ACQUIRE); return f; }
static void  setf(float *p, float f) { __atomic_store(p, &f, __ATOMIC_RELEASE); }

static float g_amount;                          /* what effects read            */
static float g_knob = -1.0f;                    /* last knob value, -1 unknown  */
static int   g_sw = -1, g_att = -1;             /* last switch / ATT, -1 unknown */
static int   g_why = KNOB_CENTRE_ONCE;          /* what the menu says */
static unsigned g_nlvl, g_nsw, g_bad;           /* event counts (poll logs)     */
static float g_sent = CFX_PARAM_STOCK;          /* last value sent to the engine */
static unsigned g_nsent;
static xrr_pickup g_pick = XRR_PICKUP_INIT;     /* handler thread only */

enum { NOBODY, PARAMETER };
static int g_row, g_use;                        /* poll thread: whose the knob is by the settings; the same, NOBODY while All mods is off */
static int g_again;                             /* g_row changed: pick up anew */
static int g_refresh;                           /* update() and push() have to run once on the handler thread */
static int g_shifted;                           /* key thread: SHIFT + AUX turned the knob, the player did not see it */

static int g_on;                                /* the hooks are in; set once, at power-on */

/* Hand the value to the stock Color FX of both decks (only on a change). */
static void push(void)
{
    float v = CFX_PARAM_STOCK + 0.5f * getf(&g_amount);      /* exactly 0.5 at neutral */
    if (v == getf(&g_sent)) return;
    void *dj = xrr_dj();
    if (!dj) return;
    for (int ch = 0; ch < 2; ch++) CALL(fn_setparam, A_DJ_SETCFXPARAM)(dj, ch, v);
    setf(&g_sent, v);
    SET(g_nsent, g_nsent + 1);
}

static int ours(void) { return GET(g_use) != NOBODY && GET(g_att) == 0; }

/* What happened to the knob beside its own events, before the next one counts */
static void settle(void)
{
    if (TAKE(g_shifted)) { xrr_pickup_lost(&g_pick); if (!ours()) xrr_pickup_anew(&g_pick); }
    if (TAKE(g_again)) xrr_pickup_anew(&g_pick);
}

static void update(void)
{
    settle();
    int use = GET(g_use), aux = GET(g_att) != 0;
    float v = ours() ? g_pick.val : 0.5f;
    setf(&g_amount, use == PARAMETER ? xrr_param_map(v) : 0.0f);
    SET(g_why, aux ? KNOB_IN_USE : xrr_pickup_ready(&g_pick) ? KNOB_WORKS : xrr_pickup_near(v, 0.5f) ? KNOB_CENTRE_ONCE : KNOB_AWAY);
}

static int read_att(void)
{
    void *dj = xrr_dj();
    return dj ? CALL(fn_getatt, A_DJ_GETAUXATT)(dj) : -1;
}
static const char *use_name(void) { return GET(g_use) == PARAMETER ? "PARAMETER" : "nothing"; }
static const char *why_name(void)
{
    int w = GET(g_why);
    return GET(g_use) == NOBODY ? "aux as stock" : w == KNOB_IN_USE ? "neutral, aux as stock" : w == KNOB_CENTRE_ONCE ? "waiting: turn AUX to the centre once" : w == KNOB_AWAY ? "turned with SHIFT: waiting until it comes by its old place" : "ACTIVE";
}

/* ------------------------------- hooks ---------------------------------- */
static int h_auxsw(void *mi, int sw)
{
    int r = CALL(fn_auxsw, MSI_ORIG_AUXSW)(mi, sw);
    if (!mi || *(uint32_t *)mi != MSI_VPTR) { SET(g_bad, g_bad + 1); return r; }   /* not ours to read */
    settle();
    SET(g_sw, sw);
    SET(g_att, read_att());
    update();
    push();
    SET(g_nsw, g_nsw + 1);
    /* a switch move is rare: logged here, every one */
    logmsg("PARAM_SW sw=%d att=%d -> %s %s (switch events %u)", sw, GET(g_att), use_name(), why_name(), g_nsw);
    return r;
}

/* A knob that only trembles says nothing: it has to move by a fiftieth of its way first */
#define SAY_FROM 0.02f
#define SAY_MS   1500                            /* as long as the word stays (ui/say.h) */
static float g_said = -1.0f; static long g_said_at;      /* g_said: handler thread only */
static void word(char *t, unsigned n)
{
    const int why = GET(g_why), fx = xrr_cfx_hears ? xrr_cfx_hears() : CFX_HEARS, pc = (int)(getf(&g_amount) * 100.0f + (getf(&g_amount) < 0 ? -0.5f : 0.5f));
    if (why == KNOB_CENTRE_ONCE) snprintf(t, n, "AUX TO CENTRE");
    else if (why == KNOB_AWAY) snprintf(t, n, "TURN AUX BACK");
    else if (fx == CFX_HEARS_NO_FX) snprintf(t, n, "NO COLOR FX");
    else if (fx != CFX_HEARS) snprintf(t, n, "NOT FOR %s", fx == CFX_HEARS_NOT_PITCH ? "PITCH" : "NOISE");
    else snprintf(t, n, pc ? "PARAM %+d" : "PARAM 0", pc);
}
int xrr_param_said(char *t, unsigned n)
{
    const long at = GET(g_said_at);
    if (!at || xrr_now_ms() - at >= SAY_MS || GET(g_use) != PARAMETER || GET(g_why) == KNOB_IN_USE) return 0;
    word(t, n); return 1;
}
static void say(float v)
{
    const long now = xrr_now_ms(), at = GET(g_said_at); const float d = v - g_said; char t[16];
    if (!ours() || ((!at || now - at >= SAY_MS) && d < SAY_FROM && d > -SAY_FROM)) return;
    g_said = v; SET(g_said_at, now ? now : 1);
    if (!xrr_say || (xrr_fxpage_up && xrr_fxpage_up())) return;          /* the FX page says it itself (xrr_param_said), and a word would take its place */
    word(t, sizeof t); xrr_say(t);
}
static int h_auxlvl(void *mi, float v)
{
    int r = CALL(fn_auxlvl, MSI_ORIG_AUXLVL)(mi, v);
    if (!mi || *(uint32_t *)mi != MSI_VPTR || !(v >= 0.0f && v <= 1.0f)) { SET(g_bad, g_bad + 1); return r; }
    settle();
    xrr_pickup_turn(&g_pick, v, ours());
    setf(&g_knob, v);
    SET(g_nlvl, g_nlvl + 1);
    update();
    push();
    say(v);
    return r;
}

/* ------------------------------ interface -------------------------------- */
float xrr_param_amount(void) { return getf(&g_amount); }
void  xrr_param_away(void) { SET(g_shifted, 1); }
int   xrr_param_there(void) { return GET(g_on); }
int   xrr_param_why(void)
{
    if (!GET(g_on) || GET(g_use) != PARAMETER) return -1;
    if (GET(g_shifted)) SET(g_refresh, 1);       /* turned with SHIFT since the last event: the next poll has it looked at */
    return GET(g_why);
}

int xrr_param_info(float *knob, int *sw, int *att, int *active)
{
    *knob = getf(&g_knob); *sw = GET(g_sw); *att = GET(g_att); *active = GET(g_on) && GET(g_att) == 0;
    return GET(g_on) ? 0 : -1;
}

/* Whose is the knob? The one place that reads the setting. Switched on, it has to be picked up anew; All mods off and on again does not. */
static void whose(void)
{
    int row = xrr_cfg_on("parameter", 0) ? PARAMETER : NOBODY;
    if (row != g_row) { g_row = row; SET(g_again, 1); }
    SET(g_use, xrr_mods_on() ? row : NOBODY);
    SET(g_refresh, 1);
}
void xrr_param_use(void)                        /* poll thread */
{
    if (!GET(g_on)) return;
    whose();
    xrr_param_refresh();
    logmsg("PARAM_LIVE AUX knob = %s: %s, amount=%+.3f, stock Color FX get %.3f", use_name(), why_name(), (double)getf(&g_amount), (double)getf(&g_sent));
}

/* -------------------------------- module -------------------------------- */
static int param_init(void)
{
    if (!xrr_cfg_on("parameter", 0)) { logmsg("PARAM_NOT_USED parameter is off -- aux as stock, no hook"); return 0; }
    void *dj = xrr_dj();
    if (!dj) { logmsg("PARAM_REFUSED no DjEngineIF"); return -1; }
    /* start-up state from the engine, before a hook can bring news: the switch's ATT and the knob's last trim */
    whose();
    g_again = 0;
    g_att = read_att();
    float t = CALL(fn_getdtrim, A_DJ_GETDTRIM)(dj, DJ_CH_AUX);
    if (t >= 0.0f && t <= 1.0f) g_knob = g_said = t;
    update();
    g_refresh = 0;                                    /* neutral until the knob is picked up, and the engine has 0.5 */
    xrr_patch p[2] = {
        { MSI_SLOT_AUXSW,  MSI_ORIG_AUXSW,  (void *)h_auxsw,  "MasterInnards::onEv_AuxGainSW" },
        { MSI_SLOT_AUXLVL, MSI_ORIG_AUXLVL, (void *)h_auxlvl, "MasterInnards::onEv_AuxLevel" },
    };
    if (xrr_patch_all(p, 2) != 0) { g_amount = 0.0f; logmsg("PARAM_REFUSED vtable not stock -- aux as stock"); return -1; }
    SET(g_on, 1);
    logmsg("PARAM_READY att=%d knob=%.3f -> %s %s amount=%+.3f (OFF = att 0: unconfirmed until the switch moves)",
           GET(g_att), (double)getf(&g_knob), use_name(), why_name(), (double)getf(&g_amount));
    return 0;
}

/* On the hooks' thread, as every other change. Off: our effects read 0 and both decks get the
 * stock 0.5 at once; the knob and switch are still followed. */
static void *msg_live(void *arg) { (void)arg; update(); push(); return NULL; }
void xrr_param_refresh(void)
{
    if (!GET(g_on)) return;
    SET(g_refresh, 0);
    if (rrp_ask("the PARAMETER knob", msg_live, NULL, RRP_ASK_MS) == RRP_NO_ANSWER) SET(g_refresh, 1);      /* the poll asks again */
}

/* Poll (250 ms): the knob at most once a second while it moves, and once when it stops; what it waits for, once. */
static void param_poll(void)
{
    static unsigned last_n, seen_n, last_bad;
    static int last_why = -1;
    static long last_ms;
    static float lo = 2.0f, hi = -1.0f;
    if (!GET(g_on)) return;
    static int started;
    if (GET(g_refresh)) {
        xrr_param_refresh();
        if (!started++) logmsg("PARAM_START sent %.3f to the stock Color FX (decks 1, 2)", (double)getf(&g_sent));
    }
    float k = getf(&g_knob), a = getf(&g_amount);
    unsigned n = GET(g_nlvl), bad = GET(g_bad);
    int why = GET(g_why);
    if (why != last_why && GET(g_use) != NOBODY) { last_why = why; logmsg("PARAM_PICKUP AUX knob (%s): %s", use_name(), why_name()); }
    if (n != last_n) {                            /* moved since the last line */
        if (k < lo) lo = k;
        if (k > hi) hi = k;
        long now = xrr_now_ms();
        int stopped = n == seen_n;                /* no event in the last 250 ms */
        seen_n = n;
        if (stopped || now - last_ms >= 1000) {
            logmsg("PARAM_KNOB knob=%.3f (min %.3f max %.3f) amount=%+.3f stock=%.3f events=%u sent=%u",
                   (double)k, (double)lo, (double)hi, (double)a, (double)getf(&g_sent), n - last_n, GET(g_nsent));
            last_ms = now; last_n = n; lo = 2.0f; hi = -1.0f;
        }
    }
    if (bad != last_bad) { logmsg("PARAM_ODD events ignored=%u (object or value not as expected)", bad); last_bad = bad; }
}

static void param_live(int on) { (void)on; xrr_param_use(); }

/* dynamic: param_init decides whether the hooks go in */
const xrr_module xrr_mod_param = { "parameter", 0, param_init, param_poll, 1, param_live };
