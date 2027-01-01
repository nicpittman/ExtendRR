/* ls_out.c -- ExtendRR, LISTEN: into the headphones, and nowhere else. See ls_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's mixer runs in three steps: the channels, the sums (master, headphones, booth), the ways out. HeadPhone::update is the
 * headphones' way out: it takes the headphones' sum and the master's, and makes of them what MIXING, LEVEL and MONO SPLIT say. Our hook is
 * in front of it and adds the song to the headphones' sum, which nobody else reads. By then the master and the booth are done or read
 * other buffers: nothing here can reach the room. Deck 3 and the groovebox come in one step earlier (HeadphoneChannel::update), so all of
 * them can be there at the same time and none has to know of the others.
 *
 * How loud: as a deck with TRIM in the middle (STRIP_GAIN). When what is in the headphones is quieter than that, LISTEN comes down to it, by 9 dB
 * at most; settled when it begins and kept until the key is let go. The sum never goes past full scale because of it.
 *
 * The ring has one who writes (LISTEN's thread) and one who reads (the audio thread). Where it is OFF it is the writer's alone.
 * The audio thread asks for the held key itself: let go is silence after 23 ms, also when our thread hangs in a read.
 */
#include <math.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/peek.h"
#include "ls_int.h"

#define FADE   16                                /* blocks from silence to all of it, 23 ms */
#define LEAST  ((FADE + 1) * LS_BLOCK)           /* with less than this ready it fades out, before the sound breaks off */
#define QUIET  1e-7f                             /* a sum's mean square: nobody has CUE on */
#define DOWN_MOST 0.355f                         /* -9 dB */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define PUT(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

volatile unsigned ls_held;
static int16_t *g_ring;                          /* left, right */
static uint32_t g_w, g_r;                        /* frames written, played, since ls_out_fresh */
static int g_state = LS_OUT_OFF; static unsigned g_for;       /* whose press the ring is for */
static int g_whose;                              /* atomic: 0 = nobody's, 1 = a run's */
static int g_in, g_mixing;
static float g_gain, g_level, g_others; static int g_dry;     /* the audio thread's while it is not OFF; g_others always */
static float g_loud; static uint32_t g_nloud;    /* the song's first frames: mean square, how many */

/* ------------------------------- audio thread ---------------------------- */
static float *phones(void *self)                 /* the headphones' sum, from this way out's own list of sums */
{
    const uint32_t *at = (const uint32_t *)(uintptr_t)U32(self, PHONES_SUMS), *end = (const uint32_t *)(uintptr_t)U32(self, PHONES_SUMS + 4);
    for (int i = 0; at && i < 4 && at + i < end; i++) if (at[i] && U32(at[i], 0) == HPCH_VPTR) return (float *)(uintptr_t)U32(at[i], HPCH_BUFFER);
    return NULL;
}
static float fit(float have, float add)          /* no further than full scale, or than it was already */
{
    const float to = have + add, a = fabsf(have), most = a > 1.f ? a : 1.f;
    return to > most ? most : to < -most ? -most : to;
}
void ls_out_block(float *b, int frames)
{
    float sum = 0; const int st = GET(g_state);
    if (!b || frames != LS_BLOCK) return;
    for (int i = 0; i < 2 * LS_BLOCK; i++) sum += b[i] * b[i];
    sum /= 2 * LS_BLOCK;
    g_others *= 0.9995f;                         /* the loudest of late: 1.5 dB less each second */
    if (sum > g_others) g_others = sum;
    if (st == LS_OUT_OFF) return;
    const uint32_t r = g_r, ready = GET(g_w) - r;
    if (g_dry ? ready >= LS_START : ready < LEAST) {
        g_dry = !g_dry;
        if (!g_dry && g_level == 0.f) {          /* it begins */
            const float own = g_loud * (STRIP_GAIN * STRIP_GAIN);
            g_level = g_others > QUIET && own > g_others ? sqrtf(g_others / own) : 1.f;
            if (g_level < DOWN_MOST) g_level = DOWN_MOST;
        }
    }
    const int want = st == LS_OUT_RUNS && !g_dry && GET(ls_held) == g_for;          /* lent: for nobody's press, so any held key ends it */
    if (!want && g_gain == 0.f) { if (st == LS_OUT_ENDS) PUT(g_state, LS_OUT_OFF); return; }
    if (ready < LS_BLOCK) { g_gain = 0; return; }
    float to = g_gain + (want ? 1.f / FADE : -1.f / FADE), g = g_gain * g_level * STRIP_GAIN;
    to = to > 1.f ? 1.f : to < 1e-3f ? 0.f : to;
    const float by = (to * g_level * STRIP_GAIN - g) / LS_BLOCK; const int16_t *x = g_ring + 2 * (r & (LS_RING - 1));    /* whole blocks: no wrap inside one */
    for (int i = 0; i < LS_BLOCK; i++) {
        g += by;
        b[2 * i] = fit(b[2 * i], (float)x[2 * i] * (g / 32768.f)); b[2 * i + 1] = fit(b[2 * i + 1], (float)x[2 * i + 1] * (g / 32768.f));
    }
    g_gain = to;
    PUT(g_r, r + LS_BLOCK);
}
static void h_phones(void *self, int frames, int out)
{
    const float mix = *(volatile float *)((char *)self + PHONES_MIXING), level = *(volatile float *)((char *)self + PHONES_LEVEL);
    ls_out_block(phones(self), frames);
    PUT(g_mixing, level < 0.004f ? 2 : mix > 0.99f ? 1 : 0);
    CALL(void (*)(void *, int, int), A_PHONES_UPDATE)(self, frames, out);
}

