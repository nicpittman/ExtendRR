/* fxeq.c -- ExtendRR: EQ on the effect sound with the mic EQ knobs (d11).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An EQ for the effects. Design:
 * while the MIC switch is OFF (the mic is silent then), the mic EQ HI / LOW
 * knobs shape the sound of the Beat FX and the Color FX like a channel EQ
 * (-26 dB fully left, 0 dB centre, +6 dB fully right). MIC ON / TALKOVER:
 * flat again, knobs back to the mic. The mic itself is never changed: the
 * stock knob handlers always run first.
 *
 * How: every effect object's execute(in, out, n) is vtable entry 2. We wrap
 * that entry in the vtables of the stock Beat FX (Reverb, Trans, Roll,
 * Flanger, Echo, Delay, Spiral, Pitch) and Color FX (Dub Echo, Filter, Noise,
 * Pitch); our own Color FX (Crush, Sweep) call xrr_fxeq_apply themselves.
 * After the original: effect part = out - in, EQ'd with a low shelf and a
 * high shelf, out = in + EQ(effect part). The dry music is never filtered.
 * Exact for effects that add to the music (Echo, Delay, Reverb, Spiral,
 * Dub Echo); for effects that reshape it (Trans, Roll, Filter...) the "effect
 * part" also holds what the effect took away -- judged by ear in this test.
 *
 * d12 (d11 hardware) -- superseded by d13b, see xrr_bfx.c: the Beat FX objects run all the time, also while Beat
 * FX is OFF, and Echo / Reverb then still change the music slightly, so
 * "out - in" held part of the music and the EQ worked on the track (inverted).
 * Now Beat FX are EQ'd only while Beat FX is ON (fading to flat in ~50 ms when
 * it goes off); Trans is EQ'd as a whole (what you hear), not as a difference;
 * the Color FX Filter is left out (it is an EQ itself, and the difference
 * sounded odd).
 *
 * Safety: knobs centred (or mic ON) -> nothing is computed, out is exactly what
 * the effect wrote. If the effect did not write out this block (some return
 * early), out is left alone. Audio thread: no locks, no allocation, no log.
 *
 * Settings: fxeq = on (off by default), fxeq_low_hz (250), fxeq_high_hz (2500).
 *
 * Pickup (src/core/pickup.h): each knob does nothing until it has been in its centre once, as both often rest fully
 * left with no mic plugged in, and every effect loses its lows and highs then (issue #2).
 *
 * riser = on (src/mods/riser; it wins over fxeq = on) plays a noise wash with one of these two knobs, and the FX EQ
 * is flat meanwhile. This module keeps the knobs for both (xrr_mic_knob_get), so the hooks go in when one of the two
 * settings is on at power-on; then both can be switched while the player runs (MODS menu > EQ and knobs > Mic EQ knobs).
 */
#include "../../core/xrr.h"
#include "../../core/pickup.h"
#include "../fxeq/fxeq.h"
#include "../colorfx/colorfx.h"

/* ---------------------------- small math (no libm) ------------------------- */
static float exp2_f(float x)
{
    if (x < -60.f) return 0.f;
    if (x > 60.f) x = 60.f;
    int i = (int)x; if ((float)i > x) i--;
    float f = x - (float)i;                                  /* 0..1 */
    float p = 1.f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    union { float f; int32_t i; } u = { p };
    u.i += i * (1 << 23);                                    /* i may be negative: no shift */
    return u.f;
}
static float db_to_a(float db) { return exp2_f(db * (3.3219281f / 40.f)); }   /* 10^(dB/40) */
static double sin_d(double x)                               /* |x| <= pi */
{
    double x2 = x * x, t = x, s = x;
    for (int k = 1; k < 12; k++) { t *= -x2 / ((2 * k) * (2 * k + 1)); s += t; }
    return s;
}
static double cos_d(double x) { return sin_d(x + 1.5707963267948966 > 3.141592653589793 ? x - 1.5707963267948966 * 3 : x + 1.5707963267948966); }
static float sqrt_f(float x)
{
    if (x <= 0) return 0;
    union { float f; int32_t i; } u = { x };
    u.i = 0x1fbd1df5 + (u.i >> 1);
    float y = u.f;
    for (int k = 0; k < 3; k++) y = 0.5f * (y + x / y);
    return y;
}

