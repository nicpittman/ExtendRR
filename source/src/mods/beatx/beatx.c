/* beatx.c -- ExtendRR: extra Beat FX, Backspin and Rev Roll (d13).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Extra Beat FX types,
 * chosen in the MODS menu ("Replace Beat FX"). While one is chosen it takes
 * over the sound of whatever Beat FX type is selected on the unit: the Beat FX
 * ON button, the beat buttons (length) and the LEVEL/DEPTH knob work it, the
 * screen keeps showing the stock type's name. Choosing OFF in the menu gives
 * the stock type back at once.
 *
 *   BACKSPIN  Beat FX ON: the track spins backwards like a pushed-back
 *             platter -- straight to 3x reverse, slowing down to a stop over
 *             the beat length (0.12 .. 8 s), then silence until Beat FX OFF.
 *   REV ROLL  Beat FX ON: the last beat length you just heard is played
 *             backwards and repeated (a Roll, reversed) until Beat FX OFF.
 *             A beat button change applies at the next repeat.
 *
 *   LEVEL/DEPTH = wet / dry mix (fully right: only the effect). Beat FX OFF
 *   fades back to the track in 8 ms.
 *
 * How: the core's Beat FX hook (xrr_bfx.c) asks active(self); while an extra
 * is chosen we write the whole sound for the current type's object (the
 * manager's buffer, see xrr_bfx.c). Engine object fields (rbp 1.08, see
 * BeatEffectManager::isBeatEffectOn 0x6ac2c, getBeatEffectLevelDepth 0x6ad48,
 * BeatEffect::calDisplayEffectTime 0x97b84): +24 level/depth (float 0..1),
 * +28 beat length in ms (u32, from BPM and beat button), +56 ON (u8).
 * History: a ring of the last ~12 s of the Beat FX channel's music, fed from
 * the core's operateBeatEffect hook every block while an extra is chosen, or the FX page runs.
 *
 * d13b (d13 hardware): the manager mixes music * G + our output (xrr_bfx.c).
 * After OFF on a type with a tail (Echo...) G -> 1 and the object is still
 * called -- d13 wrote the whole track there, so the track was added twice
 * (louder) until the extra was switched off. Now we write F - music * G
 * (F = the sound we want), and an ON after a pause is always a new start.
 *
 * v1.1.1: another extra chosen while one plays fades out (8 ms) and the new one
 * starts as at an ON press. The history starts again when an extra is chosen
 * from OFF, and an effect waits (track only) until the length it plays is there.
 * The same when the CHANNEL switch moves: nothing of the other song is played.
 *
 * Audio thread: no locks, no allocation, no log. Statistics go to the log
 * from the poll thread (BEATX_STAT).
 *
 * The FX page (fx_play.c) uses it too. THROUGH: the song passes in place of the player's effect, TRANS then, and one of the
 * page's effects works on it afterwards. What the page chose counts on TRANS only: on another type the player's own is heard.
 * As a way out (xrr_beatx_way) BACKSPIN or THROUGH takes any type's place, until FX is switched on the next time.
 *
 * The ring is 4 MB (11.9 s). What plays is never written over: held for so long that this would come, a roll or a spin stops the
 * recording, and the next one waits until its own length is there again.
 *
 * Settings: beatx = on (default: menu item available) | off | backspin | revroll
 *           (backspin / revroll: chosen at insert).
 */
#include "../../core/xrr.h"
#include "../beatx/beatx.h"
#include "../rrfx/rrfx.h"

#define RING     (1 << 19)                   /* frames: 11.9 s at 44.1 kHz, 4 MB */
#define MASK     (RING - 1)
#define MAX_LEN_S 8.0f                       /* longest spin / roll slice (d13b: was 4 s) */
#define MIN_SPIN_S 0.12f                     /* shortest backspin (1/16 was inaudible) */
#define VMAX     3.0f                        /* backspin top reverse speed */

