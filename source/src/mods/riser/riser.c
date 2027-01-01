/* riser.c -- RISER module of ExtendRR: a noise wash with its own hall on a free mic knob.
 *
 * Copyright (C) 2026 Nic Pittman. The riser is by asis2-debug (PR #10).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings:  riser = on          (default off; then the mic EQ knobs are not the FX EQ's)
 *            riser_knob = hi      (hi = MIC EQ HI, default; lo = MIC EQ LOW)
 *            riser_db = -6        (-30..-1: its peak in dBFS with the volume knob fully right)
 *            riser_hz = 1000      (300..16000: the fixed low-cut, the colour of the wash)
 *            riser_sel = 5        (the Beat FX select value of the MASTER position, see rr108.h "riser")
 *            riser_debug = on     (logs the knob value it reads four times a second, for diagnosis)
 * The MODS menu switches it while the player runs (EQ and knobs > Mic EQ knobs), when fxeq or riser was on at power-on.
 *
 * The knob: the physical MIC LEVEL pot is analog on the XDJ-RR -- the firmware never sees it
 * (confirmed on the unit, PR #10: onEv_Trim never fires for it and the MicChannel TRIM word stays
 * fixed at 0.5 whatever the pot does). The two mic tone knobs, MIC EQ HI and MIC EQ LOW, DO send
 * digital events, and keep sending them with the MIC switch OFF. So the riser rides one of those.
 * src/mods/fxeq has the hooks of both knobs and keeps the values for the two uses; stock always runs
 * first, so the knob still does its mic EQ while the mic is on.
 *
 * With the MIC switch OFF and the Beat FX channel switch on MASTER, the right half of the knob plays a white-noise
 * wash into the master, independent of the decks, their faders and whether a track plays; up to the centre it is
 * silent, so the knob rests where the mic's treble is flat. Colour and hall are fixed at the top (low-cut riser_hz,
 * the largest, brightest hall); the knob sets how far it has risen. Knob back to the centre = the noise stops and the hall
 * rings out. The other mic tone knob is its volume, noise and hall: fully left silent, the centre half (-6 dB), fully right all of
 * it. It counts from where it stands, also untouched, and moves in a ramp over each block. The hall is on the noise only. DSP: riser_dsp.h.
 *
 * Where the sound goes in: the core's Beat FX block hook (xrr_bfx_set_inject), on the Beat FX channel's buffer before
 * the stock operateBeatEffect. For the master that is the sum of the channels, before talkover, mic and the MASTER
 * knob (CODE, rr108.h), so the wash follows that knob. With Beat FX ON, it goes through the Beat FX too.
 *
 * Safety, all of it decided anew for each block, by the audio thread alone, from the player's own state (the channel
 * this very block belongs to, the mic's status), never from a value another thread kept for it:
 *   - only a block of the master gets the wash; a block of a deck, AUX or the mic is left alone, bit for bit. When the
 *     switch leaves MASTER the riser is over with that block. The player hands the switch over at the end of a block, on
 *     the audio thread (CODE: end of operateBeatEffect, 0x6b954), so the channel cannot change under us;
 *   - pickup (src/core/pickup.h): the knob does nothing until it has been in the centre or left of it once, so a knob
 *     left up never starts the noise. And again whenever it was not live (MIC ON, switch off MASTER, switched off), also
 *     if nobody touched it, unlike the effects' knobs: noise must not come back by itself;
 *   - MIC ON, TALKOVER, All mods off or another choice in the menu: gone in 20 ms;
 *   - after each such stop the hall is emptied, a piece per block, before it can play again;
 *   - its own ceiling (riser_db), and a soft stop where the sum would go above 0.95, or above the music where that is
 *     louder already: the music itself is never turned down.
 *
 * Audio thread: no locks, no allocation, no log.
 */
#include "../../core/xrr.h"
#include "../../core/pickup.h"
#include "../fxeq/fxeq.h"
#include "riser.h"
#include "riser_dsp.h"
#define logmsg xrr_log
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define BUMP(x)   SET(x, (x) + 1)                       /* a count only this thread writes */

typedef int (*fn_getvalid)(void *dj, int ch);
typedef int (*fn_getsel)(void *dj);