/* --------------------------------- in, out ------------------------------- */
static int swap(uint32_t was, void *to)
{
    const xrr_patch p = { PHONES_SLOT_UPDATE, was, to, "listen: HeadPhone::update" };
    return xrr_patch_all(&p, 1);
}
int ls_out_known(void)
{
    static const uint32_t C[][2] = { LISTEN_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { uint32_t w = 0; if (rrp_peek_word(C[i][0], &w) || w != C[i][1]) return 0; }
    return 1;
}
int ls_out_in(void)
{
    if (!g_in && (!ls_out_known() || swap(A_PHONES_UPDATE, (void *)h_phones))) return -1;
    g_in = 1;
    return 0;
}
int ls_out_away(void)
{
    if (!g_in) return 0;
    if (GET(g_whose) || GET(g_state) != LS_OUT_OFF || swap((uint32_t)(uintptr_t)h_phones, (void *)(uintptr_t)A_PHONES_UPDATE)) return -1;
    g_in = 0;
    return 0;
}
int ls_out_mixing(void) { return GET(g_mixing); }

int ls_out_take(void)
{
    for (int i = 0; ; i++) {
        int no = 0;
        if (__atomic_compare_exchange_n(&g_whose, &no, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 1;
        if (i >= 250) return 0;
        usleep(2000);
    }
}
void ls_out_give(void) { ls_out_stop(); PUT(g_whose, 0); }

/* ------------------------------ LISTEN's thread -------------------------- */
static int16_t g_last[4][2]; static double g_at;  /* 48000 to 44100: the last four frames, and where between the middle two the next one is */

int ls_out_fresh(void)
{
    if (GET(g_state) != LS_OUT_OFF) return -1;
    if (!g_ring) {
        void *p = mmap(NULL, LS_RING * 2 * sizeof *g_ring, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED) return -1;
        g_ring = p;
    }
    PUT(g_w, 0); PUT(g_r, 0); g_gain = 0; g_dry = 1; g_at = 0;
    if (GET(g_whose) == 1 || GET(ls_held) != g_for) { g_level = 0; g_loud = 0; g_nloud = 0; }      /* another place in the same song is as loud as the first one */
    memset(g_last, 0, sizeof g_last);
    return 0;
}
uint32_t ls_out_ready(void) { return g_w - GET(g_r); }
uint32_t ls_out_room(void) { return LS_RING - LS_BLOCK - ls_out_ready(); }
uint32_t ls_out_played(void) { return GET(g_r); }
static void loud(const int16_t *x, int n)
{
    double s = 0;
    if (g_nloud >= LS_START) return;
    for (int i = 0; i < 2 * n; i++) s += (double)x[i] * x[i];
    g_loud = (float)((g_loud * (double)g_nloud + s / 2 / 1073741824.0) / (g_nloud + (uint32_t)n)); g_nloud += (uint32_t)n;
}
void ls_out_put(const int16_t *x, int n, uint32_t rate)          /* there is room for it: n * 44100 / rate + 1 */
{
    uint32_t w = g_w;
    loud(x, n);
    if (rate == LS_RATE) {
        for (int i = 0; i < n; i++, w++) memcpy(g_ring + 2 * (w & (LS_RING - 1)), x + 2 * i, 4);
        PUT(g_w, w);
        return;
    }
    /* A curve through four frames, as the player's own converter does it (../decks/xd_rate.c has a better one, for a deck) */
    const double step = (double)rate / LS_RATE;
    for (int i = 0; i < n; i++) {
        memmove(g_last[0], g_last[1], 3 * sizeof g_last[0]); memcpy(g_last[3], x + 2 * i, 4);
        for (; g_at < 1; g_at += step, w++) for (int c = 0; c < 2; c++) {
            const float t = (float)g_at, a = g_last[0][c], b = g_last[1][c], d = g_last[2][c], e = g_last[3][c];
            const float v = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
            g_ring[2 * (w & (LS_RING - 1)) + c] = (int16_t)(v > 32767.f ? 32767.f : v < -32768.f ? -32768.f : v);
        }
        g_at -= 1;
    }
    PUT(g_w, w);
}
void ls_out_run(unsigned press) { g_for = press; PUT(g_state, LS_OUT_RUNS); }
int ls_out_stop(void)
{
    int is = LS_OUT_RUNS;
    __atomic_compare_exchange_n(&g_state, &is, LS_OUT_ENDS, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    for (int i = 0; i < 60 && GET(g_state) != LS_OUT_OFF; i++) usleep(2000);
    return GET(g_state) == LS_OUT_OFF ? 0 : -1;
}