static float g_ring[RING][2];
static volatile uint32_t g_w;                /* next write frame */
static volatile int g_x;                     /* 0 none, 1 backspin, 2 rev roll, 3 the song passes */
static int g_trans, g_always;                /* the FX page: g_x counts on TRANS only; the history is kept all the time */
static unsigned g_way, g_way_ms; static int g_way_x;      /* key thread: ways out taken, how long a spin, which */
static unsigned g_way_seen; static int g_out, g_out_off;  /* sound thread: one is on (g_x's numbers); FX has been OFF since, -1 = it has yet to go on */
static volatile int g_way_held; static unsigned g_way_over;                /* sound thread -> page: the way out (g_way) whose spin has ended, and the song is back */
static volatile uint32_t g_epoch;            /* counts choices from OFF: the history before is not to be played */
static int g_avail;                          /* hook installed */

/* audio-thread state (one Beat FX unit) */
static void *g_self;
static int g_on_prev;                        /* the effect g_cur has started */
static int g_cur;                            /* the extra that plays; follows g_x once faded out */
static int g_flag_prev;
static uint32_t g_epoch_seen, g_hist;        /* frames of unbroken history in the ring */
static int g_ch_seen = -1;                   /* the channel it was heard on */
static float g_mix;                          /* 0 = dry track .. 1 = effect path */
static float g_sr = 48000.f;
static uint32_t g_last_blk;
/* backspin */
static double g_pos;                         /* read position (frames, ring index, fractional) */
static float g_t, g_T;                       /* frames since ON, spin length */
/* rev roll */
static uint32_t g_anchor;                    /* newest frame at ON */
static uint32_t g_len, g_len_next, g_k;      /* slice length, pending length, frame in slice */
static uint32_t g_have;                      /* history there was at ON: a longer slice stops there */

/* stats for the poll thread */
static volatile uint32_t g_blocks, g_ons, g_ms_seen, g_on_flag, g_tailblk, g_gaps, g_tail_flag;
static volatile float g_depth_seen;

static int on_flag(void *self) { return U8(self, 56) != 0; }
static float depth(void *self)
{
    float d; uint32_t b = U32(self, 24); memcpy(&d, &b, 4);
    return d >= 0.f && d <= 1.f ? d : 1.f;
}
static uint32_t beat_ms(void *self)
{
    uint32_t ms = U32(self, 28);
    return ms >= 10 && ms <= 64000 ? ms : 500;
}
static uint32_t len_frames(uint32_t ms, float min_s)
{
    float f = (float)ms * g_sr / 1000.f, mx = MAX_LEN_S * g_sr, mn = min_s * g_sr;
    if (f > mx) f = mx;
    if (f < mn) f = mn;
    if (f < 64.f) f = 64.f;
    return (uint32_t)f;
}

static inline void rd(double pos, float *l, float *r)  /* linear interpolation in the ring; pos is never below 0, so 32 bits do (64 are done in software here) */
{
    uint32_t i = (uint32_t)pos; float fr = (float)(pos - (double)i);
    const float *a = g_ring[i & MASK], *b = g_ring[(i + 1) & MASK];
    *l = a[0] + fr * (b[0] - a[0]); *r = a[1] + fr * (b[1] - a[1]);
}

/* backspin speed after t frames of T: +1 -> -VMAX quickly, then slows to 0 */
static float spin_speed(float t, float T)
{
    float A = 0.08f * g_sr; if (A > 0.25f * T) A = 0.25f * T;
    if (t < A) return 1.f - (1.f + VMAX) * (t / A);
    if (t >= T) return 0.f;
    float u = 1.f - (t - A) / (T - A);
    return -VMAX * u * u;
}

/* the music of every Beat FX block (core hook on operateBeatEffect, d13b):
 * the history keeps running while the player doesn't call the effect (Beat
 * FX OFF on types without a tail), so Rev Roll never plays old audio */