#define RISER_MEM 30000                                 /* floats; riser_floats(44100) = 27312 */
#define RISER_WIPE 1024                                 /* floats of the hall emptied per block: 27 blocks, 40 ms */
#define RISER_PART 256                                  /* frames at a time */
#define RISER_OUT_MS 20
#define RISER_CENTRE 0.52f                              /* the end of the centre, as FX EQ has it */

/* the audio thread's own (set up before the hook is in); nobody else reads or writes it */
enum { R_PLAY, R_OUT, R_WIPE };                         /* PLAY: also while it is silent */
static float g_mem[RISER_MEM];
static riser_t g_r, g_fresh;                            /* g_fresh: as made at power-on, with an empty hall */
static int g_st, g_wiped;
static xrr_pickup g_pick = XRR_PICKUP_INIT;             /* gets nothing below the centre: it is silent there, so all of it counts as the centre */
static float g_out = 1.0f;                              /* 1 -> 0 while it is switched off */
static float g_vol = -1.0f;                             /* the volume as the last block left it, -1 = none yet */

/* shared, one writer each */
static int g_hooked;
static uint32_t g_amount;                               /* audio thread: what the knob asks for, float bits */
enum { S_MASTER = 1, S_MIC_OFF = 2, S_PICKED = 4 };
static int g_state;                                     /* audio thread, for the log and the menu */
static unsigned g_live_blocks, g_wipes, g_soft;         /* audio thread */
static int g_sel_master = RISER_SEL_MASTER, g_high = 1, g_dbg;
static float g_ceil_db = -6.0f, g_fc = RISER_FC;

static const char *knobname(void) { return g_high ? "MIC EQ HI" : "MIC EQ LOW"; }
static int read_mic(void) { void *dj = xrr_dj(); return dj ? CALL(fn_getvalid, DJIF_GETVALID)(dj, DJ_CH_MIC) : -1; }
static int read_sel(void) { void *dj = xrr_dj(); return dj ? CALL(fn_getsel, A_DJ_GETBFXSEL)(dj) : -1; }

/* up to the centre nothing, then 0..1 */
static float half(float v) { return v > RISER_CENTRE ? cfx_clamp((v - RISER_CENTRE) / (1.0f - RISER_CENTRE), 0.0f, 1.0f) : 0.0f; }

/* --------------------------------- audio --------------------------------- */
static void add_one(float *music, const float *wash, int n, unsigned *soft)
{
    for (int k = 0; k < 2 * n; k++) {
        float m = music[k], s = m + wash[k] * g_out, a = cfx_absf(m), knee = a > RISER_CLIP ? a : RISER_CLIP;
        if (cfx_absf(s) > knee) { s = riser_soft(s, knee, knee + 1.0f - RISER_CLIP); (*soft)++; }
        music[k] = s;
    }
}
static void add(float *music, const float *wash, int n)
{
    unsigned soft = 0;
    int i = 0;
    for (; g_st == R_PLAY && g_out == 1.0f && i + 2 <= n; i += 2) {      /* two frames at once where none of them comes near the top */
        fx_v4 m = v4_get(music + 2 * i), s = v4_add(m, v4_get(wash + 2 * i)), over = v4_sub(v4_abs(s), v4_max(v4_abs(m), v4_all(RISER_CLIP)));
        if (v4_top(over) > 0.0f) add_one(music + 2 * i, wash + 2 * i, 2, &soft); else v4_put(music + 2 * i, s);
    }
    for (; i < n; i++) {
        if (g_st == R_OUT && (g_out -= 1000.0f / (RISER_OUT_MS * RISER_FS)) < 0.0f) g_out = 0.0f;
        add_one(music + 2 * i, wash + 2 * i, 1, &soft);
    }
    if (soft) SET(g_soft, g_soft + soft);
}
static void volume(float *w, int n, float to)           /* a straight line from the last block's */
{
    const float from = g_vol < 0.0f ? to : g_vol, step = (to - from) / (float)n;
    for (int i = 0; i < n; i++) { const float g = from + step * (float)(i + 1); w[2 * i] *= g; w[2 * i + 1] *= g; }
    g_vol = to;
}
static void stop(void) { g_st = R_WIPE; g_wiped = 0; }
static void inject(float *music, int n)
{
    static unsigned seen;
    xrr_mic_knob k;
    int known = xrr_mic_knob_get(g_high, &k) == 0, master = xrr_bfx_channel() == g_sel_master, off = master && read_mic() == 0;
    int live = known && k.riser && master && off;
    if (known && k.events != seen) { seen = k.events; xrr_pickup_turn(&g_pick, k.v < 0.5f ? 0.5f : k.v, live); }
    if (!live) xrr_pickup_anew(&g_pick);
    float want = half(g_pick.val);
    uint32_t u = 0; memcpy(&u, &want, 4);
    SET(g_amount, u);
    SET(g_state, (master ? S_MASTER : 0) | (off ? S_MIC_OFF : 0) | (live && xrr_pickup_ready(&g_pick) ? S_PICKED : 0));

    if (g_st != R_WIPE && !live && g_r.active) {
        if (master) g_st = R_OUT;
        else stop();                                     /* this block is another channel's: over, nothing is added */
    }
    if (g_st == R_OUT && (!g_r.active || g_out <= 0.0f)) stop();
    if (g_st == R_WIPE) {
        int all = riser_floats(RISER_FS), m = all - g_wiped < RISER_WIPE ? all - g_wiped : RISER_WIPE;
        memset(g_mem + g_wiped, 0, sizeof(float) * (size_t)m);
        if ((g_wiped += m) >= all) { g_r = g_fresh; g_out = 1.0f; g_vol = -1.0f; g_st = R_PLAY; BUMP(g_wipes); }
        return;
    }
    if (g_st == R_PLAY) riser_set(&g_r, want);
    const float loud = xrr_mic_knob_get(!g_high, &k) == 0 ? cfx_clamp(k.v, 0.0f, 1.0f) : 0.5f;      /* the other knob */
    if (!g_r.active && !(want > 0.0f)) return;           /* silent: the block stays as it is */
    for (int at = 0; at < n; at += RISER_PART) {
        float w[2 * RISER_PART];
        int m = n - at < RISER_PART ? n - at : RISER_PART;
        memset(w, 0, sizeof(float) * 2 * (size_t)m);
        if (riser_process(&g_r, w, m)) { volume(w, m, loud); add(music + 2 * at, w, m); }
    }
    BUMP(g_live_blocks);
}