/* ------------------------------- the EQ ------------------------------------ */
typedef struct { float b0, b1, b2, a1, a2; } bq_c;
typedef struct { float x1[2], x2[2], y1[2], y2[2]; } bq_s;

/* RBJ shelf, S = 1. hi = 0 low shelf, 1 high shelf. */
static void shelf(bq_c *c, int hi, float db, float cw, float sw)
{
    float A = db_to_a(db), sA = sqrt_f(A), al = sw * 0.70710678f;   /* sin(w0)/2 * sqrt(2) */
    float k = 2.f * sA * al, b0, b1, b2, a0, a1, a2;
    if (!hi) {
        b0 = A * ((A + 1) - (A - 1) * cw + k); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - k);
        a0 = (A + 1) + (A - 1) * cw + k;       a1 = -2 * ((A - 1) + (A + 1) * cw);    a2 = (A + 1) + (A - 1) * cw - k;
    } else {
        b0 = A * ((A + 1) + (A - 1) * cw + k); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - k);
        a0 = (A + 1) - (A - 1) * cw + k;       a1 = 2 * ((A - 1) - (A + 1) * cw);      a2 = (A + 1) - (A - 1) * cw - k;
    }
    c->b0 = b0 / a0; c->b1 = b1 / a0; c->b2 = b2 / a0; c->a1 = a1 / a0; c->a2 = a2 / a0;
}

/* One entry per effect object, taken at its first EQ'd block and never given back: all that colorfx can make (24 for
 * three full custom banks on two decks, as many again when the banks are set anew) and the player's own (at most
 * 6 Color FX and 9 Beat FX). */
#define NOBJ (CFX_MAXOBJ + 32)
typedef struct {
    void *volatile obj;
    float sr, cw[2], sw[2];                    /* per band: cos/sin(w0) */
    float cur[2];                               /* current dB (smoothed) */
    bq_c c[2];
    bq_s s[2];
    int active;
} eq_obj;
static eq_obj g_obj[NOBJ];

/* every value that threads share is one atomic word */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
static int32_t g_target_mdb[2];                 /* milli-dB, [0] low [1] high; all the audio thread reads of this */
static int g_mic_off;                           /* 1 = mic switch OFF: knobs are ours */
static uint32_t g_raw[2];                       /* last knob values (float bits), as g_target_mdb */
static unsigned g_nknob[2], g_odd[2];           /* events of each knob; those with a value that is none */
static float g_fc[2] = { 250.f, 2500.f };
static int g_on;                                /* the hooks are in; set once, at power-on */
static int g_knobs;                             /* those of the mic knobs are; without g_on for deck 3 alone (xrr_mic_knobs_in) */

enum { NOBODY, FXEQ, RISER, DECK3 };
static int g_use;                               /* whose the knobs are now; NOBODY while All mods is off (poll thread) */
static int g_deck3;                             /* deck 3 is on: the knobs are its EQ, 2 = its volume and before the riser (poll thread) */
static int g_row, g_noriser;                    /* the same by the settings alone; riser could not start (poll thread, init) */
static int g_why = FXEQ_CENTRE_ONCE;            /* what the menu says */
/* the pickup and the targets: the player's handler thread and the poll thread, never the audio thread */
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static xrr_pickup g_pick[2] = { XRR_PICKUP_INIT, XRR_PICKUP_INIT };