static void bx_feed(const float *music, int n)
{
    unsigned way = __atomic_load_n(&g_way, __ATOMIC_ACQUIRE);
    if (way != g_way_seen) { g_way_seen = way; g_out = g_way_x & 15; g_out_off = g_way_x & XRR_BEATX_WAITS ? -1 : 0; }
    if (g_out) { int on = xrr_bfx_on(); if (g_out_off < 0) { if (on) g_out_off = 0; } else if (!on) g_out_off = 1; else if (g_out_off) g_out = 0; }
    if (!__atomic_load_n(&g_x, __ATOMIC_ACQUIRE) && !__atomic_load_n(&g_always, __ATOMIC_ACQUIRE)) return;
    uint32_t e = g_epoch;
    int ch = xrr_bfx_channel();
    if (e != g_epoch_seen || ch != g_ch_seen) { g_epoch_seen = e; g_ch_seen = ch; g_hist = 0; g_on_prev = 0; g_mix = 0.f; }
    uint32_t w = g_w;
    if (g_mix > 0.f && g_cur != 3 && xrr_bfx_block() - g_last_blk <= 1) {      /* what plays is not to be written over */
        uint32_t len = g_cur == 1 ? (uint32_t)g_T : g_len > g_len_next ? g_len : g_len_next;
        if (w + (uint32_t)n - g_anchor + len + 1024 > RING) { g_hist = 0; return; }
    }
    for (int i = 0; i < n; i++) { g_ring[(w + i) & MASK][0] = music[2 * i]; g_ring[(w + i) & MASK][1] = music[2 * i + 1]; }
    g_w = w + (uint32_t)n;
    g_hist = g_hist + (uint32_t)n < RING ? g_hist + (uint32_t)n : RING;
}

static int bx_here(void *self) { int x = g_x; return x && (!__atomic_load_n(&g_trans, __ATOMIC_RELAXED) || *(uint32_t *)self == VT_BE_TRANS + 8) ? x : 0; }
static int bx_active(void *self) { return g_out ? g_out : bx_here(self); }