/* -------------------------------- settings ------------------------------- */
static int cfg_int(const char *key, int def, int lo, int hi)
{
    char v[24];
    if (!xrr_cfg(key, v, sizeof v)) return def;
    const char *p = v; int neg = 0, d = 0; long x = 0;
    if (*p == '-') { neg = 1; p++; } else if (*p == '+') p++;
    for (; *p >= '0' && *p <= '9' && d < 6; p++, d++) x = x * 10 + (*p - '0');
    if (neg) x = -x;
    if (!d || x < lo || x > hi) { logmsg("RISER %s = %s ignored (%d..%d), using %d", key, v, lo, hi, def); return def; }
    return (int)x;
}

/* --------------------------------- module -------------------------------- */
static int refuse(const char *why)
{
    logmsg("RISER_REFUSED %s -- the mic EQ knobs stay with FX EQ", why);
    xrr_fxeq_no_riser();
    return -1;
}
static int riser_init_mod(void)
{
    int want = xrr_cfg_on("riser", 0);
    if (!xrr_fxeq_there()) {
        if (!want) return 0;                            /* nobody uses the mic EQ knobs: no hook */
        return refuse("the mic EQ knobs' hooks are not in (see MODULE fxeq)");
    }
    if (!xrr_dj()) return refuse("no DjEngineIF");
    if (*(volatile uint32_t *)(uintptr_t)(A_DJ_GETBFXSEL + 8) != GETBFXSEL_W2 ||
        *(volatile uint32_t *)(uintptr_t)(A_DJ_GETBFXSEL + 12) != GETBFXSEL_W3) return refuse("getBeatEffectSelectChannel not stock");
    if (riser_floats(RISER_FS) > RISER_MEM) return refuse("hall memory too small");
    g_ceil_db = (float)cfg_int("riser_db", -6, -30, -1);
    g_sel_master = cfg_int("riser_sel", RISER_SEL_MASTER, 0, 15);
    g_fc = (float)cfg_int("riser_hz", (int)RISER_FC, 300, 16000);
    { char v[24];
      g_high = !(xrr_cfg("riser_knob", v, sizeof v) && (v[0] == 'l' || v[0] == 'L'));      /* "lo" -> MIC EQ LOW */
      g_dbg = xrr_cfg_on("riser_debug", 0); }
    riser_init_fc(&g_r, RISER_FS, g_ceil_db, g_fc, g_mem, RISER_MEM);
    g_fresh = g_r;
    if (xrr_bfx_install() != 0 || !xrr_bfx_op_hooked()) return refuse("Beat FX block hook not available");
    xrr_bfx_set_inject(inject);                         /* last: from here on the audio thread has it */
    SET(g_hooked, 1);
    logmsg("RISER_READY %s right of the centre (MIC OFF, Beat FX on MASTER = select %d) = noise wash into the master%s, %s its volume, ceiling %.0f dBFS, "
           "low-cut %.0f Hz, hall max; now mic %s, Beat FX select %d; turn %s to the centre once to start",
           knobname(), g_sel_master, want ? "" : " (off now, MODS menu > EQ and knobs > Mic EQ knobs)", g_high ? "MIC EQ LOW" : "MIC EQ HI", (double)g_ceil_db, (double)g_fc,
           read_mic() == 0 ? "OFF" : "on", read_sel(), knobname());
    return 0;
}