static float knob_db(float v)
{
    if (v > 0.48f && v < 0.52f) return 0.f;                 /* centre */
    if (v <= 0.48f) { float t = (0.48f - v) / 0.48f; return -26.f * (t > 1 ? 1 : t); }
    float t = (v - 0.52f) / 0.48f; return 6.f * (t > 1 ? 1 : t);
}
static int ours(void) { return GET(g_mic_off) && GET(g_use) == FXEQ; }
static void publish(void)                       /* g_lock held, or at start */
{
    for (int b = 0; b < 2; b++) SET(g_target_mdb[b], ours() ? (int32_t)(knob_db(g_pick[b].val) * 1000.f) : 0);
    int l = xrr_pickup_ready(&g_pick[0]), h = xrr_pickup_ready(&g_pick[1]);
    SET(g_why, !GET(g_mic_off) ? FXEQ_IN_USE : l && h ? FXEQ_WORKS : l ? FXEQ_HIGH_ONCE : h ? FXEQ_LOW_ONCE : FXEQ_CENTRE_ONCE);
}

static eq_obj *find(const void *obj)            /* the entries in use have no gaps */
{
    for (int i = 0; i < NOBJ && g_obj[i].obj; i++) if (g_obj[i].obj == obj) return &g_obj[i];
    return NULL;
}
static eq_obj *slot_for(void *obj, float sr)
{
    for (int i = 0; i < NOBJ; i++) {
        void *exp = NULL;
        if (__atomic_compare_exchange_n(&g_obj[i].obj, &exp, obj, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            eq_obj *e = &g_obj[i];
            e->sr = sr > 8000.f && sr < 200000.f ? sr : 48000.f;
            for (int b = 0; b < 2; b++) {
                double w = 6.283185307179586 * g_fc[b] / e->sr;
                e->cw[b] = (float)cos_d(w); e->sw[b] = (float)sin_d(w);
            }
            return e;
        }
    }
    return NULL;
}

static volatile uint32_t g_blocks, g_eq_blocks, g_skip_unwritten, g_gated, g_tail, g_known, g_full;

enum { M_DIFF = 0, M_FULL = 1 };
/* After an effect's execute. M_DIFF: out = in*D + EQ(out - in*D), D = the
 * part of the music the effect's output carries (1 - the manager's dry gain;
 * NULL = 1); M_FULL: out = EQ(out). gated = target forced flat. prev = out
 * before the effect ran (NULL = always written). */
static void apply(void *obj, float sr, const float *in, float *out, int n, const float *prev, int mode, int gated, const float *D)
{
    g_blocks++;
    int32_t tl = __atomic_load_n(&g_target_mdb[0], __ATOMIC_ACQUIRE), th = __atomic_load_n(&g_target_mdb[1], __ATOMIC_ACQUIRE);
    if (gated) { if (tl || th) g_gated++; tl = th = 0; }
    eq_obj *e = find(obj);
    if (!tl && !th && (!e || (!e->active))) return;          /* flat and settled: untouched */
    if (prev && !memcmp(prev, out, (size_t)n * 8)) { g_skip_unwritten++; return; }
    if (!e && !(e = slot_for(obj, sr))) { g_full++; return; }
    float tgt[2] = { tl / 1000.f, th / 1000.f };
    int changed = 0;
    for (int b = 0; b < 2; b++) {                             /* <= 0.75 dB per block: no zipper */
        float d = tgt[b] - e->cur[b];
        if (d > 0.75f) d = 0.75f; else if (d < -0.75f) d = -0.75f;
        if (d != 0.f) { e->cur[b] += d; changed = 1; }
    }
    if (changed || !e->active) { for (int b = 0; b < 2; b++) shelf(&e->c[b], b, e->cur[b], e->cw[b], e->sw[b]); }
    e->active = e->cur[0] != 0.f || e->cur[1] != 0.f;
    if (!e->active) { memset(e->s, 0, sizeof e->s); return; }
    g_eq_blocks++;
    for (int i = 0; i < n; i++)
        for (int ch = 0; ch < 2; ch++) {
            float d = D ? D[i] : 1.f;
            float x = mode == M_FULL ? out[2 * i + ch] : out[2 * i + ch] - in[2 * i + ch] * d;
            for (int b = 0; b < 2; b++) {
                bq_c *c = &e->c[b]; bq_s *s = &e->s[b];
                float y = c->b0 * x + c->b1 * s->x1[ch] + c->b2 * s->x2[ch] - c->a1 * s->y1[ch] - c->a2 * s->y2[ch];
                if (y < 1e-25f && y > -1e-25f) y = 0;           /* no denormals */
                s->x2[ch] = s->x1[ch]; s->x1[ch] = x; s->y2[ch] = s->y1[ch]; s->y1[ch] = y;
                x = y;
            }
            out[2 * i + ch] = mode == M_FULL ? x : in[2 * i + ch] * d + x;
        }
    for (int b = 0; b < 2; b++) for (int ch = 0; ch < 2; ch++)      /* one bad number from an effect would stay in here for good */
        if (!(e->s[b].y1[ch] > -1e6f && e->s[b].y1[ch] < 1e6f)) { memset(e->s, 0, sizeof e->s); return; }
}

/* for our own Color FX objects (they always write out) */
void xrr_fxeq_apply(void *obj, float sr, const float *in, float *out, int n)
{
    if (GET(g_on) && n > 0) apply(obj, sr, in, out, n, NULL, M_DIFF, 0, NULL);
}

/* ------------------------------- wraps ------------------------------------ */
typedef void (*fn_exec)(void *self, const float *in, float *out, int n);
typedef uint32_t (*fn_sr)(void *self);
/* Color FX here; the 8 Beat FX come through the core's shared hook (xrr_bfx.c,
 * d13), which also hands us the extra Beat FX (beatx). skip: leave alone. */
struct wrap { uint32_t slot, orig; uint8_t skip; };
static const struct wrap W[] = {
    { VT_SCFX_DUBECHO + 16, FN_SCFX_DUBECHO_EXEC, 0 },   /* SoundColorFxDubecho */
    { VT_SCFX_FILTER + 16, FN_SCFX_FILTER_EXEC, 1 },   /* SoundColorFxFilter: left alone (d11 by ear) */
    { VT_SCFX_NOISE + 16, FN_SCFX_NOISE_EXEC, 0 },   /* SoundColorFxNoise   */
    { VT_SCFX_PITCH + 16, FN_SCFX_PITCH_EXEC, 0 },   /* SoundColorFxPitch   */
};
#define NW (int)(sizeof W / sizeof W[0])

/* run the effect (stock or extra), then EQ. beat: gate by Beat FX ON. */
static void eq_run(void *self, const float *in, float *out, int n, fn_exec run, int mode, int beat)
{
    void *key = self;                                          /* whose filters these are */
    if (mode == XRR_BFX_EXTRA) { mode = M_FULL; key = (char *)self + 1; }      /* the extra in the same object's place has its own */
    int32_t tl = GET(g_target_mdb[0]), th = GET(g_target_mdb[1]);
    int busy = 0;
    if (!tl && !th) { const eq_obj *e = find(key); busy = e && e->active; }
    if ((!tl && !th && !busy) || n <= 0 || n > 1024 || in == out) { run(self, in, out, n); return; }
    float prev[2 * 1024];
    memcpy(prev, out, (size_t)n * 8);
    run(self, in, out, n);
    uint32_t vt = *(uint32_t *)self;
    uint32_t srw = ((fn_sr)(uintptr_t)*(uint32_t *)(vt + 16))(self);   /* AbstractEffector::getSamplingRate: this+4 */
    float sr; if (srw > 0x30000000u) memcpy(&sr, &srw, 4); else sr = (float)srw;   /* float bits or integer Hz */
    if (!beat) { apply(self, sr, in, out, n, prev, mode, 0, NULL); return; }
    /* Beat FX (d13): the manager adds music * G after us. While ON, G = 0 and
     * out is the whole sound; after OFF on a type with a tail, G -> 1 and out
     * is the tail alone -- so the tail keeps its EQ and the track is never
     * touched (d11's after-effect and d12's short bump at OFF came from
     * taking out as "music + effect" there). */
    float D[1024];
    if (xrr_bfx_dry(D, n) == 0) { for (int i = 0; i < n; i++) D[i] = 1.f - D[i]; g_known++; }
    else { float d = !U8(self, 56) && U8(self, 76) ? 0.f : 1.f; for (int i = 0; i < n; i++) D[i] = d; }
    if (D[0] < 0.5f) g_tail++;
    apply(key, sr, in, out, n, prev, mode, 0, D);
}

static void h_exec(void *self, const float *in, float *out, int n)          /* Color FX */
{
    uint32_t vt = *(uint32_t *)self;
    const struct wrap *w = NULL;
    for (int i = 0; i < NW; i++) if (W[i].slot - 8 == vt) { w = &W[i]; break; }
    if (!w) return;                                           /* cannot happen: only these vtables point here */
    fn_exec orig = (fn_exec)(uintptr_t)w->orig;
    if (w->skip) { orig(self, in, out, n); return; }
    eq_run(self, in, out, n, orig, M_DIFF, 0);
}
static void bfx_eq(void *self, const float *in, float *out, int n, xrr_fx_exec run, int mode)   /* Beat FX */
{
    eq_run(self, in, out, n, run, mode, 1);
}

/* ------------------------------ mic knobs ---------------------------------- */
typedef int (*fn_micf)(void *mi, uint32_t v);

static void state_log(const char *why)
{
    static const char *const W[] = { "", "", ", waiting: turn both knobs to the centre once", ", LOW waiting: to its centre once", ", HI waiting: to its centre once" };
    int u = GET(g_use), off = GET(g_mic_off);
    xrr_log("FXEQ %s: mic %s -> low %+.1f dB, high %+.1f dB%s", why, !off ? "on (FX EQ flat)" : u == RISER ? "OFF (knobs = RISER, FX EQ flat)" : u == DECK3 ? "OFF (knobs = deck 3, FX EQ flat)" : u == FXEQ ? "OFF (knobs = FX EQ)" : "OFF (FX EQ off, flat)",
            GET(g_target_mdb[0]) / 1000.0, GET(g_target_mdb[1]) / 1000.0, off && u == FXEQ ? W[GET(g_why)] : "");
}
static void knob(int b, uint32_t v)               /* the player's handler thread, after the player's own handler */
{
    static long last_log;
    float f; memcpy(&f, &v, 4);
    if (!(f >= 0.f && f <= 1.f)) { SET(g_odd[b], g_odd[b] + 1); return; }
    pthread_mutex_lock(&g_lock);
    int was = GET(g_why);
    xrr_pickup_turn(&g_pick[b], f, ours());
    publish();
    int news = GET(g_why) != was;
    pthread_mutex_unlock(&g_lock);
    SET(g_raw[b], v);
    SET(g_nknob[b], g_nknob[b] + 1);
    if (ours() && (news || xrr_now_ms() - last_log > 300)) { last_log = xrr_now_ms(); state_log("knob"); }
}
static int h_eqhi(void *mi, uint32_t v) { int r = CALL(fn_micf, MIC_ORIG_EQHI)(mi, v); knob(1, v); return r; }
static int h_eqlow(void *mi, uint32_t v) { int r = CALL(fn_micf, MIC_ORIG_EQLOW)(mi, v); knob(0, v); return r; }
static int h_enable(void *mi, uint32_t mode)
{
    int r = CALL(fn_micf, MIC_ORIG_ENABLE)(mi, mode);
    pthread_mutex_lock(&g_lock);
    SET(g_mic_off, mode == 0); publish();
    pthread_mutex_unlock(&g_lock);
    state_log("mic switch");
    return r;
}

/* ------------------------------- module ------------------------------------ */
int xrr_fxeq_info(int *low_mdb, int *high_mdb, int *mic_off)
{
    *low_mdb = GET(g_target_mdb[0]); *high_mdb = GET(g_target_mdb[1]); *mic_off = GET(g_mic_off);
    return GET(g_on) && GET(g_use) == FXEQ ? 0 : -1;
}
int xrr_fxeq_there(void) { return GET(g_on); }
int xrr_fxeq_why(void) { return !GET(g_on) ? -1 : GET(g_use) == FXEQ ? GET(g_why) : GET(g_use) == DECK3 ? FXEQ_DECK3 : -1; }
int xrr_mic_knob_get(int high, xrr_mic_knob *k)
{
    int b = !!high;
    k->events = GET(g_nknob[b]);                 /* first: the value read after it is this event's or a later one's */
    uint32_t v = GET(g_raw[b]); memcpy(&k->v, &v, 4);
    k->odd = GET(g_odd[b]);
    k->riser = GET(g_on) && GET(g_use) == RISER;              /* where our hooks were refused there is no riser */
    return GET(g_knobs) ? 0 : -1;
}

/* Whose are the knobs? The one place that reads the two settings. Another owner has to pick them up anew; All mods off and on again does not. */
static void whose(void)
{
    int row = g_deck3 > 1 ? DECK3 : xrr_cfg_on("riser", 0) && !g_noriser ? RISER : g_deck3 ? DECK3 : xrr_cfg_on("fxeq", 0) ? FXEQ : NOBODY;
    pthread_mutex_lock(&g_lock);
    if (row != g_row) for (int b = 0; b < 2; b++) xrr_pickup_anew(&g_pick[b]);
    g_row = row;
    SET(g_use, xrr_mods_on() ? row : NOBODY);
    publish();
    pthread_mutex_unlock(&g_lock);
}
void xrr_fxeq_use(void)
{
    if (!GET(g_on)) return;
    whose();
    state_log(GET(g_use) == NOBODY ? "off" : g_row == RISER ? "riser = on" : g_row == DECK3 ? "deck 3 is on" : "fxeq = on");
}
void xrr_fxeq_lend(int deck3) { g_deck3 = deck3; xrr_fxeq_use(); }
int  xrr_fxeq_lent(void) { return g_deck3; }
void xrr_fxeq_no_riser(void) { g_noriser = 1; if (GET(g_on)) whose(); }

static int num(const char *k, int def, int lo, int hi)
{
    char v[16]; if (!xrr_cfg(k, v, sizeof v)) return def;
    int x = 0, any = 0; for (const char *p = v; *p >= '0' && *p <= '9'; p++) { x = x * 10 + (*p - '0'); any = 1; }
    return any && x >= lo && x <= hi ? x : def;
}

static long g_stat_ms; static uint32_t g_pb, g_pe;
static void fxeq_poll(void)
{
    long now = xrr_now_ms();
    if (!GET(g_on)) return;
    if (now - g_stat_ms < 10000) return;
    g_stat_ms = now;
    static int told;
    if (g_full && !told) { told = 1; xrr_log("FXEQ all %d entries are taken: the newest effects play without FX EQ until the player restarts", NOBJ); }
    uint32_t b = g_blocks - g_pb, e = g_eq_blocks - g_pe; g_pb = g_blocks; g_pe = g_eq_blocks;
    if (e) xrr_log("FXEQ_STAT effect blocks %u, EQ'd %u, unwritten skipped %u, Beat FX tail blocks %u, manager gain known %u (low %+.1f, high %+.1f dB)", b, e, g_skip_unwritten, g_tail, g_known,
                   GET(g_target_mdb[0]) / 1000.0, GET(g_target_mdb[1]) / 1000.0);
}

static void mic_hooks(xrr_patch p[3])
{
    p[0] = (xrr_patch){ MIC_SLOT_ENABLE, MIC_ORIG_ENABLE, (void *)h_enable, "MicInnards::onEv_Enable" };
    p[1] = (xrr_patch){ MIC_SLOT_EQHI,   MIC_ORIG_EQHI,   (void *)h_eqhi,   "MicInnards::onEv_EqHi" };
    p[2] = (xrr_patch){ MIC_SLOT_EQLOW,  MIC_ORIG_EQLOW,  (void *)h_eqlow,  "MicInnards::onEv_EqLow" };
}
static void mic_state(void)                     /* start state from the engine: switch position and knob values */
{
    uint32_t dj = *(volatile uint32_t *)(uintptr_t)DJIF_CELL;
    if (dj) {
        int st = ((int (*)(uint32_t, int))(uintptr_t)DJIF_GETVALID)(dj, 2);
        uint32_t b0 = ((uint32_t (*)(uint32_t, int, int))(uintptr_t)DJIF_GETEQ)(dj, 2, 0);
        uint32_t b1 = ((uint32_t (*)(uint32_t, int, int))(uintptr_t)DJIF_GETEQ)(dj, 2, 1);
        uint32_t b2 = ((uint32_t (*)(uint32_t, int, int))(uintptr_t)DJIF_GETEQ)(dj, 2, 2);
        float f0, f1, f2; memcpy(&f0, &b0, 4); memcpy(&f1, &b1, 4); memcpy(&f2, &b2, 4);
        xrr_log("FXEQ start: mic status %d, mic EQ bands 0=%.3f 1=%.3f 2=%.3f", st, (double)f0, (double)f1, (double)f2);
        SET(g_mic_off, st == 0);
    } else xrr_log("FXEQ start: engine not found -- FX EQ flat until the mic switch moves");
}
int xrr_mic_knobs_in(void)
{
    static int no; xrr_patch p[3];
    if (GET(g_knobs)) return 0;
    if (no) return -1;
    mic_hooks(p); mic_state();
    if (xrr_patch_all(p, 3) != 0) { no = 1; xrr_log("FXEQ the mic EQ knobs are not followed: this player's code is not the known one"); return -1; }
    SET(g_knobs, 1); xrr_log("FXEQ the mic EQ knobs are followed for deck 3 alone; no hook in the effects");
    return 0;
}

static int fxeq_init(void)
{
    int eq = xrr_cfg_on("fxeq", 0), ris = xrr_cfg_on("riser", 0);
    if (!eq && !ris) { xrr_log("FXEQ_NOT_USED fxeq and riser are both off -- mic EQ knobs as stock, no hook"); return 0; }
    if (eq && ris) xrr_log("FXEQ_BOTH fxeq = on and riser = on want the mic EQ knobs: riser has them");
    g_fc[0] = (float)num("fxeq_low_hz", 250, 40, 2000);
    g_fc[1] = (float)num("fxeq_high_hz", 2500, 500, 16000);
    xrr_patch p[NW + 3];
    for (int i = 0; i < NW; i++) p[i] = (xrr_patch){ W[i].slot, W[i].orig, (void *)h_exec, "fx execute" };
    mic_hooks(p + NW);
    mic_state();
    whose();
    if (xrr_patch_all(p, NW + 3) != 0) return -1;
    SET(g_on, 1); SET(g_knobs, 1);
    if (xrr_bfx_install() == 0) xrr_bfx_set_eq(bfx_eq);
    else xrr_log("FXEQ Beat FX hook refused -- FX EQ on Color FX only");
    xrr_log("FXEQ on (d13b: effect part only, also the tail after OFF; Trans whole, Color Filter left out): low shelf %.0f Hz, high shelf %.0f Hz, -26..+6 dB, mic switch OFF only", (double)g_fc[0], (double)g_fc[1]);
    state_log("start");
    return 0;
}

/* fxeq changed, or All mods. Off: the targets go flat and each effect's EQ follows at 0.75 dB a block (no click); once flat
 * apply() leaves the effect's output as it was. The mic's own EQ never went through us. */
static void fxeq_live(int on) { (void)on; xrr_fxeq_use(); }

/* dynamic: riser needs the knobs too, so fxeq_init decides whether the hooks go in */
const xrr_module xrr_mod_fxeq = { "fxeq", 0, fxeq_init, fxeq_poll, 1, fxeq_live };