static void bx_exec(void *self, const float *in, float *out, int n)
{
    int x = g_out ? g_out : bx_here(self);
    if (n <= 0 || n > 1024) return;
    if (!x) x = g_cur;                                  /* switched off: the core fades it out as it was */
    if (self != g_self) {                               /* another type's object: start clean */
        g_self = self; g_on_prev = g_flag_prev = 0; g_mix = 0.f;
        uint32_t vt = *(uint32_t *)self;
        uint32_t srw = ((uint32_t (*)(void *))(uintptr_t)*(uint32_t *)(vt + 16))(self);   /* getSamplingRate */
        float sr; if (srw > 0x30000000u) memcpy(&sr, &srw, 4); else sr = (float)srw;
        g_sr = sr > 8000.f && sr < 200000.f ? sr : 48000.f;
    }
    uint32_t blk = xrr_bfx_block();
    if (blk) {
        if (blk != g_last_blk + 1) { g_on_prev = g_flag_prev = 0; g_mix = 0.f; g_gaps++; }   /* not called for a while: was OFF */
        g_last_blk = blk;
    } else bx_feed(in, n);                              /* no manager hook: history from here */
    uint32_t bs = g_w - (uint32_t)n;                    /* ring frame of in[0] */
    g_blocks++;
    int on = on_flag(self);
    float d = g_out == 1 ? 1.f : depth(self);
    uint32_t ms = g_out == 1 ? g_way_ms : beat_ms(self);
    g_on_flag = (uint32_t)on; g_depth_seen = d; g_ms_seen = ms; g_tail_flag = U8(self, 76);
    if (on && !g_flag_prev) g_ons++;
    g_flag_prev = on;
    if (x != g_cur && g_mix <= 0.f) { g_cur = x; g_on_prev = 0; }
    int run = on && x == g_cur && x != 3;                         /* 0: fade to the track (OFF, or another extra was chosen) */
    uint32_t have = g_hist > (uint32_t)n ? g_hist - (uint32_t)n : 0;
    if (run && !g_on_prev && have < len_frames(ms, g_cur == 1 ? MIN_SPIN_S : 0.f) + 2) run = 0;   /* a spin runs back its own length */
    if (run && g_out == 1 && g_on_prev && g_t >= g_T && !__atomic_load_n(&g_way_held, __ATOMIC_ACQUIRE)) run = 0;      /* a way out has spun to its end: the song */
    if (run && !g_on_prev) {                            /* start */
        g_have = have;
        g_t = 0.f; g_T = (float)len_frames(ms, MIN_SPIN_S);
        g_pos = (double)((bs - 1) & MASK) + (double)RING;   /* stays positive while it runs back */
        g_anchor = bs - 1; g_len = g_len_next = len_frames(ms, 0.f); g_k = 0;
    }
    if (run) g_on_prev = 1; else if (!on) g_on_prev = 0;
    if (on) { g_len_next = len_frames(ms, 0.f); if (g_len_next > g_have && g_have) g_len_next = g_have;
              if (g_on_prev && g_len_next > RING - 1024 - (g_w - g_anchor)) g_len_next = RING - 1024 - (g_w - g_anchor); }      /* what is still there */
    /* the manager adds music * G to what we write (xrr_bfx.c): write F - in*G */
    float G[1024];
    if (xrr_bfx_dry(G, n) != 0) { float g = !on && U8(self, 76) ? 1.f : 0.f; for (int i = 0; i < n; i++) G[i] = g; }
    if (G[0] > 0.5f) g_tailblk++;
    if (!run && g_mix <= 0.f) {                         /* the song, bit for bit where the player adds none of it */
        if (g_out == 1 && g_on_prev && g_t >= g_T) __atomic_store_n(&g_way_over, g_way_seen, __ATOMIC_RELEASE);
        for (int i = 0; i < n; i++) { float k = 1.f - G[i]; out[2 * i] = k == 1.f ? in[2 * i] : in[2 * i] * k; out[2 * i + 1] = k == 1.f ? in[2 * i + 1] : in[2 * i + 1] * k; }
        return;
    }
    const float step = 1.f / (0.008f * g_sr);          /* 8 ms fades */
    /* Rev Roll: LEVEL/DEPTH as the player's own ROLL has it (measured): at half way the song has gone, the repeats are there early.
     * Backspin: straight from one to the other */
    float v = 2.04f * d - 0.02f, keep, fx;
    v = v < 0.f ? 0.f : v > 1.f ? 1.f : v;
    if (g_cur == 2) { keep = v * v; fx = v * (2.f - v); } else keep = fx = d;
    for (int i = 0; i < n; i++) {
        float l = in[2 * i], r = in[2 * i + 1];
        if (run) { g_mix += step; if (g_mix > 1.f) g_mix = 1.f; }
        else     { g_mix -= step; if (g_mix < 0.f) g_mix = 0.f; }
        float el = 0.f, er = 0.f;
        if (g_mix > 0.f) {
            if (g_cur == 1) {                           /* BACKSPIN */
                if (g_t < g_T) {
                    float g = 1.f, rest = (g_T - g_t) / g_T;
                    if (rest < 0.15f) g = rest / 0.15f;  /* fade out as it stops */
                    rd(g_pos, &el, &er); el *= g; er *= g;
                    g_pos += spin_speed(g_t, g_T);
                    g_t += 1.f;
                }
            } else {                                    /* REV ROLL */
                if (g_k >= g_len) { g_k = 0; g_len = g_len_next; }
                uint32_t f = (g_anchor - g_k) & MASK;
                float g = 1.f, fade = 0.003f * g_sr;      /* 3 ms window at each repeat */
                if ((float)g_k < fade) g = (float)g_k / fade;
                else if ((float)(g_len - g_k) < fade) g = (float)(g_len - g_k) / fade;
                el = g * g_ring[f][0]; er = g * g_ring[f][1];
                g_k++;
            }
        }
        float wet = g_mix * fx, dry = 1.f - g_mix * keep - G[i];  /* what we must carry of the music */
        out[2 * i] = l * dry + el * wet;
        out[2 * i + 1] = r * dry + er * wet;
    }
}