static void riser_live(int on) { (void)on; xrr_fxeq_use(); }      /* riser changed, or All mods */

static void riser_poll(void)
{
    static int last_mic = -2, last_sel = -100, last_picked = -1;
    static unsigned last_nev, last_odd, last_live, last_soft, last_wipes;
    static long last_knob_ms, last_stat_ms;
    xrr_mic_knob k;
    if (!GET(g_hooked) || xrr_mic_knob_get(g_high, &k) != 0) return;
    long now = xrr_now_ms();
    int mic = read_mic(), sel = read_sel(), picked = GET(g_state) & S_PICKED;
    if (k.riser && (mic != last_mic || sel != last_sel)) {
        logmsg("RISER_STATE mic %d (%s), Beat FX select %d (%s) -> riser %s", mic, mic == 0 ? "OFF" : "on", sel,
               sel == g_sel_master ? "master" : "not the master", mic == 0 && sel == g_sel_master ? "LIVE" : "off");
        last_mic = mic; last_sel = sel;
    }
    if (k.riser && picked != last_picked) {
        logmsg("RISER_ARM %s", picked ? "knob picked up at the centre: live" : "waiting for the knob at the centre");
        last_picked = picked;
    }
    if (k.riser && k.events != last_nev && now - last_knob_ms >= (g_dbg ? 250 : 1000)) {
        uint32_t u = GET(g_amount); float a; memcpy(&a, &u, 4);
        logmsg("RISER_KNOB %s=%.3f -> amount %.3f", knobname(), (double)k.v, (double)a);
        last_nev = k.events; last_knob_ms = now;
    }
    unsigned live = GET(g_live_blocks), soft = GET(g_soft), wipes = GET(g_wipes);
    if (now - last_stat_ms >= 10000) {
        if (live != last_live)
            logmsg("RISER_BLOCKS %u blocks with the riser sounding, %u samples softened at the top (10 s); %u resets",
                   live - last_live, soft - last_soft, wipes);
        last_live = live; last_soft = soft; last_stat_ms = now;
    }
    if (wipes != last_wipes) { logmsg("RISER_RESET hall cleared (%u so far): the riser stopped while sounding", wipes); last_wipes = wipes; }
    if (k.odd != last_odd) { logmsg("RISER_ODD %u knob values outside 0..1 ignored", k.odd); last_odd = k.odd; }
}

int xrr_riser_there(void) { return GET(g_hooked); }
int xrr_riser_low(void) { return !g_high; }
int xrr_riser_why(void)
{
    xrr_mic_knob k;
    if (!GET(g_hooked) || xrr_mic_knob_get(g_high, &k) != 0 || !k.riser) return -1;
    return read_mic() != 0 ? RISER_MIC_IN_USE : read_sel() != g_sel_master ? RISER_NOT_MASTER : !(GET(g_state) & S_PICKED) ? RISER_CENTRE_ONCE : RISER_WORKS;
}

/* dynamic: ready whenever the mic EQ knobs' hooks are in, so the menu can switch it on; off, it leaves every block alone */
const xrr_module xrr_mod_riser = { "riser", 0, riser_init_mod, riser_poll, 1, riser_live };