/* ------------------------------- controls ---------------------------------- */
static const char *NAME[4] = { "OFF", "BACKSPIN", "REV ROLL", "FX PAGE" };          /* the last: what the page has chosen */
const char *xrr_beatx_name(int x) { return x >= 0 && x <= 3 ? __atomic_load_n(&NAME[x], __ATOMIC_ACQUIRE) : "?"; }
int xrr_beatx_info(int *x) { *x = g_x; return g_avail ? 0 : -1; }
int xrr_beatx_set(int x)
{
    if (!g_avail || x < 0 || x > 2) return -1;
    __atomic_store_n(&g_trans, 0, __ATOMIC_RELEASE);
    if (!g_x && x && !g_always) g_epoch++;
    __atomic_store_n(&g_x, x, __ATOMIC_RELEASE);
    xrr_log("BEATX extra Beat FX -> %s", NAME[x]);
    return 0;
}
int xrr_beatx_ready(void)
{
    if (!g_avail) return -1;
    memset(g_ring, 0, sizeof g_ring);
    __atomic_store_n(&g_always, 1, __ATOMIC_RELEASE);
    return 0;
}
unsigned xrr_beatx_memory(void) { return sizeof g_ring; }
void xrr_beatx_page(int x, const char *name)
{
    if (!g_avail) return;
    if (x == 3) __atomic_store_n(&NAME[3], name, __ATOMIC_RELEASE);
    if (x) __atomic_store_n(&g_trans, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_x, x, __ATOMIC_RELEASE);
}
void xrr_beatx_way(int x, unsigned ms)
{
    if (!g_avail) return;
    g_way_x = x; g_way_ms = ms;
    __atomic_add_fetch(&g_way, 1, __ATOMIC_RELEASE);
}

int xrr_beatx_way_over(void) { return __atomic_load_n(&g_way_over, __ATOMIC_ACQUIRE) == __atomic_load_n(&g_way, __ATOMIC_ACQUIRE); }
void xrr_beatx_leave(void)
{
    xrr_beatx_way(XRR_BEATX_THROUGH, 0);        /* until FX is on the next time: the player's effect ran on unheard, its ECHO would ring now */
    if (xrr_beatfx_on() != 1) return;
    usleep(12000);
    if (xrr_rrfx_switch(0) < 0) xrr_beatx_way(0, 0);
}
void xrr_beatx_hold(int held) { __atomic_store_n(&g_way_held, held, __ATOMIC_RELEASE); }

static long g_stat_ms; static uint32_t g_pb, g_po;
static void beatx_poll(void)
{
    long now = xrr_now_ms();
    if (!g_avail || !g_x || now - g_stat_ms < 10000) return;
    g_stat_ms = now;
    uint32_t b = g_blocks - g_pb, o = g_ons - g_po; g_pb = g_blocks; g_po = g_ons;
    xrr_log("BEATX_STAT %s: blocks %u, ON presses %u, ON flag %u (Beat FX %d), beat length %u ms, depth %.2f, rate %.0f Hz, tail flag %u, tail blocks %u, restarts after a pause %u",
            NAME[g_x], b, o, g_on_flag, xrr_beatfx_on(), g_ms_seen, (double)g_depth_seen, (double)g_sr, g_tail_flag, g_tailblk, g_gaps);
}

static int beatx_init(void)
{
    char v[16] = "on";
    xrr_cfg("beatx", v, sizeof v);
    if (!strcmp(v, "off")) return 0;
    if (xrr_bfx_install() != 0) return -1;
    xrr_bfx_set_feed(bx_feed);
    static const xrr_bfx_extra extra = { bx_active, bx_exec };
    xrr_bfx_set_extra(&extra);
    g_avail = 1;
    g_x = !strcmp(v, "backspin") ? 1 : !strcmp(v, "revroll") ? 2 : 0;
    xrr_log("BEATX ready: extra Beat FX in the MODS menu (Backspin, Rev Roll), now %s", NAME[g_x]);
    return 0;
}

static void beatx_all(int on)                     /* the main switch */
{
    static int was;
    if (!on) was = g_trans ? 0 : g_x;           /* the FX page's own choice ends with it */
    if (!on && was) xrr_beatx_leave();          /* else the effect at the switch begins, which nobody chose */
    if (was) xrr_beatx_set(on ? was : 0);
}

const xrr_module xrr_mod_beatx = { "beatx", 1, beatx_init, beatx_poll, 0, NULL, beatx_all };
